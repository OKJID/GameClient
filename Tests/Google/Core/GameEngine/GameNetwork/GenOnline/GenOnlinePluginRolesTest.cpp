#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlinePluginRoles.h"

using namespace GenOnlinePluginRoles;

TEST(GenOnlinePluginRoles, ParsesRolesAndDefaultsThemToFalse)
{
	const PluginList list = ParseList(R"([{"name":"a","anticheat":true,"transport":true},{"name":"b"}])");
	ASSERT_EQ(list.entries.size(), 2u);
	EXPECT_EQ(list.entries[0].name, "a");
	EXPECT_TRUE(list.entries[0].bAnticheat);
	EXPECT_TRUE(list.entries[0].bTransport);
	EXPECT_EQ(list.entries[1].name, "b");
	EXPECT_FALSE(list.entries[1].bAnticheat);
	EXPECT_FALSE(list.entries[1].bTransport);
	EXPECT_TRUE(list.warnings.empty());
}

TEST(GenOnlinePluginRoles, CarriesTheOtherKeysAsPluginSettings)
{
	const PluginList list = ParseList(R"([{"name":"a","anticheat":true,"region":"eu","retries":3}])");
	ASSERT_EQ(list.entries.size(), 1u);
	EXPECT_EQ(list.entries[0].settingsJson, R"({"region":"eu","retries":3})");

	const PluginList plain = ParseList(R"([{"name":"a"}])");
	ASSERT_EQ(plain.entries.size(), 1u);
	EXPECT_EQ(plain.entries[0].settingsJson, "{}");
}

TEST(GenOnlinePluginRoles, DuplicateNameKeepsTheFirstEntry)
{
	const PluginList list = ParseList(R"([{"name":"a","transport":true},{"name":"a","anticheat":true}])");
	ASSERT_EQ(list.entries.size(), 1u);
	EXPECT_TRUE(list.entries[0].bTransport);
	EXPECT_FALSE(list.entries[0].bAnticheat);
	EXPECT_EQ(list.warnings.size(), 1u);
}

TEST(GenOnlinePluginRoles, EntriesWithoutAUsableNameAreDropped)
{
	const PluginList list = ParseList(R"([{"anticheat":true},{"name":""},{"name":5},"b",{"name":"ok"}])");
	ASSERT_EQ(list.entries.size(), 1u);
	EXPECT_EQ(list.entries[0].name, "ok");
	EXPECT_EQ(list.warnings.size(), 4u);
}

TEST(GenOnlinePluginRoles, EmptyListOrInvalidTextGivesNoEntries)
{
	EXPECT_TRUE(ParseList("[]").entries.empty());
	EXPECT_TRUE(ParseList("[]").warnings.empty());
	EXPECT_TRUE(ParseList("").entries.empty());
	EXPECT_TRUE(ParseList("not json").entries.empty());
}

TEST(GenOnlinePluginRoles, OldObjectFormIsIgnoredWithOneWarning)
{
	const PluginList list = ParseList(R"({"anticheat":["a"],"transport":["b"],"settings":{"a":{}}})");
	EXPECT_TRUE(list.entries.empty());
	EXPECT_EQ(list.warnings.size(), 1u);
}

TEST(GenOnlinePluginRoles, ToJsonRoundTrips)
{
	const PluginList list = ParseList(R"([{"name":"a","anticheat":true,"region":"eu"},{"name":"b","transport":true}])");
	const PluginList again = ParseList(ToJson(list.entries));
	ASSERT_EQ(again.entries.size(), 2u);
	EXPECT_EQ(again.entries[0].name, "a");
	EXPECT_TRUE(again.entries[0].bAnticheat);
	EXPECT_EQ(again.entries[0].settingsJson, R"({"region":"eu"})");
	EXPECT_TRUE(again.entries[1].bTransport);
	EXPECT_EQ(ToJson(std::vector<PluginEntry>()), "[]");
}

TEST(GenOnlinePluginRoles, EmptyListSelectsNoPlugin)
{
	const Selection selection = Select(std::vector<PluginEntry>());
	EXPECT_TRUE(selection.pluginName.empty());
	EXPECT_EQ(GetEnabledCapabilities(selection), 0u);
}

TEST(GenOnlinePluginRoles, FirstAnticheatPluginWinsTheAnticheatRole)
{
	const PluginList list = ParseList(R"([{"name":"t","transport":true},{"name":"a1","anticheat":true,"region":"eu"},{"name":"a2","anticheat":true}])");
	const Selection selection = Select(list.entries);
	EXPECT_EQ(selection.pluginName, "a1");
	EXPECT_TRUE(selection.bAnticheat);
	// The anticheat plugin always carries its transport, even without the transport flag.
	EXPECT_TRUE(selection.bTransport);
	EXPECT_EQ(selection.settingsJson, R"({"region":"eu"})");
	ASSERT_EQ(selection.skippedTransports.size(), 1u);
	EXPECT_EQ(selection.skippedTransports[0], "t");
}

TEST(GenOnlinePluginRoles, AnticheatPluginKeepsItsTransportWhenListed)
{
	const PluginList list = ParseList(R"([{"name":"a","anticheat":true,"transport":true},{"name":"t","transport":true}])");
	const Selection selection = Select(list.entries);
	EXPECT_EQ(selection.pluginName, "a");
	EXPECT_TRUE(selection.bAnticheat);
	EXPECT_TRUE(selection.bTransport);
	ASSERT_EQ(selection.skippedTransports.size(), 1u);
	EXPECT_EQ(selection.skippedTransports[0], "t");
}

TEST(GenOnlinePluginRoles, WithoutAnticheatTheFirstTransportPluginLoadsForItsTransport)
{
	const PluginList list = ParseList(R"([{"name":"x"},{"name":"t1","transport":true},{"name":"t2","transport":true}])");
	const Selection selection = Select(list.entries);
	EXPECT_EQ(selection.pluginName, "t1");
	EXPECT_FALSE(selection.bAnticheat);
	EXPECT_TRUE(selection.bTransport);
	ASSERT_EQ(selection.skippedTransports.size(), 1u);
	EXPECT_EQ(selection.skippedTransports[0], "t2");
}

TEST(GenOnlinePluginRoles, PluginsWithoutRolesDoNotLoad)
{
	const PluginList list = ParseList(R"([{"name":"x"}])");
	EXPECT_TRUE(Select(list.entries).pluginName.empty());
}

TEST(GenOnlinePluginRoles, LoadedPluginGetsLinkedAccountAndItsRoles)
{
	const PluginList list = ParseList(R"([{"name":"a","anticheat":true}])");
	const uint32_t capabilities = GetEnabledCapabilities(Select(list.entries));
	EXPECT_NE(capabilities & GENONLINE_PLUGIN_CAP_LINKED_ACCOUNT, 0u);
	EXPECT_NE(capabilities & GENONLINE_PLUGIN_CAP_ANTICHEAT, 0u);
	EXPECT_NE(capabilities & GENONLINE_PLUGIN_CAP_TRANSPORT, 0u);
}
