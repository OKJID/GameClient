#include "PreRTS.h"

#include "GameNetwork/GenOnline/GenOnlinePlayableArea.h"

#include <cmath>
#include <set>
#include <vector>

#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/TerrainLogic.h"

namespace
{
	// The name of the polygon trigger that draws the area in a map.
	const char *const AREA_TRIGGER_NAME = "PlayableArea";

	// A jet flies past its target and turns back, so aircraft are stopped only this far outside the area.
	const Real OVERSHOOT = 450.0f;

	// A ground unit found outside the area is put back this far inside the outline.
	const Real INSET = 2.0f * PATHFIND_CELL_SIZE_F;

	std::vector<Coord2D> s_corners;
	ObjectID s_lastSeen = INVALID_ID;
	// Aircraft that were outside the area when they appeared. They arrive from the map edge and leave again.
	std::set<ObjectID> s_free;

	Bool isPlayerAircraft( const Object *obj )
	{
		return obj->isKindOf( KINDOF_AIRCRAFT ) && obj->isKindOf( KINDOF_SELECTABLE );
	}

	// A unit on the ground that a player controls, not one carried by a transport, a parachute or a building.
	Bool isPlayerGroundUnit( const Object *obj )
	{
		return obj->isKindOf( KINDOF_SELECTABLE ) && !obj->isKindOf( KINDOF_AIRCRAFT ) && !obj->isKindOf( KINDOF_STRUCTURE )
			&& !obj->isKindOf( KINDOF_IMMOBILE ) && obj->getContainedBy() == nullptr && !obj->isEffectivelyDead();
	}

	// The point of the outline nearest to a position, and its distance.
	Real nearestOnOutline( Real x, Real y, Coord2D &nearest )
	{
		Real best = -1.0f;
		const size_t count = s_corners.size();
		for( size_t i = 0; i < count; ++i )
		{
			const Coord2D &a = s_corners[i];
			const Coord2D &b = s_corners[( i + 1 ) % count];
			const Real ex = b.x - a.x;
			const Real ey = b.y - a.y;
			const Real lengthSqr = ex * ex + ey * ey;
			Real t = lengthSqr > 0.0f ? ( ( x - a.x ) * ex + ( y - a.y ) * ey ) / lengthSqr : 0.0f;
			t = t < 0.0f ? 0.0f : ( t > 1.0f ? 1.0f : t );
			const Real px = a.x + ex * t;
			const Real py = a.y + ey * t;
			const Real distSqr = ( x - px ) * ( x - px ) + ( y - py ) * ( y - py );
			if( best < 0.0f || distSqr < best )
			{
				best = distSqr;
				nearest.x = px;
				nearest.y = py;
			}
		}
		return best >= 0.0f ? sqrtf( best ) : 0.0f;
	}

	// Moves a position outside the area to the given distance inside the nearest point of the outline, on the ground.
	Bool bringInside( Coord3D &pos, Real inset )
	{
		if( !GenOnlinePlayableArea::isOutside( pos.x, pos.y ) )
			return FALSE;
		Coord2D nearest;
		const Real dist = nearestOnOutline( pos.x, pos.y, nearest );
		if( dist <= 0.0f )
			return FALSE;
		const Real scale = -inset / dist;
		pos.x = nearest.x + ( pos.x - nearest.x ) * scale;
		pos.y = nearest.y + ( pos.y - nearest.y ) * scale;
		if( TheTerrainLogic != nullptr )
			pos.z = TheTerrainLogic->getGroundHeight( pos.x, pos.y );
		return TRUE;
	}

	// Moves a position outside the area to the given distance beyond the nearest point of the outline and keeps its height.
	Bool holdOutside( Coord3D &pos, Real beyond )
	{
		if( !GenOnlinePlayableArea::isOutside( pos.x, pos.y ) )
			return FALSE;
		Coord2D nearest;
		const Real dist = nearestOnOutline( pos.x, pos.y, nearest );
		if( dist <= beyond )
			return FALSE;
		const Real scale = beyond / dist;
		pos.x = nearest.x + ( pos.x - nearest.x ) * scale;
		pos.y = nearest.y + ( pos.y - nearest.y ) * scale;
		return TRUE;
	}
}

void GenOnlinePlayableArea::load()
{
	s_corners.clear();
	s_lastSeen = INVALID_ID;
	s_free.clear();

	for( const PolygonTrigger *trigger = PolygonTrigger::getFirstPolygonTrigger(); trigger != nullptr; trigger = trigger->getNext() )
	{
		if( trigger->isWaterArea() || trigger->getNumPoints() < 3 || trigger->getTriggerName().compareNoCase( AREA_TRIGGER_NAME ) != 0 )
			continue;
		for( Int i = 0; i < trigger->getNumPoints(); ++i )
		{
			const ICoord3D *point = trigger->getPoint( i );
			Coord2D corner;
			corner.x = (Real)point->x;
			corner.y = (Real)point->y;
			s_corners.push_back( corner );
		}
		return;
	}
}

Bool GenOnlinePlayableArea::isActive()
{
	return !s_corners.empty();
}

Bool GenOnlinePlayableArea::isOutside( Real x, Real y )
{
	if( s_corners.empty() )
		return FALSE;
	// even-odd rule on the outline
	Bool inside = FALSE;
	const size_t count = s_corners.size();
	for( size_t i = 0, j = count - 1; i < count; j = i++ )
	{
		const Coord2D &a = s_corners[i];
		const Coord2D &b = s_corners[j];
		if( ( a.y > y ) != ( b.y > y ) && x < ( b.x - a.x ) * ( y - a.y ) / ( b.y - a.y ) + a.x )
			inside = !inside;
	}
	return !inside;
}

Bool GenOnlinePlayableArea::isCellOutside( Int cellX, Int cellY )
{
	return isOutside( ( cellX + 0.5f ) * PATHFIND_CELL_SIZE_F, ( cellY + 0.5f ) * PATHFIND_CELL_SIZE_F );
}

void GenOnlinePlayableArea::clampDestination( const Object *obj, Coord3D &pos )
{
	if( s_corners.empty() || obj == nullptr || !isPlayerAircraft( obj ) || s_free.count( obj->getID() ) != 0 )
		return;
	holdOutside( pos, 0.0f );
}

void GenOnlinePlayableArea::update()
{
	if( s_corners.empty() || TheGameLogic == nullptr )
		return;

	ObjectID newest = s_lastSeen;
	for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{
		// a transport that unloads past the edge or a push can leave a ground unit outside, where no path leads back
		if( isPlayerGroundUnit( obj ) )
		{
			Coord3D pos = *obj->getPosition();
			if( bringInside( pos, INSET ) )
				obj->setPosition( &pos );
			continue;
		}
		if( !isPlayerAircraft( obj ) )
			continue;

		const ObjectID id = obj->getID();
		const Coord3D *at = obj->getPosition();
		if( id > s_lastSeen )
		{
			if( id > newest )
				newest = id;
			if( isOutside( at->x, at->y ) )
				s_free.insert( id );
			continue;
		}

		if( s_free.count( id ) != 0 )
			continue;

		Coord3D pos = *at;
		if( holdOutside( pos, OVERSHOOT ) )
			obj->setPosition( &pos );
	}
	s_lastSeen = newest;
}
