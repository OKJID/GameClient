#pragma once
#include <GenOnlinePluginApi.h>
#include <cstdint>
#include <string>
#include <vector>

// Decides which external plugin DLL the plugin host loads and for which role, from the plugins list of settings.client.json.
namespace GenOnlinePluginRoles
{
	// One object of the plugins list.
	struct PluginEntry
	{
		std::string name;
		bool bAnticheat = false;
		bool bTransport = false;

		// The keys of the object besides name, anticheat and transport as a JSON object. These are the settings of the plugin.
		std::string settingsJson = "{}";
	};

	struct PluginList
	{
		std::vector<PluginEntry> entries;

		// One line per problem found while parsing, for the log.
		std::vector<std::string> warnings;
	};

	// Parses the JSON text of the plugins value. Anything but an array of objects with a name gives an empty list and warnings.
	// A repeated name keeps the first entry. The old object form with anticheat, transport and settings is not read.
	PluginList ParseList(const std::string& pluginsJson);

	// The JSON text of the list in the form that ParseList reads.
	std::string ToJson(const std::vector<PluginEntry>& entries);

	struct Selection
	{
		// Empty when no external plugin loads.
		std::string pluginName;

		// The settings of the plugin as a JSON object.
		std::string settingsJson = "{}";

		// True when the plugin is the anticheat provider. GenOnline Anti-Cheat is the anticheat otherwise.
		bool bAnticheat = false;

		bool bTransport = false;

		// Transport plugins that do not load because the host loads one external plugin.
		std::vector<std::string> skippedTransports;
	};

	// The first plugin with the anticheat role loads with the roles it lists. Without one the first plugin with the transport
	// role loads for its transport only. An empty list selects no plugin, so GenOnline Anti-Cheat is the anticheat.
	Selection Select(const std::vector<PluginEntry>& entries);

	// The GENONLINE_PLUGIN_CAP_ bits that the host passes to the plugin in GenOnlinePluginHostApi.enabledCapabilities.
	uint32_t GetEnabledCapabilities(const Selection& selection);

	// True when the plugin gets the session and peer calls only so that its transport knows its peers. GenOnline Anti-Cheat
	// answers those calls as the anticheat.
	bool DoesPluginTrackPeersOnly(const Selection& selection);

	// True when a plugin that fails to load blocks online play. A transport only plugin that fails leaves the standard connection.
	bool DoesLoadFailureBlockOnline(const Selection& selection);

	// True when the transport table reaches ReceivePacketFrom and fills it, so every packet names its sender. The host uses
	// no other transport.
	bool DoesTransportNameSenders(const GenOnlinePluginTransportApi& transport);

	// True when a plugin that offers no usable transport takes the failed load path. The anticheat plugin keeps its other roles.
	bool DoesTransportLossFailLoad(const Selection& selection);
}
