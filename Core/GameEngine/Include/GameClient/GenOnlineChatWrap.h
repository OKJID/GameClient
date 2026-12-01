#pragma once

#include "Common/UnicodeString.h"
#include "GameClient/Color.h"

class GameWindow;

// The engine wraps list text only at spaces, so a word wider than the list column is cut into pieces that fit.
UnicodeString GenOnlineBreakLongWords(GameWindow *list, const UnicodeString &text);

// The parts of a chat line, where an empty part is left out.
struct GenOnlineChatLineParts
{
	UnicodeString time; // Small, in dimColor.
	UnicodeString scope; // In-game recipients such as All, in brackets and scopeColor.
	Color scopeColor = 0;
	UnicodeString role; // Service role, small and outlined in roleColor.
	Color roleColor = 0;
	UnicodeString clan; // Plain text in the name colour at half strength.
	UnicodeString name; // Bold, in nameColor.
	Color nameColor = 0;
	Color dimColor = 0;
	Bool action = FALSE; // An action has no colon after the name.
	UnicodeString message; // In the colour the line is drawn with.
};

// The line reads "time [scope] ROLE clan name: message" with each part in its own span.
UnicodeString GenOnlineChatLine(const GenOnlineChatLineParts &parts);

// Strips span markers so text of a user cannot recolour or restyle a line.
UnicodeString GenOnlineStripSpans(const UnicodeString &text);
