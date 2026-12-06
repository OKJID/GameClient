/**
 * Copyright (C) 2015 Patrick Mours. All rights reserved.
 * License: https://github.com/crosire/d3d8to9#license
 */

#include "d3d8to9.hpp"
#include "include/GenOnlineD3D8To9.h"

static GenOnlineD3D8To9FailureCount LodFailures;
static GenOnlineD3D8To9FailureCount LockFailures;

Direct3DTexture8::Direct3DTexture8(Direct3DDevice8 *Device, IDirect3DTexture9 *ProxyInterface) :
	Device(Device), ProxyInterface(ProxyInterface)
{
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);
}
Direct3DTexture8::Direct3DTexture8(Direct3DDevice8 *Device, IDirect3DTexture9 *ProxyInterface, IDirect3DTexture9 *Shadow) :
	Device(Device), ProxyInterface(ProxyInterface), Shadow(Shadow)
{
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);

	const DWORD LevelCount = ProxyInterface->GetLevelCount();
	for (DWORD Level = 0; Level < LevelCount; ++Level)
	{
		IDirect3DSurface9 *ShadowLevel = nullptr, *DeviceLevel = nullptr;
		Shadow->GetSurfaceLevel(Level, &ShadowLevel);
		ProxyInterface->GetSurfaceLevel(Level, &DeviceLevel);
		Levels.push_back(new Direct3DSurface8(Device, ShadowLevel, static_cast<IDirect3DTexture8 *>(this), DeviceLevel));
	}
}
Direct3DTexture8::~Direct3DTexture8()
{
	if (Shadow == nullptr)
		return;

	for (Direct3DSurface8 *Level : Levels)
		delete Level;
	Shadow->Release();
	ProxyInterface->Release();
	Device->ProxyAddressLookupTable->DeleteAddress(this);
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8::QueryInterface(REFIID riid, void **ppvObj)
{
	if (ppvObj == nullptr)
		return E_POINTER;

	if (riid == __uuidof(IDirect3DTexture8) ||
		riid == __uuidof(IUnknown) ||
		riid == __uuidof(IDirect3DResource8) ||
		riid == __uuidof(IDirect3DBaseTexture8))
	{
		AddRef();
		*ppvObj = static_cast<IDirect3DTexture8 *>(this);

		return S_OK;
	}

	const HRESULT hr = ProxyInterface->QueryInterface(ConvertREFIID(riid), ppvObj);
	if (SUCCEEDED(hr))
		GenericQueryInterface(riid, ppvObj, Device);

	return hr;
}
ULONG STDMETHODCALLTYPE Direct3DTexture8::AddRef()
{
	if (Shadow != nullptr)
		return InterlockedIncrement(&RefCount);

	return ProxyInterface->AddRef();
}
ULONG STDMETHODCALLTYPE Direct3DTexture8::Release()
{
	if (Shadow != nullptr)
	{
		const ULONG LastRefCount = InterlockedDecrement(&RefCount);
		if (LastRefCount == 0)
			delete this;
		return LastRefCount;
	}

	return ProxyInterface->Release();
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8::GetDevice(IDirect3DDevice8 **ppDevice)
{
	if (ppDevice == nullptr)
		return D3DERR_INVALIDCALL;

	Device->AddRef();
	*ppDevice = Device;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DTexture8::SetPrivateData(REFGUID refguid, const void *pData, DWORD SizeOfData, DWORD Flags)
{
	return ProxyInterface->SetPrivateData(refguid, pData, SizeOfData, Flags);
}
HRESULT STDMETHODCALLTYPE Direct3DTexture8::GetPrivateData(REFGUID refguid, void *pData, DWORD *pSizeOfData)
{
	return ProxyInterface->GetPrivateData(refguid, pData, pSizeOfData);
}
HRESULT STDMETHODCALLTYPE Direct3DTexture8::FreePrivateData(REFGUID refguid)
{
	return ProxyInterface->FreePrivateData(refguid);
}
DWORD STDMETHODCALLTYPE Direct3DTexture8::SetPriority(DWORD PriorityNew)
{
	return ProxyInterface->SetPriority(PriorityNew);
}
DWORD STDMETHODCALLTYPE Direct3DTexture8::GetPriority()
{
	return ProxyInterface->GetPriority();
}
void STDMETHODCALLTYPE Direct3DTexture8::PreLoad()
{
	ProxyInterface->PreLoad();
}
D3DRESOURCETYPE STDMETHODCALLTYPE Direct3DTexture8::GetType()
{
	return D3DRTYPE_TEXTURE;
}

DWORD STDMETHODCALLTYPE Direct3DTexture8::SetLOD(DWORD LODNew)
{
	if (Shadow == nullptr)
		return ProxyInterface->SetLOD(LODNew);

	// A default pool texture ignores SetLOD, so the device copy is created again without the skipped top levels and a lower texture quality saves video memory.
	const DWORD Previous = Lod;
	D3DSURFACE_DESC Top;
	Shadow->GetLevelDesc(0, &Top);
	UINT BlockDimension = 1;
	GetFormatBlockBytes(Top.Format, BlockDimension);
	const DWORD LevelCount = Shadow->GetLevelCount();
	const DWORD Clamped = GenOnlineD3D8To9ClampLod(Top.Width, Top.Height, LevelCount, LODNew, BlockDimension);
	if (Clamped == Lod)
		return Previous;

	D3DSURFACE_DESC DeviceTop;
	ProxyInterface->GetLevelDesc(0, &DeviceTop);
	D3DSURFACE_DESC NewTop;
	Shadow->GetLevelDesc(Clamped, &NewTop);

	IDirect3DDevice9 *const Device9 = Device->GetProxyInterface();
	IDirect3DTexture9 *Reduced = nullptr;
	const HRESULT hr = Device9->CreateTexture(NewTop.Width, NewTop.Height, LevelCount - Clamped, DeviceTop.Usage, Top.Format, D3DPOOL_DEFAULT, &Reduced, nullptr);
	if (FAILED(hr))
	{
		GenOnlineD3D8To9LogFailure(LodFailures, "[RENDER] d3d9ex: SetLOD %lu could not create %ux%u levels=%lu format=%d hr=0x%08lX, the texture keeps LOD %lu",
			static_cast<unsigned long>(Clamped), NewTop.Width, NewTop.Height, static_cast<unsigned long>(LevelCount - Clamped), static_cast<int>(Top.Format), static_cast<unsigned long>(hr), static_cast<unsigned long>(Lod));
		return Previous;
	}

	// The engine binds textures through its own cache, so a stage that holds the old device copy gets the new one here.
	for (DWORD Stage = 0; Stage < 8; ++Stage)
	{
		IDirect3DBaseTexture9 *Bound = nullptr;
		if (SUCCEEDED(Device9->GetTexture(Stage, &Bound)) && Bound != nullptr)
		{
			if (Bound == ProxyInterface)
				Device9->SetTexture(Stage, Reduced);
			Bound->Release();
		}
	}

	Device->ProxyAddressLookupTable->DeleteAddress(this);
	ProxyInterface->Release();
	ProxyInterface = Reduced;
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);
	Lod = Clamped;

	for (DWORD Level = 0; Level < Levels.size(); ++Level)
	{
		IDirect3DSurface9 *Target = nullptr;
		if (Level >= Clamped)
			ProxyInterface->GetSurfaceLevel(Level - Clamped, &Target);
		Levels[Level]->SetUploadTarget(Target);
		Levels[Level]->NotifyWritten(nullptr);
	}

	return Previous;
}
DWORD STDMETHODCALLTYPE Direct3DTexture8::GetLOD()
{
	if (Shadow != nullptr)
		return Lod;

	return ProxyInterface->GetLOD();
}
DWORD STDMETHODCALLTYPE Direct3DTexture8::GetLevelCount()
{
	// The shadow keeps every level, as the D3D8 managed texture did whatever its LOD.
	if (Shadow != nullptr)
		return Shadow->GetLevelCount();

	return ProxyInterface->GetLevelCount();
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8::GetLevelDesc(UINT Level, D3DSURFACE_DESC8 *pDesc)
{
	if (pDesc == nullptr)
		return D3DERR_INVALIDCALL;

	D3DSURFACE_DESC SurfaceDesc;

	const HRESULT hr = (Shadow != nullptr ? Shadow : ProxyInterface)->GetLevelDesc(Level, &SurfaceDesc);
	if (FAILED(hr))
		return hr;

	ConvertSurfaceDesc(SurfaceDesc, *pDesc);
	if (Shadow != nullptr)
		pDesc->Pool = D3DPOOL_MANAGED;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DTexture8::GetSurfaceLevel(UINT Level, IDirect3DSurface8 **ppSurfaceLevel)
{
	if (ppSurfaceLevel == nullptr)
		return D3DERR_INVALIDCALL;

	*ppSurfaceLevel = nullptr;

	if (Shadow != nullptr)
	{
		if (Level >= Levels.size())
			return D3DERR_INVALIDCALL;

		Levels[Level]->AddRef();
		*ppSurfaceLevel = Levels[Level];
		return D3D_OK;
	}

	IDirect3DSurface9 *SurfaceInterface = nullptr;

	const HRESULT hr = ProxyInterface->GetSurfaceLevel(Level, &SurfaceInterface);
	if (FAILED(hr))
		return hr;

	*ppSurfaceLevel = Device->ProxyAddressLookupTable->FindAddress<Direct3DSurface8>(SurfaceInterface);

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DTexture8::LockRect(UINT Level, D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags)
{
	if (Shadow != nullptr)
		return Level < Levels.size() ? Levels[Level]->LockRect(pLockedRect, pRect, Flags) : D3DERR_INVALIDCALL;

	const HRESULT hr = ProxyInterface->LockRect(Level, pLockedRect, pRect, Flags);
	if (FAILED(hr))
	{
		D3DSURFACE_DESC Desc = {};
		ProxyInterface->GetLevelDesc(Level, &Desc);
		GenOnlineD3D8To9LogFailure(LockFailures, "[RENDER] d3d9ex: texture LockRect failed hr=0x%08lX level=%u %ux%u format=%d pool=%d usage=0x%lX",
			static_cast<unsigned long>(hr), Level, Desc.Width, Desc.Height, static_cast<int>(Desc.Format), static_cast<int>(Desc.Pool), static_cast<unsigned long>(Desc.Usage));
		GenOnlineD3D8To9ScratchLockedRect(Desc, pLockedRect);
	}
	return hr;
}
HRESULT STDMETHODCALLTYPE Direct3DTexture8::UnlockRect(UINT Level)
{
	if (Shadow != nullptr)
		return Level < Levels.size() ? Levels[Level]->UnlockRect() : D3DERR_INVALIDCALL;

	return ProxyInterface->UnlockRect(Level);
}
HRESULT STDMETHODCALLTYPE Direct3DTexture8::AddDirtyRect(const RECT *pDirtyRect)
{
	// The shadow already holds every write, so a dirty mark uploads all levels again.
	if (Shadow != nullptr)
	{
		for (Direct3DSurface8 *Level : Levels)
			Level->NotifyWritten(nullptr);
		return D3D_OK;
	}

	return ProxyInterface->AddDirtyRect(pDirtyRect);
}

Direct3DCubeTexture8::Direct3DCubeTexture8(Direct3DDevice8 *device, IDirect3DCubeTexture9 *ProxyInterface) :
	Device(device),
	ProxyInterface(ProxyInterface)
{
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);
}
Direct3DCubeTexture8::Direct3DCubeTexture8(Direct3DDevice8 *device, IDirect3DCubeTexture9 *ProxyInterface, IDirect3DCubeTexture9 *Shadow) :
	Device(device),
	ProxyInterface(ProxyInterface),
	Shadow(Shadow)
{
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);

	const DWORD LevelCount = ProxyInterface->GetLevelCount();
	for (DWORD Face = 0; Face < 6; ++Face)
	{
		for (DWORD Level = 0; Level < LevelCount; ++Level)
		{
			IDirect3DSurface9 *ShadowLevel = nullptr, *DeviceLevel = nullptr;
			Shadow->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(Face), Level, &ShadowLevel);
			ProxyInterface->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(Face), Level, &DeviceLevel);
			Levels.push_back(new Direct3DSurface8(Device, ShadowLevel, static_cast<IDirect3DCubeTexture8 *>(this), DeviceLevel));
		}
	}
}
Direct3DCubeTexture8::~Direct3DCubeTexture8()
{
	if (Shadow == nullptr)
		return;

	for (Direct3DSurface8 *Level : Levels)
		delete Level;
	Shadow->Release();
	ProxyInterface->Release();
	Device->ProxyAddressLookupTable->DeleteAddress(this);
}

HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::QueryInterface(REFIID riid, void **ppvObj)
{
	if (ppvObj == nullptr)
		return E_POINTER;

	if (riid == __uuidof(IDirect3DCubeTexture8) ||
		riid == __uuidof(IUnknown) ||
		riid == __uuidof(IDirect3DResource8) ||
		riid == __uuidof(IDirect3DBaseTexture8))
	{
		AddRef();
		*ppvObj = static_cast<IDirect3DCubeTexture8 *>(this);

		return S_OK;
	}

	const HRESULT hr = ProxyInterface->QueryInterface(ConvertREFIID(riid), ppvObj);
	if (SUCCEEDED(hr))
		GenericQueryInterface(riid, ppvObj, Device);

	return hr;
}
ULONG STDMETHODCALLTYPE Direct3DCubeTexture8::AddRef()
{
	if (Shadow != nullptr)
		return InterlockedIncrement(&RefCount);

	return ProxyInterface->AddRef();
}
ULONG STDMETHODCALLTYPE Direct3DCubeTexture8::Release()
{
	if (Shadow != nullptr)
	{
		const ULONG LastRefCount = InterlockedDecrement(&RefCount);
		if (LastRefCount == 0)
			delete this;
		return LastRefCount;
	}

	return ProxyInterface->Release();
}

HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::GetDevice(IDirect3DDevice8 **ppDevice)
{
	if (ppDevice == nullptr)
		return D3DERR_INVALIDCALL;

	Device->AddRef();
	*ppDevice = Device;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::SetPrivateData(REFGUID refguid, const void *pData, DWORD SizeOfData, DWORD Flags)
{
	return ProxyInterface->SetPrivateData(refguid, pData, SizeOfData, Flags);
}
HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::GetPrivateData(REFGUID refguid, void *pData, DWORD *pSizeOfData)
{
	return ProxyInterface->GetPrivateData(refguid, pData, pSizeOfData);
}
HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::FreePrivateData(REFGUID refguid)
{
	return ProxyInterface->FreePrivateData(refguid);
}
DWORD STDMETHODCALLTYPE Direct3DCubeTexture8::SetPriority(DWORD PriorityNew)
{
	return ProxyInterface->SetPriority(PriorityNew);
}
DWORD STDMETHODCALLTYPE Direct3DCubeTexture8::GetPriority()
{
	return ProxyInterface->GetPriority();
}
void STDMETHODCALLTYPE Direct3DCubeTexture8::PreLoad()
{
	ProxyInterface->PreLoad();
}
D3DRESOURCETYPE STDMETHODCALLTYPE Direct3DCubeTexture8::GetType()
{
	return D3DRTYPE_CUBETEXTURE;
}

DWORD STDMETHODCALLTYPE Direct3DCubeTexture8::SetLOD(DWORD LODNew)
{
	return ProxyInterface->SetLOD(LODNew);
}
DWORD STDMETHODCALLTYPE Direct3DCubeTexture8::GetLOD()
{
	return ProxyInterface->GetLOD();
}
DWORD STDMETHODCALLTYPE Direct3DCubeTexture8::GetLevelCount()
{
	return ProxyInterface->GetLevelCount();
}

HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::GetLevelDesc(UINT Level, D3DSURFACE_DESC8 *pDesc)
{
	if (pDesc == nullptr)
		return D3DERR_INVALIDCALL;

	D3DSURFACE_DESC SurfaceDesc;

	const HRESULT hr = ProxyInterface->GetLevelDesc(Level, &SurfaceDesc);
	if (FAILED(hr))
		return hr;

	ConvertSurfaceDesc(SurfaceDesc, *pDesc);
	if (Shadow != nullptr)
		pDesc->Pool = D3DPOOL_MANAGED;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::GetCubeMapSurface(D3DCUBEMAP_FACES FaceType, UINT Level, IDirect3DSurface8 **ppCubeMapSurface)
{
	if (ppCubeMapSurface == nullptr)
		return D3DERR_INVALIDCALL;

	*ppCubeMapSurface = nullptr;

	if (Shadow != nullptr)
	{
		Direct3DSurface8 *const Surface = FindLevel(FaceType, Level);
		if (Surface == nullptr)
			return D3DERR_INVALIDCALL;

		Surface->AddRef();
		*ppCubeMapSurface = Surface;
		return D3D_OK;
	}

	IDirect3DSurface9 *SurfaceInterface = nullptr;

	const HRESULT hr = ProxyInterface->GetCubeMapSurface(FaceType, Level, &SurfaceInterface);
	if (FAILED(hr))
		return hr;

	*ppCubeMapSurface = Device->ProxyAddressLookupTable->FindAddress<Direct3DSurface8>(SurfaceInterface);

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::LockRect(D3DCUBEMAP_FACES FaceType, UINT Level, D3DLOCKED_RECT *pLockedRect, const RECT *pRect, DWORD Flags)
{
	if (Shadow != nullptr)
	{
		Direct3DSurface8 *const Surface = FindLevel(FaceType, Level);
		return Surface != nullptr ? Surface->LockRect(pLockedRect, pRect, Flags) : D3DERR_INVALIDCALL;
	}

	return ProxyInterface->LockRect(FaceType, Level, pLockedRect, pRect, Flags);
}
HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::UnlockRect(D3DCUBEMAP_FACES FaceType, UINT Level)
{
	if (Shadow != nullptr)
	{
		Direct3DSurface8 *const Surface = FindLevel(FaceType, Level);
		return Surface != nullptr ? Surface->UnlockRect() : D3DERR_INVALIDCALL;
	}

	return ProxyInterface->UnlockRect(FaceType, Level);
}
HRESULT STDMETHODCALLTYPE Direct3DCubeTexture8::AddDirtyRect(D3DCUBEMAP_FACES FaceType, const RECT *pDirtyRect)
{
	if (Shadow != nullptr)
	{
		const DWORD LevelCount = ProxyInterface->GetLevelCount();
		for (DWORD Level = 0; Level < LevelCount; ++Level)
		{
			if (Direct3DSurface8 *const Surface = FindLevel(FaceType, Level))
				Surface->NotifyWritten(nullptr);
		}
		return D3D_OK;
	}

	return ProxyInterface->AddDirtyRect(FaceType, pDirtyRect);
}
Direct3DSurface8 *Direct3DCubeTexture8::FindLevel(D3DCUBEMAP_FACES FaceType, UINT Level) const
{
	const DWORD LevelCount = ProxyInterface->GetLevelCount();
	if (static_cast<DWORD>(FaceType) >= 6 || Level >= LevelCount)
		return nullptr;

	return Levels[static_cast<size_t>(FaceType) * LevelCount + Level];
}

Direct3DVolumeTexture8::Direct3DVolumeTexture8(Direct3DDevice8 *device, IDirect3DVolumeTexture9 *ProxyInterface) :
	Device(device),
	ProxyInterface(ProxyInterface)
{
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);
}
Direct3DVolumeTexture8::Direct3DVolumeTexture8(Direct3DDevice8 *device, IDirect3DVolumeTexture9 *ProxyInterface, IDirect3DVolumeTexture9 *Shadow) :
	Device(device),
	ProxyInterface(ProxyInterface),
	Shadow(Shadow)
{
	Device->ProxyAddressLookupTable->SaveAddress(this, ProxyInterface);

	const DWORD LevelCount = ProxyInterface->GetLevelCount();
	for (DWORD Level = 0; Level < LevelCount; ++Level)
	{
		IDirect3DVolume9 *ShadowLevel = nullptr;
		Shadow->GetVolumeLevel(Level, &ShadowLevel);
		Levels.push_back(new Direct3DVolume8(Device, ShadowLevel, static_cast<IDirect3DVolumeTexture8 *>(this), Shadow, ProxyInterface));
	}
}
Direct3DVolumeTexture8::~Direct3DVolumeTexture8()
{
	if (Shadow == nullptr)
		return;

	for (Direct3DVolume8 *Level : Levels)
		delete Level;
	Shadow->Release();
	ProxyInterface->Release();
	Device->ProxyAddressLookupTable->DeleteAddress(this);
}

HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::QueryInterface(REFIID riid, void **ppvObj)
{
	if (ppvObj == nullptr)
		return E_POINTER;

	if (riid == __uuidof(IDirect3DVolumeTexture8) ||
		riid == __uuidof(IUnknown) ||
		riid == __uuidof(IDirect3DResource8) ||
		riid == __uuidof(IDirect3DBaseTexture8))
	{
		AddRef();
		*ppvObj = static_cast<IDirect3DVolumeTexture8 *>(this);

		return S_OK;
	}

	const HRESULT hr = ProxyInterface->QueryInterface(ConvertREFIID(riid), ppvObj);
	if (SUCCEEDED(hr))
		GenericQueryInterface(riid, ppvObj, Device);

	return hr;
}
ULONG STDMETHODCALLTYPE Direct3DVolumeTexture8::AddRef()
{
	if (Shadow != nullptr)
		return InterlockedIncrement(&RefCount);

	return ProxyInterface->AddRef();
}
ULONG STDMETHODCALLTYPE Direct3DVolumeTexture8::Release()
{
	if (Shadow != nullptr)
	{
		const ULONG LastRefCount = InterlockedDecrement(&RefCount);
		if (LastRefCount == 0)
			delete this;
		return LastRefCount;
	}

	return ProxyInterface->Release();
}

HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::GetDevice(IDirect3DDevice8 **ppDevice)
{
	if (ppDevice == nullptr)
		return D3DERR_INVALIDCALL;

	Device->AddRef();
	*ppDevice = Device;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::SetPrivateData(REFGUID refguid, const void *pData, DWORD SizeOfData, DWORD Flags)
{
	return ProxyInterface->SetPrivateData(refguid, pData, SizeOfData, Flags);
}
HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::GetPrivateData(REFGUID refguid, void *pData, DWORD *pSizeOfData)
{
	return ProxyInterface->GetPrivateData(refguid, pData, pSizeOfData);
}
HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::FreePrivateData(REFGUID refguid)
{
	return ProxyInterface->FreePrivateData(refguid);
}
DWORD STDMETHODCALLTYPE Direct3DVolumeTexture8::SetPriority(DWORD PriorityNew)
{
	return ProxyInterface->SetPriority(PriorityNew);
}
DWORD STDMETHODCALLTYPE Direct3DVolumeTexture8::GetPriority()
{
	return ProxyInterface->GetPriority();
}
void STDMETHODCALLTYPE Direct3DVolumeTexture8::PreLoad()
{
	ProxyInterface->PreLoad();
}
D3DRESOURCETYPE STDMETHODCALLTYPE Direct3DVolumeTexture8::GetType()
{
	return D3DRTYPE_VOLUMETEXTURE;
}

DWORD STDMETHODCALLTYPE Direct3DVolumeTexture8::SetLOD(DWORD LODNew)
{
	return ProxyInterface->SetLOD(LODNew);
}
DWORD STDMETHODCALLTYPE Direct3DVolumeTexture8::GetLOD()
{
	return ProxyInterface->GetLOD();
}
DWORD STDMETHODCALLTYPE Direct3DVolumeTexture8::GetLevelCount()
{
	return ProxyInterface->GetLevelCount();
}

HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::GetLevelDesc(UINT Level, D3DVOLUME_DESC8 *pDesc)
{
	if (pDesc == nullptr)
		return D3DERR_INVALIDCALL;

	D3DVOLUME_DESC VolumeDesc;

	const HRESULT hr = ProxyInterface->GetLevelDesc(Level, &VolumeDesc);
	if (FAILED(hr))
		return hr;

	ConvertVolumeDesc(VolumeDesc, *pDesc);
	if (Shadow != nullptr)
		pDesc->Pool = D3DPOOL_MANAGED;

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::GetVolumeLevel(UINT Level, IDirect3DVolume8 **ppVolumeLevel)
{
	if (ppVolumeLevel == nullptr)
		return D3DERR_INVALIDCALL;

	*ppVolumeLevel = nullptr;

	if (Shadow != nullptr)
	{
		if (Level >= Levels.size())
			return D3DERR_INVALIDCALL;

		Levels[Level]->AddRef();
		*ppVolumeLevel = Levels[Level];
		return D3D_OK;
	}

	IDirect3DVolume9 *VolumeInterface = nullptr;

	const HRESULT hr = ProxyInterface->GetVolumeLevel(Level, &VolumeInterface);
	if (FAILED(hr))
		return hr;

	*ppVolumeLevel = Device->ProxyAddressLookupTable->FindAddress<Direct3DVolume8>(VolumeInterface);

	return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::LockBox(UINT Level, D3DLOCKED_BOX *pLockedVolume, const D3DBOX *pBox, DWORD Flags)
{
	if (Shadow != nullptr)
		return Level < Levels.size() ? Levels[Level]->LockBox(pLockedVolume, pBox, Flags) : D3DERR_INVALIDCALL;

	return ProxyInterface->LockBox(Level, pLockedVolume, pBox, Flags);
}
HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::UnlockBox(UINT Level)
{
	if (Shadow != nullptr)
		return Level < Levels.size() ? Levels[Level]->UnlockBox() : D3DERR_INVALIDCALL;

	return ProxyInterface->UnlockBox(Level);
}
HRESULT STDMETHODCALLTYPE Direct3DVolumeTexture8::AddDirtyBox(const D3DBOX *pDirtyBox)
{
	if (Shadow != nullptr)
	{
		Shadow->AddDirtyBox(nullptr);
		return Device->GetProxyInterface()->UpdateTexture(Shadow, ProxyInterface);
	}

	return ProxyInterface->AddDirtyBox(pDirtyBox);
}
