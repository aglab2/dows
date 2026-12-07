cmake_minimum_required(VERSION 3.24)
project(winehid LANGUAGES C)

set(COMMON_SOURCES
    main.c
)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winehid.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winehid.res
        ${CMAKE_CURRENT_SOURCE_DIR}/winehid.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/winehid.rc
    COMMENT "Compiling winehid.rc with wrc"
    VERBATIM
)
add_custom_target(winehid_res ALL DEPENDS ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winehid.res)
add_dependencies(winehid_res wrc)

add_library(winehid SHARED ${COMMON_SOURCES} ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winehid.res)
set_target_properties(winehid PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

target_link_options(winehid PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/winehid.sym")

target_include_directories(winehid PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(winehid PRIVATE
    dows
    hidclass
)

add_dependencies(winehid winehid_res)