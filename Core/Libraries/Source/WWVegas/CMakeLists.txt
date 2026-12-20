# Interface libraries to set common defines and includes, avoid duplication later
add_library(core_wwcommon INTERFACE)

target_link_libraries(core_wwcommon INTERFACE
    d3d8lib
    deps_dbghelp
    deps_usp10
    stlport
)

target_include_directories(core_wwcommon INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(NOT WIN32 AND NOT APPLE)
    # The compat shims stand in for the Windows headers off Windows and must win over any SDK copy.
    target_include_directories(core_wwcommon BEFORE INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/compat/win32_shims
    )
endif()

add_subdirectory(WW3D2)
if(RTS_NEEDS_LEGACY_MEDIA)
    target_link_libraries(core_wwcommon INTERFACE deps_miles)
    add_subdirectory(WWAudio)
endif()
add_subdirectory(WWDebug)
if(NOT APPLE)
    add_subdirectory(WWDownload)
endif()
add_subdirectory(WWLib)
add_subdirectory(WWMath)
add_subdirectory(WWStub)

# Helpful interface to bundle the ww modules together.
add_library(core_wwvegas INTERFACE)

target_include_directories(core_wwvegas INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(NOT WIN32 AND NOT APPLE)
    target_include_directories(core_wwvegas BEFORE INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/compat/win32_shims
    )
endif()

target_link_libraries(core_wwvegas INTERFACE
    # core_ww3d2
    # core_wwaudio
    core_wwdebug
    # core_wwdownload
    core_wwlib
    core_wwmath
)
