# Base headers and debug utilities shared by all libraries
add_subdirectory(Source/Lib)

# WW common libraries decended from earliest C&C games
add_subdirectory(Source/WWVegas)

# profiling library
if(NOT APPLE)
    add_subdirectory(Source/profile)
endif()

# debugging library
if(NOT APPLE)
    add_subdirectory(Source/debug)
endif()

# crash dump library
add_subdirectory(Source/MiniDumper)

add_subdirectory(Source/Compression)
