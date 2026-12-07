cmake_minimum_required(VERSION 3.24)
project(winexinput LANGUAGES C)

set(COMMON_SOURCES
    main.c
)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winexinput.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winexinput.res
        ${CMAKE_CURRENT_SOURCE_DIR}/winexinput.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/winexinput.rc
    COMMENT "Compiling winexinput.rc with wrc"
    VERBATIM
)
add_custom_target(winexinput_res ALL DEPENDS ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winexinput.res)
add_dependencies(winexinput_res wrc)

add_library(winexinput SHARED ${COMMON_SOURCES} ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winexinput.res)
set_target_properties(winexinput PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

target_link_options(winexinput PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/winexinput.sym")

target_include_directories(winexinput PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(winexinput PRIVATE
    dows
    hidparse
)

add_dependencies(winexinput winexinput_res)