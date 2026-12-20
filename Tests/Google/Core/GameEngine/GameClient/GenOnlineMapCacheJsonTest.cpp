#include <gtest/gtest.h>
#include <string>

#include "GameClient/MapCacheJson.h"

namespace
{

Coord3D MakeCoord(Real x, Real y, Real z)
{
	Coord3D pos;
	pos.x = x;
	pos.y = y;
	pos.z = z;
	return pos;
}

MapCacheJsonMap MakeUserMap()
{
	MapCacheJsonMap map;
	map.m_portablePath = "UserData\\Maps\\Caf\xE9 Wars\\Caf\xE9 Wars.map";
	MapMetaData &md = map.m_data;
	md.m_filesize = 123456;
	md.m_CRC = 0xDEADBEEF;
	md.m_timestamp.m_lowTimeStamp = 0x89ABCDEF;
	md.m_timestamp.m_highTimeStamp = 0x01D9F000;
	md.m_isOfficial = FALSE;
	md.m_isMultiplayer = TRUE;
	md.m_numPlayers = 2;
	md.m_nameLookupTag = "MAP:CafeWars";
	md.m_extent.lo = MakeCoord(0.0f, 0.0f, -10.5f);
	md.m_extent.hi = MakeCoord(2400.0f, 1800.25f, 300.0f);
	md.m_waypoints["InitialCameraPosition"] = MakeCoord(1200.0f, 900.0f, 0.0f);
	md.m_waypoints["Player_1_Start"] = MakeCoord(100.5f, 200.25f, 10.0f);
	md.m_waypoints["Player_2_Start"] = MakeCoord(2300.0f, 1600.0f, 12.0f);
	md.m_supplyPositions.push_back(MakeCoord(500.0f, 500.0f, 0.0f));
	md.m_supplyPositions.push_back(MakeCoord(1900.0f, 1300.0f, 0.0f));
	md.m_techPositions.push_back(MakeCoord(1200.0f, 100.0f, 0.0f));

	MapTypedObject obj;
	obj.m_templateName = "SupplyDock";
	obj.m_category = "supply";
	obj.m_isTech = FALSE;
	obj.m_pos = MakeCoord(500.0f, 500.0f, 0.0f);
	md.m_typedObjects.m_objects.push_back(obj);
	md.m_typedObjects.m_isKnown = TRUE;
	return map;
}

void ExpectCoordEq(const Coord3D &a, const Coord3D &b)
{
	EXPECT_FLOAT_EQ(a.x, b.x);
	EXPECT_FLOAT_EQ(a.y, b.y);
	EXPECT_FLOAT_EQ(a.z, b.z);
}

}

TEST(GenOnlineMapCacheJson, KeepsEveryFieldOfAMap)
{
	MapCacheJsonMapVector maps;
	maps.push_back(MakeUserMap());

	MapCacheJsonMapVector read;
	ASSERT_TRUE(parseMapCacheJsonText(mapCacheJsonText(maps), read));
	ASSERT_EQ(read.size(), 1u);

	const MapMetaData &in = maps[0].m_data;
	const MapMetaData &out = read[0].m_data;
	EXPECT_STREQ(read[0].m_portablePath.str(), maps[0].m_portablePath.str());
	EXPECT_EQ(out.m_filesize, in.m_filesize);
	EXPECT_EQ(out.m_CRC, in.m_CRC);
	EXPECT_EQ(out.m_timestamp.m_lowTimeStamp, in.m_timestamp.m_lowTimeStamp);
	EXPECT_EQ(out.m_timestamp.m_highTimeStamp, in.m_timestamp.m_highTimeStamp);
	EXPECT_FALSE(out.m_isOfficial);
	EXPECT_TRUE(out.m_isMultiplayer);
	EXPECT_EQ(out.m_numPlayers, 2);
	EXPECT_TRUE(out.m_doesExist);
	EXPECT_STREQ(out.m_nameLookupTag.str(), "MAP:CafeWars");
	ExpectCoordEq(out.m_extent.lo, in.m_extent.lo);
	ExpectCoordEq(out.m_extent.hi, in.m_extent.hi);

	ASSERT_EQ(out.m_waypoints.size(), 3u);
	WaypointMap::const_iterator it = in.m_waypoints.begin();
	for (; it != in.m_waypoints.end(); ++it)
	{
		WaypointMap::const_iterator found = out.m_waypoints.find(it->first);
		ASSERT_NE(found, out.m_waypoints.end()) << it->first.str();
		ExpectCoordEq(found->second, it->second);
	}

	ASSERT_EQ(out.m_supplyPositions.size(), 2u);
	ExpectCoordEq(out.m_supplyPositions.front(), in.m_supplyPositions.front());
	ExpectCoordEq(out.m_supplyPositions.back(), in.m_supplyPositions.back());
	ASSERT_EQ(out.m_techPositions.size(), 1u);
	ExpectCoordEq(out.m_techPositions.front(), in.m_techPositions.front());

	ASSERT_TRUE(out.m_typedObjects.m_isKnown);
	ASSERT_EQ(out.m_typedObjects.m_objects.size(), 1u);
	EXPECT_STREQ(out.m_typedObjects.m_objects[0].m_templateName.str(), "SupplyDock");
	EXPECT_STREQ(out.m_typedObjects.m_objects[0].m_category.str(), "supply");
	EXPECT_FALSE(out.m_typedObjects.m_objects[0].m_isTech);
}

TEST(GenOnlineMapCacheJson, KeepsAMapWithoutTypedObjectsOrCameraPosition)
{
	MapCacheJsonMap map = MakeUserMap();
	map.m_data.m_waypoints.erase("InitialCameraPosition");
	map.m_data.m_typedObjects = MapTypedObjects();
	MapCacheJsonMapVector maps;
	maps.push_back(map);

	MapCacheJsonMapVector read;
	ASSERT_TRUE(parseMapCacheJsonText(mapCacheJsonText(maps), read));
	ASSERT_EQ(read.size(), 1u);
	EXPECT_FALSE(read[0].m_data.m_typedObjects.m_isKnown);
	EXPECT_EQ(read[0].m_data.m_waypoints.count("InitialCameraPosition"), 0u);
	EXPECT_EQ(read[0].m_data.m_waypoints.size(), 2u);
}

TEST(GenOnlineMapCacheJson, RejectsADamagedFile)
{
	MapCacheJsonMapVector maps;
	maps.push_back(MakeUserMap());
	const std::string text = mapCacheJsonText(maps);
	ASSERT_FALSE(text.empty());

	std::string wrongType = text;
	const std::string::size_type crc = wrongType.find("\"crc\":");
	ASSERT_NE(crc, std::string::npos);
	wrongType.insert(crc + 6, "\"x\",\"crc2\":");

	const std::string damaged[] = {
		std::string(),
		"not json",
		text.substr(0, text.size() / 2),
		"[]",
		"{\"version\":1,\"maps\":[]}",
		"{\"version\":2,\"maps\":{}}",
		"{\"version\":2,\"maps\":[{\"path\":\"UserData\\\\Maps\\\\a\\\\a.map\"}]}",
		"{\"version\":2,\"maps\":[{\"path\":\"\xC3\"}]}",
		wrongType,
	};

	for (size_t i = 0; i < sizeof(damaged) / sizeof(damaged[0]); ++i)
	{
		MapCacheJsonMapVector read;
		read.push_back(MakeUserMap());
		EXPECT_FALSE(parseMapCacheJsonText(damaged[i], read)) << i;
		EXPECT_TRUE(read.empty()) << i;
	}
}
