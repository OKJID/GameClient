// The engine includes this header next to the DirectX 8 SDK headers, so it must not include the d3d8to9 headers.
#pragma once

struct IDirect3D8;

extern "C"
{
	// Selects the D3D9Ex backend and borderless fullscreen before the engine creates its Direct3D interface.
	void GenOnlineD3D8To9SetOptions(bool enabled, bool borderless);
	bool GenOnlineD3D8To9IsEnabled();
	// True when the backend is enabled and fullscreen runs as a borderless window.
	bool GenOnlineD3D8To9IsBorderless();
	// Matches the signature of Direct3DCreate8.
	IDirect3D8 *__stdcall GenOnlineD3D8To9Create(unsigned int sdkVersion);
}
