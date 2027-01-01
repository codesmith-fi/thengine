# Encoders for Export Song. Only MiniDAW uses them, so nothing here may be linked to the engine.
# The sources are compiled directly, which keeps the libraries' own options and
# install rules out of the build. SOURCE_SUBDIR names a missing folder on purpose.
include(FetchContent)
FetchContent_Declare(minidaw_ogg
    URL https://downloads.xiph.org/releases/ogg/libogg-1.3.6.tar.gz
    URL_HASH SHA256=83e6704730683d004d20e21b8f7f55dcb3383cdf84c0daedf30bde175f774638
    SOURCE_SUBDIR sources-only)
FetchContent_Declare(minidaw_vorbis
    URL https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.gz
    URL_HASH SHA256=0e982409a9c3fc82ee06e08205b1355e5c6aa4c36bca58146ef399621b0ce5ab
    SOURCE_SUBDIR sources-only)
FetchContent_Declare(minidaw_lame
    URL https://downloads.sourceforge.net/project/lame/lame/3.100/lame-3.100.tar.gz
    URL_HASH SHA256=ddfe36cab873794038ae2c1210557ad34857a4b6bdc515785d1da9e175b1da1e
    SOURCE_SUBDIR sources-only)
FetchContent_MakeAvailable(minidaw_ogg minidaw_vorbis minidaw_lame)

if(MSVC)
    set(_minidaw_quiet /w)
else()
    set(_minidaw_quiet -w)
endif()

# Ogg includes this header only where it has no built-in types.
set(INCLUDE_INTTYPES_H 1)
set(INCLUDE_STDINT_H 1)
set(INCLUDE_SYS_TYPES_H 1)
foreach(_bits 16 32 64)
    set(SIZE${_bits} int${_bits}_t)
    set(USIZE${_bits} uint${_bits}_t)
endforeach()
configure_file(${minidaw_ogg_SOURCE_DIR}/include/ogg/config_types.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/ogg/ogg/config_types.h @ONLY)

set(_ogg ${minidaw_ogg_SOURCE_DIR}/src)
set(_vorbis ${minidaw_vorbis_SOURCE_DIR}/lib)
add_library(minidaw_vorbisenc STATIC
    ${_ogg}/bitwise.c ${_ogg}/framing.c
    ${_vorbis}/mdct.c ${_vorbis}/smallft.c ${_vorbis}/block.c ${_vorbis}/envelope.c ${_vorbis}/window.c
    ${_vorbis}/lsp.c ${_vorbis}/lpc.c ${_vorbis}/analysis.c ${_vorbis}/synthesis.c ${_vorbis}/psy.c
    ${_vorbis}/info.c ${_vorbis}/floor1.c ${_vorbis}/floor0.c ${_vorbis}/res0.c ${_vorbis}/mapping0.c
    ${_vorbis}/registry.c ${_vorbis}/codebook.c ${_vorbis}/sharedbook.c ${_vorbis}/lookup.c
    ${_vorbis}/bitrate.c ${_vorbis}/vorbisenc.c)
target_include_directories(minidaw_vorbisenc SYSTEM PUBLIC ${minidaw_ogg_SOURCE_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}/ogg ${minidaw_vorbis_SOURCE_DIR}/include)
target_include_directories(minidaw_vorbisenc PRIVATE ${_vorbis})
target_compile_options(minidaw_vorbisenc PRIVATE ${_minidaw_quiet})

# LAME is LGPL. A shared library keeps it replaceable and separate from MiniDAW's own license.
set(_lame ${minidaw_lame_SOURCE_DIR}/libmp3lame)
add_library(minidaw_mp3lame SHARED
    ${_lame}/VbrTag.c ${_lame}/bitstream.c ${_lame}/encoder.c ${_lame}/fft.c ${_lame}/gain_analysis.c
    ${_lame}/id3tag.c ${_lame}/lame.c ${_lame}/newmdct.c ${_lame}/presets.c ${_lame}/psymodel.c
    ${_lame}/quantize.c ${_lame}/quantize_pvt.c ${_lame}/reservoir.c ${_lame}/set_get.c ${_lame}/tables.c
    ${_lame}/takehiro.c ${_lame}/util.c ${_lame}/vbrquantize.c ${_lame}/version.c ${_lame}/mpglib_interface.c)
target_include_directories(minidaw_mp3lame SYSTEM PUBLIC ${minidaw_lame_SOURCE_DIR}/include)
target_include_directories(minidaw_mp3lame PRIVATE ${_lame} ${minidaw_lame_SOURCE_DIR}/mpglib)
# These replace the config.h of LAME's configure script.
target_compile_definitions(minidaw_mp3lame PRIVATE STDC_HEADERS HAVE_STDINT_H HAVE_INTTYPES_H HAVE_ERRNO_H
    HAVE_FCNTL_H HAVE_LIMITS_H HAVE_STRCHR HAVE_MEMCPY PACKAGE="lame" PROTOTYPES=1 USE_FAST_LOG=1
    LAME_LIBRARY_BUILD ieee754_float32_t=float)
target_compile_options(minidaw_mp3lame PRIVATE ${_minidaw_quiet})
set_target_properties(minidaw_mp3lame PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
foreach(_target minidaw_vorbisenc minidaw_mp3lame)
    if(NOT WIN32)
        target_link_libraries(${_target} PRIVATE m)
    endif()
endforeach()
