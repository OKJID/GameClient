# SDL3 dependency for SAGE_USE_SDL3. SDL3 provides the Zero Hour window, events and input.
#
# A pre-populated ${FETCHCONTENT_BASE_DIR}/sdl3-src is used in place without any download.

if(NOT GGC_RENDER_BACKEND STREQUAL "bgfx")
    message(FATAL_ERROR "SAGE_USE_SDL3 requires GGC_RENDER_BACKEND=bgfx.")
endif()
if(RTS_BUILD_GENERALS)
    message(FATAL_ERROR "SAGE_USE_SDL3 supports Zero Hour only. Set RTS_BUILD_GENERALS=OFF.")
endif()

include(FetchContent)

set(GGC_SDL3_VERSION "3.4.2")

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-${GGC_SDL3_VERSION}/SDL3-${GGC_SDL3_VERSION}.tar.gz
    URL_HASH SHA256=ef39a2e3f9a8a78296c40da701967dd1b0d0d6e267e483863ce70f8a03b4050c
)
FetchContent_MakeAvailable(SDL3)

add_library(sdl3lib INTERFACE)
target_link_libraries(sdl3lib INTERFACE SDL3::SDL3)
