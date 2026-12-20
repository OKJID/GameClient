#pragma once

#include "GameNetwork/GenOnline/Realtime/RealtimeChatMute.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeMatchReport.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeStaffActions.h"

#include <functional>
#include <optional>
#include <string>

class UnicodeString;

// The ban of a ModerationNotice, a refused session registration or a refused realtime upgrade.
struct OnlineBanDetails
{
	std::string reason;
	// Absent for a permanent ban.
	std::optional<std::string> expiresAt;
	// False when the service sent no ban body, then the dialog does not say how long the ban lasts.
	bool bKnown = true;
};

void ShowLoginBanDialog(const OnlineBanDetails& ban);
void ShowChatRateLimitNotice(const std::string& reason, const std::string& scopeType);
// Ends the online session for a ban and shows the ban dialog.
void HandleModerationBan(const OnlineBanDetails& ban);
// Ends the online session for a kick and shows the kick dialog, once per session.
void HandleModerationKick(const std::string& reason);
// Queues the warning dialog, which closing acknowledges.
void HandleModerationWarning(int64_t sanctionID, const std::string& reason);
// Shows the next queued warning once no match runs.
void TickModerationWarnings();
void ClearModerationWarnings();
// Queues the notice that staff decided a report of the local player, shown like a warning but acknowledged by nothing.
void HandleReportOutcome(const GenOnlineRealtime::ReportOutcomeEvent& outcome);
void TickReportOutcomes();
void ClearReportOutcomes();

// Reads the chat mute of the local player from GET /api/v1/me, after a sign-in and a session renewal.
void RefreshOwnChatMute();
// A mute notice mutes the local player until its expires_at and an unmute notice lifts it.
void ApplyModerationNoticeToChatMute(const GenOnlineRealtime::ModerationNoticeEvent& notice);
// muted_until of a lobby slot or of LobbyMemberMute, absent when the member is not muted.
void SetMemberChatMute(int64_t userID, const std::optional<std::string>& mutedUntil);
// True while a lobby slot or LobbyMemberMute marks the member muted. False for a member outside the lobby.
bool IsMemberChatMuted(int64_t userID);
// observer_chat_everyone of a lobby slot.
void SetMemberObserverChatEveryone(int64_t userID, bool bAllowed);
// Sign-out forgets every chat mute and every observer chat permission of the members.
void ClearChatMutes();
// True during a game started through the service, as opposed to an offline or LAN game.
bool IsOnlineMatch();
// The local line when the mute of the local player holds back an in-game line, else an empty text.
std::wstring OwnMatchChatBlockedText();
// True when an in-game line from the player in slot is dropped because that player is muted.
bool DropsIncomingMatchChatFromSlot(int slot, bool bFromLocalPlayer);
// True when the in-game line of the player in slot reaches the local player, which an observer line only does for an observer
// or when the service marked the slot of the observer who wrote it.
bool ShowsMatchChatLineFromSlot(int slot, bool bLocalObserver, bool bFromObserver);
// True when the local player may chat to the players of an online match as an observer.
bool LocalObserverChatsToEveryone();
// The chat filter revision of ready or of ChatFilterUpdate. Fetches the service list when the revision differs from the one loaded,
// or at the session start when the service announces none. bBypassCache skips any HTTP cache on the way.
void OnChatFilterRevision(const std::string& revision, bool bSessionStart, bool bBypassCache);
// A teardown drops the running list download without its answer, so the next sign in can fetch again.
void ResetChatFilterFetch();
// Filters text another player wrote at the level of chat.filter_level, with the service list once one was loaded and the retail
// langdata.dat list before that at standard and strict. Text of the local player stays as written.
void FilterInboundChat(UnicodeString& text, bool bFromLocalPlayer);
// The same for UTF-8 text of a service user, where the signed in user counts as the local player.
std::string FilterInboundText(const std::string& utf8Text, int64_t authorUserID);
// Mirrors a sent in-game line to the service for moderation. It never delays the line and drops every failure.
void MirrorMatchChatLine(const std::wstring& text, GenOnlineRealtime::MatchChatScope scope, int playerMask);
// Keeps the English text of a MessageTranslation, which only staff receive.
void AddChatTranslation(const GenOnlineRealtime::MessageTranslationEvent& event);
// The English text of a lobby or room message, empty when there is none.
UnicodeString ChatTranslationOfMessage(const std::string& messageID);
// What a hover over a lobby or room message shows: its English text, or with chat.replace_with_translation the text as written.
UnicodeString ChatTranslationTooltipOfMessage(const std::string& messageID);
// With chat.replace_with_translation, the shown in-game line with its text in English after the translated icon indent.
// False when the line has no translation.
bool MatchChatTranslatedLine(const UnicodeString& shownLine, UnicodeString& translatedLine);
// What a hover over an in-game line that shows its translation shows: the language and the line as written.
UnicodeString MatchChatOriginalTooltip(const UnicodeString& shownLine);
// Remembers which player wrote an in-game line and what they wrote, so a hover over the shown line finds its English text.
void NoteMatchChatLine(const UnicodeString& shownLine, int slot, const UnicodeString& text);
// The English text of the shown in-game line, empty when there is none.
UnicodeString MatchChatTranslationOfLine(const UnicodeString& shownLine);
// True when the diplomacy menu offers to report the player in slot.
bool ShowsMatchReportForSlot(int slot);
// True when the diplomacy menu and the score screen offer to block the player in slot.
bool ShowsMatchBlockForSlot(int slot);
// True when the local player blocked the player in slot.
bool IsMatchSlotBlocked(int slot);
// Blocks the player in slot, or unblocks a blocked one, with the same calls as the communicator.
void ToggleMatchSlotBlock(int slot);
// The service user of the player in slot, 0 when the slot has none.
int64_t UserOfMatchSlot(int slot);
// Reports the player in slot for the current match with a category of MatchReportCategoryAt and shows the result as an in-game line.
void ReportMatchPlayer(int slot, int categoryIndex);
// True while the user has no report for the current match, which the score screen asks after the match data is gone.
bool CanReportMatchUser(int64_t userID);
// Reports the user for the current match with a category of MatchReportCategoryAt and passes the result text to notify.
void ReportMatchUser(int64_t userID, int categoryIndex, std::function<void(const std::wstring&)> notify);
// Blocks the user, or unblocks a blocked one, with the same calls as the communicator.
void ToggleUserBlock(int64_t userID);
bool IsUserBlocked(int64_t userID);
