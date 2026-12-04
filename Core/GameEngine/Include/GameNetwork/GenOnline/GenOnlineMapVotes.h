#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

struct GenOnlineMapVoteBallot
{
	std::string name;
	std::string path;
};

struct GenOnlineMapVoteCount
{
	std::string name;
	std::string path;
	int votes = 0;
};

inline bool GenOnlineSameMapPath(const std::string& a, const std::string& b)
{
	return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y)
		{
			return std::tolower((unsigned char)x) == std::tolower((unsigned char)y);
		});
}

// Most votes first. A tie keeps the order in which the maps first appear, so the list does not jump between updates.
inline std::vector<GenOnlineMapVoteCount> GenOnlineTallyMapVotes(const std::vector<GenOnlineMapVoteBallot>& ballots)
{
	std::vector<GenOnlineMapVoteCount> counts;
	for (const GenOnlineMapVoteBallot& ballot : ballots)
	{
		if (ballot.path.empty())
		{
			continue;
		}
		auto it = std::find_if(counts.begin(), counts.end(), [&ballot](const GenOnlineMapVoteCount& count)
			{
				return GenOnlineSameMapPath(count.path, ballot.path);
			});
		if (it == counts.end())
		{
			counts.push_back({ ballot.name, ballot.path, 1 });
		}
		else
		{
			++it->votes;
		}
	}
	std::stable_sort(counts.begin(), counts.end(), [](const GenOnlineMapVoteCount& a, const GenOnlineMapVoteCount& b)
		{
			return a.votes > b.votes;
		});
	return counts;
}
