# The port installs nothing because sentry-native links the system libunwind. Its upstream archive no longer matches the vcpkg hash.
file(GLOB unwind_headers "/usr/include/libunwind.h" "/usr/include/*/libunwind.h")
if(NOT unwind_headers)
    message(FATAL_ERROR "libunwind: install the system libunwind development package (libunwind-dev) first.")
endif()
set(VCPKG_POLICY_EMPTY_PACKAGE enabled)
vcpkg_install_copyright(FILE_LIST "${CMAKE_CURRENT_LIST_DIR}/copyright")
