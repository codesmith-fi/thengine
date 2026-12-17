set(SANDBOX_SOURCES
    src/main.cpp
    src/SandboxGame.cpp
    src/states/SandboxState.cpp
    src/states/layers/SandboxWorldLayer.cpp
    src/states/layers/SandboxHudLayer.cpp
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

# Sandbox loads assets relative to the process working directory
# ("assets/..."). Copy them next to the binary so running from the
# build tree works without changing CWD.
add_custom_command(TARGET sandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:sandbox>/assets
    COMMENT "Copying sandbox assets next to executable"
)
