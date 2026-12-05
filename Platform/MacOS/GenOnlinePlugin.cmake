# The genonline_eos plugin builds as its own project, so the game toolchain and the vcpkg packages never reach it.
include(ExternalProject)

option(MACOS_GENONLINE_EAC "Build the genonline_eos plugin and ship it with the Easy Anti-Cheat bootstrapper" OFF)

set(MACOS_GENONLINE_EOS_PLUGIN_DIR "${CMAKE_SOURCE_DIR}/Dependencies/genonline-eos-plugin" CACHE PATH "Source folder of the genonline_eos plugin")
set(MACOS_GENONLINE_PLUGIN_SDK_DIR "${CMAKE_SOURCE_DIR}/Dependencies/genonline-plugin-sdk" CACHE PATH "Source folder of the GenOnline plugin SDK")
set(MACOS_GENONLINE_EOS_SDK_DIR "${CMAKE_SOURCE_DIR}/Dependencies/eac_plugin/EOS" CACHE PATH "Folder of the EOS SDK with Include and Bin")
set(MACOS_GENONLINE_PLUGIN_SIGNING_KEY "$ENV{HOME}/.minisign/genonline_plugins_macos.key" CACHE FILEPATH "Unencrypted minisign secret key that signs the plugin manifest")
set(MACOS_GENONLINE_SECRET_READER "${CMAKE_SOURCE_DIR}/Dependencies/general_online_zh/scripts/read_secret.sh")

# Every Windows install ships these ids in EasyAntiCheat/Settings.json.
set(GENONLINE_EOS_PRODUCT_ID "6a6ba716bf3844a5a45346bf68acaf0c" CACHE STRING "EOS product id")
set(GENONLINE_EOS_SANDBOX_ID "6c6ca4c8b17942af83722c0fbc1ac93d" CACHE STRING "EOS sandbox id")
set(GENONLINE_EOS_DEPLOYMENT_ID "b67437ff9228487da8de3eaa92e4477e" CACHE STRING "EOS deployment id")

set(MACOS_GENONLINE_EAC_TOOLS_ARCHIVE "${MACOS_GENONLINE_EOS_SDK_DIR}/Tools/EOS_AntiCheatTools-mac-2.2.0.zip" CACHE FILEPATH "Easy Anti-Cheat tools of the EOS SDK with the bootstrapper")
set(MACOS_GENONLINE_EAC_TOOLS_DIR "${CMAKE_BINARY_DIR}/genonline_eac_tools" CACHE INTERNAL "Unpacked Easy Anti-Cheat tools")

function(macos_genonline_read_secret name outVar)
    if(DEFINED ENV{${name}})
        set(${outVar} "$ENV{${name}}" PARENT_SCOPE)
        return()
    endif()

    if(NOT EXISTS "${MACOS_GENONLINE_SECRET_READER}")
        return()
    endif()

    execute_process(
        COMMAND sh "${MACOS_GENONLINE_SECRET_READER}" ${name}
        OUTPUT_VARIABLE value
        RESULT_VARIABLE result
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT result EQUAL 0)
        return()
    endif()

    set(${outVar} "${value}" PARENT_SCOPE)
endfunction()

function(macos_genonline_eac_bootstrapper_extract)
    set_property(GLOBAL PROPERTY MACOS_GENONLINE_EAC_HAS_BOOTSTRAPPER FALSE)
    if(NOT EXISTS "${MACOS_GENONLINE_EAC_TOOLS_ARCHIVE}")
        message(STATUS "Easy Anti-Cheat: ${MACOS_GENONLINE_EAC_TOOLS_ARCHIVE} not found, the game bundles get no bootstrapper")
        return()
    endif()

    file(REMOVE_RECURSE "${MACOS_GENONLINE_EAC_TOOLS_DIR}")
    file(ARCHIVE_EXTRACT
        INPUT "${MACOS_GENONLINE_EAC_TOOLS_ARCHIVE}"
        DESTINATION "${MACOS_GENONLINE_EAC_TOOLS_DIR}"
        PATTERNS "dist/start_protected_game.app" "dist/EasyAntiCheat")
    set_property(GLOBAL PROPERTY MACOS_GENONLINE_EAC_HAS_BOOTSTRAPPER TRUE)
endfunction()

function(macos_genonline_eos_plugin_project)
    if(NOT MACOS_GENONLINE_EAC)
        message(STATUS "genonline_eos plugin: MACOS_GENONLINE_EAC is OFF, the game bundles get no plugin and no Easy Anti-Cheat bootstrapper")
        return()
    endif()

    if(NOT EXISTS "${MACOS_GENONLINE_EOS_PLUGIN_DIR}/CMakeLists.txt")
        message(STATUS "genonline_eos plugin: ${MACOS_GENONLINE_EOS_PLUGIN_DIR} not found, the game bundles get no plugin")
        return()
    endif()

    macos_genonline_read_secret(GENONLINE_EOS_CLIENT_ID clientId)
    macos_genonline_read_secret(GENONLINE_EOS_CLIENT_SECRET clientSecret)

    ExternalProject_Add(genonline_eos_plugin
        SOURCE_DIR "${MACOS_GENONLINE_EOS_PLUGIN_DIR}"
        BINARY_DIR "${CMAKE_BINARY_DIR}/genonline_eos_plugin"
        CMAKE_CACHE_ARGS
            -DCMAKE_BUILD_TYPE:STRING=Release
            -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
            -DCMAKE_OSX_ARCHITECTURES:STRING=${CMAKE_OSX_ARCHITECTURES}
            -DCMAKE_OSX_DEPLOYMENT_TARGET:STRING=${CMAKE_OSX_DEPLOYMENT_TARGET}
            -DGENONLINE_PLUGIN_SDK_DIR:PATH=${MACOS_GENONLINE_PLUGIN_SDK_DIR}
            -DGENONLINE_EOS_SDK_DIR:PATH=${MACOS_GENONLINE_EOS_SDK_DIR}
            -DGENONLINE_EOS_PRODUCT_ID:STRING=${GENONLINE_EOS_PRODUCT_ID}
            -DGENONLINE_EOS_SANDBOX_ID:STRING=${GENONLINE_EOS_SANDBOX_ID}
            -DGENONLINE_EOS_DEPLOYMENT_ID:STRING=${GENONLINE_EOS_DEPLOYMENT_ID}
            -DGENONLINE_EOS_CLIENT_ID:STRING=${clientId}
            -DGENONLINE_EOS_CLIENT_SECRET:STRING=${clientSecret}
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --target genonline_eos_package
        INSTALL_COMMAND ""
        BUILD_ALWAYS TRUE)

    set_property(GLOBAL PROPERTY MACOS_GENONLINE_EOS_HAS_CREDENTIALS FALSE)
    if("${clientId}" STREQUAL "" OR "${clientSecret}" STREQUAL "")
        message(STATUS "genonline_eos plugin: the EOS client pair is neither in the environment nor in Firebase, the game bundles get no plugin")
        return()
    endif()

    set_property(GLOBAL PROPERTY MACOS_GENONLINE_EOS_HAS_CREDENTIALS TRUE)
    macos_genonline_eac_bootstrapper_extract()

    find_program(MACOS_MINISIGN minisign)
    if(NOT MACOS_MINISIGN OR NOT EXISTS "${MACOS_GENONLINE_PLUGIN_SIGNING_KEY}")
        message(STATUS "genonline_eos plugin: no minisign or no key at ${MACOS_GENONLINE_PLUGIN_SIGNING_KEY}, the game refuses the unsigned plugin")
        return()
    endif()

    message(STATUS "genonline_eos plugin: the manifest is signed with ${MACOS_GENONLINE_PLUGIN_SIGNING_KEY}")
endfunction()

macos_genonline_eos_plugin_project()

# The launcher picks this file with -anticheat_settings, and the bootstrapper resolves the game path from the folder of its app.
function(macos_genonline_eac_settings target outputFile)
    set(binaryName "$<TARGET_FILE_NAME:${target}>")
    string(CONFIGURE [=[{
    "title": "Generals Online",
    "executable": "MacOS/@binaryName@",
    "productid": "@GENONLINE_EOS_PRODUCT_ID@",
    "sandboxid": "@GENONLINE_EOS_SANDBOX_ID@",
    "deploymentid": "@GENONLINE_EOS_DEPLOYMENT_ID@",
    "wait_for_game_process_exit": "false",
    "hide_bootstrapper": "true",
    "hide_gui": "true",
    "hide_logo_animation": "true"
}
]=] settings @ONLY)
    file(GENERATE OUTPUT "${outputFile}" CONTENT "${settings}")
endfunction()

# GenOnlinePluginPlatform::PluginsFolder on macOS is Contents/Resources/plugins of the game bundle.
# Easy Anti-Cheat finds the game in its integrity catalog by the path from the folder of the bootstrapper, so the
# bootstrapper and EasyAntiCheat sit in Contents with the game binary below them.
function(macos_platform_add_genonline_plugin target)
    set(bundleContentsDir "$<TARGET_BUNDLE_CONTENT_DIR:${target}>")
    set(bundlePluginDir "${bundleContentsDir}/Resources/plugins/genonline_eos")
    set(eacRemoveCommand
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${bundleContentsDir}/start_protected_game.app"
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${bundleContentsDir}/EasyAntiCheat"
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${bundleContentsDir}/Resources/eac")
    get_property(hasCredentials GLOBAL PROPERTY MACOS_GENONLINE_EOS_HAS_CREDENTIALS)
    if(NOT TARGET genonline_eos_plugin OR NOT hasCredentials)
        add_custom_target(${target}_genonline_eos ALL
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${bundlePluginDir}"
            ${eacRemoveCommand}
            VERBATIM)
        add_dependencies(${target}_genonline_eos ${target})
        return()
    endif()

    set(signCommand "")
    if(MACOS_MINISIGN AND EXISTS "${MACOS_GENONLINE_PLUGIN_SIGNING_KEY}")
        set(signCommand COMMAND "${MACOS_MINISIGN}" -S -s "${MACOS_GENONLINE_PLUGIN_SIGNING_KEY}"
            -m "${bundlePluginDir}/plugin.manifest" -x "${bundlePluginDir}/plugin.manifest.minisig")
    endif()

    set(eacCommand ${eacRemoveCommand})
    get_property(hasBootstrapper GLOBAL PROPERTY MACOS_GENONLINE_EAC_HAS_BOOTSTRAPPER)
    if(hasBootstrapper)
        set(eacSettingsFile "${CMAKE_CURRENT_BINARY_DIR}/${target}_eac_settings.json")
        macos_genonline_eac_settings(${target} "${eacSettingsFile}")
        set(eacToolsDir "${MACOS_GENONLINE_EAC_TOOLS_DIR}/dist")
        list(APPEND eacCommand
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${eacToolsDir}/start_protected_game.app" "${bundleContentsDir}/start_protected_game.app"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${eacToolsDir}/EasyAntiCheat" "${bundleContentsDir}/EasyAntiCheat"
            COMMAND "${CMAKE_COMMAND}" -E rm -f "${bundleContentsDir}/EasyAntiCheat/Settings.json"
            COMMAND "${CMAKE_COMMAND}" -E copy "${eacSettingsFile}" "${bundleContentsDir}/EasyAntiCheat/Settings_$<TARGET_FILE_NAME:${target}>.json")
    endif()

    ExternalProject_Get_Property(genonline_eos_plugin BINARY_DIR)
    add_custom_target(${target}_genonline_eos ALL
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${bundlePluginDir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${BINARY_DIR}/plugins/genonline_eos" "${bundlePluginDir}"
        ${signCommand}
        ${eacCommand}
        VERBATIM)
    add_dependencies(${target}_genonline_eos ${target} genonline_eos_plugin)
endfunction()
