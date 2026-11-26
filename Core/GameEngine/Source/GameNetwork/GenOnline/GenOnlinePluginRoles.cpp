#include "GameNetwork/GenOnline/GenOnlinePluginRoles.h"
#include "../json.hpp"
#include <algorithm>
#include <cstddef>

namespace GenOnlinePluginRoles
{
PluginList ParseList(const std::string& pluginsJson)
{
	PluginList list;
	const nlohmann::json root = nlohmann::json::parse(pluginsJson, nullptr, false);
	if (root.is_discarded())
	{
		list.warnings.push_back("the value is not valid JSON, no plugin loads");
		return list;
	}

	if (root.is_object())
	{
		list.warnings.push_back("the object form with anticheat, transport and settings is no longer read, use a list of plugin objects, no plugin loads");
		return list;
	}

	if (!root.is_array())
	{
		list.warnings.push_back("the value is not a list of plugin objects, no plugin loads");
		return list;
	}

	for (const nlohmann::json& item : root)
	{
		if (!item.is_object() || !item.contains("name") || !item["name"].is_string() || item["name"].get<std::string>().empty())
		{
			list.warnings.push_back("an entry without a plugin name is ignored");
			continue;
		}

		PluginEntry entry;
		entry.name = item["name"].get<std::string>();
		const bool bDuplicate = std::any_of(list.entries.begin(), list.entries.end(), [&](const PluginEntry& other) { return other.name == entry.name; });
		if (bDuplicate)
		{
			list.warnings.push_back("the plugin " + entry.name + " is listed more than once, the first entry wins");
			continue;
		}

		nlohmann::json settings = nlohmann::json::object();
		for (auto it = item.begin(); it != item.end(); ++it)
		{
			if (it.key() == "anticheat")
			{
				entry.bAnticheat = it.value().is_boolean() && it.value().get<bool>();
			}
			else if (it.key() == "transport")
			{
				entry.bTransport = it.value().is_boolean() && it.value().get<bool>();
			}
			else if (it.key() != "name")
			{
				settings[it.key()] = it.value();
			}
		}
		entry.settingsJson = settings.dump();
		list.entries.push_back(std::move(entry));
	}
	return list;
}

std::string ToJson(const std::vector<PluginEntry>& entries)
{
	nlohmann::json list = nlohmann::json::array();
	for (const PluginEntry& entry : entries)
	{
		nlohmann::json item = nlohmann::json::parse(entry.settingsJson, nullptr, false);
		if (!item.is_object())
		{
			item = nlohmann::json::object();
		}
		item["name"] = entry.name;
		item["anticheat"] = entry.bAnticheat;
		item["transport"] = entry.bTransport;
		list.push_back(std::move(item));
	}
	return list.dump();
}

Selection Select(const std::vector<PluginEntry>& entries)
{
	Selection selection;

	const PluginEntry* chosen = nullptr;
	for (const PluginEntry& entry : entries)
	{
		if (entry.bAnticheat)
		{
			chosen = &entry;
			break;
		}
	}

	// Without an external anticheat the first transport plugin loads for its transport only.
	if (chosen == nullptr)
	{
		for (const PluginEntry& entry : entries)
		{
			if (entry.bTransport)
			{
				chosen = &entry;
				break;
			}
		}
	}

	if (chosen == nullptr)
	{
		return selection;
	}

	selection.pluginName = chosen->name;
	selection.settingsJson = chosen->settingsJson;
	selection.bAnticheat = chosen->bAnticheat;
	// An anticheat plugin always carries the transport, while a transport plugin needs no anticheat.
	selection.bTransport = chosen->bTransport || chosen->bAnticheat;

	for (const PluginEntry& entry : entries)
	{
		if (entry.bTransport && &entry != chosen)
		{
			selection.skippedTransports.push_back(entry.name);
		}
	}

	return selection;
}

uint32_t GetEnabledCapabilities(const Selection& selection)
{
	if (selection.pluginName.empty())
	{
		return 0;
	}

	uint32_t capabilities = GENONLINE_PLUGIN_CAP_LINKED_ACCOUNT;
	if (selection.bAnticheat)
	{
		capabilities |= GENONLINE_PLUGIN_CAP_ANTICHEAT;
	}

	if (selection.bTransport)
	{
		capabilities |= GENONLINE_PLUGIN_CAP_TRANSPORT;
	}

	return capabilities;
}

bool DoesPluginTrackPeersOnly(const Selection& selection)
{
	return !selection.pluginName.empty() && !selection.bAnticheat && selection.bTransport;
}

bool DoesLoadFailureBlockOnline(const Selection& selection)
{
	return !selection.pluginName.empty() && selection.bAnticheat;
}

bool DoesTransportNameSenders(const GenOnlinePluginTransportApi& transport)
{
	const size_t requiredSize = offsetof(GenOnlinePluginTransportApi, ReceivePacketFrom) + sizeof(transport.ReceivePacketFrom);
	return transport.structSize >= requiredSize && transport.ReceivePacketFrom != nullptr;
}

bool DoesTransportLossFailLoad(const Selection& selection)
{
	return !selection.pluginName.empty() && !selection.bAnticheat && selection.bTransport;
}
}
