#include "StdAfx.h"
#include "WBMacRenderDevice.h"

#include "WW3D2/dx8wrapper.h"

bool WBMacRenderDeviceReady()
{
	return DX8Wrapper::_Get_D3D_Device8() != nullptr;
}
