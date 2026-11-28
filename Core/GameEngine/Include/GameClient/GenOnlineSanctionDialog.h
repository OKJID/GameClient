#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeStaffActions.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

// Opens the staff dialog that kicks, mutes or bans a player through POST /api/v1/players/:id/sanctions. Kick asks for a
// reason, mute and ban also for a duration, and a ban asks for confirmation. context names where the action was taken, so the
// service posts the public notice there. notify shows the result after the dialog closes.
void GenOnlineOpenSanctionDialog(GenOnlineRealtime::SanctionType type, int64_t userID, const UnicodeString &name,
	std::optional<GenOnlineRealtime::SanctionContext> context, std::function<void(const std::wstring &)> notify);
void GenOnlineCloseSanctionDialog();

// The staff actions the local player may take on the user.
GenOnlineRealtime::StaffMenu GenOnlineStaffMenuFor(int64_t userID);
