add_executable(z_generals WIN32)
include(${CMAKE_SOURCE_DIR}/GenOnline/cmake/zerohour-main.cmake)

# Use a binary name that doesn't conflict with original game.
if("${CMAKE_SYSTEM}" MATCHES "Windows")
    set_target_properties(z_generals PROPERTIES OUTPUT_NAME "generalszh${RTS_BUILD_OUTPUT_SUFFIX}")
else()
    set_target_properties(z_generals PROPERTIES OUTPUT_NAME "generalszh${RTS_BUILD_OUTPUT_SUFFIX}")
endif()

target_link_libraries(z_generals PRIVATE
    comctl32
    imm32
    vfw32
    winmm
    z_gameenginedevice
    zi_always
)

# TODO Originally referred to build host and user, replace with git info perhaps?
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/GeneratedVersion.h
"#pragma once

#define VERSION_LOCALBUILDNUM 0
#define VERSION_BUILDUSER \"\"
#define VERSION_BUILDLOC \"\"
"
)

# Based on original binary values for these variables.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/BuildVersion.h
"#pragma once

#define VERSION_MAJOR 1
#define VERSION_MINOR 4
#define VERSION_BUILDNUM 601
"
)

if(MSVC)
    target_link_options(z_generals PRIVATE "/NODEFAULTLIB:libci.lib")
endif()

target_include_directories(z_generals PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_sources(z_generals PRIVATE
    WinMain.cpp
    WinMain.h
)

# RC files optional for MinGW builds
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

if(APPLE)
    set_target_properties(z_generals PROPERTIES
        WIN32_EXECUTABLE FALSE
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.playgenerals.online"
        MACOSX_BUNDLE_BUNDLE_NAME "GeneralsOnlineZH"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.4.0"
        MACOSX_BUNDLE_BUNDLE_VERSION "1"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/Platform/MacOS/Info.plist.in"
    )

    # Remove Windows-only link libraries, add macOS frameworks
    set_property(TARGET z_generals PROPERTY LINK_LIBRARIES)
    target_link_libraries(z_generals PRIVATE
        z_gameengine
        z_gameenginedevice
        zi_always
        "-framework Metal"
        "-framework MetalKit"
        "-framework AppKit"
        "-framework QuartzCore"
        "-framework CoreGraphics"
        "-framework IOKit"
    )

    # Replace WinMain with macOS entry point
    get_target_property(_sources z_generals SOURCES)
    list(REMOVE_ITEM _sources WinMain.cpp WinMain.h)
    set_property(TARGET z_generals PROPERTY SOURCES ${_sources})

    target_sources(z_generals PRIVATE
        ${CMAKE_SOURCE_DIR}/Platform/MacOS/Source/Main/MacOSMain.mm
        ${CMAKE_BINARY_DIR}/Platform/MacOS/default.metallib
    )

    set_source_files_properties(${CMAKE_BINARY_DIR}/Platform/MacOS/default.metallib PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

    # d3d8.h proxies and Win32 stubs
    target_include_directories(z_generals BEFORE PRIVATE
        ${CMAKE_SOURCE_DIR}/Platform/MacOS/Include
    )

    target_link_libraries(z_generals PRIVATE macos_platform)
    macos_platform_add_game_glue(z_generals)
    add_dependencies(z_generals metal_shaders)

    add_custom_command(TARGET z_generals POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/sentry-native/crashpad_handler"
            "$<TARGET_FILE_DIR:z_generals>/crashpad_handler"
    )

    # EAC/EOS: @rpath must include Frameworks/ so dlopen(easyanticheat.dylib)
    # can resolve its @rpath/libEOSSDK-Mac-Shipping.dylib dependency at runtime.
    set_target_properties(z_generals PROPERTIES
        BUILD_RPATH "@executable_path/../Frameworks;${CMAKE_BINARY_DIR}/eac_plugin"
    )

    # EAC Plugin (private mirror of GeneralsOnlineDevelopmentTeam/AntiCheatPlugin_EasyAntiCheat).
    # Always built so the port keeps compiling; bundled only with all EOS credentials.
    if(EXISTS "${CMAKE_SOURCE_DIR}/Dependencies/eac_plugin/CMakeLists.txt")
        foreach(cred EAC_EOS_PRODUCT_ID EAC_EOS_SANDBOX_ID EAC_EOS_DEPLOYMENT_ID EAC_EOS_CLIENT_ID EAC_EOS_CLIENT_SECRET)
            if(DEFINED ENV{${cred}} AND "${${cred}}" STREQUAL "")
                set(${cred} "$ENV{${cred}}" CACHE STRING "EOS credential: ${cred}" FORCE)
            endif()
        endforeach()

        add_subdirectory("${CMAKE_SOURCE_DIR}/Dependencies/eac_plugin" "${CMAKE_BINARY_DIR}/eac_plugin")
        add_dependencies(z_generals plugin_eac)

        set(EAC_EOS_CREDENTIALS_COMPLETE TRUE)
        foreach(cred EAC_EOS_PRODUCT_ID EAC_EOS_SANDBOX_ID EAC_EOS_DEPLOYMENT_ID EAC_EOS_CLIENT_ID EAC_EOS_CLIENT_SECRET)
            if("${${cred}}" STREQUAL "")
                set(EAC_EOS_CREDENTIALS_COMPLETE FALSE)
            endif()
        endforeach()

        if(EAC_EOS_CREDENTIALS_COMPLETE)
            add_custom_command(TARGET z_generals POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:z_generals>/Contents/Frameworks"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Dependencies/eac_plugin/EOS/Bin/libEOSSDK-Mac-Shipping.dylib" "$<TARGET_BUNDLE_DIR:z_generals>/Contents/Frameworks/"
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:z_generals>/plugins/easyanticheat"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:plugin_eac>" "$<TARGET_FILE_DIR:z_generals>/plugins/easyanticheat/"
            )
        else()
            add_custom_command(TARGET z_generals POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:z_generals>/plugins/easyanticheat"
                COMMAND ${CMAKE_COMMAND} -E rm -f "$<TARGET_BUNDLE_DIR:z_generals>/Contents/Frameworks/libEOSSDK-Mac-Shipping.dylib"
            )
            message(STATUS "EAC Plugin: EOS credentials incomplete, plugin is built but not bundled.")
        endif()
    else()
        message(STATUS "EAC Plugin source not found (private repo). Skipping plugin build.")
    endif()
endif()
