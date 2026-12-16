/**
 * Copyright (C) 2015 Patrick Mours. All rights reserved.
 * License: https://github.com/crosire/d3d8to9#license
 */

#include "d3d8to9.hpp"
#include "include/GenOnlineD3D8To9.h"
#include <dxgi.h>

static GenOnlineD3D8To9FailureCount CreateDeviceFailures;

static const char *SwapEffectName(D3DSWAPEFFECT SwapEffect)
{
	switch (SwapEffect)
	{
	case D3DSWAPEFFECT_FLIPEX: return "flipex";
	case D3DSWAPEFFECT_FLIP: return "flip";
	case D3DSWAPEFFECT_COPY: return "copy";
	default: return "discard";
	}
}

// D3D9 has no query for the memory of an adapter, so DXGI answers for the adapter with the same LUID.
static void LogAdapterMemory(IDirect3D9Ex *Direct3D, UINT Adapter)
{
	LUID Luid = {};
	if (FAILED(Direct3D->GetAdapterLUID(Adapter, &Luid)))
		return;

	HMODULE Dxgi = LoadLibraryExA("dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (Dxgi == nullptr)
		return;

	typedef HRESULT(WINAPI *CreateFactoryFunction)(REFIID, void **);
	const auto CreateFactory = reinterpret_cast<CreateFactoryFunction>(GetProcAddress(Dxgi, "CreateDXGIFactory1"));
	IDXGIFactory1 *Factory = nullptr;
	if (CreateFactory != nullptr && SUCCEEDED(CreateFactory(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&Factory))))
	{
		IDXGIAdapter1 *DxgiAdapter = nullptr;
		for (UINT Index = 0; Factory->EnumAdapters1(Index, &DxgiAdapter) != DXGI_ERROR_NOT_FOUND; ++Index)
		{
			DXGI_ADAPTER_DESC1 Desc;
			if (SUCCEEDED(DxgiAdapter->GetDesc1(&Desc)) && Desc.AdapterLuid.LowPart == Luid.LowPart && Desc.AdapterLuid.HighPart == Luid.HighPart)
			{
				GenOnlineD3D8To9Log("[RENDER] d3d9ex: video memory dedicated=%uMB dedicated_system=%uMB shared=%uMB",
					static_cast<unsigned>(Desc.DedicatedVideoMemory >> 20), static_cast<unsigned>(Desc.DedicatedSystemMemory >> 20), static_cast<unsigned>(Desc.SharedSystemMemory >> 20));
			}
			DxgiAdapter->Release();
		}
		Factory->Release();
	}
	FreeLibrary(Dxgi);
}

static const D3DFORMAT AdapterFormats[] = {
	D3DFMT_A8R8G8B8,
	D3DFMT_X8R8G8B8,
	D3DFMT_R5G6B5,
	D3DFMT_X1R5G5B5,
	D3DFMT_A1R5G5B5
};

Direct3D8::Direct3D8(IDirect3D9 *ProxyInterface, IDirect3D9Ex *ProxyInterfaceEx) :
	ProxyInterface(ProxyInterface), ProxyInterfaceEx(ProxyInterfaceEx)
{
	D3DDISPLAYMODE pMode;

	CurrentAdapterCount = ProxyInterface->GetAdapterCount();
	if (CurrentAdapterCount > MAX_ADAPTERS)
		CurrentAdapterCount = MAX_ADAPTERS;

	for (UINT Adapter = 0; Adapter < CurrentAdapterCount; Adapter++)
	{
		for (D3DFORMAT Format : AdapterFormats)
		{
			const UINT ModeCount = ProxyInterface->GetAdapterModeCount(Adapter, Format);

			for (UINT Mode = 0; Mode < ModeCount; Mode++)
			{
				ProxyInterface->EnumAdapterModes(Adapter, Format, Mode, &pMode);
				CurrentAdapterModes[Adapter].push_back(pMode);
				CurrentAdapterModeCount[Adapter]++;
			}
		}
	}
}
Direct3D8::~Direct3D8()
{
}

HRESULT STDMETHODCALLTYPE Direct3D8::QueryInterface(REFIID riid, void **ppvObj)
{
	if (ppvObj == nullptr)
		return E_POINTER;

	if (riid == __uuidof(IDirect3D8) ||
		riid == __uuidof(IUnknown))
	{
		AddRef();
		*ppvObj = static_cast<IDirect3D8 *>(this);

		return S_OK;
	}

	return ProxyInterface->QueryInterface(ConvertREFIID(riid), ppvObj);
}
ULONG STDMETHODCALLTYPE Direct3D8::AddRef()
{
	return ProxyInterface->AddRef();
}
ULONG STDMETHODCALLTYPE Direct3D8::Release()
{
	const ULONG LastRefCount = ProxyInterface->Release();

	if (LastRefCount == 0)
		delete this;

	return LastRefCount;
}

HRESULT STDMETHODCALLTYPE Direct3D8::RegisterSoftwareDevice(void *pInitializeFunction)
{
	return ProxyInterface->RegisterSoftwareDevice(pInitializeFunction);
}
UINT STDMETHODCALLTYPE Direct3D8::GetAdapterCount()
{
	return CurrentAdapterCount;
}
HRESULT STDMETHODCALLTYPE Direct3D8::GetAdapterIdentifier(UINT Adapter, DWORD Flags, D3DADAPTER_IDENTIFIER8 *pIdentifier)
{
	if (pIdentifier == nullptr)
		return D3DERR_INVALIDCALL;

	D3DADAPTER_IDENTIFIER9 AdapterIndentifier;

	if ((Flags & D3DENUM_NO_WHQL_LEVEL) == 0)
	{
		Flags |= D3DENUM_WHQL_LEVEL;
	}
	else
	{
		Flags ^= D3DENUM_NO_WHQL_LEVEL;
	}

	const HRESULT hr = ProxyInterface->GetAdapterIdentifier(Adapter, Flags, &AdapterIndentifier);
	if (FAILED(hr))
		return hr;

	ConvertAdapterIdentifier(AdapterIndentifier, *pIdentifier);

	return D3D_OK;
}
UINT STDMETHODCALLTYPE Direct3D8::GetAdapterModeCount(UINT Adapter)
{
	return CurrentAdapterModeCount[Adapter];
}
HRESULT STDMETHODCALLTYPE Direct3D8::EnumAdapterModes(UINT Adapter, UINT Mode, D3DDISPLAYMODE *pMode)
{
	if (pMode == nullptr || !(Adapter < CurrentAdapterCount && Mode < CurrentAdapterModeCount[Adapter]))
		return D3DERR_INVALIDCALL;

	pMode->Format = CurrentAdapterModes[Adapter].at(Mode).Format;
	pMode->Height = CurrentAdapterModes[Adapter].at(Mode).Height;
	pMode->RefreshRate = CurrentAdapterModes[Adapter].at(Mode).RefreshRate;
	pMode->Width = CurrentAdapterModes[Adapter].at(Mode).Width;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3D8::GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE *pMode)
{
	return ProxyInterface->GetAdapterDisplayMode(Adapter, pMode);
}
HRESULT STDMETHODCALLTYPE Direct3D8::CheckDeviceType(UINT Adapter, D3DDEVTYPE CheckType, D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, BOOL bWindowed)
{
	return ProxyInterface->CheckDeviceType(Adapter, CheckType, DisplayFormat, BackBufferFormat, bWindowed);
}
HRESULT STDMETHODCALLTYPE Direct3D8::CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat)
{
	if (CheckFormat == D3DFMT_UYVY ||
		CheckFormat == D3DFMT_YUY2 ||
		CheckFormat == MAKEFOURCC('Y', 'V', '1', '2') ||
		CheckFormat == MAKEFOURCC('N', 'V', '1', '2'))
	{
		return D3DERR_NOTAVAILABLE;
	}

	return ProxyInterface->CheckDeviceFormat(Adapter, DeviceType, AdapterFormat, Usage, RType, CheckFormat);
}
HRESULT STDMETHODCALLTYPE Direct3D8::CheckDeviceMultiSampleType(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SurfaceFormat, BOOL Windowed, D3DMULTISAMPLE_TYPE MultiSampleType)
{
	// Borderless fullscreen renders into a multisampled windowed target, so its support is that of a windowed device.
	if (!Windowed && GenOnlineD3D8To9IsBorderless())
		Windowed = TRUE;

	return ProxyInterface->CheckDeviceMultiSampleType(Adapter, DeviceType, SurfaceFormat, Windowed, MultiSampleType, nullptr);
}
HRESULT STDMETHODCALLTYPE Direct3D8::CheckDepthStencilMatch(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, D3DFORMAT RenderTargetFormat, D3DFORMAT DepthStencilFormat)
{
	return ProxyInterface->CheckDepthStencilMatch(Adapter, DeviceType, AdapterFormat, RenderTargetFormat, DepthStencilFormat);
}
HRESULT STDMETHODCALLTYPE Direct3D8::GetDeviceCaps(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS8 *pCaps)
{
	if (pCaps == nullptr)
		return D3DERR_INVALIDCALL;

	D3DCAPS9 DeviceCaps;

	const HRESULT hr = ProxyInterface->GetDeviceCaps(Adapter, DeviceType, &DeviceCaps);
	if (FAILED(hr))
		return hr;

	ConvertCaps(DeviceCaps, *pCaps);

	return D3D_OK;
}
HMONITOR STDMETHODCALLTYPE Direct3D8::GetAdapterMonitor(UINT Adapter)
{
	return ProxyInterface->GetAdapterMonitor(Adapter);
}
HRESULT STDMETHODCALLTYPE Direct3D8::CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS8 *pPresentationParameters, IDirect3DDevice8 **ppReturnedDeviceInterface)
{
	if (pPresentationParameters == nullptr || ppReturnedDeviceInterface == nullptr)
		return D3DERR_INVALIDCALL;

	*ppReturnedDeviceInterface = nullptr;

	D3DPRESENT_PARAMETERS PresentParams;
	D3DDISPLAYMODEEX FullscreenMode;
	BuildPresentParameters(*pPresentationParameters, PresentParams, ProxyInterfaceEx != nullptr, FullscreenMode);

	IDirect3DDevice9 *DeviceInterface = nullptr;
	IDirect3DDevice9Ex *DeviceInterfaceEx = nullptr;

	HRESULT hr;
	if (ProxyInterfaceEx != nullptr)
	{
		// The behavior flags pass through unchanged because D3DCREATE_FPU_PRESERVE keeps the lockstep simulation deterministic.
		hr = ProxyInterfaceEx->CreateDeviceEx(Adapter, DeviceType, hFocusWindow, BehaviorFlags, &PresentParams, PresentParams.Windowed ? nullptr : &FullscreenMode, &DeviceInterfaceEx);
		if (FAILED(hr) && PresentParams.SwapEffect == D3DSWAPEFFECT_FLIPEX)
		{
			GenOnlineD3D8To9LogFailure(CreateDeviceFailures, "[RENDER] d3d9ex: CreateDeviceEx with the flip model failed hr=0x%08lX %ux%u format=%d, retrying with the discard swap effect",
				static_cast<unsigned long>(hr), PresentParams.BackBufferWidth, PresentParams.BackBufferHeight, static_cast<int>(PresentParams.BackBufferFormat));
			BuildPresentParameters(*pPresentationParameters, PresentParams, false, FullscreenMode);
			hr = ProxyInterfaceEx->CreateDeviceEx(Adapter, DeviceType, hFocusWindow, BehaviorFlags, &PresentParams, PresentParams.Windowed ? nullptr : &FullscreenMode, &DeviceInterfaceEx);
		}
		if (FAILED(hr))
		{
			GenOnlineD3D8To9LogFailure(CreateDeviceFailures, "[RENDER] d3d9ex: CreateDeviceEx failed hr=0x%08lX swap=%s windowed=%d %ux%u format=%d",
				static_cast<unsigned long>(hr), SwapEffectName(PresentParams.SwapEffect), static_cast<int>(PresentParams.Windowed), PresentParams.BackBufferWidth, PresentParams.BackBufferHeight, static_cast<int>(PresentParams.BackBufferFormat));
			return hr;
		}

		DeviceInterface = DeviceInterfaceEx;
		// One queued frame keeps the input to display latency at its minimum.
		DeviceInterfaceEx->SetMaximumFrameLatency(1);
	}
	else
	{
		hr = ProxyInterface->CreateDevice(Adapter, DeviceType, hFocusWindow, BehaviorFlags, &PresentParams, &DeviceInterface);
		if (FAILED(hr))
		{
			GenOnlineD3D8To9LogFailure(CreateDeviceFailures, "[RENDER] d3d9ex: CreateDevice failed hr=0x%08lX windowed=%d %ux%u format=%d",
				static_cast<unsigned long>(hr), static_cast<int>(PresentParams.Windowed), PresentParams.BackBufferWidth, PresentParams.BackBufferHeight, static_cast<int>(PresentParams.BackBufferFormat));
			return hr;
		}
	}

	NoteSwapChain(PresentParams);
	GenOnlineD3D8To9Log("[RENDER] d3d9ex: device created ex=%d swap=%s windowed=%d %ux%u format=%d backbuffers=%u interval=0x%lX samples=%d",
		static_cast<int>(ProxyInterfaceEx != nullptr), SwapEffectName(PresentParams.SwapEffect), static_cast<int>(PresentParams.Windowed), PresentParams.BackBufferWidth, PresentParams.BackBufferHeight,
		static_cast<int>(PresentParams.BackBufferFormat), PresentParams.BackBufferCount, static_cast<unsigned long>(PresentParams.PresentationInterval), static_cast<int>(pPresentationParameters->MultiSampleType));
	if (ProxyInterfaceEx != nullptr)
		LogAdapterMemory(ProxyInterfaceEx, Adapter);

	Direct3DDevice8 *Device = new Direct3DDevice8(this, DeviceInterface, DeviceInterfaceEx, BehaviorFlags, PresentParams.EnableAutoDepthStencil ? PresentParams.AutoDepthStencilFormat : D3DFMT_UNKNOWN, (PresentParams.Flags & D3DPRESENTFLAG_DISCARD_DEPTHSTENCIL) != 0);
	Device->CreateMsaaTarget(*pPresentationParameters, PresentParams);
	*ppReturnedDeviceInterface = Device;

	// Set default vertex declaration
	DeviceInterface->SetFVF(D3DFVF_XYZ);

	return D3D_OK;
}
