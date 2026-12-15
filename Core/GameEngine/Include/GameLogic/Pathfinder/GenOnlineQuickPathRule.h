#pragma once

#include "GameLogic/Pathfinder/PathfindCell.h"

// A ground search from inside a structure reaches no goal outside it and expands every reachable cell of the map before it fails.
// An object that collides with nothing may cross the structure, so it takes the straight path instead.
inline Bool GenOnlineUsesQuickPathFromCell(Bool collidesWithNothing, PathfindCell::CellType startCellType)
{
	return collidesWithNothing && startCellType == PathfindCell::CELL_OBSTACLE;
}
