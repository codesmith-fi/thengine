include(FetchContent)

# The 3.6 beta: SDL_GPU gained its WebGPU backend there. Move to release-3.6.x once it is out.
# A build folder configured earlier keeps its cached tag until THENGINE_SDL3_TAG is unset.
set(THENGINE_SDL3_TAG "preview-3.5.2" CACHE STRING "Git tag/commit for libsdl-org/SDL")
set(THENGINE_SDL3_IMAGE_TAG "release-3.4.10" CACHE STRING "Git tag/commit for libsdl-org/SDL_image")

set(_thengine_saved_shared_libs "${BUILD_SHARED_LIBS}")
# The web build has no shared libraries.
if(EMSCRIPTEN)
    set(THENGINE_PREFER_SDL_STATIC ON CACHE BOOL "" FORCE)
endif()
if(THENGINE_PREFER_SDL_STATIC)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF)
else()
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS ON)
endif()

set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG "${THENGINE_SDL3_TAG}"
    GIT_SHALLOW TRUE
    GIT_SUBMODULES ""
    OVERRIDE_FIND_PACKAGE
)
FetchContent_MakeAvailable(SDL3)

set(SDLIMAGE_INSTALL OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_TESTS OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_VENDORED OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_DEPS_SHARED OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
set(SDLIMAGE_PNG ON CACHE BOOL "" FORCE)
set(SDLIMAGE_JPG ON CACHE BOOL "" FORCE)
set(SDLIMAGE_BMP ON CACHE BOOL "" FORCE)
set(SDLIMAGE_TGA ON CACHE BOOL "" FORCE)
set(SDLIMAGE_AVIF OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_JXL OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_TIF OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_WEBP OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SDL3_image
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_image.git
    GIT_TAG "${THENGINE_SDL3_IMAGE_TAG}"
    GIT_SHALLOW TRUE
    GIT_SUBMODULES ""
    OVERRIDE_FIND_PACKAGE
)
FetchContent_MakeAvailable(SDL3_image)

set(BUILD_SHARED_LIBS "${_thengine_saved_shared_libs}")
