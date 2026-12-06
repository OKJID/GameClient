#pragma once

namespace GenOnlineRealtime
{

// The permission that lets an observer chat to the players of a match. The service marks the lobby slot of a member who holds it.
inline constexpr const char* PERMISSION_OBSERVER_CHAT_EVERYONE = "chat.observer_everyone";

// Match chat runs peer to peer, so each receiver decides. An active player sees the line of an observer only when the service
// marked the slot of that observer.
inline bool ShowsMatchChatLine(bool bLocalObserver, bool bFromObserver, bool bSenderMarked)
{
	return bLocalObserver || !bFromObserver || bSenderMarked;
}

}
