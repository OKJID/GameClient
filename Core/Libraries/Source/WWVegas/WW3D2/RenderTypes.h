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

#pragma once

#include <cstdint>
#include <vector>

#include "ww3dformat.h"

// -----------------------------------------------------------------------------
// Forward declarations
// -----------------------------------------------------------------------------

class ShaderClass;
class VertexMaterialClass;
class TextureBaseClass;
class TextureClass;
class ZTextureClass;
class SurfaceClass;
class VertexBufferClass;
class IndexBufferClass;
class DynamicVBAccessClass;
class DynamicIBAccessClass;
class LightClass;
class LightEnvironmentClass;
class Matrix4x4;
class Matrix3D;
class Vector3;
class DX8_CleanupHook;
class RenderDeviceDescClass;
struct RenderStateStruct;

// -----------------------------------------------------------------------------
// POD types used by the renderer
// -----------------------------------------------------------------------------

// A single light captured for a sorted batch. Direction follows the legacy
// convention: from the light toward the surface.
struct RenderLight
{
    unsigned int type;
    float position[3];
    float direction[3];
    float diffuse[4];
    float ambient[4];
    float specular[4];
    float range;
    float falloff;
    float attenuation[3];
    float theta;
    float phi;
};

struct RenderImage
{
    unsigned Width = 0;
    unsigned Height = 0;
    WW3DFormat Format = WW3D_FORMAT_UNKNOWN;
    unsigned Pitch = 0;
    std::vector<std::uint8_t> Bytes;

    bool Is_Valid() const
    {
        return Width != 0 && Height != 0 && Pitch != 0 && !Bytes.empty();
    }
};

static const unsigned MAX_TEXTURE_STAGES = 8;
static const unsigned RB_MAX_LIGHTS = 4;

enum RenderTextureFilterCapability
{
    RenderTextureFilterCapability_MinLinear,
    RenderTextureFilterCapability_MagLinear,
    RenderTextureFilterCapability_MipLinear,
    RenderTextureFilterCapability_MinAnisotropic,
    RenderTextureFilterCapability_MagAnisotropic
};

enum RenderTextureAddress
{
    RenderTextureAddress_Wrap,
    RenderTextureAddress_Clamp,
    RenderTextureAddress_Border
};

enum RenderTextureFilter
{
    RenderTextureFilter_None,
    RenderTextureFilter_Point,
    RenderTextureFilter_Linear,
    RenderTextureFilter_Anisotropic
};

enum RenderTextureOpCapability
{
    RenderTextureOpCapability_Disable,
    RenderTextureOpCapability_SelectArg1,
    RenderTextureOpCapability_SelectArg2,
    RenderTextureOpCapability_Modulate,
    RenderTextureOpCapability_Modulate2X,
    RenderTextureOpCapability_Add,
    RenderTextureOpCapability_AddSigned,
    RenderTextureOpCapability_AddSigned2X,
    RenderTextureOpCapability_Subtract,
    RenderTextureOpCapability_AddSmooth,
    RenderTextureOpCapability_BlendTextureAlpha,
    RenderTextureOpCapability_BlendCurrentAlpha,
    RenderTextureOpCapability_ModulateAlphaAddColor,
    RenderTextureOpCapability_BumpEnvMap,
    RenderTextureOpCapability_BumpEnvMapLuminance
};

enum RenderTextureOp
{
    RenderTextureOp_Disable,
    RenderTextureOp_SelectArg1,
    RenderTextureOp_SelectArg2,
    RenderTextureOp_Modulate,
    RenderTextureOp_Modulate2X,
    RenderTextureOp_Add,
    RenderTextureOp_AddSigned,
    RenderTextureOp_AddSigned2X,
    RenderTextureOp_Subtract,
    RenderTextureOp_AddSmooth,
    RenderTextureOp_BlendTextureAlpha,
    RenderTextureOp_BlendCurrentAlpha,
    RenderTextureOp_ModulateAlphaAddColor,
    RenderTextureOp_BumpEnvMap,
    RenderTextureOp_BumpEnvMapLuminance,
    RenderTextureOp_DotProduct3,
    RenderTextureOp_MultiplyAdd
};

enum RenderTextureArg
{
    RenderTextureArg_Diffuse,
    RenderTextureArg_Current,
    RenderTextureArg_Texture,
    RenderTextureArg_TextureFactor,
    RenderTextureArg_Complement = 1 << 4,
    RenderTextureArg_AlphaReplicate = 1 << 5
};

inline RenderTextureArg operator|(RenderTextureArg lhs, RenderTextureArg rhs)
{
    return static_cast<RenderTextureArg>(static_cast<unsigned>(lhs) | static_cast<unsigned>(rhs));
}

struct RenderLightState
{
    RenderLight lights[RB_MAX_LIGHTS];
    bool enabled[RB_MAX_LIGHTS];
};

struct RenderMaterialState
{
    float diffuse[4];
    float ambient[4];
    float specular[4];
    float emissive[4];
    float power;
};

struct RenderDeviceIdentity
{
    unsigned int vendor_id;
    unsigned int device_id;
    std::uint64_t driver_version;
    int max_simultaneous_textures;
    int pixel_shader_major;
    int pixel_shader_minor;
};

#if defined(GGC_RENDER_BACKEND_BGFX)
struct RenderSortedMaterialSnapshot
{
    float diffuse[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    float ambient[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    float specular[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    float emissive[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float vertex_color_flags[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float lighting_enabled[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool valid = false;
};

enum RenderSortedDrawFlags
{
    RenderSortedDraw_None = 0,
    RenderSortedDraw_PointGroup = 1 << 0,
    RenderSortedDraw_Streak = 1 << 1,
    RenderSortedDraw_Mesh = 1 << 2
};
#endif

struct RenderSortedBatchState
{
    const ShaderClass * shader;
    const VertexMaterialClass * material;
    TextureBaseClass * textures[MAX_TEXTURE_STAGES];
    const Matrix4x4 * world;
    const Matrix4x4 * view;
    RenderLightState lights;
#if defined(GGC_RENDER_BACKEND_BGFX)
    RenderSortedMaterialSnapshot material_snapshot;
    unsigned int draw_flags;
    std::uint64_t resolved_state;
    bool resolved_state_valid;
#endif
};

enum RenderMaterialColorSource
{
    RenderMaterialColorSource_Material,
    RenderMaterialColorSource_Color1,
    RenderMaterialColorSource_Color2
};

enum RenderViewCapture
{
    RenderViewCapture_Tactical
};

struct RenderScreenVertex
{
    float x;
    float y;
    float z;
    float w;
    unsigned int diffuse;
    float u0;
    float v0;
    float u1;
    float v1;
};

enum RenderShade
{
    RenderShade_Flat,
    RenderShade_Gouraud,
    RenderShade_Phong
};

// Values match legacy cull ordinals so DX8Backend can cast directly.
enum RenderCull
{
    RenderCull_None = 1,
    RenderCull_CW = 2,
    RenderCull_CCW = 3
};

enum RenderDeviceStatus
{
    RenderDeviceStatus_Ok,
    RenderDeviceStatus_Lost,
    RenderDeviceStatus_NotReset
};

enum RenderMSAAMode
{
    RenderMSAAMode_None,
    RenderMSAAMode_2X,
    RenderMSAAMode_4X,
    RenderMSAAMode_8X
};

struct RenderTextureLimits
{
    unsigned int max_width;
    unsigned int max_height;
    unsigned int max_volume_extent;
    unsigned int max_aspect_ratio;
};

enum RenderProjectedDecal
{
    RenderProjectedDecal_None,
    RenderProjectedDecal_BlobShadow,
    RenderProjectedDecal_Additive,
    RenderProjectedDecal_Alpha,
    RenderProjectedDecal_Multiply
};

enum RenderShaderKind
{
    RenderShaderKind_Pixel,
    RenderShaderKind_Vertex
};

struct RenderWorldProjection
{
    float offset_x;
    float offset_y;
    float scale_x;
    float scale_y;
    float bias_u;
    float bias_v;
};

struct RenderGroundMaps
{
    TextureClass * cloud_texture;
    RenderWorldProjection cloud_projection;
    TextureClass * light_map_texture;
    RenderWorldProjection light_map_projection;
};

struct RenderRoadDraw
{
    RenderGroundMaps maps;
    bool trilinear_filtering;
};

enum RenderTerrainFiltering
{
    RenderTerrainFiltering_Point,
    RenderTerrainFiltering_Bilinear,
    RenderTerrainFiltering_Trilinear
};

struct RenderTerrainDraw
{
    TextureClass * atlas_texture;
    RenderGroundMaps maps;
    RenderTerrainFiltering filtering;
};

enum RenderWaterSurface
{
    RenderWaterSurface_Standing,
    RenderWaterSurface_River,
    RenderWaterSurface_Grid
};

struct RenderShroud
{
    TextureClass * texture;
    RenderWorldProjection projection;
};

// The sparkle and noise textures are used only with the water pixel shaders. The edge texture is used by rivers only
// and uses UV1. The shroud is used by standing water and the grid only.
struct RenderWaterDraw
{
    RenderWaterSurface surface;
    TextureClass * water_texture;
    TextureClass * sparkle_texture;
    TextureClass * noise_texture;
    RenderWorldProjection noise_projection;
    TextureClass * edge_texture;
    RenderShroud shroud;
    bool additive;
    bool soft_edge;
};

// Opaque handle into the backend resource table. An id of 0 is invalid.
struct RenderResource
{
    std::uint64_t id;
};

inline bool operator==(const RenderResource & a, const RenderResource & b) { return a.id == b.id; }
inline bool operator!=(const RenderResource & a, const RenderResource & b) { return a.id != b.id; }

static const RenderResource kInvalidRenderResource = { 0 };

// A single mip level of pixel data. The pitch is 0 for compressed formats.
struct MipSlice
{
    const void * data;
    unsigned int pitch;
    unsigned int size_bytes;
    unsigned short width;
    unsigned short height;
};

struct TextureDesc
{
    unsigned short width;
    unsigned short height;
    WW3DFormat format;
    unsigned char mip_count;
    bool is_render_target;
    const MipSlice * mips;
};

struct VertexLayoutDesc
{
    unsigned int fvf;
    unsigned int stride;
};

struct BufferDesc
{
    unsigned int size_bytes;
    VertexLayoutDesc layout;
    bool dynamic;
};
