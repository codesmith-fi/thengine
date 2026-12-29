include_guard(GLOBAL)

# The thengine source tree, for "@thengine" in asset manifests.
set(_THENGINE_ASSETS_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." CACHE INTERNAL "")

# Allow cross-compilation builds (e.g. Linux -> Windows MinGW) to provide a
# host-native thengine_asset_packer executable.
set(THENGINE_ASSET_PACKER_EXECUTABLE "" CACHE FILEPATH
    "Path to host-native thengine_asset_packer executable (for cross-compilation)")

function(thengine_add_asset_packs)
    set(options CLEAN_LOOSE_ASSETS)
    set(oneValueArgs TARGET MANIFEST PROFILE OUTPUT_DIR LICENSES_DIR BASE_DIR)
    cmake_parse_arguments(ARG "${options}" "${oneValueArgs}" "" ${ARGN})

    if(NOT ARG_TARGET)
        message(FATAL_ERROR "thengine_add_asset_packs: TARGET is required")
    endif()
    if(NOT ARG_MANIFEST)
        message(FATAL_ERROR "thengine_add_asset_packs: MANIFEST is required")
    endif()
    if(NOT ARG_PROFILE)
        set(ARG_PROFILE "full")
    endif()
    if(NOT ARG_OUTPUT_DIR)
        set(ARG_OUTPUT_DIR "$<TARGET_FILE_DIR:${ARG_TARGET}>/paks")
    endif()

    if(THENGINE_ASSET_PACKER_EXECUTABLE)
        set(_packer_cmd "${THENGINE_ASSET_PACKER_EXECUTABLE}")
        set(_packer_dep "")
    elseif(TARGET thengine::asset_packer)
        if(CMAKE_CROSSCOMPILING)
            message(FATAL_ERROR
                "Cross-compiling with PAK assets requires -DTHENGINE_ASSET_PACKER_EXECUTABLE="
                "/path/to/host/thengine_asset_packer (cannot run cross-compiled binary on host).")
        endif()
        set(_packer_cmd "$<TARGET_FILE:thengine::asset_packer>")
        set(_packer_dep thengine::asset_packer)
    else()
        message(FATAL_ERROR
            "thengine_add_asset_packs: thengine::asset_packer target not found and "
            "THENGINE_ASSET_PACKER_EXECUTABLE is not set.")
    endif()

    set(_cmd
        "${_packer_cmd}"
        --manifest "${ARG_MANIFEST}"
        --profile "${ARG_PROFILE}"
        --output-dir "${ARG_OUTPUT_DIR}"
        --thengine-dir "${_THENGINE_ASSETS_ROOT}"
    )
    if(ARG_LICENSES_DIR)
        list(APPEND _cmd --licenses-dir "${ARG_LICENSES_DIR}")
    endif()
    if(ARG_BASE_DIR)
        list(APPEND _cmd --base-dir "${ARG_BASE_DIR}")
    endif()

    set(_clean "")
    if(ARG_CLEAN_LOOSE_ASSETS)
        set(_clean COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:${ARG_TARGET}>/assets")
    endif()

    # A target of its own, not POST_BUILD: POST_BUILD runs only when the game
    # relinks, so an edited asset would leave the old packs in place.
    set(_pack_target ${ARG_TARGET}_asset_packs)
    add_custom_target(${_pack_target}
        ${_clean}
        COMMAND ${_cmd}
        COMMENT "Packing ${ARG_TARGET} assets (profile=${ARG_PROFILE}) into ${ARG_OUTPUT_DIR}"
        VERBATIM
    )
    if(_packer_dep)
        add_dependencies(${_pack_target} ${_packer_dep})
    endif()
    add_dependencies(${ARG_TARGET} ${_pack_target})
endfunction()
