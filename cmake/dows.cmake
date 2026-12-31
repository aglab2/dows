# Include after project(). Provides dows::<library>, for example dows::user32, and
# dows_target(<target> [RPATH <suffix>] [SYM <file>] [RC <file>] [RC_OPTIONS <option>...] [FSRM])
#   RPATH  where the libraries of dows are, relative to the target; the default is for a plugin
#   SYM    version script with the exported symbols
#   RC     resource script, compiled to <OUTPUT_NAME of the target>.res; set OUTPUT_NAME before
#   FSRM   inline memcpy as 'rep movsb' instead of calling libc, x64 only

get_filename_component(DOWS_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_C_STANDARD)
    set(CMAKE_C_STANDARD 17)
endif()
if(NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if("${CMAKE_SOURCE_DIR}" STREQUAL "${CMAKE_BINARY_DIR}")
    message(WARNING "In-source build detected. It is recommended to build in a separate directory.")
endif()

add_library(dows_flags INTERFACE)
add_library(dows::flags ALIAS dows_flags)
target_compile_options(dows_flags INTERFACE
    -fms-extensions
    -ggdb
    "SHELL:-ivfsoverlay ${DOWS_ROOT}/win.yaml"
)
target_compile_definitions(dows_flags INTERFACE
    __WINESRC__ WINE_UNICODE_NATIVE WINE_UNIX_LIB
    WINVER=0x0600 _WIN32_WINNT=0x0600 _WIN32_IE=0x0600 _RICHEDIT_VER=0x0300
    _WCHAR_T_DEFINED _WCTYPE_T_DEFINED _ATL_NO_DOCHOSTUIHANDLER
)

add_library(dows_sdk INTERFACE)
add_library(dows::sdk ALIAS dows_sdk)
target_link_libraries(dows_sdk INTERFACE dows_flags)
target_compile_definitions(dows_sdk INTERFACE DOWS _CRT_SECURE_NO_WARNINGS)
# /dows is a virtual directory from win.yaml, it makes <Windows.h> and <windows.h> the same
target_include_directories(dows_sdk SYSTEM INTERFACE
    /dows
    "${DOWS_ROOT}/include"
    "${DOWS_ROOT}/include/ddk"
    "${DOWS_ROOT}/include/atl"
    "${DOWS_ROOT}/idl"
)

if(APPLE)
    if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        message(FATAL_ERROR "Only ARM64 is supported on macOS")
    endif()

    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version" FORCE)
    endif()

    target_compile_definitions(dows_flags INTERFACE _M_ARM64)

    set(CMAKE_MACOSX_RPATH ON)

    string(APPEND CMAKE_SHARED_LINKER_FLAGS " -Wl,-undefined,dynamic_lookup")

    include_directories(BEFORE "${DOWS_ROOT}/include/darwin")

    set(DOWS_DEPS "${DOWS_ROOT}/deps")
    if(EXISTS "${DOWS_DEPS}")
        set(DOWS_DEPS_LIB "${DOWS_ROOT}/lib")
    else()
        set(DOWS_DEPS "${DOWS_ROOT}/build/macos-deps/prefix")
        set(DOWS_DEPS_LIB "${DOWS_DEPS}/lib")
    endif()
    if(NOT EXISTS "${DOWS_DEPS_LIB}/libfreetype.dylib")
        message(FATAL_ERROR "Dependencies are missing, run scripts/build-deps-macos.sh of dows")
    endif()
    list(PREPEND CMAKE_PREFIX_PATH "${DOWS_DEPS}")
    list(PREPEND CMAKE_LIBRARY_PATH "${DOWS_DEPS_LIB}")

    list(APPEND CMAKE_IGNORE_PREFIX_PATH /opt/homebrew /usr/local /opt/local)
    set(CMAKE_FIND_FRAMEWORK LAST)
else()
    target_compile_definitions(dows_flags INTERFACE _M_X64)
    target_compile_options(dows_flags INTERFACE -mssse3)
endif()

file(GLOB libraries "${DOWS_ROOT}/lib/lib*${CMAKE_SHARED_LIBRARY_SUFFIX}")
foreach(library IN LISTS libraries)
    get_filename_component(name "${library}" NAME_WE)
    string(REGEX REPLACE "^lib" "" name "${name}")
    add_library(dows::${name} SHARED IMPORTED)
    set_target_properties(dows::${name} PROPERTIES IMPORTED_LOCATION "${library}")
endforeach()
if(EXISTS "${DOWS_ROOT}/libatl.a")
    add_library(dows::atl STATIC IMPORTED)
    set_target_properties(dows::atl PROPERTIES IMPORTED_LOCATION "${DOWS_ROOT}/libatl.a")
endif()
if(NOT TARGET dows::freetype)
    add_library(dows::freetype INTERFACE IMPORTED)
    target_link_libraries(dows::freetype INTERFACE freetype)
endif()

function(dows_version_script target script)
    get_filename_component(script "${script}" ABSOLUTE)
    if(NOT APPLE)
        target_link_options(${target} PRIVATE "-Wl,--version-script=${script}")
        return()
    endif()

    # Parse the sym file to extract the line consisting of -Wl,-exported_symbols_list
    file(STRINGS ${script} lines)
    set(symbols "")
    set(in_global OFF)
    foreach(line IN LISTS lines)
        string(REGEX REPLACE "#.*$" "" line "${line}")
        string(REGEX REPLACE "/\\*.*\\*/" "" line "${line}")
        if(line MATCHES "local[ \t]*:")
            set(in_global OFF)
        endif()
        if(line MATCHES "global[ \t]*:")
            set(in_global ON)
            string(REGEX REPLACE "^.*global[ \t]*:" "" line "${line}")
        endif()
        if(NOT in_global)
            continue()
        endif()
        string(REGEX MATCHALL "[A-Za-z_*?][A-Za-z0-9_*?]*" names "${line}")
        foreach(name IN LISTS names)
            # ld fails on plain names that are not defined, but not on patterns
            string(REGEX REPLACE "^([A-Za-z_])" "[\\1]" name "${name}")
            string(APPEND symbols "_${name}\n")
        endforeach()
    endforeach()

    get_filename_component(name ${script} NAME_WE)
    set(list ${CMAKE_CURRENT_BINARY_DIR}/${name}.exports)
    file(CONFIGURE OUTPUT ${list} CONTENT "${symbols}" @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${script})
    target_link_options(${target} PRIVATE "-Wl,-exported_symbols_list,${list}")
endfunction()

function(dows_resource target rc)
    get_filename_component(rc "${rc}" ABSOLUTE)
    get_filename_component(dir "${rc}" DIRECTORY)
    get_target_property(name ${target} OUTPUT_NAME)
    if(NOT name)
        set(name ${target})
    endif()
    set(res "${CMAKE_CURRENT_BINARY_DIR}/${name}.res")
    file(GLOB headers "${dir}/*[Rr]esource*.h")
    add_custom_command(
        OUTPUT "${res}"
        COMMAND env ASAN_OPTIONS=detect_leaks=0 "${DOWS_ROOT}/wrc"
            ${ARGN} "-I${dir}" "-I${DOWS_ROOT}/include" "-I${DOWS_ROOT}/idl" -o "${res}" "${rc}"
        DEPENDS "${rc}" ${headers}
        WORKING_DIRECTORY "${dir}"
        COMMENT "Compiling ${name}.res with wrc"
        VERBATIM
    )
    target_sources(${target} PRIVATE "${res}")
endfunction()

function(dows_target target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "FSRM" "RPATH;SYM;RC" "RC_OPTIONS")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "dows_target: unknown arguments ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT DEFINED ARG_RPATH)
        set(ARG_RPATH "/../../rt")
    endif()
    if(APPLE)
        set(origin "@loader_path")
    else()
        set(origin "$ORIGIN")
    endif()

    target_link_libraries(${target} PRIVATE dows::sdk)
    set_target_properties(${target} PROPERTIES
        INSTALL_RPATH "${origin}${ARG_RPATH}"
        BUILD_WITH_INSTALL_RPATH TRUE
    )
    if(NOT APPLE)
        # GNU ld looks for dependencies of the libraries too, lld ignores it
        target_link_options(${target} PRIVATE "-Wl,-rpath-link,${DOWS_ROOT}/lib")
    endif()
    if(ARG_FSRM AND NOT APPLE)
        target_compile_options(${target} PRIVATE
            "SHELL:-Xclang -target-feature -Xclang +fsrm"
            "SHELL:-mllvm -x86-use-fsrm-for-memcpy")
    endif()
    if(ARG_SYM)
        dows_version_script(${target} "${ARG_SYM}")
    endif()
    if(ARG_RC)
        dows_resource(${target} "${ARG_RC}" ${ARG_RC_OPTIONS})
    endif()
endfunction()
