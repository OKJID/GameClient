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

// GenOnline @fix bobtista 05/12/2026 The D3DX math types the bgfx build uses, for platforms without the DirectX SDK.
// The non-inline functions are defined in WW3D2/D3DXMathBgfx.cpp.

#pragma once

#include <d3d8types.h>

#ifndef CONST
#define CONST const
#endif

struct D3DXVECTOR4
{
	D3DXVECTOR4() {}
	D3DXVECTOR4(FLOAT fx, FLOAT fy, FLOAT fz, FLOAT fw) : x(fx), y(fy), z(fz), w(fw) {}
	operator FLOAT* () { return &x; }
	operator CONST FLOAT* () const { return &x; }
	FLOAT x, y, z, w;
};

struct D3DXMATRIX : public D3DMATRIX
{
	D3DXMATRIX() {}
	D3DXMATRIX(CONST D3DMATRIX &mat) : D3DMATRIX(mat) {}
	D3DXMATRIX(FLOAT f11, FLOAT f12, FLOAT f13, FLOAT f14,
		FLOAT f21, FLOAT f22, FLOAT f23, FLOAT f24,
		FLOAT f31, FLOAT f32, FLOAT f33, FLOAT f34,
		FLOAT f41, FLOAT f42, FLOAT f43, FLOAT f44)
	{
		_11 = f11; _12 = f12; _13 = f13; _14 = f14;
		_21 = f21; _22 = f22; _23 = f23; _24 = f24;
		_31 = f31; _32 = f32; _33 = f33; _34 = f34;
		_41 = f41; _42 = f42; _43 = f43; _44 = f44;
	}
	FLOAT &operator () (unsigned row, unsigned col) { return m[row][col]; }
	FLOAT operator () (unsigned row, unsigned col) const { return m[row][col]; }
	operator FLOAT* () { return &_11; }
	operator CONST FLOAT* () const { return &_11; }
	D3DXMATRIX operator * (CONST D3DXMATRIX &mat) const;
	D3DXMATRIX &operator *= (CONST D3DXMATRIX &mat);
};

extern "C"
{
	D3DXMATRIX * WINAPI D3DXMatrixTranspose(D3DXMATRIX *out, CONST D3DXMATRIX *in);
	D3DXMATRIX * WINAPI D3DXMatrixMultiply(D3DXMATRIX *out, CONST D3DXMATRIX *a, CONST D3DXMATRIX *b);
	D3DXMATRIX * WINAPI D3DXMatrixScaling(D3DXMATRIX *out, FLOAT sx, FLOAT sy, FLOAT sz);
	D3DXMATRIX * WINAPI D3DXMatrixTranslation(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z);
	D3DXMATRIX * WINAPI D3DXMatrixInverse(D3DXMATRIX *out, FLOAT *det, CONST D3DXMATRIX *in);
}

inline D3DXMATRIX D3DXMATRIX::operator * (CONST D3DXMATRIX &mat) const
{
	D3DXMATRIX result;
	D3DXMatrixMultiply(&result, this, &mat);
	return result;
}

inline D3DXMATRIX &D3DXMATRIX::operator *= (CONST D3DXMATRIX &mat)
{
	D3DXMatrixMultiply(this, this, &mat);
	return *this;
}

inline D3DXMATRIX * D3DXMatrixIdentity(D3DXMATRIX *out)
{
	for (int r = 0; r < 4; ++r)
	{
		for (int c = 0; c < 4; ++c)
		{
			out->m[r][c] = (r == c) ? 1.0f : 0.0f;
		}
	}
	return out;
}

inline FLOAT D3DXVec4Dot(CONST D3DXVECTOR4 *a, CONST D3DXVECTOR4 *b)
{
	return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}

inline D3DXVECTOR4 * D3DXVec4Transform(D3DXVECTOR4 *out, CONST D3DXVECTOR4 *v, CONST D3DXMATRIX *m)
{
	const FLOAT x = v->x, y = v->y, z = v->z, w = v->w;
	out->x = x * m->m[0][0] + y * m->m[1][0] + z * m->m[2][0] + w * m->m[3][0];
	out->y = x * m->m[0][1] + y * m->m[1][1] + z * m->m[2][1] + w * m->m[3][1];
	out->z = x * m->m[0][2] + y * m->m[1][2] + z * m->m[2][2] + w * m->m[3][2];
	out->w = x * m->m[0][3] + y * m->m[1][3] + z * m->m[2][3] + w * m->m[3][3];
	return out;
}
