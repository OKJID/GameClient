/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include "GameClient/GUI/ChatCompletionSets.h"

#include <wctype.h>

static bool SameNameNoCase(const std::wstring& a, const std::wstring& b)
{
	if (a.size() != b.size())
	{
		return false;
	}
	for (size_t i = 0; i < a.size(); ++i)
	{
		if (towlower(a[i]) != towlower(b[i]))
		{
			return false;
		}
	}
	return true;
}

static size_t FindNameNoCase(const std::vector<std::wstring>& names, const std::wstring& name)
{
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (SameNameNoCase(names[i], name))
		{
			return i;
		}
	}
	return names.size();
}

// The /net command takes transport auto or gns, relay auto or force, gns ice auto, native or webrtc, and reset.
static void AddNetCommand(ChatCommandRegistry& commands)
{
	int net = commands.AddCommand(L"net");
	int transport = commands.AddArgument(net, L"transport");
	commands.AddArgument(transport, L"auto");
	commands.AddArgument(transport, L"gns");
	int relay = commands.AddArgument(net, L"relay");
	commands.AddArgument(relay, L"auto");
	commands.AddArgument(relay, L"force");
	int gns = commands.AddArgument(net, L"gns");
	int ice = commands.AddArgument(gns, L"ice");
	commands.AddArgument(ice, L"auto");
	commands.AddArgument(ice, L"native");
	commands.AddArgument(ice, L"webrtc");
	commands.AddArgument(net, L"reset");
}

void BuildLobbyChatCommands(ChatCommandRegistry& commands)
{
	commands.AddCommand(L"me");
	commands.AddAlias(commands.AddCommand(L"help"), L"commands");
	commands.AddCommand(L"support");
	commands.AddAlias(commands.AddCommand(L"name"), L"nick");
	AddNetCommand(commands);
	commands.AddCommand(L"refresh");
}

void BuildGameSetupChatCommands(ChatCommandRegistry& commands)
{
	commands.AddCommand(L"host");
	commands.AddCommand(L"me");
	commands.AddAlias(commands.AddCommand(L"help"), L"commands");
	commands.AddCommand(L"support");
	AddNetCommand(commands);
	commands.AddCommand(L"friendsonly");
	commands.AddCommand(L"public");
	commands.AddCommand(L"maxcameraheight");
	commands.AddAlias(commands.AddCommand(L"steam"), L"advnet");
	commands.AddCommand(L"setpassword");
	int removePassword = commands.AddCommand(L"removepassword");
	commands.AddAlias(removePassword, L"clearpassword");
	commands.AddAlias(removePassword, L"resetpassword");
}

void BuildInGameChatCommands(ChatCommandRegistry& commands)
{
	commands.AddCommand(L"host");
	commands.AddCommand(L"w");
	commands.AddCommand(L"r");
}

static size_t SkipSpaces(const std::wstring& text, size_t pos)
{
	while (pos < text.size() && text[pos] == L' ')
	{
		++pos;
	}
	return pos;
}

static size_t SkipWord(const std::wstring& text, size_t pos)
{
	while (pos < text.size() && text[pos] != L' ')
	{
		++pos;
	}
	return pos;
}

bool ParseWhisperCommand(const std::wstring& text, std::wstring& command, std::wstring& name, std::wstring& body)
{
	command.clear();
	name.clear();
	body.clear();
	if (text.empty() || text[0] != L'/')
	{
		return false;
	}
	const size_t commandEnd = SkipWord(text, 1);
	std::wstring word = text.substr(1, commandEnd - 1);
	for (size_t i = 0; i < word.size(); ++i)
	{
		word[i] = static_cast<wchar_t>(towlower(word[i]));
	}
	if (word != L"w" && word != L"r")
	{
		return false;
	}
	command = word;

	size_t pos = SkipSpaces(text, commandEnd);
	if (command == L"w")
	{
		const size_t nameEnd = SkipWord(text, pos);
		name = text.substr(pos, nameEnd - pos);
		pos = SkipSpaces(text, nameEnd);
	}
	size_t end = text.size();
	while (end > pos && text[end - 1] == L' ')
	{
		--end;
	}
	body = text.substr(pos, end - pos);
	return true;
}

void AddRecentChatter(std::vector<std::wstring>& chatters, const std::wstring& author, const std::wstring& self)
{
	if (author.empty() || SameNameNoCase(author, self))
	{
		return;
	}
	size_t found = FindNameNoCase(chatters, author);
	if (found < chatters.size())
	{
		chatters.erase(chatters.begin() + found);
	}
	chatters.insert(chatters.begin(), author);
	if (chatters.size() > static_cast<size_t>(CHAT_RECENT_CHATTERS_MAX))
	{
		chatters.resize(CHAT_RECENT_CHATTERS_MAX);
	}
}

void AppendChatName(std::vector<std::wstring>& names, const std::wstring& name, const std::wstring& self)
{
	if (name.empty() || SameNameNoCase(name, self) || FindNameNoCase(names, name) < names.size())
	{
		return;
	}
	names.push_back(name);
}

void AppendChatNames(std::vector<std::wstring>& names, const std::vector<std::wstring>& more, const std::wstring& self)
{
	for (size_t i = 0; i < more.size(); ++i)
	{
		AppendChatName(names, more[i], self);
	}
}
