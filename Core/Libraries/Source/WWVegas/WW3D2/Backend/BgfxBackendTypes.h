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

// TheSuperHackers @refactor bobtista 04/12/2026 Types of the bgfx backend. Enum values match the legacy
// numeric values that the bgfx translation tables index with. Renderer arguments are mapped to these in
// BgfxRenderer.cpp.

#pragma once

#include <cstdint>
#include <vector>

#include "WW3D2/RenderTypes.h"
#include "ww3dformat.h"

class ShaderClass;
class VertexMaterialClass;
class TextureBaseClass;
class TextureClass;
class Matrix4x4;

// -----------------------------------------------------------------------------

// A single light captured for a sorted batch. Direction follows the legacy
// convention: from the light toward the surface.
struct RenderBackendLight
{
    unsigned int type;
    float position[3];
    float direction[3];
    float diffuse[3];
    float ambient[3];
    float specular[3];
    float range;
    float falloff;
    float attenuation[3];
    float theta;
    float phi;
};

struct RenderBackendImage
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

struct RenderBackendSurfaceDescription
{
    unsigned Width = 0;
    unsigned Height = 0;
    WW3DFormat Format = WW3D_FORMAT_UNKNOWN;

    bool Is_Valid() const
    {
        return Width != 0 && Height != 0 && Format != WW3D_FORMAT_UNKNOWN;
    }
};

static const unsigned RB_MAX_TEXTURE_STAGES = 8;

enum RenderBackendLockFlags
{
    RB_LOCK_NONE = 0,
    RB_LOCK_NOSYSLOCK = 0x00000800,
    RB_LOCK_NOOVERWRITE = 0x00001000,
    RB_LOCK_DISCARD = 0x00002000,
};

enum RenderBackendTextureFilterCapability
{
    RB_TEXTURE_FILTER_MIN_LINEAR,
    RB_TEXTURE_FILTER_MAG_LINEAR,
    RB_TEXTURE_FILTER_MIP_LINEAR,
    RB_TEXTURE_FILTER_MIN_ANISOTROPIC,
    RB_TEXTURE_FILTER_MAG_ANISOTROPIC,
};

enum RenderBackendTextureAddressMode
{
    RB_TEXTURE_ADDRESS_WRAP,
    RB_TEXTURE_ADDRESS_CLAMP,
    RB_TEXTURE_ADDRESS_BORDER,
};

enum RenderBackendTextureSampleFilter
{
    RB_TEXTURE_SAMPLE_NONE,
    RB_TEXTURE_SAMPLE_POINT,
    RB_TEXTURE_SAMPLE_LINEAR,
    RB_TEXTURE_SAMPLE_ANISOTROPIC,
};

enum RenderBackendTextureOpCapability
{
    RB_TEXTURE_OP_SELECTARG1,
    RB_TEXTURE_OP_MODULATE,
    RB_TEXTURE_OP_MODULATE2X,
    RB_TEXTURE_OP_ADD,
    RB_TEXTURE_OP_BUMPENVMAP,
    RB_TEXTURE_OP_BUMPENVMAPLUMINANCE,
    RB_TEXTURE_OP_ADDSMOOTH,
    RB_TEXTURE_OP_SUBTRACT,
    RB_TEXTURE_OP_BLENDTEXTUREALPHA,
    RB_TEXTURE_OP_BLENDCURRENTALPHA,
    RB_TEXTURE_OP_ADDSIGNED,
    RB_TEXTURE_OP_ADDSIGNED2X,
    RB_TEXTURE_OP_MODULATEALPHA_ADDCOLOR,
};

enum RenderBackendTextureOperation
{
    RB_TEXOP_DISABLE     = 1,
    RB_TEXOP_SELECTARG1  = 2,
    RB_TEXOP_SELECTARG2  = 3,
    RB_TEXOP_MODULATE    = 4,
    RB_TEXOP_MODULATE2X  = 5,
    RB_TEXOP_ADD         = 7,
    RB_TEXOP_ADDSIGNED   = 8,
    RB_TEXOP_ADDSIGNED2X = 9,
    RB_TEXOP_SUBTRACT    = 10,
    RB_TEXOP_ADDSMOOTH   = 11,
    RB_TEXOP_BLENDTEXTUREALPHA = 13,
    RB_TEXOP_BLENDCURRENTALPHA = 16,
    RB_TEXOP_MODULATEALPHA_ADDCOLOR = 18,
    RB_TEXOP_BUMPENVMAP  = 22,
    RB_TEXOP_BUMPENVMAPLUMINANCE = 23,
    RB_TEXOP_DOTPRODUCT3 = 24,
    RB_TEXOP_MULTIPLYADD = 25,
};

enum RenderBackendTextureArgument
{
    RB_TEXARG_DIFFUSE         = 0x00000000,
    RB_TEXARG_CURRENT         = 0x00000001,
    RB_TEXARG_TEXTURE         = 0x00000002,
    RB_TEXARG_TFACTOR         = 0x00000003,
    RB_TEXARG_COMPLEMENT      = 0x00000010,
    RB_TEXARG_ALPHAREPLICATE  = 0x00000020,
};

inline RenderBackendTextureArgument operator|(RenderBackendTextureArgument lhs, RenderBackendTextureArgument rhs)
{
    return static_cast<RenderBackendTextureArgument>(static_cast<unsigned>(lhs) | static_cast<unsigned>(rhs));
}

struct RenderBackendLightState
{
    RenderBackendLight lights[RB_MAX_LIGHTS];
    bool enabled[RB_MAX_LIGHTS];
};

struct RenderBackendMaterialState
{
    float diffuse[4];
    float ambient[4];
    float specular[4];
    float emissive[4];
    float power;
};

struct RenderBackendSortedMaterialSnapshot
{
    float diffuse[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    float ambient[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    float specular[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    float emissive[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float vertex_color_flags[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float lighting_enabled[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool valid = false;
};

struct RenderBackendDeviceIdentity
{
    unsigned int vendor_id;
    unsigned int device_id;
    std::uint64_t driver_version;
    int max_simultaneous_textures;
    int pixel_shader_major;
    int pixel_shader_minor;
};

struct RenderBackendTextureLimits
{
    unsigned int max_width;
    unsigned int max_height;
    unsigned int max_volume_extent;
    unsigned int max_aspect_ratio;
};

struct RenderBackendSortedBatchState
{
    const ShaderClass * shader;
    const VertexMaterialClass * material;
    TextureBaseClass * textures[RB_MAX_TEXTURE_STAGES];
    const Matrix4x4 * world;
    const Matrix4x4 * view;
    RenderBackendLightState lights;
    RenderBackendSortedMaterialSnapshot material_snapshot;
    unsigned int draw_flags;
    // TheSuperHackers @performance bobtista 10/07/2026 Backend-opaque pipeline-state
    // word resolved at capture time (see RenderStateStruct::resolved_state_*).
    // Consumed by the packet submit when valid and the resolved-pipeline flag is
    // on; compared against the live derivation under trace.
    std::uint64_t resolved_state;
    bool resolved_state_valid;
};

enum RenderBackendSortedDrawFlags
{
    RB_SORTED_DRAW_NONE        = 0,
    RB_SORTED_DRAW_POINT_GROUP = 1 << 0,
    RB_SORTED_DRAW_STREAK      = 1 << 1,
    RB_SORTED_DRAW_MESH        = 1 << 2
};

enum TransformKind
{
    // Values chosen so they can be mapped directly to legacy transform slots inside the
    // DX8Backend without a branch. A modern backend ignores these indices
    // and uses whichever matrix storage is convenient for it.
    RB_TRANSFORM_VIEW       = 2,
    RB_TRANSFORM_PROJECTION = 3,
    RB_TRANSFORM_WORLD      = 256
};

enum RenderBackendProjectedDecalMode
{
    RB_PROJECTED_DECAL_NONE = 0,
    RB_PROJECTED_DECAL_BLOB_SHADOW = 1,
    RB_PROJECTED_DECAL_ADDITIVE = 2,
    RB_PROJECTED_DECAL_ALPHA = 3,
    RB_PROJECTED_DECAL_MULTIPLY = 4
};

enum RenderBackendShaderKind
{
    RB_SHADER_PIXEL = 0,
    RB_SHADER_VERTEX = 1
};

enum RenderBackendLegacyVertexDeclaration
{
    RB_LEGACY_VERTEX_DECL_XYZNDUV1,
};

enum RenderBackendLegacyPixelShaderMode
{
    RB_LEGACY_PIXEL_SHADER_NONE = 0,
    RB_LEGACY_PIXEL_SHADER_RIVER_WATER = 1,
    RB_LEGACY_PIXEL_SHADER_REFLECTIVE_WATER = 2,
    RB_LEGACY_PIXEL_SHADER_TRAPEZOID_WATER = 3
};

enum RenderBackendTexcoordSource
{
    // Values match the bgfx uber-shader uniform encoding:
    // 0=mesh UV, 1=camera normal, 2=camera reflection, 3=camera position.
    RB_TEXCOORD_MESH_UV = 0,
    RB_TEXCOORD_CAMERA_SPACE_NORMAL = 1,
    RB_TEXCOORD_CAMERA_SPACE_REFLECTION = 2,
    RB_TEXCOORD_CAMERA_SPACE_POSITION = 3
};

enum RenderBackendMaterialColorSource
{
    // Values match legacy material color-source ordinals so DX8Backend can forward them directly.
    RB_MATERIAL_COLOR_SOURCE_MATERIAL = 0,
    RB_MATERIAL_COLOR_SOURCE_COLOR1 = 1,
    RB_MATERIAL_COLOR_SOURCE_COLOR2 = 2
};

enum RenderBackendViewCaptureKind
{
    RB_VIEW_CAPTURE_TACTICAL = 0
};

struct RenderBackendScreenVertex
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

// Maps world X and Y to texture U and V as ((xy + offset) * scale) + bias.
struct RenderBackendWorldProjection
{
    float offset_x;
    float offset_y;
    float scale_x;
    float scale_y;
    float bias_u;
    float bias_v;
};

// The cloud shadow and light map multiplied into ground effects. A null texture leaves its term out.
struct RenderBackendGroundMaps
{
    TextureClass * cloud_texture;
    RenderBackendWorldProjection cloud_projection;
    TextureClass * light_map_texture;
    RenderBackendWorldProjection light_map_projection;
};

struct RenderBackendRoadDraw
{
    RenderBackendGroundMaps maps;
    bool trilinear_filtering;
};

// The shroud darkening ground and objects. A null texture means no shroud.
struct RenderBackendShroud
{
    TextureClass * texture;
    RenderBackendWorldProjection projection;
};

enum RenderBackendTerrainFiltering
{
    RB_TERRAIN_FILTER_POINT,
    RB_TERRAIN_FILTER_BILINEAR,
    RB_TERRAIN_FILTER_TRILINEAR
};

// Inputs of a terrain draw. The atlas holds the base tile at UV0 and the blend tile at UV1.
struct RenderBackendTerrainDraw
{
    TextureClass * atlas_texture;
    RenderBackendGroundMaps maps;
    RenderBackendTerrainFiltering filtering;
};

enum RenderBackendWaterSurface
{
    RB_WATER_STANDING,
    RB_WATER_RIVER,
    RB_WATER_GRID
};

// Inputs of a water draw. The water and sparkle textures use UV0. The noise texture is projected from world
// position. The edge texture is used by rivers only and uses UV1. The shroud is used by standing water and the
// grid only.
struct RenderBackendWaterDraw
{
    RenderBackendWaterSurface surface;
    TextureClass * water_texture;
    TextureClass * sparkle_texture;
    TextureClass * noise_texture;
    RenderBackendWorldProjection noise_projection;
    TextureClass * edge_texture;
    RenderBackendShroud shroud;
    bool additive;
    bool soft_edge;
};

struct RenderBackendViewport
{
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
    float min_z;
    float max_z;
};

// TheSuperHackers @refactor bobtista 10/04/2026 Interface extension
// to unblock W3DStatusCircle fade effects and FlatHeightMap shroud trickery
// without exposing raw legacy render-state types in the interface.
//
// Values chosen to match legacy blend ordinals directly so the DX8Backend
// can cast without a branch. Modern backends translate these to their native
// blend-state representation.

enum BlendOp
{
    RB_BLEND_OP_ADD          = 1,
    RB_BLEND_OP_SUBTRACT     = 2,
    RB_BLEND_OP_REV_SUBTRACT = 3,
    RB_BLEND_OP_MIN          = 4,
    RB_BLEND_OP_MAX          = 5
};

enum BlendFactor
{
    RB_BLEND_ZERO            = 1,
    RB_BLEND_ONE             = 2,
    RB_BLEND_SRC_COLOR       = 3,
    RB_BLEND_INV_SRC_COLOR   = 4,
    RB_BLEND_SRC_ALPHA       = 5,
    RB_BLEND_INV_SRC_ALPHA   = 6,
    RB_BLEND_DEST_ALPHA      = 7,
    RB_BLEND_INV_DEST_ALPHA  = 8,
    RB_BLEND_DEST_COLOR      = 9,
    RB_BLEND_INV_DEST_COLOR  = 10,
    RB_BLEND_SRC_ALPHA_SAT   = 11
};

// TheSuperHackers @refactor bobtista 10/04/2026 Stencil state
// extension. Generic CompareFunc enum is also reusable for depth-test
// comparison.
enum CompareFunc
{
    // Values match legacy compare ordinals 1..8 directly so DX8Backend can cast.
    RB_CMP_NEVER         = 1,
    RB_CMP_LESS          = 2,
    RB_CMP_EQUAL         = 3,
    RB_CMP_LESS_EQUAL    = 4,
    RB_CMP_GREATER       = 5,
    RB_CMP_NOT_EQUAL     = 6,
    RB_CMP_GREATER_EQUAL = 7,
    RB_CMP_ALWAYS        = 8
};

// TheSuperHackers @refactor bobtista 28/04/2026 Channel masks for
// Set_Color_Write_Mask. Values match legacy color-write bits so DX8Backend
// can cast directly. Game code that wants to disable color writes
// entirely should pass 0; for ALL channels use RB_COLOR_RGBA.
enum ColorWriteMask
{
    RB_COLOR_RED    = 1,
    RB_COLOR_GREEN  = 2,
    RB_COLOR_BLUE   = 4,
    RB_COLOR_ALPHA  = 8,
    RB_COLOR_RGB    = RB_COLOR_RED | RB_COLOR_GREEN | RB_COLOR_BLUE,
    RB_COLOR_RGBA   = RB_COLOR_RGB | RB_COLOR_ALPHA
};

// TheSuperHackers @refactor bobtista 14/04/2026 Fill-mode
// values match legacy ordinals so DX8Backend can cast directly.
enum FillMode
{
    RB_FILL_POINT     = 1,
    RB_FILL_WIREFRAME = 2,
    RB_FILL_SOLID     = 3
};

// Values match legacy shade ordinals so DX8Backend can cast directly.
enum ShadeMode
{
    RB_SHADE_FLAT    = 1,
    RB_SHADE_GOURAUD = 2,
    RB_SHADE_PHONG   = 3
};

// Values match legacy cull ordinals so DX8Backend can cast directly.
enum CullMode
{
    RB_CULL_NONE = 1,
    RB_CULL_CW   = 2,
    RB_CULL_CCW  = 3
};

enum RenderBackendDeviceStatus
{
    RB_DEVICE_OK = 0,
    RB_DEVICE_LOST,
    RB_DEVICE_NOT_RESET
};

enum RenderBackendMSAAMode
{
    RB_MSAA_NONE = 0,
    RB_MSAA_2X,
    RB_MSAA_4X,
    RB_MSAA_8X
};

enum StencilOp
{
    // Values match legacy stencil operation ordinals 1..8 directly so DX8Backend can cast.
    RB_STENCIL_OP_KEEP     = 1,
    RB_STENCIL_OP_ZERO     = 2,
    RB_STENCIL_OP_REPLACE  = 3,
    RB_STENCIL_OP_INCR_SAT = 4,
    RB_STENCIL_OP_DECR_SAT = 5,
    RB_STENCIL_OP_INVERT   = 6,
    RB_STENCIL_OP_INCR     = 7,
    RB_STENCIL_OP_DECR     = 8
};
