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
	// While set, the next reset builds a composed swap chain instead of the flip model one. Returns the previous value.
	bool GenOnlineD3D8To9SetComposed(bool composed);
	bool GenOnlineD3D8To9IsComposed();
	// True when the last device creation or reset built a flip model swap chain.
	bool GenOnlineD3D8To9IsFlipModel();
	// Matches the signature of Direct3DCreate8.
	IDirect3D8 *__stdcall GenOnlineD3D8To9Create(unsigned int sdkVersion);

	// Receives one line of the release log. The engine sets it before it creates the Direct3D interface.
	typedef void (*GenOnlineD3D8To9LogFunction)(const char *line);
	void GenOnlineD3D8To9SetLog(GenOnlineD3D8To9LogFunction log);
	// True for the failures that get a log line, the first 32 and then every 256th, so a failure in every frame cannot flood the log.
	bool GenOnlineD3D8To9ShouldLogFailure(unsigned int count);
	// The number of top mip levels a texture skips for the LOD asked for. At least one level stays, and a block
	// compressed texture keeps a top level whose width and height are multiples of the block size.
	unsigned int GenOnlineD3D8To9ClampLod(unsigned int width, unsigned int height, unsigned int levels, unsigned int lod, unsigned int blockSize);
}
