# Prefer SDL3/SDL3_image static libraries when available (e.g. MinGW release preset sets this ON).
option(THENGINE_PREFER_SDL_STATIC "Link against SDL3::SDL3-static and SDL3_image::SDL3_image-static if targets exist" OFF)

# Discover a system / CMAKE_PREFIX_PATH SDL3 + SDL3_image install when targets
# are not already provided by a parent project.
if(NOT TARGET SDL3::SDL3 AND NOT TARGET SDL3::SDL3-static)
    find_package(SDL3 REQUIRED)
endif()
if(NOT TARGET SDL3_image::SDL3_image AND NOT TARGET SDL3_image::SDL3_image-static)
    find_package(SDL3_image REQUIRED)
endif()

set(_THENGINE_SDL3_TARGET SDL3::SDL3)
set(_THENGINE_SDL3_IMAGE_TARGET SDL3_image::SDL3_image)
if(THENGINE_PREFER_SDL_STATIC)
    # Must use a matching pair — mixing SDL3-static with SDL3_image-shared
    # fails generate with INTERFACE_SDL3_SHARED disagreement.
    if(TARGET SDL3::SDL3-static AND TARGET SDL3_image::SDL3_image-static)
        set(_THENGINE_SDL3_TARGET SDL3::SDL3-static)
        set(_THENGINE_SDL3_IMAGE_TARGET SDL3_image::SDL3_image-static)
    else()
        message(WARNING
            "THENGINE_PREFER_SDL_STATIC is ON but a static SDL3+SDL3_image pair "
            "is unavailable; linking shared SDL3::SDL3 / SDL3_image::SDL3_image")
    endif()
endif()

set(THENGINE_SOURCES
    src/audio/AudioManager.cpp
    src/audio/MusicLoopStream.cpp
    src/audio/MusicSequencer.cpp
    src/audio/RealtimeMusic.cpp
    src/audio/MusicPitchSequencer.cpp
    src/audio/SynthEffects.cpp
    src/audio/StbVorbis.cpp
    src/core/AudioSystem.cpp
    src/core/ContentManager.cpp
    src/core/Entity.cpp
    src/core/FpsCounter.cpp
    src/core/Game.cpp
    src/core/GameState.cpp
    src/core/GameStateManager.cpp
    src/core/Sound.cpp
    src/core/utils/DiceRoller.cpp
    src/graphics/BasicEffect.cpp
    src/graphics/FullscreenPass.cpp
    src/graphics/ParticleEffect.cpp
    src/graphics/ParticleEmitter.cpp
    src/graphics/ParticleSystem.cpp
    src/graphics/PostProcessBloom.cpp
    src/graphics/Renderer.cpp
    src/graphics/Renderer3D.cpp
    src/graphics/ScreenEffect.cpp
    src/graphics/RenderTarget.cpp
    src/graphics/Shader.cpp
    src/graphics/Sprite.cpp
    src/graphics/SpriteBatch.cpp
    src/graphics/SpriteEffect.cpp
    src/graphics/SpriteFont.cpp
    src/graphics/Texture.cpp
    src/graphics/VectorBatch.cpp
    src/graphics/WireframeProjector3D.cpp
    src/graphics3d/Camera3D.cpp
    src/graphics3d/CubeSphereQuadtree.cpp
    src/graphics3d/Mesh3D.cpp
    src/graphics3d/MeshRenderer3D.cpp
    src/graphics3d/ParticleSystem3D.cpp
    src/graphics3d/Primitives3D.cpp
    src/graphics3d/SkinnedMesh3D.cpp
    src/graphics3d/Starfield3D.cpp
    src/input/Input.cpp
    src/animation/RigidAnimation.cpp
    src/animation/PoseMixer.cpp
    src/animation/AnimationMachine.cpp
    src/animation/InverseKinematics.cpp
    src/animation/SkinnedModel.cpp
    src/math/Matrix4x4.cpp
    src/math/Quaternion.cpp
    src/math/Vector3.cpp
    src/navigation/Pathfinder.cpp
    src/physics/Collision2D.cpp
    src/physics/ParticleFluid2D.cpp
    src/physics/PhysicsBody2D.cpp
    src/physics/SoftBody2D.cpp
    src/physics/WarpGrid.cpp
    src/physics3d/Collision3D.cpp
    src/physics3d/PhysicsWorld3D.cpp
    src/physics3d/RigidBody3D.cpp
    src/ui/NavigableMenu.cpp
    src/ui/UINonModalDialog.cpp
    src/ui/UIToastNotification.cpp
    src/ui/UIRollingNotification.cpp
    src/ui/UIModalTimedNotification.cpp
    src/ui/UIHUDAlert.cpp
    src/ui/UIVectorFrame.cpp
    src/ui/UITextLayout.cpp
    src/ui/UIStatusBanner.cpp
    src/ui/UIComponent.cpp
    src/ui/UIProgressBar.cpp
    src/ui/UIFloatingCallout.cpp
    src/ui/UIAnchoredCallout.cpp
    src/ui/UIButton.cpp
    src/ui/UIManager.cpp
    src/ui/UIWindow.cpp
    src/view/Camera3D.cpp
    src/view/VisibilitySolver.cpp
    src/net/NetStream.cpp
    src/net/NetPacket.cpp
    src/net/UdpSocket.cpp
    src/net/SessionManager.cpp
)

# Standalone SDL-free PAK & VFS library (shared by thengine and AssetPacker CLI).
set(THENGINE_PAK_SOURCES
    src/vfs/PakFormat.cpp
    src/vfs/PakArchive.cpp
    src/vfs/PakWriter.cpp
    src/vfs/VirtualFileSystem.cpp
)

add_library(thengine_pak STATIC ${THENGINE_PAK_SOURCES})
add_library(thengine::pak ALIAS thengine_pak)

target_include_directories(thengine_pak
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_features(thengine_pak PUBLIC cxx_std_20)

if(THENGINE_ZSTD_ACTIVE)
    set(_THENGINE_ZSTD_TARGET "")
    if(TARGET zstd::libzstd_static)
        set(_THENGINE_ZSTD_TARGET zstd::libzstd_static)
    elseif(TARGET libzstd_static)
        set(_THENGINE_ZSTD_TARGET libzstd_static)
    else()
        find_package(zstd QUIET)
        if(TARGET zstd::libzstd_static)
            set(_THENGINE_ZSTD_TARGET zstd::libzstd_static)
        elseif(TARGET zstd::libzstd_shared)
            set(_THENGINE_ZSTD_TARGET zstd::libzstd_shared)
        else()
            find_library(_ZSTD_LIB NAMES zstd libzstd)
            find_path(_ZSTD_INC NAMES zstd.h)
            if(_ZSTD_LIB AND _ZSTD_INC)
                add_library(thengine_system_zstd UNKNOWN IMPORTED)
                set_target_properties(thengine_system_zstd PROPERTIES
                    IMPORTED_LOCATION "${_ZSTD_LIB}"
                    INTERFACE_INCLUDE_DIRECTORIES "${_ZSTD_INC}")
                set(_THENGINE_ZSTD_TARGET thengine_system_zstd)
            else()
                message(FATAL_ERROR
                    "THENGINE_ENABLE_ZSTD=ON but zstd was not found. "
                    "Set THENGINE_FETCH_ZSTD=ON or install libzstd development headers.")
            endif()
        endif()
    endif()

    target_link_libraries(thengine_pak PRIVATE ${_THENGINE_ZSTD_TARGET})
    target_compile_definitions(thengine_pak PRIVATE THENGINE_HAS_ZSTD=1)
endif()

if(MSVC)
    target_compile_options(thengine_pak PRIVATE /W4)
else()
    target_compile_options(thengine_pak PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(thengine STATIC ${THENGINE_SOURCES})
add_library(thengine::thengine ALIAS thengine)

# Shaders listed here are recompiled when their source changes. Games that copy
# the assets should depend on thengine_shaders.
include(../cmake/ThengineShaders.cmake)
thengine_compile_shaders(thengine_shaders "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    shaders/screen_effect.frag)
add_dependencies(thengine thengine_shaders)

target_include_directories(thengine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Keep SDL3 backend details private: dependents link against SDL3 transitively
# without inheriting SDL3 include directories, preventing direct #include <SDL3/...>.
target_link_libraries(thengine
    PUBLIC
        thengine::pak
    PRIVATE
        ${_THENGINE_SDL3_TARGET}
        ${_THENGINE_SDL3_IMAGE_TARGET}
    INTERFACE
        $<LINK_ONLY:${_THENGINE_SDL3_TARGET}>
        $<LINK_ONLY:${_THENGINE_SDL3_IMAGE_TARGET}>
)

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE)
    target_compile_definitions(thengine PRIVATE THENGINE_DEFAULT_PAK_ONLY=1)
endif()

target_compile_features(thengine PUBLIC cxx_std_20)

if(WIN32)
    target_link_libraries(thengine PRIVATE ws2_32)
endif()

if(MSVC)
    target_compile_options(thengine PRIVATE /W4)
else()
    target_compile_options(thengine PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Headless 3D math / camera / procedural geometry test suite
if(BUILD_TESTING)
    add_executable(thengine_synth_tests tests/SynthTests.cpp)
    target_link_libraries(thengine_synth_tests PRIVATE thengine)
    add_test(NAME thengine_synth_tests COMMAND thengine_synth_tests)

    add_executable(thengine_synth_effects_tests tests/SynthEffectsTests.cpp)
    target_link_libraries(thengine_synth_effects_tests PRIVATE thengine)
    add_test(NAME thengine_synth_effects_tests COMMAND thengine_synth_effects_tests)

    add_executable(thengine_music_sequencer_tests tests/MusicSequencerTests.cpp)
    target_include_directories(thengine_music_sequencer_tests PRIVATE src)
    target_link_libraries(thengine_music_sequencer_tests PRIVATE thengine ${_THENGINE_SDL3_TARGET})
    add_test(NAME thengine_music_sequencer_tests COMMAND thengine_music_sequencer_tests)
    set_tests_properties(thengine_music_sequencer_tests PROPERTIES ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")

    add_executable(thengine_realtime_music_tests tests/RealtimeMusicTests.cpp)
    target_include_directories(thengine_realtime_music_tests PRIVATE src)
    target_link_libraries(thengine_realtime_music_tests PRIVATE thengine)
    add_test(NAME thengine_realtime_music_tests COMMAND thengine_realtime_music_tests)
    set_tests_properties(thengine_realtime_music_tests PROPERTIES ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")

    add_executable(thengine_audio_manager_tests tests/AudioManagerTests.cpp)
    target_link_libraries(thengine_audio_manager_tests PRIVATE thengine)
    add_test(NAME thengine_audio_manager_tests COMMAND thengine_audio_manager_tests)
    set_tests_properties(thengine_audio_manager_tests PROPERTIES
        SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")

    add_executable(thengine_font_atlas_tests tests/FontAtlasTests.cpp)
    target_link_libraries(thengine_font_atlas_tests PRIVATE thengine)
    add_test(NAME thengine_font_atlas_tests COMMAND thengine_font_atlas_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../sandbox/assets/fonts/DejaVuSansMono.ttf")

    add_executable(thengine_skin_tests tests/SkinnedModelTests.cpp)
    target_link_libraries(thengine_skin_tests PRIVATE thengine)
    target_compile_features(thengine_skin_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_skin_tests COMMAND thengine_skin_tests "${CMAKE_CURRENT_SOURCE_DIR}/../animbox/assets")

    add_executable(thengine_machine_tests tests/AnimationMachineTests.cpp)
    target_link_libraries(thengine_machine_tests PRIVATE thengine)
    target_compile_features(thengine_machine_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_machine_tests COMMAND thengine_machine_tests)

    add_executable(thengine_mixer_tests tests/PoseMixerTests.cpp)
    target_link_libraries(thengine_mixer_tests PRIVATE thengine)
    target_compile_features(thengine_mixer_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_mixer_tests COMMAND thengine_mixer_tests)

    add_executable(thengine_ik_tests tests/IKTests.cpp)
    target_link_libraries(thengine_ik_tests PRIVATE thengine)
    target_compile_features(thengine_ik_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_ik_tests COMMAND thengine_ik_tests)

    add_executable(thengine_animation_tests tests/RigidAnimationTests.cpp)
    target_link_libraries(thengine_animation_tests PRIVATE thengine)
    target_compile_features(thengine_animation_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_animation_tests COMMAND thengine_animation_tests)

    add_executable(thengine_input_tests tests/InputTests.cpp)
    target_link_libraries(thengine_input_tests PRIVATE thengine ${_THENGINE_SDL3_TARGET})
    target_compile_features(thengine_input_tests PRIVATE cxx_std_20)
    add_test(NAME thengine_input_tests COMMAND thengine_input_tests)

    # Renders offscreen and reads pixels back; skipped without a GPU device.
    add_executable(thengine_fullscreen_pass_tests tests/FullscreenPassTests.cpp)
    target_include_directories(thengine_fullscreen_pass_tests PRIVATE src)
    target_link_libraries(thengine_fullscreen_pass_tests PRIVATE thengine ${_THENGINE_SDL3_TARGET})
    add_custom_command(TARGET thengine_fullscreen_pass_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:thengine_fullscreen_pass_tests>/assets
        COMMENT "Copying engine assets next to the fullscreen pass tests")
    add_test(NAME thengine_fullscreen_pass_tests COMMAND thengine_fullscreen_pass_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/shaders/fullscreen_test.frag")
    set_tests_properties(thengine_fullscreen_pass_tests PROPERTIES
        SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")

    add_executable(thengine_3d_tests
        tests/Graphics3DTests.cpp
        tests/Physics3DTests.cpp
    )
    target_link_libraries(thengine_3d_tests PRIVATE thengine)
    target_compile_features(thengine_3d_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(thengine_3d_tests PRIVATE /W4)
    else()
        target_compile_options(thengine_3d_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME thengine_3d_tests
        COMMAND thengine_3d_tests
    )

    add_executable(thengine_planetary_terrain_lod_tests
        tests/PlanetaryTerrainLodTests.cpp
    )
    target_link_libraries(thengine_planetary_terrain_lod_tests PRIVATE thengine)
    target_compile_features(thengine_planetary_terrain_lod_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(thengine_planetary_terrain_lod_tests PRIVATE /W4)
    else()
        target_compile_options(thengine_planetary_terrain_lod_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME thengine_planetary_terrain_lod_tests
        COMMAND thengine_planetary_terrain_lod_tests
    )

    add_executable(thengine_ui_layout_tests
        tests/UITextLayoutTests.cpp
    )
    target_link_libraries(thengine_ui_layout_tests PRIVATE thengine)
    target_compile_features(thengine_ui_layout_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(thengine_ui_layout_tests PRIVATE /W4)
    else()
        target_compile_options(thengine_ui_layout_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME thengine_ui_layout_tests
        COMMAND thengine_ui_layout_tests
    )

    add_executable(thengine_net_tests
        tests/NetLayerTests.cpp
    )
    target_link_libraries(thengine_net_tests PRIVATE thengine)
    target_compile_features(thengine_net_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(thengine_net_tests PRIVATE /W4)
    else()
        target_compile_options(thengine_net_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME thengine_net_tests
        COMMAND thengine_net_tests
    )

    add_executable(thengine_pak_vfs_tests
        tests/PakVfsTests.cpp
    )
    target_include_directories(thengine_pak_vfs_tests PRIVATE src)
    target_link_libraries(thengine_pak_vfs_tests
        PRIVATE
            thengine
            ${_THENGINE_SDL3_TARGET}
            ${_THENGINE_SDL3_IMAGE_TARGET}
    )
    target_compile_features(thengine_pak_vfs_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(thengine_pak_vfs_tests PRIVATE /W4)
    else()
        target_compile_options(thengine_pak_vfs_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    set(_pak_test_packer "")
    if(THENGINE_ASSET_PACKER_EXECUTABLE)
        set(_pak_test_packer "${THENGINE_ASSET_PACKER_EXECUTABLE}")
    elseif(TARGET thengine_asset_packer OR (THENGINE_BUILD_TOOLS AND THENGINE_PAK_TOOLING AND NOT CMAKE_CROSSCOMPILING))
        set(_pak_test_packer "$<TARGET_FILE:thengine_asset_packer>")
    endif()
    set(_pak_test_ogg "${CMAKE_CURRENT_SOURCE_DIR}/tests/assets/test_tone.ogg")
    add_test(
        NAME thengine_pak_vfs_tests
        COMMAND thengine_pak_vfs_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/../sandbox/assets/player.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/../sandbox/assets/fonts/DejaVuSansMono.ttf"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders/basic.vert.spv"
            "${_pak_test_ogg}"
            "${_pak_test_packer}"
    )
    set_tests_properties(thengine_pak_vfs_tests PROPERTIES
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
    )
endif()
