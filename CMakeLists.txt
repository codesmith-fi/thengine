cmake_minimum_required(VERSION 3.24)

project(thengine
    VERSION 0.1.0
    DESCRIPTION "thengine — SDL3 GPU 2D/3D game engine and sandbox"
    LANGUAGES CXX C
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Keep build artifacts tidy when generating in-tree helpers.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(THENGINE_BUILD_TESTS "Build CTest unit test suites" ON)
option(THENGINE_BUILD_TOOLS "Build host CLI tools (thengine_asset_packer)" ON)
option(THENGINE_FETCH_SDL "Fetch and build SDL3 + SDL3_image via FetchContent" ON)
option(THENGINE_ENABLE_ZSTD "Enable Zstd compression support for PAK archives" ON)
option(THENGINE_FETCH_ZSTD "Fetch and build Zstd via FetchContent when THENGINE_ENABLE_ZSTD=ON" ON)
option(THENGINE_PREFER_SDL_STATIC "Link against SDL3::SDL3-static and SDL3_image::SDL3_image-static if targets exist" OFF)
option(BUILD_ENGINE "Build thengine static library" ON)
option(BUILD_SANDBOX "Build sandbox executable" ON)
option(BUILD_VECTORBOX "Build vectorbox executable" ON)
# The demo game is for this repository only: off when a game pulls thengine in.
set(_thengine_top_level OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_thengine_top_level ON)
endif()
option(BUILD_MINIDAW "Build the standalone MiniDAW music editor" OFF)
option(BUILD_ANIMBOX "Build animation sandbox" ${_thengine_top_level})
option(BUILD_LINKOTAHTI "Build the Linkotähti demo game" ${_thengine_top_level})
option(BUILD_OTTIAISET "Build the Öttiäiset evolution sandbox" ${_thengine_top_level})

# Opt-in: PAK mode makes the engine loaders read only from paks/*.pak, so a game
# must pack its assets (thengine_add_asset_packs) before turning it on.
set(THENGINE_USE_PAK_ASSETS "OFF" CACHE STRING
    "Use PAK archives instead of loose assets (OFF, ON, or AUTO = ON in Release builds)")
set_property(CACHE THENGINE_USE_PAK_ASSETS PROPERTY STRINGS OFF ON AUTO)

set(THENGINE_ASSET_PROFILE "full" CACHE STRING
    "Asset manifest profile to pack when PAK assets are enabled (e.g. full, demo)")

string(TOUPPER "${THENGINE_USE_PAK_ASSETS}" _thengine_pak_mode)
set(_thengine_pak_effective OFF)
if(_thengine_pak_mode STREQUAL "AUTO")
    if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
        set(_thengine_pak_effective ON)
    endif()
elseif(THENGINE_USE_PAK_ASSETS)
    set(_thengine_pak_effective ON)
endif()
# Cached so that a parent project (FetchContent, add_subdirectory) sees it too.
set(THENGINE_USE_PAK_ASSETS_EFFECTIVE ${_thengine_pak_effective} CACHE INTERNAL
    "PAK assets are enabled for this build")
message(STATUS "thengine PAK assets: ${THENGINE_USE_PAK_ASSETS_EFFECTIVE} (mode=${THENGINE_USE_PAK_ASSETS}, profile=${THENGINE_ASSET_PROFILE})")

# Propagate THENGINE_BUILD_TESTS into CTest's BUILD_TESTING variable.
set(BUILD_TESTING ${THENGINE_BUILD_TESTS})

# Enable CTest at the top level so `ctest` from the build root discovers
# subdirectory tests for all enabled targets.
include(CTest)

if((BUILD_MINIDAW OR BUILD_ANIMBOX OR BUILD_SANDBOX OR BUILD_VECTORBOX OR BUILD_LINKOTAHTI OR BUILD_OTTIAISET) AND NOT BUILD_ENGINE)
    message(FATAL_ERROR
        "BUILD_ENGINE=OFF but a target is ON: link requires thengine. "
        "Set BUILD_ENGINE=ON or disable dependent targets.")
endif()

if(THENGINE_FETCH_SDL)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchSDL.cmake")
endif()

# A game that does not use PAK assets gets no new dependency and no extra
# targets: zstd and the packer are only for PAK builds and for thengine itself.
set(THENGINE_PAK_TOOLING OFF)
if(THENGINE_USE_PAK_ASSETS_EFFECTIVE OR CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(THENGINE_PAK_TOOLING ON)
endif()
set(THENGINE_ZSTD_ACTIVE OFF)
if(THENGINE_ENABLE_ZSTD AND THENGINE_PAK_TOOLING)
    set(THENGINE_ZSTD_ACTIVE ON)
endif()

if(THENGINE_ZSTD_ACTIVE AND THENGINE_FETCH_ZSTD)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchZstd.cmake")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ThengineAssets.cmake")

if(BUILD_ENGINE)
    add_subdirectory(engine)
endif()
if(THENGINE_BUILD_TOOLS AND BUILD_ENGINE AND THENGINE_PAK_TOOLING)
    add_subdirectory(tools/asset_packer)
endif()
if(BUILD_ANIMBOX)
    add_subdirectory(animbox)
endif()
if(BUILD_SANDBOX)
    add_subdirectory(sandbox)
endif()
if(BUILD_VECTORBOX)
    add_subdirectory(vectorbox)
endif()
if(BUILD_LINKOTAHTI)
    add_subdirectory(linkotahti)
endif()
if(BUILD_OTTIAISET)
    add_subdirectory(ottiaiset)
endif()

if(BUILD_MINIDAW)
    add_subdirectory(engine/imgui)
    add_subdirectory(minidaw)
endif()
