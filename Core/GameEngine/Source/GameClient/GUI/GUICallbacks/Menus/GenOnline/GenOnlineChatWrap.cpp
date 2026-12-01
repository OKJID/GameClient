#include "PreRTS.h"

#include "GameClient/GenOnlineChatWrap.h"

#include "GameClient/Gadget.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "WW3D2/render2dsentence.h"

namespace
{

void appendSpanColor(UnicodeString &line, Color color)
{
	UnsignedByte r, g, b, a;
	GameGetColorComponents(color, &r, &g, &b, &a);
	line.concat((WideChar)SENTENCE_SPAN_COLOR);
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + r));
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + g));
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + b));
}

void appendSpanStyle(UnicodeString &line, Int style)
{
	line.concat((WideChar)SENTENCE_SPAN_STYLE);
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + style));
}

Bool isBreakChar(WideChar c)
{
	return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r';
}

// GameWindowManager::winGetTextSize is an empty stub that reports 0, so the width comes from a display string.
Int textWidth(DisplayString *measure, const UnicodeString &text)
{
	Int width = 0;
	measure->setText(text);
	measure->getSize(&width, nullptr);
	return width;
}

}

UnicodeString GenOnlineBreakLongWords(GameWindow *list, const UnicodeString &text)
{
	ListboxData *data = list != nullptr ? (ListboxData *)list->winGetUserData() : nullptr;
	if (data == nullptr || data->columns < 1)
	{
		return text;
	}

	const Int limit = data->columnWidth[0] - GameWindowManager::winScaleLayoutSize(TEXT_WIDTH_OFFSET) - GameWindowManager::winScaleLayoutSize(2);
	if (limit <= 0)
	{
		return text;
	}

	DisplayString *measure = TheDisplayStringManager->newDisplayString();
	measure->setFont(list->winGetFont());
	UnicodeString result;
	UnicodeString piece;
	const Int length = text.getLength();
	Int i = 0;
	while (i < length)
	{
		if (isBreakChar(text.getCharAt(i)))
		{
			result.concat(text.getCharAt(i));
			++i;
			continue;
		}

		Int end = i;
		while (end < length && !isBreakChar(text.getCharAt(end)))
		{
			++end;
		}

		piece.clear();
		for (Int j = i; j < end; ++j)
		{
			// A span marker is never split.
			const Int span = Sentence_Span_Length(text.str() + j);
			if (span > 0)
			{
				for (Int k = 0; k < span; ++k)
				{
					piece.concat(text.getCharAt(j + k));
				}
				j += span - 1;
				continue;
			}
			piece.concat(text.getCharAt(j));
			if (piece.getLength() > 1 && textWidth(measure, piece) > limit)
			{
				piece.removeLastChar();
				result.concat(piece);
				result.concat(L' ');
				piece.clear();
				piece.concat(text.getCharAt(j));
			}
		}
		result.concat(piece);
		i = end;
	}
	TheDisplayStringManager->freeDisplayString(measure);
	return result;
}

UnicodeString GenOnlineStripSpans(const UnicodeString &text)
{
	UnicodeString result;
	for (Int i = 0; i < text.getLength(); ++i)
	{
		const WideChar c = text.getCharAt(i);
		if (c < SENTENCE_SPAN_COLOR || c > SENTENCE_SPAN_CHANNEL + 0xFF)
		{
			result.concat(c);
		}
	}
	return result;
}

UnicodeString GenOnlineChatLine(const GenOnlineChatLineParts &parts)
{
	UnicodeString line;
	if (!parts.time.isEmpty())
	{
		appendSpanStyle(line, SENTENCE_STYLE_SMALL);
		appendSpanColor(line, parts.dimColor);
		line.concat(GenOnlineStripSpans(parts.time));
		line.concat((WideChar)SENTENCE_SPAN_RESET);
		line.concat(L' ');
	}
	if (!parts.scope.isEmpty())
	{
		appendSpanColor(line, parts.scopeColor);
		line.concat(L'[');
		line.concat(GenOnlineStripSpans(parts.scope));
		line.concat(L"] ");
		line.concat((WideChar)SENTENCE_SPAN_RESET);
	}
	if (!parts.role.isEmpty())
	{
		// The spaces inside the box give its outline room around the label.
		appendSpanStyle(line, SENTENCE_STYLE_SMALL | SENTENCE_STYLE_BOX);
		appendSpanColor(line, parts.roleColor);
		line.concat(L' ');
		line.concat(GenOnlineStripSpans(parts.role));
		line.concat(L' ');
		line.concat((WideChar)SENTENCE_SPAN_RESET);
		line.concat(L' ');
	}
	if (!parts.clan.isEmpty())
	{
		UnsignedByte r, g, b, a;
		GameGetColorComponents(parts.nameColor, &r, &g, &b, &a);
		appendSpanColor(line, GameMakeColor(r / 2, g / 2, b / 2, a));
		line.concat(GenOnlineStripSpans(parts.clan));
		line.concat((WideChar)SENTENCE_SPAN_RESET);
		line.concat(L' ');
	}
	appendSpanStyle(line, SENTENCE_STYLE_BOLD);
	appendSpanColor(line, parts.nameColor);
	line.concat(GenOnlineStripSpans(parts.name));
	line.concat((WideChar)SENTENCE_SPAN_RESET);
	if (!parts.action)
	{
		appendSpanColor(line, parts.dimColor);
		line.concat(L':');
		line.concat((WideChar)SENTENCE_SPAN_RESET);
	}
	line.concat(L' ');
	line.concat(GenOnlineStripSpans(parts.message));
	return line;
}
