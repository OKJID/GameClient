/**
 * Copyright (C) 2015 Patrick Mours. All rights reserved.
 * License: https://github.com/crosire/d3d8to9#license
 */

#include "d3d8to9.hpp"

static GenOnlineD3D8To9FailureCount UploadFailures;
static GenOnlineD3D8To9FailureCount LockFailures;

Direct3DSurface8::Direct3DSurface8(Direct3DDevice8 *Device, IDirect3DSurface9 *ProxyInterface) :
	Device(Device), ProxyInterface(ProxyInterface)
{
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);
}
Direct3DSurface8::Direct3DSurface8(Direct3DDevice8 *Device, IDirect3DSurface9 *ProxyInterface, IUnknown *Container, IDirect3DSurface9 *UploadTarget) :
	Device(Device), ProxyInterface(ProxyInterface), Container(Container), UploadTarget(UploadTarget)
{
}
Direct3DSurface8::~Direct3DSurface8()
{
	if (Container == nullptr)
		return;

	ProxyInterface->Release();
	if (UploadTarget != nullptr)
		UploadTarget->Release();
}

void Direct3DSurface8::SetUploadTarget(IDirect3DSurface9 *Target)
{
	if (UploadTarget != nullptr)
		UploadTarget->Release();
	UploadTarget = Target;
}

void Direct3DSurface8::NotifyWritten(const RECT *pRect)
{
	if (UploadTarget == nullptr)
		return;

	D3DSURFACE_DESC Desc;
	ProxyInterface->GetDesc(&Desc);

	RECT Rect = { 0, 0, static_cast<LONG>(Desc.Width), static_cast<LONG>(Desc.Height) };
	if (pRect != nullptr)
	{
		// Compressed formats copy whole blocks, so the area grows to the block grid inside the level.
		UINT BlockDimension = 1;
		GetFormatBlockBytes(Desc.Format, BlockDimension);
		const LONG Block = static_cast<LONG>(BlockDimension);
		Rect.left = std::max<LONG>(0, pRect->left / Block * Block);
		Rect.top = std::max<LONG>(0, pRect->top / Block * Block);
		Rect.right = std::min<LONG>(Rect.right, (pRect->right + Block - 1) / Block * Block);
		Rect.bottom = std::min<LONG>(Rect.bottom, (pRect->bottom + Block - 1) / Block * Block);
		if (Rect.left >= Rect.right || Rect.top >= Rect.bottom)
			return;
	}

	const POINT Point = { Rect.left, Rect.top };
	const HRESULT hr = Device->GetProxyInterface()->UpdateSurface(ProxyInterface, &Rect, UploadTarget, &Point);
	if (FAILED(hr))
	{
		GenOnlineD3D8To9LogFailure(UploadFailures, "[RENDER] d3d9ex: UpdateSurface failed hr=0x%08lX %ldx%ld of %ux%u format=%d",
			static_cast<unsigned long>(hr), Rect.right - Rect.left, Rect.bottom - Rect.top, Desc.Width, Desc.Height, static_cast<int>(Desc.Format));
	}
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8::QueryInterface(REFIID riid, void **ppvObj)
{
	if (ppvObj == nullptr)
		return E_POINTER;

	if (riid == __uuidof(IDirect3DSurface8) ||
		riid == __uuidof(IUnknown))
	{
		AddRef();
		*ppvObj = static_cast<IDirect3DSurface8 *>(this);

		return S_OK;
	}

	const HRESULT hr = ProxyInterface->QueryInterface(ConvertREFIID(riid), ppvObj);
	if (SUCCEEDED(hr))
		GenericQueryInterface(riid, ppvObj, Device);

	return hr;
}
ULONG STDMETHODCALLTYPE Direct3DSurface8::AddRef()
{
	// A texture level shares the reference count of its texture, as in D3D8.
	if (Container != nullptr)
		return Container->AddRef();

	return ProxyInterface->AddRef();
}
ULONG STDMETHODCALLTYPE Direct3DSurface8::Release()
{
	if (Container != nullptr)
		return Container->Release();

	return ProxyInterface->Release();
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8::GetDevice(IDirect3DDevice8 **ppDevice)
{
	if (ppDevice == nullptr)
		return D3DERR_INVALIDCALL;

	Device->AddRef();

	*ppDevice = Device;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DSurface8::SetPrivateData(REFGUID refguid, const void *pData, DWORD SizeOfData, DWORD Flags)
{
	return ProxyInterface->SetPrivateData(refguid, pData, SizeOfData, Flags);
}
HRESULT STDMETHODCALLTYPE Direct3DSurface8::GetPrivateData(REFGUID refguid, void *pData, DWORD *pSizeOfData)
{
	return ProxyInterface->GetPrivateData(refguid, pData, pSizeOfData);
}
HRESULT STDMETHODCALLTYPE Direct3DSurface8::FreePrivateData(REFGUID refguid)
{
	return ProxyInterface->FreePrivateData(refguid);
}
HRESULT STDMETHODCALLTYPE Direct3DSurface8::GetContainer(REFIID riid, void **ppContainer)
{
	if (Container != nullptr)
		return Container->QueryInterface(riid, ppContainer);

	const HRESULT hr = ProxyInterface->GetContainer(ConvertREFIID(riid), ppContainer);
	if (SUCCEEDED(hr))
		GenericQueryInterface(riid, ppContainer, Device);

	return hr;
}
HRESULT STDMETHODCALLTYPE Direct3DSurface8::GetDesc(D3DSURFACE_DESC8 *pDesc)
{
	if (pDesc == nullptr)
		return D3DERR_INVALIDCALL;

	D3DSURFACE_DESC SurfaceDesc;

	const HRESULT hr = ProxyInterface->GetDesc(&SurfaceDesc);
	if (FAILED(hr))
		return hr;

	ConvertSurfaceDesc(SurfaceDesc, *pDesc);
	if (Container != nullptr)
		pDesc->Pool = D3DPOOL_MANAGED;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DSurface8::LockRect(D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags)
{
	// The system memory shadow takes no discard or no overwrite hints, and the D3D8 managed pool ignored them too.
	const HRESULT hr = UploadTarget == nullptr
		? ProxyInterface->LockRect(pLockedRect, pRect, Flags)
		: ProxyInterface->LockRect(pLockedRect, pRect, Flags & ~(D3DLOCK_DISCARD | D3DLOCK_NOOVERWRITE));
	if (FAILED(hr))
	{
		D3DSURFACE_DESC Desc = {};
		ProxyInterface->GetDesc(&Desc);
		GenOnlineD3D8To9LogFailure(LockFailures, "[RENDER] d3d9ex: LockRect failed hr=0x%08lX %ux%u format=%d pool=%d usage=0x%lX",
			static_cast<unsigned long>(hr), Desc.Width, Desc.Height, static_cast<int>(Desc.Format), static_cast<int>(Desc.Pool), static_cast<unsigned long>(Desc.Usage));
		GenOnlineD3D8To9ScratchLockedRect(Desc, pLockedRect);
		return hr;
	}
	if (UploadTarget != nullptr)
	{
		LockWrites = (Flags & D3DLOCK_READONLY) == 0;
		LockedWhole = pRect == nullptr;
		if (pRect != nullptr)
			LockedRect = *pRect;
	}
	return hr;
}
HRESULT STDMETHODCALLTYPE Direct3DSurface8::UnlockRect()
{
	const HRESULT hr = ProxyInterface->UnlockRect();

	if (SUCCEEDED(hr) && UploadTarget != nullptr && LockWrites)
	{
		LockWrites = false;
		NotifyWritten(LockedWhole ? nullptr : &LockedRect);
	}

	return hr;
}
