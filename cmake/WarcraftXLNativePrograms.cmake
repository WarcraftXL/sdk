# SPDX-License-Identifier: GPL-3.0-or-later
# wxl_add_native_programs(): an extension's native programs (wxl.gxnative, run by the Vulkan renderer) compiled by DXC
# to SPIR-V when the extension builds.

include_guard(GLOBAL)

set(WXL_NATIVE_PROGRAMS ON CACHE BOOL "Build the extensions' native programs (shaders/native/*.hlsl) to SPIR-V with DXC")
set(WXL_DXC "" CACHE FILEPATH "DXC with its SPIR-V back end (the Vulkan SDK's); found on VULKAN_SDK or PATH when empty")
set(WXL_SPIRV_VAL "" CACHE FILEPATH "spirv-val (the Vulkan SDK's); found on VULKAN_SDK or PATH when empty")

# wxl_add_native_programs(<target> NAME <extension> DIR <folder> [DEPENDS <file>...]): every <folder>/<n>.hlsl becomes
# <build>/Extensions/<extension>/shaders/<n>.spv (a pixel program, entry PsMain) or <n>.cs.spv (a compute program,
# entry CsMain), SM 6.6 for Vulkan 1.3, built with <target>, installed beside its DLL and copied to CLIENT_PATH when set.
# The renderer finds one by "<extension>/<n>". The *.hlsli of the folder and the DEPENDS files are included, never built
# alone. spirv-val, when found, checks each file as a test. Without DXC, or with WXL_NATIVE_PROGRAMS off, nothing is
# built: the extension runs without its native passes.
function(wxl_add_native_programs target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "NAME;DIR" "DEPENDS")
    if(arg_UNPARSED_ARGUMENTS OR NOT arg_NAME OR NOT arg_DIR)
        message(FATAL_ERROR "wxl_add_native_programs(${target} NAME <extension> DIR <folder> [DEPENDS <file>...])")
    endif()
    if(NOT WXL_NATIVE_PROGRAMS)
        return()
    endif()
    if(NOT WXL_DXC)
        find_program(_wxl_dxc NAMES dxc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin")
        if(_wxl_dxc)
            set(WXL_DXC "${_wxl_dxc}" CACHE FILEPATH "" FORCE)
        endif()
    endif()
    if(NOT WXL_DXC)
        message(STATUS "${arg_NAME}: no DXC (WXL_DXC, VULKAN_SDK or PATH), native programs not built")
        return()
    endif()
    if(NOT WXL_SPIRV_VAL)
        find_program(_wxl_spirv_val NAMES spirv-val HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin")
        if(_wxl_spirv_val)
            set(WXL_SPIRV_VAL "${_wxl_spirv_val}" CACHE FILEPATH "" FORCE)
        endif()
    endif()

    get_filename_component(dir "${arg_DIR}" ABSOLUTE)
    set(out_dir "${CMAKE_BINARY_DIR}/Extensions/${arg_NAME}/shaders")
    file(GLOB sources CONFIGURE_DEPENDS "${dir}/*.hlsl")
    file(GLOB includes CONFIGURE_DEPENDS "${dir}/*.hlsli")
    set(outputs "")
    foreach(source IN LISTS sources)
        get_filename_component(stem "${source}" NAME_WE)
        file(READ "${source}" text)
        if(text MATCHES "(^|[^A-Za-z0-9_])CsMain[ \t]*\\(")
            set(output "${out_dir}/${stem}.cs.spv")
            set(profile cs_6_6)
            set(entry CsMain)
        else()
            set(output "${out_dir}/${stem}.spv")
            set(profile ps_6_6)
            set(entry PsMain)
        endif()
        add_custom_command(OUTPUT "${output}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${out_dir}"
            COMMAND "${WXL_DXC}" -spirv -fspv-target-env=vulkan1.3 -HV 2021 -Zpr -O3 -WX -T ${profile} -E ${entry}
                    -Fo "${output}" "${source}"
            DEPENDS "${source}" ${includes} ${arg_DEPENDS}
            COMMENT "${arg_NAME} native program ${stem} (DXC, SPIR-V, ${entry})"
            VERBATIM)
        list(APPEND outputs "${output}")
        if(WXL_SPIRV_VAL)
            add_test(NAME ${arg_NAME}-native-${stem}-spirv-val
                     COMMAND "${WXL_SPIRV_VAL}" --target-env vulkan1.3 "${output}")
        endif()
    endforeach()
    if(NOT outputs)
        return()
    endif()

    add_custom_target(${target}-native-programs ALL DEPENDS ${outputs})
    add_dependencies(${target} ${target}-native-programs)
    install(FILES ${outputs} DESTINATION "Extensions/${arg_NAME}/shaders")
    if(CLIENT_PATH)
        add_custom_command(TARGET ${target}-native-programs POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CLIENT_PATH}/Extensions/${arg_NAME}/shaders"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${outputs} "${CLIENT_PATH}/Extensions/${arg_NAME}/shaders/"
            COMMENT "Deploy ${arg_NAME} native programs -> ${CLIENT_PATH}/Extensions/${arg_NAME}/shaders")
    endif()
endfunction()
