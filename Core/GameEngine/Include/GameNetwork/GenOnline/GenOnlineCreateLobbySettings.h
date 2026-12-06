#pragma once

#include "GameNetwork/GenOnline/Realtime/RealtimeMessages.h"

// The host's choices a new lobby starts with. A choice left out of the create request starts every lobby at the service default.
struct GenOnlineLobbyChoices
{
	uint32_t startingCash = 0;
	bool limitSuperweapons = false;
	bool vanillaTeams = false;
	bool trackStats = false;
	bool allowObservers = false;
	int maxCameraHeight = 0;
};

inline GenOnlineRealtime::LobbySettings GenOnlineCreateLobbySettings(const GenOnlineLobbyChoices& choices)
{
	GenOnlineRealtime::LobbySettings settings;
	settings.starting_cash = (int)choices.startingCash;
	settings.limit_superweapons = choices.limitSuperweapons;
	settings.vanilla_teams = choices.vanillaTeams;
	settings.track_stats = choices.trackStats;
	settings.allow_observers = choices.allowObservers;
	settings.max_camera_height = choices.maxCameraHeight;
	return settings;
}
