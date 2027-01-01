include(FetchContent)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG 3912b3d9a9c1b3f17431aebafd86d2f40ee6e59c # v1.92.5-docking
)
FetchContent_MakeAvailable(imgui)

if(TARGET SDL3::SDL3)
    set(thengine_imgui_sdl SDL3::SDL3)
else()
    find_package(SDL3 CONFIG REQUIRED)
    set(thengine_imgui_sdl SDL3::SDL3)
endif()

add_library(thengine_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlgpu3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
)
target_include_directories(thengine_imgui PUBLIC ${imgui_SOURCE_DIR})
target_link_libraries(thengine_imgui PRIVATE ${thengine_imgui_sdl})

target_sources(thengine_imgui PRIVATE ImGuiWindow.cpp)
target_include_directories(thengine_imgui PUBLIC ${PROJECT_SOURCE_DIR}/engine/include)
target_link_libraries(thengine_imgui PUBLIC thengine::thengine)
add_library(thengine::imgui ALIAS thengine_imgui)
