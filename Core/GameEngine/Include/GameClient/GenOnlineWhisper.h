#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"

#include <cstdint>
#include <string>
#include <vector>

// Opens the in-game chat line in whisper mode to the player with keyboard focus. Works in a match and a replay.
void GenOnlineWhisperOpen( int64_t peerID );

// Opens the in-game chat line out of whisper mode with the InGameChatType chatType. Only in a match with other players.
void GenOnlineMatchChatOpen( Int chatType );

// The names to complete after /w: online friends and the players of open conversations.
void GenOnlineWhisperNames( std::vector<std::wstring>& names );

// Finds a friend or a conversation peer by name, ignoring case.
Bool GenOnlineWhisperFindPeer( const std::wstring& name, int64_t& peerID, std::wstring& displayName );

// The player the last private message came from, FALSE when there is none.
Bool GenOnlineWhisperLastPeer( int64_t& peerID, std::wstring& displayName );

// The display name of a peer.
void GenOnlineWhisperPeerName( int64_t peerID, UnicodeString& name );

// Sends one private message. The line echoes as a local message line and a failure shows as one.
Bool GenOnlineWhisperSend( int64_t peerID, const UnicodeString& text );
