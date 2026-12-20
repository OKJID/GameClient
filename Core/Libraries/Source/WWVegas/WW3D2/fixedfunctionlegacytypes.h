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

// TheSuperHackers @refactor bobtista 04/12/2026 Legacy fixed-function types of the bgfx state cache.
// The Windows bgfx build keeps the D3D8 headers, so these alias the D3D8 types that the DX8Wrapper
// render state already stores.

#pragma once

#include <d3d8.h>

typedef D3DLIGHT8 LegacyFixedFunctionLight;
typedef D3DMATRIX LegacyTransformMatrix;
typedef IDirect3DBaseTexture8 LegacyRawTexture;

constexpr unsigned LEGACY_D3DTS_WORLD = 256;
constexpr unsigned LEGACY_FIXED_FUNCTION_TRANSFORM_COUNT = LEGACY_D3DTS_WORLD + 1;
