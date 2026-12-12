cmake_minimum_required(VERSION 3.24)
project(dinput LANGUAGES C CXX)

set(COMMON_SOURCES
    ../_dll/_lin.c
    ansi.c
    config.c
    data_formats.c
    device.c
    dinput.c
    dinput_main.c
    sdl_joystick.cpp
    sdl_effect.cpp
    effect_convert.cpp
    keyboard.c
    mouse.c
)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/dinput.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/dinput.res
        ${CMAKE_CURRENT_SOURCE_DIR}/dinput.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/dinput.rc
    COMMENT "Compiling dinput.rc with wrc"
    VERBATIM
)

add_custom_target(dinput_res ALL
    DEPENDS
        ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/dinput.res
)
add_dependencies(dinput_res wrc)

add_library(dinput SHARED
    ${COMMON_SOURCES}
    ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/dinput.res
)
set_target_properties(dinput PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)
target_link_options(dinput PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/dinput.sym")

target_include_directories(dinput PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(dinput PRIVATE
    dows
    user32
    gdi32
    ole32
    combase
    coml2
)
add_dependencies(dinput dinput_res)