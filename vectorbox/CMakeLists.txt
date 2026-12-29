set(VECTORBOX_SOURCES
    src/main.cpp
    src/VectorboxGame.cpp
    src/PlayerShip.cpp
    src/model/DungeonMap.cpp
    src/model/SpaceRogueModel.cpp
    src/model/SignalHackingModel.cpp
    src/model/HourglassModel.cpp
    src/states/VectorboxState.cpp
    src/states/DreamBlastState.cpp
    src/states/SpaceRogueState.cpp
    src/states/layers/ClearLayer.cpp
    src/states/layers/HudLayer.cpp
    src/states/layers/VectorLayer.cpp
    src/states/layers/DreamBlastClearLayer.cpp
    src/states/layers/DreamBlastHudLayer.cpp
    src/states/layers/BubbleLayer.cpp
    src/states/layers/SpaceRogueLayer.cpp
    src/states/layers/SpaceRogueHudLayer.cpp
    src/states/layers/SignalHackingOverlay.cpp
)

add_executable(vectorbox ${VECTORBOX_SOURCES})

target_include_directories(vectorbox
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(vectorbox
    PRIVATE
        thengine::thengine
)

target_compile_features(vectorbox PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(vectorbox PRIVATE /W4)
else()
    target_compile_options(vectorbox PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE)
    thengine_add_asset_packs(
        TARGET vectorbox
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets_manifest.json"
        PROFILE "${THENGINE_ASSET_PROFILE}"
        OUTPUT_DIR "$<TARGET_FILE_DIR:vectorbox>/paks"
        LICENSES_DIR "$<TARGET_FILE_DIR:vectorbox>/licenses"
        CLEAN_LOOSE_ASSETS
    )
else()
    # Debug / loose mode: copy assets next to the binary for fast iteration.
    add_custom_command(TARGET vectorbox POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:vectorbox>/assets
        COMMENT "Copying vectorbox assets next to executable"
    )
endif()
