# bgfx dependency for GGC_RENDER_BACKEND=bgfx. Included from cmake/render-backend.cmake.
#
# bgfx, bx and bimg come from the bgfx.cmake wrapper pinned at GGC_BGFX_CMAKE_GIT_TAG.
# A pre-populated ${FETCHCONTENT_BASE_DIR}/bgfx_cmake-src is used in place without any download.
# FETCHCONTENT_SOURCE_DIR_BGFX_CMAKE points at any other local checkout.

set(BGFX_BUILD_EXAMPLES       OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TESTS          OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS          ON  CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_BIN2C    ON  CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_SHADER   ON  CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE  OFF CACHE BOOL "" FORCE)
set(BGFX_INSTALL              OFF CACHE BOOL "" FORCE)
set(BGFX_CUSTOM_TARGETS       OFF CACHE BOOL "" FORCE)

set(GGC_BGFX_CMAKE_GIT_TAG "c480227693fccc749c36994d175bace20ba2fce2")

if(NOT FETCHCONTENT_SOURCE_DIR_BGFX_CMAKE)
    if(FETCHCONTENT_BASE_DIR)
        set(_ggc_bgfx_cached_dir "${FETCHCONTENT_BASE_DIR}/bgfx_cmake-src")
    else()
        set(_ggc_bgfx_cached_dir "${CMAKE_BINARY_DIR}/_deps/bgfx_cmake-src")
    endif()
    if(EXISTS "${_ggc_bgfx_cached_dir}/CMakeLists.txt" AND EXISTS "${_ggc_bgfx_cached_dir}/bgfx/src/bgfx_shader.sh")
        set(FETCHCONTENT_SOURCE_DIR_BGFX_CMAKE "${_ggc_bgfx_cached_dir}")
    endif()
endif()

find_package(Git QUIET)

if(FETCHCONTENT_SOURCE_DIR_BGFX_CMAKE)
    message(STATUS "bgfx.cmake: using local source ${FETCHCONTENT_SOURCE_DIR_BGFX_CMAKE}")
    if(GIT_FOUND AND EXISTS "${FETCHCONTENT_SOURCE_DIR_BGFX_CMAKE}/.git")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${FETCHCONTENT_SOURCE_DIR_BGFX_CMAKE}" rev-parse HEAD
            OUTPUT_VARIABLE _ggc_bgfx_cached_rev
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _ggc_bgfx_rev_result
            ERROR_QUIET
        )
        if(_ggc_bgfx_rev_result EQUAL 0 AND NOT _ggc_bgfx_cached_rev STREQUAL GGC_BGFX_CMAKE_GIT_TAG)
            message(WARNING "bgfx.cmake local source is at ${_ggc_bgfx_cached_rev}, expected ${GGC_BGFX_CMAKE_GIT_TAG}.")
        endif()
    endif()
endif()

FetchContent_Declare(
    bgfx_cmake
    GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
    GIT_TAG        ${GGC_BGFX_CMAKE_GIT_TAG}
    GIT_SUBMODULES_RECURSE TRUE
)

FetchContent_MakeAvailable(bgfx_cmake)

# Patches applied at configure time with git apply, and skipped when already applied.
# bgfx-metal-uniform-buffer.patch bounds-checks writes into the fixed Metal per-frame uniform buffer.
# bgfx-stencil-write-mask.patch adds a stencil write mask, which the building occlusion pass needs.
foreach(_ggc_bgfx_patch_name bgfx-metal-uniform-buffer.patch bgfx-stencil-write-mask.patch)
    set(_ggc_bgfx_patch "${CMAKE_CURRENT_LIST_DIR}/patches/${_ggc_bgfx_patch_name}")
    if(_ggc_bgfx_patch_name STREQUAL "bgfx-metal-uniform-buffer.patch" AND NOT GGC_BGFX_RENDERER STREQUAL "metal")
        set(_ggc_bgfx_patch_failure WARNING)
    else()
        set(_ggc_bgfx_patch_failure FATAL_ERROR)
    endif()
    if(NOT GIT_FOUND)
        message(${_ggc_bgfx_patch_failure} "git not found, cannot apply ${_ggc_bgfx_patch}.")
    else()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${bgfx_cmake_SOURCE_DIR}/bgfx" apply --reverse --check --ignore-whitespace "${_ggc_bgfx_patch}"
            RESULT_VARIABLE _ggc_bgfx_patch_applied
            OUTPUT_QUIET
            ERROR_QUIET
        )
        if(NOT _ggc_bgfx_patch_applied EQUAL 0)
            execute_process(
                COMMAND "${GIT_EXECUTABLE}" -C "${bgfx_cmake_SOURCE_DIR}/bgfx" apply --ignore-whitespace "${_ggc_bgfx_patch}"
                RESULT_VARIABLE _ggc_bgfx_patch_result
                ERROR_VARIABLE _ggc_bgfx_patch_error
            )
            if(NOT _ggc_bgfx_patch_result EQUAL 0)
                message(${_ggc_bgfx_patch_failure} "Failed to apply ${_ggc_bgfx_patch}: ${_ggc_bgfx_patch_error}")
            endif()
        endif()
    endif()
endforeach()

foreach(_t bgfx bx bimg shaderc bimg_decode bimg_encode)
    if(TARGET ${_t})
        set_target_properties(${_t} PROPERTIES FOLDER "Dependencies/bgfx")
    endif()
endforeach()

# Shaders are .sc sources compiled by shaderc with --bin2c into headers holding a uint8_t array
# named <name>_<suffix>, e.g. vs_passthrough_dx11. The headers land in GGC_BGFX_SHADERS_OUT_DIR
# and are attached to the ggc_bgfx_shaders STATIC library, which consumers link for the include
# directory and the build order dependency. varying.def.sc must sit next to each .sc file.

set(GGC_BGFX_SHADER_INCLUDE_DIR "${bgfx_cmake_SOURCE_DIR}/bgfx/src" CACHE INTERNAL "")
set(GGC_BGFX_SHADERS_OUT_DIR "${CMAKE_BINARY_DIR}/ggc_bgfx_shaders" CACHE INTERNAL "")

function(ggc_bgfx_shaders_init)
    if(TARGET ggc_bgfx_shaders)
        return()
    endif()

    file(MAKE_DIRECTORY "${GGC_BGFX_SHADERS_OUT_DIR}")
    set(_dummy "${GGC_BGFX_SHADERS_OUT_DIR}/_ggc_bgfx_shaders_dummy.cpp")
    if(NOT EXISTS "${_dummy}")
        file(WRITE "${_dummy}"
             "// Auto-generated. Exists only so ggc_bgfx_shaders has a compilable source.\n"
             "namespace { char ggc_bgfx_shaders_anchor = 0; }\n")
    endif()

    add_library(ggc_bgfx_shaders STATIC "${_dummy}")
    set_target_properties(ggc_bgfx_shaders PROPERTIES FOLDER "Dependencies/bgfx")
    target_include_directories(ggc_bgfx_shaders PUBLIC "${GGC_BGFX_SHADERS_OUT_DIR}")
endfunction()

# ggc_compile_bgfx_shader(<source.sc> [NAME <output name>] [DEFINES <defines>])
# NAME compiles the same source under another output and symbol name. DEFINES is passed to shaderc --define.
function(ggc_compile_bgfx_shader source_sc)
    if(NOT TARGET shaderc)
        message(FATAL_ERROR "ggc_compile_bgfx_shader: shaderc target not available. Ensure BGFX_BUILD_TOOLS_SHADER=ON and bgfx.cmake is included.")
    endif()

    cmake_parse_arguments(_ggc_sc "" "NAME;DEFINES" "" ${ARGN})

    ggc_bgfx_shaders_init()

    get_filename_component(_sc_abs "${source_sc}" ABSOLUTE)
    get_filename_component(_sc_dir "${_sc_abs}" DIRECTORY)
    get_filename_component(_sc_name "${_sc_abs}" NAME_WE)

    if(_sc_name MATCHES "^vs_")
        set(_shader_type "vertex")
    elseif(_sc_name MATCHES "^fs_")
        set(_shader_type "fragment")
    else()
        message(FATAL_ERROR "ggc_compile_bgfx_shader: '${_sc_name}' must start with vs_ or fs_.")
    endif()

    if(_ggc_sc_NAME)
        set(_sc_name "${_ggc_sc_NAME}")
    endif()
    set(_define_args "")
    if(_ggc_sc_DEFINES)
        set(_define_args --define "${_ggc_sc_DEFINES}")
    endif()

    if(GGC_BGFX_RENDERER STREQUAL "metal")
        set(_shader_suffix "metal")
        set(_shader_platform "osx")
        set(_shader_profile "metal30-14")
    elseif(GGC_BGFX_RENDERER STREQUAL "vulkan")
        set(_shader_suffix "spirv")
        set(_shader_platform "linux")
        set(_shader_profile "spirv")
    else()
        set(_shader_suffix "dx11")
        set(_shader_platform "windows")
        set(_shader_profile "s_5_0")
    endif()

    set(_out_header "${GGC_BGFX_SHADERS_OUT_DIR}/${_sc_name}_${_shader_suffix}.bin.h")
    set(_varname "${_sc_name}_${_shader_suffix}")
    set(_varying_def "${_sc_dir}/varying.def.sc")

    add_custom_command(
        OUTPUT "${_out_header}"
        COMMAND "$<TARGET_FILE:shaderc>"
            -f "${_sc_abs}"
            -o "${_out_header}"
            --bin2c "${_varname}"
            -i "${GGC_BGFX_SHADER_INCLUDE_DIR}"
            --platform "${_shader_platform}"
            --profile "${_shader_profile}"
            --type "${_shader_type}"
            --varyingdef "${_varying_def}"
            ${_define_args}
            -O 3
        DEPENDS "${_sc_abs}" "${_varying_def}" shaderc
        COMMENT "Compiling bgfx shader ${_sc_name}"
        VERBATIM
    )

    target_sources(ggc_bgfx_shaders PRIVATE "${_out_header}")
    set_source_files_properties("${_out_header}" PROPERTIES
        GENERATED TRUE
        HEADER_FILE_ONLY TRUE
    )
    set_property(GLOBAL APPEND PROPERTY GGC_BGFX_SHADER_HEADERS "${_out_header}")
endfunction()
