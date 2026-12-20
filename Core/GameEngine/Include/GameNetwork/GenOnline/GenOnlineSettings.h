#pragma once
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "GameNetwork/GenOnline/GenOnlineChatFilterList.h"
#include "GameNetwork/GenOnline/ServiceEndpointPolicy.h"
#include "GameNetwork/GenOnline/GenOnlineClientOptions.h"
#include "GameNetwork/GenOnline/GenOnlinePluginRoles.h"
#include "GameNetwork/GenOnline/GenOnlineLobbyFilter.h"

class GenOnlineSettings
{
public:
	GenOnlineSettings();

	float Camera_GetMinHeight() const { return m_Camera_MinHeight; }
	float Camera_GetMaxHeight_WhenLobbyHost() const { return m_Camera_MaxHeight_LobbyHost; }

	float DetermineCameraMaxHeight();
	bool UsesLocalCameraHeights() const;

	// The keyboard camera rotate and pitch speeds and the keyboard and mouse wheel zoom speeds, value / 100 of camera.rotate_factor,
	// camera.pitch_factor and camera.zoom_factor. The camera code multiplies them by SCROLL_MULTIPLIER.
	float Camera_GetRotateFactor() const { return GenOnlineClientOptions::CameraFactorToReal(m_Camera_RotateFactor); }
	float Camera_GetPitchFactor() const { return GenOnlineClientOptions::CameraFactorToReal(m_Camera_PitchFactor); }
	float Camera_GetZoomFactor() const { return GenOnlineClientOptions::CameraFactorToReal(m_Camera_ZoomFactor); }

	// The Options menu assigns the camera factors, the observer notifications, the render settings, the chat fade time and the friend
	// notifications and then saves them once with SaveAll.
	void Camera_SetFactors(int rotate, int pitch, int zoom)
	{
		m_Camera_RotateFactor = GenOnlineClientOptions::ClampCameraFactor(rotate);
		m_Camera_PitchFactor = GenOnlineClientOptions::ClampCameraFactor(pitch);
		m_Camera_ZoomFactor = GenOnlineClientOptions::ClampCameraFactor(zoom);
	}
	void Observer_SetNotifications(bool specialPowerUsage, bool specialPowerPurchase, bool milestone)
	{
		m_Observer_NotificationSpecialPowerUsage = specialPowerUsage;
		m_Observer_NotificationSpecialPowerPurchase = specialPowerPurchase;
		m_Observer_NotificationMilestone = milestone;
	}
	void Graphics_SetAdaptiveQuality(bool enabled) { m_Render_AdaptiveQuality = enabled; }
	void Graphics_SetSuperweaponEffects(bool enabled) { m_Render_SuperweaponEffects = enabled; }
	void Graphics_SetSunShadows(bool enabled) { m_Render_SunShadows = enabled; }
	void Graphics_SetFxaa(bool enabled) { m_Render_Fxaa = enabled; }
	void Graphics_SetSharpen(bool enabled) { m_Render_Sharpen = enabled; }
	void Chat_SetLifeSeconds(int seconds) { m_Chat_LifeSeconds = std::max<int>(seconds, 10); }
	void Social_SetFriendComesOnline(bool menus, bool gameplay) { m_Social_Notification_FriendComesOnline_Menus = menus; m_Social_Notification_FriendComesOnline_Gameplay = gameplay; }
	void Social_SetFriendGoesOffline(bool menus, bool gameplay) { m_Social_Notification_FriendGoesOffline_Menus = menus; m_Social_Notification_FriendGoesOffline_Gameplay = gameplay; }
	void Social_SetPlayerAcceptsRequest(bool menus, bool gameplay) { m_Social_Notification_PlayerAcceptsRequest_Menus = menus; m_Social_Notification_PlayerAcceptsRequest_Gameplay = gameplay; }
	void Social_SetPlayerSendsRequest(bool menus, bool gameplay) { m_Social_Notification_PlayerSendsRequest_Menus = menus; m_Social_Notification_PlayerSendsRequest_Gameplay = gameplay; }
	bool SaveAll() { return Save(); }

	// display.windowed of settings.client.json, absent until the Options menu saves a choice, so GameData.ini decides until then.
	bool Display_HasWindowed() const { return m_Display_HasWindowed; }
	bool Display_Windowed() const { return m_Display_Windowed; }
	void Display_SetWindowed(bool windowed) { m_Display_HasWindowed = true; m_Display_Windowed = windowed; }
	// TRUE when -win or -fullscreen is on the command line, which wins over display.windowed.
	static bool Display_CommandLineChoosesMode();
	// The view a match starts with, saved by the camera menu.
	const GenOnlineClientOptions::CameraDefaultView& Camera_GetDefaultView() const { return m_Camera_DefaultView; }
	void Camera_SetDefaultView(float height, float pitchDegrees, float angleDegrees);

	// TRUE for Miles audio with Bink movies instead of OpenAL with FFmpeg movies, in builds that have both.
	bool Media_UseLegacy() const { return m_Media_Legacy; }

	int Observer_GetStatsFontSize() const { return m_Observer_StatsFontSize; }
	int Observer_GetNotificationFontSize() const { return m_Observer_NotificationFontSize; }
	bool Observer_NotificationSpecialPowerUsage() const { return m_Observer_NotificationSpecialPowerUsage; }
	bool Observer_NotificationSpecialPowerPurchase() const { return m_Observer_NotificationSpecialPowerPurchase; }
	bool Observer_NotificationMilestone() const { return m_Observer_NotificationMilestone; }
	// The font sizes are clamped to 0 to 15 and saved to settings.client.json.
	void Observer_SetStatsFontSize(int fontSize);
	void Observer_SetNotificationFontSize(int fontSize);

	void Graphics_SetFPS(int fpsLimit, bool bLimitFramerate)
	{
		m_Render_FramerateLimit_FPSVal = fpsLimit;
		m_Render_LimitFramerate = bLimitFramerate;
		Save();
	}

	void Save_Camera_MaxHeight_WhenLobbyHost(float maxHeight)
	{
		if (maxHeight >= GENONLINE_MIN_LOBBY_CAMERA_ZOOM && maxHeight <= GENONLINE_MAX_LOBBY_CAMERA_ZOOM)
		{
			m_Camera_MaxHeight_LobbyHost = maxHeight;
			Save();
		}
	}

	bool Graphics_LimitFramerate() const { return m_Render_LimitFramerate; }
	// render.backend is "d3d9ex" for the linked D3D9Ex translation layer or "d3d8" for the system d3d8.dll, read once at startup.
	bool Render_UseD3D9Ex() const { return m_Render_Backend != "d3d8"; }
	// render.fullscreen_mode is "borderless" for a borderless window over the monitor or "exclusive", and only the D3D9Ex backend has borderless.
	bool Render_UseBorderless() const { return m_Render_FullscreenMode != "exclusive"; }
	void Render_SetBorderless(bool borderless) { m_Render_FullscreenMode = borderless ? "borderless" : "exclusive"; }
	bool Graphics_AdaptiveQuality() const { return m_Render_AdaptiveQuality; }
	// The bgfx superweapon effects change the look of the original game, so they are off unless the player turns them on.
	bool Graphics_SuperweaponEffects() const { return m_Render_SuperweaponEffects; }
	bool Graphics_SunShadows() const { return m_Render_SunShadows; }
	// D3D9Ex draws the scene with no post filter, so the bgfx FXAA and sharpen passes are off unless the player turns them on.
	bool Graphics_Fxaa() const { return m_Render_Fxaa; }
	bool Graphics_Sharpen() const { return m_Render_Sharpen; }
	bool Graphics_VSync() const { return m_Render_VSync; }
	void Graphics_SetVSync(bool vsync) { m_Render_VSync = vsync; }
	int Graphics_GetFPSLimit() const
	{
		if (!m_Render_LimitFramerate)
		{
			return 1000000;
		}

		return m_Render_FramerateLimit_FPSVal;
	}

	// The plugins list in settings.client.json, empty when no plugin DLL loads and GenOnline Anti-Cheat is the anticheat.
	const std::vector<GenOnlinePluginRoles::PluginEntry>& GetPlugins() const { return m_Plugins; }
	bool Social_Notifications_FriendComesOnline_Menus() { return m_Social_Notification_FriendComesOnline_Menus; }
	bool Social_Notifications_FriendComesOnline_Gameplay() { return m_Social_Notification_FriendComesOnline_Gameplay; }
	bool Social_Notifications_FriendGoesOffline_Menus() { return m_Social_Notification_FriendGoesOffline_Menus; }
	bool Social_Notifications_FriendGoesOffline_Gameplay() { return m_Social_Notification_FriendGoesOffline_Gameplay; }
	bool Social_Notifications_PlayerAcceptsRequest_Menus() { return m_Social_Notification_PlayerAcceptsRequest_Menus; }
	bool Social_Notifications_PlayerAcceptsRequest_Gameplay() { return m_Social_Notification_PlayerAcceptsRequest_Gameplay; }
    bool Social_Notifications_PlayerSendsRequest_Menus() { return m_Social_Notification_PlayerSendsRequest_Menus; }
    bool Social_Notifications_PlayerSendsRequest_Gameplay() { return m_Social_Notification_PlayerSendsRequest_Gameplay; }
	// "online", "idle", "do_not_disturb" or "invisible", saved to settings.client.json. An unknown value is ignored.
	const std::string& Social_PresenceStatus() const { return m_Social_PresenceStatus; }
	void Social_SetPresenceStatus(const std::string& status);
	// The top left corner of the communicator window the player dragged it to, -1 for both while it was never moved.
	int Social_CommunicatorX() const { return m_Social_CommunicatorX; }
	int Social_CommunicatorY() const { return m_Social_CommunicatorY; }
	void Social_SetCommunicatorPosition(int x, int y);
	// The order of the conversation list: 0 newest activity first, 1 online players first, 2 by name.
	int Social_ConversationSort() const { return m_Social_ConversationSort; }
	void Social_SetConversationSort(int sort);
	// The lobby dock layout as JSON text, empty while the player never changed it.
	const std::string& Lobby_Layout() const { return m_Lobby_Layout; }
	void Lobby_SetLayout(const std::string& layout);
	// The Filters menu toggles over the custom game list.
	const GenOnlineLobbyFilter& Lobby_Filter() const { return m_Lobby_Filter; }
	void Lobby_SetFilter(const GenOnlineLobbyFilter& filter);


	// Debug mode turns on verbose logs and full crash dumps.
	bool Debug_Enabled() const { return m_bDebugMode; }
	bool GetStatsExport() const { return m_bStatsExport; }
	// True when the game serves the local API pipe to caster overlays and stats tools. Off by default.
	bool GetLocalApiEnabled() const { return m_bLocalApiEnabled; }

	int GetChatLifeSeconds() const { return std::max<int>(m_Chat_LifeSeconds, 10); }
	// chat.filter_level of settings.client.json, standard when the key is missing or invalid.
	GenOnlineChatFilterList::Level Chat_FilterLevel() const { return m_Chat_FilterLevel; }
	void Chat_SetFilterLevel(GenOnlineChatFilterList::Level level)
	{
		if (level != m_Chat_FilterLevel)
		{
			m_Chat_FilterLevel = level;
			Save();
		}
	}
	// Whether player names show the staff badge and the clan tag, on by default.
	bool Chat_ShowStaffBadges() const { return m_Chat_ShowStaffBadges; }
	bool Chat_ShowClanTags() const { return m_Chat_ShowClanTags; }
	void Chat_SetShowStaffBadges(bool show)
	{
		if (show != m_Chat_ShowStaffBadges)
		{
			m_Chat_ShowStaffBadges = show;
			Save();
		}
	}
	// Whether staff read a translated chat line in English with the original in its tooltip, off by default.
	bool Chat_ReplaceWithTranslation() const { return m_Chat_ReplaceWithTranslation; }
	void Chat_SetShowClanTags(bool show)
	{
		if (show != m_Chat_ShowClanTags)
		{
			m_Chat_ShowClanTags = show;
			Save();
		}
	}

	void Initialize()
	{
		m_bInitialized = true;
		Load();
	}

	// GenOnline @feature arcticdolphin 08/11/2026 Map select favourites, keyed by the lowercased portable map path.
	bool Maps_IsFavourite(const std::string& portableMapPath) const;
	void Maps_SetFavourite(const std::string& portableMapPath, bool bFavourite);
	void Maps_PruneFavourites(const std::set<std::string>& existingPortableMapPaths); ///< drops the favourites of maps that no longer exist

	// data.include of settings.client.json, the data pack paths with the first one winning. The game only reads it, the launcher writes it.
	bool Data_HasInclude() const { return m_bDataInclude; }
	const std::vector<std::string>& Data_Include() const { return m_Data_Include; }
	// data.exclude of settings.client.json, the patterns of the loose files and game folder archives that count as not existing.
	const std::vector<std::string>& Data_Exclude() const { return m_Data_Exclude; }

	// data.exclude as patterns for the file system, an entry that is neither absolute nor prefixed with game: or user: counts as relative to the game folder.
	std::vector<std::string> Data_ExcludePaths() const;

	ServiceConnectionSettings Network_GetConnectionSettings() const { std::lock_guard<std::mutex> lock(m_NetworkMutex); return m_ConnectionSettings; }
	bool Network_SaveWindowsLogin(bool windowsLogin);
	bool Network_SaveConnectionSettings(const ServiceConnectionSettings& settings, std::string& error);

private:
	void Load(void);
	bool Save();

private:
	const float m_Camera_MinHeight_default = 100.f;
	float m_Camera_MinHeight = m_Camera_MinHeight_default;

	float m_Camera_MaxHeight_LobbyHost = GENONLINE_DEFAULT_LOBBY_CAMERA_ZOOM;
#ifdef __APPLE__
	float m_Camera_MaxHeight_Local = GENONLINE_DEFAULT_LOBBY_CAMERA_ZOOM;
#endif
	int m_Camera_RotateFactor = GenOnlineClientOptions::CameraFactorDefault;
	int m_Camera_PitchFactor = GenOnlineClientOptions::CameraFactorDefault;
	int m_Camera_ZoomFactor = GenOnlineClientOptions::CameraFactorDefault;
	GenOnlineClientOptions::CameraDefaultView m_Camera_DefaultView;

	bool m_Media_Legacy = GenOnlineClientOptions::LegacyMediaDefault;

	bool m_Display_HasWindowed = false;
	bool m_Display_Windowed = false;

	int m_Observer_StatsFontSize = GenOnlineClientOptions::ObserverStatsFontSizeDefault;
	int m_Observer_NotificationFontSize = GenOnlineClientOptions::ObserverNotificationFontSizeDefault;
	bool m_Observer_NotificationSpecialPowerUsage = GenOnlineClientOptions::ObserverNotificationDefault;
	bool m_Observer_NotificationSpecialPowerPurchase = GenOnlineClientOptions::ObserverNotificationDefault;
	bool m_Observer_NotificationMilestone = GenOnlineClientOptions::ObserverNotificationDefault;

	bool m_bInitialized = false;

	bool m_bDebugMode = false;
	bool m_bStatsExport = false;
	bool m_bLocalApiEnabled = false;

	bool m_Render_LimitFramerate = true;
	bool m_Render_AdaptiveQuality = true;
	bool m_Render_SuperweaponEffects = false;
	bool m_Render_SunShadows = false;
	bool m_Render_Fxaa = false;
	bool m_Render_Sharpen = false;
	bool m_Render_VSync = GenOnlineClientOptions::VSyncDefault;
	int m_Render_FramerateLimit_FPSVal = 60;
	std::string m_Render_Backend = "d3d9ex";
	std::string m_Render_FullscreenMode = "borderless";
	int m_Chat_LifeSeconds = 30;
	GenOnlineChatFilterList::Level m_Chat_FilterLevel = GenOnlineChatFilterList::Level::Standard;
	bool m_Chat_ShowStaffBadges = true;
	bool m_Chat_ReplaceWithTranslation = false;
	bool m_Chat_ShowClanTags = true;

	bool m_Social_Notification_FriendComesOnline_Menus = true;
	bool m_Social_Notification_FriendComesOnline_Gameplay = true;
	bool m_Social_Notification_FriendGoesOffline_Menus = true;
	bool m_Social_Notification_FriendGoesOffline_Gameplay = true;
	bool m_Social_Notification_PlayerAcceptsRequest_Menus = true;
	bool m_Social_Notification_PlayerAcceptsRequest_Gameplay = true;
	bool m_Social_Notification_PlayerSendsRequest_Menus = true;
	bool m_Social_Notification_PlayerSendsRequest_Gameplay = true;
	std::string m_Social_PresenceStatus = "online";
	int m_Social_CommunicatorX = -1;
	int m_Social_CommunicatorY = -1;
	int m_Social_ConversationSort = 0;
	std::string m_Lobby_Layout;
	GenOnlineLobbyFilter m_Lobby_Filter;

	std::set<std::string> m_Maps_Favourites;

	bool m_bDataInclude = false;
	std::vector<std::string> m_Data_Include;
	std::vector<std::string> m_Data_Exclude;

	std::vector<GenOnlinePluginRoles::PluginEntry> m_Plugins;

	mutable std::mutex m_NetworkMutex;
	ServiceConnectionSettings m_ConnectionSettings;
	// keeps keys this build does not know when a setting is saved mid-session
	std::string m_PreservedJSON = "{}";
	// the merged settings overlays of this launch, whose keys every save leaves out
	std::string m_OverlayKeysJSON = "{}";
	// %LOCALAPPDATA%\genonline\settings.client.json, written only when it exists with a schema_version this client knows
	std::wstring m_ClientFilePath;
	bool m_bClientFileWritable = false;
};
