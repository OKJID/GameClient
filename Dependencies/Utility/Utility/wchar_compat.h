/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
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

// This file contains WCHAR and related macros for compatibility with non-windows platforms.
#pragma once

// WCHAR
typedef wchar_t WCHAR;
typedef const WCHAR* LPCWSTR;
typedef WCHAR* LPWSTR;

#define _wcsicmp wcscasecmp
#define wcsicmp wcscasecmp

#include <cstring>
#include <cwchar>

// MultiByteToWideChar and WideCharToMultiByte with the Win32 contract, converting UTF-8 for every code page:
// UTF-8 is the system code page off Windows. A length of -1 means NUL terminated and counts the NUL, an output
// size of 0 asks for the size needed, and the result is 0 when the output is too small. Invalid input becomes
// U+FFFD, or fails with MB_ERR_INVALID_CHARS. The mbstowcs based macros this replaces followed the C locale,
// which rejects anything but ASCII, and returned -1 where Win32 returns 0.
#define CP_ACP 0
#ifndef CP_UTF8
#define CP_UTF8 65001
#endif
// The flags were dropped unread by the old macros, so these were never needed before.
#ifndef MB_PRECOMPOSED
#define MB_PRECOMPOSED 0x00000001
#endif
#ifndef MB_ERR_INVALID_CHARS
#define MB_ERR_INVALID_CHARS 0x00000008
#endif
#ifndef WC_ERR_INVALID_CHARS
#define WC_ERR_INVALID_CHARS 0x00000080
#endif
#ifndef WC_NO_BEST_FIT_CHARS
#define WC_NO_BEST_FIT_CHARS 0x00000400
#endif

inline int MultiByteToWideChar(unsigned int, unsigned long flags, const char *mbstr, int cb, wchar_t *wcstr, int cch)
{
	if (mbstr == nullptr || cb == 0 || cb < -1 || cch < 0)
		return 0;
	const unsigned char *in = reinterpret_cast<const unsigned char *>(mbstr);
	const size_t inLength = cb == -1 ? strlen(mbstr) + 1 : static_cast<size_t>(cb);
	int count = 0;
	size_t i = 0;
	while (i < inLength)
	{
		unsigned long code = in[i];
		size_t extra = code < 0x80 ? 0 : (code & 0xE0) == 0xC0 ? 1 : (code & 0xF0) == 0xE0 ? 2 : (code & 0xF8) == 0xF0 ? 3 : 4;
		bool valid = extra < 4 && i + extra < inLength;
		if (valid && extra > 0)
		{
			code &= 0x3F >> extra;
			for (size_t k = 1; k <= extra && valid; ++k)
			{
				valid = (in[i + k] & 0xC0) == 0x80;
				code = (code << 6) | (in[i + k] & 0x3F);
			}
			// overlong forms, surrogates and values past U+10FFFF are not UTF-8
			static const unsigned long minimum[] = { 0, 0x80, 0x800, 0x10000 };
			valid = valid && code >= minimum[extra] && code <= 0x10FFFF && (code < 0xD800 || code > 0xDFFF);
		}
		if (!valid)
		{
			if (flags & MB_ERR_INVALID_CHARS)
				return 0;
			code = 0xFFFD;
			extra = 0;  // resynchronise on the next byte
		}
		// A 32-bit wchar_t holds the whole character, as every other converter here (ICU, std::filesystem) writes
		// it; only a 16-bit wchar_t needs a UTF-16 surrogate pair. The font code clamps past U+FFFF to '?'.
		const int units = (sizeof(wchar_t) == 2 && code > 0xFFFF) ? 2 : 1;
		if (wcstr != nullptr && cch > 0)
		{
			if (count + units > cch)
				return 0;
			if (units == 2)
			{
				wcstr[count] = static_cast<wchar_t>(0xD800 + ((code - 0x10000) >> 10));
				wcstr[count + 1] = static_cast<wchar_t>(0xDC00 + ((code - 0x10000) & 0x3FF));
			}
			else
			{
				wcstr[count] = static_cast<wchar_t>(code);
			}
		}
		count += units;
		i += extra + 1;
	}
	return count;
}

inline int WideCharToMultiByte(unsigned int, unsigned long flags, const wchar_t *wcstr, int cch, char *mbstr, int cb, const char *, int *used)
{
	if (used != nullptr)
		*used = 0;
	// UTF-8 encodes every code point, so the default character is never used
	if (wcstr == nullptr || cch == 0 || cch < -1 || cb < 0)
		return 0;
	const size_t inLength = cch == -1 ? wcslen(wcstr) + 1 : static_cast<size_t>(cch);
	int count = 0;
	for (size_t i = 0; i < inLength; ++i)
	{
		unsigned long code = static_cast<unsigned long>(wcstr[i]);
		// a UTF-16 surrogate pair is one character; a lone half is invalid
		if (code >= 0xD800 && code <= 0xDBFF && i + 1 < inLength)
		{
			const unsigned long low = static_cast<unsigned long>(wcstr[i + 1]);
			if (low >= 0xDC00 && low <= 0xDFFF)
			{
				code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
				++i;
			}
		}
		if (code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF))
		{
			if (flags & WC_ERR_INVALID_CHARS)
				return 0;
			code = 0xFFFD;
		}
		unsigned char bytes[4];
		int length;
		if (code < 0x80) { bytes[0] = static_cast<unsigned char>(code); length = 1; }
		else if (code < 0x800) { bytes[0] = static_cast<unsigned char>(0xC0 | (code >> 6)); length = 2; }
		else if (code < 0x10000) { bytes[0] = static_cast<unsigned char>(0xE0 | (code >> 12)); length = 3; }
		else { bytes[0] = static_cast<unsigned char>(0xF0 | (code >> 18)); length = 4; }
		for (int k = 1; k < length; ++k)
			bytes[k] = static_cast<unsigned char>(0x80 | ((code >> (6 * (length - 1 - k))) & 0x3F));
		if (mbstr != nullptr && cb > 0)
		{
			if (count + length > cb)
				return 0;
			memcpy(mbstr + count, bytes, length);
		}
		count += length;
	}
	return count;
}

