cmake_minimum_required(VERSION 3.24)
project(opengl32 LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
    xthunks.c
    wgl.c
    unix_wgl.c
    unix_thunks.c
)

add_library(opengl32 SHARED ${COMMON_SOURCES})
set_target_properties(opengl32 PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(opengl32 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/opengl32.sym")

target_compile_definitions(opengl32 PRIVATE
    -D_OPENGL32_
    -D_GNU_SOURCE
)

target_include_directories(opengl32 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

find_package(OpenGL REQUIRED)

target_link_libraries(opengl32 PRIVATE
    dows
    user32
    gdi32
    win32u
    OpenGL::GL
    OpenGL::GLU
)