add_library(minidaw_project STATIC src/Project.cpp src/Score.cpp)
target_include_directories(minidaw_project PUBLIC src)
target_link_libraries(minidaw_project PUBLIC thengine::thengine)

include(cmake/AudioEncoders.cmake)
add_library(minidaw_export STATIC src/Export.cpp)
target_link_libraries(minidaw_export PUBLIC minidaw_project PRIVATE minidaw_vorbisenc minidaw_mp3lame)

add_executable(thengine_minidaw src/Main.cpp src/Editor.cpp src/ExportDialog.cpp src/Inspector.cpp
               src/InstrumentControls.cpp src/Playback.cpp)
target_link_libraries(thengine_minidaw PRIVATE minidaw_project minidaw_export thengine::imgui)

if(BUILD_TESTING)
    add_executable(minidaw_project_tests tests/ProjectTests.cpp)
    target_link_libraries(minidaw_project_tests PRIVATE minidaw_project)
    add_test(NAME minidaw_project_tests COMMAND minidaw_project_tests)
    add_executable(minidaw_export_tests tests/ExportTests.cpp src/ExportDialog.cpp)
    target_link_libraries(minidaw_export_tests PRIVATE minidaw_export thengine::imgui)
    add_test(NAME minidaw_export_tests COMMAND minidaw_export_tests "${CMAKE_CURRENT_BINARY_DIR}/export-test")
    set_tests_properties(minidaw_export_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    add_executable(minidaw_layout_tests tests/LayoutTests.cpp src/Editor.cpp src/ExportDialog.cpp src/Inspector.cpp
                   src/InstrumentControls.cpp src/Playback.cpp)
    target_link_libraries(minidaw_layout_tests PRIVATE minidaw_project minidaw_export thengine::imgui)
    add_test(NAME minidaw_layout_tests COMMAND minidaw_layout_tests "${CMAKE_CURRENT_BINARY_DIR}/layout-test")
    set_tests_properties(minidaw_layout_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    add_test(NAME minidaw_ui_smoke COMMAND thengine_minidaw --ui-smoke)
    set_tests_properties(minidaw_ui_smoke PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endif()
