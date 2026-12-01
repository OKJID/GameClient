#include "PreRTS.h"

#include "GameClient/GenOnlineRankProgress.h"

#include <algorithm>

Int GenOnlineRankPoints(const GenOnlineRankStatTotals &totals, const GenOnlineRankWeights &weights)
{
	// Each term is added in floating point and cut back to whole points, as the rank always was.
	Int points = 0;
	points += (totals.wins * weights.win);
	points += (totals.losses * weights.lost);
	points += (totals.duration / 60) * weights.hourOnline;
	points += totals.disconnects * weights.disconnect;
	if (totals.soloCampaigns)
	{
		points += 1 * weights.soloCampaigns;
	}
	return (std::max)(0, points);
}

GenOnlineRankProgress GenOnlineRankProgressOf(Int points, const Int *thresholds, Int count)
{
	GenOnlineRankProgress progress;
	progress.points = points;
	while (progress.rank + 1 < count && points >= thresholds[progress.rank + 1])
	{
		++progress.rank;
	}
	if (progress.rank + 1 < count)
	{
		progress.next = thresholds[progress.rank + 1];
		progress.fraction = progress.next > 0 ? (std::min)(1.0f, (std::max)(0.0f, static_cast<Real>(points) / static_cast<Real>(progress.next))) : 1.0f;
	}
	return progress;
}

std::wstring GenOnlineRankProgressText(const GenOnlineRankProgress &progress, const std::wstring &nextName)
{
	if (progress.next <= 0)
	{
		return std::to_wstring(progress.points);
	}
	return std::to_wstring(progress.points) + L" / " + std::to_wstring(progress.next) + L" to " + nextName;
}
