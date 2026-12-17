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
option(THENGINE_FETCH_SDL "Fetch and build SDL3 + SDL3_image via FetchContent" ON)
option(THENGINE_PREFER_SDL_STATIC "Link against SDL3::SDL3-static and SDL3_image::SDL3_image-static if targets exist" OFF)
option(BUILD_ENGINE "Build thengine static library" ON)
option(BUILD_SANDBOX "Build sandbox executable" ON)
option(BUILD_VECTORBOX "Build vectorbox executable" ON)

# Propagate THENGINE_BUILD_TESTS into CTest's BUILD_TESTING variable.
set(BUILD_TESTING ${THENGINE_BUILD_TESTS})

# Enable CTest at the top level so `ctest` from the build root discovers
# subdirectory tests for all enabled targets.
include(CTest)

if((BUILD_SANDBOX OR BUILD_VECTORBOX) AND NOT BUILD_ENGINE)
    message(FATAL_ERROR
        "BUILD_ENGINE=OFF but a target is ON: link requires thengine. "
        "Set BUILD_ENGINE=ON or disable dependent targets.")
endif()

if(THENGINE_FETCH_SDL)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchSDL.cmake")
endif()

if(BUILD_ENGINE)
    add_subdirectory(engine)
endif()
if(BUILD_SANDBOX)
    add_subdirectory(sandbox)
endif()
if(BUILD_VECTORBOX)
    add_subdirectory(vectorbox)
endif()
