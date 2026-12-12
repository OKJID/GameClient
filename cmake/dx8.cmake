if(NOT WIN32)
    # The D3D8 type headers for non-Windows bgfx builds. There is no D3D8 runtime to link.
    add_library(d3d8lib INTERFACE)
    target_include_directories(d3d8lib INTERFACE ${CMAKE_SOURCE_DIR}/Core/Libraries/Source/WWVegas/WW3D2/dx8sdk)
    target_compile_definitions(d3d8lib INTERFACE -DBUILD_WITH_D3D8)
    return()
endif()

FetchContent_Declare(
    dx8
    GIT_REPOSITORY https://github.com/TheSuperHackers/min-dx8-sdk.git
    GIT_TAG        7bddff8c01f5fb931c3cb73d4aa8e66d303d97bc
)

FetchContent_MakeAvailable(dx8)

# TheSuperHackers @build bobtista 05/12/2026 bgfx builds use the D3D8 headers only, so they link no D3D8 or D3DX8 runtime.
if(GGC_RENDER_BACKEND STREQUAL "bgfx")
    get_target_property(_d3d8lib_libs d3d8lib INTERFACE_LINK_LIBRARIES)
    list(REMOVE_ITEM _d3d8lib_libs d3d8 d3dx8 d3dx8d)
    set_property(TARGET d3d8lib PROPERTY INTERFACE_LINK_LIBRARIES ${_d3d8lib_libs})
endif()
