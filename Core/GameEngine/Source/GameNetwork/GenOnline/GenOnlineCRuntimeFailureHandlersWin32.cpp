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

///////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameNetwork/GenOnline/GenOnlineCRuntimeFailureHandlers.h"

#include <windows.h>
#include <stdlib.h>

// The C runtime ends the process with a fast fail on an invalid argument or a pure virtual call, which no exception filter
// sees, so raising an exception instead hands it to the crash filters that write the dump and the Sentry report.
namespace GenOnlineCRuntimeFailureHandlers
{
namespace
{
void RaiseInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
{
	RaiseException(STATUS_INVALID_CRUNTIME_PARAMETER, EXCEPTION_NONCONTINUABLE, 0, nullptr);
}

void RaisePureCall()
{
	RaiseException(STATUS_INVALID_CRUNTIME_PARAMETER, EXCEPTION_NONCONTINUABLE, 0, nullptr);
}
}

void Install()
{
	_set_invalid_parameter_handler(RaiseInvalidParameter);
	_set_purecall_handler(RaisePureCall);
}
}
