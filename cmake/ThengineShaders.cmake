# Compiles GLSL shaders to the formats the engine loads, when their source
# changes: SPIR-V (.spv), WGSL (.wgsl, web) and DXIL (.dxil, Direct3D 12).
#
# The compiled files are checked in and games copy them from the source tree, so
# they are written there. A format whose tools are missing keeps the checked-in
# file, with a warning at configure time.
#
#   SPIR-V  glslangValidator
#   WGSL    glslangValidator, naga (cargo install naga-cli), Python 3
#   DXIL    spirv-cross and dxc, on top of SPIR-V

option(THENGINE_COMPILE_SHADERS "Recompile changed shaders when building" ON)

set(_THENGINE_SHADER_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

# thengine_compile_shaders(<target> <assets dir> <shader path under it>...)
function(thengine_compile_shaders target assets)
    if(NOT THENGINE_COMPILE_SHADERS)
        return()
    endif()
    # Host tools, also when cross compiling.
    find_program(THENGINE_GLSLANG glslangValidator NO_CMAKE_FIND_ROOT_PATH)
    find_program(THENGINE_NAGA naga HINTS "$ENV{HOME}/.cargo/bin" NO_CMAKE_FIND_ROOT_PATH)
    find_program(THENGINE_PYTHON NAMES python3 python NO_CMAKE_FIND_ROOT_PATH)
    find_program(THENGINE_SPIRV_CROSS spirv-cross NO_CMAKE_FIND_ROOT_PATH)
    find_program(THENGINE_DXC dxc NO_CMAKE_FIND_ROOT_PATH)

    set(stamps)
    set(missing)
    foreach(shader IN LISTS ARGN)
        set(source "${assets}/${shader}")
        string(MAKE_C_IDENTIFIER "${shader}" id)
        set(stamp "${CMAKE_CURRENT_BINARY_DIR}/shader_stamps/${id}")

        if(THENGINE_GLSLANG)
            add_custom_command(OUTPUT "${stamp}.spv"
                COMMAND "${THENGINE_GLSLANG}" -V "${source}" -o "${source}.spv"
                COMMAND ${CMAKE_COMMAND} -E touch "${stamp}.spv"
                DEPENDS "${source}"
                COMMENT "Compiling ${shader} to SPIR-V"
                VERBATIM)
            list(APPEND stamps "${stamp}.spv")
        else()
            list(APPEND missing SPIR-V)
        endif()

        if(THENGINE_GLSLANG AND THENGINE_NAGA AND THENGINE_PYTHON)
            add_custom_command(OUTPUT "${stamp}.wgsl"
                COMMAND ${CMAKE_COMMAND} -E env "NAGA=${THENGINE_NAGA}"
                    "${THENGINE_PYTHON}" -B "${_THENGINE_SHADER_ROOT}/tools/build_wgsl.py" "${source}"
                COMMAND ${CMAKE_COMMAND} -E touch "${stamp}.wgsl"
                DEPENDS "${source}" "${_THENGINE_SHADER_ROOT}/tools/build_wgsl.py"
                COMMENT "Compiling ${shader} to WGSL"
                VERBATIM)
            list(APPEND stamps "${stamp}.wgsl")
        else()
            list(APPEND missing WGSL)
        endif()

        if(THENGINE_GLSLANG AND THENGINE_SPIRV_CROSS AND THENGINE_DXC)
            if(shader MATCHES "\\.vert$")
                set(profile vs_6_0)
            else()
                set(profile ps_6_0)
            endif()
            add_custom_command(OUTPUT "${stamp}.dxil"
                COMMAND "${THENGINE_SPIRV_CROSS}" "${source}.spv" --hlsl --shader-model 60
                    --output "${stamp}.hlsl"
                COMMAND "${THENGINE_DXC}" -T ${profile} -E main -Fo "${source}.dxil" "${stamp}.hlsl"
                COMMAND ${CMAKE_COMMAND} -E touch "${stamp}.dxil"
                DEPENDS "${source}" "${stamp}.spv"
                COMMENT "Compiling ${shader} to DXIL"
                VERBATIM)
            list(APPEND stamps "${stamp}.dxil")
        else()
            list(APPEND missing DXIL)
        endif()
    endforeach()

    if(missing)
        list(REMOVE_DUPLICATES missing)
        list(JOIN missing ", " missing)
        message(WARNING
            "thengine: no tools to compile ${missing} shaders; checked-in files are used, "
            "which are stale or absent if a shader has changed.")
    endif()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shader_stamps")
    add_custom_target(${target} DEPENDS ${stamps})
endfunction()
