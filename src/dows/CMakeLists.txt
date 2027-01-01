cmake_minimum_required(VERSION 3.24)
project(dows LANGUAGES CXX)

set(COMMON_SOURCES
    _alias.c
    main.c
    critical_section.c
    strings.c
    tls.cpp
    alloc.cpp
    rsrc.cpp
    user.c
    sysinfo.c
    ntdll/unix/virtual.c
    locale.c
    ntdll/error.c
    modules.cpp
    rsrc.cpp
    ntcallback.cpp
    ntdll/sync.c
    ntdll/unix/sync.c
    kernelbase/registry.c
    dbg.c
    server.c
    explorer.c
    advapi32/registry.c
    ntdll/unix/registry.c
    uuid.c
    ntdll/unix/file.c
    config.c
    except.c
    kernel32/atom.c
    ntdll/atom.c
    ntdll/time.c
    ntdll/handletable.c
    ntdll/unix/signal_arm64.c
    ntdll/unix/signal_x86_64.c
    thread.cpp
    mbstring.c
    kernelbase/file.c
    thread.c
    ntoskrnl/sync.c
    kernelbase/sync.c
    kernelbase/memory.c
    input_service.cpp
    input_device.cpp
    input_haptic.cpp
    cfgmgr.cpp
    profile.cpp
    sound.cpp
    audio_endpoint.cpp
    kernel32/sync.c
    format.cpp
    run_main.c
    winhttp.cpp
    rgs.cpp
    shell32/icons.c
)

include_directories(dows ./)

add_library(dows SHARED ${COMMON_SOURCES})
set_target_properties(dows PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(dows PRIVATE
    -D_ATL_ -D_KERNEL32_ -D_ADVAPI32_ -D_OLE32_
)

target_link_libraries(dows PUBLIC SDL3::SDL3)
target_link_libraries(dows PUBLIC server)
target_link_libraries(dows PUBLIC idl)

if(APPLE)
    target_link_libraries(dows PRIVATE "-framework CoreFoundation")
endif()

find_package(CURL REQUIRED)
target_link_libraries(dows PUBLIC CURL::libcurl)

# Bundle libSDL3 and gamecontrollerdb.txt next to libdows.so so they are found via the $ORIGIN runpath:
#   - libSDL3.so      (SONAME is libSDL3.so, see cmake/sdl.cmake, so no .so.0 symlink is needed)
add_custom_command(TARGET dows POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3>" "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/${SDL_LIBRARY_NAME}"
    COMMAND ${CMAKE_COMMAND} -E rm -f
        "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/libSDL3.so.0"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/SDL_GameControllerDB/gamecontrollerdb.txt"
        "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/gamecontrollerdb.txt"
    COMMENT "Bundling libSDL3 and gamecontrollerdb.txt next to libdows.so"
    VERBATIM
)
