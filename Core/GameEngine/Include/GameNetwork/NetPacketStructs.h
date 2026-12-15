/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include "GameNetwork/NetworkDefs.h"
#include "Utility/stringex.h"
#include <cwchar>

#include <Utility/algorithm_adapter.h>

class AsciiString;
class UnicodeString;
class GameMessage;

class NetCommandRef;
class NetCommandMsg;
class NetGameCommandMsg;
class NetAckCommandMsg;
class NetAckBothCommandMsg;
class NetAckStage1CommandMsg;
class NetAckStage2CommandMsg;
class NetFrameCommandMsg;
class NetPlayerLeaveCommandMsg;
class NetRunAheadMetricsCommandMsg;
class NetRunAheadCommandMsg;
class NetDestroyPlayerCommandMsg;
class NetKeepAliveCommandMsg;
class NetDisconnectKeepAliveCommandMsg;
class NetDisconnectPlayerCommandMsg;
class NetPacketRouterQueryCommandMsg;
class NetPacketRouterAckCommandMsg;
class NetDisconnectChatCommandMsg;
class NetChatCommandMsg;
class NetDisconnectVoteCommandMsg;
class NetProgressCommandMsg;
class NetWrapperCommandMsg;
class NetFileCommandMsg;
class NetFileAnnounceCommandMsg;
class NetFileProgressCommandMsg;
class NetDisconnectFrameCommandMsg;
class NetDisconnectScreenOffCommandMsg;
class NetFrameResendRequestCommandMsg;
class NetLoadCompleteCommandMsg;
class NetTimeOutGameStartCommandMsg;
#if defined(GENONLINE)
class NetSignedFrameCommandMsg;
class NetSignaturesCommandMsg;
#endif

////////////////////////////////////////////////////////////////////////////////
// Helper class to pass buffer pointer and size
// Does not take ownership of the buffer.
////////////////////////////////////////////////////////////////////////////////

class NetPacketBuf
{
public:
	NetPacketBuf(const UnsignedByte *data, size_t size)
		: m_data(data)
		, m_size(size)
	{}

	const UnsignedByte *data() const
	{
		return m_data;
	}

	UnsignedByte operator[](size_t index) const
	{
		return m_data[index];
	}

	size_t size() const
	{
		return m_size;
	}

	NetPacketBuf offset(size_t size) const
	{
		const size_t safeSize = std::min(m_size, size);
		return NetPacketBuf(m_data + safeSize, m_size - safeSize);
	}

private:
	const UnsignedByte *m_data;
	size_t m_size;
};

////////////////////////////////////////////////////////////////////////////////
// Helper functions for raw byte data handling
////////////////////////////////////////////////////////////////////////////////

namespace network
{

template<typename T>
size_t readObject(T &value, NetPacketBuf src)
{
	const size_t readLen = std::min(src.size(), sizeof(value));
	memcpy(&value, src.data(), readLen);
	return readLen;
}

inline size_t readBytes(UnsignedByte *dest, size_t destLen, NetPacketBuf src)
{
	const size_t readLen = std::min(src.size(), destLen);
	memcpy(dest, src.data(), readLen);
	return readLen;
}

// GenOnline @bugfix bobtista 10/06/2026 Serialize chat text as 16-bit UTF-16 little-endian
// (2 bytes per code unit) on every platform instead of raw wchar_t. wchar_t is 4 bytes on macOS but
// 2 on Windows, so the old raw memcpy corrupted in-game chat across a macOS<->Windows lockstep game.
// On Windows this is byte-identical to the old format (wchar_t is already 16-bit LE).
inline size_t readStringWithoutNull(UnicodeString &str, size_t maxStrLen, NetPacketBuf src)
{
	const size_t strLen = std::min(src.size() / 2u, maxStrLen);

	if (strLen > 0)
	{
		WideChar *strBuf = str.getBufferForRead(strLen);
		const UnsignedByte *data = src.data();
		for (size_t i = 0; i < strLen; ++i)
		{
			strBuf[i] = (WideChar)((UnsignedShort)data[i * 2] | ((UnsignedShort)data[i * 2 + 1] << 8));
		}
		strBuf[strLen] = 0;
	}
	return strLen * 2u;
}

inline size_t readStringWithNull(AsciiString &str, size_t maxStrLen, NetPacketBuf src)
{
	const size_t realStrLen = strnlen(reinterpret_cast<const char*>(src.data()), src.size());
	const size_t usedStrLen = std::min(maxStrLen, realStrLen);
	const size_t realCpyLen = realStrLen * sizeof(char);
	const size_t usedCpyLen = usedStrLen * sizeof(char);

	if (usedStrLen > 0)
	{
		char *strBuf = str.getBufferForRead(usedStrLen);
		memcpy(strBuf, src.data(), usedCpyLen);
		strBuf[usedStrLen] = 0;
	}
	return realCpyLen + sizeof(char);
}

template<typename T>
size_t writePrimitive(UnsignedByte *dest, T value)
{
	memcpy(dest, &value, sizeof(value));
	return sizeof(value);
}

template<typename T>
size_t writeObject(UnsignedByte *dest, const T &value)
{
	memcpy(dest, &value, sizeof(value));
	return sizeof(value);
}

inline size_t writeBytes(UnsignedByte *dest, const UnsignedByte *src, size_t len)
{
	memcpy(dest, src, len);
	return len;
}

// The wire carries UTF-16 code units, so a character outside the 16-bit range of a 4-byte wchar_t is sent as U+FFFD.
inline UnsignedShort toWireCodeUnit(WideChar c)
{
#if WCHAR_MAX > 0xFFFF
	return (UnsignedShort)(c > 0xFFFF ? 0xFFFD : c);
#else
	return (UnsignedShort)c;
#endif
}

inline size_t writeStringWithoutNull(UnsignedByte *dest, const UnicodeString &value, size_t maxLen)
{
	const size_t copyLen = std::min<size_t>(value.getLength(), maxLen);
	const WideChar *src = value.str();
	for (size_t i = 0; i < copyLen; ++i)
	{
		const UnsignedShort codeUnit = toWireCodeUnit(src[i]);
		dest[i * 2] = (UnsignedByte)(codeUnit & 0xFF);
		dest[i * 2 + 1] = (UnsignedByte)((codeUnit >> 8) & 0xFF);
	}
	return copyLen * 2u;
}

inline size_t writeStringWithNull(UnsignedByte *dest, const AsciiString &value)
{
	memcpy(dest, value.str(), value.getByteCount() + 1);
	return static_cast<size_t>(value.getByteCount() + 1);
}

} // namespace network

// Ensure structs are packed to 1-byte alignment for network protocol compatibility
#pragma pack(push, 1)

////////////////////////////////////////////////////////////////////////////////
// Network packet field type definitions
////////////////////////////////////////////////////////////////////////////////

typedef UnsignedByte NetPacketFieldType;

namespace NetPacketFieldTypes
{
	constexpr const NetPacketFieldType CommandType = 'T';
	constexpr const NetPacketFieldType Relay = 'R';
	constexpr const NetPacketFieldType Frame = 'F';
	constexpr const NetPacketFieldType PlayerId = 'P';
	constexpr const NetPacketFieldType CommandId = 'C';
	constexpr const NetPacketFieldType Data = 'D';
	constexpr const NetPacketFieldType Repeat = 'Z';
}

////////////////////////////////////////////////////////////////////////////////
// Common packet field structures
////////////////////////////////////////////////////////////////////////////////

struct NetPacketCommandTypeField
{
	NetPacketCommandTypeField() : fieldType(NetPacketFieldTypes::CommandType) {}
	const NetPacketFieldType fieldType;
	UnsignedByte commandType;
};

struct NetPacketRelayField
{
	NetPacketRelayField() : fieldType(NetPacketFieldTypes::Relay) {}
	const NetPacketFieldType fieldType;
	UnsignedByte relay;
};

struct NetPacketFrameField
{
	NetPacketFrameField() : fieldType(NetPacketFieldTypes::Frame) {}
	const NetPacketFieldType fieldType;
	UnsignedInt frame;
};

struct NetPacketPlayerIdField
{
	NetPacketPlayerIdField() : fieldType(NetPacketFieldTypes::PlayerId) {}
	const NetPacketFieldType fieldType;
	UnsignedByte playerId;
};

struct NetPacketCommandIdField
{
	NetPacketCommandIdField() : fieldType(NetPacketFieldTypes::CommandId) {}
	const NetPacketFieldType fieldType;
	UnsignedShort commandId;
};

struct NetPacketDataField
{
	NetPacketDataField() : fieldType(NetPacketFieldTypes::Data) {}
	const NetPacketFieldType fieldType;
};

struct NetPacketRepeatField
{
	NetPacketRepeatField() : fieldType(NetPacketFieldTypes::Repeat) {}
	const NetPacketFieldType fieldType;
};

namespace network
{

#if defined(GENONLINE)
// GenOnline @feature arcticdolphin 28/11/2026 A 12 slot game puts the high byte of the relay mask right after the relay field, an 8 slot game writes the retail bytes.
inline size_t relayHighBytes()
{
	return GenOnlineSlotMaskBytes(GenOnlineNetworkSlotCount()) - 1;
}

template<typename Base>
size_t commandBaseSize()
{
	return sizeof(Base) + relayHighBytes();
}

template<typename Base>
size_t writeCommandBase(UnsignedByte *dest, const Base &base, SlotMaskType relay)
{
	const size_t split = offsetof(Base, relay) + sizeof(NetPacketRelayField);
	size_t size = writeBytes(dest, reinterpret_cast<const UnsignedByte *>(&base), split);
	if (relayHighBytes() != 0)
		dest[size++] = static_cast<UnsignedByte>(relay >> 8);
	size += writeBytes(dest + size, reinterpret_cast<const UnsignedByte *>(&base) + split, sizeof(Base) - split);
	return size;
}
#else
template<typename Base>
size_t commandBaseSize()
{
	return sizeof(Base);
}

template<typename Base>
size_t writeCommandBase(UnsignedByte *dest, const Base &base, SlotMaskType)
{
	return writeObject(dest, base);
}
#endif

} // namespace network

////////////////////////////////////////////////////////////////////////////////
// Packed Network structures
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// NetPacketRepeatCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketRepeatCommand
{
	struct CommandBase
	{
		NetPacketRepeatField repeat;
	};

	static size_t getSize()
	{
		return sizeof(CommandBase);
	}
	static size_t copyBytes(UnsignedByte *buffer)
	{
		CommandBase base;
		return network::writeObject(buffer, base);
	}
};

////////////////////////////////////////////////////////////////////////////////
// SmallNetPacketCommandBase
////////////////////////////////////////////////////////////////////////////////

struct SmallNetPacketCommandBaseSelect
{
	UnsignedByte useCommandType : 1;
	UnsignedByte useRelay : 1;
	UnsignedByte useFrame : 1;
	UnsignedByte usePlayerId : 1;
	UnsignedByte useCommandId : 1;
};

struct SmallNetPacketCommandBase
{
	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	// The fields read so far, which later commands of the packet repeat.
	struct ReadBase : CommandBase
	{
#if defined(GENONLINE)
		ReadBase() : relayHigh(0) {}
		UnsignedByte relayHigh;
		SlotMaskType getRelay() const { return static_cast<SlotMaskType>(relay.relay | (relayHigh << 8)); }
#else
		SlotMaskType getRelay() const { return relay.relay; }
#endif
	};

	static size_t getSize(const SmallNetPacketCommandBaseSelect *select = nullptr);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref, const SmallNetPacketCommandBaseSelect *select = nullptr);
	static size_t readMessage(NetCommandRef *&ref, ReadBase &base, NetPacketBuf buf);
private:
	static NetCommandMsg *constructNetCommandMsg(const CommandBase &base);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketCommandTemplate
////////////////////////////////////////////////////////////////////////////////

template<typename Base, typename Data>
struct NetPacketCommandTemplate
{
	typedef Base CommandBase;
	typedef Data CommandData;

	static size_t getSize(const NetCommandMsg &msg)
	{
		size_t size = 0;
		size += CommandBase::getSize();
		size += CommandData::getSize(msg);
		return size;
	}
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref)
	{
		size_t size = 0;
		size += CommandBase::copyBytes(buffer + size, ref);
		size += CommandData::copyBytes(buffer + size, ref);
		return size;
	}
};

////////////////////////////////////////////////////////////////////////////////
// SmallNetPacketCommandTemplate
////////////////////////////////////////////////////////////////////////////////

template<typename Base, typename Data>
struct SmallNetPacketCommandTemplate
{
	typedef Base CommandBase;
	typedef Data CommandData;

	static size_t getSize(const NetCommandMsg &msg, const SmallNetPacketCommandBaseSelect *select = nullptr)
	{
		size_t size = 0;
		size += CommandBase::getSize(select);
		size += CommandData::getSize(msg);
		return size;
	}
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref, const SmallNetPacketCommandBaseSelect *select = nullptr)
	{
		size_t size = 0;
		size += CommandBase::copyBytes(buffer + size, ref, select);
		size += CommandData::copyBytes(buffer + size, ref);
		return size;
	}
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketNoData
////////////////////////////////////////////////////////////////////////////////

struct NetPacketNoData
{
	typedef void CommandMsg;

	static size_t getSize(const NetCommandMsg &) { return 0; }
	static size_t copyBytes(UnsignedByte *, const NetCommandRef &) { return 0; }
	static size_t readMessage(NetCommandRef &, NetPacketBuf) { return 0; }
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketAckCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketAckCommandData
{
	typedef NetAckCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedShort commandId; // Command ID being acknowledged
		UnsignedByte originalPlayerId; // Original player who sent the command
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketAckCommandBase
{
	typedef NetAckCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		//NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		//NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return sizeof(CommandBase); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketFrameCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketFrameCommandData
{
	typedef NetFrameCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedShort commandCount;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketFrameCommandBase
{
	typedef NetFrameCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketFrameField frame;
		NetPacketRelayField relay;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketPlayerLeaveCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketPlayerLeaveCommandData
{
	typedef NetPlayerLeaveCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedByte leavingPlayerId;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketPlayerLeaveCommandBase
{
	typedef NetPlayerLeaveCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketRunAheadMetricsCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketRunAheadMetricsCommandData
{
	typedef NetRunAheadMetricsCommandMsg CommandMsg;

	struct FixedData
	{
		Real averageLatency;
		UnsignedShort averageFps;
#if defined(GENONLINE)
		Byte cushionMin[MAX_SLOTS];	///< -128 when the player has no sample of that sender
		UnsignedByte late[MAX_SLOTS];
		UnsignedShort stallMs;		///< bit 15 flags a screenshot capture during the report, the low 15 bits are the ms
#endif
	};

#if defined(GENONLINE)
	// GenOnline @feature arcticdolphin 28/11/2026 The per sender fields go on the wire for the slots of the game only.
	static size_t getSize(const NetCommandMsg &msg);
#else
	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
#endif
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketRunAheadMetricsCommandBase
{
	typedef NetRunAheadMetricsCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketRunAheadCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketRunAheadCommandData
{
	typedef NetRunAheadCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedShort runAhead;
		UnsignedByte frameRate;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketRunAheadCommandBase
{
	typedef NetRunAheadCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketDestroyPlayerCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketDestroyPlayerCommandData
{
	typedef NetDestroyPlayerCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedInt playerIndex;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketDestroyPlayerCommandBase
{
	typedef NetDestroyPlayerCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketKeepAliveCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketKeepAliveCommandBase
{
	typedef NetKeepAliveCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		//NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketDisconnectKeepAliveCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketDisconnectKeepAliveCommandBase
{
	typedef NetDisconnectKeepAliveCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketDisconnectPlayerCommand
////////////////////////////////////////////////////////////////////////////////

#if defined(GENONLINE)
enum { NET_SIGNATURE_SIZE = 64 };

#endif
struct NetPacketDisconnectPlayerCommandData
{
	typedef NetDisconnectPlayerCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedByte disconnectSlot;
		UnsignedInt disconnectFrame;
#if defined(GENONLINE)
#if !RETAIL_COMPATIBLE_NETWORKING
		UnsignedByte hasSignature;	// the leaving player's signature of its leave, so peers can pass the notice on
		UnsignedByte signature[NET_SIGNATURE_SIZE];
#endif
#endif
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketDisconnectPlayerCommandBase
{
	typedef NetDisconnectPlayerCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketRouterQueryCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketRouterQueryCommandBase
{
	typedef NetPacketRouterQueryCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		//NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketRouterAckCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketRouterAckCommandBase
{
	typedef NetPacketRouterAckCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketDisconnectVoteCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketDisconnectVoteCommandData
{
	typedef NetDisconnectVoteCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedByte slot;
		UnsignedInt voteFrame;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketDisconnectVoteCommandBase
{
	typedef NetDisconnectVoteCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketChatCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketChatCommandData
{
	typedef NetChatCommandMsg CommandMsg;

	static size_t getSize(const NetCommandMsg &msg);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketChatCommandBase
{
	typedef NetChatCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketFrameField frame;
		NetPacketRelayField relay;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketDisconnectChatCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketDisconnectChatCommandData
{
	typedef NetDisconnectChatCommandMsg CommandMsg;

	static size_t getSize(const NetCommandMsg &msg);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketDisconnectChatCommandBase
{
	typedef NetDisconnectChatCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		//NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketGameCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketGameCommandData
{
	typedef NetGameCommandMsg CommandMsg;

	static size_t getSize(const NetCommandMsg &msg);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketGameCommandBase
{
	typedef NetGameCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketFrameField frame;
		NetPacketRelayField relay;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketWrapperCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketWrapperCommandData
{
	typedef NetWrapperCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedShort wrappedCommandId;
		UnsignedInt chunkNumber;
		UnsignedInt numChunks;
		UnsignedInt totalDataLength;
		UnsignedInt dataLength;
		UnsignedInt dataOffset;
	};

	static size_t getSize(const NetCommandMsg &msg);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketWrapperCommandBase
{
	typedef NetWrapperCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketFileCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketFileCommandData
{
	typedef NetFileCommandMsg CommandMsg;

	static size_t getSize(const NetCommandMsg &msg);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketFileCommandBase
{
	typedef NetFileCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketFileAnnounceCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketFileAnnounceCommandData
{
	typedef NetFileAnnounceCommandMsg CommandMsg;

	static size_t getSize(const NetCommandMsg &msg);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketFileAnnounceCommandBase
{
	typedef NetFileAnnounceCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketFileProgressCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketFileProgressCommandData
{
	typedef NetFileProgressCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedShort fileId;
		Int progress;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketFileProgressCommandBase
{
	typedef NetFileProgressCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketProgressCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketProgressCommandData
{
	typedef NetProgressCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedByte percentage;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketProgressCommandBase
{
	typedef NetProgressCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		//NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketLoadCompleteCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketLoadCompleteCommandBase
{
	typedef NetLoadCompleteCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketTimeOutGameStartCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketTimeOutGameStartCommandBase
{
	typedef NetTimeOutGameStartCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketDisconnectFrameCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketDisconnectFrameCommandData
{
	typedef NetDisconnectFrameCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedInt disconnectFrame;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketDisconnectFrameCommandBase
{
	typedef NetDisconnectFrameCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketDisconnectScreenOffCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketDisconnectScreenOffCommandData
{
	typedef NetDisconnectScreenOffCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedInt newFrame;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketDisconnectScreenOffCommandBase
{
	typedef NetDisconnectScreenOffCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		//NetPacketFrameField frame;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

////////////////////////////////////////////////////////////////////////////////
// NetPacketFrameResendRequestCommand
////////////////////////////////////////////////////////////////////////////////

struct NetPacketFrameResendRequestCommandData
{
	typedef NetFrameResendRequestCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedInt frameToResend;
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketFrameResendRequestCommandBase
{
	typedef NetFrameResendRequestCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		NetPacketPlayerIdField playerId;
		//NetPacketFrameField frame;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

#if defined(GENONLINE)
// A frame info followed by the signature of its author. It is read back into a NetFrameCommandMsg.
struct NetPacketSignedFrameCommandData
{
	typedef NetSignedFrameCommandMsg CommandMsg;

	struct FixedData
	{
		UnsignedShort commandCount;
		UnsignedByte signature[NET_SIGNATURE_SIZE];
	};

	static size_t getSize(const NetCommandMsg &msg) { return sizeof(FixedData); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
	static size_t readIntoFrame(NetFrameCommandMsg *frameMsg, NetPacketBuf buf);
};

struct NetPacketSignedFrameCommandBase
{
	typedef NetSignedFrameCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketFrameField frame;
		NetPacketRelayField relay;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

struct NetPacketSignaturesCommandData
{
	typedef NetSignaturesCommandMsg CommandMsg;

	struct Entry
	{
		UnsignedInt frame;
		UnsignedShort commandId;
		UnsignedByte signature[NET_SIGNATURE_SIZE];
	};

	static size_t getSize(const NetCommandMsg &msg);
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
	static size_t readMessage(NetCommandRef &ref, NetPacketBuf buf);
};

struct NetPacketSignaturesCommandBase
{
	typedef NetSignaturesCommandMsg CommandMsg;

	struct CommandBase
	{
		NetPacketCommandTypeField commandType;
		NetPacketRelayField relay;
		NetPacketPlayerIdField playerId;
		NetPacketCommandIdField commandId;
		NetPacketDataField dataHeader;
	};

	static size_t getSize() { return network::commandBaseSize<CommandBase>(); }
	static size_t copyBytes(UnsignedByte *buffer, const NetCommandRef &ref);
};

#endif
////////////////////////////////////////////////////////////////////////////////

struct NetPacketAckCommand                      : public NetPacketCommandTemplate<NetPacketAckCommandBase, NetPacketAckCommandData> {};
struct NetPacketFrameCommand                    : public NetPacketCommandTemplate<NetPacketFrameCommandBase, NetPacketFrameCommandData> {};
struct NetPacketPlayerLeaveCommand              : public NetPacketCommandTemplate<NetPacketPlayerLeaveCommandBase, NetPacketPlayerLeaveCommandData> {};
struct NetPacketRunAheadMetricsCommand          : public NetPacketCommandTemplate<NetPacketRunAheadMetricsCommandBase, NetPacketRunAheadMetricsCommandData> {};
struct NetPacketRunAheadCommand                 : public NetPacketCommandTemplate<NetPacketRunAheadCommandBase, NetPacketRunAheadCommandData> {};
struct NetPacketDestroyPlayerCommand            : public NetPacketCommandTemplate<NetPacketDestroyPlayerCommandBase, NetPacketDestroyPlayerCommandData> {};
struct NetPacketKeepAliveCommand                : public NetPacketCommandTemplate<NetPacketKeepAliveCommandBase, NetPacketNoData> {};
struct NetPacketDisconnectKeepAliveCommand      : public NetPacketCommandTemplate<NetPacketDisconnectKeepAliveCommandBase, NetPacketNoData> {};
struct NetPacketDisconnectPlayerCommand         : public NetPacketCommandTemplate<NetPacketDisconnectPlayerCommandBase, NetPacketDisconnectPlayerCommandData> {};
struct NetPacketRouterQueryCommand              : public NetPacketCommandTemplate<NetPacketRouterQueryCommandBase, NetPacketNoData> {};
struct NetPacketRouterAckCommand                : public NetPacketCommandTemplate<NetPacketRouterAckCommandBase, NetPacketNoData> {};
struct NetPacketDisconnectVoteCommand           : public NetPacketCommandTemplate<NetPacketDisconnectVoteCommandBase, NetPacketDisconnectVoteCommandData> {};
struct NetPacketChatCommand                     : public NetPacketCommandTemplate<NetPacketChatCommandBase, NetPacketChatCommandData> {};
struct NetPacketDisconnectChatCommand           : public NetPacketCommandTemplate<NetPacketDisconnectChatCommandBase, NetPacketDisconnectChatCommandData> {};
struct NetPacketGameCommand                     : public NetPacketCommandTemplate<NetPacketGameCommandBase, NetPacketGameCommandData> {};
struct NetPacketWrapperCommand                  : public NetPacketCommandTemplate<NetPacketWrapperCommandBase, NetPacketWrapperCommandData> {};
struct NetPacketFileCommand                     : public NetPacketCommandTemplate<NetPacketFileCommandBase, NetPacketFileCommandData> {};
struct NetPacketFileAnnounceCommand             : public NetPacketCommandTemplate<NetPacketFileAnnounceCommandBase, NetPacketFileAnnounceCommandData> {};
struct NetPacketFileProgressCommand             : public NetPacketCommandTemplate<NetPacketFileProgressCommandBase, NetPacketFileProgressCommandData> {};
struct NetPacketProgressCommand                 : public NetPacketCommandTemplate<NetPacketProgressCommandBase, NetPacketProgressCommandData> {};
struct NetPacketLoadCompleteCommand             : public NetPacketCommandTemplate<NetPacketLoadCompleteCommandBase, NetPacketNoData> {};
struct NetPacketTimeOutGameStartCommand         : public NetPacketCommandTemplate<NetPacketTimeOutGameStartCommandBase, NetPacketNoData> {};
struct NetPacketDisconnectFrameCommand          : public NetPacketCommandTemplate<NetPacketDisconnectFrameCommandBase, NetPacketDisconnectFrameCommandData> {};
struct NetPacketDisconnectScreenOffCommand      : public NetPacketCommandTemplate<NetPacketDisconnectScreenOffCommandBase, NetPacketDisconnectScreenOffCommandData> {};
struct NetPacketFrameResendRequestCommand       : public NetPacketCommandTemplate<NetPacketFrameResendRequestCommandBase, NetPacketFrameResendRequestCommandData> {};
#if defined(GENONLINE)
struct NetPacketSignedFrameCommand              : public NetPacketCommandTemplate<NetPacketSignedFrameCommandBase, NetPacketSignedFrameCommandData> {};
struct NetPacketSignaturesCommand               : public NetPacketCommandTemplate<NetPacketSignaturesCommandBase, NetPacketSignaturesCommandData> {};
#endif

struct SmallNetPacketAckCommand                 : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketAckCommandData> {};
struct SmallNetPacketFrameCommand               : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketFrameCommandData> {};
struct SmallNetPacketPlayerLeaveCommand         : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketPlayerLeaveCommandData> {};
struct SmallNetPacketRunAheadMetricsCommand     : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketRunAheadMetricsCommandData> {};
struct SmallNetPacketRunAheadCommand            : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketRunAheadCommandData> {};
struct SmallNetPacketDestroyPlayerCommand       : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketDestroyPlayerCommandData> {};
struct SmallNetPacketKeepAliveCommand           : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketNoData> {};
struct SmallNetPacketDisconnectKeepAliveCommand : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketNoData> {};
struct SmallNetPacketDisconnectPlayerCommand    : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketDisconnectPlayerCommandData> {};
struct SmallNetPacketRouterQueryCommand         : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketNoData> {};
struct SmallNetPacketRouterAckCommand           : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketNoData> {};
struct SmallNetPacketDisconnectVoteCommand      : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketDisconnectVoteCommandData> {};
struct SmallNetPacketChatCommand                : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketChatCommandData> {};
struct SmallNetPacketDisconnectChatCommand      : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketDisconnectChatCommandData> {};
struct SmallNetPacketGameCommand                : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketGameCommandData> {};
struct SmallNetPacketWrapperCommand             : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketWrapperCommandData> {};
struct SmallNetPacketFileCommand                : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketFileCommandData> {};
struct SmallNetPacketFileAnnounceCommand        : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketFileAnnounceCommandData> {};
struct SmallNetPacketFileProgressCommand        : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketFileProgressCommandData> {};
struct SmallNetPacketProgressCommand            : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketProgressCommandData> {};
struct SmallNetPacketLoadCompleteCommand        : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketNoData> {};
struct SmallNetPacketTimeOutGameStartCommand    : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketNoData> {};
struct SmallNetPacketDisconnectFrameCommand     : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketDisconnectFrameCommandData> {};
struct SmallNetPacketDisconnectScreenOffCommand : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketDisconnectScreenOffCommandData> {};
struct SmallNetPacketFrameResendRequestCommand  : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketFrameResendRequestCommandData> {};
#if defined(GENONLINE)
struct SmallNetPacketSignedFrameCommand         : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketSignedFrameCommandData> {};
struct SmallNetPacketSignaturesCommand          : public SmallNetPacketCommandTemplate<SmallNetPacketCommandBase, NetPacketSignaturesCommandData> {};
#endif

// Restore normal struct packing
#pragma pack(pop)
