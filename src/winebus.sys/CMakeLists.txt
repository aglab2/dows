cmake_minimum_required(VERSION 3.24)
project(winebus LANGUAGES C)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)

# inotify is kernel-header based, no extra library needed.
pkg_check_modules(UDEV REQUIRED libudev)

# SDL is vendored in-tree (sdl-release/), no pkg-config file.
find_library(SDL_LIBRARY
    NAMES SDL3
    HINTS ${CMAKE_SOURCE_DIR}/sdl-release
)
if(NOT SDL_LIBRARY)
    message(WARNING "SDL3 library not found in ${CMAKE_SOURCE_DIR}/sdl-release")
endif()

set(COMMON_SOURCES
    bus_iohid.c
    bus_sdl.c
    bus_udev.c
    hid.c
    main.c
    #unixlib.c
)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winebus.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winebus.res
        ${CMAKE_CURRENT_SOURCE_DIR}/winebus.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/winebus.rc
    COMMENT "Compiling winebus.rc with wrc"
    VERBATIM
)
add_custom_target(winebus_res ALL DEPENDS ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winebus.res)
add_dependencies(winebus_res wrc)

add_library(winebus SHARED ${COMMON_SOURCES} ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winebus.res)
set_target_properties(winebus PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    BUILD_RPATH "\$ORIGIN"
    INSTALL_RPATH "\$ORIGIN"
)

# Bundle libSDL3 next to libwinebus.so so it is found via the $ORIGIN runpath:
#   - libSDL3.so      (real file, name used by dlopen() in bus_sdl.c)
#   - libSDL3.so.0    (soname symlink, needed for DT_NEEDED resolution)
if(SDL_LIBRARY)
    add_custom_command(TARGET winebus POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${SDL_LIBRARY}" "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/libSDL3.so"
        COMMAND ${CMAKE_COMMAND} -E rm -f
            "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/libSDL3.so.0"
        COMMAND ${CMAKE_COMMAND} -E create_symlink
            libSDL3.so "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/libSDL3.so.0"
        DEPENDS "${SDL_LIBRARY}"
        COMMENT "Bundling libSDL3 next to libwinebus.so"
        VERBATIM
    )
endif()

add_custom_command(TARGET winebus POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/gamecontrollerdb.txt"
        "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/gamecontrollerdb.txt"
    COMMENT "Bundling gamecontrollerdb.txt next to libwinebus.so"
    VERBATIM
)

target_link_options(winebus PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/winebus.sym")

target_include_directories(winebus PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_SOURCE_DIR}/sdl-release/include
    ${CMAKE_SOURCE_DIR}/sdl-release/include/SDL3
    ${UDEV_INCLUDE_DIRS}
)

target_compile_options(winebus PRIVATE
    ${UDEV_CFLAGS_OTHER}
    ${UDEV_CFLAGS_OTHER}
)

target_link_libraries(winebus PRIVATE
    ${UDEV_LIBRARIES}
    Threads::Threads
    ${CMAKE_DL_LIBS}
    dows
    hid
    hidparse
)

add_dependencies(winebus winebus_res)