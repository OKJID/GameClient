#pragma once

#include "Lib/BaseType.h"

#include <string>

// The rank points of a player and the way to the next rank, shared by the rank of the persona and the rank card of the welcome screen.

struct GenOnlineRankStatTotals
{
	Int wins = 0;
	Int losses = 0;
	// The seconds spent online, summed over every side.
	Int duration = 0;
	// Disconnects and desyncs.
	Int disconnects = 0;
	Bool soloCampaigns = FALSE;
};

struct GenOnlineRankWeights
{
	Real win = 0.0f;
	Real lost = 0.0f;
	Real hourOnline = 0.0f;
	Real soloCampaigns = 0.0f;
	Real disconnect = 0.0f;
};

// Never below zero, because disconnects can push the sum under it.
Int GenOnlineRankPoints(const GenOnlineRankStatTotals &totals, const GenOnlineRankWeights &weights);

struct GenOnlineRankProgress
{
	Int rank = 0;
	Int points = 0;
	// The points of the next rank, 0 at the top rank.
	Int next = 0;
	// The points over the next rank in 0 to 1, 1 at the top rank.
	Real fraction = 1.0f;
};

// Thresholds hold the points each rank starts at, in rank order.
GenOnlineRankProgress GenOnlineRankProgressOf(Int points, const Int *thresholds, Int count);

// "3 / 5 to Corporal", or the points alone at the top rank where next is 0.
std::wstring GenOnlineRankProgressText(const GenOnlineRankProgress &progress, const std::wstring &nextName);
