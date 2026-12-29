set(SANDBOX_SOURCES
    src/main.cpp
    src/SandboxGame.cpp
    src/states/SandboxState.cpp
    src/states/PostProcessState.cpp
    src/states/layers/SandboxWorldLayer.cpp
    src/states/layers/SandboxHudLayer.cpp
    src/states/layers/PostProcessLayer.cpp
)

add_executable(sandbox ${SANDBOX_SOURCES})

target_include_directories(sandbox
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(sandbox
    PRIVATE
        thengine::thengine
)

target_compile_features(sandbox PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(sandbox PRIVATE /W4)
else()
    target_compile_options(sandbox PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE)
    thengine_add_asset_packs(
        TARGET sandbox
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets_manifest.json"
        PROFILE "${THENGINE_ASSET_PROFILE}"
        OUTPUT_DIR "$<TARGET_FILE_DIR:sandbox>/paks"
        LICENSES_DIR "$<TARGET_FILE_DIR:sandbox>/licenses"
        CLEAN_LOOSE_ASSETS
    )
else()
    # Debug / loose mode: copy assets next to the binary for fast iteration.
    # Engine shaders go first, so a sandbox file with the same name wins.
    add_custom_command(TARGET sandbox POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/../engine/assets
            $<TARGET_FILE_DIR:sandbox>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:sandbox>/assets
        COMMENT "Copying sandbox assets next to executable"
    )
endif()
