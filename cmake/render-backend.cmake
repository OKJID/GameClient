# Selects the WW3D2 render backend at configure time.
#   dx8  - DirectX 8 backend. Default.
#   bgfx - bgfx backend. Requires a modern toolchain.

set(GGC_RENDER_BACKEND "dx8" CACHE STRING "Render backend for WW3D2: dx8 or bgfx")
set_property(CACHE GGC_RENDER_BACKEND PROPERTY STRINGS dx8 bgfx)

if(NOT GGC_RENDER_BACKEND STREQUAL "dx8" AND NOT GGC_RENDER_BACKEND STREQUAL "bgfx")
    message(FATAL_ERROR "Invalid GGC_RENDER_BACKEND: '${GGC_RENDER_BACKEND}'. Must be one of: dx8, bgfx.")
endif()

message(STATUS "WW3D2 render backend: ${GGC_RENDER_BACKEND}")

if(GGC_RENDER_BACKEND STREQUAL "bgfx")
    if(IS_VS6_BUILD)
        message(FATAL_ERROR "GGC_RENDER_BACKEND=bgfx requires a modern C++ toolchain. VC6 builds must use GGC_RENDER_BACKEND=dx8.")
    endif()

    if(NOT DEFINED GGC_BGFX_RENDERER)
        if(APPLE)
            set(GGC_BGFX_RENDERER "metal" CACHE STRING "bgfx renderer for GGC_RENDER_BACKEND=bgfx: dx11, metal or vulkan")
        elseif(UNIX)
            set(GGC_BGFX_RENDERER "vulkan" CACHE STRING "bgfx renderer for GGC_RENDER_BACKEND=bgfx: dx11, metal or vulkan")
        else()
            set(GGC_BGFX_RENDERER "dx11" CACHE STRING "bgfx renderer for GGC_RENDER_BACKEND=bgfx: dx11, metal or vulkan")
        endif()
    endif()
    set_property(CACHE GGC_BGFX_RENDERER PROPERTY STRINGS dx11 metal vulkan)

    if(NOT GGC_BGFX_RENDERER STREQUAL "dx11" AND
       NOT GGC_BGFX_RENDERER STREQUAL "metal" AND
       NOT GGC_BGFX_RENDERER STREQUAL "vulkan")
        message(FATAL_ERROR "Invalid GGC_BGFX_RENDERER: '${GGC_BGFX_RENDERER}'. Must be one of: dx11, metal, vulkan.")
    endif()

    message(STATUS "bgfx renderer: ${GGC_BGFX_RENDERER}")

    # Every target sees the backend and renderer selection, not just WW3D2.
    add_compile_definitions(GGC_RENDER_BACKEND_BGFX=1)
    if(GGC_BGFX_RENDERER STREQUAL "metal")
        add_compile_definitions(GGC_BGFX_RENDERER_METAL=1)
    elseif(GGC_BGFX_RENDERER STREQUAL "vulkan")
        add_compile_definitions(GGC_BGFX_RENDERER_VULKAN=1)
    else()
        add_compile_definitions(GGC_BGFX_RENDERER_DX11=1)
    endif()

    option(GGC_DIAGNOSTIC_TOOLS "Compile diagnostic- and probe-tier GGC_* runtime flags into the bgfx build." OFF)
    if(GGC_DIAGNOSTIC_TOOLS)
        add_compile_definitions(GGC_DIAGNOSTIC_TOOLS)
    endif()

    include(${CMAKE_CURRENT_LIST_DIR}/bgfx.cmake)
endif()
