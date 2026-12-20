#include "d3d8to9.hpp"
#include <cstdlib>

static GenOnlineD3D8To9FailureCount GammaPassFailures;

// fxc /T ps_2_0 of the shader below, without its comment block.
//   sampler2D Scene : register(s0);
//   sampler2D Ramp : register(s1);
//   float4 main(float2 uv : TEXCOORD0) : COLOR0
//   {
//       float3 c = tex2D(Scene, uv).rgb * (255.0 / 256.0) + (0.5 / 256.0);
//       return float4(tex2D(Ramp, float2(c.r, 0.5)).r, tex2D(Ramp, float2(c.g, 0.5)).g, tex2D(Ramp, float2(c.b, 0.5)).b, 1.0);
//   }
static const DWORD GammaPixelShaderTokens[] =
{
	0xFFFF0200,                                                 // ps_2_0
	0x05000051, 0xA00F0000, 0x3F7F0000, 0x3B000000, 0x3F000000, 0x3F800000, // def c0, 0.99609375, 0.001953125, 0.5, 1
	0x0200001F, 0x80000000, 0xB0030000,                         // dcl t0.xy
	0x0200001F, 0x90000000, 0xA00F0800,                         // dcl_2d s0
	0x0200001F, 0x90000000, 0xA00F0801,                         // dcl_2d s1
	0x03000042, 0x800F0000, 0xB0E40000, 0xA0E40800,             // texld r0, t0, s0
	0x02000001, 0x80080001, 0xA0FF0000,                         // mov r1.w, c0.w
	0x04000004, 0x80070000, 0x80E40000, 0xA0000000, 0xA0550000, // mad r0.xyz, r0, c0.x, c0.y
	0x02000001, 0x80080000, 0xA0AA0000,                         // mov r0.w, c0.z
	0x02000001, 0x80010002, 0x80000000,                         // mov r2.x, r0.x
	0x02000001, 0x80020002, 0x80FF0000,                         // mov r2.y, r0.w
	0x02000001, 0x80010000, 0x80550000,                         // mov r0.x, r0.y
	0x02000001, 0x80020000, 0x80FF0000,                         // mov r0.y, r0.w
	0x02000001, 0x80010003, 0x80AA0000,                         // mov r3.x, r0.z
	0x02000001, 0x80020003, 0x80FF0000,                         // mov r3.y, r0.w
	0x03000042, 0x800F0002, 0x80E40002, 0xA0E40801,             // texld r2, r2, s1
	0x03000042, 0x800F0003, 0x80E40003, 0xA0E40801,             // texld r3, r3, s1
	0x03000042, 0x800F0000, 0x80E40000, 0xA0E40801,             // texld r0, r0, s1
	0x02000001, 0x80010001, 0x80000002,                         // mov r1.x, r2.x
	0x02000001, 0x80040001, 0x80AA0003,                         // mov r1.z, r3.z
	0x02000001, 0x80020001, 0x80550000,                         // mov r1.y, r0.y
	0x02000001, 0x800F0800, 0x80E40001,                         // mov oC0, r1
	0x0000FFFF,                                                 // end
};

struct GammaPassVertex
{
	float X, Y, Z, Rhw, U, V;
};

template <typename T>
static void ReleaseAndClear(T *&Object)
{
	if (Object != nullptr)
	{
		Object->Release();
		Object = nullptr;
	}
}

// A ramp within one 8 bit step of linear leaves the picture unchanged, so the pass is skipped.
static bool IsIdentityRamp(const D3DGAMMARAMP &Ramp)
{
	for (int i = 0; i < 256; ++i)
	{
		const int Linear = i * 257;
		if (abs(Ramp.red[i] - Linear) > 256 || abs(Ramp.green[i] - Linear) > 256 || abs(Ramp.blue[i] - Linear) > 256)
			return false;
	}
	return true;
}

// The ramp never reaches the hardware, because Windows drops it for a windowed swap chain and for exclusive
// fullscreen that runs through the compositor, so the pass applies it in every display mode.
void STDMETHODCALLTYPE Direct3DDevice8::SetGammaRamp(DWORD Flags, const D3DGAMMARAMP *pRamp)
{
	UNREFERENCED_PARAMETER(Flags);

	if (pRamp == nullptr)
		return;

	GammaRamp = *pRamp;
	GammaRampIsIdentity = IsIdentityRamp(*pRamp);
	GammaRampChanged = true;
}

void STDMETHODCALLTYPE Direct3DDevice8::GetGammaRamp(D3DGAMMARAMP *pRamp)
{
	if (pRamp == nullptr)
		return;

	if (!GammaRampIsIdentity)
	{
		*pRamp = GammaRamp;
		return;
	}
	for (int i = 0; i < 256; ++i)
		pRamp->red[i] = pRamp->green[i] = pRamp->blue[i] = static_cast<WORD>(i * 257);
}

unsigned int Direct3DDevice8::GammaPassRefCount() const
{
	// Every one of these objects holds a reference to the proxy device that the application never sees.
	return (GammaShader != nullptr) + (GammaRampTexture != nullptr) + (GammaSceneTexture != nullptr) + (GammaStateBlock != nullptr);
}

void Direct3DDevice8::ReleaseGammaPass()
{
	ReleaseAndClear(GammaShader);
	ReleaseAndClear(GammaRampTexture);
	ReleaseAndClear(GammaSceneTexture);
	ReleaseAndClear(GammaStateBlock);
	GammaRampChanged = true;
}

bool Direct3DDevice8::PrepareGammaPass(const D3DSURFACE_DESC &BackBufferDesc)
{
	HRESULT hr;

	if (GammaShader == nullptr)
	{
		D3DCAPS9 Caps = {};
		if (FAILED(ProxyInterface->GetDeviceCaps(&Caps)) || Caps.PixelShaderVersion < D3DPS_VERSION(2, 0))
		{
			GammaPassUnsupported = true;
			GenOnlineD3D8To9Log("[RENDER] d3d9ex: brightness needs pixel shader 2.0, the device has %lu.%lu",
				static_cast<unsigned long>(D3DSHADER_VERSION_MAJOR(Caps.PixelShaderVersion)), static_cast<unsigned long>(D3DSHADER_VERSION_MINOR(Caps.PixelShaderVersion)));
			return false;
		}

		hr = ProxyInterface->CreatePixelShader(GammaPixelShaderTokens, &GammaShader);
		if (FAILED(hr))
		{
			GammaPassUnsupported = true;
			GenOnlineD3D8To9Log("[RENDER] d3d9ex: brightness shader failed hr=0x%08lX", static_cast<unsigned long>(hr));
			return false;
		}
	}

	if (GammaStateBlock == nullptr)
	{
		hr = ProxyInterface->CreateStateBlock(D3DSBT_ALL, &GammaStateBlock);
		if (FAILED(hr))
		{
			GenOnlineD3D8To9LogFailure(GammaPassFailures, "[RENDER] d3d9ex: brightness state block failed hr=0x%08lX", static_cast<unsigned long>(hr));
			return false;
		}
	}

	if (GammaRampTexture == nullptr)
	{
		hr = ProxyInterface->CreateTexture(256, 1, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &GammaRampTexture, nullptr);
		if (FAILED(hr))
		{
			GenOnlineD3D8To9LogFailure(GammaPassFailures, "[RENDER] d3d9ex: brightness ramp texture failed hr=0x%08lX", static_cast<unsigned long>(hr));
			return false;
		}
		GammaRampChanged = true;
	}

	if (GammaSceneTexture != nullptr)
	{
		D3DSURFACE_DESC SceneDesc = {};
		GammaSceneTexture->GetLevelDesc(0, &SceneDesc);
		if (SceneDesc.Width != BackBufferDesc.Width || SceneDesc.Height != BackBufferDesc.Height || SceneDesc.Format != BackBufferDesc.Format)
			ReleaseAndClear(GammaSceneTexture);
	}
	if (GammaSceneTexture == nullptr)
	{
		hr = ProxyInterface->CreateTexture(BackBufferDesc.Width, BackBufferDesc.Height, 1, D3DUSAGE_RENDERTARGET, BackBufferDesc.Format, D3DPOOL_DEFAULT, &GammaSceneTexture, nullptr);
		if (FAILED(hr))
		{
			GenOnlineD3D8To9LogFailure(GammaPassFailures, "[RENDER] d3d9ex: brightness scene texture failed hr=0x%08lX %ux%u format=%d",
				static_cast<unsigned long>(hr), BackBufferDesc.Width, BackBufferDesc.Height, static_cast<int>(BackBufferDesc.Format));
			return false;
		}
	}

	if (GammaRampChanged)
	{
		D3DLOCKED_RECT Locked = {};
		hr = GammaRampTexture->LockRect(0, &Locked, nullptr, D3DLOCK_DISCARD);
		if (FAILED(hr))
		{
			GenOnlineD3D8To9LogFailure(GammaPassFailures, "[RENDER] d3d9ex: brightness ramp lock failed hr=0x%08lX", static_cast<unsigned long>(hr));
			return false;
		}
		DWORD *const Texels = static_cast<DWORD *>(Locked.pBits);
		for (int i = 0; i < 256; ++i)
			Texels[i] = D3DCOLOR_ARGB(255, GammaRamp.red[i] >> 8, GammaRamp.green[i] >> 8, GammaRamp.blue[i] >> 8);
		GammaRampTexture->UnlockRect(0);
		GammaRampChanged = false;
	}

	return true;
}

void Direct3DDevice8::ApplyGammaPass()
{
	if (GammaRampIsIdentity || GammaPassUnsupported)
		return;

	IDirect3DSurface9 *BackBuffer = nullptr;
	if (FAILED(ProxyInterface->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &BackBuffer)))
		return;

	D3DSURFACE_DESC Desc = {};
	IDirect3DSurface9 *Scene = nullptr;
	if (FAILED(BackBuffer->GetDesc(&Desc)) || !PrepareGammaPass(Desc) || FAILED(GammaSceneTexture->GetSurfaceLevel(0, &Scene)))
	{
		BackBuffer->Release();
		return;
	}

	HRESULT hr = ProxyInterface->StretchRect(BackBuffer, nullptr, Scene, nullptr, D3DTEXF_NONE);
	Scene->Release();
	if (FAILED(hr))
	{
		GenOnlineD3D8To9LogFailure(GammaPassFailures, "[RENDER] d3d9ex: brightness copy failed hr=0x%08lX", static_cast<unsigned long>(hr));
		BackBuffer->Release();
		return;
	}

	// A state block does not hold the render target or the depth stencil surface, so those are kept apart.
	GammaStateBlock->Capture();
	IDirect3DSurface9 *OldTarget = nullptr;
	IDirect3DSurface9 *OldDepth = nullptr;
	ProxyInterface->GetRenderTarget(0, &OldTarget);
	ProxyInterface->GetDepthStencilSurface(&OldDepth);

	if (SUCCEEDED(ProxyInterface->BeginScene()))
	{
		ProxyInterface->SetRenderTarget(0, BackBuffer);
		ProxyInterface->SetDepthStencilSurface(nullptr);
		const D3DVIEWPORT9 Viewport = { 0, 0, Desc.Width, Desc.Height, 0.0f, 1.0f };
		ProxyInterface->SetViewport(&Viewport);

		ProxyInterface->SetVertexShader(nullptr);
		ProxyInterface->SetPixelShader(GammaShader);
		ProxyInterface->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);

		ProxyInterface->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
		ProxyInterface->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		ProxyInterface->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		ProxyInterface->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		ProxyInterface->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		ProxyInterface->SetRenderState(D3DRS_FOGENABLE, FALSE);
		ProxyInterface->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		ProxyInterface->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		ProxyInterface->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		ProxyInterface->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
		ProxyInterface->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
		ProxyInterface->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);

		IDirect3DBaseTexture9 *const Textures[2] = { GammaSceneTexture, GammaRampTexture };
		for (DWORD Stage = 0; Stage < 2; ++Stage)
		{
			ProxyInterface->SetTexture(Stage, Textures[Stage]);
			ProxyInterface->SetSamplerState(Stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
			ProxyInterface->SetSamplerState(Stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
			ProxyInterface->SetSamplerState(Stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
			ProxyInterface->SetSamplerState(Stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
			ProxyInterface->SetSamplerState(Stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
			ProxyInterface->SetSamplerState(Stage, D3DSAMP_SRGBTEXTURE, FALSE);
		}

		// Pretransformed vertices sit half a pixel up and left so each texel lands on its own pixel.
		const float Right = static_cast<float>(Desc.Width) - 0.5f;
		const float Bottom = static_cast<float>(Desc.Height) - 0.5f;
		const GammaPassVertex Quad[4] =
		{
			{ -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
			{ Right, -0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
			{ -0.5f, Bottom, 0.0f, 1.0f, 0.0f, 1.0f },
			{ Right, Bottom, 0.0f, 1.0f, 1.0f, 1.0f },
		};
		hr = ProxyInterface->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, Quad, sizeof(GammaPassVertex));
		if (FAILED(hr))
			GenOnlineD3D8To9LogFailure(GammaPassFailures, "[RENDER] d3d9ex: brightness draw failed hr=0x%08lX", static_cast<unsigned long>(hr));

		ProxyInterface->EndScene();
	}

	ProxyInterface->SetRenderTarget(0, OldTarget);
	ProxyInterface->SetDepthStencilSurface(OldDepth);
	GammaStateBlock->Apply();

	if (OldTarget != nullptr)
		OldTarget->Release();
	if (OldDepth != nullptr)
		OldDepth->Release();
	BackBuffer->Release();
}
