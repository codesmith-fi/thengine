add_executable(animbox src/main.cpp)
target_link_libraries(animbox PRIVATE thengine::thengine)
target_compile_features(animbox PRIVATE cxx_std_20)

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE)
    thengine_add_asset_packs(
        TARGET animbox
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets_manifest.json"
        PROFILE "${THENGINE_ASSET_PROFILE}"
        OUTPUT_DIR "$<TARGET_FILE_DIR:animbox>/paks"
        LICENSES_DIR "$<TARGET_FILE_DIR:animbox>/licenses"
        CLEAN_LOOSE_ASSETS
    )
    if(BUILD_TESTING)
        # The packed models with their buffers and textures.
        add_test(NAME animbox_pak_model_tests COMMAND thengine_skin_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:animbox>/paks/core.pak")
    endif()
else()
    add_custom_command(TARGET animbox POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/../engine/assets
            $<TARGET_FILE_DIR:animbox>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:animbox>/assets
    )
endif()

if(BUILD_TESTING)
    add_executable(animbox_turret_tests tests/TurretTests.cpp)
    target_link_libraries(animbox_turret_tests PRIVATE thengine::thengine)
    target_compile_features(animbox_turret_tests PRIVATE cxx_std_20)
    add_test(NAME animbox_turret_tests COMMAND animbox_turret_tests)
endif()

if(BUILD_TESTING)
    add_executable(animbox_gear_tests tests/GearTests.cpp)
    target_link_libraries(animbox_gear_tests PRIVATE thengine::thengine)
    target_compile_features(animbox_gear_tests PRIVATE cxx_std_20)
    add_test(NAME animbox_gear_tests COMMAND animbox_gear_tests)
endif()
