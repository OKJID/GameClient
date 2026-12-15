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

// TheSuperHackers @refactor bobtista 08/10/2026 Static rendering interface so WW3D2
// rendering can be re-targeted to other backends. The build links exactly one
// backend, and that backend defines the methods below. The DX8 backend is the
// reference implementation.

#pragma once

#include "WW3D2/ww3dformat.h"
#include "WW3D2/RenderTypes.h"

// Forward declarations keep this header includable without pulling in the full
// WW3D2 header graph. All W3D classes below are passed by pointer or reference.

class DynamicIBAccessClass;
class DynamicVBAccessClass;
class IndexBufferClass;
class LightClass;
class LightEnvironmentClass;
class Matrix3D;
class Matrix4x4;
class ShaderClass;
class TextureBaseClass;
class TextureClass;
class Vector3;
class VertexBufferClass;
class VertexMaterialClass;
class ZTextureClass;

struct RenderViewport
{
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
    float min_z;
    float max_z;
};

enum RenderTransform
{
    RenderTransform_World,
    RenderTransform_View,
    RenderTransform_Projection
};

enum RenderFillMode
{
    RenderFillMode_Point,
    RenderFillMode_Wireframe,
    RenderFillMode_Solid
};

typedef unsigned int RenderColorWriteMask;
enum RenderColorWriteMask_ CPP_11(: RenderColorWriteMask)
{
    RenderColorWrite_None = 0,
    RenderColorWrite_Red = 1 << 0,
    RenderColorWrite_Green = 1 << 1,
    RenderColorWrite_Blue = 1 << 2,
    RenderColorWrite_Alpha = 1 << 3,
    RenderColorWrite_RGB = RenderColorWrite_Red | RenderColorWrite_Green | RenderColorWrite_Blue
};

enum RenderBlend
{
    RenderBlend_Zero,
    RenderBlend_One,
    RenderBlend_SrcColor,
    RenderBlend_InvSrcColor,
    RenderBlend_SrcAlpha,
    RenderBlend_InvSrcAlpha,
    RenderBlend_DestAlpha,
    RenderBlend_InvDestAlpha,
    RenderBlend_DestColor,
    RenderBlend_InvDestColor,
    RenderBlend_SrcAlphaSat
};

enum RenderBlendOp
{
    RenderBlendOp_Add,
    RenderBlendOp_Subtract,
    RenderBlendOp_RevSubtract,
    RenderBlendOp_Min,
    RenderBlendOp_Max
};

enum RenderTexcoordSource
{
    RenderTexcoordSource_MeshUV,
    RenderTexcoordSource_CameraSpaceNormal,
    RenderTexcoordSource_CameraSpacePosition,
    RenderTexcoordSource_CameraSpaceReflection
};

enum RenderCompare
{
    RenderCompare_Never,
    RenderCompare_Less,
    RenderCompare_Equal,
    RenderCompare_LessEqual,
    RenderCompare_Greater,
    RenderCompare_NotEqual,
    RenderCompare_GreaterEqual,
    RenderCompare_Always
};

enum RenderStencilOp
{
    RenderStencilOp_Keep,
    RenderStencilOp_Zero,
    RenderStencilOp_Replace,
    RenderStencilOp_IncrementSaturate,
    RenderStencilOp_DecrementSaturate,
    RenderStencilOp_Invert,
    RenderStencilOp_Increment,
    RenderStencilOp_Decrement
};

// The interface holds only the methods that callers route through. The rest of
// the DX8Wrapper API is called directly.

class Renderer
{
public:
    // Initialized in WW3D::Init and shut down in WW3D::Shutdown.
    static bool Init(void * window, bool lite);
    static void Shutdown();
    static bool Is_Initialized();

    static bool Set_Render_Device(const char * dev_name, int width, int height, int bits, int windowed, bool resize_window);
    static bool Set_Render_Device(int dev, int width, int height, int bits, int windowed, bool resize_window, bool reset_device, bool restore_assets);
    static bool Set_Any_Render_Device();
    static bool Set_Next_Render_Device();
    static bool Toggle_Windowed();

    static int Get_Render_Device_Count();
    static int Get_Render_Device();
    static const RenderDeviceDescClass & Get_Render_Device_Desc(int deviceidx);
    static const char * Get_Render_Device_Name(int device_index);
    static bool Set_Device_Resolution(int width, int height, int bits, int windowed, bool resize_window);
    static void Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed);
    static void Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed);
    static int Get_Device_Resolution_Width();
    static int Get_Device_Resolution_Height();
    static bool Registry_Save_Render_Device(const char * sub_key);
    static bool Registry_Save_Render_Device(const char * sub_key, int device, int width, int height, int depth, bool windowed, int texture_depth);
    static bool Registry_Load_Render_Device(const char * sub_key, bool resize_window);
    static bool Registry_Load_Render_Device(const char * sub_key, char * device, int device_len, int & width, int & height, int & depth, int & windowed, int & texture_depth);
    static bool Is_Windowed();
    static void Set_Texture_Bitdepth(int bitdepth);
    static int Get_Texture_Bitdepth();
    static void Set_Swap_Interval(int swap);
    static int Get_Swap_Interval();
    static RenderDeviceStatus Get_Device_Status();
    static bool Has_Device();
    static bool Is_Device_Lost();
    static bool Is_Device_Ready();
    static void Reset_Device();
    static void Set_Device_Cleanup_Hook(DX8_CleanupHook * hook);
    static bool Has_Stencil();
    static WW3DFormat Get_Back_Buffer_Format();
    static SurfaceClass * Get_Back_Buffer(unsigned int num = 0);
    static bool Capture_Back_Buffer_Image(unsigned int num, RenderImage & image);
    static bool Get_Device_Identity(RenderDeviceIdentity & identity);

    static bool Supports_Texture_Format(WW3DFormat format);
    static bool Supports_DXTC();
    static bool Supports_Dot3();
    static bool Supports_Point_Sprites();
    static bool Supports_NPatches();
    static bool Supports_Bump_Envmap();
    static bool Supports_Bump_Envmap_Luminance();
    static bool Supports_ZBias();
    static int Get_Max_Textures_Per_Pass();
    static bool Supports_Texture_Filter(RenderTextureFilterCapability capability);
    static bool Supports_Texture_Op(RenderTextureOpCapability capability);
    static bool Supports_Fog();
    static bool Is_Legacy_Voodoo3();
    static bool Supports_Color_Write_Mask();
    static int Get_Max_Texture_Size();
    static void Set_MSAA_Mode(RenderMSAAMode mode);
    static RenderMSAAMode Get_MSAA_Mode();
    static bool Has_Shader_Pipeline();
    static bool Supports_Hardware_Transform_And_Lighting();
    static bool Supports_Instancing();
    static bool Requires_Delayed_Object_Shroud_Pass();
    static RenderTextureLimits Get_Texture_Limits();

    static void Set_Gamma(float gamma, float bright, float contrast, bool calibrate = true, bool uselimit = true);

    static void Begin_Scene();
    static void End_Scene(bool flip_frame = true);
    static void Flip_To_Primary();
    static void Begin_Device_Statistics();
    static void End_Device_Statistics();
    static void Clear(bool clear_color, bool clear_z_stencil,
                      const Vector3 & color,
                      float dest_alpha = 0.0f, float z = 1.0f, unsigned int stencil = 0);
    static void Set_Viewport(const RenderViewport & viewport);
    static void Invalidate_Cached_Render_States();

    static bool Initialize_View_Capture(RenderViewCapture kind);
    static void Release_View_Capture(RenderViewCapture kind);
    static bool Supports_View_Capture(RenderViewCapture kind);
    static bool Begin_View_Capture(RenderViewCapture kind);
    static bool End_View_Capture(RenderViewCapture kind);
    static bool Is_View_Capture_Active(RenderViewCapture kind);
    static bool Has_View_Capture(RenderViewCapture kind);
    static bool Bind_View_Capture_Texture(RenderViewCapture kind, unsigned int stage);
    static bool Draw_View_Capture_Quad(RenderViewCapture kind, const RenderScreenVertex * vertices, unsigned int vertex_count, bool use_second_uv);
    static bool Draw_Screen_Quad(const RenderScreenVertex * vertices, unsigned int vertex_count, bool use_second_uv);
    static void Draw_Screen_Multiply_Quad(unsigned color, int x, int y, int width, int height);
    static bool Capture_Back_Buffer_RGBA(unsigned int display_width, unsigned int display_height, unsigned int image_size,
                                         unsigned char * output_pixels, unsigned int output_capacity,
                                         unsigned int * output_width, unsigned int * output_height);
    static bool Request_Native_Screen_Shot(const char * path);
    // GenOnline @feature bobtista 13/12/2026 Reads the back buffer back a frame or two later. The callback gets BGRA8 rows, top row first and
    // packed, or null pixels if the capture is dropped. It always runs once when the request is accepted.
    typedef void (*ScreenShotPixelsCallback)(void * context, unsigned int width, unsigned int height, const unsigned char * bgra);
    static bool Request_Screen_Shot_Pixels(ScreenShotPixelsCallback callback, void * context);
    static void Begin_Effect_Overlay();
    static void End_Effect_Overlay();
    static bool Begin_Smudge_Distortion(float tactical_width_fraction = 1.0f, float tactical_height_fraction = 1.0f);
    static void End_Smudge_Distortion();
    static void Begin_Water_Overlay();
    static void End_Water_Overlay();
    static void Set_Grayscale_Mode(bool enable);

    static void Set_Render_Target_With_Z(TextureClass * texture, ZTextureClass * ztexture = nullptr);
    static void Set_Default_Render_Target();
    static bool Is_Render_To_Texture();
    static TextureClass * Create_Render_Target(int width, int height, WW3DFormat format = WW3D_FORMAT_UNKNOWN);
    static void Copy_Render_Target_To_Texture(TextureClass * dst_texture, TextureClass * src_render_target);
    static void Invalidate_Cached_Texture(TextureBaseClass * texture);
    static void Release_Cached_Texture(TextureBaseClass * texture);
    static RenderResource Create_Texture(const TextureDesc & desc);
    static RenderResource Register_Texture_Resource(TextureBaseClass * texture);
    static RenderResource Register_Vertex_Buffer_Resource(VertexBufferClass * vb);
    static RenderResource Register_Index_Buffer_Resource(IndexBufferClass * ib);
    static void Destroy_Resource(RenderResource resource);
    static bool Requires_Legacy_Buffer_Resources();

    static void Set_Shader(const ShaderClass & shader);
    static void Set_Material(const VertexMaterialClass * material);
    static void Apply_Material_State(const RenderMaterialState & material);
    static void Set_Material_Color_Source(RenderMaterialColorSource ambient_source, RenderMaterialColorSource diffuse_source, RenderMaterialColorSource emissive_source);
    static void Set_Texture(unsigned stage, TextureBaseClass * texture);
    static void Bind_Texture_Immediate(unsigned int stage, TextureBaseClass * texture);
    static void Bind_Texture_Raw(unsigned int stage, TextureBaseClass * texture);
    static void Apply_Render_State_Changes();
    static void Apply_Sorted_Batch_State(const RenderSortedBatchState & state);
    static void Capture_Legacy_Render_State_For_Sorted_Draw(RenderStateStruct & state);
    static void Restore_Legacy_Render_State_For_Sorted_Draw(const RenderStateStruct & state);
    static void Release_Legacy_Render_State_For_Sorted_Draw();
    static void Set_Sorted_Texture_Array_Page(int page);
    static bool Submit_Sorted_Packet(const RenderSortedBatchState & packet, unsigned int start_index, unsigned int polygon_count,
                                     unsigned int vertex_count, int array_page);
    static void Submit_Sorted_Draw(const DynamicVBAccessClass & dyn_vb, const DynamicIBAccessClass & dyn_ib,
                                   unsigned int polygon_count, unsigned int vertex_count);
    static void Begin_Sorted_Batch_Pass();
    static void End_Sorted_Batch_Pass();
    static void Set_Mesh_Render_Active(bool active);
    static void Set_Point_Group_Render_Active(bool active);
    static void Set_Streak_Render_Active(bool active);
    // Overrides the depth test of the applied shader. The shader state cache does not
    // track the override, so the caller restores the previous depth test.
    static void Set_Depth_Test_Enable(bool enable);
    static void Set_Depth_Write_Enable(bool enable);
    static void Set_Depth_Compare(RenderCompare compare);
    static void Set_Z_Bias(int bias);

    static void Set_Stencil_Enable(bool enable);
    static void Set_Stencil_Compare(RenderCompare compare);
    static void Set_Stencil_Ref(unsigned ref);
    static void Set_Stencil_Mask(unsigned mask);
    static void Set_Stencil_Write_Mask(unsigned mask);
    static void Set_Stencil_Fail_Op(RenderStencilOp op);
    static void Set_Stencil_ZFail_Op(RenderStencilOp op);
    static void Set_Stencil_Pass_Op(RenderStencilOp op);

    static void Set_Alpha_Test_Enable(bool enable);
    static void Set_Alpha_Test_Compare(RenderCompare compare);
    static void Set_Alpha_Test_Reference(unsigned ref);

    static void Set_Fill_Mode(RenderFillMode mode);
    static void Set_Shade_Mode(RenderShade mode);
    static void Set_Cull_Mode(RenderCull mode);
    static RenderCull Get_Cull_Mode();
    static void Set_Color_Write_Mask(RenderColorWriteMask mask);
    static RenderColorWriteMask Get_Color_Write_Mask();
    static void Set_Alpha_Blend_Enable(bool enable);
    static void Set_Blend_Factors(RenderBlend src, RenderBlend dest);
    static void Set_Blend_Op(RenderBlendOp op);
    static void Set_Normalize_Normals(bool enable);
    static void Set_Lighting_Enable(bool enable);
    static void Set_Specular_Enable(bool enable);
    static void Set_Patch_Segments(float level);
    static void Set_Texture_Factor(unsigned argb);

    static void Show_Hardware_Cursor(bool show);
    static void Set_Hardware_Cursor_Image(int hotspot_x, int hotspot_y, SurfaceClass * surface);
    static void Set_Hardware_Cursor_Position(int x, int y);

    static void Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream = 0);
    static void Set_Vertex_Buffer(const DynamicVBAccessClass & vba);
    static void Set_Index_Buffer(const IndexBufferClass * ib, unsigned int index_base_offset);
    static void Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned int index_base_offset);
    static void Set_Index_Buffer_Index_Offset(unsigned offset);
    static void Upload_Vertex_Buffer_Data(const VertexBufferClass * vb, const void * data, unsigned int size_bytes);
    static void Upload_Index_Buffer_Data(const IndexBufferClass * ib, const void * data, unsigned int size_bytes);
    static void Upload_Vertex_Buffer_Sub_Range(const VertexBufferClass * vb, const void * data, unsigned int start_vertex, unsigned int size_bytes);
    static void Upload_Index_Buffer_Sub_Range(const IndexBufferClass * ib, const void * data, unsigned int start_index, unsigned int size_bytes);
    static void Capture_Dynamic_Vertex_Data(const DynamicVBAccessClass * vba, const void * data, unsigned int size_bytes);
    static void Capture_Dynamic_Index_Data(const DynamicIBAccessClass * iba, const void * data, unsigned int size_bytes);
    static void * Begin_Dynamic_Vertex_Write(const DynamicVBAccessClass * vba, unsigned int size_bytes);
    static void End_Dynamic_Vertex_Write(const DynamicVBAccessClass * vba, const void * data, unsigned int size_bytes);
    static void * Begin_Dynamic_Index_Write(const DynamicIBAccessClass * iba, unsigned int size_bytes);
    static void End_Dynamic_Index_Write(const DynamicIBAccessClass * iba, const void * data, unsigned int size_bytes);

    static void Draw_Triangles(unsigned int buffer_type, unsigned int start_index, unsigned int polygon_count,
                               unsigned int min_vertex_index, unsigned int vertex_count);
    static void Draw_Triangles(unsigned int start_index, unsigned int polygon_count,
                               unsigned int min_vertex_index, unsigned int vertex_count);
    static void Draw_Strip(unsigned int start_index, unsigned int polygon_count,
                           unsigned int min_vertex_index, unsigned int vertex_count);
    static bool Is_Triangle_Draw_Enabled();
    static void Set_Triangle_Draw_Enabled(bool enable);
    static bool Submit_Rigid_Packet(int index_base_offset, unsigned int start_index, unsigned int primitive_count,
                                    unsigned int min_vertex_index, unsigned int vertex_count, bool triangle_strip);
    static bool Begin_Instanced_Batch(unsigned int max_instances);
    static void Add_Instance(const Matrix3D & world);
    static void Submit_Instanced_Batch(unsigned int start_index, unsigned int polygon_count,
                                       unsigned int min_vertex_index, unsigned int vertex_count);
    static void Draw_Terrain(const RenderTerrainDraw & terrain, VertexBufferClass * const * vertex_buffers, unsigned int vertex_buffer_count,
                             unsigned int polygon_count, unsigned int vertex_count);
    static void Draw_Road(const RenderRoadDraw & road, unsigned int start_index, unsigned int polygon_count,
                          unsigned int min_vertex_index, unsigned int vertex_count);
    static void Create_Effect_Resources(bool allow_pixel_shaders);
    static void Release_Effect_Resources();
    static void Draw_Water(const RenderWaterDraw & water, unsigned int start_index, unsigned int polygon_count,
                           unsigned int min_vertex_index, unsigned int vertex_count);
    static void Set_Projected_Decal_Mode(RenderProjectedDecal mode);
    static void Set_Shadow_Volume_Shader_Active(bool active);
    static void Apply_Stencil_Shadow_Darken(unsigned shadow_color, unsigned stencil_read_mask, unsigned stencil_ref,
                                            int x, int y, int width, int height);
    static bool Needs_Closed_Shadow_Volumes();

    static void Set_Transform(RenderTransform transform, const Matrix4x4 & m);
    static void Set_Transform(RenderTransform transform, const Matrix3D & m);
    static void Get_Transform(RenderTransform transform, Matrix4x4 & m);
    static void Set_Texture_Transform(unsigned stage, const Matrix4x4 & m);
    static void Set_Texture_Coord_Source(unsigned stage, RenderTexcoordSource source, unsigned uv_array_index = 0);
    // A coord_count of 0 disables the texture transform of the stage.
    static void Set_Texture_Transform_Count(unsigned stage, unsigned coord_count);
    static void Set_Projected_Texture_Transform_Count(unsigned stage, unsigned coord_count);
    static void Set_Texture_Bump_Env_Matrix(unsigned stage, float m00, float m01, float m10, float m11);
    static void Set_Texture_Color_Operation(unsigned stage, RenderTextureOp op);
    static void Set_Texture_Alpha_Operation(unsigned stage, RenderTextureOp op);
    static void Set_Texture_Color_Argument(unsigned stage, unsigned argument_index, RenderTextureArg arg);
    static void Set_Texture_Alpha_Argument(unsigned stage, unsigned argument_index, RenderTextureArg arg);
    static void Set_Texture_Address_U(unsigned stage, RenderTextureAddress u);
    static void Set_Texture_Address_V(unsigned stage, RenderTextureAddress v);
    static void Set_Texture_Address_Mode(unsigned stage, RenderTextureAddress u, RenderTextureAddress v);
    static void Set_Texture_Address_Mode(unsigned stage, RenderTextureAddress u, RenderTextureAddress v, RenderTextureAddress w);
    static void Set_Texture_Border_Color(unsigned stage, unsigned argb);
    static void Set_Texture_Sample_Filter(unsigned stage, RenderTextureFilter min_filter, RenderTextureFilter mag_filter, RenderTextureFilter mip_filter);
    static void Set_Texture_Min_Mag_Filter(unsigned stage, RenderTextureFilter min_filter, RenderTextureFilter mag_filter);
    static void Set_Texture_Mip_Filter(unsigned stage, RenderTextureFilter mip_filter);
    static void Set_Texture_Max_Anisotropy(unsigned stage, unsigned max_anisotropy);
    static void Set_Texture_Clamp_Mode(unsigned stage, bool clamp_u, bool clamp_v);
    static void Clear_Texture_Transform(unsigned stage);
    static void Set_World_Texture_Projection(unsigned stage, const RenderWorldProjection & projection);
    static void Clear_Texture_Projection(unsigned stage);
    static void Set_World_Identity();
    static void Set_View_Identity();
    static void Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float znear, float zfar);

    static void Set_Ambient(const Vector3 & color);
    static void Set_Light_Environment(LightEnvironmentClass * light_env);
    static void Set_Light(unsigned index, const LightClass & light);
    static void Clear_Light(unsigned index);
    static void Set_Fog(bool enable, const Vector3 & color, float start, float end);
    static void Set_Point_Sprite_Enable(bool enable);
    static void Set_Point_Scale_Enable(bool enable);
    static void Set_Point_Size(float size, float min_size, float max_size);
    static void Set_Point_Scale(float a, float b, float c);
    static void Set_Fog_Enable(bool enable);
    static bool Get_Fog_Enable();
    static void Set_Fog_Color(unsigned argb);
    static unsigned Get_Fog_Color();

    static void Override_Terrain_Blend(bool enable);
    static void Override_Alpha_Blend_Enable(bool enable);
    static void Override_Blend(RenderBlend src, RenderBlend dest);
    static void Override_Alpha_Test(bool enable, unsigned ref, RenderCompare compare);
    static void Override_Texcoord_Index(unsigned stage, unsigned uv_index);

    static void Set_Shroud_Texture_Pass_Active(bool active, unsigned stage);
    static void Set_Shroud_Texture_Params(float offset_x, float offset_y, float scale_x, float scale_y);
    static void Set_Object_Shroud_Texture_Pass_Active(bool active);
    static void Set_Object_Shroud_Alpha_Mask_Texture(TextureBaseClass * texture);
    static void Capture_Shroud_Texture(TextureClass * dst_texture, const void * pixel_data, unsigned dst_width, unsigned dst_height,
                                       unsigned src_width, unsigned src_height, unsigned src_x, unsigned src_y,
                                       unsigned dst_x, unsigned dst_y, unsigned pitch, WW3DFormat format, unsigned border_pixel);
    static void Set_Cloud_Shadow_Params(bool enable, float scroll_x, float scroll_y, float stretch, TextureClass * cloud_texture);
    static void Set_Tree_Vertex_Shader_Active(bool active);
    static void Set_Tree_Shader_Constants(const float sway_table[11][4], const float shroud_offset[4], const float shroud_scale[4]);

    static bool Create_Vertex_Shader(const unsigned int * declaration, const unsigned int * shader, unsigned int usage, DWORD * handle);
    static bool Create_Pixel_Shader(const unsigned int * shader, DWORD * handle);
    static bool Load_Legacy_Shader(const char * path, const unsigned int * declaration, unsigned int usage, RenderShaderKind kind, DWORD * handle);
    static void Delete_Vertex_Shader(DWORD vertex_shader);
    static void Delete_Pixel_Shader(DWORD pixel_shader);
    static void Set_Vertex_Shader(DWORD vertex_shader);
    static void Set_Pixel_Shader(DWORD pixel_shader);
    static void Set_Pixel_Shader_Raw(DWORD pixel_shader);
    static void Set_Vertex_Shader_Constant(int reg, const void * data, int count);
    static void Set_Pixel_Shader_Constant(int reg, const void * data, int count);
};
