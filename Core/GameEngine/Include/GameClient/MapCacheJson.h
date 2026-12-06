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

#pragma once

#include "Common/AsciiString.h"
#include "Common/STLTypedefs.h"
#include "GameClient/MapUtil.h"

#include <string>
#include <vector>

#if defined(GENONLINE)

enum { MAP_CACHE_JSON_VERSION = 2 };

/// A map of mapcache.json with its path in the portable Maps\ or UserData\Maps\ form.
struct MapCacheJsonMap
{
	AsciiString m_portablePath;
	MapMetaData m_data;
};
typedef std::vector<MapCacheJsonMap> MapCacheJsonMapVector;

/// Returns an empty text when the maps cannot be written as JSON.
std::string mapCacheJsonText( const MapCacheJsonMapVector &maps );

/// Returns FALSE and no maps when the text is damaged or of another version.
Bool parseMapCacheJsonText( const std::string &text, MapCacheJsonMapVector &outMaps );

/// Adds the user maps of mapcache.json to the cache in place of the user MapCache.ini.
void loadUserMapsFromMapCacheJson( MapCache &cache );

/// The next sync writes mapcache.json even when no typed objects changed.
void markMapCacheJsonDirty();

/// MapCache.ini keeps the retail player limit so retail builds can still read it.
enum { MAP_CACHE_INI_MAX_PLAYERS = 8 };

void syncMapCacheJson( MapCache &cache );

/// Parses the cached map once when mapcache.json has no typed objects for it. Returns TRUE when it has them.
Bool ensureMapTypedObjects( const AsciiString &mapName );

/// Restores the start positions MapCache.ini cannot hold. Returns FALSE when mapcache.json has no current count for the map.
Bool applyMapCacheJsonStarts( MapCache &cache, const AsciiString &mapKey, MapMetaData &md );

#endif
