cmake_minimum_required(VERSION 3.24)
project(dows LANGUAGES CXX)

set(COMMON_SOURCES
    _alias.c
	main.c
    critical_section.c
    strings.c
    tls.cpp
    alloc.c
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
    setjmp.c
    kernel32/atom.c
    ntdll/atom.c
    ntdll/time.c
    ntdll/handletable.c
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
)

include_directories(dows ./)

add_library(dows SHARED ${COMMON_SOURCES})
set_target_properties(dows PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(dows PRIVATE
    -D_ATL_ -D_KERNEL32_ -D_ADVAPI32_ -D_OLE32_
)

find_library(SDL_LIBRARY
    NAMES SDL3
    HINTS ${CMAKE_SOURCE_DIR}/sdl-release
    NO_DEFAULT_PATH
)

target_include_directories(dows PUBLIC ${CMAKE_SOURCE_DIR}/sdl-release/include)
target_link_libraries(dows PUBLIC ${SDL_LIBRARY})

# Bundle libSDL3 and gamecontrollerdb.txt next to libdows.so so they are found via the $ORIGIN runpath:
#   - libSDL3.so      (real file)
#   - libSDL3.so.0    (soname symlink, needed for DT_NEEDED resolution)
add_custom_command(TARGET dows POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SDL_LIBRARY}" "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/libSDL3.so"
    COMMAND ${CMAKE_COMMAND} -E rm -f
        "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/libSDL3.so.0"
    COMMAND ${CMAKE_COMMAND} -E create_symlink
        libSDL3.so "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/libSDL3.so.0"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/gamecontrollerdb.txt"
        "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/gamecontrollerdb.txt"
    COMMENT "Bundling libSDL3 and gamecontrollerdb.txt next to libdows.so"
    VERBATIM
)
