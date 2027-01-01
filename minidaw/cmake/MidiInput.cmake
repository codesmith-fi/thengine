# MIDI controller input. Only MiniDAW uses RtMidi, so nothing here may be linked to the engine.
# RtMidi's license is in minidaw/licenses. Its one source file is compiled directly, which keeps
# its own options and install rules out of the build. SOURCE_SUBDIR names a missing folder on purpose.
include(FetchContent)
FetchContent_Declare(minidaw_rtmidi
    URL https://github.com/thestk/rtmidi/archive/refs/tags/6.0.0.tar.gz
    URL_HASH SHA256=ef7bcda27fee6936b651c29ebe9544c74959d0b1583b716ce80a1c6fea7617f0
    SOURCE_SUBDIR sources-only)
FetchContent_MakeAvailable(minidaw_rtmidi)

add_library(minidaw_rtmidi STATIC ${minidaw_rtmidi_SOURCE_DIR}/RtMidi.cpp)
target_include_directories(minidaw_rtmidi SYSTEM PUBLIC ${minidaw_rtmidi_SOURCE_DIR})
if(MSVC)
    target_compile_options(minidaw_rtmidi PRIVATE /w)
else()
    target_compile_options(minidaw_rtmidi PRIVATE -w)
endif()
if(WIN32)
    target_compile_definitions(minidaw_rtmidi PRIVATE __WINDOWS_MM__)
    target_link_libraries(minidaw_rtmidi PRIVATE winmm)
elseif(APPLE)
    target_compile_definitions(minidaw_rtmidi PRIVATE __MACOSX_CORE__)
    target_link_libraries(minidaw_rtmidi PRIVATE "-framework CoreMIDI" "-framework CoreAudio" "-framework CoreFoundation")
else()
    # Linux uses the system's ALSA library.
    find_package(ALSA REQUIRED)
    find_package(Threads REQUIRED)
    target_compile_definitions(minidaw_rtmidi PRIVATE __LINUX_ALSA__)
    target_link_libraries(minidaw_rtmidi PRIVATE ALSA::ALSA Threads::Threads)
endif()
