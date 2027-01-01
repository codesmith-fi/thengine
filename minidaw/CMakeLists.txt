add_library(minidaw_project STATIC src/Project.cpp src/Score.cpp)
target_include_directories(minidaw_project PUBLIC src)
target_link_libraries(minidaw_project PUBLIC thengine::thengine)

add_executable(thengine_minidaw src/Main.cpp src/Editor.cpp src/Inspector.cpp src/InstrumentControls.cpp src/Playback.cpp)
target_link_libraries(thengine_minidaw PRIVATE minidaw_project thengine::imgui)

if(BUILD_TESTING)
    add_executable(minidaw_project_tests tests/ProjectTests.cpp)
    target_link_libraries(minidaw_project_tests PRIVATE minidaw_project)
    add_test(NAME minidaw_project_tests COMMAND minidaw_project_tests)
    add_test(NAME minidaw_ui_smoke COMMAND thengine_minidaw --ui-smoke)
    set_tests_properties(minidaw_ui_smoke PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endif()
