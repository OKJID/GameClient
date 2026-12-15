#pragma once

#include "Lib/BaseType.h"

class Object;

// A playable area inside the map rectangle, drawn as the polygon trigger named PlayableArea. A map without the trigger
// has no area, and one in WorldBuilder takes any shape the map needs.
// Ground outside the area is impassable for every unit. Aircraft a player controls take no destination outside it
// and are stopped a turn width beyond it.
// Aircraft that enter from outside the area, such as the planes of special powers, cross it freely.
class GenOnlinePlayableArea
{
public:
	static void load();	///< Reads the area of the loaded map and forgets the aircraft of the map before.
	static Bool isActive();
	static Bool isOutside( Real x, Real y );
	static Bool isCellOutside( Int cellX, Int cellY );	///< A pathfind cell, by its middle.
	static void clampDestination( const Object *obj, Coord3D &pos );	///< Moves a destination of an aircraft that stays inside into the area.
	static void update();	///< Stops the aircraft that stay inside a turn width beyond the area, once per logic frame.
};
