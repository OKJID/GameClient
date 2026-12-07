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

// The command lists match the slash command parsers of the chat boxes.
// The module uses only the standard library so that tests can build it without the engine.

#pragma once

#include "GameClient/GUI/ChatCompletion.h"

#include <string>
#include <vector>

enum
{
	CHAT_RECENT_CHATTERS_MAX = 16
};

void BuildLobbyChatCommands(ChatCommandRegistry& commands);

void BuildGameSetupChatCommands(ChatCommandRegistry& commands);

void BuildInGameChatCommands(ChatCommandRegistry& commands);

void AddRecentChatter(std::vector<std::wstring>& chatters, const std::wstring& author, const std::wstring& self);

void AppendChatName(std::vector<std::wstring>& names, const std::wstring& name, const std::wstring& self);

void AppendChatNames(std::vector<std::wstring>& names, const std::vector<std::wstring>& more, const std::wstring& self);

// Splits a /w or /r line. The command is lower case, the name is empty for /r and the body is the text that follows. Other text returns false.
bool ParseWhisperCommand(const std::wstring& text, std::wstring& command, std::wstring& name, std::wstring& body);
