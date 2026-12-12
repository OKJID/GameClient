#pragma once

#include "GameNetwork/GenOnline/json.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

// The sections of the lobby that dock.
enum GenOnlineLobbyDockSection
{
	LOBBY_DOCK_GAMES,
	LOBBY_DOCK_PLAYERS,
	LOBBY_DOCK_CHAT,
	LOBBY_DOCK_SECTION_COUNT
};

// Where a dragged section lands relative to the section or dock area under the mouse.
enum GenOnlineLobbyDockEdge
{
	LOBBY_DOCK_EDGE_NONE,
	LOBBY_DOCK_EDGE_LEFT,
	LOBBY_DOCK_EDGE_RIGHT,
	LOBBY_DOCK_EDGE_TOP,
	LOBBY_DOCK_EDGE_BOTTOM,
	LOBBY_DOCK_EDGE_CENTER
};

struct GenOnlineLobbyDockRect
{
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;

	int width() const { return right - left; }
	int height() const { return bottom - top; }
	bool contains(int x, int y) const { return x >= left && x < right && y >= top && y < bottom; }
	bool operator==(const GenOnlineLobbyDockRect &other) const
	{
		return left == other.left && top == other.top && right == other.right && bottom == other.bottom;
	}
};

// A leaf holds one section and a split holds two children, side by side or stacked.
struct GenOnlineLobbyDockNode
{
	int section = -1;
	bool stacked = false;
	float ratio = 0.5f;	///< share of the first child
	std::vector<GenOnlineLobbyDockNode> children;

	bool isLeaf() const { return section >= 0; }
};

// The gap between two children of a split, which drags to resize the split.
struct GenOnlineLobbyDockSplitter
{
	GenOnlineLobbyDockRect rect;
	GenOnlineLobbyDockRect area;	///< the area the split divides
	bool stacked = false;
};

struct GenOnlineLobbyDockPlacement
{
	GenOnlineLobbyDockRect sections[LOBBY_DOCK_SECTION_COUNT];
	std::vector<GenOnlineLobbyDockSplitter> splitters;	///< in the preorder of their splits
};

inline GenOnlineLobbyDockNode GenOnlineLobbyDockLeaf(int section)
{
	GenOnlineLobbyDockNode node;
	node.section = section;
	return node;
}

inline GenOnlineLobbyDockNode GenOnlineLobbyDockSplit(bool stacked, float ratio, const GenOnlineLobbyDockNode &first, const GenOnlineLobbyDockNode &second)
{
	GenOnlineLobbyDockNode node;
	node.stacked = stacked;
	node.ratio = ratio;
	node.children.push_back(first);
	node.children.push_back(second);
	return node;
}

// Games and players share the top row, the chat spans the bottom.
inline GenOnlineLobbyDockNode GenOnlineLobbyDockDefault()
{
	return GenOnlineLobbyDockSplit(true, 0.55f,
		GenOnlineLobbyDockSplit(false, 0.66f, GenOnlineLobbyDockLeaf(LOBBY_DOCK_GAMES), GenOnlineLobbyDockLeaf(LOBBY_DOCK_PLAYERS)),
		GenOnlineLobbyDockLeaf(LOBBY_DOCK_CHAT));
}

// The smallest extent a subtree takes along one axis, so a splitter never squeezes a section below minSection.
inline int GenOnlineLobbyDockMinExtent(const GenOnlineLobbyDockNode &node, bool vertical, int minSection, int gap)
{
	if (node.isLeaf())
	{
		return minSection;
	}
	const int first = GenOnlineLobbyDockMinExtent(node.children[0], vertical, minSection, gap);
	const int second = GenOnlineLobbyDockMinExtent(node.children[1], vertical, minSection, gap);
	return node.stacked == vertical ? first + gap + second : (std::max)(first, second);
}

// The first child takes ratio of the area less the gap, the second child takes the rest.
inline void GenOnlineLobbyDockSplitArea(const GenOnlineLobbyDockNode &node, const GenOnlineLobbyDockRect &area, int gap,
	GenOnlineLobbyDockRect &first, GenOnlineLobbyDockRect &splitter, GenOnlineLobbyDockRect &second)
{
	first = splitter = second = area;
	const int extent = node.stacked ? area.height() : area.width();
	const int firstExtent = (int)std::lround((extent - gap) * node.ratio);
	if (node.stacked)
	{
		first.bottom = splitter.top = area.top + firstExtent;
		splitter.bottom = second.top = splitter.top + gap;
	}
	else
	{
		first.right = splitter.left = area.left + firstExtent;
		splitter.right = second.left = splitter.left + gap;
	}
}

inline void GenOnlineLobbyDockPlace(const GenOnlineLobbyDockNode &node, const GenOnlineLobbyDockRect &area, int gap, GenOnlineLobbyDockPlacement &out)
{
	if (node.isLeaf())
	{
		out.sections[node.section] = area;
		return;
	}
	GenOnlineLobbyDockSplitter splitter;
	splitter.area = area;
	splitter.stacked = node.stacked;
	GenOnlineLobbyDockRect first, second;
	GenOnlineLobbyDockSplitArea(node, area, gap, first, splitter.rect, second);
	out.splitters.push_back(splitter);
	GenOnlineLobbyDockPlace(node.children[0], first, gap, out);
	GenOnlineLobbyDockPlace(node.children[1], second, gap, out);
}

// The split with this preorder index, or null.
inline GenOnlineLobbyDockNode *GenOnlineLobbyDockSplitAt(GenOnlineLobbyDockNode &node, int &index)
{
	if (node.isLeaf())
	{
		return nullptr;
	}
	if (index-- == 0)
	{
		return &node;
	}
	GenOnlineLobbyDockNode *found = GenOnlineLobbyDockSplitAt(node.children[0], index);
	return found != nullptr ? found : GenOnlineLobbyDockSplitAt(node.children[1], index);
}

// Moves a splitter so the gap centres on the mouse, keeping both sides at their smallest extent or more.
inline void GenOnlineLobbyDockDragSplitter(GenOnlineLobbyDockNode &root, int splitter, const GenOnlineLobbyDockRect &area, int mouse,
	int minSection, int gap)
{
	int index = splitter;
	GenOnlineLobbyDockNode *node = GenOnlineLobbyDockSplitAt(root, index);
	if (node == nullptr)
	{
		return;
	}
	const bool vertical = node->stacked;
	const int start = vertical ? area.top : area.left;
	const int usable = (vertical ? area.height() : area.width()) - gap;
	if (usable <= 0)
	{
		return;
	}
	const int firstMin = GenOnlineLobbyDockMinExtent(node->children[0], vertical, minSection, gap);
	const int secondMin = GenOnlineLobbyDockMinExtent(node->children[1], vertical, minSection, gap);
	int first = mouse - start - gap / 2;
	first = (std::min)(first, usable - secondMin);
	first = (std::max)(first, firstMin);
	node->ratio = std::clamp((float)first / usable, 0.05f, 0.95f);
}

// The index of the smallest of the distances to the left, right, top and bottom side.
template <class T> int GenOnlineLobbyDockNearest(const T (&distances)[4])
{
	int nearest = 0;
	for (int i = 1; i < 4; ++i)
	{
		if (distances[i] < distances[nearest])
		{
			nearest = i;
		}
	}
	return nearest;
}

inline GenOnlineLobbyDockEdge GenOnlineLobbyDockEdgeAt(int side)
{
	return (GenOnlineLobbyDockEdge)(LOBBY_DOCK_EDGE_LEFT + side);
}

// The middle of a section swaps, the band along each side docks beside it.
inline GenOnlineLobbyDockEdge GenOnlineLobbyDockZone(const GenOnlineLobbyDockRect &rect, int x, int y)
{
	if (!rect.contains(x, y) || rect.width() <= 0 || rect.height() <= 0)
	{
		return LOBBY_DOCK_EDGE_NONE;
	}
	const float rx = (float)(x - rect.left) / rect.width();
	const float ry = (float)(y - rect.top) / rect.height();
	if (rx > 0.3f && rx < 0.7f && ry > 0.3f && ry < 0.7f)
	{
		return LOBBY_DOCK_EDGE_CENTER;
	}
	const float distances[] = { rx, 1.0f - rx, ry, 1.0f - ry };
	return GenOnlineLobbyDockEdgeAt(GenOnlineLobbyDockNearest(distances));
}

// The band of margin along the border of the whole dock area docks across that whole side.
inline GenOnlineLobbyDockEdge GenOnlineLobbyDockOuterZone(const GenOnlineLobbyDockRect &area, int x, int y, int margin)
{
	if (!area.contains(x, y))
	{
		return LOBBY_DOCK_EDGE_NONE;
	}
	const int distances[] = { x - area.left, area.right - 1 - x, y - area.top, area.bottom - 1 - y };
	const int nearest = GenOnlineLobbyDockNearest(distances);
	return distances[nearest] < margin ? GenOnlineLobbyDockEdgeAt(nearest) : LOBBY_DOCK_EDGE_NONE;
}

// The part of rect a section takes when it docks at edge.
inline GenOnlineLobbyDockRect GenOnlineLobbyDockPreview(const GenOnlineLobbyDockRect &rect, GenOnlineLobbyDockEdge edge, float share)
{
	GenOnlineLobbyDockRect preview = rect;
	const int across = (int)std::lround(rect.width() * share);
	const int down = (int)std::lround(rect.height() * share);
	switch (edge)
	{
	case LOBBY_DOCK_EDGE_LEFT: preview.right = rect.left + across; break;
	case LOBBY_DOCK_EDGE_RIGHT: preview.left = rect.right - across; break;
	case LOBBY_DOCK_EDGE_TOP: preview.bottom = rect.top + down; break;
	case LOBBY_DOCK_EDGE_BOTTOM: preview.top = rect.bottom - down; break;
	default: break;
	}
	return preview;
}

inline bool GenOnlineLobbyDockHolds(const GenOnlineLobbyDockNode &node, int section)
{
	if (node.isLeaf())
	{
		return node.section == section;
	}
	return GenOnlineLobbyDockHolds(node.children[0], section) || GenOnlineLobbyDockHolds(node.children[1], section);
}

// Takes a section out of a tree that holds two or more, its sibling takes the place of their split.
inline void GenOnlineLobbyDockRemove(GenOnlineLobbyDockNode &node, int section)
{
	if (node.isLeaf())
	{
		return;
	}
	for (int i = 0; i < 2; ++i)
	{
		if (node.children[i].isLeaf() && node.children[i].section == section)
		{
			GenOnlineLobbyDockNode sibling = node.children[1 - i];
			node = sibling;
			return;
		}
	}
	GenOnlineLobbyDockRemove(node.children[0], section);
	GenOnlineLobbyDockRemove(node.children[1], section);
}

inline void GenOnlineLobbyDockWrap(GenOnlineLobbyDockNode &node, int dragged, GenOnlineLobbyDockEdge edge, float draggedShare)
{
	const bool before = edge == LOBBY_DOCK_EDGE_LEFT || edge == LOBBY_DOCK_EDGE_TOP;
	const bool stacked = edge == LOBBY_DOCK_EDGE_TOP || edge == LOBBY_DOCK_EDGE_BOTTOM;
	const GenOnlineLobbyDockNode existing = node;
	const GenOnlineLobbyDockNode moved = GenOnlineLobbyDockLeaf(dragged);
	node = before ? GenOnlineLobbyDockSplit(stacked, draggedShare, moved, existing)
		: GenOnlineLobbyDockSplit(stacked, 1.0f - draggedShare, existing, moved);
}

inline bool GenOnlineLobbyDockWrapLeaf(GenOnlineLobbyDockNode &node, int target, int dragged, GenOnlineLobbyDockEdge edge)
{
	if (node.isLeaf())
	{
		if (node.section != target)
		{
			return false;
		}
		GenOnlineLobbyDockWrap(node, dragged, edge, 0.5f);
		return true;
	}
	return GenOnlineLobbyDockWrapLeaf(node.children[0], target, dragged, edge) || GenOnlineLobbyDockWrapLeaf(node.children[1], target, dragged, edge);
}

inline void GenOnlineLobbyDockSwap(GenOnlineLobbyDockNode &node, int a, int b)
{
	if (node.isLeaf())
	{
		node.section = node.section == a ? b : (node.section == b ? a : node.section);
		return;
	}
	GenOnlineLobbyDockSwap(node.children[0], a, b);
	GenOnlineLobbyDockSwap(node.children[1], a, b);
}

// Docks dragged at the edge of the section target, or of the whole area when target is negative, and returns whether the tree changed.
inline bool GenOnlineLobbyDockMove(GenOnlineLobbyDockNode &root, int dragged, int target, GenOnlineLobbyDockEdge edge)
{
	if (edge == LOBBY_DOCK_EDGE_NONE || !GenOnlineLobbyDockHolds(root, dragged) || root.isLeaf())
	{
		return false;
	}
	if (target < 0)
	{
		if (edge == LOBBY_DOCK_EDGE_CENTER)
		{
			return false;
		}
		GenOnlineLobbyDockRemove(root, dragged);
		GenOnlineLobbyDockWrap(root, dragged, edge, 0.35f);
		return true;
	}
	if (target == dragged || !GenOnlineLobbyDockHolds(root, target))
	{
		return false;
	}
	if (edge == LOBBY_DOCK_EDGE_CENTER)
	{
		GenOnlineLobbyDockSwap(root, dragged, target);
		return true;
	}
	GenOnlineLobbyDockRemove(root, dragged);
	return GenOnlineLobbyDockWrapLeaf(root, target, dragged, edge);
}

inline const char *GenOnlineLobbyDockSectionName(int section)
{
	static const char *const names[LOBBY_DOCK_SECTION_COUNT] = { "games", "players", "chat" };
	return section >= 0 && section < LOBBY_DOCK_SECTION_COUNT ? names[section] : "";
}

inline nlohmann::json GenOnlineLobbyDockToJson(const GenOnlineLobbyDockNode &node)
{
	if (node.isLeaf())
	{
		return { { "section", GenOnlineLobbyDockSectionName(node.section) } };
	}
	return {
		{ "split", node.stacked ? "stacked" : "side_by_side" },
		{ "ratio", node.ratio },
		{ "first", GenOnlineLobbyDockToJson(node.children[0]) },
		{ "second", GenOnlineLobbyDockToJson(node.children[1]) },
	};
}

inline bool GenOnlineLobbyDockReadNode(const nlohmann::json &value, GenOnlineLobbyDockNode &node, int depth, unsigned &seen)
{
	if (!value.is_object() || depth > LOBBY_DOCK_SECTION_COUNT)
	{
		return false;
	}
	if (value.contains("section"))
	{
		if (!value["section"].is_string())
		{
			return false;
		}
		const std::string name = value["section"];
		for (int section = 0; section < LOBBY_DOCK_SECTION_COUNT; ++section)
		{
			if (name == GenOnlineLobbyDockSectionName(section) && (seen & (1u << section)) == 0)
			{
				seen |= 1u << section;
				node = GenOnlineLobbyDockLeaf(section);
				return true;
			}
		}
		return false;
	}
	if (!value.contains("split") || !value["split"].is_string() || !value.contains("ratio") || !value["ratio"].is_number()
		|| !value.contains("first") || !value.contains("second"))
	{
		return false;
	}
	const std::string split = value["split"];
	const float ratio = value["ratio"];
	if ((split != "stacked" && split != "side_by_side") || !(ratio > 0.0f && ratio < 1.0f))
	{
		return false;
	}
	GenOnlineLobbyDockNode first, second;
	if (!GenOnlineLobbyDockReadNode(value["first"], first, depth + 1, seen) || !GenOnlineLobbyDockReadNode(value["second"], second, depth + 1, seen))
	{
		return false;
	}
	node = GenOnlineLobbyDockSplit(split == "stacked", ratio, first, second);
	return true;
}

// A layout reads only when it holds every section exactly once.
inline bool GenOnlineLobbyDockFromJson(const nlohmann::json &value, GenOnlineLobbyDockNode &node)
{
	unsigned seen = 0;
	GenOnlineLobbyDockNode read;
	if (!GenOnlineLobbyDockReadNode(value, read, 0, seen) || seen != (1u << LOBBY_DOCK_SECTION_COUNT) - 1)
	{
		return false;
	}
	node = read;
	return true;
}
