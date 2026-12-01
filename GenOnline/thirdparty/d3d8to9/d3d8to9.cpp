/**
 * Copyright (C) 2015 Patrick Mours. All rights reserved.
 * License: https://github.com/crosire/d3d8to9#license
 */

#include "d3d8to9.hpp"
#include "include/GenOnlineD3D8To9.h"

static bool BackendEnabled = true;
static bool BackendBorderless = true;

extern "C" void GenOnlineD3D8To9SetOptions(bool enabled, bool borderless)
{
	BackendEnabled = enabled;
	BackendBorderless = borderless;
}

extern "C" bool GenOnlineD3D8To9IsEnabled()
{
	return BackendEnabled;
}

extern "C" bool GenOnlineD3D8To9IsBorderless()
{
	return BackendEnabled && BackendBorderless;
}

void BuildPresentParameters(D3DPRESENT_PARAMETERS8 &Input, D3DPRESENT_PARAMETERS &Output, bool FlipEx, D3DDISPLAYMODEEX &FullscreenMode)
{
	ConvertPresentParameters(Input, Output);

	// A windowed game also presents through the flip model when the device is D3D9Ex.
	if ((!Input.Windowed && GenOnlineD3D8To9IsBorderless()) || (Input.Windowed && FlipEx))
	{
		Output.Windowed = TRUE;
		Output.FullScreen_RefreshRateInHz = 0;
		// The flip model has no multisampling and needs a second back buffer to queue frames.
		Output.MultiSampleType = D3DMULTISAMPLE_NONE;
		Output.MultiSampleQuality = 0;
		if (FlipEx)
		{
			Output.SwapEffect = D3DSWAPEFFECT_FLIPEX;
			Output.Flags &= ~D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
		}
		else
		{
			Output.SwapEffect = D3DSWAPEFFECT_DISCARD;
		}
		if (Output.BackBufferCount < 2)
			Output.BackBufferCount = 2;
		// A windowed swap chain accepts only the immediate and the one vertical blank intervals.
		if (Output.PresentationInterval == D3DPRESENT_INTERVAL_TWO || Output.PresentationInterval == D3DPRESENT_INTERVAL_THREE || Output.PresentationInterval == D3DPRESENT_INTERVAL_FOUR)
			Output.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
	}

	FullscreenMode = {};
	FullscreenMode.Size = sizeof(D3DDISPLAYMODEEX);
	FullscreenMode.Width = Output.BackBufferWidth;
	FullscreenMode.Height = Output.BackBufferHeight;
	FullscreenMode.RefreshRate = Output.FullScreen_RefreshRateInHz;
	FullscreenMode.Format = Output.BackBufferFormat;
	FullscreenMode.ScanLineOrdering = D3DSCANLINEORDERING_PROGRESSIVE;
}

extern "C" IDirect3D8 *__stdcall GenOnlineD3D8To9Create(unsigned int SDKVersion)
{
	UNREFERENCED_PARAMETER(SDKVersion);

	IDirect3D9Ex *d3dex = nullptr;
	if (SUCCEEDED(Direct3DCreate9Ex(D3D_SDK_VERSION, &d3dex)) && d3dex != nullptr)
		return new Direct3D8(d3dex, d3dex);

	// Without D3D9Ex the backend runs on plain D3D9, which still has the managed pool.
	IDirect3D9 *const d3d = Direct3DCreate9(D3D_SDK_VERSION);
	if (d3d == nullptr)
		return nullptr;

	return new Direct3D8(d3d, nullptr);
}
