#include "GameNetwork/GenOnline/GenOnlineLocalApiPipe.h"

#include "GameNetwork/GenOnline/GenOnlineInclude.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstring>

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace GenOnlineLocalApi
{
namespace
{
constexpr int kIdleWaitMs = 250;
constexpr int kListenerEntry = 0;
constexpr int kWakeEntry = 1;
constexpr int kFirstReaderEntry = 2;

void CloseDescriptor(int& descriptor)
{
	if (descriptor == -1)
	{
		return;
	}
	close(descriptor);
	descriptor = -1;
}

void MakeNonBlocking(int descriptor)
{
	fcntl(descriptor, F_SETFL, fcntl(descriptor, F_GETFL, 0) | O_NONBLOCK);
	fcntl(descriptor, F_SETFD, FD_CLOEXEC);
}

bool WouldBlock()
{
	return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
}
} // namespace

std::string PipeName()
{
	char folder[PATH_MAX];
	if (confstr(_CS_DARWIN_USER_TEMP_DIR, folder, sizeof(folder)) == 0)
	{
		return std::string();
	}
	return std::string(folder) + "genonline-caster-" + std::to_string(getpid()) + ".sock";
}

bool PipeServer::OpenListener()
{
	const std::string name = PipeName();
	struct sockaddr_un address = {};
	if (name.empty() || name.size() >= sizeof(address.sun_path))
	{
		errno = ENAMETOOLONG;
		return false;
	}

	m_listener = socket(AF_UNIX, SOCK_STREAM, 0);
	if (m_listener == -1)
	{
		return false;
	}

	address.sun_family = AF_UNIX;
	strcpy(address.sun_path, name.c_str());
	unlink(name.c_str());
	MakeNonBlocking(m_listener);
	return bind(m_listener, (const struct sockaddr*)&address, sizeof(address)) == 0
		&& chmod(name.c_str(), S_IRUSR | S_IWUSR) == 0
		&& listen(m_listener, kMaxReaders) == 0;
}

bool PipeServer::Start(uint32_t maxReaders)
{
	if (IsRunning())
	{
		return true;
	}

	m_maxReaders = (int)std::clamp<uint32_t>(maxReaders, 1, kMaxReaders);
	m_shuttingDown = false;

	int wakePipe[2];
	if (pipe(wakePipe) == 0)
	{
		m_wakeReadEnd = wakePipe[0];
		m_wakeWriteEnd = wakePipe[1];
		MakeNonBlocking(m_wakeReadEnd);
		MakeNonBlocking(m_wakeWriteEnd);
	}

	if (m_wakeReadEnd == -1 || !OpenListener())
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[LocalApi] ERROR: Starting the socket failed, error %d", errno);
		CloseDescriptors();
		return false;
	}

	m_thread = std::thread([this]() { WorkerProc(); });
	return true;
}

void PipeServer::Stop()
{
	m_shuttingDown = true;
	Wake();
	if (m_thread.joinable())
	{
		m_thread.join();
	}
	CloseDescriptors();
}

void PipeServer::CloseDescriptors()
{
	if (m_listener != -1)
	{
		unlink(PipeName().c_str());
	}
	CloseDescriptor(m_listener);
	CloseDescriptor(m_wakeReadEnd);
	CloseDescriptor(m_wakeWriteEnd);
}

void PipeServer::Wake()
{
	if (m_wakeWriteEnd == -1)
	{
		return;
	}
	const char signal = 1;
	write(m_wakeWriteEnd, &signal, sizeof(signal));
}

void PipeServer::AcceptReader()
{
	int reader = accept(m_listener, nullptr, nullptr);
	if (reader == -1)
	{
		return;
	}

	for (int i = 0; i < m_maxReaders; ++i)
	{
		if (m_slots[i].socket != -1)
		{
			continue;
		}

		const int enabled = 1;
		setsockopt(reader, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
		MakeNonBlocking(reader);
		m_slots[i].socket = reader;
		m_slots[i].inboundLength = 0;
		m_table.OnConnected(i, GetTickCount64());
		return;
	}

	CloseDescriptor(reader);
}

void PipeServer::CloseSlot(int index)
{
	Slot& slot = m_slots[index];
	if (slot.socket == -1)
	{
		return;
	}
	CloseDescriptor(slot.socket);
	slot.inboundLength = 0;
	m_table.OnClosed(index);
}

bool PipeServer::ReadFromReader(int index)
{
	Slot& slot = m_slots[index];
	const ssize_t count = recv(slot.socket, slot.inbound + slot.inboundLength, sizeof(slot.inbound) - slot.inboundLength, 0);
	if (count == -1)
	{
		return WouldBlock();
	}
	return count > 0 && ProcessInboundBytes(index, (uint32_t)count);
}

bool PipeServer::HasOutboundFrames(int index) const
{
	return m_table.FreeBytes(index) < kQueueCapacityBytes;
}

bool PipeServer::WriteToReader(int index)
{
	Slot& slot = m_slots[index];
	const uint32_t available = m_table.Peek(index, slot.sendBuffer, kSendChunkBytes);
	if (available == 0)
	{
		return true;
	}

	const ssize_t count = send(slot.socket, slot.sendBuffer, available, 0);
	if (count == -1)
	{
		return WouldBlock();
	}
	m_table.Consume(index, (uint32_t)count);
	return true;
}

void PipeServer::WorkerProc()
{
	struct pollfd entries[kFirstReaderEntry + kMaxReaders];
	while (!m_shuttingDown)
	{
		entries[kListenerEntry] = { m_listener, POLLIN, 0 };
		entries[kWakeEntry] = { m_wakeReadEnd, POLLIN, 0 };
		for (int i = 0; i < m_maxReaders; ++i)
		{
			const short writable = m_slots[i].socket != -1 && HasOutboundFrames(i) ? POLLOUT : 0;
			entries[kFirstReaderEntry + i] = { m_slots[i].socket, (short)(POLLIN | writable), 0 };
		}

		if (poll(entries, kFirstReaderEntry + m_maxReaders, kIdleWaitMs) <= 0)
		{
			continue;
		}

		char signals[64];
		while (read(m_wakeReadEnd, signals, sizeof(signals)) > 0)
		{
		}

		for (int i = 0; i < m_maxReaders; ++i)
		{
			const short events = entries[kFirstReaderEntry + i].revents;
			const bool canRead = (events & (POLLIN | POLLHUP | POLLERR)) != 0;
			const bool canWrite = (events & POLLOUT) != 0;
			if ((canRead && !ReadFromReader(i)) || (canWrite && !WriteToReader(i)))
			{
				CloseSlot(i);
			}
		}

		if ((entries[kListenerEntry].revents & POLLIN) != 0)
		{
			AcceptReader();
		}
	}

	for (int i = 0; i < kMaxReaders; ++i)
	{
		CloseSlot(i);
	}
}
} // namespace GenOnlineLocalApi
