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

// TheSuperHackers @refactor bobtista 04/12/2026 Renderer definitions of the bgfx build. Each method maps
// the Renderer enums and structs to the legacy-valued types of the bgfx backend and calls it.

#include "WW3D2/Renderer.h"

#include "Backend/BgfxBackend.h"
#include "Backend/BgfxBackendTypes.h"
#include "FixedFunctionState.h"
#include "RenderStateDefs.h"
#include "WW3D2/dx8wrapper.h"
#include "WW3D2/formconv.h"
#include "WWMath/matrix3d.h"
#include "WWMath/matrix4.h"
#include "WWMath/vector3.h"
#include "WWMath/vector4.h"
#include "WWDebug/wwdebug.h"

static bool Initialized = false;
static bool Lite = false;

static CompareFunc To_Bgfx_Compare(RenderCompare compare)
{
    switch (compare)
    {
        case RenderCompare_Never:
            return RB_CMP_NEVER;
        case RenderCompare_Less:
            return RB_CMP_LESS;
        case RenderCompare_Equal:
            return RB_CMP_EQUAL;
        case RenderCompare_LessEqual:
            return RB_CMP_LESS_EQUAL;
        case RenderCompare_Greater:
            return RB_CMP_GREATER;
        case RenderCompare_NotEqual:
            return RB_CMP_NOT_EQUAL;
        case RenderCompare_GreaterEqual:
            return RB_CMP_GREATER_EQUAL;
        case RenderCompare_Always:
        default:
            return RB_CMP_ALWAYS;
    }
}

static StencilOp To_Bgfx_Stencil_Op(RenderStencilOp op)
{
    switch (op)
    {
        case RenderStencilOp_Zero:
            return RB_STENCIL_OP_ZERO;
        case RenderStencilOp_Replace:
            return RB_STENCIL_OP_REPLACE;
        case RenderStencilOp_IncrementSaturate:
            return RB_STENCIL_OP_INCR_SAT;
        case RenderStencilOp_DecrementSaturate:
            return RB_STENCIL_OP_DECR_SAT;
        case RenderStencilOp_Invert:
            return RB_STENCIL_OP_INVERT;
        case RenderStencilOp_Increment:
            return RB_STENCIL_OP_INCR;
        case RenderStencilOp_Decrement:
            return RB_STENCIL_OP_DECR;
        case RenderStencilOp_Keep:
        default:
            return RB_STENCIL_OP_KEEP;
    }
}

static BlendFactor To_Bgfx_Blend(RenderBlend blend)
{
    switch (blend)
    {
        case RenderBlend_Zero:
            return RB_BLEND_ZERO;
        case RenderBlend_SrcColor:
            return RB_BLEND_SRC_COLOR;
        case RenderBlend_InvSrcColor:
            return RB_BLEND_INV_SRC_COLOR;
        case RenderBlend_SrcAlpha:
            return RB_BLEND_SRC_ALPHA;
        case RenderBlend_InvSrcAlpha:
            return RB_BLEND_INV_SRC_ALPHA;
        case RenderBlend_DestAlpha:
            return RB_BLEND_DEST_ALPHA;
        case RenderBlend_InvDestAlpha:
            return RB_BLEND_INV_DEST_ALPHA;
        case RenderBlend_DestColor:
            return RB_BLEND_DEST_COLOR;
        case RenderBlend_InvDestColor:
            return RB_BLEND_INV_DEST_COLOR;
        case RenderBlend_SrcAlphaSat:
            return RB_BLEND_SRC_ALPHA_SAT;
        case RenderBlend_One:
        default:
            return RB_BLEND_ONE;
    }
}

static BlendOp To_Bgfx_Blend_Op(RenderBlendOp op)
{
    switch (op)
    {
        case RenderBlendOp_Subtract:
            return RB_BLEND_OP_SUBTRACT;
        case RenderBlendOp_RevSubtract:
            return RB_BLEND_OP_REV_SUBTRACT;
        case RenderBlendOp_Min:
            return RB_BLEND_OP_MIN;
        case RenderBlendOp_Max:
            return RB_BLEND_OP_MAX;
        case RenderBlendOp_Add:
        default:
            return RB_BLEND_OP_ADD;
    }
}

static FillMode To_Bgfx_Fill_Mode(RenderFillMode mode)
{
    switch (mode)
    {
        case RenderFillMode_Point:
            return RB_FILL_POINT;
        case RenderFillMode_Wireframe:
            return RB_FILL_WIREFRAME;
        case RenderFillMode_Solid:
        default:
            return RB_FILL_SOLID;
    }
}

static ShadeMode To_Bgfx_Shade_Mode(RenderShade mode)
{
    switch (mode)
    {
        case RenderShade_Flat:
            return RB_SHADE_FLAT;
        case RenderShade_Phong:
            return RB_SHADE_PHONG;
        case RenderShade_Gouraud:
        default:
            return RB_SHADE_GOURAUD;
    }
}

static CullMode To_Bgfx_Cull_Mode(RenderCull mode)
{
    switch (mode)
    {
        case RenderCull_None:
            return RB_CULL_NONE;
        case RenderCull_CCW:
            return RB_CULL_CCW;
        case RenderCull_CW:
        default:
            return RB_CULL_CW;
    }
}

static TransformKind To_Bgfx_Transform(RenderTransform transform)
{
    switch (transform)
    {
        case RenderTransform_View:
            return RB_TRANSFORM_VIEW;
        case RenderTransform_Projection:
            return RB_TRANSFORM_PROJECTION;
        case RenderTransform_World:
        default:
            return RB_TRANSFORM_WORLD;
    }
}

static RenderBackendTexcoordSource To_Bgfx_Texcoord_Source(RenderTexcoordSource source)
{
    switch (source)
    {
        case RenderTexcoordSource_CameraSpaceNormal:
            return RB_TEXCOORD_CAMERA_SPACE_NORMAL;
        case RenderTexcoordSource_CameraSpacePosition:
            return RB_TEXCOORD_CAMERA_SPACE_POSITION;
        case RenderTexcoordSource_CameraSpaceReflection:
            return RB_TEXCOORD_CAMERA_SPACE_REFLECTION;
        case RenderTexcoordSource_MeshUV:
        default:
            return RB_TEXCOORD_MESH_UV;
    }
}

static RenderBackendTextureOperation To_Bgfx_Texture_Op(RenderTextureOp op)
{
    switch (op)
    {
        case RenderTextureOp_SelectArg1:
            return RB_TEXOP_SELECTARG1;
        case RenderTextureOp_SelectArg2:
            return RB_TEXOP_SELECTARG2;
        case RenderTextureOp_Modulate:
            return RB_TEXOP_MODULATE;
        case RenderTextureOp_Modulate2X:
            return RB_TEXOP_MODULATE2X;
        case RenderTextureOp_Add:
            return RB_TEXOP_ADD;
        case RenderTextureOp_AddSigned:
            return RB_TEXOP_ADDSIGNED;
        case RenderTextureOp_AddSigned2X:
            return RB_TEXOP_ADDSIGNED2X;
        case RenderTextureOp_Subtract:
            return RB_TEXOP_SUBTRACT;
        case RenderTextureOp_AddSmooth:
            return RB_TEXOP_ADDSMOOTH;
        case RenderTextureOp_BlendTextureAlpha:
            return RB_TEXOP_BLENDTEXTUREALPHA;
        case RenderTextureOp_BlendCurrentAlpha:
            return RB_TEXOP_BLENDCURRENTALPHA;
        case RenderTextureOp_ModulateAlphaAddColor:
            return RB_TEXOP_MODULATEALPHA_ADDCOLOR;
        case RenderTextureOp_BumpEnvMap:
            return RB_TEXOP_BUMPENVMAP;
        case RenderTextureOp_BumpEnvMapLuminance:
            return RB_TEXOP_BUMPENVMAPLUMINANCE;
        case RenderTextureOp_DotProduct3:
            return RB_TEXOP_DOTPRODUCT3;
        case RenderTextureOp_MultiplyAdd:
            return RB_TEXOP_MULTIPLYADD;
        case RenderTextureOp_Disable:
        default:
            return RB_TEXOP_DISABLE;
    }
}

static RenderBackendTextureArgument To_Bgfx_Texture_Arg(RenderTextureArg arg)
{
    return static_cast<RenderBackendTextureArgument>(static_cast<unsigned>(arg));
}

static RenderBackendTextureAddressMode To_Bgfx_Texture_Address(RenderTextureAddress address)
{
    switch (address)
    {
        case RenderTextureAddress_Clamp:
            return RB_TEXTURE_ADDRESS_CLAMP;
        case RenderTextureAddress_Border:
            return RB_TEXTURE_ADDRESS_BORDER;
        case RenderTextureAddress_Wrap:
        default:
            return RB_TEXTURE_ADDRESS_WRAP;
    }
}

static unsigned To_Legacy_Texture_Address(RenderTextureAddress address)
{
    switch (address)
    {
        case RenderTextureAddress_Clamp:
            return static_cast<unsigned>(D3DTADDRESS_CLAMP);
        case RenderTextureAddress_Border:
            return static_cast<unsigned>(D3DTADDRESS_BORDER);
        case RenderTextureAddress_Wrap:
        default:
            return static_cast<unsigned>(D3DTADDRESS_WRAP);
    }
}

static RenderBackendTextureSampleFilter To_Bgfx_Texture_Filter(RenderTextureFilter filter)
{
    switch (filter)
    {
        case RenderTextureFilter_None:
            return RB_TEXTURE_SAMPLE_NONE;
        case RenderTextureFilter_Point:
            return RB_TEXTURE_SAMPLE_POINT;
        case RenderTextureFilter_Anisotropic:
            return RB_TEXTURE_SAMPLE_ANISOTROPIC;
        case RenderTextureFilter_Linear:
        default:
            return RB_TEXTURE_SAMPLE_LINEAR;
    }
}

static RenderBackendTextureFilterCapability To_Bgfx_Texture_Filter_Capability(RenderTextureFilterCapability capability)
{
    switch (capability)
    {
        case RenderTextureFilterCapability_MagLinear:
            return RB_TEXTURE_FILTER_MAG_LINEAR;
        case RenderTextureFilterCapability_MipLinear:
            return RB_TEXTURE_FILTER_MIP_LINEAR;
        case RenderTextureFilterCapability_MinAnisotropic:
            return RB_TEXTURE_FILTER_MIN_ANISOTROPIC;
        case RenderTextureFilterCapability_MagAnisotropic:
            return RB_TEXTURE_FILTER_MAG_ANISOTROPIC;
        case RenderTextureFilterCapability_MinLinear:
        default:
            return RB_TEXTURE_FILTER_MIN_LINEAR;
    }
}

static RenderBackendMaterialColorSource To_Bgfx_Material_Color_Source(RenderMaterialColorSource source)
{
    switch (source)
    {
        case RenderMaterialColorSource_Color1:
            return RB_MATERIAL_COLOR_SOURCE_COLOR1;
        case RenderMaterialColorSource_Color2:
            return RB_MATERIAL_COLOR_SOURCE_COLOR2;
        case RenderMaterialColorSource_Material:
        default:
            return RB_MATERIAL_COLOR_SOURCE_MATERIAL;
    }
}

static RenderBackendViewCaptureKind To_Bgfx_View_Capture(RenderViewCapture kind)
{
    switch (kind)
    {
        case RenderViewCapture_Tactical:
        default:
            return RB_VIEW_CAPTURE_TACTICAL;
    }
}

static RenderBackendMSAAMode To_Bgfx_MSAA_Mode(RenderMSAAMode mode)
{
    switch (mode)
    {
        case RenderMSAAMode_2X:
            return RB_MSAA_2X;
        case RenderMSAAMode_4X:
            return RB_MSAA_4X;
        case RenderMSAAMode_8X:
            return RB_MSAA_8X;
        case RenderMSAAMode_None:
        default:
            return RB_MSAA_NONE;
    }
}

static RenderMSAAMode From_Bgfx_MSAA_Mode(RenderBackendMSAAMode mode)
{
    switch (mode)
    {
        case RB_MSAA_2X:
            return RenderMSAAMode_2X;
        case RB_MSAA_4X:
            return RenderMSAAMode_4X;
        case RB_MSAA_8X:
            return RenderMSAAMode_8X;
        case RB_MSAA_NONE:
        default:
            return RenderMSAAMode_None;
    }
}

static RenderBackendProjectedDecalMode To_Bgfx_Projected_Decal(RenderProjectedDecal mode)
{
    switch (mode)
    {
        case RenderProjectedDecal_BlobShadow:
            return RB_PROJECTED_DECAL_BLOB_SHADOW;
        case RenderProjectedDecal_Additive:
            return RB_PROJECTED_DECAL_ADDITIVE;
        case RenderProjectedDecal_Alpha:
            return RB_PROJECTED_DECAL_ALPHA;
        case RenderProjectedDecal_Multiply:
            return RB_PROJECTED_DECAL_MULTIPLY;
        case RenderProjectedDecal_None:
        default:
            return RB_PROJECTED_DECAL_NONE;
    }
}

static RenderBackendShaderKind To_Bgfx_Shader_Kind(RenderShaderKind kind)
{
    switch (kind)
    {
        case RenderShaderKind_Vertex:
            return RB_SHADER_VERTEX;
        case RenderShaderKind_Pixel:
        default:
            return RB_SHADER_PIXEL;
    }
}

static RenderBackendTerrainFiltering To_Bgfx_Terrain_Filtering(RenderTerrainFiltering filtering)
{
    switch (filtering)
    {
        case RenderTerrainFiltering_Point:
            return RB_TERRAIN_FILTER_POINT;
        case RenderTerrainFiltering_Trilinear:
            return RB_TERRAIN_FILTER_TRILINEAR;
        case RenderTerrainFiltering_Bilinear:
        default:
            return RB_TERRAIN_FILTER_BILINEAR;
    }
}

static RenderBackendViewport To_Bgfx_Viewport(const RenderViewport & viewport)
{
    RenderBackendViewport out;
    out.x = viewport.x;
    out.y = viewport.y;
    out.width = viewport.width;
    out.height = viewport.height;
    out.min_z = viewport.min_z;
    out.max_z = viewport.max_z;
    return out;
}

static RenderBackendWorldProjection To_Bgfx_World_Projection(const RenderWorldProjection & projection)
{
    RenderBackendWorldProjection out;
    out.offset_x = projection.offset_x;
    out.offset_y = projection.offset_y;
    out.scale_x = projection.scale_x;
    out.scale_y = projection.scale_y;
    out.bias_u = projection.bias_u;
    out.bias_v = projection.bias_v;
    return out;
}

static RenderBackendGroundMaps To_Bgfx_Ground_Maps(const RenderGroundMaps & maps)
{
    RenderBackendGroundMaps out;
    out.cloud_texture = maps.cloud_texture;
    out.cloud_projection = To_Bgfx_World_Projection(maps.cloud_projection);
    out.light_map_texture = maps.light_map_texture;
    out.light_map_projection = To_Bgfx_World_Projection(maps.light_map_projection);
    return out;
}

static RenderBackendMaterialState To_Bgfx_Material_State(const RenderMaterialState & material)
{
    RenderBackendMaterialState out;
    for (int i = 0; i < 4; ++i)
    {
        out.diffuse[i] = material.diffuse[i];
        out.ambient[i] = material.ambient[i];
        out.specular[i] = material.specular[i];
        out.emissive[i] = material.emissive[i];
    }
    out.power = material.power;
    return out;
}

static void To_Bgfx_Light(const RenderLight & light, RenderBackendLight & out)
{
    out.type = light.type;
    for (int i = 0; i < 3; ++i)
    {
        out.position[i] = light.position[i];
        out.direction[i] = light.direction[i];
        out.diffuse[i] = light.diffuse[i];
        out.ambient[i] = light.ambient[i];
        out.specular[i] = light.specular[i];
        out.attenuation[i] = light.attenuation[i];
    }
    out.range = light.range;
    out.falloff = light.falloff;
    out.theta = light.theta;
    out.phi = light.phi;
}

static RenderBackendSortedBatchState To_Bgfx_Sorted_Batch_State(const RenderSortedBatchState & state)
{
    RenderBackendSortedBatchState out;
    out.shader = state.shader;
    out.material = state.material;
    for (unsigned i = 0; i < RB_MAX_TEXTURE_STAGES; ++i)
    {
        out.textures[i] = state.textures[i];
    }
    out.world = state.world;
    out.view = state.view;
    for (unsigned i = 0; i < RB_MAX_LIGHTS; ++i)
    {
        To_Bgfx_Light(state.lights.lights[i], out.lights.lights[i]);
        out.lights.enabled[i] = state.lights.enabled[i];
    }
    for (int i = 0; i < 4; ++i)
    {
        out.material_snapshot.diffuse[i] = state.material_snapshot.diffuse[i];
        out.material_snapshot.ambient[i] = state.material_snapshot.ambient[i];
        out.material_snapshot.specular[i] = state.material_snapshot.specular[i];
        out.material_snapshot.emissive[i] = state.material_snapshot.emissive[i];
        out.material_snapshot.vertex_color_flags[i] = state.material_snapshot.vertex_color_flags[i];
        out.material_snapshot.lighting_enabled[i] = state.material_snapshot.lighting_enabled[i];
    }
    out.material_snapshot.valid = state.material_snapshot.valid;
    out.draw_flags = state.draw_flags;
    out.resolved_state = state.resolved_state;
    out.resolved_state_valid = state.resolved_state_valid;
    return out;
}

static_assert(MAX_TEXTURE_STAGES == RB_MAX_TEXTURE_STAGES, "Texture stage counts must match");
static_assert(sizeof(RenderScreenVertex) == sizeof(RenderBackendScreenVertex), "Screen vertex layouts must match");

static const RenderBackendScreenVertex * To_Bgfx_Screen_Vertices(const RenderScreenVertex * vertices)
{
    return reinterpret_cast<const RenderBackendScreenVertex *>(vertices);
}

static Matrix4x4 From_Legacy_Matrix(const LegacyTransformMatrix & matrix)
{
    Matrix4x4 out;
    for (int row = 0; row < 4; ++row)
    {
        for (int col = 0; col < 4; ++col)
        {
            out[row][col] = matrix.m[col][row];
        }
    }
    return out;
}

static Vector3 From_Legacy_Color(unsigned argb)
{
    const Vector4 color = DX8Wrapper::Convert_Color(argb);
    return Vector3(color.X, color.Y, color.Z);
}

void Bgfx_Set_Legacy_Render_State(unsigned state, unsigned value)
{
    FixedFunctionState::Set_Cached_Render_State(state, value);

    switch (state)
    {
        case RS::ZENABLE:
            BgfxBackend::Set_Depth_Test_Enable(value != 0);
            break;
        case RS::FILLMODE:
            BgfxBackend::Set_Fill_Mode(static_cast<FillMode>(value));
            break;
        case RS::SHADEMODE:
            BgfxBackend::Set_Shade_Mode(static_cast<ShadeMode>(value));
            break;
        case RS::ZWRITEENABLE:
            BgfxBackend::Set_Depth_Write_Enable(value != 0);
            break;
        case RS::ALPHATESTENABLE:
            BgfxBackend::Set_Alpha_Test_Enable(value != 0);
            break;
        case RS::SRCBLEND:
        case RS::DESTBLEND:
            BgfxBackend::Set_Blend_Factors(
                static_cast<BlendFactor>(FixedFunctionState::Cached_Render_State(RS::SRCBLEND)),
                static_cast<BlendFactor>(FixedFunctionState::Cached_Render_State(RS::DESTBLEND)));
            break;
        case RS::CULLMODE:
            BgfxBackend::Set_Cull_Mode(static_cast<CullMode>(value));
            break;
        case RS::ZFUNC:
            BgfxBackend::Set_Depth_Func(static_cast<CompareFunc>(value));
            break;
        case RS::ALPHAREF:
            BgfxBackend::Set_Alpha_Test_Reference(value);
            break;
        case RS::ALPHAFUNC:
            BgfxBackend::Set_Alpha_Test_Function(static_cast<CompareFunc>(value));
            break;
        case RS::ALPHABLENDENABLE:
            BgfxBackend::Set_Alpha_Blend_Enable(value != 0);
            break;
        case RS::FOGENABLE:
            BgfxBackend::Set_Fog_Enable(value != 0);
            break;
        case RS::SPECULARENABLE:
            BgfxBackend::Set_Specular_Enable(value != 0);
            break;
        case RS::FOGCOLOR:
            BgfxBackend::Set_Fog_Color(value);
            break;
        case RS::ZBIAS:
            BgfxBackend::Set_Z_Bias(static_cast<int>(value));
            break;
        case RS::STENCILENABLE:
            BgfxBackend::Set_Stencil_Enable(value != 0);
            break;
        case RS::STENCILFAIL:
            BgfxBackend::Set_Stencil_Fail_Op(static_cast<StencilOp>(value));
            break;
        case RS::STENCILZFAIL:
            BgfxBackend::Set_Stencil_ZFail_Op(static_cast<StencilOp>(value));
            break;
        case RS::STENCILPASS:
            BgfxBackend::Set_Stencil_Pass_Op(static_cast<StencilOp>(value));
            break;
        case RS::STENCILFUNC:
            BgfxBackend::Set_Stencil_Func(static_cast<CompareFunc>(value));
            break;
        case RS::STENCILREF:
            BgfxBackend::Set_Stencil_Ref(value);
            break;
        case RS::STENCILMASK:
            BgfxBackend::Set_Stencil_Mask(value);
            break;
        case RS::STENCILWRITEMASK:
            BgfxBackend::Set_Stencil_Write_Mask(value);
            break;
        case RS::TEXTUREFACTOR:
            BgfxBackend::Set_Texture_Factor(value);
            break;
        case RS::LIGHTING:
            BgfxBackend::Set_Lighting_Enable(value != 0);
            break;
        case RS::AMBIENT:
            BgfxBackend::Set_Ambient(From_Legacy_Color(value));
            break;
        case RS::NORMALIZENORMALS:
            BgfxBackend::Set_Normalize_Normals(value != 0);
            break;
        case RS::COLORWRITEENABLE:
            BgfxBackend::Set_Color_Write_Mask(value);
            break;
        case RS::BLENDOP:
            BgfxBackend::Set_Blend_Op(static_cast<BlendOp>(value));
            break;
        default:
            break;
    }
}

void Bgfx_Set_Legacy_Texture_Stage_State(unsigned stage, unsigned state, unsigned value)
{
    BgfxBackend::Set_Texture_Stage_State(stage, state, value);
}

void Bgfx_Set_Legacy_Transform(unsigned transform, const LegacyTransformMatrix & matrix)
{
    const unsigned texture0 = static_cast<unsigned>(D3DTS_TEXTURE0);
    const unsigned texture7 = static_cast<unsigned>(D3DTS_TEXTURE7);
    if (transform == static_cast<unsigned>(RB_TRANSFORM_WORLD) || transform == static_cast<unsigned>(RB_TRANSFORM_VIEW)
        || transform == static_cast<unsigned>(RB_TRANSFORM_PROJECTION))
    {
        BgfxBackend::Set_Transform(static_cast<TransformKind>(transform), From_Legacy_Matrix(matrix));
    }
    else if (transform >= texture0 && transform <= texture7)
    {
        BgfxBackend::Set_Texture_Transform(transform - texture0, From_Legacy_Matrix(matrix));
    }
    else
    {
        FixedFunctionState::Set_Cached_Transform(transform, matrix);
    }
}

bool Renderer::Init(void * window, bool lite)
{
    WWASSERT(!Initialized);
    if (Initialized)
    {
        return true;
    }

    Init_D3D_To_WW3_Conversion();
    BgfxBackend::Construct();
    if (!BgfxBackend::Init_Render_System(window, lite))
    {
        BgfxBackend::Destruct();
        return false;
    }

    Initialized = true;
    Lite = lite;
    return true;
}

void Renderer::Shutdown()
{
    if (Initialized)
    {
        if (!Lite)
        {
            BgfxBackend::Shutdown_Render_System();
        }
        BgfxBackend::Destruct();
    }
    Initialized = false;
}

bool Renderer::Is_Initialized()
{
    return Initialized;
}

bool Renderer::Set_Render_Device(const char * dev_name, int width, int height, int bits, int windowed, bool resize_window)
{
    return BgfxBackend::Set_Render_Device(dev_name, width, height, bits, windowed, resize_window);
}

bool Renderer::Set_Render_Device(int dev, int width, int height, int bits, int windowed, bool resize_window, bool reset_device, bool restore_assets)
{
    return BgfxBackend::Set_Render_Device(dev, width, height, bits, windowed, resize_window, reset_device, restore_assets);
}

bool Renderer::Set_Any_Render_Device()
{
    return BgfxBackend::Set_Any_Render_Device();
}

bool Renderer::Set_Next_Render_Device()
{
    return BgfxBackend::Set_Next_Render_Device();
}

bool Renderer::Toggle_Windowed()
{
    return BgfxBackend::Toggle_Windowed();
}

int Renderer::Get_Render_Device_Count()
{
    return BgfxBackend::Get_Render_Device_Count();
}

int Renderer::Get_Render_Device()
{
    return BgfxBackend::Get_Render_Device();
}

const RenderDeviceDescClass & Renderer::Get_Render_Device_Desc(int deviceidx)
{
    return BgfxBackend::Get_Render_Device_Desc(deviceidx);
}

const char * Renderer::Get_Render_Device_Name(int device_index)
{
    return BgfxBackend::Get_Render_Device_Name(device_index);
}

bool Renderer::Set_Device_Resolution(int width, int height, int bits, int windowed, bool resize_window)
{
    return BgfxBackend::Set_Device_Resolution(width, height, bits, windowed, resize_window);
}

void Renderer::Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    BgfxBackend::Get_Device_Resolution(width, height, bits, windowed);
}

void Renderer::Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    BgfxBackend::Get_Render_Target_Resolution(width, height, bits, windowed);
}

int Renderer::Get_Device_Resolution_Width()
{
    return BgfxBackend::Get_Device_Resolution_Width();
}

int Renderer::Get_Device_Resolution_Height()
{
    return BgfxBackend::Get_Device_Resolution_Height();
}

bool Renderer::Registry_Save_Render_Device(const char * sub_key)
{
    return false;
}

bool Renderer::Registry_Save_Render_Device(const char * sub_key, int device, int width, int height, int depth, bool windowed, int texture_depth)
{
    return false;
}

bool Renderer::Registry_Load_Render_Device(const char * sub_key, bool resize_window)
{
    return false;
}

bool Renderer::Registry_Load_Render_Device(const char * sub_key, char * device, int device_len, int & width, int & height, int & depth, int & windowed, int & texture_depth)
{
    return false;
}

bool Renderer::Is_Windowed()
{
    return BgfxBackend::Is_Windowed();
}

void Renderer::Set_Texture_Bitdepth(int bitdepth)
{
    BgfxBackend::Set_Texture_Bitdepth(bitdepth);
}

int Renderer::Get_Texture_Bitdepth()
{
    return BgfxBackend::Get_Texture_Bitdepth();
}

void Renderer::Set_Swap_Interval(int swap)
{
    BgfxBackend::Set_Swap_Interval(swap);
}

int Renderer::Get_Swap_Interval()
{
    return BgfxBackend::Get_Swap_Interval();
}

RenderDeviceStatus Renderer::Get_Device_Status()
{
    return RenderDeviceStatus_Ok;
}

bool Renderer::Has_Device()
{
    return Initialized;
}

bool Renderer::Is_Device_Lost()
{
    return false;
}

bool Renderer::Is_Device_Ready()
{
    return Initialized;
}

void Renderer::Reset_Device()
{
}

void Renderer::Set_Device_Cleanup_Hook(DX8_CleanupHook * hook)
{
}

bool Renderer::Has_Stencil()
{
    return BgfxBackend::Has_Stencil();
}

WW3DFormat Renderer::Get_Back_Buffer_Format()
{
    return BgfxBackend::Get_Back_Buffer_Format();
}

SurfaceClass * Renderer::Get_Back_Buffer(unsigned int num)
{
    return nullptr;
}

bool Renderer::Capture_Back_Buffer_Image(unsigned int num, RenderImage & image)
{
    image = RenderImage();
    return false;
}

bool Renderer::Get_Device_Identity(RenderDeviceIdentity & identity)
{
    RenderBackendDeviceIdentity bgfx_identity;
    if (!BgfxBackend::Get_Device_Identity(bgfx_identity))
    {
        return false;
    }

    identity.vendor_id = bgfx_identity.vendor_id;
    identity.device_id = bgfx_identity.device_id;
    identity.driver_version = bgfx_identity.driver_version;
    identity.max_simultaneous_textures = bgfx_identity.max_simultaneous_textures;
    identity.pixel_shader_major = bgfx_identity.pixel_shader_major;
    identity.pixel_shader_minor = bgfx_identity.pixel_shader_minor;
    return true;
}

bool Renderer::Supports_Texture_Format(WW3DFormat format)
{
    return BgfxBackend::Supports_Texture_Format(format);
}

bool Renderer::Supports_DXTC()
{
    return BgfxBackend::Supports_Compressed_Textures();
}

bool Renderer::Supports_Dot3()
{
    return BgfxBackend::Supports_Dot3();
}

bool Renderer::Supports_Point_Sprites()
{
    return BgfxBackend::Supports_Point_Sprites();
}

bool Renderer::Supports_NPatches()
{
    return BgfxBackend::Supports_NPatches();
}

bool Renderer::Supports_Bump_Envmap()
{
    return BgfxBackend::Supports_Bump_Envmap();
}

bool Renderer::Supports_Bump_Envmap_Luminance()
{
    return BgfxBackend::Supports_Bump_Envmap_Luminance();
}

bool Renderer::Supports_ZBias()
{
    return BgfxBackend::Supports_Z_Bias();
}

int Renderer::Get_Max_Textures_Per_Pass()
{
    return BgfxBackend::Get_Max_Texture_Stages();
}

bool Renderer::Supports_Texture_Filter(RenderTextureFilterCapability capability)
{
    return BgfxBackend::Supports_Texture_Filter(To_Bgfx_Texture_Filter_Capability(capability));
}

bool Renderer::Supports_Texture_Op(RenderTextureOpCapability capability)
{
    switch (capability)
    {
        case RenderTextureOpCapability_SelectArg1:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_SELECTARG1);
        case RenderTextureOpCapability_Modulate:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_MODULATE);
        case RenderTextureOpCapability_Modulate2X:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_MODULATE2X);
        case RenderTextureOpCapability_Add:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_ADD);
        case RenderTextureOpCapability_AddSigned:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_ADDSIGNED);
        case RenderTextureOpCapability_AddSigned2X:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_ADDSIGNED2X);
        case RenderTextureOpCapability_Subtract:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_SUBTRACT);
        case RenderTextureOpCapability_AddSmooth:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_ADDSMOOTH);
        case RenderTextureOpCapability_BlendTextureAlpha:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_BLENDTEXTUREALPHA);
        case RenderTextureOpCapability_BlendCurrentAlpha:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_BLENDCURRENTALPHA);
        case RenderTextureOpCapability_ModulateAlphaAddColor:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_MODULATEALPHA_ADDCOLOR);
        case RenderTextureOpCapability_BumpEnvMap:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_BUMPENVMAP);
        case RenderTextureOpCapability_BumpEnvMapLuminance:
            return BgfxBackend::Supports_Texture_Op(RB_TEXTURE_OP_BUMPENVMAPLUMINANCE);
        case RenderTextureOpCapability_Disable:
        case RenderTextureOpCapability_SelectArg2:
            return true;
        default:
            return false;
    }
}

bool Renderer::Supports_Fog()
{
    return BgfxBackend::Supports_Fog();
}

bool Renderer::Is_Legacy_Voodoo3()
{
    return BgfxBackend::Is_Legacy_Voodoo3();
}

bool Renderer::Supports_Color_Write_Mask()
{
    return BgfxBackend::Supports_Color_Write_Mask();
}

int Renderer::Get_Max_Texture_Size()
{
    return BgfxBackend::Get_Max_Texture_Size();
}

void Renderer::Set_MSAA_Mode(RenderMSAAMode mode)
{
    BgfxBackend::Set_MSAA_Mode(To_Bgfx_MSAA_Mode(mode));
}

RenderMSAAMode Renderer::Get_MSAA_Mode()
{
    return From_Bgfx_MSAA_Mode(BgfxBackend::Get_MSAA_Mode());
}

bool Renderer::Has_Shader_Pipeline()
{
    return BgfxBackend::Has_Shader_Pipeline();
}

bool Renderer::Supports_Hardware_Transform_And_Lighting()
{
    return BgfxBackend::Supports_Hardware_Transform_And_Lighting();
}

bool Renderer::Supports_Instancing()
{
    return BgfxBackend::Supports_Instancing();
}

bool Renderer::Requires_Delayed_Object_Shroud_Pass()
{
    return BgfxBackend::Requires_Delayed_Object_Shroud_Pass();
}

RenderTextureLimits Renderer::Get_Texture_Limits()
{
    const RenderBackendTextureLimits bgfx_limits = BgfxBackend::Get_Texture_Limits();
    RenderTextureLimits limits;
    limits.max_width = bgfx_limits.max_width;
    limits.max_height = bgfx_limits.max_height;
    limits.max_volume_extent = bgfx_limits.max_volume_extent;
    limits.max_aspect_ratio = bgfx_limits.max_aspect_ratio;
    return limits;
}

void Renderer::Set_Gamma(float gamma, float bright, float contrast, bool calibrate, bool uselimit)
{
    BgfxBackend::Set_Gamma(gamma, bright, contrast, uselimit);
}

void Renderer::Begin_Scene()
{
    BgfxBackend::Begin_Scene();
}

void Renderer::End_Scene(bool flip_frame)
{
    BgfxBackend::End_Scene(flip_frame);
}

void Renderer::Flip_To_Primary()
{
}

void Renderer::Begin_Device_Statistics()
{
}

void Renderer::End_Device_Statistics()
{
}

void Renderer::Clear(bool clear_color, bool clear_z_stencil, const Vector3 & color, float dest_alpha, float z, unsigned int stencil)
{
    BgfxBackend::Clear(clear_color, clear_z_stencil, color, dest_alpha, z, stencil);
}

void Renderer::Set_Viewport(const RenderViewport & viewport)
{
    BgfxBackend::Set_Viewport(To_Bgfx_Viewport(viewport));
}

void Renderer::Invalidate_Cached_Render_States()
{
    BgfxBackend::Invalidate_Cached_Render_States();
}

bool Renderer::Initialize_View_Capture(RenderViewCapture kind)
{
    return BgfxBackend::Initialize_View_Capture(To_Bgfx_View_Capture(kind));
}

void Renderer::Release_View_Capture(RenderViewCapture kind)
{
    BgfxBackend::Release_View_Capture(To_Bgfx_View_Capture(kind));
}

bool Renderer::Supports_View_Capture(RenderViewCapture kind)
{
    return BgfxBackend::Supports_View_Capture(To_Bgfx_View_Capture(kind));
}

bool Renderer::Begin_View_Capture(RenderViewCapture kind)
{
    return BgfxBackend::Begin_View_Capture(To_Bgfx_View_Capture(kind));
}

bool Renderer::End_View_Capture(RenderViewCapture kind)
{
    return BgfxBackend::End_View_Capture(To_Bgfx_View_Capture(kind));
}

bool Renderer::Is_View_Capture_Active(RenderViewCapture kind)
{
    return BgfxBackend::Is_View_Capture_Active(To_Bgfx_View_Capture(kind));
}

bool Renderer::Has_View_Capture(RenderViewCapture kind)
{
    return BgfxBackend::Has_View_Capture(To_Bgfx_View_Capture(kind));
}

bool Renderer::Bind_View_Capture_Texture(RenderViewCapture kind, unsigned int stage)
{
    return BgfxBackend::Bind_View_Capture_Texture(To_Bgfx_View_Capture(kind), stage);
}

bool Renderer::Draw_View_Capture_Quad(RenderViewCapture kind, const RenderScreenVertex * vertices, unsigned int vertex_count, bool use_second_uv)
{
    return BgfxBackend::Draw_View_Capture_Quad(To_Bgfx_View_Capture(kind), To_Bgfx_Screen_Vertices(vertices), vertex_count, use_second_uv);
}

bool Renderer::Draw_Screen_Quad(const RenderScreenVertex * vertices, unsigned int vertex_count, bool use_second_uv)
{
    return BgfxBackend::Draw_Screen_Quad(To_Bgfx_Screen_Vertices(vertices), vertex_count, use_second_uv);
}

void Renderer::Draw_Screen_Multiply_Quad(unsigned color, int x, int y, int width, int height)
{
    BgfxBackend::Draw_Screen_Multiply_Quad(color, x, y, width, height);
}

bool Renderer::Capture_Back_Buffer_RGBA(unsigned int display_width, unsigned int display_height, unsigned int image_size,
                                        unsigned char * output_pixels, unsigned int output_capacity,
                                        unsigned int * output_width, unsigned int * output_height)
{
    return BgfxBackend::Capture_Back_Buffer_RGBA(display_width, display_height, image_size, output_pixels, output_capacity,
                                                 output_width, output_height);
}

bool Renderer::Request_Native_Screen_Shot(const char * path)
{
    return BgfxBackend::Request_Native_Screen_Shot(path);
}

bool Renderer::Request_Screen_Shot_Pixels(ScreenShotPixelsCallback callback, void * context)
{
    return BgfxBackend::Request_Screen_Shot_Pixels(callback, context);
}

void Renderer::Begin_Effect_Overlay()
{
    BgfxBackend::Begin_Effect_Overlay();
}

void Renderer::End_Effect_Overlay()
{
    BgfxBackend::End_Effect_Overlay();
}

bool Renderer::Begin_Smudge_Distortion(float tactical_width_fraction, float tactical_height_fraction)
{
    return BgfxBackend::Begin_Smudge_Distortion(tactical_width_fraction, tactical_height_fraction);
}

void Renderer::End_Smudge_Distortion()
{
    BgfxBackend::End_Smudge_Distortion();
}

void Renderer::Begin_Water_Overlay()
{
    BgfxBackend::Begin_Water_Overlay();
}

void Renderer::End_Water_Overlay()
{
    BgfxBackend::End_Water_Overlay();
}

void Renderer::Set_Grayscale_Mode(bool enable)
{
    BgfxBackend::Set_Grayscale_Mode(enable);
}

void Renderer::Set_Render_Target_With_Z(TextureClass * texture, ZTextureClass * ztexture)
{
    BgfxBackend::Set_Render_Target_With_Z(texture, ztexture);
}

void Renderer::Set_Default_Render_Target()
{
    BgfxBackend::Set_Render_Target_With_Z(nullptr, nullptr);
}

bool Renderer::Is_Render_To_Texture()
{
    return false;
}

TextureClass * Renderer::Create_Render_Target(int width, int height, WW3DFormat format)
{
    return nullptr;
}

void Renderer::Copy_Render_Target_To_Texture(TextureClass * dst_texture, TextureClass * src_render_target)
{
    BgfxBackend::Copy_Render_Target_To_Texture(dst_texture, src_render_target);
}

void Renderer::Invalidate_Cached_Texture(TextureBaseClass * texture)
{
    BgfxBackend::Invalidate_Cached_Texture(texture);
}

void Renderer::Release_Cached_Texture(TextureBaseClass * texture)
{
    BgfxBackend::Release_Cached_Texture(texture);
}

RenderResource Renderer::Create_Texture(const TextureDesc & desc)
{
    return BgfxBackend::Create_Texture(desc);
}

RenderResource Renderer::Register_Texture_Resource(TextureBaseClass * texture)
{
    return BgfxBackend::Register_Texture_Resource(texture);
}

RenderResource Renderer::Register_Vertex_Buffer_Resource(VertexBufferClass * vb)
{
    return BgfxBackend::Register_Vertex_Buffer_Resource(vb);
}

RenderResource Renderer::Register_Index_Buffer_Resource(IndexBufferClass * ib)
{
    return BgfxBackend::Register_Index_Buffer_Resource(ib);
}

void Renderer::Destroy_Resource(RenderResource resource)
{
    BgfxBackend::Destroy_Resource(resource);
}

bool Renderer::Requires_Legacy_Buffer_Resources()
{
    return BgfxBackend::Requires_Legacy_Buffer_Resources();
}

void Renderer::Set_Shader(const ShaderClass & shader)
{
    BgfxBackend::Set_Shader(shader);
}

void Renderer::Set_Material(const VertexMaterialClass * material)
{
    BgfxBackend::Set_Material(material);
}

void Renderer::Apply_Material_State(const RenderMaterialState & material)
{
    BgfxBackend::Apply_Material_State(To_Bgfx_Material_State(material));
}

void Renderer::Set_Material_Color_Source(RenderMaterialColorSource ambient_source, RenderMaterialColorSource diffuse_source, RenderMaterialColorSource emissive_source)
{
    BgfxBackend::Set_Material_Color_Source(To_Bgfx_Material_Color_Source(ambient_source),
                                           To_Bgfx_Material_Color_Source(diffuse_source),
                                           To_Bgfx_Material_Color_Source(emissive_source));
}

void Renderer::Set_Texture(unsigned stage, TextureBaseClass * texture)
{
    BgfxBackend::Set_Texture(stage, texture);
}

void Renderer::Bind_Texture_Immediate(unsigned int stage, TextureBaseClass * texture)
{
    BgfxBackend::Bind_Texture_Immediate(stage, texture);
}

void Renderer::Bind_Texture_Raw(unsigned int stage, TextureBaseClass * texture)
{
    BgfxBackend::Bind_Texture_Immediate(stage, texture);
}

void Renderer::Apply_Render_State_Changes()
{
}

void Renderer::Apply_Sorted_Batch_State(const RenderSortedBatchState & state)
{
    BgfxBackend::Apply_Sorted_Batch_State(To_Bgfx_Sorted_Batch_State(state));
}

void Renderer::Capture_Legacy_Render_State_For_Sorted_Draw(RenderStateStruct & state)
{
    BgfxBackend::Capture_Legacy_Render_State_For_Sorted_Draw(state);
}

void Renderer::Restore_Legacy_Render_State_For_Sorted_Draw(const RenderStateStruct & state)
{
    BgfxBackend::Restore_Legacy_Render_State_For_Sorted_Draw(state);
}

void Renderer::Release_Legacy_Render_State_For_Sorted_Draw()
{
    BgfxBackend::Release_Legacy_Render_State_For_Sorted_Draw();
}

void Renderer::Set_Sorted_Texture_Array_Page(int page)
{
    BgfxBackend::Set_Sorted_Texture_Array_Page(page);
}

bool Renderer::Submit_Sorted_Packet(const RenderSortedBatchState & packet, unsigned int start_index, unsigned int polygon_count,
                                    unsigned int vertex_count, int array_page)
{
    return BgfxBackend::Submit_Sorted_Packet(To_Bgfx_Sorted_Batch_State(packet), start_index, polygon_count, vertex_count, array_page);
}

void Renderer::Submit_Sorted_Draw(const DynamicVBAccessClass & dyn_vb, const DynamicIBAccessClass & dyn_ib,
                                  unsigned int polygon_count, unsigned int vertex_count)
{
    BgfxBackend::Submit_Sorted_Draw(dyn_vb, dyn_ib, static_cast<unsigned short>(polygon_count), static_cast<unsigned short>(vertex_count));
}

void Renderer::Begin_Sorted_Batch_Pass()
{
    BgfxBackend::Begin_Sorted_Batch_Pass();
}

void Renderer::End_Sorted_Batch_Pass()
{
    BgfxBackend::End_Sorted_Batch_Pass();
}

void Renderer::Set_Mesh_Render_Active(bool active)
{
    BgfxBackend::Set_Mesh_Render_Active(active);
}

void Renderer::Set_Point_Group_Render_Active(bool active)
{
    BgfxBackend::Set_Point_Group_Render_Active(active);
}

void Renderer::Set_Streak_Render_Active(bool active)
{
    BgfxBackend::Set_Streak_Render_Active(active);
}

void Renderer::Set_Depth_Test_Enable(bool enable)
{
    BgfxBackend::Set_Depth_Test_Enable(enable);
}

void Renderer::Set_Depth_Write_Enable(bool enable)
{
    BgfxBackend::Set_Depth_Write_Enable(enable);
}

void Renderer::Set_Depth_Compare(RenderCompare compare)
{
    BgfxBackend::Set_Depth_Func(To_Bgfx_Compare(compare));
}

void Renderer::Set_Z_Bias(int bias)
{
    BgfxBackend::Set_Z_Bias(bias);
}

void Renderer::Set_Stencil_Enable(bool enable)
{
    BgfxBackend::Set_Stencil_Enable(enable);
}

void Renderer::Set_Stencil_Compare(RenderCompare compare)
{
    BgfxBackend::Set_Stencil_Func(To_Bgfx_Compare(compare));
}

void Renderer::Set_Stencil_Ref(unsigned ref)
{
    BgfxBackend::Set_Stencil_Ref(ref);
}

void Renderer::Set_Stencil_Mask(unsigned mask)
{
    BgfxBackend::Set_Stencil_Mask(mask);
}

void Renderer::Set_Stencil_Write_Mask(unsigned mask)
{
    BgfxBackend::Set_Stencil_Write_Mask(mask);
}

void Renderer::Set_Stencil_Fail_Op(RenderStencilOp op)
{
    BgfxBackend::Set_Stencil_Fail_Op(To_Bgfx_Stencil_Op(op));
}

void Renderer::Set_Stencil_ZFail_Op(RenderStencilOp op)
{
    BgfxBackend::Set_Stencil_ZFail_Op(To_Bgfx_Stencil_Op(op));
}

void Renderer::Set_Stencil_Pass_Op(RenderStencilOp op)
{
    BgfxBackend::Set_Stencil_Pass_Op(To_Bgfx_Stencil_Op(op));
}

void Renderer::Set_Alpha_Test_Enable(bool enable)
{
    BgfxBackend::Set_Alpha_Test_Enable(enable);
}

void Renderer::Set_Alpha_Test_Compare(RenderCompare compare)
{
    BgfxBackend::Set_Alpha_Test_Function(To_Bgfx_Compare(compare));
}

void Renderer::Set_Alpha_Test_Reference(unsigned ref)
{
    BgfxBackend::Set_Alpha_Test_Reference(ref);
}

void Renderer::Set_Fill_Mode(RenderFillMode mode)
{
    BgfxBackend::Set_Fill_Mode(To_Bgfx_Fill_Mode(mode));
}

void Renderer::Set_Shade_Mode(RenderShade mode)
{
    BgfxBackend::Set_Shade_Mode(To_Bgfx_Shade_Mode(mode));
}

void Renderer::Set_Cull_Mode(RenderCull mode)
{
    BgfxBackend::Set_Cull_Mode(To_Bgfx_Cull_Mode(mode));
}

RenderCull Renderer::Get_Cull_Mode()
{
    switch (BgfxBackend::Get_Cull_Mode())
    {
        case RB_CULL_NONE:
            return RenderCull_None;
        case RB_CULL_CCW:
            return RenderCull_CCW;
        case RB_CULL_CW:
        default:
            return RenderCull_CW;
    }
}

void Renderer::Set_Color_Write_Mask(RenderColorWriteMask mask)
{
    BgfxBackend::Set_Color_Write_Mask(mask);
}

RenderColorWriteMask Renderer::Get_Color_Write_Mask()
{
    return BgfxBackend::Get_Color_Write_Mask();
}

void Renderer::Set_Alpha_Blend_Enable(bool enable)
{
    BgfxBackend::Set_Alpha_Blend_Enable(enable);
}

void Renderer::Set_Blend_Factors(RenderBlend src, RenderBlend dest)
{
    BgfxBackend::Set_Blend_Factors(To_Bgfx_Blend(src), To_Bgfx_Blend(dest));
}

void Renderer::Set_Blend_Op(RenderBlendOp op)
{
    BgfxBackend::Set_Blend_Op(To_Bgfx_Blend_Op(op));
}

void Renderer::Set_Normalize_Normals(bool enable)
{
    BgfxBackend::Set_Normalize_Normals(enable);
}

void Renderer::Set_Lighting_Enable(bool enable)
{
    BgfxBackend::Set_Lighting_Enable(enable);
}

void Renderer::Set_Specular_Enable(bool enable)
{
    BgfxBackend::Set_Specular_Enable(enable);
}

void Renderer::Set_Patch_Segments(float level)
{
    BgfxBackend::Set_Patch_Segments(level);
}

void Renderer::Set_Texture_Factor(unsigned argb)
{
    BgfxBackend::Set_Texture_Factor(argb);
}

void Renderer::Show_Hardware_Cursor(bool show)
{
}

void Renderer::Set_Hardware_Cursor_Image(int hotspot_x, int hotspot_y, SurfaceClass * surface)
{
}

void Renderer::Set_Hardware_Cursor_Position(int x, int y)
{
}

void Renderer::Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream)
{
    BgfxBackend::Set_Vertex_Buffer(vb, stream);
}

void Renderer::Set_Vertex_Buffer(const DynamicVBAccessClass & vba)
{
    BgfxBackend::Set_Vertex_Buffer(vba);
}

void Renderer::Set_Index_Buffer(const IndexBufferClass * ib, unsigned int index_base_offset)
{
    BgfxBackend::Set_Index_Buffer(ib, static_cast<unsigned short>(index_base_offset));
}

void Renderer::Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned int index_base_offset)
{
    BgfxBackend::Set_Index_Buffer(iba, static_cast<unsigned short>(index_base_offset));
}

void Renderer::Set_Index_Buffer_Index_Offset(unsigned offset)
{
    BgfxBackend::Set_Index_Buffer_Index_Offset(offset);
}

void Renderer::Upload_Vertex_Buffer_Data(const VertexBufferClass * vb, const void * data, unsigned int size_bytes)
{
    BgfxBackend::Upload_Vertex_Buffer_Data(vb, data, size_bytes);
}

void Renderer::Upload_Index_Buffer_Data(const IndexBufferClass * ib, const void * data, unsigned int size_bytes)
{
    BgfxBackend::Upload_Index_Buffer_Data(ib, data, size_bytes);
}

void Renderer::Upload_Vertex_Buffer_Sub_Range(const VertexBufferClass * vb, const void * data, unsigned int start_vertex, unsigned int size_bytes)
{
    BgfxBackend::Upload_Vertex_Buffer_Sub_Range(vb, data, start_vertex, size_bytes);
}

void Renderer::Upload_Index_Buffer_Sub_Range(const IndexBufferClass * ib, const void * data, unsigned int start_index, unsigned int size_bytes)
{
    BgfxBackend::Upload_Index_Buffer_Sub_Range(ib, data, start_index, size_bytes);
}

void Renderer::Capture_Dynamic_Vertex_Data(const DynamicVBAccessClass * vba, const void * data, unsigned int size_bytes)
{
    BgfxBackend::Capture_Dynamic_Vertex_Data(vba, data, size_bytes);
}

void Renderer::Capture_Dynamic_Index_Data(const DynamicIBAccessClass * iba, const void * data, unsigned int size_bytes)
{
    BgfxBackend::Capture_Dynamic_Index_Data(iba, data, size_bytes);
}

void * Renderer::Begin_Dynamic_Vertex_Write(const DynamicVBAccessClass * vba, unsigned int size_bytes)
{
    return BgfxBackend::Begin_Dynamic_Vertex_Write(vba, size_bytes);
}

void Renderer::End_Dynamic_Vertex_Write(const DynamicVBAccessClass * vba, const void * data, unsigned int size_bytes)
{
    BgfxBackend::End_Dynamic_Vertex_Write(vba, data, size_bytes);
}

void * Renderer::Begin_Dynamic_Index_Write(const DynamicIBAccessClass * iba, unsigned int size_bytes)
{
    return BgfxBackend::Begin_Dynamic_Index_Write(iba, size_bytes);
}

void Renderer::End_Dynamic_Index_Write(const DynamicIBAccessClass * iba, const void * data, unsigned int size_bytes)
{
    BgfxBackend::End_Dynamic_Index_Write(iba, data, size_bytes);
}

void Renderer::Draw_Triangles(unsigned int buffer_type, unsigned int start_index, unsigned int polygon_count,
                              unsigned int min_vertex_index, unsigned int vertex_count)
{
    BgfxBackend::Draw_Triangles(buffer_type, static_cast<unsigned short>(start_index), static_cast<unsigned short>(polygon_count),
                                static_cast<unsigned short>(min_vertex_index), static_cast<unsigned short>(vertex_count));
}

void Renderer::Draw_Triangles(unsigned int start_index, unsigned int polygon_count,
                              unsigned int min_vertex_index, unsigned int vertex_count)
{
    BgfxBackend::Draw_Triangles(static_cast<unsigned short>(start_index), static_cast<unsigned short>(polygon_count),
                                static_cast<unsigned short>(min_vertex_index), static_cast<unsigned short>(vertex_count));
}

void Renderer::Draw_Strip(unsigned int start_index, unsigned int polygon_count,
                          unsigned int min_vertex_index, unsigned int vertex_count)
{
    BgfxBackend::Draw_Strip(static_cast<unsigned short>(start_index), static_cast<unsigned short>(polygon_count),
                            static_cast<unsigned short>(min_vertex_index), static_cast<unsigned short>(vertex_count));
}

bool Renderer::Is_Triangle_Draw_Enabled()
{
    return BgfxBackend::Is_Triangle_Draw_Enabled();
}

void Renderer::Set_Triangle_Draw_Enabled(bool enable)
{
    BgfxBackend::Set_Triangle_Draw_Enabled(enable);
}

bool Renderer::Submit_Rigid_Packet(int index_base_offset, unsigned int start_index, unsigned int primitive_count,
                                   unsigned int min_vertex_index, unsigned int vertex_count, bool triangle_strip)
{
    return BgfxBackend::Submit_Rigid_Packet(index_base_offset, start_index, primitive_count, min_vertex_index, vertex_count, triangle_strip);
}

bool Renderer::Begin_Instanced_Batch(unsigned int max_instances)
{
    return BgfxBackend::Begin_Instanced_Batch(max_instances);
}

void Renderer::Add_Instance(const Matrix3D & world)
{
    BgfxBackend::Add_Instance(reinterpret_cast<const float *>(&world));
}

void Renderer::Submit_Instanced_Batch(unsigned int start_index, unsigned int polygon_count,
                                      unsigned int min_vertex_index, unsigned int vertex_count)
{
    BgfxBackend::Submit_Instanced_Batch(start_index, polygon_count, min_vertex_index, vertex_count);
}

void Renderer::Draw_Terrain(const RenderTerrainDraw & terrain, VertexBufferClass * const * vertex_buffers, unsigned int vertex_buffer_count,
                            unsigned int polygon_count, unsigned int vertex_count)
{
    RenderBackendTerrainDraw bgfx_terrain;
    bgfx_terrain.atlas_texture = terrain.atlas_texture;
    bgfx_terrain.maps = To_Bgfx_Ground_Maps(terrain.maps);
    bgfx_terrain.filtering = To_Bgfx_Terrain_Filtering(terrain.filtering);
    BgfxBackend::Draw_Terrain(bgfx_terrain, vertex_buffers, vertex_buffer_count,
                              static_cast<unsigned short>(polygon_count), static_cast<unsigned short>(vertex_count));
}

void Renderer::Draw_Road(const RenderRoadDraw & road, unsigned int start_index, unsigned int polygon_count,
                         unsigned int min_vertex_index, unsigned int vertex_count)
{
    RenderBackendRoadDraw bgfx_road;
    bgfx_road.maps = To_Bgfx_Ground_Maps(road.maps);
    bgfx_road.trilinear_filtering = road.trilinear_filtering;
    BgfxBackend::Draw_Road(bgfx_road, static_cast<unsigned short>(start_index), static_cast<unsigned short>(polygon_count),
                           static_cast<unsigned short>(min_vertex_index), static_cast<unsigned short>(vertex_count));
}

void Renderer::Create_Effect_Resources(bool allow_pixel_shaders)
{
    BgfxBackend::Create_Effect_Resources(allow_pixel_shaders);
}

void Renderer::Release_Effect_Resources()
{
    BgfxBackend::Release_Effect_Resources();
}

static RenderBackendWaterSurface To_Bgfx_Water_Surface(RenderWaterSurface surface)
{
    switch (surface)
    {
        case RenderWaterSurface_River:
            return RB_WATER_RIVER;
        case RenderWaterSurface_Grid:
            return RB_WATER_GRID;
        case RenderWaterSurface_Standing:
        default:
            return RB_WATER_STANDING;
    }
}

void Renderer::Draw_Water(const RenderWaterDraw & water, unsigned int start_index, unsigned int polygon_count,
                          unsigned int min_vertex_index, unsigned int vertex_count)
{
    RenderBackendWaterDraw bgfx_water;
    bgfx_water.surface = To_Bgfx_Water_Surface(water.surface);
    bgfx_water.water_texture = water.water_texture;
    bgfx_water.sparkle_texture = water.sparkle_texture;
    bgfx_water.noise_texture = water.noise_texture;
    bgfx_water.noise_projection = To_Bgfx_World_Projection(water.noise_projection);
    bgfx_water.edge_texture = water.edge_texture;
    bgfx_water.shroud.texture = water.shroud.texture;
    bgfx_water.shroud.projection = To_Bgfx_World_Projection(water.shroud.projection);
    bgfx_water.additive = water.additive;
    bgfx_water.soft_edge = water.soft_edge;
    BgfxBackend::Draw_Water(bgfx_water, static_cast<unsigned short>(start_index), static_cast<unsigned short>(polygon_count),
                            static_cast<unsigned short>(min_vertex_index), static_cast<unsigned short>(vertex_count));
}

void Renderer::Set_Projected_Decal_Mode(RenderProjectedDecal mode)
{
    BgfxBackend::Set_Projected_Decal_Mode(To_Bgfx_Projected_Decal(mode));
}

void Renderer::Set_Shadow_Volume_Shader_Active(bool active)
{
    BgfxBackend::Set_Shadow_Volume_Shader_Active(active);
}

void Renderer::Apply_Stencil_Shadow_Darken(unsigned shadow_color, unsigned stencil_read_mask, unsigned stencil_ref,
                                           int x, int y, int width, int height)
{
    BgfxBackend::Apply_Stencil_Shadow_Darken(shadow_color, stencil_read_mask, stencil_ref, x, y, width, height);
}

bool Renderer::Needs_Closed_Shadow_Volumes()
{
    return BgfxBackend::Needs_Closed_Shadow_Volumes();
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix4x4 & m)
{
    BgfxBackend::Set_Transform(To_Bgfx_Transform(transform), m);
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix3D & m)
{
    BgfxBackend::Set_Transform(To_Bgfx_Transform(transform), m);
}

void Renderer::Get_Transform(RenderTransform transform, Matrix4x4 & m)
{
    BgfxBackend::Get_Transform(To_Bgfx_Transform(transform), m);
}

void Renderer::Set_Texture_Transform(unsigned stage, const Matrix4x4 & m)
{
    BgfxBackend::Set_Texture_Transform(stage, m);
}

void Renderer::Set_Texture_Coord_Source(unsigned stage, RenderTexcoordSource source, unsigned uv_array_index)
{
    BgfxBackend::Set_Texture_Coord_Source(stage, To_Bgfx_Texcoord_Source(source), uv_array_index);
}

void Renderer::Set_Texture_Transform_Count(unsigned stage, unsigned coord_count)
{
    BgfxBackend::Set_Texture_Transform_Mode(stage, coord_count, false);
}

void Renderer::Set_Projected_Texture_Transform_Count(unsigned stage, unsigned coord_count)
{
    BgfxBackend::Set_Texture_Transform_Mode(stage, coord_count, true);
}

void Renderer::Set_Texture_Bump_Env_Matrix(unsigned stage, float m00, float m01, float m10, float m11)
{
    BgfxBackend::Set_Texture_Bump_Env_Matrix(stage, m00, m01, m10, m11);
}

void Renderer::Set_Texture_Color_Operation(unsigned stage, RenderTextureOp op)
{
    BgfxBackend::Set_Texture_Color_Operation(stage, To_Bgfx_Texture_Op(op));
}

void Renderer::Set_Texture_Alpha_Operation(unsigned stage, RenderTextureOp op)
{
    BgfxBackend::Set_Texture_Alpha_Operation(stage, To_Bgfx_Texture_Op(op));
}

void Renderer::Set_Texture_Color_Argument(unsigned stage, unsigned argument_index, RenderTextureArg arg)
{
    BgfxBackend::Set_Texture_Color_Argument(stage, argument_index, To_Bgfx_Texture_Arg(arg));
}

void Renderer::Set_Texture_Alpha_Argument(unsigned stage, unsigned argument_index, RenderTextureArg arg)
{
    BgfxBackend::Set_Texture_Alpha_Argument(stage, argument_index, To_Bgfx_Texture_Arg(arg));
}

void Renderer::Set_Texture_Address_U(unsigned stage, RenderTextureAddress u)
{
    BgfxBackend::Set_Texture_Stage_State(stage, TSS::ADDRESSU, To_Legacy_Texture_Address(u));
}

void Renderer::Set_Texture_Address_V(unsigned stage, RenderTextureAddress v)
{
    BgfxBackend::Set_Texture_Stage_State(stage, TSS::ADDRESSV, To_Legacy_Texture_Address(v));
}

void Renderer::Set_Texture_Address_Mode(unsigned stage, RenderTextureAddress u, RenderTextureAddress v)
{
    BgfxBackend::Set_Texture_Stage_State(stage, TSS::ADDRESSU, To_Legacy_Texture_Address(u));
    BgfxBackend::Set_Texture_Stage_State(stage, TSS::ADDRESSV, To_Legacy_Texture_Address(v));
}

void Renderer::Set_Texture_Address_Mode(unsigned stage, RenderTextureAddress u, RenderTextureAddress v, RenderTextureAddress w)
{
    BgfxBackend::Set_Texture_Address_Mode(stage, To_Bgfx_Texture_Address(u), To_Bgfx_Texture_Address(v), To_Bgfx_Texture_Address(w));
}

void Renderer::Set_Texture_Border_Color(unsigned stage, unsigned argb)
{
    BgfxBackend::Set_Texture_Stage_State(stage, static_cast<unsigned>(D3DTSS_BORDERCOLOR), argb);
}

void Renderer::Set_Texture_Sample_Filter(unsigned stage, RenderTextureFilter min_filter, RenderTextureFilter mag_filter, RenderTextureFilter mip_filter)
{
    BgfxBackend::Set_Texture_Sample_Filter(stage, To_Bgfx_Texture_Filter(min_filter), To_Bgfx_Texture_Filter(mag_filter),
                                           To_Bgfx_Texture_Filter(mip_filter));
}

void Renderer::Set_Texture_Min_Mag_Filter(unsigned stage, RenderTextureFilter min_filter, RenderTextureFilter mag_filter)
{
    BgfxBackend::Set_Texture_Min_Mag_Filter(stage, To_Bgfx_Texture_Filter(min_filter), To_Bgfx_Texture_Filter(mag_filter));
}

void Renderer::Set_Texture_Mip_Filter(unsigned stage, RenderTextureFilter mip_filter)
{
    BgfxBackend::Set_Texture_Mip_Filter(stage, To_Bgfx_Texture_Filter(mip_filter));
}

void Renderer::Set_Texture_Max_Anisotropy(unsigned stage, unsigned max_anisotropy)
{
    BgfxBackend::Set_Texture_Max_Anisotropy(stage, max_anisotropy);
}

void Renderer::Set_Texture_Clamp_Mode(unsigned stage, bool clamp_u, bool clamp_v)
{
    BgfxBackend::Set_Texture_Clamp_Mode(stage, clamp_u, clamp_v);
}

void Renderer::Clear_Texture_Transform(unsigned stage)
{
    BgfxBackend::Clear_Texture_Transform(stage);
}

void Renderer::Set_World_Texture_Projection(unsigned stage, const RenderWorldProjection & projection)
{
    BgfxBackend::Set_World_Texture_Projection(stage, To_Bgfx_World_Projection(projection));
}

void Renderer::Clear_Texture_Projection(unsigned stage)
{
    BgfxBackend::Clear_Texture_Projection(stage);
}

void Renderer::Set_World_Identity()
{
    BgfxBackend::Set_World_Identity();
}

void Renderer::Set_View_Identity()
{
    BgfxBackend::Set_View_Identity();
}

void Renderer::Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float znear, float zfar)
{
    BgfxBackend::Set_Projection_Transform_With_Z_Bias(matrix, znear, zfar);
}

void Renderer::Set_Ambient(const Vector3 & color)
{
    BgfxBackend::Set_Ambient(color);
}

void Renderer::Set_Light_Environment(LightEnvironmentClass * light_env)
{
    BgfxBackend::Set_Light_Environment(light_env);
}

void Renderer::Set_Light(unsigned index, const LightClass & light)
{
    BgfxBackend::Set_Light(index, light);
}

void Renderer::Clear_Light(unsigned index)
{
    BgfxBackend::Clear_Light(index);
}

void Renderer::Set_Fog(bool enable, const Vector3 & color, float start, float end)
{
    BgfxBackend::Set_Fog(enable, color, start, end);
}

void Renderer::Set_Point_Sprite_Enable(bool enable)
{
    BgfxBackend::Set_Point_Sprite_Enable(enable);
}

void Renderer::Set_Point_Scale_Enable(bool enable)
{
    BgfxBackend::Set_Point_Scale_Enable(enable);
}

void Renderer::Set_Point_Size(float size, float min_size, float max_size)
{
    BgfxBackend::Set_Point_Size(size, min_size, max_size);
}

void Renderer::Set_Point_Scale(float a, float b, float c)
{
    BgfxBackend::Set_Point_Scale(a, b, c);
}

void Renderer::Set_Fog_Enable(bool enable)
{
    BgfxBackend::Set_Fog_Enable(enable);
}

bool Renderer::Get_Fog_Enable()
{
    return false;
}

void Renderer::Set_Fog_Color(unsigned argb)
{
    BgfxBackend::Set_Fog_Color(argb);
}

unsigned Renderer::Get_Fog_Color()
{
    return BgfxBackend::Get_Fog_Color();
}

void Renderer::Override_Terrain_Blend(bool enable)
{
    BgfxBackend::Override_Terrain_Blend(enable);
}

void Renderer::Override_Alpha_Blend_Enable(bool enable)
{
    BgfxBackend::Override_Alpha_Blend_Enable(enable);
}

void Renderer::Override_Blend(RenderBlend src, RenderBlend dest)
{
    BgfxBackend::Override_Blend(To_Bgfx_Blend(src), To_Bgfx_Blend(dest));
}

void Renderer::Override_Alpha_Test(bool enable, unsigned ref, RenderCompare compare)
{
    BgfxBackend::Override_Alpha_Test(enable, ref, To_Bgfx_Compare(compare));
}

void Renderer::Override_Texcoord_Index(unsigned stage, unsigned uv_index)
{
    BgfxBackend::Override_Texcoord_Index(stage, uv_index);
}

void Renderer::Set_Shroud_Texture_Pass_Active(bool active, unsigned stage)
{
    BgfxBackend::Set_Shroud_Texture_Pass_Active(active, stage);
}

void Renderer::Set_Shroud_Texture_Params(float offset_x, float offset_y, float scale_x, float scale_y)
{
    BgfxBackend::Set_Shroud_Texture_Params(offset_x, offset_y, scale_x, scale_y);
}

void Renderer::Set_Object_Shroud_Texture_Pass_Active(bool active)
{
    BgfxBackend::Set_Object_Shroud_Texture_Pass_Active(active);
}

void Renderer::Set_Object_Shroud_Alpha_Mask_Texture(TextureBaseClass * texture)
{
    BgfxBackend::Set_Object_Shroud_Alpha_Mask_Texture(texture);
}

void Renderer::Capture_Shroud_Texture(TextureClass * dst_texture, const void * pixel_data, unsigned dst_width, unsigned dst_height,
                                      unsigned src_width, unsigned src_height, unsigned src_x, unsigned src_y,
                                      unsigned dst_x, unsigned dst_y, unsigned pitch, WW3DFormat format, unsigned border_pixel)
{
    BgfxBackend::Capture_Shroud_Texture(dst_texture, pixel_data, dst_width, dst_height, src_width, src_height, src_x, src_y,
                                        dst_x, dst_y, pitch, format, border_pixel);
}

void Renderer::Set_Cloud_Shadow_Params(bool enable, float scroll_x, float scroll_y, float stretch, TextureClass * cloud_texture)
{
    BgfxBackend::Set_Cloud_Shadow_Params(enable, scroll_x, scroll_y, stretch, cloud_texture);
}

void Renderer::Set_Tree_Vertex_Shader_Active(bool active)
{
    BgfxBackend::Set_Tree_Vertex_Shader_Active(active);
}

void Renderer::Set_Tree_Shader_Constants(const float sway_table[11][4], const float shroud_offset[4], const float shroud_scale[4])
{
    BgfxBackend::Set_Tree_Shader_Constants(sway_table, shroud_offset, shroud_scale);
}

bool Renderer::Create_Vertex_Shader(const unsigned int * declaration, const unsigned int * shader, unsigned int usage, DWORD * handle)
{
    return BgfxBackend::Create_Vertex_Shader(declaration, shader, usage, handle);
}

bool Renderer::Create_Pixel_Shader(const unsigned int * shader, DWORD * handle)
{
    return BgfxBackend::Create_Pixel_Shader(shader, handle);
}

bool Renderer::Load_Legacy_Shader(const char * path, const unsigned int * declaration, unsigned int usage, RenderShaderKind kind, DWORD * handle)
{
    return BgfxBackend::Load_Legacy_Shader(path, declaration, usage, To_Bgfx_Shader_Kind(kind), handle);
}

void Renderer::Delete_Vertex_Shader(DWORD vertex_shader)
{
    BgfxBackend::Delete_Vertex_Shader(vertex_shader);
}

void Renderer::Delete_Pixel_Shader(DWORD pixel_shader)
{
    BgfxBackend::Delete_Pixel_Shader(pixel_shader);
}

void Renderer::Set_Vertex_Shader(DWORD vertex_shader)
{
    BgfxBackend::Set_Vertex_Shader(vertex_shader);
}

void Renderer::Set_Pixel_Shader(DWORD pixel_shader)
{
    BgfxBackend::Set_Pixel_Shader(pixel_shader);
}

void Renderer::Set_Pixel_Shader_Raw(DWORD pixel_shader)
{
    BgfxBackend::Set_Pixel_Shader(pixel_shader);
}

void Renderer::Set_Vertex_Shader_Constant(int reg, const void * data, int count)
{
}

void Renderer::Set_Pixel_Shader_Constant(int reg, const void * data, int count)
{
}
