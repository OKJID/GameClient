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

// TheSuperHackers @refactor bobtista 08/10/2026 DX8 definition of the Renderer
// methods. Init and Shutdown own the DX8Wrapper lifecycle. The rendering methods
// are one-line trampolines to the existing DX8Wrapper static API.

#include "WW3D2/Renderer.h"

#include "WW3D2/dx8wrapper.h"
#include "WW3D2/formconv.h"
#include "WWMath/vector3.h"
#include "WW3D2/lightenvironment.h"
#include "WWDebug/wwdebug.h"
#include "Lib/BaseType.h"
#include "dx8fvf.h"
#include "texture.h"
#include "WWMath/matrix4.h"
#include "WWMath/matrix3d.h"
#include "WW3D2/light.h"
#include "surfaceclass.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <d3dx8math.h>

static unsigned To_D3D_Texcoord_Index(RenderTexcoordSource source)
{
    switch (source)
    {
    case RenderTexcoordSource_MeshUV:
        return D3DTSS_TCI_PASSTHRU;
    case RenderTexcoordSource_CameraSpaceNormal:
        return D3DTSS_TCI_CAMERASPACENORMAL;
    case RenderTexcoordSource_CameraSpacePosition:
        return D3DTSS_TCI_CAMERASPACEPOSITION;
    case RenderTexcoordSource_CameraSpaceReflection:
        return D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR;
    }
    WWASSERT(0);
    return D3DTSS_TCI_PASSTHRU;
}

static unsigned To_D3D_Texture_Transform_Flags(unsigned coord_count)
{
    switch (coord_count)
    {
    case 0:
        return D3DTTFF_DISABLE;
    case 1:
        return D3DTTFF_COUNT1;
    case 2:
        return D3DTTFF_COUNT2;
    case 3:
        return D3DTTFF_COUNT3;
    case 4:
        return D3DTTFF_COUNT4;
    }
    WWASSERT(0);
    return D3DTTFF_DISABLE;
}

static D3DCMPFUNC To_D3D_Compare(RenderCompare compare)
{
    switch (compare)
    {
    case RenderCompare_Never:
        return D3DCMP_NEVER;
    case RenderCompare_Less:
        return D3DCMP_LESS;
    case RenderCompare_Equal:
        return D3DCMP_EQUAL;
    case RenderCompare_LessEqual:
        return D3DCMP_LESSEQUAL;
    case RenderCompare_Greater:
        return D3DCMP_GREATER;
    case RenderCompare_NotEqual:
        return D3DCMP_NOTEQUAL;
    case RenderCompare_GreaterEqual:
        return D3DCMP_GREATEREQUAL;
    case RenderCompare_Always:
        return D3DCMP_ALWAYS;
    }
    WWASSERT(0);
    return D3DCMP_LESSEQUAL;
}

static D3DSTENCILOP To_D3D_Stencil_Op(RenderStencilOp op)
{
    switch (op)
    {
    case RenderStencilOp_Keep:
        return D3DSTENCILOP_KEEP;
    case RenderStencilOp_Zero:
        return D3DSTENCILOP_ZERO;
    case RenderStencilOp_Replace:
        return D3DSTENCILOP_REPLACE;
    case RenderStencilOp_IncrementSaturate:
        return D3DSTENCILOP_INCRSAT;
    case RenderStencilOp_DecrementSaturate:
        return D3DSTENCILOP_DECRSAT;
    case RenderStencilOp_Invert:
        return D3DSTENCILOP_INVERT;
    case RenderStencilOp_Increment:
        return D3DSTENCILOP_INCR;
    case RenderStencilOp_Decrement:
        return D3DSTENCILOP_DECR;
    }
    WWASSERT(0);
    return D3DSTENCILOP_KEEP;
}

static D3DTRANSFORMSTATETYPE To_D3D_Transform(RenderTransform transform)
{
    switch (transform)
    {
    case RenderTransform_World:
        return D3DTS_WORLD;
    case RenderTransform_View:
        return D3DTS_VIEW;
    case RenderTransform_Projection:
        return D3DTS_PROJECTION;
    }
    WWASSERT(0);
    return D3DTS_WORLD;
}

static D3DFILLMODE To_D3D_Fill_Mode(RenderFillMode mode)
{
    switch (mode)
    {
    case RenderFillMode_Point:
        return D3DFILL_POINT;
    case RenderFillMode_Wireframe:
        return D3DFILL_WIREFRAME;
    case RenderFillMode_Solid:
        return D3DFILL_SOLID;
    }
    WWASSERT(0);
    return D3DFILL_SOLID;
}

static unsigned int To_D3D_Color_Write_Mask(RenderColorWriteMask mask)
{
    WWASSERT((mask & ~(RenderColorWrite_RGB | RenderColorWrite_Alpha)) == 0);
    unsigned int d3dMask = 0;
    if (mask & RenderColorWrite_Red)
    {
        d3dMask |= D3DCOLORWRITEENABLE_RED;
    }
    if (mask & RenderColorWrite_Green)
    {
        d3dMask |= D3DCOLORWRITEENABLE_GREEN;
    }
    if (mask & RenderColorWrite_Blue)
    {
        d3dMask |= D3DCOLORWRITEENABLE_BLUE;
    }
    if (mask & RenderColorWrite_Alpha)
    {
        d3dMask |= D3DCOLORWRITEENABLE_ALPHA;
    }
    return d3dMask;
}

static D3DBLEND To_D3D_Blend(RenderBlend blend)
{
    switch (blend)
    {
    case RenderBlend_Zero:
        return D3DBLEND_ZERO;
    case RenderBlend_One:
        return D3DBLEND_ONE;
    case RenderBlend_SrcColor:
        return D3DBLEND_SRCCOLOR;
    case RenderBlend_InvSrcColor:
        return D3DBLEND_INVSRCCOLOR;
    case RenderBlend_SrcAlpha:
        return D3DBLEND_SRCALPHA;
    case RenderBlend_InvSrcAlpha:
        return D3DBLEND_INVSRCALPHA;
    case RenderBlend_DestAlpha:
        return D3DBLEND_DESTALPHA;
    case RenderBlend_InvDestAlpha:
        return D3DBLEND_INVDESTALPHA;
    case RenderBlend_DestColor:
        return D3DBLEND_DESTCOLOR;
    case RenderBlend_InvDestColor:
        return D3DBLEND_INVDESTCOLOR;
    case RenderBlend_SrcAlphaSat:
        return D3DBLEND_SRCALPHASAT;
    }
    WWASSERT(0);
    return D3DBLEND_ONE;
}

static D3DBLENDOP To_D3D_Blend_Op(RenderBlendOp op)
{
    switch (op)
    {
    case RenderBlendOp_Add:
        return D3DBLENDOP_ADD;
    case RenderBlendOp_Subtract:
        return D3DBLENDOP_SUBTRACT;
    case RenderBlendOp_RevSubtract:
        return D3DBLENDOP_REVSUBTRACT;
    case RenderBlendOp_Min:
        return D3DBLENDOP_MIN;
    case RenderBlendOp_Max:
        return D3DBLENDOP_MAX;
    }
    WWASSERT(0);
    return D3DBLENDOP_ADD;
}

static D3DSHADEMODE To_D3D_Shade_Mode(RenderShade mode)
{
    switch (mode)
    {
    case RenderShade_Flat:
        return D3DSHADE_FLAT;
    case RenderShade_Gouraud:
        return D3DSHADE_GOURAUD;
    case RenderShade_Phong:
        return D3DSHADE_PHONG;
    }
    WWASSERT(0);
    return D3DSHADE_GOURAUD;
}

static D3DMATERIALCOLORSOURCE To_D3D_Material_Color_Source(RenderMaterialColorSource source)
{
    switch (source)
    {
    case RenderMaterialColorSource_Material:
        return D3DMCS_MATERIAL;
    case RenderMaterialColorSource_Color1:
        return D3DMCS_COLOR1;
    case RenderMaterialColorSource_Color2:
        return D3DMCS_COLOR2;
    }
    WWASSERT(0);
    return D3DMCS_MATERIAL;
}

static D3DTEXTUREOP To_D3D_Texture_Op(RenderTextureOp op)
{
    switch (op)
    {
    case RenderTextureOp_Disable:
        return D3DTOP_DISABLE;
    case RenderTextureOp_SelectArg1:
        return D3DTOP_SELECTARG1;
    case RenderTextureOp_SelectArg2:
        return D3DTOP_SELECTARG2;
    case RenderTextureOp_Modulate:
        return D3DTOP_MODULATE;
    case RenderTextureOp_Modulate2X:
        return D3DTOP_MODULATE2X;
    case RenderTextureOp_Add:
        return D3DTOP_ADD;
    case RenderTextureOp_AddSigned:
        return D3DTOP_ADDSIGNED;
    case RenderTextureOp_AddSigned2X:
        return D3DTOP_ADDSIGNED2X;
    case RenderTextureOp_Subtract:
        return D3DTOP_SUBTRACT;
    case RenderTextureOp_AddSmooth:
        return D3DTOP_ADDSMOOTH;
    case RenderTextureOp_BlendTextureAlpha:
        return D3DTOP_BLENDTEXTUREALPHA;
    case RenderTextureOp_BlendCurrentAlpha:
        return D3DTOP_BLENDCURRENTALPHA;
    case RenderTextureOp_ModulateAlphaAddColor:
        return D3DTOP_MODULATEALPHA_ADDCOLOR;
    case RenderTextureOp_BumpEnvMap:
        return D3DTOP_BUMPENVMAP;
    case RenderTextureOp_BumpEnvMapLuminance:
        return D3DTOP_BUMPENVMAPLUMINANCE;
    case RenderTextureOp_DotProduct3:
        return D3DTOP_DOTPRODUCT3;
    case RenderTextureOp_MultiplyAdd:
        return D3DTOP_MULTIPLYADD;
    }
    WWASSERT(0);
    return D3DTOP_DISABLE;
}

static unsigned int To_D3D_Texture_Arg(RenderTextureArg arg)
{
    const unsigned int modifiers = RenderTextureArg_Complement | RenderTextureArg_AlphaReplicate;
    WWASSERT((arg & ~(modifiers | RenderTextureArg_TextureFactor)) == 0);
    unsigned int d3dArg = D3DTA_DIFFUSE;
    switch (arg & ~modifiers)
    {
    case RenderTextureArg_Diffuse:
        d3dArg = D3DTA_DIFFUSE;
        break;
    case RenderTextureArg_Current:
        d3dArg = D3DTA_CURRENT;
        break;
    case RenderTextureArg_Texture:
        d3dArg = D3DTA_TEXTURE;
        break;
    case RenderTextureArg_TextureFactor:
        d3dArg = D3DTA_TFACTOR;
        break;
    default:
        WWASSERT(0);
        break;
    }
    if (arg & RenderTextureArg_Complement)
    {
        d3dArg |= D3DTA_COMPLEMENT;
    }
    if (arg & RenderTextureArg_AlphaReplicate)
    {
        d3dArg |= D3DTA_ALPHAREPLICATE;
    }
    return d3dArg;
}

static D3DTEXTUREADDRESS To_D3D_Texture_Address(RenderTextureAddress address)
{
    switch (address)
    {
    case RenderTextureAddress_Wrap:
        return D3DTADDRESS_WRAP;
    case RenderTextureAddress_Clamp:
        return D3DTADDRESS_CLAMP;
    case RenderTextureAddress_Border:
        return D3DTADDRESS_BORDER;
    }
    WWASSERT(0);
    return D3DTADDRESS_WRAP;
}

static D3DTEXTUREFILTERTYPE To_D3D_Texture_Filter(RenderTextureFilter filter)
{
    switch (filter)
    {
    case RenderTextureFilter_None:
        return D3DTEXF_NONE;
    case RenderTextureFilter_Point:
        return D3DTEXF_POINT;
    case RenderTextureFilter_Linear:
        return D3DTEXF_LINEAR;
    case RenderTextureFilter_Anisotropic:
        return D3DTEXF_ANISOTROPIC;
    }
    WWASSERT(0);
    return D3DTEXF_LINEAR;
}

namespace
{
struct DX8ViewCaptureState
{
    IDirect3DSurface8 * oldRenderSurface;
    IDirect3DTexture8 * renderTexture;
    IDirect3DSurface8 * newRenderSurface;
    IDirect3DSurface8 * oldDepthSurface;
    bool active;
};

static DX8ViewCaptureState g_tacticalViewCapture = { nullptr, nullptr, nullptr, nullptr, false };

static DWORD FloatAsDword(float value)
{
    DWORD bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static DX8ViewCaptureState * GetViewCaptureState(RenderViewCapture kind)
{
    if (kind != RenderViewCapture_Tactical) {
        return nullptr;
    }
    return &g_tacticalViewCapture;
}

static void ReleaseViewCaptureState(DX8ViewCaptureState & state)
{
    if (state.newRenderSurface != nullptr) {
        state.newRenderSurface->Release();
    }
    if (state.renderTexture != nullptr) {
        state.renderTexture->Release();
    }
    if (state.oldRenderSurface != nullptr) {
        state.oldRenderSurface->Release();
    }
    if (state.oldDepthSurface != nullptr) {
        state.oldDepthSurface->Release();
    }
    state.oldRenderSurface = nullptr;
    state.renderTexture = nullptr;
    state.newRenderSurface = nullptr;
    state.oldDepthSurface = nullptr;
    state.active = false;
}

static DWORD GetScreenQuadFVF(bool use_second_uv)
{
    return D3DFVF_XYZRHW | D3DFVF_DIFFUSE | (use_second_uv ? D3DFVF_TEX2 : D3DFVF_TEX1);
}

}

static bool Initialized = false;
static bool Lite = false;

bool Renderer::Init(void * window, bool lite)
{
    WWASSERT(!Initialized);
    if (Initialized)
    {
        return true;
    }

    Init_D3D_To_WW3_Conversion();
    WWDEBUG_SAY(("Init DX8Wrapper"));
    if (!DX8Wrapper::Init(window, lite))
    {
        return false;
    }

    Initialized = true;
    Lite = lite;
    return true;
}

void Renderer::Shutdown()
{
    if (Initialized && !Lite)
    {
        DX8Wrapper::Shutdown();
    }
    Initialized = false;
}

bool Renderer::Is_Initialized()
{
    return DX8Wrapper::Is_Initted();
}

int Renderer::Get_Render_Device_Count()
{
    return DX8Wrapper::Get_Render_Device_Count();
}

int Renderer::Get_Render_Device()
{
    return DX8Wrapper::Get_Render_Device();
}

const char * Renderer::Get_Render_Device_Name(int device_index)
{
    return DX8Wrapper::Get_Render_Device_Name(device_index);
}

void Renderer::Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    DX8Wrapper::Get_Device_Resolution(width, height, bits, windowed);
}

void Renderer::Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    DX8Wrapper::Get_Render_Target_Resolution(width, height, bits, windowed);
}

int Renderer::Get_Device_Resolution_Width()
{
    return DX8Wrapper::Get_Device_Resolution_Width();
}

int Renderer::Get_Device_Resolution_Height()
{
    return DX8Wrapper::Get_Device_Resolution_Height();
}

bool Renderer::Is_Windowed()
{
    return DX8Wrapper::Is_Windowed();
}

int Renderer::Get_Texture_Bitdepth()
{
    return DX8Wrapper::Get_Texture_Bitdepth();
}

int Renderer::Get_Swap_Interval()
{
    return DX8Wrapper::Get_Swap_Interval();
}

bool Renderer::Has_Stencil()
{
    return DX8Wrapper::Has_Stencil();
}

WW3DFormat Renderer::Get_Back_Buffer_Format()
{
    return DX8Wrapper::getBackBufferFormat();
}

SurfaceClass * Renderer::Get_Back_Buffer(unsigned int num)
{
    return DX8Wrapper::_Get_DX8_Back_Buffer(num);
}

bool Renderer::Supports_Texture_Format(WW3DFormat format)
{
    return DX8Wrapper::Get_Current_Caps()->Support_Texture_Format(format);
}

bool Renderer::Supports_DXTC()
{
    return DX8Wrapper::Get_Current_Caps()->Support_DXTC();
}

bool Renderer::Supports_Dot3()
{
    return DX8Wrapper::Get_Current_Caps()->Support_Dot3();
}

bool Renderer::Supports_Point_Sprites()
{
    return DX8Wrapper::Get_Current_Caps()->Support_PointSprites();
}

bool Renderer::Supports_NPatches()
{
    return DX8Wrapper::Get_Current_Caps()->Support_NPatches();
}

bool Renderer::Supports_Bump_Envmap()
{
    return DX8Wrapper::Get_Current_Caps()->Support_Bump_Envmap();
}

bool Renderer::Supports_Bump_Envmap_Luminance()
{
    return DX8Wrapper::Get_Current_Caps()->Support_Bump_Envmap_Luminance();
}

bool Renderer::Supports_ZBias()
{
    return DX8Wrapper::Get_Current_Caps()->Support_ZBias();
}

int Renderer::Get_Max_Textures_Per_Pass()
{
    return DX8Wrapper::Get_Current_Caps()->Get_Max_Textures_Per_Pass();
}

void Renderer::Set_Gamma(float gamma, float bright, float contrast, bool calibrate, bool uselimit)
{
    DX8Wrapper::Set_Gamma(gamma, bright, contrast, calibrate, uselimit);
}

void Renderer::Begin_Scene()
{
    DX8Wrapper::Begin_Scene();
}

void Renderer::End_Scene(bool flip_frame)
{
    DX8Wrapper::End_Scene(flip_frame);
}

void Renderer::Flip_To_Primary()
{
    DX8Wrapper::Flip_To_Primary();
}

void Renderer::Clear(bool clear_color, bool clear_z_stencil,
                     const Vector3 & color,
                     float dest_alpha, float z, unsigned int stencil)
{
    DX8Wrapper::Clear(clear_color, clear_z_stencil, color, dest_alpha, z, stencil);
}

void Renderer::Set_Viewport(const RenderViewport & viewport)
{
    D3DVIEWPORT8 vp;
    vp.X      = viewport.x;
    vp.Y      = viewport.y;
    vp.Width  = viewport.width;
    vp.Height = viewport.height;
    vp.MinZ   = viewport.min_z;
    vp.MaxZ   = viewport.max_z;
    DX8Wrapper::Set_Viewport(&vp);
}

void Renderer::Invalidate_Cached_Render_States()
{
    DX8Wrapper::Invalidate_Cached_Render_States();
}

void Renderer::Set_Render_Target_With_Z(TextureClass * texture, ZTextureClass * ztexture)
{
    DX8Wrapper::Set_Render_Target_With_Z(texture, ztexture);
}

void Renderer::Set_Default_Render_Target()
{
    DX8Wrapper::Set_Render_Target(static_cast<IDirect3DSurface8 *>(nullptr));
}

TextureClass * Renderer::Create_Render_Target(int width, int height, WW3DFormat format)
{
    return DX8Wrapper::Create_Render_Target(width, height, format);
}

bool Renderer::Is_Render_To_Texture()
{
    return DX8Wrapper::Is_Render_To_Texture();
}

void Renderer::Set_Shader(const ShaderClass & shader)
{
    DX8Wrapper::Set_Shader(shader);
}

void Renderer::Set_Material(const VertexMaterialClass * material)
{
    DX8Wrapper::Set_Material(material);
}

void Renderer::Set_Texture(unsigned stage, TextureBaseClass * texture)
{
    DX8Wrapper::Set_Texture(stage, texture);
}

void Renderer::Apply_Render_State_Changes()
{
    DX8Wrapper::Apply_Render_State_Changes();
}

void Renderer::Set_Fill_Mode(RenderFillMode mode)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE, To_D3D_Fill_Mode(mode));
}

void Renderer::Set_Color_Write_Mask(RenderColorWriteMask mask)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE, To_D3D_Color_Write_Mask(mask));
}

void Renderer::Set_Alpha_Blend_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHABLENDENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Blend_Factors(RenderBlend src, RenderBlend dest)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_SRCBLEND, To_D3D_Blend(src));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_DESTBLEND, To_D3D_Blend(dest));
}

void Renderer::Set_Blend_Op(RenderBlendOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_BLENDOP, To_D3D_Blend_Op(op));
}

void Renderer::Set_Depth_Compare(RenderCompare compare)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZFUNC, To_D3D_Compare(compare));
}

void Renderer::Set_Depth_Test_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Depth_Write_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZWRITEENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Stencil_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Stencil_Compare(RenderCompare compare)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC, To_D3D_Compare(compare));
}

void Renderer::Set_Stencil_Ref(unsigned ref)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF, ref);
}

void Renderer::Set_Stencil_Mask(unsigned mask)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILMASK, mask);
}

void Renderer::Set_Stencil_Write_Mask(unsigned mask)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILWRITEMASK, mask);
}

void Renderer::Set_Stencil_Fail_Op(RenderStencilOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL, To_D3D_Stencil_Op(op));
}

void Renderer::Set_Stencil_ZFail_Op(RenderStencilOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILZFAIL, To_D3D_Stencil_Op(op));
}

void Renderer::Set_Stencil_Pass_Op(RenderStencilOp op)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILPASS, To_D3D_Stencil_Op(op));
}

void Renderer::Set_Alpha_Test_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHATESTENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Alpha_Test_Compare(RenderCompare compare)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHAFUNC, To_D3D_Compare(compare));
}

void Renderer::Set_Alpha_Test_Reference(unsigned ref)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHAREF, ref);
}

void Renderer::Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream)
{
    DX8Wrapper::Set_Vertex_Buffer(vb, stream);
}

void Renderer::Set_Vertex_Buffer(const DynamicVBAccessClass & vba)
{
    DX8Wrapper::Set_Vertex_Buffer(vba);
}

void Renderer::Set_Index_Buffer(const IndexBufferClass * ib, unsigned int index_base_offset)
{
    DX8Wrapper::Set_Index_Buffer(ib, check_cast<unsigned short>(index_base_offset));
}

void Renderer::Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned int index_base_offset)
{
    DX8Wrapper::Set_Index_Buffer(iba, check_cast<unsigned short>(index_base_offset));
}

void Renderer::Set_Index_Buffer_Index_Offset(unsigned offset)
{
    DX8Wrapper::Set_Index_Buffer_Index_Offset(offset);
}

void Renderer::Draw_Triangles(unsigned int buffer_type, unsigned int start_index, unsigned int polygon_count,
                              unsigned int min_vertex_index, unsigned int vertex_count)
{
    DX8Wrapper::Draw_Triangles(buffer_type, check_cast<unsigned short>(start_index), check_cast<unsigned short>(polygon_count),
                               check_cast<unsigned short>(min_vertex_index), check_cast<unsigned short>(vertex_count));
}

void Renderer::Draw_Triangles(unsigned int start_index, unsigned int polygon_count,
                              unsigned int min_vertex_index, unsigned int vertex_count)
{
    DX8Wrapper::Draw_Triangles(check_cast<unsigned short>(start_index), check_cast<unsigned short>(polygon_count),
                               check_cast<unsigned short>(min_vertex_index), check_cast<unsigned short>(vertex_count));
}

void Renderer::Draw_Strip(unsigned int start_index, unsigned int polygon_count,
                          unsigned int min_vertex_index, unsigned int vertex_count)
{
    DX8Wrapper::Draw_Strip(check_cast<unsigned short>(start_index), check_cast<unsigned short>(polygon_count),
                           check_cast<unsigned short>(min_vertex_index), check_cast<unsigned short>(vertex_count));
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix4x4 & m)
{
    DX8Wrapper::Set_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix3D & m)
{
    DX8Wrapper::Set_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Set_Texture_Transform(unsigned stage, const Matrix4x4 & m)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_Transform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + stage), m);
}

void Renderer::Set_Texture_Coord_Source(unsigned stage, RenderTexcoordSource source, unsigned uv_array_index)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX, To_D3D_Texcoord_Index(source) | uv_array_index);
}

void Renderer::Set_Texture_Transform_Count(unsigned stage, unsigned coord_count)
{
    WWASSERT(stage < MAX_TEXTURE_STAGES);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, To_D3D_Texture_Transform_Flags(coord_count));
}

void Renderer::Get_Transform(RenderTransform transform, Matrix4x4 & m)
{
    DX8Wrapper::Get_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Set_World_Identity()
{
    DX8Wrapper::Set_World_Identity();
}

void Renderer::Set_View_Identity()
{
    DX8Wrapper::Set_View_Identity();
}

void Renderer::Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float znear, float zfar)
{
    DX8Wrapper::Set_Projection_Transform_With_Z_Bias(matrix, znear, zfar);
}

void Renderer::Set_Ambient(const Vector3 & color)
{
    DX8Wrapper::Set_Ambient(color);
}

void Renderer::Set_Light_Environment(LightEnvironmentClass * light_env)
{
    DX8Wrapper::Set_Light_Environment(light_env);
}

void Renderer::Set_Light(unsigned index, const LightClass & light)
{
    DX8Wrapper::Set_Light(index, light);
}

void Renderer::Clear_Light(unsigned index)
{
    DX8Wrapper::Set_Light(index, nullptr);
}

void Renderer::Set_Fog(bool enable, const Vector3 & color, float start, float end)
{
    DX8Wrapper::Set_Fog(enable, color, start, end);
}


bool Renderer::Set_Render_Device(const char * dev_name, int width, int height, int bits, int windowed, bool resize_window)
{
    return DX8Wrapper::Set_Render_Device(dev_name, width, height, bits, windowed, resize_window);
}

bool Renderer::Set_Render_Device(int dev, int width, int height, int bits, int windowed, bool resize_window, bool reset_device, bool restore_assets)
{
    return DX8Wrapper::Set_Render_Device(dev, width, height, bits, windowed, resize_window, reset_device, restore_assets);
}

bool Renderer::Set_Any_Render_Device()
{
    return DX8Wrapper::Set_Any_Render_Device();
}

bool Renderer::Set_Next_Render_Device()
{
    return DX8Wrapper::Set_Next_Render_Device();
}

bool Renderer::Toggle_Windowed()
{
    return DX8Wrapper::Toggle_Windowed();
}

const RenderDeviceDescClass & Renderer::Get_Render_Device_Desc(int deviceidx)
{
    return DX8Wrapper::Get_Render_Device_Desc(deviceidx);
}

bool Renderer::Set_Device_Resolution(int width, int height, int bits, int windowed, bool resize_window)
{
    return DX8Wrapper::Set_Device_Resolution(width, height, bits, windowed, resize_window);
}

bool Renderer::Registry_Save_Render_Device(const char * sub_key)
{
    return DX8Wrapper::Registry_Save_Render_Device(sub_key);
}

bool Renderer::Registry_Save_Render_Device(const char * sub_key, int device, int width, int height, int depth, bool windowed, int texture_depth)
{
    return DX8Wrapper::Registry_Save_Render_Device(sub_key, device, width, height, depth, windowed, texture_depth);
}

bool Renderer::Registry_Load_Render_Device(const char * sub_key, bool resize_window)
{
    return DX8Wrapper::Registry_Load_Render_Device(sub_key, resize_window);
}

bool Renderer::Registry_Load_Render_Device(const char * sub_key, char * device, int device_len, int & width, int & height, int & depth, int & windowed, int & texture_depth)
{
    return DX8Wrapper::Registry_Load_Render_Device(sub_key, device, device_len, width, height, depth, windowed, texture_depth);
}

void Renderer::Set_Swap_Interval(int swap)
{
    DX8Wrapper::Set_Swap_Interval(swap);
}

RenderDeviceStatus Renderer::Get_Device_Status()
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    if (device == nullptr) {
        return RenderDeviceStatus_Ok;
    }

    HRESULT hr = device->TestCooperativeLevel();
    if (hr == D3DERR_DEVICELOST) {
        return RenderDeviceStatus_Lost;
    }
    if (hr == D3DERR_DEVICENOTRESET) {
        return RenderDeviceStatus_NotReset;
    }
    return RenderDeviceStatus_Ok;
}

bool Renderer::Has_Device()
{
    return DX8Wrapper::_Get_D3D_Device8() != nullptr;
}

bool Renderer::Is_Device_Lost()
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    return device != nullptr && device->TestCooperativeLevel() != D3D_OK;
}

bool Renderer::Is_Device_Ready()
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    return device != nullptr && device->TestCooperativeLevel() == D3D_OK;
}

void Renderer::Reset_Device()
{
    DX8Wrapper::Reset_Device();
}

void Renderer::Set_Device_Cleanup_Hook(DX8_CleanupHook * hook)
{
    DX8Wrapper::SetCleanupHook(hook);
}

void Renderer::Set_MSAA_Mode(RenderMSAAMode mode)
{
    switch (mode) {
    default:
    case RenderMSAAMode_None:
        DX8Wrapper::Set_MSAA_Mode(D3DMULTISAMPLE_NONE);
        break;

    case RenderMSAAMode_2X:
        DX8Wrapper::Set_MSAA_Mode(D3DMULTISAMPLE_2_SAMPLES);
        break;

    case RenderMSAAMode_4X:
        DX8Wrapper::Set_MSAA_Mode(D3DMULTISAMPLE_4_SAMPLES);
        break;

    case RenderMSAAMode_8X:
        DX8Wrapper::Set_MSAA_Mode(D3DMULTISAMPLE_8_SAMPLES);
        break;
    }
}

RenderMSAAMode Renderer::Get_MSAA_Mode()
{
    switch (DX8Wrapper::Get_MSAA_Mode()) {
    default:
    case D3DMULTISAMPLE_NONE:
        return RenderMSAAMode_None;

    case D3DMULTISAMPLE_2_SAMPLES:
        return RenderMSAAMode_2X;

    case D3DMULTISAMPLE_4_SAMPLES:
        return RenderMSAAMode_4X;

    case D3DMULTISAMPLE_8_SAMPLES:
        return RenderMSAAMode_8X;
    }
}

bool Renderer::Get_Device_Identity(RenderDeviceIdentity & identity)
{
    const DX8Caps * caps = DX8Wrapper::Get_Current_Caps();
    if (caps == nullptr)
    {
        return false;
    }

    identity = {};
    identity.max_simultaneous_textures = caps->Get_Max_Simultaneous_Textures();
    identity.pixel_shader_major = caps->Get_Pixel_Shader_Major_Version();
    identity.pixel_shader_minor = caps->Get_Pixel_Shader_Minor_Version();

    IDirect3D8 * d3d = DX8Wrapper::_Get_D3D8();
    if (d3d != nullptr)
    {
        D3DADAPTER_IDENTIFIER8 adapter;
        ::ZeroMemory(&adapter, sizeof(adapter));
        if (SUCCEEDED(d3d->GetAdapterIdentifier(0, D3DENUM_NO_WHQL_LEVEL, &adapter)))
        {
            identity.vendor_id = adapter.VendorId;
            identity.device_id = adapter.DeviceId;
            identity.driver_version = static_cast<std::uint64_t>(adapter.DriverVersion.QuadPart);
        }
    }

    return true;
}

bool Renderer::Capture_Back_Buffer_Image(unsigned int num, RenderImage & image)
{
    image = RenderImage();

    SurfaceClass * back_buffer = DX8Wrapper::_Get_DX8_Back_Buffer(num);
    if (back_buffer == nullptr)
    {
        return false;
    }

    SurfaceClass::SurfaceDescription desc;
    back_buffer->Get_Description(desc);

    SurfaceClass * copy = NEW_REF(SurfaceClass, (desc.Width, desc.Height, desc.Format));
    DX8Wrapper::_Copy_DX8_Rects(back_buffer->Peek_D3D_Surface(), nullptr, 0, copy->Peek_D3D_Surface(), nullptr);

    back_buffer->Release_Ref();

    int source_pitch = 0;
    unsigned char *source_bits = static_cast<unsigned char *>(copy->Lock(&source_pitch));
    if (source_bits == nullptr)
    {
        copy->Release_Ref();
        return false;
    }

    const unsigned row_bytes = desc.Width * 4;
    image.Width = desc.Width;
    image.Height = desc.Height;
    image.Format = desc.Format;
    image.Pitch = row_bytes;
    image.Bytes.resize(static_cast<size_t>(image.Pitch) * image.Height);

    for (unsigned row = 0; row < image.Height; ++row)
    {
        memcpy(image.Bytes.data() + static_cast<size_t>(row) * image.Pitch,
               source_bits + static_cast<size_t>(row) * source_pitch,
               row_bytes);
    }

    copy->Unlock();
    copy->Release_Ref();
    return true;
}

void Renderer::Set_Texture_Bitdepth(int bitdepth)
{
    DX8Wrapper::Set_Texture_Bitdepth(bitdepth);
}

bool Renderer::Supports_Texture_Filter(RenderTextureFilterCapability capability)
{
    const auto * caps = DX8Wrapper::Get_Current_Caps();
    if (caps == nullptr)
    {
        return false;
    }

    const DWORD filter_caps = caps->Get_DX8_Caps().TextureFilterCaps;
    switch (capability)
    {
        case RenderTextureFilterCapability_MinLinear:
            return (filter_caps & D3DPTFILTERCAPS_MINFLINEAR) != 0;
        case RenderTextureFilterCapability_MagLinear:
            return (filter_caps & D3DPTFILTERCAPS_MAGFLINEAR) != 0;
        case RenderTextureFilterCapability_MipLinear:
            return (filter_caps & D3DPTFILTERCAPS_MIPFLINEAR) != 0;
        case RenderTextureFilterCapability_MinAnisotropic:
            return (filter_caps & D3DPTFILTERCAPS_MINFANISOTROPIC) != 0;
        case RenderTextureFilterCapability_MagAnisotropic:
            return (filter_caps & D3DPTFILTERCAPS_MAGFANISOTROPIC) != 0;
        default:
            return false;
    }
}

bool Renderer::Supports_Texture_Op(RenderTextureOpCapability capability)
{
    const auto * caps = DX8Wrapper::Get_Current_Caps();
    if (caps == nullptr)
    {
        return false;
    }

    const DWORD texture_op_caps = caps->Get_DX8_Caps().TextureOpCaps;
    switch (capability)
    {
        case RenderTextureOpCapability_Disable:
            return (texture_op_caps & D3DTEXOPCAPS_DISABLE) != 0;
        case RenderTextureOpCapability_SelectArg1:
            return (texture_op_caps & D3DTEXOPCAPS_SELECTARG1) != 0;
        case RenderTextureOpCapability_SelectArg2:
            return (texture_op_caps & D3DTEXOPCAPS_SELECTARG2) != 0;
        case RenderTextureOpCapability_Modulate:
            return (texture_op_caps & D3DTEXOPCAPS_MODULATE) != 0;
        case RenderTextureOpCapability_Modulate2X:
            return (texture_op_caps & D3DTEXOPCAPS_MODULATE2X) != 0;
        case RenderTextureOpCapability_Add:
            return (texture_op_caps & D3DTEXOPCAPS_ADD) != 0;
        case RenderTextureOpCapability_AddSigned:
            return (texture_op_caps & D3DTEXOPCAPS_ADDSIGNED) != 0;
        case RenderTextureOpCapability_AddSigned2X:
            return (texture_op_caps & D3DTEXOPCAPS_ADDSIGNED2X) != 0;
        case RenderTextureOpCapability_Subtract:
            return (texture_op_caps & D3DTEXOPCAPS_SUBTRACT) != 0;
        case RenderTextureOpCapability_AddSmooth:
            return (texture_op_caps & D3DTEXOPCAPS_ADDSMOOTH) != 0;
        case RenderTextureOpCapability_BlendTextureAlpha:
            return (texture_op_caps & D3DTEXOPCAPS_BLENDTEXTUREALPHA) != 0;
        case RenderTextureOpCapability_BlendCurrentAlpha:
            return (texture_op_caps & D3DTEXOPCAPS_BLENDCURRENTALPHA) != 0;
        case RenderTextureOpCapability_ModulateAlphaAddColor:
            return caps->Support_ModAlphaAddClr();
        case RenderTextureOpCapability_BumpEnvMap:
            return (texture_op_caps & D3DTEXOPCAPS_BUMPENVMAP) != 0;
        case RenderTextureOpCapability_BumpEnvMapLuminance:
            return (texture_op_caps & D3DTEXOPCAPS_BUMPENVMAPLUMINANCE) != 0;
        default:
            return false;
    }
}

bool Renderer::Supports_Fog()
{
    const auto * caps = DX8Wrapper::Get_Current_Caps();
    return caps != nullptr && caps->Is_Fog_Allowed();
}

bool Renderer::Is_Legacy_Voodoo3()
{
    const auto * caps = DX8Wrapper::Get_Current_Caps();
    return caps != nullptr
        && caps->Get_Vendor() == DX8Caps::VENDOR_3DFX
        && caps->Get_Device() == DX8Caps::DEVICE_3DFX_VOODOO_3;
}

int Renderer::Get_Max_Texture_Size()
{
    const D3DCAPS8 & caps = DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps();
    return (int)std::min(caps.MaxTextureWidth, caps.MaxTextureHeight);
}

void Renderer::Begin_Device_Statistics()
{
    DX8Wrapper::Begin_Statistics();
}

void Renderer::End_Device_Statistics()
{
    DX8Wrapper::End_Statistics();
}

bool Renderer::Initialize_View_Capture(RenderViewCapture kind)
{
    DX8ViewCaptureState * state = GetViewCaptureState(kind);
    if (state == nullptr) {
        return false;
    }

    ReleaseViewCaptureState(*state);

    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    if (device == nullptr) {
        return false;
    }

    HRESULT hr = device->GetRenderTarget(&state->oldRenderSurface);
    if (hr != S_OK || state->oldRenderSurface == nullptr) {
        ReleaseViewCaptureState(*state);
        return false;
    }

    D3DSURFACE_DESC desc;
    state->oldRenderSurface->GetDesc(&desc);

    // TheSuperHackers @bugfix Redirecting rendering to a non-multisampled texture
    // while using a multisampled depth buffer is an API violation in DX8.
    if (desc.MultiSampleType != D3DMULTISAMPLE_NONE) {
        ReleaseViewCaptureState(*state);
        return false;
    }

    hr = device->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET,
                               desc.Format, D3DPOOL_DEFAULT, &state->renderTexture);
    if (hr != S_OK || state->renderTexture == nullptr) {
        ReleaseViewCaptureState(*state);
        return false;
    }

    hr = state->renderTexture->GetSurfaceLevel(0, &state->newRenderSurface);
    if (hr != S_OK || state->newRenderSurface == nullptr) {
        ReleaseViewCaptureState(*state);
        return false;
    }

    hr = device->GetDepthStencilSurface(&state->oldDepthSurface);
    if (hr != S_OK || state->oldDepthSurface == nullptr) {
        ReleaseViewCaptureState(*state);
        return false;
    }

    return true;
}

void Renderer::Release_View_Capture(RenderViewCapture kind)
{
    DX8ViewCaptureState * state = GetViewCaptureState(kind);
    if (state != nullptr) {
        ReleaseViewCaptureState(*state);
    }
}

bool Renderer::Supports_View_Capture(RenderViewCapture kind)
{
    const DX8ViewCaptureState * state = GetViewCaptureState(kind);
    return state != nullptr && state->newRenderSurface != nullptr && state->oldDepthSurface != nullptr;
}

bool Renderer::Begin_View_Capture(RenderViewCapture kind)
{
    DX8ViewCaptureState * state = GetViewCaptureState(kind);
    if (state == nullptr || state->active || state->newRenderSurface == nullptr || state->oldDepthSurface == nullptr) {
        return false;
    }

    HRESULT hr = DX8Wrapper::_Get_D3D_Device8()->SetRenderTarget(state->newRenderSurface, state->oldDepthSurface);
    if (hr != S_OK) {
        ReleaseViewCaptureState(*state);
        return false;
    }

    state->active = true;
    return true;
}

bool Renderer::End_View_Capture(RenderViewCapture kind)
{
    DX8ViewCaptureState * state = GetViewCaptureState(kind);
    if (state == nullptr || !state->active) {
        return false;
    }

    HRESULT hr = DX8Wrapper::_Get_D3D_Device8()->SetRenderTarget(state->oldRenderSurface, state->oldDepthSurface);
    if (hr != S_OK) {
        state->active = false;
        return false;
    }

    DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
    DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
    DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
    DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
    DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);

    state->active = false;
    return true;
}

bool Renderer::Is_View_Capture_Active(RenderViewCapture kind)
{
    const DX8ViewCaptureState * state = GetViewCaptureState(kind);
    return state != nullptr && state->active;
}

bool Renderer::Has_View_Capture(RenderViewCapture kind)
{
    const DX8ViewCaptureState * state = GetViewCaptureState(kind);
    return state != nullptr && state->renderTexture != nullptr;
}

bool Renderer::Bind_View_Capture_Texture(RenderViewCapture kind, unsigned int stage)
{
    DX8ViewCaptureState * state = GetViewCaptureState(kind);
    if (state == nullptr || state->renderTexture == nullptr) {
        return false;
    }

    DX8Wrapper::_Get_D3D_Device8()->SetTexture(stage, state->renderTexture);
    return true;
}

bool Renderer::Draw_View_Capture_Quad(RenderViewCapture kind,
                                        const RenderScreenVertex * vertices,
                                        unsigned int vertex_count,
                                        bool use_second_uv)
{
    if (vertex_count < 4 || vertices == nullptr || !Bind_View_Capture_Texture(kind, 0)) {
        return false;
    }

    return Draw_Screen_Quad(vertices, vertex_count, use_second_uv);
}

bool Renderer::Draw_Screen_Quad(const RenderScreenVertex * vertices,
                                  unsigned int vertex_count,
                                  bool use_second_uv)
{
    if (vertex_count < 4 || vertices == nullptr) {
        return false;
    }

    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    if (device == nullptr) {
        return false;
    }

    device->SetVertexShader(GetScreenQuadFVF(use_second_uv));
    HRESULT hr = device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(RenderScreenVertex));
    return hr == S_OK;
}

void Renderer::Apply_Sorted_Batch_State(const RenderSortedBatchState & state)
{
    if (state.shader != nullptr)
    {
        Set_Shader(*state.shader);
    }
    Set_Material(state.material);
    const auto * caps = DX8Wrapper::Get_Current_Caps();
    unsigned max_stages = MAX_TEXTURE_STAGES;
    if (caps != nullptr && (unsigned)caps->Get_Max_Textures_Per_Pass() < max_stages)
    {
        max_stages = (unsigned)caps->Get_Max_Textures_Per_Pass();
    }
    for (unsigned i = 0; i < max_stages; ++i)
    {
        Set_Texture(i, state.textures[i]);
    }
    if (state.world != nullptr)
    {
        DX8Wrapper::_Set_DX8_Transform(
            D3DTS_WORLD,
            reinterpret_cast<const D3DMATRIX &>(*state.world));
    }
    if (state.view != nullptr)
    {
        DX8Wrapper::_Set_DX8_Transform(
            D3DTS_VIEW,
            reinterpret_cast<const D3DMATRIX &>(*state.view));
    }
    if (state.material == nullptr || !state.material->Get_Lighting())
    {
        return;
    }
    for (int i = 0; i < 4; ++i)
    {
        if (state.lights.enabled[i])
        {
            const RenderLight & src = state.lights.lights[i];
            D3DLIGHT8 light;
            memset(&light, 0, sizeof(light));
            light.Type = static_cast<D3DLIGHTTYPE>(src.type);
            light.Position.x = src.position[0];
            light.Position.y = src.position[1];
            light.Position.z = src.position[2];
            light.Direction.x = src.direction[0];
            light.Direction.y = src.direction[1];
            light.Direction.z = src.direction[2];
            light.Diffuse.r = src.diffuse[0];
            light.Diffuse.g = src.diffuse[1];
            light.Diffuse.b = src.diffuse[2];
            light.Diffuse.a = src.diffuse[3];
            light.Ambient.r = src.ambient[0];
            light.Ambient.g = src.ambient[1];
            light.Ambient.b = src.ambient[2];
            light.Ambient.a = src.ambient[3];
            light.Specular.r = src.specular[0];
            light.Specular.g = src.specular[1];
            light.Specular.b = src.specular[2];
            light.Specular.a = src.specular[3];
            light.Range = src.range;
            light.Falloff = src.falloff;
            light.Attenuation0 = src.attenuation[0];
            light.Attenuation1 = src.attenuation[1];
            light.Attenuation2 = src.attenuation[2];
            light.Theta = src.theta;
            light.Phi = src.phi;
            DX8Wrapper::Set_DX8_Light(i, &light);
        }
        else
        {
            DX8Wrapper::Set_DX8_Light(i, nullptr);
            break;
        }
    }
}

void Renderer::Restore_Legacy_Render_State_For_Sorted_Draw(const RenderStateStruct & state)
{
    DX8Wrapper::Set_Render_State(state);
}

void Renderer::Capture_Legacy_Render_State_For_Sorted_Draw(RenderStateStruct & state)
{
    DX8Wrapper::Get_Render_State(state);
}

void Renderer::Release_Legacy_Render_State_For_Sorted_Draw()
{
    DX8Wrapper::Release_Render_State();
}

void Renderer::Apply_Material_State(const RenderMaterialState & material)
{
    D3DMATERIAL8 dx_material;
    memcpy(&dx_material.Diffuse, material.diffuse, sizeof(dx_material.Diffuse));
    memcpy(&dx_material.Ambient, material.ambient, sizeof(dx_material.Ambient));
    memcpy(&dx_material.Specular, material.specular, sizeof(dx_material.Specular));
    memcpy(&dx_material.Emissive, material.emissive, sizeof(dx_material.Emissive));
    dx_material.Power = material.power;
    DX8Wrapper::Set_DX8_Material(&dx_material);
}

void Renderer::Set_Material_Color_Source(RenderMaterialColorSource ambient_source,
                                           RenderMaterialColorSource diffuse_source,
                                           RenderMaterialColorSource emissive_source)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_AMBIENTMATERIALSOURCE, To_D3D_Material_Color_Source(ambient_source));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_DIFFUSEMATERIALSOURCE, To_D3D_Material_Color_Source(diffuse_source));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_EMISSIVEMATERIALSOURCE, To_D3D_Material_Color_Source(emissive_source));
}

void Renderer::Bind_Texture_Immediate(unsigned int stage, TextureBaseClass * texture)
{
    IDirect3DBaseTexture8 * raw = (texture != nullptr) ? texture->Peek_D3D_Base_Texture() : nullptr;
    DX8Wrapper::Set_DX8_Texture(stage, raw);
}

void Renderer::Bind_Texture_Raw(unsigned int stage, TextureBaseClass * texture)
{
    IDirect3DBaseTexture8 * raw = (texture != nullptr) ? texture->Peek_D3D_Base_Texture() : nullptr;
    DX8Wrapper::_Get_D3D_Device8()->SetTexture(stage, raw);
}

void Renderer::Set_Normalize_Normals(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_NORMALIZENORMALS, enable ? TRUE : FALSE);
}

void Renderer::Show_Hardware_Cursor(bool show)
{
    IDirect3DDevice8 * pDev = DX8Wrapper::_Get_D3D_Device8();
    if (pDev != nullptr)
    {
        pDev->ShowCursor(show ? TRUE : FALSE);
    }
}

void Renderer::Set_Hardware_Cursor_Image(int hotspot_x, int hotspot_y, SurfaceClass * surface)
{
    IDirect3DDevice8 * pDev = DX8Wrapper::_Get_D3D_Device8();
    if (pDev != nullptr)
    {
        pDev->SetCursorProperties(hotspot_x, hotspot_y, surface->Peek_D3D_Surface());
    }
}

void Renderer::Set_Hardware_Cursor_Position(int x, int y)
{
    IDirect3DDevice8 * pDev = DX8Wrapper::_Get_D3D_Device8();
    if (pDev != nullptr)
    {
        pDev->SetCursorPosition(x, y, D3DCURSOR_IMMEDIATE_UPDATE);
    }
}

void Renderer::Set_Z_Bias(int bias)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZBIAS, static_cast<unsigned>(bias));
}

void Renderer::Set_Shade_Mode(RenderShade mode)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_SHADEMODE, To_D3D_Shade_Mode(mode));
}

RenderColorWriteMask Renderer::Get_Color_Write_Mask()
{
    IDirect3DDevice8 * device = DX8Wrapper::_Get_D3D_Device8();
    if (device != nullptr)
    {
        DWORD value = 0;
        if (SUCCEEDED(device->GetRenderState(D3DRS_COLORWRITEENABLE, &value)))
        {
            return value;
        }
    }
    return DX8Wrapper::Get_DX8_Render_State(D3DRS_COLORWRITEENABLE);
}

bool Renderer::Supports_Color_Write_Mask()
{
    if (!DX8Wrapper::Get_Current_Caps()) {
        return false;
    }
    return (DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps().PrimitiveMiscCaps & D3DPMISCCAPS_COLORWRITEENABLE) != 0;
}

void Renderer::Set_Lighting_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_LIGHTING, enable ? TRUE : FALSE);
}

void Renderer::Set_Texture_Factor(unsigned argb)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, argb);
}

void Renderer::Set_Projected_Texture_Transform_Count(unsigned stage, unsigned coord_count)
{
    const unsigned flags = coord_count == 0 ? D3DTTFF_DISABLE : coord_count;
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, flags | D3DTTFF_PROJECTED);
}

void Renderer::Set_Texture_Address_U(unsigned stage, RenderTextureAddress u)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSU, To_D3D_Texture_Address(u));
}

void Renderer::Set_Texture_Address_V(unsigned stage, RenderTextureAddress v)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSV, To_D3D_Texture_Address(v));
}

void Renderer::Set_Texture_Address_Mode(unsigned stage, RenderTextureAddress u, RenderTextureAddress v)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSU, To_D3D_Texture_Address(u));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSV, To_D3D_Texture_Address(v));
}

void Renderer::Set_Texture_Address_Mode(unsigned stage, RenderTextureAddress u, RenderTextureAddress v, RenderTextureAddress w)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSU, To_D3D_Texture_Address(u));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSV, To_D3D_Texture_Address(v));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSW, To_D3D_Texture_Address(w));
}

void Renderer::Set_Texture_Border_Color(unsigned stage, unsigned argb)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BORDERCOLOR, argb);
}

void Renderer::Set_Texture_Sample_Filter(unsigned stage,
                                           RenderTextureFilter min_filter,
                                           RenderTextureFilter mag_filter,
                                           RenderTextureFilter mip_filter)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MINFILTER, To_D3D_Texture_Filter(min_filter));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MAGFILTER, To_D3D_Texture_Filter(mag_filter));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MIPFILTER, To_D3D_Texture_Filter(mip_filter));
}

void Renderer::Set_Texture_Min_Mag_Filter(unsigned stage,
                                            RenderTextureFilter min_filter,
                                            RenderTextureFilter mag_filter)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MINFILTER, To_D3D_Texture_Filter(min_filter));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MAGFILTER, To_D3D_Texture_Filter(mag_filter));
}

void Renderer::Set_Texture_Mip_Filter(unsigned stage, RenderTextureFilter mip_filter)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MIPFILTER, To_D3D_Texture_Filter(mip_filter));
}

void Renderer::Set_Texture_Max_Anisotropy(unsigned stage, unsigned max_anisotropy)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MAXANISOTROPY, max_anisotropy);
}

void Renderer::Set_Texture_Bump_Env_Matrix(unsigned stage,
                                             float m00,
                                             float m01,
                                             float m10,
                                             float m11)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT00, FloatAsDword(m00));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT01, FloatAsDword(m01));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT10, FloatAsDword(m10));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT11, FloatAsDword(m11));
}

void Renderer::Set_Texture_Color_Operation(unsigned stage, RenderTextureOp op)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_COLOROP, To_D3D_Texture_Op(op));
}

void Renderer::Set_Texture_Alpha_Operation(unsigned stage, RenderTextureOp op)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ALPHAOP, To_D3D_Texture_Op(op));
}

void Renderer::Set_Texture_Color_Argument(unsigned stage,
                                            unsigned argument_index,
                                            RenderTextureArg arg)
{
    static const D3DTEXTURESTAGESTATETYPE states[] = {
        D3DTSS_COLORARG0,
        D3DTSS_COLORARG1,
        D3DTSS_COLORARG2,
    };
    if (argument_index >= sizeof(states) / sizeof(states[0]))
    {
        return;
    }

    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, states[argument_index], To_D3D_Texture_Arg(arg));
}

void Renderer::Set_Texture_Alpha_Argument(unsigned stage,
                                            unsigned argument_index,
                                            RenderTextureArg arg)
{
    static const D3DTEXTURESTAGESTATETYPE states[] = {
        D3DTSS_ALPHAARG0,
        D3DTSS_ALPHAARG1,
        D3DTSS_ALPHAARG2,
    };
    if (argument_index >= sizeof(states) / sizeof(states[0]))
    {
        return;
    }

    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, states[argument_index], To_D3D_Texture_Arg(arg));
}

void Renderer::Set_Cull_Mode(RenderCull mode)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_CULLMODE, static_cast<unsigned>(mode));
}

RenderCull Renderer::Get_Cull_Mode()
{
    return static_cast<RenderCull>(DX8Wrapper::Get_DX8_Render_State(D3DRS_CULLMODE));
}

void Renderer::Set_Point_Sprite_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSPRITEENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Point_Scale_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALEENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Point_Size(float size, float min_size, float max_size)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSIZE, FloatAsDword(size));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSIZE_MIN, FloatAsDword(min_size));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSIZE_MAX, FloatAsDword(max_size));
}

void Renderer::Set_Point_Scale(float a, float b, float c)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALE_A, FloatAsDword(a));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALE_B, FloatAsDword(b));
    DX8Wrapper::Set_DX8_Render_State(D3DRS_POINTSCALE_C, FloatAsDword(c));
}

void Renderer::Set_Fog_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_FOGENABLE, enable ? TRUE : FALSE);
}

bool Renderer::Get_Fog_Enable()
{
    return DX8Wrapper::Get_Fog_Enable();
}

void Renderer::Set_Fog_Color(unsigned argb)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_FOGCOLOR, argb);
}

unsigned Renderer::Get_Fog_Color()
{
    return DX8Wrapper::Get_Fog_Color();
}

void Renderer::Set_Specular_Enable(bool enable)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_SPECULARENABLE, enable ? TRUE : FALSE);
}

void Renderer::Set_Patch_Segments(float level)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_PATCHSEGMENTS, FloatAsDword(level));
}

bool Renderer::Is_Triangle_Draw_Enabled()
{
    return DX8Wrapper::_Is_Triangle_Draw_Enabled();
}

void Renderer::Set_Triangle_Draw_Enabled(bool enable)
{
    DX8Wrapper::_Enable_Triangle_Draw(enable);
}

bool Renderer::Create_Vertex_Shader(const unsigned int * declaration,
                                      const unsigned int * shader,
                                      unsigned int usage,
                                      DWORD * handle)
{
    if (handle == nullptr) {
        return false;
    }

    DWORD dx_handle = 0;
    HRESULT hr = DX8Wrapper::_Get_D3D_Device8()->CreateVertexShader(
        reinterpret_cast<const DWORD *>(declaration),
        reinterpret_cast<const DWORD *>(shader),
        &dx_handle,
        static_cast<DWORD>(usage));
    if (FAILED(hr)) {
        return false;
    }

    *handle = static_cast<DWORD>(dx_handle);
    return true;
}

bool Renderer::Create_Pixel_Shader(const unsigned int * shader,
                                     DWORD * handle)
{
    if (handle == nullptr) {
        return false;
    }

    DWORD dx_handle = 0;
    HRESULT hr = DX8Wrapper::_Get_D3D_Device8()->CreatePixelShader(
        reinterpret_cast<const DWORD *>(shader),
        &dx_handle);
    if (FAILED(hr)) {
        return false;
    }

    *handle = static_cast<DWORD>(dx_handle);
    return true;
}

void Renderer::Delete_Vertex_Shader(DWORD vertex_shader)
{
    DX8Wrapper::_Get_D3D_Device8()->DeleteVertexShader(static_cast<DWORD>(vertex_shader));
}

void Renderer::Delete_Pixel_Shader(DWORD pixel_shader)
{
    DX8Wrapper::_Get_D3D_Device8()->DeletePixelShader(static_cast<DWORD>(pixel_shader));
}

void Renderer::Set_Vertex_Shader(DWORD vertex_shader)
{
    DX8Wrapper::Set_Vertex_Shader(static_cast<DWORD>(vertex_shader));
}

void Renderer::Set_Pixel_Shader(DWORD pixel_shader)
{
    DX8Wrapper::Set_Pixel_Shader(static_cast<DWORD>(pixel_shader));
}

void Renderer::Set_Pixel_Shader_Raw(DWORD pixel_shader)
{
    DX8Wrapper::_Get_D3D_Device8()->SetPixelShader(static_cast<DWORD>(pixel_shader));
}

void Renderer::Set_Vertex_Shader_Constant(int reg, const void * data, int count)
{
    DX8Wrapper::_Get_D3D_Device8()->SetVertexShaderConstant(reg, data, count);
}

void Renderer::Set_Pixel_Shader_Constant(int reg, const void * data, int count)
{
    DX8Wrapper::_Get_D3D_Device8()->SetPixelShaderConstant(reg, data, count);
}

bool Renderer::Has_Shader_Pipeline()
{
    return false;
}

bool Renderer::Supports_Hardware_Transform_And_Lighting()
{
    return DX8Wrapper::Get_Current_Caps()->Support_TnL();
}

bool Renderer::Supports_Instancing()
{
    return false;
}

bool Renderer::Requires_Delayed_Object_Shroud_Pass()
{
    return false;
}

RenderTextureLimits Renderer::Get_Texture_Limits()
{
    const D3DCAPS8 & caps = DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps();
    RenderTextureLimits limits;
    limits.max_width = caps.MaxTextureWidth;
    limits.max_height = caps.MaxTextureHeight;
    limits.max_volume_extent = caps.MaxVolumeExtent;
    limits.max_aspect_ratio = caps.MaxTextureAspectRatio;
    return limits;
}

void Renderer::Draw_Screen_Multiply_Quad(unsigned color, int x, int y, int width, int height)
{
}

bool Renderer::Capture_Back_Buffer_RGBA(unsigned int display_width, unsigned int display_height, unsigned int image_size,
                                        unsigned char * output_pixels, unsigned int output_capacity,
                                        unsigned int * output_width, unsigned int * output_height)
{
    return false;
}

bool Renderer::Request_Native_Screen_Shot(const char * path)
{
    return false;
}

bool Renderer::Request_Screen_Shot_Pixels(ScreenShotPixelsCallback callback, void * context)
{
    return false;
}

void Renderer::Begin_Effect_Overlay()
{
}

void Renderer::End_Effect_Overlay()
{
}

bool Renderer::Begin_Smudge_Distortion(float tactical_width_fraction, float tactical_height_fraction)
{
    return false;
}

void Renderer::End_Smudge_Distortion()
{
}

void Renderer::Begin_Water_Overlay()
{
}

void Renderer::End_Water_Overlay()
{
}

void Renderer::Set_Grayscale_Mode(bool enable)
{
}

void Renderer::Copy_Render_Target_To_Texture(TextureClass * dst_texture, TextureClass * src_render_target)
{
}

void Renderer::Begin_Sorted_Batch_Pass()
{
}

void Renderer::End_Sorted_Batch_Pass()
{
}

void Renderer::Set_Mesh_Render_Active(bool active)
{
}

void Renderer::Set_Point_Group_Render_Active(bool active)
{
}

void Renderer::Set_Streak_Render_Active(bool active)
{
}

bool Renderer::Submit_Rigid_Packet(int index_base_offset, unsigned int start_index, unsigned int primitive_count,
                                   unsigned int min_vertex_index, unsigned int vertex_count, bool triangle_strip)
{
    return false;
}

bool Renderer::Begin_Instanced_Batch(unsigned int max_instances)
{
    return false;
}

void Renderer::Add_Instance(const Matrix3D & world)
{
}

void Renderer::Submit_Instanced_Batch(unsigned int start_index, unsigned int polygon_count,
                                      unsigned int min_vertex_index, unsigned int vertex_count)
{
}

void Renderer::Draw_Terrain(const RenderTerrainDraw & terrain, VertexBufferClass * const * vertex_buffers, unsigned int vertex_buffer_count,
                            unsigned int polygon_count, unsigned int vertex_count)
{
}

void Renderer::Draw_Road(const RenderRoadDraw & road, unsigned int start_index, unsigned int polygon_count,
                         unsigned int min_vertex_index, unsigned int vertex_count)
{
}

void Renderer::Create_Effect_Resources(bool allow_pixel_shaders)
{
}

void Renderer::Release_Effect_Resources()
{
}

void Renderer::Draw_Water(const RenderWaterDraw & water, unsigned int start_index, unsigned int polygon_count,
                          unsigned int min_vertex_index, unsigned int vertex_count)
{
}

void Renderer::Set_Projected_Decal_Mode(RenderProjectedDecal mode)
{
}

void Renderer::Set_Shadow_Volume_Shader_Active(bool active)
{
}

void Renderer::Apply_Stencil_Shadow_Darken(unsigned shadow_color, unsigned stencil_read_mask, unsigned stencil_ref,
                                           int x, int y, int width, int height)
{
}

void Renderer::Set_Texture_Clamp_Mode(unsigned stage, bool clamp_u, bool clamp_v)
{
}

void Renderer::Clear_Texture_Transform(unsigned stage)
{
}

void Renderer::Set_World_Texture_Projection(unsigned stage, const RenderWorldProjection & projection)
{
}

void Renderer::Clear_Texture_Projection(unsigned stage)
{
}

void Renderer::Override_Terrain_Blend(bool enable)
{
}

void Renderer::Override_Alpha_Blend_Enable(bool enable)
{
}

void Renderer::Override_Blend(RenderBlend src, RenderBlend dest)
{
}

void Renderer::Override_Alpha_Test(bool enable, unsigned ref, RenderCompare compare)
{
}

void Renderer::Override_Texcoord_Index(unsigned stage, unsigned uv_index)
{
}

void Renderer::Set_Shroud_Texture_Pass_Active(bool active, unsigned stage)
{
}

void Renderer::Set_Shroud_Texture_Params(float offset_x, float offset_y, float scale_x, float scale_y)
{
}

void Renderer::Set_Object_Shroud_Texture_Pass_Active(bool active)
{
}

void Renderer::Set_Object_Shroud_Alpha_Mask_Texture(TextureBaseClass * texture)
{
}

void Renderer::Capture_Shroud_Texture(TextureClass * dst_texture, const void * pixel_data, unsigned dst_width, unsigned dst_height,
                                      unsigned src_width, unsigned src_height, unsigned src_x, unsigned src_y,
                                      unsigned dst_x, unsigned dst_y, unsigned pitch, WW3DFormat format, unsigned border_pixel)
{
}

void Renderer::Set_Cloud_Shadow_Params(bool enable, float scroll_x, float scroll_y, float stretch, TextureClass * cloud_texture)
{
}

void Renderer::Set_Tree_Vertex_Shader_Active(bool active)
{
}

void Renderer::Set_Tree_Shader_Constants(const float sway_table[11][4], const float shroud_offset[4], const float shroud_scale[4])
{
}

bool Renderer::Load_Legacy_Shader(const char * path, const unsigned int * declaration, unsigned int usage, RenderShaderKind kind, DWORD * handle)
{
    return false;
}

void Renderer::Invalidate_Cached_Texture(TextureBaseClass * texture)
{
}

void Renderer::Release_Cached_Texture(TextureBaseClass * texture)
{
}

RenderResource Renderer::Create_Texture(const TextureDesc & desc)
{
    return kInvalidRenderResource;
}

RenderResource Renderer::Register_Texture_Resource(TextureBaseClass * texture)
{
    return kInvalidRenderResource;
}

RenderResource Renderer::Register_Vertex_Buffer_Resource(VertexBufferClass * vb)
{
    return kInvalidRenderResource;
}

RenderResource Renderer::Register_Index_Buffer_Resource(IndexBufferClass * ib)
{
    return kInvalidRenderResource;
}

void Renderer::Destroy_Resource(RenderResource resource)
{
}

bool Renderer::Requires_Legacy_Buffer_Resources()
{
    return true;
}

void Renderer::Set_Sorted_Texture_Array_Page(int page)
{
}

bool Renderer::Submit_Sorted_Packet(const RenderSortedBatchState & packet, unsigned int start_index, unsigned int polygon_count,
                                    unsigned int vertex_count, int array_page)
{
    return false;
}

void Renderer::Submit_Sorted_Draw(const DynamicVBAccessClass & dyn_vb, const DynamicIBAccessClass & dyn_ib,
                                  unsigned int polygon_count, unsigned int vertex_count)
{
}

void Renderer::Upload_Vertex_Buffer_Data(const VertexBufferClass * vb, const void * data, unsigned int size_bytes)
{
}

void Renderer::Upload_Index_Buffer_Data(const IndexBufferClass * ib, const void * data, unsigned int size_bytes)
{
}

void Renderer::Upload_Vertex_Buffer_Sub_Range(const VertexBufferClass * vb, const void * data, unsigned int start_vertex, unsigned int size_bytes)
{
}

void Renderer::Upload_Index_Buffer_Sub_Range(const IndexBufferClass * ib, const void * data, unsigned int start_index, unsigned int size_bytes)
{
}

void Renderer::Capture_Dynamic_Vertex_Data(const DynamicVBAccessClass * vba, const void * data, unsigned int size_bytes)
{
}

void Renderer::Capture_Dynamic_Index_Data(const DynamicIBAccessClass * iba, const void * data, unsigned int size_bytes)
{
}

void * Renderer::Begin_Dynamic_Vertex_Write(const DynamicVBAccessClass * vba, unsigned int size_bytes)
{
    return nullptr;
}

void Renderer::End_Dynamic_Vertex_Write(const DynamicVBAccessClass * vba, const void * data, unsigned int size_bytes)
{
}

void * Renderer::Begin_Dynamic_Index_Write(const DynamicIBAccessClass * iba, unsigned int size_bytes)
{
    return nullptr;
}

void Renderer::End_Dynamic_Index_Write(const DynamicIBAccessClass * iba, const void * data, unsigned int size_bytes)
{
}

bool Renderer::Needs_Closed_Shadow_Volumes()
{
    return false;
}
