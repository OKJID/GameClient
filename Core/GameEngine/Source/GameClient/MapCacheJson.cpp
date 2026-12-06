/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#if defined(GENONLINE)

#include "Common/FileSystem.h"
#include "Common/GameState.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameClient/MapCacheJson.h"
#include "GameClient/MapPreviewIcons.h"
#include "GameClient/MapUtil.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/GenOnline/GenOnlineClientFile.h"
#include "GameNetwork/GenOnline/json.hpp"

#include <math.h>
#include <stdio.h>
#include <string>

typedef nlohmann::ordered_json MapCacheJsonDoc;

typedef std::map<AsciiString, MapMetaData> MapCacheJsonEntryMap;

static MapCacheJsonEntryMap s_entries; ///< maps read from the file or parsed, keyed by the MapCache key
static std::set<AsciiString> s_unreadableMaps; ///< maps the lazy parse failed on, not retried this session
static Bool s_isLoaded = FALSE;
static Bool s_isDirty = FALSE;

static const char *const s_fileName = "mapcache.json";

//-------------------------------------------------------------------------------------------------
static AsciiString getMapCacheJsonPath( const MapCache &cache )
{
	const std::string clientPath = GenOnlineClientFile::GameFile(s_fileName);
	if (!clientPath.empty())
		return AsciiString(clientPath.c_str());
	AsciiString path = cache.getUserMapDir();
	path.concat('\\');
	path.concat(s_fileName);
	return path;
}

//-------------------------------------------------------------------------------------------------
// Map paths are ANSI bytes. Store bytes above 127 as the matching Latin-1 code points so the JSON stays valid UTF-8.
static std::string toJsonString( const AsciiString &text )
{
	std::string out;
	for (const char *c = text.str(); *c; ++c)
	{
		const unsigned char b = (unsigned char)*c;
		if (b < 0x80)
		{
			out += (char)b;
		}
		else
		{
			out += (char)(0xC0 | (b >> 6));
			out += (char)(0x80 | (b & 0x3F));
		}
	}
	return out;
}

//-------------------------------------------------------------------------------------------------
static AsciiString fromJsonString( const std::string &text )
{
	std::string out;
	std::string::size_type i = 0;
	while (i < text.size())
	{
		const unsigned char b = (unsigned char)text[i];
		if (b < 0x80)
		{
			out += (char)b;
			++i;
		}
		else if ((b & 0xE0) == 0xC0 && i + 1 < text.size())
		{
			const unsigned int codePoint = ((b & 0x1F) << 6) | ((unsigned char)text[i + 1] & 0x3F);
			out += codePoint <= 0xFF ? (char)codePoint : '?';
			i += 2;
		}
		else
		{
			out += '?';
			++i;
			while (i < text.size() && ((unsigned char)text[i] & 0xC0) == 0x80)
				++i;
		}
	}
	return AsciiString(out.c_str());
}

//-------------------------------------------------------------------------------------------------
static double roundPosition( Real value )
{
	return floor(value * 100.0 + 0.5) / 100.0;
}

//-------------------------------------------------------------------------------------------------
// Only maps under the standard and user map folders have a portable path.
static Bool isCacheablePath( const AsciiString &mapKey, const AsciiString &mapDir, const AsciiString &userMapDir )
{
	return mapKey.startsWithNoCase(mapDir) || mapKey.startsWithNoCase(userMapDir);
}

//-------------------------------------------------------------------------------------------------
static AsciiString portablePathToMapKey( const AsciiString &portablePath )
{
	// portableMapPathToRealMapPath asserts on other prefixes
	if (!portablePath.startsWithNoCase("Maps\\") && !portablePath.startsWithNoCase("UserData\\Maps\\"))
		return AsciiString::TheEmptyString;
	AsciiString mapKey = TheGameState->portableMapPathToRealMapPath(portablePath);
	mapKey.toLower();
	return mapKey;
}

//-------------------------------------------------------------------------------------------------
static void readObjects( const MapCacheJsonDoc &list, MapTypedObjectVector &outObjects )
{
	MapCacheJsonDoc::const_iterator it = list.begin();
	for (; it != list.end(); ++it)
	{
		const MapCacheJsonDoc &item = *it;
		MapTypedObject obj;
		obj.m_templateName = fromJsonString(item.at("template").get<std::string>());
		obj.m_isTech = item.at("kind").get<std::string>() == "tech";
		obj.m_category = fromJsonString(item.value("category", std::string()));
		obj.m_pos.x = item.at("x").get<Real>();
		obj.m_pos.y = item.at("y").get<Real>();
		obj.m_pos.z = 0.0f;

		// the icon table may have changed since the file was written
		const ThingTemplate *thingTemplate = TheThingFactory != nullptr ? TheThingFactory->findTemplate(obj.m_templateName, FALSE) : nullptr;
		if (thingTemplate != nullptr)
			obj.m_category = resolveMapPreviewCategory(obj.m_templateName, thingTemplate);

		outObjects.push_back(obj);
	}
}

//-------------------------------------------------------------------------------------------------
static void moveBadFileAside( const AsciiString &path )
{
	AsciiString badPath = path;
	badPath.concat(".bad");
	DEBUG_LOG(("MapCacheJson - '%s' is unreadable, moving it to '%s'", path.str(), badPath.str()));
#ifdef _WIN32
	MoveFileExA(path.str(), badPath.str(), MOVEFILE_REPLACE_EXISTING);
#else
	remove(badPath.str());
	rename(path.str(), badPath.str());
#endif
}

//-------------------------------------------------------------------------------------------------
static void loadMapCacheJson( const MapCache &cache )
{
	s_entries.clear();

	const AsciiString path = getMapCacheJsonPath(cache);
	if (path.isEmpty())
		return;
	FILE *fp = fopen(path.str(), "rb");
	if (fp == nullptr)
		return;

	std::string text;
	char buf[4096];
	size_t num;
	while ((num = fread(buf, 1, sizeof(buf), fp)) > 0)
		text.append(buf, num);
	Bool ok = !ferror(fp);
	fclose(fp);

	MapCacheJsonMapVector maps;
	if (!ok || !parseMapCacheJsonText(text, maps))
	{
		moveBadFileAside(path);
		s_isDirty = TRUE;
		return;
	}

	MapCacheJsonMapVector::iterator it = maps.begin();
	for (; it != maps.end(); ++it)
	{
		const AsciiString mapKey = portablePathToMapKey(it->m_portablePath);
		if (mapKey.isEmpty())
			continue;
		it->m_data.m_fileName = mapKey;
		s_entries[mapKey] = it->m_data;
	}
}

//-------------------------------------------------------------------------------------------------
static MapCacheJsonDoc coordToJson( const Coord3D &pos )
{
	MapCacheJsonDoc item;
	item["x"] = roundPosition(pos.x);
	item["y"] = roundPosition(pos.y);
	item["z"] = roundPosition(pos.z);
	return item;
}

//-------------------------------------------------------------------------------------------------
static Coord3D coordFromJson( const MapCacheJsonDoc &item )
{
	Coord3D pos;
	pos.x = item.at("x").get<Real>();
	pos.y = item.at("y").get<Real>();
	pos.z = item.at("z").get<Real>();
	return pos;
}

//-------------------------------------------------------------------------------------------------
static MapCacheJsonDoc coordsToJson( const Coord3DList &positions )
{
	MapCacheJsonDoc list = MapCacheJsonDoc::array();
	Coord3DList::const_iterator it = positions.begin();
	for (; it != positions.end(); ++it)
		list.push_back(coordToJson(*it));
	return list;
}

//-------------------------------------------------------------------------------------------------
static void coordsFromJson( const MapCacheJsonDoc &list, Coord3DList &outPositions )
{
	MapCacheJsonDoc::const_iterator it = list.begin();
	for (; it != list.end(); ++it)
		outPositions.push_back(coordFromJson(*it));
}

//-------------------------------------------------------------------------------------------------
static MapCacheJsonDoc objectsToJson( const MapTypedObjectVector &objects )
{
	MapCacheJsonDoc list = MapCacheJsonDoc::array();
	MapTypedObjectVector::const_iterator it = objects.begin();
	for (; it != objects.end(); ++it)
	{
		MapCacheJsonDoc item;
		item["template"] = toJsonString(it->m_templateName);
		item["kind"] = it->m_isTech ? "tech" : "supply";
		item["category"] = toJsonString(it->m_category);
		item["x"] = roundPosition(it->m_pos.x);
		item["y"] = roundPosition(it->m_pos.y);
		list.push_back(item);
	}
	return list;
}

//-------------------------------------------------------------------------------------------------
static MapCacheJsonDoc mapToJson( const MapCacheJsonMap &map )
{
	const MapMetaData &md = map.m_data;
	MapCacheJsonDoc entry;
	entry["path"] = toJsonString(map.m_portablePath);
	entry["fileSize"] = md.m_filesize;
	entry["crc"] = md.m_CRC;
	entry["timestampLo"] = md.m_timestamp.m_lowTimeStamp;
	entry["timestampHi"] = md.m_timestamp.m_highTimeStamp;
	entry["official"] = md.m_isOfficial ? true : false;
	entry["multiplayer"] = md.m_isMultiplayer ? true : false;
	entry["players"] = md.m_numPlayers;
	entry["nameLookupTag"] = toJsonString(md.m_nameLookupTag);

	MapCacheJsonDoc extent;
	extent["min"] = coordToJson(md.m_extent.lo);
	extent["max"] = coordToJson(md.m_extent.hi);
	entry["extent"] = extent;

	MapCacheJsonDoc waypoints = MapCacheJsonDoc::object();
	WaypointMap::const_iterator wpIt = md.m_waypoints.begin();
	for (; wpIt != md.m_waypoints.end(); ++wpIt)
		waypoints[toJsonString(wpIt->first)] = coordToJson(wpIt->second);
	entry["waypoints"] = waypoints;

	entry["supplyPositions"] = coordsToJson(md.m_supplyPositions);
	entry["techPositions"] = coordsToJson(md.m_techPositions);

	// maps never parsed for their types have no "objects" yet
	if (md.m_typedObjects.m_isKnown)
		entry["objects"] = objectsToJson(md.m_typedObjects.m_objects);

	return entry;
}

//-------------------------------------------------------------------------------------------------
static MapCacheJsonMap mapFromJson( const MapCacheJsonDoc &item )
{
	MapCacheJsonMap map;
	map.m_portablePath = fromJsonString(item.at("path").get<std::string>());

	MapMetaData &md = map.m_data;
	md.m_filesize = item.at("fileSize").get<UnsignedInt>();
	md.m_CRC = item.at("crc").get<UnsignedInt>();
	md.m_timestamp.m_lowTimeStamp = item.at("timestampLo").get<UnsignedInt>();
	md.m_timestamp.m_highTimeStamp = item.at("timestampHi").get<UnsignedInt>();
	md.m_isOfficial = item.at("official").get<bool>() ? TRUE : FALSE;
	md.m_isMultiplayer = item.at("multiplayer").get<bool>() ? TRUE : FALSE;
	md.m_numPlayers = item.at("players").get<Int>();
	md.m_nameLookupTag = fromJsonString(item.at("nameLookupTag").get<std::string>());
	md.m_doesExist = TRUE;

	const MapCacheJsonDoc &extent = item.at("extent");
	md.m_extent.lo = coordFromJson(extent.at("min"));
	md.m_extent.hi = coordFromJson(extent.at("max"));

	const MapCacheJsonDoc &waypoints = item.at("waypoints");
	MapCacheJsonDoc::const_iterator wpIt = waypoints.begin();
	for (; wpIt != waypoints.end(); ++wpIt)
		md.m_waypoints[fromJsonString(wpIt.key())] = coordFromJson(wpIt.value());
	md.m_waypoints.m_numStartSpots = md.m_numPlayers;

	coordsFromJson(item.at("supplyPositions"), md.m_supplyPositions);
	coordsFromJson(item.at("techPositions"), md.m_techPositions);

	if (item.contains("objects"))
	{
		readObjects(item.at("objects"), md.m_typedObjects.m_objects);
		md.m_typedObjects.m_isKnown = TRUE;
	}
	return map;
}

//-------------------------------------------------------------------------------------------------
std::string mapCacheJsonText( const MapCacheJsonMapVector &maps )
{
	try
	{
		MapCacheJsonDoc root;
		root["version"] = (Int)MAP_CACHE_JSON_VERSION;
		root["generator"] = "Generals Online";
		root["slots"] = (Int)MAX_SLOTS;

		MapCacheJsonDoc list = MapCacheJsonDoc::array();
		MapCacheJsonMapVector::const_iterator it = maps.begin();
		for (; it != maps.end(); ++it)
			list.push_back(mapToJson(*it));
		root["maps"] = list;
		return root.dump();
	}
	catch (...)
	{
		return std::string();
	}
}

//-------------------------------------------------------------------------------------------------
Bool parseMapCacheJsonText( const std::string &text, MapCacheJsonMapVector &outMaps )
{
	outMaps.clear();
	try
	{
		const MapCacheJsonDoc root = MapCacheJsonDoc::parse(text);
		if (root.at("version").get<Int>() != MAP_CACHE_JSON_VERSION)
			return FALSE;

		const MapCacheJsonDoc &maps = root.at("maps");
		if (!maps.is_array())
			return FALSE;

		MapCacheJsonDoc::const_iterator it = maps.begin();
		for (; it != maps.end(); ++it)
			outMaps.push_back(mapFromJson(*it));
		return TRUE;
	}
	catch (...)
	{
		outMaps.clear();
		return FALSE;
	}
}

//-------------------------------------------------------------------------------------------------
static void writeMapCacheJson( MapCache &cache )
{
	const AsciiString mapDir = cache.getMapDir();
	const AsciiString userMapDir = cache.getUserMapDir();

	MapCacheJsonMapVector maps;
	MapCache::const_iterator it = cache.begin();
	for (; it != cache.end(); ++it)
	{
		if (!isCacheablePath(it->first, mapDir, userMapDir))
			continue;
		MapCacheJsonMap map;
		map.m_portablePath = TheGameState->realMapPathToPortableMapPath(it->first);
		map.m_data = it->second;
		maps.push_back(map);
	}

	const std::string text = mapCacheJsonText(maps);
	if (text.empty())
	{
		DEBUG_LOG(("MapCacheJson - could not build the JSON text"));
		return;
	}

	// Write to a temp file and swap it in so a failed write never leaves a truncated mapcache.json
	const AsciiString path = getMapCacheJsonPath(cache);
	if (path.isEmpty())
		return;
	AsciiString tempPath = path;
	tempPath.concat(".tmp");
	FILE *fp = fopen(tempPath.str(), "wb");
	if (fp == nullptr)
	{
		DEBUG_LOG(("MapCacheJson - failed to create '%s'", tempPath.str()));
		return;
	}

	Bool ok = fwrite(text.data(), 1, text.size(), fp) == text.size();
	if (fflush(fp) != 0 || ferror(fp))
		ok = FALSE;
	if (fclose(fp) != 0)
		ok = FALSE;

#ifdef _WIN32
	if (ok && !MoveFileExA(tempPath.str(), path.str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		ok = FALSE;
#else
	if (ok && rename(tempPath.str(), path.str()) != 0)
		ok = FALSE;
#endif
	if (!ok)
	{
		DEBUG_LOG(("MapCacheJson - failed to write '%s'", path.str()));
		remove(tempPath.str());
	}
}

//-------------------------------------------------------------------------------------------------
// Reuse rule: same map path, file size and nonzero CRC. The version was checked on load.
static Bool applyStoredObjects( const AsciiString &mapKey, MapMetaData &md )
{
	MapCacheJsonEntryMap::const_iterator it = s_entries.find(mapKey);
	if (it == s_entries.end() || md.m_CRC == 0 || !it->second.m_typedObjects.m_isKnown)
		return FALSE;
	if (it->second.m_filesize != md.m_filesize || it->second.m_CRC != md.m_CRC)
		return FALSE;

	md.m_typedObjects = it->second.m_typedObjects;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
static void storeMap( const AsciiString &mapKey, const MapMetaData &md )
{
	MapCacheJsonEntryMap::iterator it = s_entries.find(mapKey);
	if (it != s_entries.end() && it->second.m_typedObjects.m_isKnown
		&& it->second.m_filesize == md.m_filesize && it->second.m_CRC == md.m_CRC)
		return;

	s_entries[mapKey] = md;
	s_isDirty = TRUE;
}

//-------------------------------------------------------------------------------------------------
static void loadOnce( const MapCache &cache )
{
	if (s_isLoaded)
		return;
	s_isLoaded = TRUE;
	loadMapCacheJson(cache);
}

//-------------------------------------------------------------------------------------------------
void loadUserMapsFromMapCacheJson( MapCache &cache )
{
	if (TheGameState == nullptr || TheFileSystem == nullptr)
		return;

	loadOnce(cache);

	const AsciiString userMapDir = cache.getUserMapDir();
	MapCacheJsonEntryMap::const_iterator it = s_entries.begin();
	for (; it != s_entries.end(); ++it)
	{
		if (it->first.startsWithNoCase(userMapDir))
			cache[it->first] = it->second;
	}
}

//-------------------------------------------------------------------------------------------------
void markMapCacheJsonDirty()
{
	s_isDirty = TRUE;
}

//-------------------------------------------------------------------------------------------------
void syncMapCacheJson( MapCache &cache )
{
	if (TheGameState == nullptr || TheFileSystem == nullptr)
		return;

	loadOnce(cache);

	const AsciiString mapDir = cache.getMapDir();
	const AsciiString userMapDir = cache.getUserMapDir();

	MapCache::iterator it = cache.begin();
	for (; it != cache.end(); ++it)
	{
		if (!isCacheablePath(it->first, mapDir, userMapDir))
			continue;

		MapMetaData &md = it->second;
		if (md.m_typedObjects.m_isKnown)
			storeMap(it->first, md);
		else
			applyStoredObjects(it->first, md);
	}

	if (s_isDirty)
	{
		s_isDirty = FALSE;
		writeMapCacheJson(cache);
	}
}

//-------------------------------------------------------------------------------------------------
Bool applyMapCacheJsonStarts( MapCache &cache, const AsciiString &mapKey, MapMetaData &md )
{
	if (TheGameState == nullptr || TheFileSystem == nullptr || md.m_CRC == 0)
		return FALSE;

	loadOnce(cache);

	MapCacheJsonEntryMap::const_iterator it = s_entries.find(mapKey);
	if (it == s_entries.end() || it->second.m_filesize != md.m_filesize || it->second.m_CRC != md.m_CRC)
		return FALSE;

	const Int numPlayers = it->second.m_numPlayers;
	if (numPlayers > MAX_SLOTS)
		return FALSE;

	AsciiString waypointName;
	for (Int i = 0; i < numPlayers; ++i)
	{
		waypointName.format("Player_%d_Start", i + 1); // start pos waypoints are 1-based
		WaypointMap::const_iterator wpIt = it->second.m_waypoints.find(waypointName);
		if (wpIt == it->second.m_waypoints.end())
			return FALSE;
		md.m_waypoints[waypointName] = wpIt->second;
	}
	md.m_numPlayers = max(1, numPlayers);
	md.m_isMultiplayer = (md.m_numPlayers >= 2);
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool ensureMapTypedObjects( const AsciiString &mapName )
{
	if (TheMapCache == nullptr || TheGameState == nullptr || TheFileSystem == nullptr || mapName.isEmpty())
		return FALSE;

	AsciiString mapKey = mapName;
	mapKey.toLower();
	MapCache::iterator it = TheMapCache->find(mapKey);
	if (it == TheMapCache->end())
		return FALSE;

	MapMetaData &md = it->second;
	if (md.m_typedObjects.m_isKnown)
		return TRUE;

	loadOnce(*TheMapCache);
	if (applyStoredObjects(mapKey, md))
		return TRUE;

	if (s_unreadableMaps.find(mapKey) != s_unreadableMaps.end())
		return FALSE;

	// never parse a preview map while the game loads its own map
	if (TheGameLogic != nullptr && TheGameLogic->isLoadingMap())
		return FALSE;

	MapTypedObjectVector objects;
	if (!loadMapTypedObjects(it->first, objects))
	{
		DEBUG_LOG(("MapCacheJson - could not read the typed objects of '%s'", mapKey.str()));
		s_unreadableMaps.insert(mapKey);
		return FALSE;
	}

	md.m_typedObjects.m_objects = objects;
	md.m_typedObjects.m_isKnown = TRUE;

	if (isCacheablePath(mapKey, TheMapCache->getMapDir(), TheMapCache->getUserMapDir()))
		storeMap(mapKey, md);

	if (s_isDirty)
	{
		s_isDirty = FALSE;
		writeMapCacheJson(*TheMapCache);
	}
	return TRUE;
}

#endif
