# Create the executable
add_executable(thesandbox 
    src/main.cpp 
    src/SandboxGame.cpp
    src/states/SandboxState.cpp
    src/states/layers/SandboxWorldLayer.cpp
    src/states/layers/SandboxHudLayer.cpp
)

# Link to your custom engine
target_link_libraries(thesandbox PRIVATE thengine)

# Add include directory
target_include_directories(thesandbox PRIVATE src)

# Copy assets to build directory on every build (runs on every build invocation)
add_custom_target(copy_sandbox_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/assets
    ${CMAKE_BINARY_DIR}/bin/assets
)
add_dependencies(thesandbox copy_sandbox_assets)
