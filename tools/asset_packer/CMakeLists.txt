add_executable(thengine_asset_packer main.cpp)
add_executable(thengine::asset_packer ALIAS thengine_asset_packer)

target_link_libraries(thengine_asset_packer
    PRIVATE
        thengine::pak
)

target_compile_features(thengine_asset_packer PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(thengine_asset_packer PRIVATE /W4)
else()
    target_compile_options(thengine_asset_packer PRIVATE -Wall -Wextra -Wpedantic)
endif()
