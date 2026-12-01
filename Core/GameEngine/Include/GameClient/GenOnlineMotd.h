#pragma once

#include "Common/AsciiString.h"
#include "Common/UnicodeString.h"
#include "GameClient/Color.h"

// One row of the message of the day: the text with sentence span markers and the colour the row is drawn with.
struct GenOnlineMotdRow
{
	UnicodeString text;
	Color color;
	// The image the row shows, empty for a text row.
	AsciiString imageId;
};

// Reads one line of message of the day markup. The markup is plain text with these additions:
// a line "# Heading" is a bold heading in the notice colour, "\#" at the start shows a "#";
// a line "\AARRGGBB..." takes that colour and "\\" at the start shows one backslash (the retail format);
// [c=role]...[/c] colours text with a GOUIColors role or [c=#RRGGBB] with any colour, [b]...[/b] is bold,
// [link]...[/link] is a link colour and "[[" shows a "[". A closing tag closes only an open tag of its kind,
// so a stray closing tag, an unknown tag and a tag without "]" show as written. The portal preview mirrors these rules.
// Span marker characters in the line are removed, so a line can only colour itself through the markup.
GenOnlineMotdRow GenOnlineMotdLine(const UnicodeString &line, Color defaultColor);

// The most image lines one message of the day shows, later ones show as written.
const Int GENONLINE_MOTD_MAX_IMAGES = 4;

// True when the line is exactly [img=<32 lowercase hex characters>] after trimming, and then gives that id.
Bool GenOnlineMotdImageLine(const UnicodeString &line, AsciiString &id);

// Splits the message of the day into rows, one per line. An image line is a blank row that carries its image id.
void GenOnlineMotdRows(const AsciiString &utf8, Color defaultColor, std::vector<GenOnlineMotdRow> &rows);
