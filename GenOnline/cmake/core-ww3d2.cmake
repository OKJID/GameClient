# The sound render object needs WWAudio, which only legacy media builds.
if(NOT RTS_NEEDS_LEGACY_MEDIA)
    list(REMOVE_ITEM WW3D2_SRC soundrobj.cpp soundrobj.h)
endif()

# The D3D9Ex render backend translates the D3D8 calls of DX8Wrapper. VC6 builds stay on D3D8, bgfx builds use neither.
if(NOT IS_VS6_BUILD AND NOT APPLE AND NOT GGC_RENDER_BACKEND STREQUAL "bgfx")
    include(${CMAKE_CURRENT_LIST_DIR}/genonline-d3d8to9.cmake)
    # corei_ww3d2 is declared after this file is included, so the link waits for the end of the directory.
    cmake_language(DEFER CALL target_link_libraries corei_ww3d2 INTERFACE genonline_d3d8to9)
endif()

# The Linux font renderer reads system fonts through FreeType and Fontconfig.
if(UNIX AND NOT APPLE)
    find_package(Freetype REQUIRED)
    find_package(Fontconfig REQUIRED)
    cmake_language(DEFER CALL target_link_libraries corei_ww3d2 INTERFACE Freetype::Freetype Fontconfig::Fontconfig)
endif()
