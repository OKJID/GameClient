if(VCPKG_TARGET_IS_OSX)
    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        set(ffmpeg_arch aarch64)
        set(apple_arch arm64)
    else()
        set(ffmpeg_arch x86_64)
        set(apple_arch x86_64)
        vcpkg_find_acquire_program(NASM)
        get_filename_component(nasm_dir "${NASM}" DIRECTORY)
        vcpkg_add_to_path(PREPEND "${nasm_dir}")
    endif()
    set(ffmpeg_cflags "-arch ${apple_arch}")
    if(VCPKG_OSX_DEPLOYMENT_TARGET)
        string(APPEND ffmpeg_cflags " -mmacosx-version-min=${VCPKG_OSX_DEPLOYMENT_TARGET}")
    endif()
    set(build_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel")
    file(REMOVE_RECURSE "${build_dir}")
    file(MAKE_DIRECTORY "${build_dir}")
    vcpkg_execute_required_process(
        COMMAND "${SOURCE_PATH}/configure"
            --cc=clang --arch=${ffmpeg_arch} --target-os=darwin --enable-cross-compile "--prefix=${CURRENT_PACKAGES_DIR}"
            --disable-debug "--extra-cflags=${ffmpeg_cflags}" "--extra-ldflags=${ffmpeg_cflags}"
            --disable-everything --disable-autodetect --disable-programs --disable-doc
            --disable-network --disable-avdevice --disable-avfilter --disable-protocols
            --enable-static --disable-shared
            --enable-avformat --enable-avcodec --enable-avutil --enable-swscale --enable-swresample
            --enable-demuxer=bink,wav,mp3
            --enable-decoder=bink,binkaudio_dct,pcm_s16le,adpcm_ima_wav,mp3float
            --enable-parser=mpegaudio
        WORKING_DIRECTORY "${build_dir}"
        LOGNAME "configure-${TARGET_TRIPLET}-rel"
        SAVE_LOG_FILES ffbuild/config.log
    )
    vcpkg_execute_required_process(
        COMMAND make -j${VCPKG_CONCURRENCY}
        WORKING_DIRECTORY "${build_dir}"
        LOGNAME "build-${TARGET_TRIPLET}-rel"
    )
    vcpkg_execute_required_process(
        COMMAND make install
        WORKING_DIRECTORY "${build_dir}"
        LOGNAME "install-${TARGET_TRIPLET}-rel"
    )
elseif(VCPKG_TARGET_IS_LINUX)
    # The Linux configure uses the host compiler, so only native builds are supported.
    if(VCPKG_CROSSCOMPILING)
        message(FATAL_ERROR "ffmpeg: cross builds for ${TARGET_TRIPLET} are not supported on Linux. Build on a ${VCPKG_TARGET_ARCHITECTURE} host.")
    endif()
    if(VCPKG_TARGET_ARCHITECTURE STREQUAL "arm64")
        set(ffmpeg_arch aarch64)
    else()
        set(ffmpeg_arch x86_64)
    endif()
    # The compiler that builds the other ports, else configure picks gcc.
    set(ffmpeg_cc gcc)
    if(DEFINED ENV{CC})
        set(ffmpeg_cc "$ENV{CC}")
    endif()
    set(build_dir "${CURRENT_BUILDTREES_DIR}/${TARGET_TRIPLET}-rel")
    file(REMOVE_RECURSE "${build_dir}")
    file(MAKE_DIRECTORY "${build_dir}")
    vcpkg_execute_required_process(
        COMMAND "${SOURCE_PATH}/configure"
            --cc=${ffmpeg_cc} --arch=${ffmpeg_arch} --target-os=linux "--prefix=${CURRENT_PACKAGES_DIR}"
            --disable-debug --enable-pic --disable-x86asm
            --disable-everything --disable-autodetect --disable-programs --disable-doc
            --disable-network --disable-avdevice --disable-avfilter --disable-protocols
            --enable-static --disable-shared
            --enable-avformat --enable-avcodec --enable-avutil --enable-swscale --enable-swresample
            --enable-demuxer=bink,wav,mp3
            --enable-decoder=bink,binkaudio_dct,pcm_s16le,adpcm_ima_wav,mp3float
            --enable-parser=mpegaudio
        WORKING_DIRECTORY "${build_dir}"
        LOGNAME "configure-${TARGET_TRIPLET}-rel"
        SAVE_LOG_FILES ffbuild/config.log
    )
    vcpkg_execute_required_process(
        COMMAND make -j${VCPKG_CONCURRENCY}
        WORKING_DIRECTORY "${build_dir}"
        LOGNAME "build-${TARGET_TRIPLET}-rel"
    )
    vcpkg_execute_required_process(
        COMMAND make install
        WORKING_DIRECTORY "${build_dir}"
        LOGNAME "install-${TARGET_TRIPLET}-rel"
    )
endif()

# Headers and the static avformat, avcodec, avutil, swscale and swresample libraries only
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/lib/pkgconfig" "${CURRENT_PACKAGES_DIR}/share/ffmpeg")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.md" "${SOURCE_PATH}/COPYING.LGPLv2.1")
