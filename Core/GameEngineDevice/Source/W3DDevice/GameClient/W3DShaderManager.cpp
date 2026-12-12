/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: W3DShaderManager.cpp ////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright (C) 2001 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
// Project:   RTS3
//
// File name: W3DShaderManager.cpp
//
// Created:   Mark Wilczynski, August 2001
//
// Desc:      Perform tests on currently selected WW3D/D3D device to determine
//			  which of our rendering features are supported.  The system allows
//			  setting up a few custom shaders that are selected based on video
//			  card features.
//
//			  To add a new shader to the system:
//			  0) Add your shader to the ShaderTypes enum
//			  1) Create shader using W3DShaderInterface
//			  2) Repeat step 1 for any alternate shaders
//			  3) Create list of alternate shaders sorted by order of preference.
//				 The first shader which passes hardware validation will be selected.
//			  4) Add list from step 3) to MasterShaderList[].
//
//-----------------------------------------------------------------------------

#include "WW3D2/dx8wrapper.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/assetmgr.h"
#include "Lib/BaseType.h"
#include "Common/file.h"
#include "Common/FileSystem.h"
#include "W3DDevice/GameClient/W3DShaderManager.h"
#include "W3DDevice/GameClient/W3DShroud.h"
#include "W3DDevice/GameClient/HeightMap.h"
#include "W3DDevice/GameClient/W3DCustomScene.h"
#include "W3DDevice/GameClient/W3DSmudge.h"
#include "GameClient/View.h"
#include "GameClient/CommandXlat.h"
#include "GameClient/Display.h"
#include "GameClient/Water.h"
#include "GameLogic/GameLogic.h"
#include "Common/GlobalData.h"
#include "Common/GameLOD.h"
#include "d3dx8tex.h"
#include "WW3D2/dx8caps.h"
#include "d3dx8math.h"
#if defined(GENONLINE)
#include "Common/FramePacer.h"

// GenOnline @bugfix arcticdolphin 09/12/2026 Fade lengths count base frames, so the fade advances once per base frame at any render rate.
static Int takeFadeStep(Real& clock)
{
	clock += TheFramePacer->getBaseOverUpdateFpsRatio();
	if (clock < 1.0f)
		return 0;
	clock = min(clock - 1.0f, 1.0f);
	return 1;
}
#endif


// Turn this on to turn off pixel shaders. jba[4/3/2003]
#define do_not_DISABLE_PIXEL_SHADERS 1

static inline void W3DShaderManager_FillViewportQuad(RenderScreenVertex (&v)[4], DWORD diffuse, Bool use_second_uv, Real second_uv_radius = 0.0f)
{
	Int xpos, ypos, width, height;

	TheTacticalView->getOrigin(&xpos,&ypos);
	width=TheTacticalView->getWidth();
	height=TheTacticalView->getHeight();

	//bottom right
	v[0].x = xpos+width-0.5f;
	v[0].y = ypos+height-0.5f;
	v[0].z = 0.0f;
	v[0].w = 1.0f;
	v[0].u0 = (Real)(xpos+width)/(Real)TheDisplay->getWidth();
	v[0].v0 = (Real)(ypos+height)/(Real)TheDisplay->getHeight();
	v[0].u1 = 0.5f+second_uv_radius;
	v[0].v1 = 0.5f+second_uv_radius;

	//top right
	v[1].x = xpos+width-0.5f;
	v[1].y = ypos-0.5f;
	v[1].z = 0.0f;
	v[1].w = 1.0f;
	v[1].u0 = (Real)(xpos+width)/(Real)TheDisplay->getWidth();
	v[1].v0 = (Real)(ypos)/(Real)TheDisplay->getHeight();
	v[1].u1 = 0.5f+second_uv_radius;
	v[1].v1 = 0.5f-second_uv_radius;

	//bottom left
	v[2].x = xpos-0.5f;
	v[2].y = ypos+height-0.5f;
	v[2].z = 0.0f;
	v[2].w = 1.0f;
	v[2].u0 = (Real)(xpos)/(Real)TheDisplay->getWidth();
	v[2].v0 = (Real)(ypos+height)/(Real)TheDisplay->getHeight();
	v[2].u1 = 0.5f-second_uv_radius;
	v[2].v1 = 0.5f+second_uv_radius;

	//top left
	v[3].x = xpos-0.5f;
	v[3].y = ypos-0.5f;
	v[3].z = 0.0f;
	v[3].w = 1.0f;
	v[3].u0 = (Real)(xpos)/(Real)TheDisplay->getWidth();
	v[3].v0 = (Real)(ypos)/(Real)TheDisplay->getHeight();
	v[3].u1 = 0.5f-second_uv_radius;
	v[3].v1 = 0.5f-second_uv_radius;

	for (Int i = 0; i < 4; ++i)
	{
		v[i].diffuse = diffuse;
		if (!use_second_uv)
		{
			v[i].u1 = 0.0f;
			v[i].v1 = 0.0f;
		}
	}
}

/** Interface definition for custom shaders we define in our app.  These shaders can perform more complex
	operations than those allowed in the WW3D2 shader system.
*/
class W3DShaderInterface
{
public:
	Int getNumPasses() {return m_numPasses;};	///<return number of passes needed for this shader
	virtual Int set(Int pass) {return TRUE;};		///<setup shader for the specified rendering pass.
	 ///do any custom resetting necessary to bring W3D in sync.
	virtual void reset() {
		ShaderClass::Invalidate();
		Renderer::Bind_Texture_Raw(0, nullptr);
		Renderer::Bind_Texture_Raw(1, nullptr);};
	virtual Int init() = 0;			///<perform any one time initialization and validation
	virtual Int shutdown() { return TRUE;};			///<release resources used by shader
protected:
	Int m_numPasses;						///<number of passes to complete shader
};

//this table will contain custom versions of each shader tuned for specific video card and user options.
static W3DFilterInterface *W3DFilters[FT_MAX];
static W3DShaderInterface *W3DShaders[W3DShaderManager::ST_MAX];
static Int W3DShadersPassCount[W3DShaderManager::ST_MAX];	//number of passes for each of the above shaders
TextureClass *W3DShaderManager::m_Textures[8];
W3DShaderManager::ShaderTypes W3DShaderManager::m_currentShader;
FilterTypes W3DShaderManager::m_currentFilter=FT_NULL_FILTER; ///< Last filter that was set.
Int W3DShaderManager::m_currentShaderPass;
ChipsetType W3DShaderManager::m_currentChipset;
GraphicsVenderID W3DShaderManager::m_currentVendor;
__int64 W3DShaderManager::m_driverVersion;

Bool W3DShaderManager::m_renderingToTexture = false;
/*===========================================================================================*/
/*=========      Screen Shaders	=============================================================*/
/*===========================================================================================*/

class ScreenDefaultFilter : public W3DFilterInterface
{
public:
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual Bool preRender(Bool &skipRender, CustomScenePassModes &scenePassMode) override; ///< Set up at start of render.  Only applies to screen filter shaders.
	virtual Bool postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender) override; ///< Called after render.  Only applies to screen filter shaders.
	virtual Bool setup(FilterModes mode) override {return true;} ///< Called when the filter is started, one time before the first prerender.
protected:
	virtual Int set(FilterModes mode) override;		///<setup shader for the specified rendering pass.
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
};

ScreenDefaultFilter screenDefaultFilter;

///Default filter that just renders screen to off-screen texture and then copies it the the screen.
///Useful because we added some full-time unit effects (microwave tank smudge) to Generals MD that need access
///to the background as a texture.  This filter makes that texture always available for these effects.
W3DFilterInterface *ScreenDefaultFilterList[]=
{
	&screenDefaultFilter,
	nullptr
};

Int ScreenDefaultFilter::init()
{
	if (!W3DShaderManager::canRenderToTexture()) {
		// Have to be able to render to texture.
		return FALSE;
	}

	//Can render to texture, but we don't know if it can read and write to the same texture.
	//Since there is no D3D caps bit to tell you this, we will just hard-code some specific
	//cards that we know should work.

	Int res;

	if ((res=W3DShaderManager::getChipset()) != DC_UNKNOWN)
	{
		if ( res >=	DC_GEFORCE2)
		{
			//Check if their driver is newer than what we tested for this vendor
/*			if (TheGameLODManager)
			{
				if (TheGameLODManager->getTestedDriverVersion(W3DShaderManager::getCurrentVendor()) < W3DShaderManager::getCurrentDriverVersion())
					return FALSE;
			}*/
		}
	}

	W3DFilters[FT_VIEW_DEFAULT]=&screenDefaultFilter;

	return TRUE;
}

Bool ScreenDefaultFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	// TheSuperHackers @bugfix Disable Render To Texture redirection for the default filter
	// When MSAA is forced by Nvidia driver profile depth buffer is multisampled internally.
	// Rendering to non-MSAA texture with this depth buffer corrupts depth testing producing black screen
	// The smudge system has its own Copy path that works without Render To Texture.
	return FALSE;
}

Bool ScreenDefaultFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	Bool captured = W3DShaderManager::endRenderToTexture();
	DEBUG_ASSERTCRASH(captured, ("Require rendered texture."));
	if (!captured) return false;
	if (!set(mode)) return false;

	RenderScreenVertex v[4];
	W3DShaderManager_FillViewportQuad(v, 0xffffffff, FALSE);
	if (!Renderer::Draw_View_Capture_Quad(RenderViewCapture_Tactical, v, 4, false))
	{
		reset();
		return false;
	}

	reset();
	return true;
}

Int ScreenDefaultFilter::set(FilterModes mode)
{
	VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	Renderer::Set_Material(vmat);
	REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
	Renderer::Set_Shader(ShaderClass::_PresetOpaqueShader);
	Renderer::Set_Texture(0,nullptr);
	Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

	Renderer::Set_Depth_Compare(RenderCompare_Always);
	Renderer::Set_Depth_Write_Enable(false);
	Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

	return true;
}

void ScreenDefaultFilter::reset()
{
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

/*=========  ScreenBWFilter	=============================================================*/
///converts viewport to black & white.

Int ScreenBWFilter::m_fadeFrames;
Int ScreenBWFilter::m_curFadeFrame;
Real ScreenBWFilter::m_curFadeValue;
Int ScreenBWFilter::m_fadeDirection;

ScreenBWFilter screenBWFilter;
ScreenBWFilterDOT3 screenBWFilterDOT3;	//slower version for older cards without pixel shaders.

///List of different BW shader implementations in order of preference
W3DFilterInterface *ScreenBWFilterList[]=
{
	&screenBWFilter,
	&screenBWFilterDOT3,	//slower version for older cards without pixel shaders.
	nullptr
};

Int ScreenBWFilter::init()
{
	Int res;
	HRESULT hr;

	m_dwBWPixelShader = 0;
	m_curFadeFrame = 0;

	if (!W3DShaderManager::canRenderToTexture()) {
		// Have to be able to render to texture.
		return false;
	}

	if ((res=W3DShaderManager::getChipset()) != 0)
	{
		if (res >= DC_GENERIC_PIXEL_SHADER_1_1)
		{
			//this shader needs some assets that need to be loaded
			//shader decleration
			DWORD Declaration[]=
			{
				(D3DVSD_STREAM(0)),
				(D3DVSD_REG(0, D3DVSDT_FLOAT3)), // Position
				(D3DVSD_REG(1, D3DVSDT_D3DCOLOR)), // Diffuse
				(D3DVSD_REG(2, D3DVSDT_FLOAT2)), //  Texture Coordinates
				(D3DVSD_END())
			};

			//Monochrome pixel shader.
			hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\monochrome.pso", &Declaration[0], 0, false, &m_dwBWPixelShader);
			if (FAILED(hr))
				return FALSE;

			W3DFilters[FT_VIEW_BW_FILTER]=&screenBWFilter;

			return TRUE;
		}
	}
	return FALSE;
}

Bool ScreenBWFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	skipRender = false;
	W3DShaderManager::startRenderToTexture();
	return true;
}

Bool ScreenBWFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	Bool captured = W3DShaderManager::endRenderToTexture();
	DEBUG_ASSERTCRASH(captured, ("Require rendered texture."));
	if (!captured) return false;
	if (!set(mode)) return false;

	RenderScreenVertex v[4];
	W3DShaderManager_FillViewportQuad(v, 0xffffffff, FALSE);
	if (!Renderer::Draw_View_Capture_Quad(RenderViewCapture_Tactical, v, 4, false))
	{
		reset();
		return false;
	}

	reset();
	return true;
}

Int ScreenBWFilter::set(FilterModes mode)
{
	if (mode > FM_NULL_MODE)
	{
		//rendering a quad with redirected rendering surface tinted by pixel shader

		if (m_fadeDirection > 0)
		{
			//turning effect on
#if defined(GENONLINE)
			static Real s_fadeClock = 0.0f;
			m_curFadeFrame += takeFadeStep(s_fadeClock);
#else
			m_curFadeFrame++;
#endif
			Int fade = m_curFadeFrame;

			if (fade<m_fadeFrames)
			{
				m_curFadeValue = (Real)fade/(Real)m_fadeFrames;
			}
			else
			{
				m_curFadeFrame = 0;
				m_curFadeValue = 1.0f;
				m_fadeDirection = 0;
			}
		}
		else
		if (m_fadeDirection < 0)
		{
			//turning effect off
#if defined(GENONLINE)
			static Real s_fadeClock = 0.0f;
			m_curFadeFrame += takeFadeStep(s_fadeClock);
#else
			m_curFadeFrame++;
#endif
			Int fade = m_curFadeFrame;
			if (fade<m_fadeFrames)
			{
				m_curFadeValue = 1.0f - (Real)fade/(Real)m_fadeFrames;
			}
			else
			{	m_curFadeValue = 0.0f;
				TheTacticalView->setViewFilterMode(FM_NULL_MODE);
				TheTacticalView->setViewFilter(FT_NULL_FILTER);
				m_curFadeFrame = 0;
				m_fadeDirection = 0;
			}
		}

		VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
		Renderer::Set_Material(vmat);
		REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
		Renderer::Set_Shader(ShaderClass::_PresetOpaqueShader);
		Renderer::Set_Texture(0,nullptr);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Depth_Compare(RenderCompare_Always);
		Renderer::Set_Depth_Write_Enable(false);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Pixel_Shader_Raw(m_dwBWPixelShader);
		Renderer::Set_Pixel_Shader_Constant(0,   D3DXVECTOR4(0.3f, 0.59f, 0.11f, 1.0f), 1);

		D3DXVECTOR4	color(1.0f,1.0f,1.0f,1.0f);	//multiply color

		if (mode == FM_VIEW_BW_BLACK_AND_WHITE)
		{
			//back & white mode
			color.x=1.0f;
			color.y=1.0f;
			color.z=1.0f;
		}
		if (mode == FM_VIEW_BW_RED_AND_WHITE)
		{
			//red is on
			color.x = 1.0f;
			color.y = 0.0f;
			color.z = 0.0f;
			//inverse red is on
			//red is on
//			color.x = 0.0f;
//			color.y = 1.0f;
//			color.z = 1.0f;
		}
		if (mode == FM_VIEW_BW_GREEN_AND_WHITE)
		{
			color.x = 0.0f;
			color.y = 1.0f;
			color.z = 0.0f;
		}

		Renderer::Set_Pixel_Shader_Constant(1,   color, 1);
		Renderer::Set_Pixel_Shader_Constant(2,	D3DXVECTOR4(m_curFadeValue, m_curFadeValue, m_curFadeValue, 1.0f), 1);
/*		DX8Wrapper::_Get_D3D_Device8()->SetPixelShaderConstant(2,   D3DXVECTOR4(150.0f/255.0f, 150.0f/255.0f, 150.0f/255.0f, 0.0f), 1);
		DX8Wrapper::_Get_D3D_Device8()->SetPixelShaderConstant(3,   D3DXVECTOR4((765.0f/450.0f)/3, (765.0f/450.0f)/3, (765.0f/450.0f)/3, 1.0f), 1);
		DX8Wrapper::_Get_D3D_Device8()->SetPixelShaderConstant(4,   D3DXVECTOR4(0.5f, 0.5f, 0.5f, 0), 1);
		DX8Wrapper::_Get_D3D_Device8()->SetPixelShaderConstant(5,   D3DXVECTOR4((60.0f)/255.0f, (60.0f)/255.0f, (60.0f)/255.0f, 0), 1);
		DX8Wrapper::_Get_D3D_Device8()->SetPixelShaderConstant(6,   D3DXVECTOR4((157.0f)/255.0f, (157.0f)/255.0f, (157.0f)/255.0f, 0), 1);
		DX8Wrapper::_Get_D3D_Device8()->SetPixelShaderConstant(7,   D3DXVECTOR4((30.0f)/255.0f, (30.0f)/255.0f, (30.0f)/255.0f, 0), 1);
*/
		return true;
	}
	return false;
}

void ScreenBWFilter::reset()
{
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Set_Pixel_Shader_Raw(0);	//turn off pixel shader
	Renderer::Invalidate_Cached_Render_States();
}

Int ScreenBWFilter::shutdown()
{
	if (m_dwBWPixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBWPixelShader);

	m_dwBWPixelShader=0;

	return TRUE;
}

/**Alternate version of the above filter which does not require pixel shaders - good for older cards*/
Int ScreenBWFilterDOT3::init()
{
	Int res;

	m_curFadeFrame = 0;

	if (!W3DShaderManager::canRenderToTexture()) {
		// Have to be able to render to texture.
		return false;
	}

	if ((res=W3DShaderManager::getChipset()) != 0)
	{
			W3DFilters[FT_VIEW_BW_FILTER]=&screenBWFilterDOT3;
			return TRUE;
	}
	return FALSE;
}

Bool ScreenBWFilterDOT3::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	skipRender = false;
	W3DShaderManager::startRenderToTexture();
	return true;
}

Bool ScreenBWFilterDOT3::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	Bool captured = W3DShaderManager::endRenderToTexture();
	DEBUG_ASSERTCRASH(captured, ("Require rendered texture."));
	if (!captured) return false;
	if (!set(mode)) return false;

	DWORD currentFade=(((Int)((1.0f-m_curFadeValue) * 255.0f))<<24) | 0x00ffffff;	//store alpha value
	RenderScreenVertex v[4];
	W3DShaderManager_FillViewportQuad(v, currentFade, FALSE);

	//Draw B&W version first
	if (Renderer::Supports_Dot3())
	{
		//Override W3D states with customizations for grayscale
		Renderer::Set_Texture_Factor(0x80A5CA8E);
		Renderer::Set_Texture_Color_Argument(0, 0, RenderTextureArg_TextureFactor | RenderTextureArg_AlphaReplicate);
		Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_TextureFactor | RenderTextureArg_AlphaReplicate);
		Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_MultiplyAdd);
		Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Current);
		Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_DotProduct3);
	}
	else
	{
		//doesn't have DOT3 blend mode so fake it another way.
		Renderer::Set_Texture_Factor(0x60606060);
		Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_Modulate);
	}

	if (!Renderer::Draw_View_Capture_Quad(RenderViewCapture_Tactical, v, 4, false))
	{
		reset();
		return false;
	}

	//Draw normal view blended by current fade level
	ShaderClass::Invalidate();	//reset DOT3 blend from above.
	ShaderClass shader=ShaderClass::_PresetAlphaShader;
	shader.Set_Depth_Compare(ShaderClass::PASS_ALWAYS);
	Renderer::Set_Shader(shader);
	Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices
	//replace texture alpha with vertex alpha
	Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_SelectArg2);

	if (!Renderer::Draw_View_Capture_Quad(RenderViewCapture_Tactical, v, 4, false))
	{
		reset();
		return false;
	}

	reset();
	return true;
}

Int ScreenBWFilterDOT3::set(FilterModes mode)
{
	if (mode > FM_NULL_MODE)
	{
		//rendering a quad with redirected rendering surface tinted by pixel shader

		if (m_fadeDirection > 0)
		{
			//turning effect on
#if defined(GENONLINE)
			static Real s_fadeClock = 0.0f;
			m_curFadeFrame += takeFadeStep(s_fadeClock);
#else
			m_curFadeFrame++;
#endif
			Int fade = m_curFadeFrame;

			if (fade<m_fadeFrames)
			{
				m_curFadeValue = (Real)fade/(Real)m_fadeFrames;
			}
			else
			{
				m_curFadeFrame = 0;
				m_curFadeValue = 1.0f;
				m_fadeDirection = 0;
			}
		}
		else
		if (m_fadeDirection < 0)
		{
			//turning effect off
#if defined(GENONLINE)
			static Real s_fadeClock = 0.0f;
			m_curFadeFrame += takeFadeStep(s_fadeClock);
#else
			m_curFadeFrame++;
#endif
			Int fade = m_curFadeFrame;
			if (fade<m_fadeFrames)
			{
				m_curFadeValue = 1.0f - (Real)fade/(Real)m_fadeFrames;
			}
			else
			{	m_curFadeValue = 0.0f;
				TheTacticalView->setViewFilterMode(FM_NULL_MODE);
				TheTacticalView->setViewFilter(FT_NULL_FILTER);
				m_curFadeFrame = 0;
				m_fadeDirection = 0;
			}
		}

		VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
		Renderer::Set_Material(vmat);
		REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
		Renderer::Set_Shader(ShaderClass::_PresetOpaqueShader);
		Renderer::Set_Texture(0,nullptr);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Depth_Compare(RenderCompare_Always);
		Renderer::Set_Depth_Write_Enable(false);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		return true;
	}
	return false;
}

void ScreenBWFilterDOT3::reset()
{
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

Int ScreenBWFilterDOT3::shutdown()
{
	return TRUE;
}

/*=========  ScreenCrossFadeFilter	=============================================================*/
///Fades screen between 2 different views of the scene with both being visible at once.

Int ScreenCrossFadeFilter::m_fadeFrames;
Int ScreenCrossFadeFilter::m_curFadeFrame;
Real ScreenCrossFadeFilter::m_curFadeValue;
Int ScreenCrossFadeFilter::m_fadeDirection;
TextureClass *ScreenCrossFadeFilter::m_fadePatternTexture=nullptr;
Bool ScreenCrossFadeFilter::m_skipRender = FALSE;

ScreenCrossFadeFilter screenCrossFadeFilter;

///List of different BW shader implementations in order of preference
///@todo: Add a version that doesn't require pixel shader
W3DFilterInterface *ScreenCrossFadeFilterList[]=
{
	&screenCrossFadeFilter,
	nullptr
};

Int ScreenCrossFadeFilter::init()
{
	if (!TheDisplay)
		return FALSE;	//effect is useless without a view so no point initializing for the WB, etc.

	m_curFadeFrame = 0;

	if (!W3DShaderManager::canRenderToTexture())
		// Have to be able to render to texture.
		return FALSE;

	//Load an alpha mask texture that will mix foreground/background views.
	m_fadePatternTexture=WW3DAssetManager::Get_Instance()->Get_Texture("exmask_g.tga");
	if (!m_fadePatternTexture)
		return FALSE;
	m_fadePatternTexture->Get_Filter().Set_U_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_CLAMP);
	m_fadePatternTexture->Get_Filter().Set_V_Addr_Mode(TextureFilterClass::TEXTURE_ADDRESS_CLAMP);
	m_fadePatternTexture->Get_Filter().Set_Mip_Mapping(TextureFilterClass::FILTER_TYPE_NONE);

	W3DFilters[FT_VIEW_CROSSFADE]=&screenCrossFadeFilter;

	return TRUE;
}

Bool ScreenCrossFadeFilter::updateFadeLevel()
{
	if (m_fadeDirection > 0)
	{
		//turning effect on
#if defined(GENONLINE)
		static Real s_fadeClock = 0.0f;
		m_curFadeFrame += takeFadeStep(s_fadeClock);
#else
		m_curFadeFrame++;
#endif
		Int fade = m_curFadeFrame;

		if (fade<m_fadeFrames)
		{
			m_curFadeValue = (Real)fade/(Real)m_fadeFrames;
		}
		else
		{
			m_curFadeFrame = 0;
			m_curFadeValue = 1.0f;
			m_fadeDirection = 0;
			return false;
		}
	}
	else
	if (m_fadeDirection < 0)
	{
		//turning effect off
		Int fade = m_curFadeFrame;
		if (fade<m_fadeFrames)
		{
			m_curFadeValue = 1.0f - (Real)fade/(Real)m_fadeFrames;
#if defined(GENONLINE)
			static Real s_fadeClock = 0.0f;
			m_curFadeFrame += takeFadeStep(s_fadeClock);
#else
			m_curFadeFrame++;
#endif
		}
		else
		{	m_curFadeValue = 0.0f;
			TheTacticalView->setViewFilterMode(FM_NULL_MODE);
			TheTacticalView->setViewFilter(FT_NULL_FILTER);
			m_curFadeFrame = 0;
			m_fadeDirection = 0;
			return false;
		}
	}
	return true;
}

Bool ScreenCrossFadeFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	if (updateFadeLevel())
	{
		//if fade has not completed
		W3DShaderManager::startRenderToTexture();
		scenePassMode=SCENE_PASS_ALPHA_MASK;
		skipRender = false;
		m_skipRender=true;	//tell the postRender function not to draw into framebuffer yet.
		return true;
	}
	//fade must have completed
	return true;
}

Bool ScreenCrossFadeFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	if (m_skipRender)
	{
		//don't render anything to frame buffer because we still need to draw the new scene
		//that we're fading into.  Okay to render on the next call.
		m_skipRender = false;
		doExtraRender = TRUE;
		W3DShaderManager::endRenderToTexture();
		return true;
	}

	DEBUG_ASSERTCRASH(W3DShaderManager::hasRenderTexture(), ("Require last rendered texture."));
	if (!W3DShaderManager::hasRenderTexture()) return false;
	if (!set(mode)) return false;

	Real radius = 0.0f;

	if (mode == FM_VIEW_CROSSFADE_CIRCLE)
	{	Renderer::Bind_Texture_Raw(1, m_fadePatternTexture);
		//Use the current fade level to scale the mask texture, for other modes the texture
		//comes pre-scaled so doesn't require uv scaling.
		radius = (1.0f-m_curFadeValue)*2.0f;
		if (radius <= 0)
			radius = 0.01f;
		radius = 0.5f/radius;
	}

/*	Real radius = (1.0f-m_curFadeValue);
	if (radius <= 0)
		radius = 0.01f;
	radius = 25.0f-radius*24.75f;
*/
	DWORD diffuse = 0xffffffff;//((Int)((m_curFadeValue) * 255.0f) << 24) | 0x00ffffff;	//store alpha value in vertex diffuse
	RenderScreenVertex v[4];
	W3DShaderManager_FillViewportQuad(v, diffuse, mode == FM_VIEW_CROSSFADE_CIRCLE, radius);

//		m_pDev->SetTextureStageState(0,D3DTSS_MAGFILTER,D3DTEXF_POINT);
//		m_pDev->SetTextureStageState(0,D3DTSS_MINFILTER,D3DTEXF_POINT);

	if (!Renderer::Draw_View_Capture_Quad(RenderViewCapture_Tactical, v, 4, mode == FM_VIEW_CROSSFADE_CIRCLE))
	{
		reset();
		return false;
	}

	reset();
	return true;
}

Int ScreenCrossFadeFilter::set(FilterModes mode)
{
	if (mode > FM_NULL_MODE)
	{
		//rendering a quad with redirected rendering surface
		VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
		Renderer::Set_Material(vmat);
		REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
		Renderer::Set_Shader(ShaderClass::_PresetAlphaShader);
		Renderer::Set_Texture(0,nullptr);
		Renderer::Set_Texture(1,nullptr);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

		if (mode == FM_VIEW_CROSSFADE_CIRCLE)
		{
			//cross-fading using circle mask stored in stage 1
			Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_Current);
			Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Modulate);
			Renderer::Set_Texture_Alpha_Argument(1, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Alpha_Argument(1, 2, RenderTextureArg_Current);
			Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Modulate);
			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
			Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_None);
		}

		Renderer::Set_Depth_Compare(RenderCompare_Always);
		Renderer::Set_Depth_Write_Enable(false);

		return true;
	}
	return false;
}

void ScreenCrossFadeFilter::reset()
{
	Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Disable);
	Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

Int ScreenCrossFadeFilter::shutdown()
{
	REF_PTR_RELEASE(m_fadePatternTexture);

	return TRUE;
}

/*=========  ScreenMotionBlurFilter	=============================================================*/
///applies motion blur to viewport.

ScreenMotionBlurFilter screenMotionBlurFilter;

Coord3D ScreenMotionBlurFilter::m_zoomToPos;
Bool ScreenMotionBlurFilter::m_zoomToValid = false;

ScreenMotionBlurFilter::ScreenMotionBlurFilter():
m_decrement(false),
m_maxCount(0),
m_lastFrame(0),
m_skipRender(false)
{
}
///List of different motion blur implementations in order of preference
W3DFilterInterface *ScreenMotionBlurFilterList[]=
{
	&screenMotionBlurFilter,
	nullptr
};

Int ScreenMotionBlurFilter::init()
{
	if (!W3DShaderManager::canRenderToTexture()) {
		// Have to be able to render to texture.
		return false;
	}
	W3DFilters[FT_VIEW_MOTION_BLUR_FILTER]=this;
	return true;
}

Bool ScreenMotionBlurFilter::preRender(Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	skipRender = m_skipRender;
	W3DShaderManager::startRenderToTexture();
	return true;
}

Bool ScreenMotionBlurFilter::postRender(FilterModes mode, Coord2D &scrollDelta,Bool &doExtraRender)
{
	Bool captured = W3DShaderManager::endRenderToTexture();
	DEBUG_ASSERTCRASH(captured, ("Require rendered texture."));
	if (!captured) return false;
	if (!set(mode)) return false;

	Bool continueEffect = true;

	RenderScreenVertex v[4];
	W3DShaderManager_FillViewportQuad(v, 0xffffffff, FALSE);


	if (m_additive) {
		Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_One);
	} else {
		Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);
	}
	Renderer::Set_Alpha_Blend_Enable(false);
	//draw polygons like this is very inefficient but for only 2 triangles, it's
	//not worth bothering with index/vertex buffers.
	Renderer::Apply_Render_State_Changes();

	Coord2D center;
	center.x = 0.5f;
	center.y = 0.5f;
	Bool pan = false;
	if (mode>=FM_VIEW_MB_PAN_ALPHA) {
		Real len = sqrt(scrollDelta.x*scrollDelta.x + scrollDelta.y*scrollDelta.y);
		//center.x += 0.5f * (scrollDelta.x/len);
		center.y -= 0.5f; // * (scrollDelta.y/len);
		m_decrement = false;
		m_maxCount = (len*200*m_panFactor/(Real)DEFAULT_PAN_FACTOR);
		if (m_maxCount<m_panFactor/2)
			m_maxCount = m_panFactor/2;
		if (m_maxCount>m_panFactor)
			m_maxCount=m_panFactor;
		pan = true;
		m_priorDelta = scrollDelta;
	} else if (mode == FM_VIEW_MB_END_PAN_ALPHA) {
		Real len = sqrt(m_priorDelta.x*m_priorDelta.x + m_priorDelta.y*m_priorDelta.y);
		center.x += 0.5f * (m_priorDelta.x/len);
		center.y -= 0.5f * (m_priorDelta.y/len);
		m_decrement = false;
		m_maxCount--;
		if (m_maxCount<2) {
			continueEffect = false;
		}
		pan = true;
	}


	m_skipRender = false;
#if defined(GENONLINE)
	// GenOnline @bugfix arcticdolphin 09/12/2026 The zoom steps are authored per base frame.
	if (!pan && m_lastFrame != TheGameLogic->getFrameLegacy()) {
#else
	if (!pan && m_lastFrame != TheGameLogic->getFrame()) {
#endif
		if (m_decrement) {
			m_maxCount-=COUNT_STEP;
			if (m_maxCount<1) {
				m_decrement = false;
				continueEffect = false;
			}	else {
				m_skipRender = true;
			}
		} else {
			m_maxCount+=COUNT_STEP;
			if (m_maxCount>=MAX_COUNT) {
				m_decrement = true;
				if (m_doZoomTo && m_zoomToValid) {
					TheTacticalView->lookAt(&m_zoomToPos);
				} else {
					continueEffect = false;
				}
			}	else {
				m_skipRender = true;
			}
		}
	}
	Int	 i, j;
	if (!pan) {
		for (i=0; i<4; i++) {
			Real factor = 1.0f - (m_maxCount/(Real)MAX_COUNT)*0.90f;
			factor = sqrt(factor);
			v[i].u0 = ((v[i].u0-center.x)*factor) + center.x;
			v[i].v0 = ((v[i].v0-center.y)*factor) + center.y;
		}
	}
#if defined(GGC_RENDER_BACKEND_BGFX)
	Renderer::Set_Texture_Alpha_Argument(0, 1, RenderTextureArg_Current);
	Renderer::Set_Texture_Alpha_Argument(0, 2, RenderTextureArg_Texture);
	Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_SelectArg1);
#else
	DX8Wrapper::_Get_D3D_Device8()->SetTextureStageState(0,D3DTSS_ALPHAARG1, D3DTA_CURRENT);
	DX8Wrapper::_Get_D3D_Device8()->SetTextureStageState(0,D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
	DX8Wrapper::_Get_D3D_Device8()->SetTextureStageState(0,D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
#endif
	if (!Renderer::Draw_View_Capture_Quad(RenderViewCapture_Tactical, v, 4, false))
	{
		reset();
		return false;
	}
	Renderer::Set_Alpha_Blend_Enable(true);

	Renderer::Apply_Render_State_Changes();
	{
		Int limit = m_maxCount;
		if (m_maxCount>30) limit = 30;
		for (j=0; j<limit; j++) {
			for (i=0; i<4; i++) {
				Real factor = 0.99f;
				if (m_additive) factor = 0.98f;
				Int alpha = 0x15;
				if (m_additive) {
					alpha = 0x09;
					if (m_maxCount>limit) {
						alpha += (m_maxCount-limit)/5;
					}
					if (m_maxCount==MAX_COUNT) alpha += 60;
				}
				v[i].diffuse = (alpha<<24)|0x00ffffff; //
				if (pan) {
					v[i].u0 = ((v[i].u0-center.x)*(factor+.006)) + center.x;
					v[i].v0 = ((v[i].v0-center.y)*factor) + center.y;
				} else {
					v[i].u0 = ((v[i].u0-center.x)*factor) + center.x;
					v[i].v0 = ((v[i].v0-center.y)*factor) + center.y;
				}
			}
			if (!Renderer::Draw_View_Capture_Quad(RenderViewCapture_Tactical, v, 4, false))
			{
				reset();
				return false;
			}

		}
	}
#if defined(GENONLINE)
	m_lastFrame = TheGameLogic->getFrameLegacy();
#else
	m_lastFrame = TheGameLogic->getFrame();
#endif
	if (pan){
		m_skipRender = false;
	}
	reset();
	if (!continueEffect) {
		m_zoomToValid = false;
	}
	return continueEffect;
}

Bool ScreenMotionBlurFilter::setup(FilterModes mode)
{

	m_additive = false;

	if (mode == FM_VIEW_MB_IN_AND_OUT_SATURATE ||
			mode == FM_VIEW_MB_IN_SATURATE ||
			mode == FM_VIEW_MB_OUT_SATURATE) {
		m_additive = true;
	}

	m_doZoomTo = false;
	if (mode == FM_VIEW_MB_IN_AND_OUT_SATURATE ||
			mode == FM_VIEW_MB_IN_AND_OUT_ALPHA ) {
		m_doZoomTo = true;
	}
	if (mode >= FM_VIEW_MB_PAN_ALPHA)	{
		m_panFactor = (int)mode - FM_VIEW_MB_PAN_ALPHA;
		if (m_panFactor<1) m_panFactor = DEFAULT_PAN_FACTOR;
	}
	m_skipRender = false;
	if (mode != FM_VIEW_MB_END_PAN_ALPHA)
		m_maxCount = 0;
	m_decrement = false;
	m_skipRender = false;
	switch (mode) {
		case FM_VIEW_MB_OUT_SATURATE:
		case FM_VIEW_MB_OUT_ALPHA:
			m_maxCount = MAX_COUNT;
			m_decrement = TRUE;
			break;
	}
	return true;
}

Int ScreenMotionBlurFilter::set(FilterModes mode)
{
	if (mode > FM_NULL_MODE)
	{
		//rendering a quad with redirected rendering surface motion blurred

		VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
		Renderer::Set_Material(vmat);
		REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
		Renderer::Set_Shader(ShaderClass::_PresetOpaqueShader);
		Renderer::Set_Texture(0,nullptr);
		Renderer::Set_Texture(1,nullptr);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices

		Renderer::Set_Depth_Compare(RenderCompare_Always);
		Renderer::Set_Depth_Write_Enable(false);
		Renderer::Apply_Render_State_Changes();	//force update of view and projection matrices
	}
	return TRUE;
}

void ScreenMotionBlurFilter::reset()
{
	Renderer::Bind_Texture_Raw(0, nullptr);	//previously rendered frame inside this texture
	Renderer::Invalidate_Cached_Render_States();
}

Int ScreenMotionBlurFilter::shutdown()
{
	return TRUE;
}

/*===========================================================================================*/
/*=========      Shroud Shaders	=============================================================*/
/*===========================================================================================*/

///Shroud layer rendering shader
class ShroudTextureShader : public W3DShaderInterface
{
	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
	Int m_stageOfSet;
} shroudTextureShader;

///List of different shroud shader implementations in order of preference
W3DShaderInterface *ShroudShaderList[]=
{
	&shroudTextureShader,
	nullptr
};

//#define SHROUD_STRETCH_FACTOR	(1.0f/MAP_XY_FACTOR)	//1 texel per heightmap cell width

Int ShroudTextureShader::init()
{
	W3DShaders[W3DShaderManager::ST_SHROUD_TEXTURE]=&shroudTextureShader;
	W3DShadersPassCount[W3DShaderManager::ST_SHROUD_TEXTURE]=1;

	return TRUE;
}

static RenderWorldProjection getShroudProjection(W3DShroud *shroud)
{
	Real width=shroud->getCellWidth();
	Real height=shroud->getCellHeight();

	RenderWorldProjection projection;
	projection.offset_x = 0;
	projection.offset_y = 0;
	if (TheTerrainRenderObject->getMap())
	{
		projection.offset_x = -(float)shroud->getDrawOriginX() + width;
		projection.offset_y = -(float)shroud->getDrawOriginY() + height;
	}
	projection.scale_x = 1.0f/(width*shroud->getTextureWidth());
	projection.scale_y = 1.0f/(height*shroud->getTextureHeight());
	projection.bias_u = 0;
	projection.bias_v = 0;
	return projection;
}

//Setup a texture projection in the given stage that applies our shroud.
Int ShroudTextureShader::set(Int stage)
{
	Renderer::Override_Terrain_Blend(false);

	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	Renderer::Set_Material(vmat);
	REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.
	Renderer::Set_Texture(stage, W3DShaderManager::getShaderTexture(0));	//shroud always stored in texture 0
	Renderer::Set_Shroud_Texture_Pass_Active(true, stage);

	if (stage == 0)
	{
#if defined(RTS_DEBUG)
	if (TheGlobalData && TheGlobalData->m_fogOfWarOn)
		Renderer::Set_Shader(ShaderClass::_PresetAlphaSpriteShader);
	else
		Renderer::Set_Shader(ShaderClass::_PresetMultiplicativeSpriteShader);
#else
	Renderer::Set_Shader(ShaderClass::_PresetMultiplicativeSpriteShader);
#endif
	}
	Renderer::Apply_Render_State_Changes();

	if (Renderer::Has_Shader_Pipeline())
	{
		Renderer::Set_Depth_Compare(RenderCompare_Equal);
		W3DShroud *pipelineShroud = TheTerrainRenderObject->getShroud();
		if (pipelineShroud != nullptr)
		{
			Renderer::Set_World_Texture_Projection(stage, getShroudProjection(pipelineShroud));
		}
		m_stageOfSet=stage;
		return TRUE;
	}

	Renderer::Set_Texture_Coord_Source(stage, RenderTexcoordSource_CameraSpacePosition);
	Renderer::Set_Texture_Transform_Count(stage, 2);
	Renderer::Set_Depth_Compare(RenderCompare_Equal);

	//We need to scale so shroud texel stretches over one full terrain cell.  Each texel
	//is 1/128 the size of full texture. (assuming 128x128 vid-mem texture).
	W3DShroud *shroud;
	if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr)
	{
		///@todo: All this code really only need to be done once per camera/view.  Find a way to optimize it out.
		Matrix4x4 curView;
		Renderer::Get_Transform(RenderTransform_View, curView);

		Matrix4x4 inv = curView.Inverse();

		Matrix4x4 scale,offset;

		//We need to make all world coordinates be relative to the heightmap data origin since that
		//is where the shroud begins.

		float xoffset = 0;
		float yoffset = 0;
		Real width=shroud->getCellWidth();
		Real height=shroud->getCellHeight();

		if (TheTerrainRenderObject->getMap())
		{
			//subtract origin position from all coordinates.  Origin is shifted by 1 cell width/height to allow for unused border texels.
			xoffset = -(float)shroud->getDrawOriginX() + width;
			yoffset = -(float)shroud->getDrawOriginY() + height;
		}

		offset.Init(	1.0f,	0.0f,	0.0f,	xoffset,
							0.0f,	1.0f,	0.0f,	yoffset,
							0.0f,	0.0f,	1.0f,	0.0f,
							0.0f,	0.0f,	0.0f,	1.0f );

		width = 1.0f/(width*shroud->getTextureWidth());
		height = 1.0f/(height*shroud->getTextureHeight());
		scale.Init(	width,	0.0f,		0.0f,	0.0f,
						0.0f,		height,	0.0f,	0.0f,
						0.0f,		0.0f,		1.0f,	0.0f,
						0.0f,		0.0f,		0.0f,	1.0f );
		curView = scale * (offset * inv);
		Renderer::Set_Texture_Transform(stage, curView);
	}
	m_stageOfSet=stage;
	return TRUE;
}

void ShroudTextureShader::reset()
{
	Renderer::Set_Shroud_Texture_Pass_Active(false, m_stageOfSet);
	Renderer::Set_Texture(m_stageOfSet,nullptr);
	Renderer::Set_Depth_Compare(RenderCompare_LessEqual);
	Renderer::Set_Texture_Coord_Source(m_stageOfSet, RenderTexcoordSource_MeshUV, m_stageOfSet);
	Renderer::Set_Texture_Transform_Count(m_stageOfSet, 0);
	if (Renderer::Has_Shader_Pipeline())
	{
		Renderer::Clear_Texture_Projection(m_stageOfSet);
	}
}

///Shroud layer rendering shader
class FlatShroudTextureShader : public W3DShaderInterface
{
	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
	Int m_stageOfSet;
} flatShroudTextureShader;

///List of different shroud shader implementations in order of preference
W3DShaderInterface *FlatShroudShaderList[]=
{
	&flatShroudTextureShader,
	nullptr
};

//#define SHROUD_STRETCH_FACTOR	(1.0f/MAP_XY_FACTOR)	//1 texel per heightmap cell width

Int FlatShroudTextureShader::init()
{
	W3DShaders[W3DShaderManager::ST_FLAT_SHROUD_TEXTURE]=&flatShroudTextureShader;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_SHROUD_TEXTURE]=1;

	return TRUE;
}

//Setup a texture projection in the given stage that applies our shroud.
Int FlatShroudTextureShader::set(Int stage)
{
	Renderer::Override_Terrain_Blend(false);

	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	if (stage < 2)
		Renderer::Set_Texture(stage, W3DShaderManager::getShaderTexture(stage));
	else	//stages larger than 1 are not supported by W3D so set them directly
		Renderer::Bind_Texture_Immediate(stage, W3DShaderManager::getShaderTexture(stage));

	Renderer::Set_Texture_Color_Argument(stage, 1, RenderTextureArg_Texture);
	Renderer::Set_Texture_Color_Argument(stage, 2, RenderTextureArg_Current);
	Renderer::Set_Texture_Color_Operation(stage, RenderTextureOp_Modulate);
	Renderer::Set_Texture_Alpha_Operation(stage, RenderTextureOp_Disable);
	//DX8Wrapper::Apply_Render_State_Changes();

	Renderer::Set_Texture_Coord_Source(stage, RenderTexcoordSource_CameraSpacePosition);
	Renderer::Set_Texture_Transform_Count(stage, 2);

	//We need to scale so shroud texel stretches over one full terrain cell.  Each texel
	//is 1/128 the size of full texture. (assuming 128x128 vid-mem texture).
	W3DShroud *shroud;
	if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr)
	{
		///@todo: All this code really only need to be done once per camera/view.  Find a way to optimize it out.
		D3DXMATRIX curView;
		DX8Wrapper::_Get_DX8_Transform(D3DTS_VIEW, curView);

		D3DXMATRIX inv;
		float det;
		D3DXMatrixInverse(&inv, &det, &curView);

		D3DXMATRIX scale,offset;

		//We need to make all world coordinates be relative to the heightmap data origin since that
		//is where the shroud begins.

		float xoffset = 0;
		float yoffset = 0;
		Real width=shroud->getCellWidth();
		Real height=shroud->getCellHeight();

		if (TheTerrainRenderObject->getMap())
		{
			//subtract origin position from all coordinates.  Origin is shifted by 1 cell width/height to allow for unused border texels.
			xoffset = -(float)shroud->getDrawOriginX() + width;
			yoffset = -(float)shroud->getDrawOriginY() + height;
		}

		D3DXMatrixTranslation(&offset, xoffset, yoffset,0);

		width = 1.0f/(width*shroud->getTextureWidth());
		height = 1.0f/(height*shroud->getTextureHeight());
		Renderer::Set_Shroud_Texture_Params(xoffset, yoffset, width, height);
		D3DXMatrixScaling(&scale, width, height, 1);
		curView = (inv * offset) * scale;
		Renderer::Set_Texture_Transform(stage, To_Matrix4x4(curView));
	}
	m_stageOfSet=stage;
	return TRUE;
}

void FlatShroudTextureShader::reset()
{
	if (m_stageOfSet < MAX_TEXTURE_STAGES)
		Renderer::Set_Texture(m_stageOfSet,nullptr);
	Renderer::Set_Depth_Compare(RenderCompare_LessEqual);
	Renderer::Set_Texture_Coord_Source(m_stageOfSet, RenderTexcoordSource_MeshUV, m_stageOfSet);
	Renderer::Set_Texture_Transform_Count(m_stageOfSet, 0);
}

///Mask layer rendering shader
class MaskTextureShader : public W3DShaderInterface
{
	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
} maskTextureShader;

///List of different shroud shader implementations in order of preference
W3DShaderInterface *MaskShaderList[]=
{
	&maskTextureShader,
	nullptr
};

Int MaskTextureShader::init()
{
	W3DShaders[W3DShaderManager::ST_MASK_TEXTURE]=&maskTextureShader;
	W3DShadersPassCount[W3DShaderManager::ST_MASK_TEXTURE]=1;

	return TRUE;
}

Int MaskTextureShader::set(Int pass)
{
	Real fadeLevel=ScreenCrossFadeFilter::getCurrentFadeValue();

	//Use the current fade level to scale the mask texture
	Real radius = (1.0f-fadeLevel)*2.0f;
	if (radius <= 0)
		radius = 0.01f;
	radius = 0.5f/radius;

	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	Renderer::Set_Material(vmat);
	REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.

	//For now we're always going to project the texture coming from the crossfade effect
	Renderer::Set_Texture(0, ScreenCrossFadeFilter::getCurrentMaskTexture());
	ShaderClass shader=ShaderClass::_PresetOpaqueShader;
	shader.Set_Primary_Gradient(ShaderClass::GRADIENT_DISABLE);
	Renderer::Set_Shader(shader);
	Renderer::Apply_Render_State_Changes();

	D3DXMATRIX curView;
	Matrix4x4 viewMatrix;
	Renderer::Get_Transform(RenderTransform_View, viewMatrix);
	To_D3DMATRIX(curView, viewMatrix);

	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
	Renderer::Set_Texture_Transform_Count(0, 2);

	D3DXMATRIX inv;
	float det;

	//Get inverse view matrix so we can transform camera space points back to world space
	D3DXMatrixInverse(&inv, &det, &curView);

	D3DXMATRIX scale,offset,offsetTextureCenter;
	Coord3D centerPos;
	centerPos.zero();

	//Find center of projection (this should be returned from some other filter, etc. but
	//for now assume terrain location at center of screen.
	if (TheTacticalView)
	{	Int xpos,ypos;

		TheTacticalView->getOrigin(&xpos,&ypos);

		ICoord2D screenPos;
		screenPos.x=(Real)TheTacticalView->getWidth()*0.5f;
		screenPos.y=(Real)TheTacticalView->getHeight()*0.5f;
		TheTacticalView->screenToTerrain(&screenPos,&centerPos);
	}

	if (Renderer::Has_Shader_Pipeline())
	{
		RenderWorldProjection projection;
		projection.offset_x = -centerPos.x;
		projection.offset_y = -centerPos.y;

		Real worldTexelWidth=(1.0f-fadeLevel)*25.0f;
		Real worldTexelHeight=(1.0f-fadeLevel)*25.0f;

		if (worldTexelWidth != 0 && worldTexelHeight != 0)
		{
			projection.scale_x = 1.0f/(worldTexelWidth*128.0f);
			projection.scale_y = 1.0f/(worldTexelHeight*128.0f);
			projection.bias_u = 0.5f;
			projection.bias_v = 0.5f;
		}
		else
		{
			projection.scale_x = 0;
			projection.scale_y = 0;
			projection.bias_u = 0;
			projection.bias_v = 0;
		}

		Renderer::Set_World_Texture_Projection(0, projection);
		return TRUE;
	}

	D3DXMatrixTranslation(&offset, -centerPos.x, -centerPos.y,0);

	D3DXMatrixTranslation(&offsetTextureCenter, 0.5f, 0.5f, 0);	//shift coordinates so center of projection falls at uv 0.5,0.5

	Real worldTexelWidth=(1.0f-fadeLevel)*25.0f;	//9 worked well for circle but weird shape requires more stretch to cover.
	Real worldTexelHeight=(1.0f-fadeLevel)*25.0f;

	///@todo: Fix this to work with non 128x128 textures.
	if (worldTexelWidth != 0 && worldTexelHeight != 0)
	{
		Real widthScale = 1.0f/(worldTexelWidth*128.0f);
		Real heightScale = 1.0f/(worldTexelHeight*128.0f);
		D3DXMatrixScaling(&scale, widthScale, heightScale, 1);
		curView = ((inv * offset) * scale)*offsetTextureCenter;
	}
	else
	{
		D3DXMatrixScaling(&scale, 0, 0, 1);	//scaling by 0 will set uv coordinates to 0,0
		curView = ((inv * offset) * scale);
	}

	Renderer::Set_Texture_Transform(0, To_Matrix4x4(curView));

	return TRUE;
}

void MaskTextureShader::reset()
{
	Renderer::Set_Texture(0,nullptr);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Texture_Transform_Count(0, 0);
	if (Renderer::Has_Shader_Pipeline())
	{
		Renderer::Clear_Texture_Projection(0);
	}
}

/*===========================================================================================*/
/*=========      Terrain Shaders	=========================================================*/
/*===========================================================================================*/

///regular terrain shader that should work on all multi-texture video cards (slowest version)
class TerrainShader2Stage : public W3DShaderInterface
{
public:
	float m_xSlidePerSecond ;	 ///< How far the clouds move per second.
	float m_ySlidePerSecond ;	 ///< How far the clouds move per second.
	float m_xOffset;
	float m_yOffset;

	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.

	void updateCloud();
	void updateNoise1 (D3DXMATRIX *destMatrix,D3DXMATRIX *curViewInverse, Bool doUpdate=true);	///<generate the uv coordinates for Noise1 (i.e clouds)
	void updateNoise2 (D3DXMATRIX *destMatrix,D3DXMATRIX *curViewInverse, Bool doUpdate=true);	///<generate the uv coordinates for Noise2 (i.e lightmap)
} terrainShader2Stage;

///regular terrain shader that should work on all multi-texture video cards (slowest version)
class FlatTerrainShader2Stage : public W3DShaderInterface
{
public:
	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
} flatTerrainShader2Stage;

///regular terrain shader that should work on all multi-texture video cards (slowest version)
class FlatTerrainShaderPixelShader : public W3DShaderInterface
{
public:
	DWORD					m_dwBasePixelShader;	///<handle to terrain D3D pixel shader
	DWORD					m_dwBaseNoise1PixelShader;	///<handle to terrain/single noise D3D pixel shader
	DWORD					m_dwBaseNoise2PixelShader;	///<handle to terrain/double noise D3D pixel shader
	DWORD					m_dwBase0PixelShader;	///<handle to terrain only pixel shader
	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
	virtual Int shutdown() override;			///<release resources used by shader
} flatTerrainShaderPixelShader;

///8 stage terrain shader which only works on certain Nvidia cards.
class TerrainShader8Stage : public W3DShaderInterface
{
	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
	virtual Int init() override;			///<perform any one time initialization and validation
} terrainShader8Stage;

//Offsets into constant register pool used by vertex shader
#define CV_WORLDVIEWPROJ_0	0	//4 vectors for transform of world->clip space.

///Pixel shader based terrain shader - fastest method for the newest cards.
class TerrainShaderPixelShader : public W3DShaderInterface
{
	DWORD					m_dwBasePixelShader;	///<handle to terrain D3D pixel shader
	DWORD					m_dwBaseNoise1PixelShader;	///<handle to terrain/single noise D3D pixel shader
	DWORD					m_dwBaseNoise2PixelShader;	///<handle to terrain/double noise D3D pixel shader

	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual Int shutdown() override;			///<release resources used by shader
} terrainShaderPixelShader;

///List of different terrain shader implementations in order of preference
W3DShaderInterface *TerrainShaderList[]=
{
	&terrainShaderPixelShader,
	&terrainShader8Stage,
	&terrainShader2Stage,
	nullptr
};

///List of different terrain shader implementations in order of preference
W3DShaderInterface *FlatTerrainShaderList[]=
{
	&flatTerrainShaderPixelShader,
	&flatTerrainShader2Stage,
	nullptr
};

Int TerrainShader2Stage::init()
{
	//initialize settings for uv animated clouds
	m_xSlidePerSecond = -0.02f;
	m_ySlidePerSecond =  1.50f * m_xSlidePerSecond;
	m_xOffset = 0;
	m_yOffset = 0;

	//no special device validation needed - anything in our min spec should handle this.

	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE]=2;
	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=3;
	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=3;
	W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=&terrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=3;

	return TRUE;
}

void TerrainShader2Stage::reset()
{
	Renderer::Override_Terrain_Blend(false);
	ShaderClass::Invalidate();

	//Free references to textures
	Renderer::Bind_Texture_Raw(0, nullptr);
	Renderer::Bind_Texture_Raw(1, nullptr);

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
}

void TerrainShader2Stage::updateCloud()
{
	const float frame_time = WW3D::Get_Logic_Frame_Time_Seconds();
	m_xOffset += m_xSlidePerSecond * frame_time;
	m_yOffset += m_ySlidePerSecond * frame_time;

	// This moves offsets towards zero when smaller -1.0 or larger 1.0
	m_xOffset -= (Int)m_xOffset;
	m_yOffset -= (Int)m_yOffset;
}

void TerrainShader2Stage::updateNoise1(D3DXMATRIX *destMatrix,D3DXMATRIX *curViewInverse, Bool doUpdate)
{
	#define STRETCH_FACTOR ((float)(1/(63.0*MAP_XY_FACTOR/2))) /* covers 63/2 tiles */

	D3DXMATRIX scale;

	D3DXMatrixScaling(&scale, STRETCH_FACTOR, STRETCH_FACTOR,1);
	*destMatrix = *curViewInverse * scale;

	D3DXMATRIX offset;
	D3DXMatrixTranslation(&offset, m_xOffset, m_yOffset,0);
	*destMatrix = *destMatrix * offset;
}

void TerrainShader2Stage::updateNoise2(D3DXMATRIX *destMatrix,D3DXMATRIX *curViewInverse, Bool doUpdate)
{

	D3DXMATRIX scale;

	D3DXMatrixScaling(&scale, STRETCH_FACTOR, STRETCH_FACTOR,1);
	*destMatrix = *curViewInverse * scale;
}

Int TerrainShader2Stage::set(Int pass)
{
	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	Renderer::Apply_Render_State_Changes();

	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Point, RenderTextureFilter_Point);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Point);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	}

	switch (pass)
	{
		case 0:
			Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(0));
			Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

			// Modulate the diffuse color with the texture as lighting comes from diffuse.
			Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse);
			Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_Modulate);
			Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Disable);
			Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Disable);
			Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
			Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
			Renderer::Set_Alpha_Blend_Enable(false);
			Renderer::Override_Texcoord_Index(0, 0);
			Renderer::Override_Alpha_Blend_Enable(false);
			break;
		case 1:
			Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(1));
			Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

			// Modulate the diffuse color with the texture as lighting comes from diffuse.
			Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse);
			Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_Modulate);
			Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Modulate);
			Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 1);
			Renderer::Override_Texcoord_Index(0, 1);
			// Blend the result using the alpha. (came from diffuse mod texture)
			Renderer::Set_Alpha_Blend_Enable(true);
			Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);
			Renderer::Override_Alpha_Blend_Enable(true);
			Renderer::Override_Blend(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);
			// Disable stage 2.
			Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Disable);
			Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
			break;
		case 2:
			// Noise/cloud pass
			D3DXMATRIX curView;
			Matrix4x4 viewMatrix;
			Renderer::Get_Transform(RenderTransform_View, viewMatrix);
			To_D3DMATRIX(curView, viewMatrix);

			//these states apply to all noise/cloud combination passes
			Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse);
			Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_SelectArg1);
			Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Disable);

			Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
			// Two output coordinates are used.
			Renderer::Set_Texture_Transform_Count(0, 2);
			Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

			//blend into frame buffer
			Renderer::Set_Alpha_Blend_Enable(true);
			Renderer::Set_Blend_Factors(RenderBlend_DestColor, RenderBlend_Zero);

			D3DXMATRIX inv;
			float det;
			D3DXMatrixInverse(&inv, &det, &curView);

			if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_TERRAIN_BASE_NOISE12)
			{
				//setup cloud pass
				Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));

				updateNoise1(&curView,&inv);	//update curView with texture matrix
				Renderer::Set_Texture_Transform(0, To_Matrix4x4(curView));
				//clouds always need bilinear filtering
				Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

				//setup noise pass
				Renderer::Bind_Texture_Raw(1, W3DShaderManager::getShaderTexture(3));

				updateNoise2(&curView,&inv);
				Renderer::Set_Texture_Transform(1, To_Matrix4x4(curView));
				//noise always needs point/linear filtering.  Why point!?
				Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);

				Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Texture);
				Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_Current);
				Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Modulate);
				Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
				Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
				// Two output coordinates are used.
				Renderer::Set_Texture_Transform_Count(1, 2);

				Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
			}
			else
			{
				//only 1 noise or cloud texture
				// Now setup the texture pipeline.
				if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_TERRAIN_BASE_NOISE1)
				{
					//setup cloud pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));
					updateNoise1(&curView,&inv);	//update curView with texture matrix
					Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				}
				else
				{
					//setup noise pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(3));
					updateNoise2(&curView,&inv);	//update curView with texture matrix
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);
				}

				Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Disable);
				Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
				Renderer::Set_Texture_Transform(0, To_Matrix4x4(curView));
			}
			break;
	}

	return TRUE;
}

Int TerrainShader8Stage::init()
{
	ChipsetType res;

	//this shader will also use the 2Stage shader for some of the passes so initialize it too.
	if (terrainShader2Stage.init() && (res=W3DShaderManager::getChipset()) >= DC_TNT && res <= DC_GEFORCE2)
	{
		W3DShaders[W3DShaderManager::ST_TERRAIN_BASE]=&terrainShader8Stage;
		W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE]=1;
		W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=&terrainShader8Stage;
		W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=2;
		W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=&terrainShader8Stage;
		W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=2;
		W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=&terrainShader8Stage;
		W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=2;
		return TRUE;
	}

	return FALSE;
}

Int TerrainShader8Stage::set(Int pass)
{
	if (pass == 0)
	{
		//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
		Renderer::Apply_Render_State_Changes();

		Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
		Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

		if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
			Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
			Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		} else {
			Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Point, RenderTextureFilter_Point);
			Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Point);
		}
		if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
			Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Linear);
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
		} else {
			Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Point);
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
		}

		Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(0));
		Renderer::Bind_Texture_Raw(1, W3DShaderManager::getShaderTexture(1));

		Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
		Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse);
		Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Alpha_Argument(0, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Alpha_Argument(0, 2, RenderTextureArg_Diffuse);

		Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Add);
		Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
		Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Diffuse | RenderTextureArg_Complement | RenderTextureArg_AlphaReplicate);
		Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_Diffuse);
		Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Add);
		Renderer::Set_Texture_Alpha_Argument(1, 1, RenderTextureArg_TextureFactor | RenderTextureArg_Complement);
		Renderer::Set_Texture_Alpha_Argument(1, 2, RenderTextureArg_TextureFactor);

		Renderer::Bind_Texture_Immediate(2, nullptr);
		Renderer::Set_Texture_Color_Operation(2, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Coord_Source(2, RenderTexcoordSource_MeshUV, 2);
		Renderer::Set_Texture_Color_Argument(2, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Color_Argument(2, 2, RenderTextureArg_Texture);
		Renderer::Set_Texture_Alpha_Operation(2, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Alpha_Argument(2, 1, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Alpha_Argument(2, 2, RenderTextureArg_TextureFactor);

		Renderer::Bind_Texture_Immediate(3, nullptr);
		Renderer::Set_Texture_Color_Operation(3, RenderTextureOp_SelectArg1);
		Renderer::Set_Texture_Coord_Source(3, RenderTexcoordSource_MeshUV, 3);
		Renderer::Set_Texture_Color_Argument(3, 1, RenderTextureArg_Diffuse | RenderTextureArg_AlphaReplicate);
		Renderer::Set_Texture_Color_Argument(3, 2, RenderTextureArg_Diffuse);
		Renderer::Set_Texture_Alpha_Operation(3, RenderTextureOp_SelectArg1);
		Renderer::Set_Texture_Alpha_Argument(3, 1, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Alpha_Argument(3, 2, RenderTextureArg_TextureFactor);

		Renderer::Bind_Texture_Immediate(4, nullptr);
		Renderer::Set_Texture_Color_Operation(4, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Coord_Source(4, RenderTexcoordSource_MeshUV, 4);
		Renderer::Set_Texture_Color_Argument(4, 1, RenderTextureArg_Current);
		Renderer::Set_Texture_Color_Argument(4, 2, RenderTextureArg_Diffuse);
		Renderer::Set_Texture_Alpha_Operation(4, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Alpha_Argument(4, 1, RenderTextureArg_Current);
		Renderer::Set_Texture_Alpha_Argument(4, 2, RenderTextureArg_Diffuse);

		Renderer::Bind_Texture_Immediate(5, nullptr);
		Renderer::Set_Texture_Color_Operation(5, RenderTextureOp_Add);
		Renderer::Set_Texture_Coord_Source(5, RenderTexcoordSource_MeshUV, 5);
		Renderer::Set_Texture_Color_Argument(5, 1, RenderTextureArg_Diffuse);
		Renderer::Set_Texture_Color_Argument(5, 2, RenderTextureArg_Diffuse);
		Renderer::Set_Texture_Alpha_Operation(5, RenderTextureOp_Add);
		Renderer::Set_Texture_Alpha_Argument(5, 1, RenderTextureArg_TextureFactor | RenderTextureArg_Complement);
		Renderer::Set_Texture_Alpha_Argument(5, 2, RenderTextureArg_TextureFactor);

		Renderer::Bind_Texture_Immediate(6, nullptr);
		Renderer::Set_Texture_Color_Operation(6, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Coord_Source(6, RenderTexcoordSource_MeshUV, 6);
		Renderer::Set_Texture_Color_Argument(6, 1, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Color_Argument(6, 2, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Alpha_Operation(6, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Alpha_Argument(6, 1, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Alpha_Argument(6, 2, RenderTextureArg_TextureFactor);

		Renderer::Bind_Texture_Immediate(7, nullptr);
		Renderer::Set_Texture_Color_Operation(7, RenderTextureOp_SelectArg1);
		Renderer::Set_Texture_Coord_Source(7, RenderTexcoordSource_MeshUV, 7);
		Renderer::Set_Texture_Color_Argument(7, 1, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Color_Argument(7, 2, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Alpha_Operation(7, RenderTextureOp_SelectArg1);
		Renderer::Set_Texture_Alpha_Argument(7, 1, RenderTextureArg_TextureFactor);
		Renderer::Set_Texture_Alpha_Argument(7, 2, RenderTextureArg_TextureFactor);
	}
	else
	{
		//setup cloud noise/pass
		Renderer::Set_Texture_Color_Operation(2, RenderTextureOp_Disable);
		Renderer::Set_Texture_Alpha_Operation(2, RenderTextureOp_Disable);
		Renderer::Set_Texture_Color_Operation(3, RenderTextureOp_Disable);
		Renderer::Set_Texture_Alpha_Operation(3, RenderTextureOp_Disable);
		Renderer::Invalidate_Cached_Render_States();

		terrainShader2Stage.set(2);
	}
	return TRUE;
}

void TerrainShader8Stage::reset()
{
	Renderer::Set_Texture_Color_Operation(2, RenderTextureOp_Disable);
	Renderer::Set_Texture_Alpha_Operation(2, RenderTextureOp_Disable);
	Renderer::Set_Texture_Color_Operation(3, RenderTextureOp_Disable);
	Renderer::Set_Texture_Alpha_Operation(3, RenderTextureOp_Disable);
	Renderer::Set_Texture_Color_Operation(4, RenderTextureOp_Disable);
	Renderer::Set_Texture_Alpha_Operation(4, RenderTextureOp_Disable);

	Renderer::Bind_Texture_Raw(0, nullptr);
	Renderer::Bind_Texture_Raw(1, nullptr);
	Renderer::Invalidate_Cached_Render_States();
}

Int TerrainShaderPixelShader::shutdown()
{
	if (m_dwBasePixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBasePixelShader);

	if (m_dwBaseNoise1PixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBaseNoise1PixelShader);

	if (m_dwBaseNoise2PixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBaseNoise2PixelShader);

	m_dwBasePixelShader=0;
	m_dwBaseNoise1PixelShader=0;
	m_dwBaseNoise2PixelShader=0;

	return TRUE;
}

Int TerrainShaderPixelShader::init()
{
	Int res;
#ifdef DISABLE_PIXEL_SHADERS
	return false;
#endif
	//this shader will also use the 2Stage shader for some of the passes so initialize it too.
	if (terrainShader2Stage.init() && (res=W3DShaderManager::getChipset()) >= DC_GENERIC_PIXEL_SHADER_1_1)
	{
		if (res >= DC_GENERIC_PIXEL_SHADER_1_1)
		{
			//this shader needs some assets that need to be loaded
			//shader decleration
			DWORD Declaration[]=
			{
				(D3DVSD_STREAM(0)),
				(D3DVSD_REG(0, D3DVSDT_FLOAT3)), // Position
				(D3DVSD_REG(1, D3DVSDT_D3DCOLOR)), // Diffuse
				(D3DVSD_REG(2, D3DVSDT_FLOAT2)), //  Texture Coordinates
				(D3DVSD_REG(3, D3DVSDT_FLOAT2)), //  Texture Coordinates
				(D3DVSD_END())
			};

			//base version which doesn't apply any noise textures.
			HRESULT hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\terrain.pso", &Declaration[0], 0, false, &m_dwBasePixelShader);
			if (FAILED(hr))
				return FALSE;

			//version which blends 1 noise texture.
			hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\terrainnoise.pso", &Declaration[0], 0, false, &m_dwBaseNoise1PixelShader);
			if (FAILED(hr))
				return FALSE;

			//version which blends 2 noise textures.
			hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\terrainnoise2.pso", &Declaration[0], 0, false, &m_dwBaseNoise2PixelShader);
			if (FAILED(hr))
				return FALSE;

			W3DShaders[W3DShaderManager::ST_TERRAIN_BASE]=&terrainShaderPixelShader;
			W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=&terrainShaderPixelShader;
			W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=&terrainShaderPixelShader;
			W3DShaders[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=&terrainShaderPixelShader;
			W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE]=1;
			W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE1]=1;
			W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE2]=1;
			W3DShadersPassCount[W3DShaderManager::ST_TERRAIN_BASE_NOISE12]=1;
			return TRUE;
		}
	}
	return FALSE;
}

Int TerrainShaderPixelShader::set(Int pass)
{
#if defined(GENONLINE)
	if (W3DShaderManager::getShaderTexture(0) == nullptr || W3DShaderManager::getShaderTexture(1) == nullptr)
	{
		return FALSE;
	}
#endif
#if defined(GENONLINE)

#endif
	if (Renderer::Has_Shader_Pipeline())
	{
		Renderer::Override_Terrain_Blend(true);
	}

	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	Renderer::Apply_Render_State_Changes();

	//setup base pass
	Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(0));
	Renderer::Bind_Texture_Raw(1, W3DShaderManager::getShaderTexture(1));

	Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
	Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

	//tell pixel shader which UV set to use for each stage
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);

	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Point, RenderTextureFilter_Point);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Point);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	}

	if (W3DShaderManager::getCurrentShader() >= W3DShaderManager::ST_TERRAIN_BASE_NOISE1)
	{
		D3DXMATRIX curView;
		Matrix4x4 viewMatrix;
		Renderer::Get_Transform(RenderTransform_View, viewMatrix);
		To_D3DMATRIX(curView, viewMatrix);

		D3DXMATRIX inv;
		float det;
		D3DXMatrixInverse(&inv, &det, &curView);

		Renderer::Set_Texture_Coord_Source(2, RenderTexcoordSource_CameraSpacePosition);
		// Two output coordinates are used.
		Renderer::Set_Texture_Transform_Count(2, 2);

		Renderer::Set_Texture_Address_Mode(2, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

		if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_TERRAIN_BASE_NOISE12)
		{
			//full shader
			Renderer::Set_Texture_Address_Mode(3, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
			Renderer::Bind_Texture_Raw(2, W3DShaderManager::getShaderTexture(2));
			Renderer::Bind_Texture_Raw(3, W3DShaderManager::getShaderTexture(3));
			Renderer::Set_Pixel_Shader_Raw(m_dwBaseNoise2PixelShader);

			Renderer::Set_Texture_Min_Mag_Filter(2, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

			Renderer::Set_Texture_Min_Mag_Filter(3, RenderTextureFilter_Point, RenderTextureFilter_Linear);

			terrainShader2Stage.updateNoise1(&curView,&inv);	//update curView with texture matrix
			Renderer::Set_Texture_Transform(2, To_Matrix4x4(curView));

			terrainShader2Stage.updateNoise2(&curView,&inv);	//update curView with texture matrix
			Renderer::Set_Texture_Transform(3, To_Matrix4x4(curView));

			Renderer::Set_Texture_Coord_Source(3, RenderTexcoordSource_CameraSpacePosition);
			// Two output coordinates are used.
			Renderer::Set_Texture_Transform_Count(3, 2);
		}
		else
		{
			//single noise texture shader
			Renderer::Set_Pixel_Shader_Raw(m_dwBaseNoise1PixelShader);

			if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_TERRAIN_BASE_NOISE1)
			{
				//cloud map
				Renderer::Bind_Texture_Raw(2, W3DShaderManager::getShaderTexture(2));
				terrainShader2Stage.updateNoise1(&curView,&inv);	//update curView with texture matrix
				Renderer::Set_Texture_Min_Mag_Filter(2, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
			}
			else
			{
				//light map
				Renderer::Bind_Texture_Raw(2, W3DShaderManager::getShaderTexture(3));
				terrainShader2Stage.updateNoise2(&curView,&inv);	//update curView with texture matrix
				Renderer::Set_Texture_Min_Mag_Filter(2, RenderTextureFilter_Point, RenderTextureFilter_Linear);
			}
			Renderer::Set_Texture_Transform(2, To_Matrix4x4(curView));
		}
	}
	else
	{
		//just base texturing
		Renderer::Set_Pixel_Shader_Raw(m_dwBasePixelShader);
	}

	return TRUE;
}

void TerrainShaderPixelShader::reset()
{
	Renderer::Override_Terrain_Blend(false);
	Renderer::Bind_Texture_Raw(2, nullptr);	//release reference to any texture
	Renderer::Bind_Texture_Raw(3, nullptr);	//release reference to any texture

	Renderer::Set_Pixel_Shader_Raw(0);	//turn off pixel shader

	Renderer::Bind_Texture_Raw(0, nullptr);
	Renderer::Bind_Texture_Raw(1, nullptr);

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);

	Renderer::Set_Texture_Transform_Count(2, 0);
	Renderer::Set_Texture_Coord_Source(2, RenderTexcoordSource_MeshUV, 2);

	Renderer::Set_Texture_Transform_Count(3, 0);
	Renderer::Set_Texture_Coord_Source(3, RenderTexcoordSource_MeshUV, 3);


	Renderer::Invalidate_Cached_Render_States();
}

///Cloud layer rendering shader - used for objects similar to terrain which only need the cloud layer.
class CloudTextureShader : public W3DShaderInterface
{
	virtual Int set(Int stage) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
	Int m_stageOfSet;
} cloudTextureShader;

///List of different cloud shader implementations in order of preference
W3DShaderInterface *CloudShaderList[]=
{
	&cloudTextureShader,
	nullptr
};

Int CloudTextureShader::init()
{
	W3DShaders[W3DShaderManager::ST_CLOUD_TEXTURE]=&cloudTextureShader;
	W3DShadersPassCount[W3DShaderManager::ST_CLOUD_TEXTURE]=1;

	return TRUE;
}

/**Setup a certain texture stage to project our cloud texture*/
Int CloudTextureShader::set(Int stage)
{
	D3DXMATRIX curView;
	DX8Wrapper::_Get_DX8_Transform(D3DTS_VIEW, curView);

	D3DXMATRIX inv;
	float det;

	D3DXMatrixInverse(&inv, &det, &curView);

	//Get a texture matrix that applies the current cloud position
	terrainShader2Stage.updateNoise1(&curView,&inv,false);	//update curView with texture matrix

	Renderer::Set_Texture_Coord_Source(stage, RenderTexcoordSource_CameraSpacePosition);
	Renderer::Set_Texture_Transform_Count(stage, 2);
	Renderer::Set_Texture_Transform(stage, To_Matrix4x4(curView));
	Renderer::Set_Texture_Min_Mag_Filter(stage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	Renderer::Set_Texture_Address_Mode(stage, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

	Renderer::Set_Texture_Color_Argument(stage, 1, RenderTextureArg_Texture);
	Renderer::Set_Texture_Color_Argument(stage, 2, RenderTextureArg_Current);
	Renderer::Set_Texture_Color_Operation(stage, RenderTextureOp_Modulate);
	Renderer::Set_Texture_Alpha_Argument(stage, 1, RenderTextureArg_Texture);
	Renderer::Set_Texture_Alpha_Argument(stage, 2, RenderTextureArg_Current);
	Renderer::Set_Texture_Alpha_Operation(stage, RenderTextureOp_Modulate);

	Renderer::Bind_Texture_Raw(stage, W3DShaderManager::getShaderTexture(stage));

	m_stageOfSet=stage;
	return TRUE;
}

void CloudTextureShader::reset()
{
	//Free reference to texture
	Renderer::Bind_Texture_Raw(m_stageOfSet, nullptr);
	//Turn off texture projection
	Renderer::Set_Texture_Transform_Count(m_stageOfSet, 0);
	Renderer::Set_Texture_Coord_Source(m_stageOfSet, RenderTexcoordSource_MeshUV, m_stageOfSet);

	Renderer::Set_Texture_Color_Operation(m_stageOfSet, RenderTextureOp_Disable);
	Renderer::Set_Texture_Alpha_Operation(m_stageOfSet, RenderTextureOp_Disable);
}

/*===========================================================================================*/
/*=========      Road Shaders	=========================================================*/
/*===========================================================================================*/
class RoadShaderPixelShader : public W3DShaderInterface
{
	DWORD					m_dwBaseNoise2PixelShader;	///<handle to road/double noise D3D pixel shader

	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual void reset() override;		///<do any custom resetting necessary to bring W3D in sync.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual Int shutdown() override;			///<release resources used by shader
} roadShaderPixelShader;

class RoadShader2Stage : public W3DShaderInterface
{	friend class RoadShaderPixelShader;	//pixel shader version uses some of the same features.

	virtual Int set(Int pass) override;		///<setup shader for the specified rendering pass.
	virtual Int init() override;			///<perform any one time initialization and validation
	virtual void reset() override;
} roadShader2Stage;

///List of different terrain shader implementations in order of preference
W3DShaderInterface *RoadShaderList[]=
{
	&roadShaderPixelShader,
	&roadShader2Stage,
	nullptr
};

Int RoadShaderPixelShader::shutdown()
{
	if (m_dwBaseNoise2PixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBaseNoise2PixelShader);

	m_dwBaseNoise2PixelShader=0;

	return TRUE;
}

Int RoadShaderPixelShader::init()
{
#if defined(GGC_RENDER_BACKEND_BGFX)
	roadShader2Stage.init();
	return FALSE;
#else
	Int res;

	//this shader will also use the 2Stage shader for some of the passes so initialize it too.
	if (roadShader2Stage.init() && (res=W3DShaderManager::getChipset()) >= DC_GENERIC_PIXEL_SHADER_1_1)
	{
		if (res >= DC_GENERIC_PIXEL_SHADER_1_1)
		{
			//this shader needs some assets that need to be loaded
			//shader declaration
			DWORD Declaration[]=
			{
				(D3DVSD_STREAM(0)),
				(D3DVSD_REG(0, D3DVSDT_FLOAT3)), // Position
				(D3DVSD_REG(1, D3DVSDT_D3DCOLOR)), // Diffuse
				(D3DVSD_REG(2, D3DVSDT_FLOAT2)), //  Texture Coordinates
				(D3DVSD_END())
			};

			//version which blends 2 noise textures.
			HRESULT hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\roadnoise2.pso", &Declaration[0], 0, false, &m_dwBaseNoise2PixelShader);
			if (FAILED(hr))
				return FALSE;

			//Only set this shader for use in dual noise mode.  The 2Stage shader will take care of
			//all the other modes.
			W3DShaders[W3DShaderManager::ST_ROAD_BASE_NOISE12]=&roadShaderPixelShader;
			W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE_NOISE12]=1;
			return TRUE;
		}
	}
	return FALSE;
#endif
}

Int RoadShaderPixelShader::set(Int pass)
{
	if (Renderer::Has_Shader_Pipeline())
	{
		Renderer::Override_Terrain_Blend(false);
	}
	Renderer::Set_Texture(0,W3DShaderManager::getShaderTexture(0));
	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	Renderer::Apply_Render_State_Changes();

	//tell pixel shader which UV set to use for each stage
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Depth_Compare(RenderCompare_LessEqual);
	Renderer::Set_Depth_Write_Enable(false);
	Renderer::Set_Lighting_Enable(false);

	Renderer::Set_Alpha_Blend_Enable(true);	//blend roads into terrain
	Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);
	Renderer::Override_Alpha_Blend_Enable(true);

	D3DXMATRIX curView;
	Matrix4x4 viewMatrix;
	Renderer::Get_Transform(RenderTransform_View, viewMatrix);
	To_D3DMATRIX(curView, viewMatrix);

	D3DXMATRIX inv;
	float det;
	D3DXMatrixInverse(&inv, &det, &curView);

	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex)
	{	Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	}
	else
	{	Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Point);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Point);
	}

	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
	// Two output coordinates are used.
	Renderer::Set_Texture_Transform_Count(1, 2);

	Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

	Renderer::Set_Texture_Address_Mode(2, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

	Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(1));
	Renderer::Set_Texture(2,W3DShaderManager::getShaderTexture(2));

	Renderer::Set_Pixel_Shader_Raw(m_dwBaseNoise2PixelShader);

	Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

	Renderer::Set_Texture_Min_Mag_Filter(2, RenderTextureFilter_Point, RenderTextureFilter_Linear);

	terrainShader2Stage.updateNoise1(&curView,&inv, false);	//get texture projection matrix
	Renderer::Set_Texture_Transform(1, To_Matrix4x4(curView));

	terrainShader2Stage.updateNoise2(&curView,&inv, false);	//get texture projection matrix
	Renderer::Set_Texture_Transform(2, To_Matrix4x4(curView));

	Renderer::Set_Texture_Coord_Source(2, RenderTexcoordSource_CameraSpacePosition);
	// Two output coordinates are used.
	Renderer::Set_Texture_Transform_Count(2, 2);

	return TRUE;
}

void RoadShaderPixelShader::reset()
{

	Renderer::Set_Pixel_Shader_Raw(0);	//turn off pixel shader

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);

	Renderer::Set_Texture_Transform_Count(2, 0);
	Renderer::Set_Texture_Coord_Source(2, RenderTexcoordSource_MeshUV, 2);

	Renderer::Set_Texture_Transform_Count(3, 0);
	Renderer::Set_Texture_Coord_Source(3, RenderTexcoordSource_MeshUV, 3);


	Renderer::Invalidate_Cached_Render_States();
}

Int RoadShader2Stage::init()
{
	//no special device validation needed - anything in our min spec should handle this.
	W3DShaders[W3DShaderManager::ST_ROAD_BASE]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE]=1;
	W3DShaders[W3DShaderManager::ST_ROAD_BASE_NOISE1]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE_NOISE1]=1;
	W3DShaders[W3DShaderManager::ST_ROAD_BASE_NOISE2]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE_NOISE2]=1;
	W3DShaders[W3DShaderManager::ST_ROAD_BASE_NOISE12]=&roadShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_ROAD_BASE_NOISE12]=2;

	return TRUE;
}

Int RoadShader2Stage::set(Int pass)
{
	if (Renderer::Has_Shader_Pipeline())
	{
		Renderer::Override_Terrain_Blend(false);
	}
	//First stage always contains base texture.
	Renderer::Set_Texture(0,W3DShaderManager::getShaderTexture(0));
	//Force system to apply world/view transforms.
	Renderer::Apply_Render_State_Changes();

	Renderer::Set_Depth_Compare(RenderCompare_LessEqual);
	Renderer::Set_Depth_Write_Enable(false);
	Renderer::Set_Lighting_Enable(false);

	// Modulate the diffuse color with the texture as lighting comes from diffuse.
	Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
	Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse);
	Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_Modulate);
	Renderer::Set_Texture_Alpha_Argument(0, 1, RenderTextureArg_Texture);
	Renderer::Set_Texture_Alpha_Argument(0, 2, RenderTextureArg_Diffuse);
	Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Modulate);

	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Alpha_Blend_Enable(true);	//blend roads into terrain
	Renderer::Override_Alpha_Blend_Enable(true);

	if (pass == 0)
	{
		Renderer::Set_Blend_Factors(RenderBlend_SrcAlpha, RenderBlend_InvSrcAlpha);

		if (W3DShaderManager::getCurrentShader() >= W3DShaderManager::ST_ROAD_BASE_NOISE1)
		{
			//second texture unit will contain a noise pass
			D3DXMATRIX curView;
			Matrix4x4 viewMatrix;
			Renderer::Get_Transform(RenderTransform_View, viewMatrix);
			To_D3DMATRIX(curView, viewMatrix);

			D3DXMATRIX inv;
			float det;
			D3DXMatrixInverse(&inv, &det, &curView);

			if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex)
				Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
			else
				Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Point);

			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
			// Two output coordinates are used.
			Renderer::Set_Texture_Transform_Count(1, 2);

			Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

			Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_Current);
			Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Modulate);
			Renderer::Set_Texture_Alpha_Argument(1, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Alpha_Argument(1, 2, RenderTextureArg_Current);
			Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Modulate);

			if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_ROAD_BASE_NOISE12)
			{
				//full shader, apply noise 1 in pass 0.
				Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(1));
				Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

				terrainShader2Stage.updateNoise1(&curView, &inv, false);	//get texture projection matrix
				Renderer::Set_Texture_Transform(1, To_Matrix4x4(curView));
			}
			else
			{
				//single noise texture shader
				if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_ROAD_BASE_NOISE1)
				{
					//cloud map
					Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(1));
					terrainShader2Stage.updateNoise1(&curView, &inv, false);	//update curView with texture matrix
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				}
				else
				{
					//light map
					Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(2));
					terrainShader2Stage.updateNoise2(&curView,&inv, false);	//update curView with texture matrix
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);
				}
				Renderer::Set_Texture_Transform(1, To_Matrix4x4(curView));
			}
		}
		else
		{
			//just base texturing
			Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Disable);
			Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
		}
	}
	else
	{
		//pass 1, apply additional noise pass
		D3DXMATRIX curView;
		Matrix4x4 viewMatrix;
		Renderer::Get_Transform(RenderTransform_View, viewMatrix);
		To_D3DMATRIX(curView, viewMatrix);

		D3DXMATRIX inv;
		float det;
		D3DXMatrixInverse(&inv, &det, &curView);

		if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex)
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
		else
			Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Point);

		Renderer::Set_Texture(1,W3DShaderManager::getShaderTexture(2));

		terrainShader2Stage.updateNoise2(&curView, &inv, false);	//update curView with texture matrix
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);

		Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
		// Two output coordinates are used.
		Renderer::Set_Texture_Transform_Count(1, 2);

		Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

#ifdef __APPLE__
		// This pass multiplies the frame buffer by the light map, masked by
		// D3DTOP_BLENDCURRENTALPHA against the alpha stage 0 leaves in CURRENT.
		// That mask is the texture alpha alone, which suits roads — their shape
		// lives in the texture — but not extra blend tiles, whose coverage lives
		// in the vertex alpha and never reaches the mask. Uncovered parts of a
		// tile quad therefore take the light map a second time on top of the one
		// the terrain pass already applied, and darken as grid aligned patches.
		// Masking by textureAlpha * diffuseAlpha covers both callers: roads keep
		// today's result because their vertex alpha is opaque.
		DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, 0xFFFFFFFF);
		DX8Wrapper::Set_DX8_Texture_Stage_State( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
		DX8Wrapper::Set_DX8_Texture_Stage_State( 0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
		DX8Wrapper::Set_DX8_Texture_Stage_State( 0, D3DTSS_COLOROP,   D3DTOP_SELECTARG2);
		DX8Wrapper::Set_DX8_Texture_Stage_State( 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );
		DX8Wrapper::Set_DX8_Texture_Stage_State( 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE );
		DX8Wrapper::Set_DX8_Texture_Stage_State( 0, D3DTSS_ALPHAOP,   D3DTOP_MODULATE );
#else
		//Copy alpha channel into stage 1 but mask out color channel by replacing with white.
		Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
		//Force color channel to white by copying the alpha into RGB
		Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse | RenderTextureArg_AlphaReplicate);
		Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_SelectArg2);
		Renderer::Set_Texture_Alpha_Argument(0, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Alpha_Argument(0, 2, RenderTextureArg_Diffuse);
		Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_SelectArg1);
#endif

		Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_Current);
		Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_BlendCurrentAlpha);
		Renderer::Set_Texture_Alpha_Argument(1, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Alpha_Argument(1, 2, RenderTextureArg_Current);
		Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);

		//Modulate into existing roads with clouds applied. - only apply where roads are transparent by
		//using road texture as a mask.
		Renderer::Set_Blend_Factors(RenderBlend_Zero, RenderBlend_SrcColor);

#ifdef __APPLE__
		// The texture transform is declared on stage 1 (TEXCOORDINDEX and
		// TEXTURETRANSFORMFLAGS above), and D3D8 feeds stage N from
		// D3DTS_TEXTURE0+N. Writing the lightmap matrix to slot 0 leaves stage 1
		// reading the cloud matrix pass 0 put in slot 1, so the lightmap drifts
		// along with the clouds and the blend tiles show up as moving squares.
		// Verified on macOS: routing it to slot 1 removes most of that artifact.
		DX8Wrapper::_Set_DX8_Transform(D3DTS_TEXTURE1, curView);
#else
		Renderer::Set_Texture_Transform(0, To_Matrix4x4(curView));
#endif
	}

	return TRUE;
}

void RoadShader2Stage::reset()
{
	ShaderClass::Invalidate();

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);

#ifdef __APPLE__
	DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, 0);
#endif
}

/** List of all custom shader lists - each list in this list contains variations of the same
	shader to allow it to work on different hardware configurations.
*/
W3DShaderInterface **MasterShaderList[]=
{
	TerrainShaderList,
	ShroudShaderList,
	FlatShroudShaderList,
	RoadShaderList,
	MaskShaderList,
	CloudShaderList,
	FlatTerrainShaderList,
	nullptr
};

/** List of all custom filter lists - each list in this list contains variations of the same
	filter to allow it to work on different hardware configurations.
*/
W3DFilterInterface **MasterFilterList[]=
{
	ScreenDefaultFilterList,
	ScreenBWFilterList,
	ScreenMotionBlurFilterList,
	ScreenCrossFadeFilterList,
	nullptr
};

// W3DShaderManager::W3DShaderManager =========================================
/** Constructor - just clears some variables */
//=============================================================================
W3DShaderManager::W3DShaderManager()
{
	m_currentShader = ST_INVALID;
	m_currentFilter = FT_NULL_FILTER;
	m_renderingToTexture = false;
	Int i;
	for (i=0; i<W3DShaderManager::ST_MAX; i++)
	{	W3DShaders[i]=nullptr;
		W3DShadersPassCount[i]=0;
	}
	for (i=0; i<FT_MAX; i++)
	{	W3DFilters[i]=nullptr;
	}
	for (i=0; i<8; i++)
	{
		m_Textures[i]=nullptr;
	}
	m_currentShader=(W3DShaderManager::ShaderTypes)-1;
}

// W3DShaderManager::init =======================================================
/** Walk through all shaders and find versions suitable for current hardware */
//=============================================================================
void W3DShaderManager::init()
{
	int i,j;

	// For now, check & see if we are gf3 or higher on the food chain.

	ChipsetType res=DC_UNKNOWN;
	if ((res=W3DShaderManager::getChipset()) != 0)
	{
		m_currentChipset = res;	//cache the current chipset.
		DEBUG_RENDER_CORE_MAC(("W3DShaderManager::init chipset=%d", (int)res));

		//Some of our effects require an offscreen render target, so try creating it here.
		Renderer::Initialize_View_Capture(RenderViewCapture_Tactical);
	}

	W3DShaderInterface **shaders;

	for (i=0; MasterShaderList[i] != nullptr; i++)
	{
		shaders=MasterShaderList[i];
		for (j=0; shaders[j] != nullptr; j++)
		{
			if (shaders[j]->init())
				break;	//found a working shader
		}
	}
	W3DFilterInterface **filters;

	for (i=0; MasterFilterList[i] != nullptr; i++)
	{
		filters=MasterFilterList[i];
		for (j=0; filters[j] != nullptr; j++)
		{
			if (filters[j]->init())
				break;	//found a working shader
		}
	}

	DEBUG_LOG(("ShaderManager ChipsetID %d", res));
}

// W3DShaderManager::shutdown =======================================================
/** Any shaders which allocate resources will be allowed to free them */
//=============================================================================
void W3DShaderManager::shutdown()
{
	Renderer::Release_View_Capture(RenderViewCapture_Tactical);
	m_renderingToTexture = false;
	m_currentShader = ST_INVALID;
	m_currentFilter = FT_NULL_FILTER;
	//release any assets associated with a shader (vertex/pixel shaders, textures, etc.)
	Int i=0;
	for (; i<W3DShaderManager::ST_MAX; i++) {
		if (W3DShaders[i]) {
			W3DShaders[i]->shutdown();
		}
	}

	for (i=0; i < FT_MAX; i++)
	{
		if (W3DFilters[i])
		{
			W3DFilters[i]->shutdown();
		}
	}
}

//=============================================================================
void W3DShaderManager::updateCloud()
{
	terrainShader2Stage.updateCloud();
}

// W3DShaderManager::getShaderPasses =======================================================
/** Return number of renderig passes required in perform the desired shader on current
	hardware.  App will need to re-render the polygons this many times to complete the
	effect.
 */
//=============================================================================
Int W3DShaderManager::getShaderPasses(ShaderTypes shader)
{
	return W3DShadersPassCount[shader];
}

// W3DShaderManager::setShader =======================================================
/** Must call this method before each rendering pass in order to perform proper D3D
	setup for each shader.
 */
//=============================================================================
void W3DShaderManager::pushCloudShadowToBackend(Bool enabled, TextureClass *cloudTexture)
{
	const float stretch = (float)(1.0 / (63.0 * MAP_XY_FACTOR / 2.0));
	Renderer::Set_Cloud_Shadow_Params(enabled ? true : false, terrainShader2Stage.m_xOffset, terrainShader2Stage.m_yOffset, stretch, cloudTexture);
}

static RenderWorldProjection getLightMapProjection()
{
	RenderWorldProjection projection;
	projection.offset_x = 0;
	projection.offset_y = 0;
	projection.scale_x = (float)(1.0 / (63.0 * MAP_XY_FACTOR / 2.0));
	projection.scale_y = projection.scale_x;
	projection.bias_u = 0;
	projection.bias_v = 0;
	return projection;
}

static RenderWorldProjection getCloudProjection()
{
	RenderWorldProjection projection = getLightMapProjection();
	projection.bias_u = terrainShader2Stage.m_xOffset;
	projection.bias_v = terrainShader2Stage.m_yOffset;
	return projection;
}

RenderGroundMaps W3DShaderManager::getGroundMaps(TextureClass *cloudTexture, TextureClass *lightMapTexture)
{
	RenderGroundMaps maps;
	maps.cloud_texture = cloudTexture;
	maps.cloud_projection = getCloudProjection();
	maps.light_map_texture = lightMapTexture;
	maps.light_map_projection = getLightMapProjection();
	return maps;
}

Int W3DShaderManager::setShader(ShaderTypes shader, Int pass)
{
	if (shader == m_currentShader && pass == m_currentShaderPass)
		return TRUE;	//shader is already set
	m_currentShader=shader;
	m_currentShaderPass = pass;
	if (W3DShaders[shader])
		return W3DShaders[shader]->set(pass);
	return FALSE;
}

// W3DShaderManager::resetShader =======================================================
/** Must call this method after all polygons and rendering passes have been submitted.
	This method allows D3D to reset itself to a default state that doesn't conflict
	with the WW3D2 Shader system.
 */
//=============================================================================
void W3DShaderManager::resetShader(ShaderTypes shader)
{
	if (m_currentShader == ST_INVALID)
		return;	//last shader is already reset.
	if (W3DShaders[shader])
		W3DShaders[shader]->reset();
	m_currentShader = ST_INVALID;
}
// W3DShaderManager::filterPreRender =======================================================
/** Call to view filter shaders before rendering starts.
 */
//=============================================================================
Bool W3DShaderManager::filterPreRender(FilterTypes filter, Bool &skipRender, CustomScenePassModes &scenePassMode)
{
	if (W3DFilters[filter])
	{	Bool result=W3DFilters[filter]->preRender(skipRender,scenePassMode);
		if (result)
			m_currentFilter = filter;
		return result;
	}
	return FALSE;
}

// W3DShaderManager::filterPostRender =======================================================
/** Call to view filter shaders after rendering is complete.
 */
//=============================================================================
Bool W3DShaderManager::filterPostRender(FilterTypes filter, FilterModes mode, Coord2D &scrollDelta, Bool &doExtraRender)
{
	if (W3DFilters[filter])
		return W3DFilters[filter]->postRender(mode, scrollDelta,doExtraRender);

	m_currentFilter = FT_NULL_FILTER;
	return FALSE;
}

// W3DShaderManager::filterPostRender =======================================================
/** Call to view filter shaders after rendering is complete.
 */
//=============================================================================
	static Bool filterSetup(FilterTypes filter, FilterModes mode);
Bool W3DShaderManager::filterSetup(FilterTypes filter, FilterModes mode)
{
	if (W3DFilters[filter])
		return W3DFilters[filter]->setup(mode);
	return FALSE;
}

/*Draws 2 triangles covering the viewport given the current render states*/
void W3DShaderManager::drawViewport(Int color)
{
	RenderScreenVertex v[4];
	W3DShaderManager_FillViewportQuad(v, color, FALSE);
	Renderer::Draw_Screen_Quad(v, 4, false);
}

// W3DShaderManager::startRenderToTexture =======================================================
/** Starts rendering to a texture.
 */
//=============================================================================
void W3DShaderManager::startRenderToTexture()
{
	DEBUG_ASSERTCRASH(!m_renderingToTexture, ("Already rendering to texture - cannot nest calls."));

	if (m_renderingToTexture ||
		!Renderer::Begin_View_Capture(RenderViewCapture_Tactical))
	{
		return;
	}

	m_renderingToTexture = true;
	if (TheGlobalData->m_showSoftWaterEdge)
	{
		//Soft water edges use frame buffer destination alpha so we must clear it to a known value.
		if (m_currentFilter == FT_VIEW_MOTION_BLUR_FILTER || m_currentFilter == FT_VIEW_CROSSFADE)
		{
			//these filters rely on the previous frame being visible so we must be careful about clearing
			//frame buffer.  Only clear the alpha channel
			Renderer::Set_Color_Write_Mask(RenderColorWrite_Alpha);	//only clear alpha
			ShaderClass shader=ShaderClass::_PresetOpaqueSolidShader;
			shader.Set_Depth_Compare(ShaderClass::PASS_ALWAYS);
			shader.Set_Depth_Mask(ShaderClass::DEPTH_WRITE_DISABLE);
			Renderer::Set_Shader(shader);

			VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
			Renderer::Set_Material(vmat);
			REF_PTR_RELEASE(vmat);	//no need to keep a reference since it's a preset.

			drawViewport(0x00ffffff | (((Int)(TheWaterTransparency->m_minWaterOpacity*255.0f)) <<24));
			Renderer::Set_Color_Write_Mask(RenderColorWrite_RGB);	//disable writes to alpha
		}
		else	//normal clear that overwrites everything.
			Renderer::Clear(true, false, Vector3( 0.0f, 0.0f, 0.0f ), TheWaterTransparency->m_minWaterOpacity);
	}
}

// W3DShaderManager::startRenderToTexture =======================================================
/** Ends rendering to a texture.
 */
//=============================================================================
Bool W3DShaderManager::endRenderToTexture()
{
	DEBUG_ASSERTCRASH(m_renderingToTexture, ("Not rendering to texture."));
	if (!m_renderingToTexture)
	{
		return FALSE;
	}

	Bool result = Renderer::End_View_Capture(RenderViewCapture_Tactical);
	DEBUG_ASSERTCRASH(result, ("Set target failed unexpectedly."));
	m_renderingToTexture = false;
	return result;
}

Bool W3DShaderManager::canRenderToTexture()
{
	return Renderer::Supports_View_Capture(RenderViewCapture_Tactical);
}

/**Returns texture containing the image that was last rendered using any of the effects requiring render target
textures.  Used mostly for cross-fading effects that need an unmodified version of the view before the effect
was applied.  NOTE: This texture does not survive device reset.. so quit effect on reset!*/
Bool W3DShaderManager::hasRenderTexture()
{
	return Renderer::Has_View_Capture(RenderViewCapture_Tactical);
}

Bool W3DShaderManager::isRenderingToTexture()
{
	return m_renderingToTexture ||
		Renderer::Is_View_Capture_Active(RenderViewCapture_Tactical);
}

enum GraphicsVenderID CPP_11(: Int)
{
	DC_NVIDIA_VENDOR_ID	= 0x10DE,
	DC_3DFX_VENDOR_ID	= 0x121A,
	DC_ATI_VENDOR_ID	= 0x1002
};

// W3DShaderManager::ChipsetType =======================================================
/** Returns the chipset used by the currently active rendering device.  Can be useful
	for coding around specific driver bugs.
 */
//=============================================================================
ChipsetType W3DShaderManager::getChipset()
{
	//check if globaldata has an override for current chipset
	if (TheGlobalData && TheGlobalData->m_chipSetType != DC_UNKNOWN)
		return (ChipsetType)TheGlobalData->m_chipSetType;

	ChipsetType chip=DC_UNKNOWN;
	RenderDeviceIdentity deviceIdentity = {};

	if (Renderer::Get_Device_Identity(deviceIdentity))
	{
		m_driverVersion = static_cast<__int64>(deviceIdentity.driver_version);

		if(deviceIdentity.vendor_id == DC_NVIDIA_VENDOR_ID)
		{
			m_currentVendor = DC_NVIDIA_VENDOR_ID;

			if (deviceIdentity.device_id == 0x20)
				return DC_TNT;

			if (deviceIdentity.device_id >= 0x28 && deviceIdentity.device_id < 0x100)
				return DC_TNT2;

			if ( (deviceIdentity.device_id >= 0x100 && deviceIdentity.device_id <= 0x103) ||	//GeForce
				 (deviceIdentity.device_id >= 0x110 && deviceIdentity.device_id <= 0x113) ||	//GeForce2 MX
						 (deviceIdentity.device_id >= 0x150 && deviceIdentity.device_id <= 0x153) )	//GeForce2
           		return DC_GEFORCE2;

			if (deviceIdentity.device_id >= 0x200 && deviceIdentity.device_id < 0x250)
				return DC_GEFORCE3;

			if (deviceIdentity.device_id >= 0x250)
				return DC_GEFORCE4;
		}
		else
		if(deviceIdentity.vendor_id == DC_3DFX_VENDOR_ID)
		{
			m_currentVendor = DC_3DFX_VENDOR_ID;

			if (deviceIdentity.device_id == 0x0002)
				return DC_VOODOO2;
			if (deviceIdentity.device_id == 0x0005)
				return DC_VOODOO3;
			if (deviceIdentity.device_id == 0x0008)	///@todo: Just guessing on this one - find actual Voodoo4 deviceID.
				return DC_VOODOO4;
			if (deviceIdentity.device_id == 0x0009)
				return DC_VOODOO5;
		}
		else
		if(deviceIdentity.vendor_id == DC_ATI_VENDOR_ID)
		{
			m_currentVendor = DC_ATI_VENDOR_ID;

			if (deviceIdentity.device_id == 0x5144)
				return DC_RADEON;
			if (deviceIdentity.device_id == 0x514C)
				return DC_RADEON_8500;
			if (deviceIdentity.device_id == 0x4e44)
				return DC_RADEON_9700;
		}

		//None of the vendor specific ID's matched so use generic means to classify the card
		Int maxTextures = deviceIdentity.max_simultaneous_textures;
		Real pixelShaderVersion;

		char buf[256];

		//Convert version to Real
		sprintf(buf,"%d.%d", deviceIdentity.pixel_shader_major, deviceIdentity.pixel_shader_minor);
		sscanf(buf,"%f",&pixelShaderVersion);

		DEBUG_RENDER_CORE_MAC(("getChipset: maxTex=%d psVer=%f psMajor=%d psMinor=%d", maxTextures, pixelShaderVersion, DX8Wrapper::Get_Current_Caps()->Get_Pixel_Shader_Major_Version(), DX8Wrapper::Get_Current_Caps()->Get_Pixel_Shader_Minor_Version()));

		if (maxTextures >= 4)
		{	if (pixelShaderVersion >= 1.1f)
				chip=DC_GENERIC_PIXEL_SHADER_1_1;
			if (pixelShaderVersion >= 1.4f)
				chip=DC_GENERIC_PIXEL_SHADER_1_4;
			if (maxTextures >= 8 && pixelShaderVersion >= 2.0f)
				chip=DC_GENERIC_PIXEL_SHADER_2_0;
		}

		DEBUG_RENDER_CORE_MAC(("getChipset: result=%d", (int)chip));
	}

	return chip;
}

//=============================================================================
// WaterRenderObjClass::LoadAndCreateShader
//=============================================================================
/** Loads and creates a D3D pixel or vertex shader.*/
//=============================================================================
HRESULT W3DShaderManager::LoadAndCreateD3DShader(const char* strFilePath, const DWORD* pDeclaration, DWORD Usage, Bool ShaderType, DWORD* pHandle)
{
	DEBUG_RENDER_CORE_MAC(("LoadAndCreateD3DShader: '%s' type=%s chipset=%d", strFilePath, ShaderType ? "VS" : "PS", (int)getChipset()));
	if (getChipset() < DC_GENERIC_PIXEL_SHADER_1_1)
		return E_FAIL;	//don't allow loading any shaders if hardware can't handle it.

	DWORD pipelineHandle = 0;
	if (Renderer::Load_Legacy_Shader(strFilePath, reinterpret_cast<const unsigned int *>(pDeclaration), Usage,
		ShaderType ? RenderShaderKind_Vertex : RenderShaderKind_Pixel, &pipelineHandle))
	{
		*pHandle = static_cast<DWORD>(pipelineHandle);
		return S_OK;
	}

	try
	{
		File *file = nullptr;
		HRESULT hr;

		file = TheFileSystem->openFile(strFilePath, File::READ | File::BINARY);
		if (file == nullptr)
		{
			OutputDebugString("Could not find file \n" );
			return E_FAIL;
		}

		FileInfo fileInfo;
		TheFileSystem->getFileInfo(AsciiString(strFilePath), &fileInfo);
		DWORD dwFileSize = fileInfo.sizeLow;

#ifdef __APPLE__
		const DWORD* pShader = (DWORD*)calloc(dwFileSize, 1);
#else
		const DWORD* pShader = (DWORD*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, dwFileSize);
#endif
		if (!pShader)
		{
			OutputDebugString( "Failed to allocate memory to load shader\n " );
			return E_FAIL;
		}

		file->read((void *)pShader, dwFileSize);

		file->close();
		file = nullptr;

		if (ShaderType) // SHADERTYPE_VERTEX
		{
			hr = Renderer::Create_Vertex_Shader(reinterpret_cast<const unsigned int *>(pDeclaration), reinterpret_cast<const unsigned int *>(pShader), Usage, pHandle) ? S_OK : E_FAIL;
		}
		else // SHADERTYPE_PIXEL
		{
			hr = Renderer::Create_Pixel_Shader(reinterpret_cast<const unsigned int *>(pShader), pHandle) ? S_OK : E_FAIL;
		}

#ifdef __APPLE__
		free((void*)pShader);
#else
		HeapFree(GetProcessHeap(), 0, (void*)pShader);
#endif

		if (FAILED(hr))
		{
			OutputDebugString( "Failed to create shader\n ");
			return E_FAIL;
		}
	}
	catch(...)
	{
		OutputDebugString( "Error opening file \n" );
		return E_FAIL;
	}

	return S_OK;
}

//For the MP test, we're enforcing high min-spec requirements that need to be verified.
#define MIN_INTEL_CPU_FREQ	1300
#define MIN_AMD_CPU_FREQ	1100
#define MIN_ACCEPTED_FREQUENCY	1300
#define MIN_ACCEPTED_MEMORY	(1024*1024*256)	//256 MB
#define MIN_ACCEPTED_TEXTURE_MEMORY	(1024*1024*30)	//30 MB

/**Hack to give gameengine access to this function*/
Bool testMinimumRequirements(ChipsetType *videoChipType, CpuType *cpuType, Int *cpuFreq, MemValueType *numRAM, Real *intBenchIndex, Real *floatBenchIndex, Real *memBenchIndex)
{
	return W3DShaderManager::testMinimumRequirements(videoChipType,cpuType,cpuFreq,numRAM,intBenchIndex,floatBenchIndex,memBenchIndex);
}

Bool W3DShaderManager::testMinimumRequirements(ChipsetType *videoChipType, CpuType *cpuType, Int *cpuFreq, MemValueType *numRAM, Real *intBenchIndex, Real *floatBenchIndex, Real *memBenchIndex)
{
	if (videoChipType)
		*videoChipType = getChipset();

	if (cpuType)
	{
		*cpuType = XX;	//unknown

#ifdef __APPLE__
		// The preset table only knows 2003-era x86 parts and matches CPU type by
		// equality, so Apple Silicon can never satisfy it and the detail level would
		// pin to the lowest tier. Report the fastest type the table knows, matching
		// how the Metal device already reports its capabilities and how
		// Init_Processor_Speed already reports a fixed clock.
		*cpuType = P4;
#else
		//Check if it's an Athlon
		if (CPUDetectClass::Get_Processor_Manufacturer() == CPUDetectClass::MANUFACTURER_AMD &&
				CPUDetectClass::Get_AMD_Processor() >= CPUDetectClass::AMD_PROCESSOR_ATHLON_025)
				*cpuType = K7;

		//Check if it's a P3
		if (CPUDetectClass::Get_Processor_Manufacturer() == CPUDetectClass::MANUFACTURER_INTEL &&
				CPUDetectClass::Get_Intel_Processor() >= CPUDetectClass::INTEL_PROCESSOR_PENTIUM_III_MODEL_7)
				*cpuType = P3;
		//Check if it's a P4
		if (CPUDetectClass::Get_Processor_Manufacturer() == CPUDetectClass::MANUFACTURER_INTEL &&
				CPUDetectClass::Get_Intel_Processor() >= CPUDetectClass::INTEL_PROCESSOR_PENTIUM4)
				*cpuType = P4;
#endif
	}

	if (cpuFreq)
		*cpuFreq=CPUDetectClass::Get_Processor_Speed();

	if (numRAM)
		*numRAM=CPUDetectClass::Get_Total_Physical_Memory();

	if (intBenchIndex && floatBenchIndex && memBenchIndex)
	{
		// TheSuperHackers @tweak Aliendroid1 19/06/2025 Legacy benchmarking code was removed.
		// Since modern hardware always meets the minimum requirements, we preset the benchmark "results" to a high value.
		*intBenchIndex = 10.0f;
		*floatBenchIndex = 10.0f;
		*memBenchIndex = 10.0f;
	}

	return TRUE;
}

/**Try to guess how well the video card will handle the game assuming very fast CPU*/
StaticGameLODLevel W3DShaderManager::getGPUPerformanceIndex()
{
	ChipsetType	chipType;
	StaticGameLODLevel detailSetting=STATIC_GAME_LOD_LOW;	//assume lowest settings for now.

	if ((chipType=getChipset()) != DC_UNKNOWN)
	{
		//a known video card so we can make some assumptions
		if (chipType >=	DC_GEFORCE2)
			detailSetting=STATIC_GAME_LOD_LOW;	//these cards need multiple terrain passes.
		if (chipType >= DC_GENERIC_PIXEL_SHADER_1_1)	//these cards can do terrain in single pass.
			detailSetting=STATIC_GAME_LOD_VERY_HIGH;
	}

	return detailSetting;
}

/**We need a hardware independent method to compare different CPU's.  For lack of anything better, we'll
use time to calculate PIE using a slow random number algorithm.*/

/**Used to test function call overhead*/
void add(float *sum,float *addend)
{
	*sum = *sum + *addend;
}

/**Returns seconds needed to run the test*/
Real W3DShaderManager::GetCPUBenchTime()
{
#ifdef __APPLE__
	return 0.0;
#else
	float ztot, yran, ymult, ymod, x, y, z, pi, prod;
    long int low, ixran, itot, j, iprod;

  	__int64 endTime64,freq64,startTime64;
	QueryPerformanceFrequency((LARGE_INTEGER *)&freq64);
	QueryPerformanceCounter((LARGE_INTEGER *)&startTime64);

    ztot = 0.0;
    low = 1;
    ixran = 1907;
    yran = 5813.0;
    ymult = 1307.0;
    ymod = 5471.0;
    itot = 560000;	//total iterations. This value ends up running at ~30 fps on our P4-2.2Ghz.

    for(j=1; j<=itot; j++)
    {
		iprod = 27611 * ixran;
		ixran = iprod - 74383*(long int)(iprod/74383);
		x = (float)ixran / 74383.0;
		prod = ymult * yran;
		yran = (prod - ymod*(long int)(prod/ymod));
		y = yran / ymod;
		z = x*x + y*y;
		add(&ztot,&z);
		if ( z <= 1.0 )
		{
		  low = low + 1;
		}
	}
	pi = 4.0 * (float)low/(float)itot;

	QueryPerformanceCounter((LARGE_INTEGER *)&endTime64);
	return ((double)(endTime64-startTime64)/(double)(freq64));
#endif
}


// W3DShaderManager::setShroudTex =======================================================
/** Puts the shroud texture into a texture stage.
 */
//=============================================================================
Int W3DShaderManager::setShroudTex(Int stage)
{
	//We need to scale so shroud texel stretches over one full terrain cell.  Each texel
	//is 1/128 the size of full texture. (assuming 128x128 vid-mem texture).
	W3DShroud *shroud;
	if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr)
	{
		Renderer::Set_Texture(stage, shroud->getShroudTexture());

		Renderer::Set_Texture_Coord_Source(stage, RenderTexcoordSource_CameraSpacePosition);
		Renderer::Set_Texture_Transform_Count(stage, 2);
		Renderer::Set_Texture_Color_Argument(stage, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Color_Argument(stage, 2, RenderTextureArg_Current);
		Renderer::Set_Texture_Alpha_Argument(stage, 1, RenderTextureArg_Texture);
		Renderer::Set_Texture_Alpha_Argument(stage, 2, RenderTextureArg_Current);
		Renderer::Set_Texture_Color_Operation(stage, RenderTextureOp_Modulate);
		Renderer::Set_Texture_Alpha_Operation(stage, RenderTextureOp_SelectArg2);

		D3DXMATRIX curView;
		Matrix4x4 viewMatrix;
		Renderer::Get_Transform(RenderTransform_View, viewMatrix);
		To_D3DMATRIX(curView, viewMatrix);

		D3DXMATRIX inv;
		float det;
		D3DXMatrixInverse(&inv, &det, &curView);

		D3DXMATRIX scale,offset;

		//We need to make all world coordinates be relative to the heightmap data origin since that
		//is where the shroud begins.

		float xoffset = 0;
		float yoffset = 0;
		Real width=shroud->getCellWidth();
		Real height=shroud->getCellHeight();

		if (TheTerrainRenderObject->getMap())
		{
			//subtract origin position from all coordinates.  Origin is shifted by 1 cell width/height to allow for unused border texels.
			xoffset = -(float)shroud->getDrawOriginX() + width;
			yoffset = -(float)shroud->getDrawOriginY() + height;
		}

		D3DXMatrixTranslation(&offset, xoffset, yoffset,0);

		width = 1.0f/(width*shroud->getTextureWidth());
		height = 1.0f/(height*shroud->getTextureHeight());
		Renderer::Set_Shroud_Texture_Params(xoffset, yoffset, width, height);
		D3DXMatrixScaling(&scale, width, height, 1);
		curView = (inv * offset) * scale;
		Renderer::Set_Texture_Transform(stage, To_Matrix4x4(curView));
		return TRUE;
	}
	return FALSE;
}



Int FlatTerrainShader2Stage::init()
{
	//no special device validation needed - anything in our min spec should handle this.

	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE]=1;
	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1]=2;
	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE2]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE2]=2;
	W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12]=&flatTerrainShader2Stage;
	W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12]=2;

	return TRUE;
}

void FlatTerrainShader2Stage::reset()
{
	Renderer::Override_Terrain_Blend(false);
	ShaderClass::Invalidate();

	//Free references to textures
	Renderer::Bind_Texture_Raw(0, nullptr);
	Renderer::Bind_Texture_Raw(1, nullptr);

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);
}


Int FlatTerrainShader2Stage::set(Int pass)
{
	if (Renderer::Has_Shader_Pipeline())
	{
		Renderer::Override_Terrain_Blend(true);
	}
	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	Renderer::Apply_Render_State_Changes();

	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Point, RenderTextureFilter_Point);
		Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Linear);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(0, RenderTextureFilter_Point);
		Renderer::Set_Texture_Mip_Filter(1, RenderTextureFilter_Point);
	}

	switch (pass)
	{
		case 0:

			Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

			// Modulate the diffuse color with the texture as lighting comes from diffuse.
			Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse);
			if (W3DShaderManager::getShaderTexture(0)) {
				Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(0));
				Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
				Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Current);
				Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_Modulate);
				Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Disable);

				Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
				Renderer::Set_Texture_Transform_Count(0, 2);

				//We need to scale so shroud texel stretches over one full terrain cell.  Each texel
				//is 1/128 the size of full texture. (assuming 128x128 vid-mem texture).
				W3DShroud *shroud;
				if ((shroud=TheTerrainRenderObject->getShroud()) != nullptr)
				{
					D3DXMATRIX curView;
					Matrix4x4 viewMatrix;
					Renderer::Get_Transform(RenderTransform_View, viewMatrix);
					To_D3DMATRIX(curView, viewMatrix);

					D3DXMATRIX inv;
					float det;
					D3DXMatrixInverse(&inv, &det, &curView);

					D3DXMATRIX scale,offset;

					//We need to make all world coordinates be relative to the heightmap data origin since that
					//is where the shroud begins.

					float xoffset = 0;
					float yoffset = 0;
					Real width=shroud->getCellWidth();
					Real height=shroud->getCellHeight();

					if (TheTerrainRenderObject->getMap())
					{
						//subtract origin position from all coordinates.  Origin is shifted by 1 cell width/height to allow for unused border texels.
						xoffset = -(float)shroud->getDrawOriginX() + width;
						yoffset = -(float)shroud->getDrawOriginY() + height;
					}

					D3DXMatrixTranslation(&offset, xoffset, yoffset,0);

					width = 1.0f/(width*shroud->getTextureWidth());
					height = 1.0f/(height*shroud->getTextureHeight());
					Renderer::Set_Shroud_Texture_Params(xoffset, yoffset, width, height);
					D3DXMatrixScaling(&scale, width, height, 1);
					curView = (inv * offset) * scale;
					Renderer::Set_Texture_Transform(0, To_Matrix4x4(curView));
				}
			}	else {
				Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_SelectArg2);
				Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);
			}
			Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Disable);

			Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);

			// Modulate the diffuse color with the texture as lighting comes from diffuse.
			Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_Current);
			Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Modulate);
			Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 0);
			Renderer::Set_Texture_Transform_Count(1, 0);
			Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 0);
			Renderer::Set_Alpha_Blend_Enable(false);
			break;
		case 1:
			// Noise/cloud pass
			D3DXMATRIX curView;
			Matrix4x4 viewMatrix;
			Renderer::Get_Transform(RenderTransform_View, viewMatrix);
			To_D3DMATRIX(curView, viewMatrix);

			//these states apply to all noise/cloud combination passes
			Renderer::Set_Texture_Color_Argument(0, 1, RenderTextureArg_Texture);
			Renderer::Set_Texture_Color_Argument(0, 2, RenderTextureArg_Diffuse);
			Renderer::Set_Texture_Color_Operation(0, RenderTextureOp_SelectArg1);
			Renderer::Set_Texture_Alpha_Operation(0, RenderTextureOp_Disable);

			Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_CameraSpacePosition);
			// Two output coordinates are used.
			Renderer::Set_Texture_Transform_Count(0, 2);
			Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);

			//blend into frame buffer
			Renderer::Set_Alpha_Blend_Enable(true);
			Renderer::Set_Blend_Factors(RenderBlend_DestColor, RenderBlend_Zero);

			D3DXMATRIX inv;
			float det;
			D3DXMatrixInverse(&inv, &det, &curView);

			if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12)
			{
				//setup cloud pass

				terrainShader2Stage.updateNoise1(&curView,&inv);	//update curView with texture matrix
				Renderer::Set_Texture_Transform(0, To_Matrix4x4(curView));
				//clouds always need bilinear filtering
				Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));

				//setup noise pass

				terrainShader2Stage.updateNoise2(&curView,&inv);
				Renderer::Set_Texture_Transform(1, To_Matrix4x4(curView));
				//noise always needs point/linear filtering.  Why point!?
				Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);

				Renderer::Set_Texture_Color_Argument(1, 1, RenderTextureArg_Texture);
				Renderer::Set_Texture_Color_Argument(1, 2, RenderTextureArg_Current);
				Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Modulate);
				Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
				Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_CameraSpacePosition);
				// Two output coordinates are used.
				Renderer::Set_Texture_Transform_Count(1, 2);

				Renderer::Set_Texture_Address_Mode(1, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
				Renderer::Bind_Texture_Raw(1, W3DShaderManager::getShaderTexture(3));
			}
			else
			{
				//only 1 noise or cloud texture
				// Now setup the texture pipeline.
				if (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1)
				{
					//setup cloud pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(2));
					terrainShader2Stage.updateNoise1(&curView,&inv);	//update curView with texture matrix
					Renderer::Set_Texture_Min_Mag_Filter(0, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
				}
				else
				{
					//setup noise pass
					Renderer::Bind_Texture_Raw(0, W3DShaderManager::getShaderTexture(3));
					terrainShader2Stage.updateNoise2(&curView,&inv);	//update curView with texture matrix
					Renderer::Set_Texture_Min_Mag_Filter(1, RenderTextureFilter_Point, RenderTextureFilter_Linear);
				}

				Renderer::Set_Texture_Color_Operation(1, RenderTextureOp_Disable);
				Renderer::Set_Texture_Alpha_Operation(1, RenderTextureOp_Disable);
				Renderer::Set_Texture_Transform(0, To_Matrix4x4(curView));
			}
			break;
	}

	return TRUE;
}






Int FlatTerrainShaderPixelShader::shutdown()
{
	if (m_dwBasePixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBasePixelShader);

	if (m_dwBase0PixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBase0PixelShader);

	if (m_dwBaseNoise1PixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBaseNoise1PixelShader);

	if (m_dwBaseNoise2PixelShader)
		Renderer::Delete_Pixel_Shader(m_dwBaseNoise2PixelShader);

	m_dwBasePixelShader=0;
	m_dwBase0PixelShader=0;
	m_dwBaseNoise1PixelShader=0;
	m_dwBaseNoise2PixelShader=0;

	return TRUE;
}

Int FlatTerrainShaderPixelShader::init()
{
	Int res;

#ifdef DISABLE_PIXEL_SHADERS
	return false;
#endif

	//this shader will also use the 2Stage shader for some of the passes so initialize it too.
	if ((res=W3DShaderManager::getChipset()) >= DC_GENERIC_PIXEL_SHADER_1_1)
	{
		if (res >= DC_GENERIC_PIXEL_SHADER_1_1)
		{
			//this shader needs some assets that need to be loaded
			//shader decleration
			DWORD Declaration[]=
			{
				(D3DVSD_STREAM(0)),
				(D3DVSD_REG(0, D3DVSDT_FLOAT3)), // Position
				(D3DVSD_REG(1, D3DVSDT_D3DCOLOR)), // Diffuse
				(D3DVSD_REG(2, D3DVSDT_FLOAT2)), //  Texture Coordinates
				(D3DVSD_REG(3, D3DVSDT_FLOAT2)), //  Texture Coordinates
				(D3DVSD_END())
			};

			//base version which doesn't apply any noise textures.
			HRESULT hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\fterrain.pso", &Declaration[0], 0, false, &m_dwBasePixelShader);
			if (FAILED(hr))
				return FALSE;

			//base version which doesn't apply any shroud textures.
			hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\fterrain0.pso", &Declaration[0], 0, false, &m_dwBase0PixelShader);
			if (FAILED(hr))
				return FALSE;

			//version which blends 1 noise texture.
			hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\fterrainnoise.pso", &Declaration[0], 0, false, &m_dwBaseNoise1PixelShader);
			if (FAILED(hr))
				return FALSE;

			//version which blends 2 noise textures.
			hr = W3DShaderManager::LoadAndCreateD3DShader("shaders\\fterrainnoise2.pso", &Declaration[0], 0, false, &m_dwBaseNoise2PixelShader);
			if (FAILED(hr))
				return FALSE;

			W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE]=&flatTerrainShaderPixelShader;
			W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1]=&flatTerrainShaderPixelShader;
			W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE2]=&flatTerrainShaderPixelShader;
			W3DShaders[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12]=&flatTerrainShaderPixelShader;
			W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE]=1;
			W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1]=1;
			W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE2]=1;
			W3DShadersPassCount[W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12]=1;
			return TRUE;
		}
	}
	return FALSE;
}

Int FlatTerrainShaderPixelShader::set(Int pass)
{
	//setup base pass
	Int curStage = 1;
	// setup terrain [3/31/2003]

	Renderer::Set_Texture_Address_Mode(0, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
	Renderer::Set_Texture(0, W3DShaderManager::getShaderTexture(2));
	Renderer::Set_Texture(1, W3DShaderManager::getShaderTexture(2));
	//force WW3D2 system to set it's states so it won't later overwrite our custom settings.
	Renderer::Apply_Render_State_Changes();




	Renderer::Set_Texture_Address_Mode(curStage, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
	//tell pixel shader which UV set to use for each stage
	Renderer::Set_Texture_Coord_Source(curStage, RenderTexcoordSource_MeshUV, 0);
	Renderer::Set_Texture_Transform_Count(curStage, 0);

	if (TheGlobalData && (TheGlobalData->m_bilinearTerrainTex || TheGlobalData->m_trilinearTerrainTex)) {
		Renderer::Set_Texture_Min_Mag_Filter(curStage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Min_Mag_Filter(curStage, RenderTextureFilter_Point, RenderTextureFilter_Point);
	}
	if (TheGlobalData && TheGlobalData->m_trilinearTerrainTex) {
		Renderer::Set_Texture_Mip_Filter(curStage, RenderTextureFilter_Linear);
	} else {
		Renderer::Set_Texture_Mip_Filter(curStage, RenderTextureFilter_Point);
	}

	curStage = 0;

	W3DShroud *shroud = TheTerrainRenderObject->getShroud();
	if (shroud) {

		Renderer::Set_Texture_Coord_Source(curStage, RenderTexcoordSource_CameraSpacePosition);
		Renderer::Set_Texture_Transform_Count(curStage, 2);

		//We need to scale so shroud texel stretches over one full terrain cell.  Each texel
		//is 1/128 the size of full texture. (assuming 128x128 vid-mem texture).
		{
			D3DXMATRIX curView;
			Matrix4x4 viewMatrix;
			Renderer::Get_Transform(RenderTransform_View, viewMatrix);
			To_D3DMATRIX(curView, viewMatrix);

			D3DXMATRIX inv;
			float det;
			D3DXMatrixInverse(&inv, &det, &curView);

			D3DXMATRIX scale,offset;

			//We need to make all world coordinates be relative to the heightmap data origin since that
			//is where the shroud begins.

			float xoffset = 0;
			float yoffset = 0;
			Real width=shroud->getCellWidth();
			Real height=shroud->getCellHeight();

			if (TheTerrainRenderObject->getMap())
			{
				//subtract origin position from all coordinates.  Origin is shifted by 1 cell width/height to allow for unused border texels.
				xoffset = -(float)shroud->getDrawOriginX() + width;
				yoffset = -(float)shroud->getDrawOriginY() + height;
			}

			D3DXMatrixTranslation(&offset, xoffset, yoffset,0);

			width = 1.0f/(width*shroud->getTextureWidth());
			height = 1.0f/(height*shroud->getTextureHeight());
			Renderer::Set_Shroud_Texture_Params(xoffset, yoffset, width, height);
			D3DXMatrixScaling(&scale, width, height, 1);
			curView = (inv * offset) * scale;
			Renderer::Set_Texture_Transform(curStage, To_Matrix4x4(curView));
		}
		Renderer::Set_Texture_Address_Mode(curStage, RenderTextureAddress_Clamp, RenderTextureAddress_Clamp);
		Renderer::Set_Texture_Min_Mag_Filter(curStage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);
		Renderer::Bind_Texture_Raw(curStage, shroud->getShroudTexture());
		curStage++;
		if (curStage==1) curStage++;
	}

	Bool doNoise1 = (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE1 ||
						W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12);
	if (doNoise1) {
		// Cloud pass.
		D3DXMATRIX curView;
		Matrix4x4 viewMatrix;
		Renderer::Get_Transform(RenderTransform_View, viewMatrix);
		To_D3DMATRIX(curView, viewMatrix);

		D3DXMATRIX inv;
		float det;
		D3DXMatrixInverse(&inv, &det, &curView);

		Renderer::Set_Texture_Coord_Source(curStage, RenderTexcoordSource_CameraSpacePosition);
		// Two output coordinates are used.
		Renderer::Set_Texture_Transform_Count(curStage, 2);

		Renderer::Set_Texture_Address_Mode(curStage, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
		Renderer::Bind_Texture_Raw(curStage, W3DShaderManager::getShaderTexture(2));
		terrainShader2Stage.updateNoise1(&curView,&inv);	//update curView with texture matrix
		Renderer::Set_Texture_Transform(curStage, To_Matrix4x4(curView));
		Renderer::Set_Texture_Min_Mag_Filter(curStage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

		curStage++;
		if (curStage==1) curStage++;
	}

	Bool doNoise2 = (W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE2 ||
						W3DShaderManager::getCurrentShader() == W3DShaderManager::ST_FLAT_TERRAIN_BASE_NOISE12);
	if (doNoise2)
	{
		D3DXMATRIX curView;
		Matrix4x4 viewMatrix;
		Renderer::Get_Transform(RenderTransform_View, viewMatrix);
		To_D3DMATRIX(curView, viewMatrix);

		D3DXMATRIX inv;
		float det;
		D3DXMatrixInverse(&inv, &det, &curView);

		Renderer::Set_Texture_Coord_Source(curStage, RenderTexcoordSource_CameraSpacePosition);
		// Two output coordinates are used.
		Renderer::Set_Texture_Transform_Count(curStage, 2);

		Renderer::Set_Texture_Address_Mode(curStage, RenderTextureAddress_Wrap, RenderTextureAddress_Wrap);
		Renderer::Bind_Texture_Raw(curStage, W3DShaderManager::getShaderTexture(3));
		terrainShader2Stage.updateNoise2(&curView,&inv);	//update curView with texture matrix
		Renderer::Set_Texture_Transform(curStage, To_Matrix4x4(curView));
		Renderer::Set_Texture_Min_Mag_Filter(curStage, RenderTextureFilter_Linear, RenderTextureFilter_Linear);

		curStage++;
		if (curStage==1) curStage++;
	}
	if (curStage<2) {
		Renderer::Set_Pixel_Shader_Raw(m_dwBase0PixelShader);
	}	else if (curStage==2) {
		Renderer::Set_Pixel_Shader_Raw(m_dwBasePixelShader);
	}	else if (curStage==3) {
		Renderer::Set_Pixel_Shader_Raw(m_dwBaseNoise1PixelShader);
	}else if (curStage==4) {
		Renderer::Set_Pixel_Shader_Raw(m_dwBaseNoise2PixelShader);
	}
#if defined(GGC_RENDER_BACKEND_BGFX)
	Renderer::Set_Alpha_Blend_Enable(false);
#else
	DX8Wrapper::_Get_D3D_Device8()->SetRenderState(D3DRS_ALPHABLENDENABLE, false);
#endif
	Renderer::Apply_Render_State_Changes();
	Renderer::Bind_Texture_Raw(curStage, W3DShaderManager::getShaderTexture(3));
	return TRUE;
}

void FlatTerrainShaderPixelShader::reset()
{
	Renderer::Override_Terrain_Blend(false);
	Renderer::Bind_Texture_Raw(2, nullptr);	//release reference to any texture
	Renderer::Bind_Texture_Raw(3, nullptr);	//release reference to any texture

	Renderer::Set_Pixel_Shader_Raw(0);	//turn off pixel shader

	Renderer::Bind_Texture_Raw(0, nullptr);
	Renderer::Bind_Texture_Raw(1, nullptr);

	Renderer::Set_Texture_Transform_Count(0, 0);
	Renderer::Set_Texture_Coord_Source(0, RenderTexcoordSource_MeshUV, 0);

	Renderer::Set_Texture_Transform_Count(1, 0);
	Renderer::Set_Texture_Coord_Source(1, RenderTexcoordSource_MeshUV, 1);

	Renderer::Set_Texture_Transform_Count(2, 0);
	Renderer::Set_Texture_Coord_Source(2, RenderTexcoordSource_MeshUV, 2);

	Renderer::Set_Texture_Transform_Count(3, 0);
	Renderer::Set_Texture_Coord_Source(3, RenderTexcoordSource_MeshUV, 3);


	Renderer::Invalidate_Cached_Render_States();
}





