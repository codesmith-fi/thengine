# Linkotähti: demo game, and a test project for PAK assets and streamed music.
add_executable(linkotahti src/main.cpp src/World.cpp src/Puzzle.cpp src/Vectors.cpp)
target_link_libraries(linkotahti PRIVATE thengine::thengine)
target_compile_features(linkotahti PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(linkotahti PRIVATE /W4)
else()
    target_compile_options(linkotahti PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The web build packs loose files into its page; PAK mode is for native builds.
if(THENGINE_USE_PAK_ASSETS_EFFECTIVE AND NOT EMSCRIPTEN)
    thengine_add_asset_packs(
        TARGET linkotahti
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets_manifest.json"
        PROFILE "${THENGINE_ASSET_PROFILE}"
        OUTPUT_DIR "$<TARGET_FILE_DIR:linkotahti>/paks"
        LICENSES_DIR "$<TARGET_FILE_DIR:linkotahti>/licenses"
        CLEAN_LOOSE_ASSETS
    )
else()
    # Engine shaders first, so a game file with the same name wins.
    add_custom_target(linkotahti_assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/../engine/assets
            $<TARGET_FILE_DIR:linkotahti>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:linkotahti>/assets
        VERBATIM
    )
    add_dependencies(linkotahti linkotahti_assets)
    if(EMSCRIPTEN)
        add_custom_command(TARGET linkotahti_assets POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/../engine/assets_web
                $<TARGET_FILE_DIR:linkotahti>/assets
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/assets_web
                $<TARGET_FILE_DIR:linkotahti>/assets
            VERBATIM)
    endif()
endif()

if(EMSCRIPTEN)
    # A page with the assets packed next to it. ASYNCIFY lets Game::run keep its
    # loop and still hand control back to the browser each frame.
    set_target_properties(linkotahti PROPERTIES SUFFIX ".html"
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html")
    target_link_options(linkotahti PRIVATE
        -sASYNCIFY
        -sASYNCIFY_STACK_SIZE=65536
        -sALLOW_MEMORY_GROWTH
        -sSTACK_SIZE=1MB
        -lidbfs.js
        "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        "SHELL:--preload-file $<TARGET_FILE_DIR:linkotahti>/assets@/assets")
endif()

if(BUILD_TESTING)
    # The game rules, without engine or window.
    add_executable(thengine_linkotahti_tests tests/WorldTests.cpp src/World.cpp)
    target_include_directories(thengine_linkotahti_tests PRIVATE src)
    target_compile_features(thengine_linkotahti_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_linkotahti_tests COMMAND thengine_linkotahti_tests)

    # Gesture routing, without a renderer or a physical touchscreen.
    add_executable(thengine_linkotahti_touch_tests tests/TouchControlsTests.cpp src/World.cpp)
    target_include_directories(thengine_linkotahti_touch_tests PRIVATE src ../engine/include)
    target_compile_features(thengine_linkotahti_touch_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_linkotahti_touch_tests COMMAND thengine_linkotahti_touch_tests)

    # Puzzle rules on the engine's physics; no window.
    add_executable(thengine_linkotahti_puzzle_tests tests/PuzzleTests.cpp src/Puzzle.cpp)
    target_include_directories(thengine_linkotahti_puzzle_tests PRIVATE src)
    find_package(Threads REQUIRED)
    target_link_libraries(thengine_linkotahti_puzzle_tests PRIVATE thengine::thengine Threads::Threads)
    target_compile_features(thengine_linkotahti_puzzle_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_linkotahti_puzzle_tests COMMAND thengine_linkotahti_puzzle_tests)
endif()
