# Linkotähti: demo game, and a test project for PAK assets and streamed music.
add_executable(linkotahti src/main.cpp src/World.cpp src/Puzzle.cpp src/Vectors.cpp)
target_link_libraries(linkotahti PRIVATE thengine::thengine)
target_compile_features(linkotahti PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(linkotahti PRIVATE /W4)
else()
    target_compile_options(linkotahti PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE)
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
endif()

if(BUILD_TESTING)
    # The game rules, without engine or window.
    add_executable(thengine_linkotahti_tests tests/WorldTests.cpp src/World.cpp)
    target_include_directories(thengine_linkotahti_tests PRIVATE src)
    target_compile_features(thengine_linkotahti_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_linkotahti_tests COMMAND thengine_linkotahti_tests)

    # Puzzle rules on the engine's physics; no window.
    add_executable(thengine_linkotahti_puzzle_tests tests/PuzzleTests.cpp src/Puzzle.cpp)
    target_include_directories(thengine_linkotahti_puzzle_tests PRIVATE src)
    find_package(Threads REQUIRED)
    target_link_libraries(thengine_linkotahti_puzzle_tests PRIVATE thengine::thengine Threads::Threads)
    target_compile_features(thengine_linkotahti_puzzle_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_linkotahti_puzzle_tests COMMAND thengine_linkotahti_puzzle_tests)
endif()
