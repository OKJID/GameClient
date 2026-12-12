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

// TheSuperHackers @refactor bobtista 04/12/2026 Settings read by the bgfx backend. These return the defaults
// that apply when no Bgfx.ini overrides them.

#ifdef RTS_ZEROHOUR

extern "C" void GGC_GetBgfxPostProcessParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.08f;
	params[1] = 1.015f;
	params[2] = 1.01f;
	params[3] = 0.35f;
}

extern "C" void GGC_GetBgfxWipeParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.5f;
	params[1] = 0.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" void GGC_GetBgfxColorGradeParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 1.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" void GGC_GetBgfxBloomParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 0.75f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" int GGC_GetBgfxHdrEnabled()
{
	return 0;
}

extern "C" void GGC_GetBgfxPostFx2Params(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 0.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" int GGC_GetBgfxMsaaSamples()
{
	return 4;
}

extern "C" float GGC_GetBgfxRenderScale()
{
	return 1.0f;
}

extern "C" void GGC_GetBgfxSSAOParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 1.0f;
	params[2] = 1.0f;
	params[3] = 0.0f;
}

extern "C" void GGC_GetBgfxMaterialFxParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 0.0f;
	params[2] = 3.0f;
	params[3] = 1.0f;
}

extern "C" int GGC_GetBgfxShadowMapEnabled()
{
	return 0;
}

extern "C" int GGC_GetBgfxDynamicLightShadowsEnabled()
{
	return 0;
}

extern "C" int GGC_GetPCannonEnhancedEnabled()
{
	return 0;
}

extern "C" float GGC_GetPCannonDimTarget()
{
	return 0.72f;
}

extern "C" void GGC_GetBgfxShadowMapParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0006f;
	params[1] = 0.35f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" int GGC_GetBgfxPointFilter()
{
	return 0;
}

extern "C" const char * GGC_GetBgfxRenderer()
{
	return "";
}

extern "C" int GGC_GetBgfxSrgb()
{
	return 0;
}

extern "C" int GGC_GetBgfxShadowFullPcf()
{
	return 0;
}

extern "C" int GGC_GetBgfxStencilShadowsEnabled()
{
	return 1;
}

extern "C" void GGC_GetBgfxDiagnosticFlags(int * logStats, int * noSceneFramebuffer, int * noPostFx)
{
	if (logStats)
	{
		*logStats = 0;
	}
	if (noSceneFramebuffer)
	{
		*noSceneFramebuffer = 0;
	}
	if (noPostFx)
	{
		*noPostFx = 0;
	}
}

extern "C" int GGC_GetBgfxScreenshotFrame()
{
	return 0;
}

extern "C" const char * GGC_GetBgfxScreenshotPath()
{
	return "";
}

extern "C" int GGC_GetCurrentLogicFrame()
{
	return 0;
}

extern "C" void GGC_ClearBgfxScreenshotRequest()
{
}

extern "C" void GGC_GetBgfxSoftParticleParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 80.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" int GGC_GetBgfxPointShadowLight(float * outPosRange, float * outDiffuseBias, float * outShadowStrength,
                                           int * outIsTrackingLight)
{
	return 0;
}

extern "C" int GGC_GetBgfxPointShadowLight2(float * outPosRange, float * outDiffuseBias, float * outShadowStrength)
{
	return 0;
}

#endif
