# Öttiäiset: a sandbox of critters that evolve by natural selection.
add_executable(ottiaiset src/main.cpp src/Ecosystem.cpp src/CritterArt.cpp src/Rig.cpp src/View3D.cpp src/Terrarium.cpp src/TerrariumStorage.cpp)
target_link_libraries(ottiaiset PRIVATE thengine::thengine)
target_compile_features(ottiaiset PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(ottiaiset PRIVATE /W4)
else()
    target_compile_options(ottiaiset PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE AND NOT EMSCRIPTEN)
    thengine_add_asset_packs(
        TARGET ottiaiset
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets_manifest.json"
        PROFILE "${THENGINE_ASSET_PROFILE}"
        OUTPUT_DIR "$<TARGET_FILE_DIR:ottiaiset>/paks"
        LICENSES_DIR "$<TARGET_FILE_DIR:ottiaiset>/licenses"
        CLEAN_LOOSE_ASSETS
    )
else()
    add_custom_target(ottiaiset_assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/../engine/assets
            $<TARGET_FILE_DIR:ottiaiset>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:ottiaiset>/assets
        VERBATIM
    )
    add_dependencies(ottiaiset ottiaiset_assets)
    if(EMSCRIPTEN)
        add_custom_command(TARGET ottiaiset_assets POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/../engine/assets_web $<TARGET_FILE_DIR:ottiaiset>/assets
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/assets_web $<TARGET_FILE_DIR:ottiaiset>/assets
            VERBATIM)
    endif()
endif()

if(EMSCRIPTEN)
    set_target_properties(ottiaiset PROPERTIES SUFFIX ".html"
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html")
    target_link_options(ottiaiset PRIVATE
        -sASYNCIFY -sASYNCIFY_STACK_SIZE=65536 -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=1MB
        "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        "SHELL:--preload-file $<TARGET_FILE_DIR:ottiaiset>/assets@/assets")
endif()

if(BUILD_TESTING)
    # The world alone, without engine or window.
    add_executable(thengine_ottiaiset_tests tests/EcosystemTests.cpp src/Ecosystem.cpp)
    target_include_directories(thengine_ottiaiset_tests PRIVATE src)
    target_compile_features(thengine_ottiaiset_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_ottiaiset_tests COMMAND thengine_ottiaiset_tests)

    add_executable(thengine_ottiaiset_terrarium_tests tests/TerrariumTests.cpp src/Ecosystem.cpp src/Terrarium.cpp src/TerrariumStorage.cpp)
    target_include_directories(thengine_ottiaiset_terrarium_tests PRIVATE src)
    target_compile_features(thengine_ottiaiset_terrarium_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_ottiaiset_terrarium_tests COMMAND thengine_ottiaiset_terrarium_tests)

    # The skeletons the genes build; engine math and IK, no window.
    add_executable(thengine_ottiaiset_rig_tests tests/RigTests.cpp src/Rig.cpp)
    target_include_directories(thengine_ottiaiset_rig_tests PRIVATE src)
    target_link_libraries(thengine_ottiaiset_rig_tests PRIVATE thengine::thengine)
    target_compile_features(thengine_ottiaiset_rig_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_ottiaiset_rig_tests COMMAND thengine_ottiaiset_rig_tests)

    add_executable(thengine_ottiaiset_touch_tests tests/TouchNavigationTests.cpp)
    target_include_directories(thengine_ottiaiset_touch_tests PRIVATE src ../engine/include)
    target_link_libraries(thengine_ottiaiset_touch_tests PRIVATE thengine::thengine)
    target_compile_features(thengine_ottiaiset_touch_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_ottiaiset_touch_tests COMMAND thengine_ottiaiset_touch_tests)
endif()
