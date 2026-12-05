# SPDX-License-Identifier: GPL-3.0-or-later
# wxl_add_extension(): build an extension DLL with its manifest; wxl_embed_text(): a text file as a constant of the
# program; the test helpers are in WarcraftXLTests.cmake, the native programs in WarcraftXLNativePrograms.cmake.

include_guard(GLOBAL)

# The settings and ABI tools and the fake host: beside this file once installed, in the source tree otherwise.
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/settings/settings.lua")
    set(_WXL_SETTINGS_TOOL "${CMAKE_CURRENT_LIST_DIR}/settings/settings.lua" CACHE INTERNAL "")
    set(_WXL_SDK_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/../../../include" CACHE INTERNAL "")
    set(_WXL_FAKE_HOST_DIR "${CMAKE_CURRENT_LIST_DIR}/fake-host" CACHE INTERNAL "")
    set(_WXL_ABI_TOOL "${CMAKE_CURRENT_LIST_DIR}/abi/abi_lock.lua" CACHE INTERNAL "")
else()
    set(_WXL_SETTINGS_TOOL "${CMAKE_CURRENT_LIST_DIR}/../tools/settings/settings.lua" CACHE INTERNAL "")
    set(_WXL_SDK_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/../include" CACHE INTERNAL "")
    set(_WXL_FAKE_HOST_DIR "${CMAKE_CURRENT_LIST_DIR}/../tools/fake-host" CACHE INTERNAL "")
    set(_WXL_ABI_TOOL "${CMAKE_CURRENT_LIST_DIR}/../tools/abi/abi_lock.lua" CACHE INTERNAL "")
endif()

# The options of everything built on the SDK: SSE2 floats, whatever x87 precision the client sets for
# Direct3D; with clang for mingw-w64, the MSVC keywords (__declspec, conventions on pointers) and the
# __asm blocks the headers use.
function(wxl_compile_options out)
    if(MSVC)
        set(${out} /arch:SSE2 PARENT_SCOPE)
    elseif(MINGW)
        set(${out} -msse2 -mfpmath=sse -fms-extensions -fasm-blocks PARENT_SCOPE)
    else()
        set(${out} -msse2 -mfpmath=sse PARENT_SCOPE)
    endif()
endfunction()

# The link options of everything built on the SDK: with mingw-w64, the C++ runtime linked in, since the
# client ships none of its DLLs.
function(wxl_link_options out)
    if(MINGW)
        set(${out} -static PARENT_SCOPE)
    else()
        set(${out} "" PARENT_SCOPE)
    endif()
endfunction()

# _wxl_find_libclang(<out>): the libclang the settings tool loads, a host library. The WXL_LIBCLANG
# environment variable, else the WXL_LIBCLANG cache entry, found once among versions 23 down to 17:
# beside each clang and llvm-config on the PATH first, then in the host's library folders. <out> is
# empty when there is none.
function(_wxl_find_libclang out)
    if(NOT "$ENV{WXL_LIBCLANG}" STREQUAL "")
        set(${out} "$ENV{WXL_LIBCLANG}" PARENT_SCOPE)
        return()
    endif()
    if(NOT WXL_LIBCLANG)
        set(versions 23 22 21 20 19 18 17)
        set(names clang libclang)
        set(hints "")
        foreach(version IN ITEMS "" ${versions})
            set(suffix "")
            if(version)
                set(suffix "-${version}")
                list(APPEND names clang-${version})
            endif()
            find_program(_WXL_CLANG_FOR_LIBCLANG NAMES clang${suffix} NO_CMAKE_FIND_ROOT_PATH)
            if(_WXL_CLANG_FOR_LIBCLANG)
                get_filename_component(dir "${_WXL_CLANG_FOR_LIBCLANG}" REALPATH)
                get_filename_component(dir "${dir}" DIRECTORY)
                list(APPEND hints "${dir}" "${dir}/../lib" "${dir}/../lib64")
            endif()
            unset(_WXL_CLANG_FOR_LIBCLANG CACHE)
            find_program(_WXL_LLVM_CONFIG NAMES llvm-config${suffix} NO_CMAKE_FIND_ROOT_PATH)
            if(_WXL_LLVM_CONFIG)
                execute_process(COMMAND "${_WXL_LLVM_CONFIG}" --libdir OUTPUT_VARIABLE dir
                                OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE status)
                if(status EQUAL 0 AND dir)
                    list(APPEND hints "${dir}")
                endif()
            endif()
            unset(_WXL_LLVM_CONFIG CACHE)
        endforeach()
        list(REMOVE_DUPLICATES hints)
        # The host's library names, not the target's: a Windows target looks for .lib and .dll.a files.
        if(CMAKE_HOST_WIN32)
            set(CMAKE_FIND_LIBRARY_PREFIXES "" lib)
            set(CMAKE_FIND_LIBRARY_SUFFIXES .dll)
        elseif(CMAKE_HOST_APPLE)
            set(CMAKE_FIND_LIBRARY_PREFIXES lib)
            set(CMAKE_FIND_LIBRARY_SUFFIXES .dylib)
        else()
            set(CMAKE_FIND_LIBRARY_PREFIXES lib)
            set(CMAKE_FIND_LIBRARY_SUFFIXES .so)
            foreach(version IN LISTS versions)
                list(APPEND CMAKE_FIND_LIBRARY_SUFFIXES .so.${version} .so.${version}.1)
            endforeach()
            list(APPEND CMAKE_FIND_LIBRARY_SUFFIXES .so.1)
        endif()
        # A Windows target turns off the lib64 search, so the host's library folders are named too.
        set(paths "")
        if(CMAKE_HOST_UNIX AND NOT CMAKE_HOST_APPLE)
            foreach(version IN LISTS versions)
                list(APPEND paths "/usr/lib/llvm-${version}/lib")
            endforeach()
            list(APPEND paths /usr/lib64 /usr/lib /usr/local/lib64 /usr/local/lib)
        endif()
        find_library(WXL_LIBCLANG NAMES ${names} NAMES_PER_DIR HINTS ${hints} PATHS ${paths}
                     NO_CMAKE_FIND_ROOT_PATH DOC "libclang, for the settings tool")
    endif()
    if(WXL_LIBCLANG)
        set(${out} "${WXL_LIBCLANG}" PARENT_SCOPE)
    else()
        set(${out} "" PARENT_SCOPE)
    endif()
endfunction()

# _wxl_settings_target_args(<out>): the settings tool's options that parse a header as the C++ compiler
# of the build does. --target: CMAKE_CXX_COMPILER_TARGET, else the compiler's: MSVC's by pointer size,
# clang's from -print-target-triple, a GNU compiler for Windows by pointer size; none for a GNU compiler
# of another system, which parses for the host. With a target, the compiler's sysroot and system include
# folders: the folders before its builtin headers as --isystem, the folders after them as --idirafter;
# the builtin headers themselves are libclang's own.
function(_wxl_settings_target_args out)
    get_property(known GLOBAL PROPERTY _WXL_SETTINGS_TARGET_ARGS SET)
    if(known)
        get_property(args GLOBAL PROPERTY _WXL_SETTINGS_TARGET_ARGS)
        set(${out} "${args}" PARENT_SCOPE)
        return()
    endif()
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(arch i686)
    else()
        set(arch x86_64)
    endif()
    set(triple "${CMAKE_CXX_COMPILER_TARGET}")
    if(NOT triple AND MSVC)
        set(triple "${arch}-pc-windows-msvc")
    elseif(NOT triple AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -print-target-triple OUTPUT_VARIABLE triple
                        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE status)
        if(NOT status EQUAL 0)
            set(triple "")
        endif()
    endif()
    if(NOT triple AND WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        set(triple "${arch}-w64-windows-gnu")
    endif()
    set(args "")
    if(triple)
        list(APPEND args --target "${triple}")
        if(CMAKE_SYSROOT)
            list(APPEND args --sysroot "${CMAKE_SYSROOT}")
        endif()
        set(flag --isystem)
        foreach(dir IN LISTS CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES)
            if(dir MATCHES "/lib/clang/[0-9.]+/include$" OR dir MATCHES "/lib/gcc/[^/]+/[^/]+/include(-fixed)?$")
                set(flag --idirafter)
            else()
                list(APPEND args ${flag} "${dir}")
            endif()
        endforeach()
    endif()
    set_property(GLOBAL PROPERTY _WXL_SETTINGS_TARGET_ARGS "${args}")
    set(${out} "${args}" PARENT_SCOPE)
endfunction()

# wxl_target_settings(<target> <header>...): the SETTINGS step of wxl_add_extension, for any target. The
# tool parses each header for the target of the C++ compiler, with its headers (_wxl_settings_target_args).
function(wxl_target_settings target)
    find_program(WXL_LUAJIT NAMES luajit luajit-2.1 DOC "LuaJIT, for the settings tool")
    _wxl_find_libclang(libclang)
    set(tool_ok FALSE)
    if(WXL_LUAJIT AND libclang AND EXISTS "${libclang}")
        set(tool_ok TRUE)
        _wxl_settings_target_args(target_args)
    endif()
    foreach(header IN LISTS ARGN)
        get_filename_component(header "${header}" ABSOLUTE)
        get_filename_component(dir "${header}" DIRECTORY)
        get_filename_component(stem "${header}" NAME_WE)
        set(generated "${dir}/${stem}.settings.hpp")
        if(tool_ok)
            set(stamp "${CMAKE_CURRENT_BINARY_DIR}/wxl-settings/${target}/${stem}.stamp")
            # Ninja creates an output's folder, the Makefile generators do not.
            file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/wxl-settings/${target}")
            add_custom_command(OUTPUT "${stamp}"
                COMMAND "${WXL_LUAJIT}" "${_WXL_SETTINGS_TOOL}" "${header}" -q --libclang "${libclang}"
                        ${target_args} --sdk-include "${_WXL_SDK_INCLUDE}" -I "${dir}"
                COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
                DEPENDS "${header}" "${_WXL_SETTINGS_TOOL}"
                BYPRODUCTS "${generated}"
                COMMENT "settings: ${stem}"
                VERBATIM)
            target_sources(${target} PRIVATE "${stamp}")
        elseif(NOT EXISTS "${generated}")
            message(FATAL_ERROR "wxl_target_settings(${target}): ${generated} is missing and the settings tool cannot "
                                "run (it needs LuaJIT and libclang 17 to 23; WXL_LIBCLANG names a libclang). "
                                "Generate it where they are and commit it.")
        endif()
    endforeach()
endfunction()

# wxl_embed_text(<target> <header> <variable> <file>): embeds the bytes of <file> in the target as a constexpr char array,
# NUL-terminated (the text's length is sizeof(<variable>) - 1). The header <header> is written under the build tree
# (<build>/wxl-embedded/<target>/), whose folder joins the target's include directories; plain CMake, no external tool.
# The file's changes re-run the configuration, which rewrites the header only when its content changed.
function(wxl_embed_text target header variable file)
    if(NOT TARGET ${target})
        message(FATAL_ERROR "wxl_embed_text(${target}): no such target")
    endif()
    get_filename_component(file "${file}" ABSOLUTE)
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "wxl_embed_text(${target}): ${file} does not exist")
    endif()
    get_filename_component(name "${file}" NAME)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/wxl-embedded/${target}")
    set(out "${dir}/${header}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")

    file(READ "${file}" hex HEX)
    string(LENGTH "${hex}" hexLength)
    math(EXPR count "${hexLength} / 2")
    # Each byte becomes a character literal, '\x2f', of 7 characters with its comma: a char that holds any byte value.
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "'\\\\x\\1'," bytes "${hex}")
    set(body "")
    set(index 0)
    while(index LESS count)
        math(EXPR left "${count} - ${index}")
        if(left GREATER 16)
            set(left 16)
        endif()
        math(EXPR at "${index} * 7")
        math(EXPR length "${left} * 7")
        string(SUBSTRING "${bytes}" ${at} ${length} line)
        string(APPEND body "    ${line}\n")
        math(EXPR index "${index} + 16")
    endwhile()
    string(APPEND body "    '\\x00'\n")

    set(content "// SPDX-License-Identifier: GPL-3.0-or-later\n// Generated by wxl_embed_text from ${name}: do not edit.\n\n#pragma once\n\ninline constexpr char ${variable}[] = {\n${body}};\n")
    set(existing "")
    if(EXISTS "${out}")
        file(READ "${out}" existing)
    endif()
    if(NOT existing STREQUAL content)
        file(MAKE_DIRECTORY "${dir}")
        file(WRITE "${out}" "${content}")
    endif()
    target_include_directories(${target} PRIVATE "${dir}")
endfunction()

# Reads WXL_SDK_VERSION_MAJOR and _MINOR out of wxl/Version.h.
function(wxl_read_sdk_version header out_major out_minor)
    file(STRINGS "${header}" lines REGEX "^#define WXL_SDK_VERSION_(MAJOR|MINOR) +[0-9]+")
    foreach(line IN LISTS lines)
        if(line MATCHES "MAJOR +([0-9]+)")
            set(major "${CMAKE_MATCH_1}")
        elseif(line MATCHES "MINOR +([0-9]+)")
            set(minor "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    if(major STREQUAL "" OR minor STREQUAL "")
        message(FATAL_ERROR "WarcraftXL: no SDK version in ${header}")
    endif()
    set(${out_major} "${major}" PARENT_SCOPE)
    set(${out_minor} "${minor}" PARENT_SCOPE)
endfunction()

# wxl_add_extension(<name> SOURCES <file>... [MANIFEST <wxl.json>] [VERSION <x.y.z>] [LINK <target>...]
#                   [SETTINGS <header>...] [OUTPUT_DIRECTORY <dir>]): <dir>/<name>.dll and <dir>/wxl.json,
# default <dir> <build>/Extensions/<name>; installed to Extensions/<name>/, copied to CLIENT_PATH when set.
function(wxl_add_extension name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "MANIFEST;VERSION;OUTPUT_DIRECTORY" "SOURCES;LINK;SETTINGS")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "wxl_add_extension(${name}): unknown arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT arg_SOURCES)
        message(FATAL_ERROR "wxl_add_extension(${name}): SOURCES is required")
    endif()
    if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
        message(FATAL_ERROR "wxl_add_extension(${name}): extensions are Win32 (x86) DLLs, the client is a "
                            "32-bit process. Configure with -A Win32 or an x86 Windows toolchain.")
    endif()
    if(NOT TARGET WarcraftXL::sdk)
        message(FATAL_ERROR "wxl_add_extension(${name}): WarcraftXL::sdk is missing; call "
                            "find_package(WarcraftXL 1.2 CONFIG REQUIRED) first")
    endif()

    get_property(sdk_version GLOBAL PROPERTY WXL_SDK_VERSION)
    set(out "${arg_OUTPUT_DIRECTORY}")
    if(NOT out)
        set(out "${CMAKE_BINARY_DIR}/Extensions/${name}")
    endif()

    add_library(${name} SHARED ${arg_SOURCES})
    # $<1:...> keeps multi-config generators from appending a per-config folder.
    set_target_properties(${name} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${name}"
        RUNTIME_OUTPUT_DIRECTORY "$<1:${out}>"
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    # WXL_EXTENSION makes PluginApi.h declare WXL_Query and WXL_Load as exports.
    target_compile_definitions(${name} PRIVATE WXL_EXTENSION WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(${name} PRIVATE WarcraftXL::sdk ${arg_LINK})
    if(arg_SETTINGS)
        wxl_target_settings(${name} ${arg_SETTINGS})
    endif()

    # The manifest the core reads before loading the DLL: extension.abi is the SDK it builds against.
    if(arg_MANIFEST)
        get_filename_component(manifest "${arg_MANIFEST}" ABSOLUTE)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
        file(READ "${manifest}" json)
        string(JSON kind ERROR_VARIABLE err TYPE "${json}" extension)
        if(err OR NOT kind STREQUAL "OBJECT")
            message(FATAL_ERROR "wxl_add_extension(${name}): ${manifest} has no \"extension\" object")
        endif()
        string(JSON id ERROR_VARIABLE err GET "${json}" extension id)
        if(NOT err AND NOT id STREQUAL name)
            message(WARNING "wxl_add_extension(${name}): ${manifest} names extension.id \"${id}\"; "
                            "the core loads Extensions/${name}/${name}.dll")
        endif()
        string(JSON entry ERROR_VARIABLE err GET "${json}" extension entry)
        if(NOT err AND NOT entry STREQUAL "${name}.dll")
            message(WARNING "wxl_add_extension(${name}): extension.entry \"${entry}\" is not ${name}.dll")
        endif()
    else()
        set(version "${arg_VERSION}")
        if(NOT version)
            set(version "0.1.0")
        endif()
        set(json "{ \"manifest\": 1, \"extension\": { \"id\": \"${name}\", \"version\": \"${version}\", \"entry\": \"${name}.dll\" } }")
    endif()
    string(JSON json SET "${json}" extension abi "\"${sdk_version}\"")
    file(GENERATE OUTPUT "${out}/wxl.json" CONTENT "${json}\n")
    set_property(TARGET ${name} PROPERTY WXL_MANIFEST "${out}/wxl.json")

    install(FILES "$<TARGET_FILE:${name}>" "${out}/wxl.json" DESTINATION "Extensions/${name}")

    if(CLIENT_PATH)
        add_custom_command(TARGET ${name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CLIENT_PATH}/Extensions/${name}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${name}>" "${out}/wxl.json"
                    "${CLIENT_PATH}/Extensions/${name}/"
            COMMENT "Deploy ${name} -> ${CLIENT_PATH}/Extensions/${name}")
    endif()
endfunction()

include("${CMAKE_CURRENT_LIST_DIR}/WarcraftXLTests.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/WarcraftXLNativePrograms.cmake")
