cmake_minimum_required(VERSION 3.24)
project(hidclass LANGUAGES C)

set(COMMON_SOURCES
    device.c
    pnp.c
)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/hidclass.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/hidclass.res
        ${CMAKE_CURRENT_SOURCE_DIR}/hidclass.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/hidclass.rc
    COMMENT "Compiling hidclass.rc with wrc"
    VERBATIM
)
add_custom_target(hidclass_res ALL DEPENDS ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/hidclass.res)
add_dependencies(hidclass_res wrc)

add_library(hidclass SHARED ${COMMON_SOURCES} ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/hidclass.res)
set_target_properties(hidclass PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

target_link_options(hidclass PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/hidclass.sym")

target_include_directories(hidclass PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(hidclass PRIVATE
    dows
    user32
    hidparse
    win32u
)

add_dependencies(hidclass hidclass_res)