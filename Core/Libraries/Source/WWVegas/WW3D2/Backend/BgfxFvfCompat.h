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

// TheSuperHackers @refactor bobtista 04/12/2026 Legacy FVF bit values and queries used by the bgfx backend.

#pragma once

#include "dx8fvf.h"

static constexpr unsigned DX8_FVF_FLAG_XYZ = 0x002;
static constexpr unsigned DX8_FVF_FLAG_XYZRHW = 0x004;
static constexpr unsigned DX8_FVF_FLAG_NORMAL = 0x010;
static constexpr unsigned DX8_FVF_FLAG_DIFFUSE = 0x040;
static constexpr unsigned DX8_FVF_FLAG_SPECULAR = 0x080;
static constexpr unsigned DX8_FVF_TEXCOUNT_MASK = 0xf00;
static constexpr unsigned DX8_FVF_TEXCOUNT_SHIFT = 8;

static constexpr unsigned DX8_FVF_TEXCOORDSIZE1(unsigned coord_index)
{
	return 3u << (coord_index * 2 + 16);
}

static constexpr unsigned DX8_FVF_TEXCOORDSIZE2(unsigned)
{
	return 0u;
}

static constexpr unsigned DX8_FVF_TEXCOORDSIZE3(unsigned coord_index)
{
	return 1u << (coord_index * 2 + 16);
}

static constexpr unsigned DX8_FVF_TEXCOORDSIZE4(unsigned coord_index)
{
	return 2u << (coord_index * 2 + 16);
}

inline unsigned BgfxFvf_Get_UV_Channel_Count(const FVFInfoClass & fvf)
{
	return (fvf.Get_FVF() & DX8_FVF_TEXCOUNT_MASK) >> DX8_FVF_TEXCOUNT_SHIFT;
}

inline bool BgfxFvf_Has_Normal(const FVFInfoClass & fvf)
{
	return (fvf.Get_FVF() & DX8_FVF_FLAG_NORMAL) == DX8_FVF_FLAG_NORMAL;
}

inline bool BgfxFvf_Has_Diffuse(const FVFInfoClass & fvf)
{
	return (fvf.Get_FVF() & DX8_FVF_FLAG_DIFFUSE) == DX8_FVF_FLAG_DIFFUSE;
}

inline bool BgfxFvf_Has_Specular(const FVFInfoClass & fvf)
{
	return (fvf.Get_FVF() & DX8_FVF_FLAG_SPECULAR) == DX8_FVF_FLAG_SPECULAR;
}
