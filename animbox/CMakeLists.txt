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
