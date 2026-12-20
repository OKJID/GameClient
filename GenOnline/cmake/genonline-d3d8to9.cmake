# The D3D8 to D3D9Ex translation layer, vendored from crosire/d3d8to9 3017d01f and statically linked into WW3D2.
set(GENONLINE_D3D8TO9_DIR "${CMAKE_SOURCE_DIR}/GenOnline/thirdparty/d3d8to9")

add_library(genonline_d3d8to9 STATIC
    "${GENONLINE_D3D8TO9_DIR}/d3d8.hpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9.hpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_base.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_device.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_gamma.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_index_buffer.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_surface.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_swap_chain.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_texture.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_vertex_buffer.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8to9_volume.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8types.cpp"
    "${GENONLINE_D3D8TO9_DIR}/d3d8types.hpp"
    "${GENONLINE_D3D8TO9_DIR}/include/GenOnlineD3D8To9.h"
    "${GENONLINE_D3D8TO9_DIR}/interface_query.cpp"
    "${GENONLINE_D3D8TO9_DIR}/interface_query.hpp"
)

# Only the factory header is public, the d3d8to9 headers declare D3D8 types that clash with the DirectX 8 SDK headers.
target_include_directories(genonline_d3d8to9 PUBLIC "${GENONLINE_D3D8TO9_DIR}/include")
target_compile_features(genonline_d3d8to9 PRIVATE cxx_std_20)
target_link_libraries(genonline_d3d8to9 PUBLIC d3d9)
