#include <gtest/gtest.h>

#include "Common/GameDefines.h"
#include "Common/GameType.h"
#include "Lib/ICoord2D.h"
#include "GameLogic/Pathfinder/GenOnlineQuickPathRule.h"

#if defined(GENONLINE)
namespace
{

const PathfindCell::CellType AllCellTypes[] =
{
	PathfindCell::CELL_CLEAR,
	PathfindCell::CELL_WATER,
	PathfindCell::CELL_CLIFF,
	PathfindCell::CELL_RUBBLE,
	PathfindCell::CELL_OBSTACLE,
	PathfindCell::CELL_BRIDGE_IMPASSABLE,
	PathfindCell::CELL_IMPASSABLE,
};

// A fire wall segment collides with nothing and may start inside the structure the flame hit.
TEST(GenOnlineQuickPathRule, ObjectWithoutCollisionInsideStructureTakesQuickPath)
{
	EXPECT_TRUE(GenOnlineUsesQuickPathFromCell(TRUE, PathfindCell::CELL_OBSTACLE));
}

// Outside a structure the ground search keeps the object off cliffs and water.
TEST(GenOnlineQuickPathRule, ObjectWithoutCollisionOutsideStructureKeepsGroundSearch)
{
	for (PathfindCell::CellType type : AllCellTypes)
	{
		if (type != PathfindCell::CELL_OBSTACLE)
			EXPECT_FALSE(GenOnlineUsesQuickPathFromCell(TRUE, type)) << (Int)type;
	}
}

// A unit that collides never crosses a structure in a straight line.
TEST(GenOnlineQuickPathRule, CollidingObjectKeepsGroundSearch)
{
	for (PathfindCell::CellType type : AllCellTypes)
		EXPECT_FALSE(GenOnlineUsesQuickPathFromCell(FALSE, type)) << (Int)type;
}

}
#endif
