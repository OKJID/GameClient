#include <gtest/gtest.h>

#include "GameClient/GenOnlineLobbyDock.h"

namespace
{
GenOnlineLobbyDockRect Area()
{
	GenOnlineLobbyDockRect area;
	area.left = 0;
	area.top = 0;
	area.right = 706;
	area.bottom = 462;
	return area;
}

GenOnlineLobbyDockPlacement Place(const GenOnlineLobbyDockNode &root)
{
	GenOnlineLobbyDockPlacement placement;
	GenOnlineLobbyDockPlace(root, Area(), 6, placement);
	return placement;
}
}

TEST(GenOnlineLobbyDock, DefaultPutsTheChatAcrossTheBottom)
{
	const GenOnlineLobbyDockPlacement placement = Place(GenOnlineLobbyDockDefault());
	const GenOnlineLobbyDockRect &chat = placement.sections[LOBBY_DOCK_CHAT];
	EXPECT_EQ(chat.left, 0);
	EXPECT_EQ(chat.right, 706);
	EXPECT_EQ(chat.bottom, 462);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_GAMES].top, 0);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_PLAYERS].top, 0);
	EXPECT_LT(placement.sections[LOBBY_DOCK_GAMES].right, placement.sections[LOBBY_DOCK_PLAYERS].left);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_GAMES].bottom + 6, chat.top);
	ASSERT_EQ(placement.splitters.size(), 2u);
	EXPECT_TRUE(placement.splitters[0].stacked);
	EXPECT_FALSE(placement.splitters[1].stacked);
}

TEST(GenOnlineLobbyDock, SplitterDragResizesWithinTheMinimum)
{
	GenOnlineLobbyDockNode root = GenOnlineLobbyDockDefault();
	GenOnlineLobbyDockDragSplitter(root, 0, Area(), 300, 100, 6);
	EXPECT_EQ(Place(root).sections[LOBBY_DOCK_GAMES].bottom, 297);

	// The chat keeps its minimum height when the splitter is dragged past the bottom.
	GenOnlineLobbyDockDragSplitter(root, 0, Area(), 460, 100, 6);
	EXPECT_EQ(Place(root).sections[LOBBY_DOCK_CHAT].height(), 100);

	GenOnlineLobbyDockDragSplitter(root, 1, Area(), 0, 100, 6);
	EXPECT_EQ(Place(root).sections[LOBBY_DOCK_GAMES].width(), 100);
}

TEST(GenOnlineLobbyDock, ZonesSwapInTheMiddleAndDockAtTheEdges)
{
	GenOnlineLobbyDockRect rect;
	rect.right = 100;
	rect.bottom = 100;
	EXPECT_EQ(GenOnlineLobbyDockZone(rect, 50, 50), LOBBY_DOCK_EDGE_CENTER);
	EXPECT_EQ(GenOnlineLobbyDockZone(rect, 5, 50), LOBBY_DOCK_EDGE_LEFT);
	EXPECT_EQ(GenOnlineLobbyDockZone(rect, 95, 40), LOBBY_DOCK_EDGE_RIGHT);
	EXPECT_EQ(GenOnlineLobbyDockZone(rect, 50, 3), LOBBY_DOCK_EDGE_TOP);
	EXPECT_EQ(GenOnlineLobbyDockZone(rect, 40, 98), LOBBY_DOCK_EDGE_BOTTOM);
	EXPECT_EQ(GenOnlineLobbyDockZone(rect, 150, 50), LOBBY_DOCK_EDGE_NONE);

	EXPECT_EQ(GenOnlineLobbyDockOuterZone(Area(), 3, 200, 10), LOBBY_DOCK_EDGE_LEFT);
	EXPECT_EQ(GenOnlineLobbyDockOuterZone(Area(), 300, 458, 10), LOBBY_DOCK_EDGE_BOTTOM);
	EXPECT_EQ(GenOnlineLobbyDockOuterZone(Area(), 300, 200, 10), LOBBY_DOCK_EDGE_NONE);
}

TEST(GenOnlineLobbyDock, CentreDropSwapsTwoSections)
{
	GenOnlineLobbyDockNode root = GenOnlineLobbyDockDefault();
	ASSERT_TRUE(GenOnlineLobbyDockMove(root, LOBBY_DOCK_CHAT, LOBBY_DOCK_GAMES, LOBBY_DOCK_EDGE_CENTER));
	const GenOnlineLobbyDockPlacement placement = Place(root);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_GAMES].right, 706);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_CHAT].top, 0);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_CHAT].left, 0);
}

TEST(GenOnlineLobbyDock, EdgeDropDocksBesideTheTarget)
{
	// The chat docks under the players, which gives the games list the full height on the left.
	GenOnlineLobbyDockNode root = GenOnlineLobbyDockDefault();
	ASSERT_TRUE(GenOnlineLobbyDockMove(root, LOBBY_DOCK_CHAT, LOBBY_DOCK_PLAYERS, LOBBY_DOCK_EDGE_BOTTOM));
	const GenOnlineLobbyDockPlacement placement = Place(root);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_GAMES].height(), 462);
	EXPECT_EQ(placement.sections[LOBBY_DOCK_PLAYERS].left, placement.sections[LOBBY_DOCK_CHAT].left);
	EXPECT_LT(placement.sections[LOBBY_DOCK_PLAYERS].bottom, placement.sections[LOBBY_DOCK_CHAT].top);
	EXPECT_EQ(placement.splitters.size(), 2u);
}

TEST(GenOnlineLobbyDock, OuterDropSpansTheWholeSide)
{
	GenOnlineLobbyDockNode root = GenOnlineLobbyDockDefault();
	ASSERT_TRUE(GenOnlineLobbyDockMove(root, LOBBY_DOCK_CHAT, LOBBY_DOCK_PLAYERS, LOBBY_DOCK_EDGE_BOTTOM));
	ASSERT_TRUE(GenOnlineLobbyDockMove(root, LOBBY_DOCK_CHAT, -1, LOBBY_DOCK_EDGE_BOTTOM));
	const GenOnlineLobbyDockRect chat = Place(root).sections[LOBBY_DOCK_CHAT];
	EXPECT_EQ(chat.left, 0);
	EXPECT_EQ(chat.right, 706);
	EXPECT_EQ(chat.bottom, 462);
}

TEST(GenOnlineLobbyDock, DropOnItselfChangesNothing)
{
	GenOnlineLobbyDockNode root = GenOnlineLobbyDockDefault();
	EXPECT_FALSE(GenOnlineLobbyDockMove(root, LOBBY_DOCK_GAMES, LOBBY_DOCK_GAMES, LOBBY_DOCK_EDGE_LEFT));
	EXPECT_FALSE(GenOnlineLobbyDockMove(root, LOBBY_DOCK_GAMES, LOBBY_DOCK_PLAYERS, LOBBY_DOCK_EDGE_NONE));
	EXPECT_EQ(GenOnlineLobbyDockToJson(root), GenOnlineLobbyDockToJson(GenOnlineLobbyDockDefault()));
}

TEST(GenOnlineLobbyDock, JsonRoundTripsAndRejectsBrokenLayouts)
{
	GenOnlineLobbyDockNode root = GenOnlineLobbyDockDefault();
	GenOnlineLobbyDockMove(root, LOBBY_DOCK_CHAT, LOBBY_DOCK_PLAYERS, LOBBY_DOCK_EDGE_BOTTOM);
	GenOnlineLobbyDockNode read;
	ASSERT_TRUE(GenOnlineLobbyDockFromJson(GenOnlineLobbyDockToJson(root), read));
	EXPECT_EQ(GenOnlineLobbyDockToJson(read), GenOnlineLobbyDockToJson(root));

	const nlohmann::json missing = { { "split", "stacked" }, { "ratio", 0.5 }, { "first", { { "section", "games" } } }, { "second", { { "section", "chat" } } } };
	EXPECT_FALSE(GenOnlineLobbyDockFromJson(missing, read));
	const nlohmann::json twice = { { "split", "stacked" }, { "ratio", 0.5 }, { "first", { { "section", "games" } } },
		{ "second", { { "split", "side_by_side" }, { "ratio", 0.5 }, { "first", { { "section", "games" } } }, { "second", { { "section", "chat" } } } } } };
	EXPECT_FALSE(GenOnlineLobbyDockFromJson(twice, read));
	nlohmann::json badRatio = GenOnlineLobbyDockToJson(GenOnlineLobbyDockDefault());
	badRatio["ratio"] = 1.5;
	EXPECT_FALSE(GenOnlineLobbyDockFromJson(badRatio, read));
	EXPECT_FALSE(GenOnlineLobbyDockFromJson(nlohmann::json("chat"), read));
}
