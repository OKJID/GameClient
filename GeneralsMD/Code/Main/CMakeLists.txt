add_executable(z_generals WIN32)
include(${CMAKE_SOURCE_DIR}/GenOnline/cmake/zerohour-main.cmake)

# RTS.RC is compiled only with MSVC, see below. Other compilers get the generated FileInfo.rc on its own.
if(MSVC)
    set(rts_rc_file RC_FILE RTS.RC)
endif()

# Use a binary name that doesn't conflict with original game.
set_target_file_info(z_generals
    OUTPUT_NAME generalszh
    OUTPUT_SUFFIX
    DESCRIPTION "Game App"
    ${rts_rc_file}
    VERSION_HEADERS
)

target_link_libraries(z_generals PRIVATE
    z_gameenginedevice
    zi_always
)

if(WIN32)
    target_link_libraries(z_generals PRIVATE
        comctl32
        imm32
        vfw32
        winmm
    )
endif()

if(MSVC)
    target_link_options(z_generals PRIVATE "/NODEFAULTLIB:libci.lib")
endif()

target_include_directories(z_generals PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(SAGE_USE_SDL3)
    # SDL3Main.cpp has a portable main(). The CRT calls it directly while the exe keeps the WINDOWS subsystem.
    target_sources(z_generals PRIVATE SDL3Main.cpp)
    target_link_libraries(z_generals PRIVATE sdl3lib)
    if(MSVC)
        target_link_options(z_generals PRIVATE "/ENTRY:mainCRTStartup")
    endif()
    if(WIN32)
        add_custom_command(TARGET z_generals POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:z_generals>"
        )
    endif()
else()
    target_sources(z_generals PRIVATE
        WinMain.cpp
        WinMain.h
    )
endif()

# RTS.RC is optional for MinGW builds
# Icon: LoadIcon() handles missing resource gracefully (uses default system icon)
# Manifest: DPI awareness metadata (nice to have but not essential)
if(MSVC)
    # VS2005 and later adds default manifest, we need to turn it off to prevent conflict with custom manifest
    if(NOT IS_VS6_BUILD)
        target_link_options(z_generals PRIVATE
            "/MANIFEST:NO"
        )
    endif()

    target_sources(z_generals PRIVATE
        RTS.RC
    )
endif()

# Strip debug symbols to separate file for MinGW Release builds
# This creates generalszh${RTS_BUILD_OUTPUT_SUFFIX}.exe.debug (similar to MSVC .pdb files)
if(MINGW AND COMMAND add_debug_strip_target)
    add_debug_strip_target(z_generals)
endif()
