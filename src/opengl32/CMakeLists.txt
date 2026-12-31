cmake_minimum_required(VERSION 3.24)
project(opengl32 LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
    xthunks.c
    wgl.c
    unix_wgl.c
)

add_library(opengl32 SHARED ${COMMON_SOURCES})
set_target_properties(opengl32 PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
dows_version_script(opengl32 ${CMAKE_CURRENT_SOURCE_DIR}/opengl32.sym)

target_compile_definitions(opengl32 PRIVATE
    -D_OPENGL32_
    -D_GNU_SOURCE
)

target_include_directories(opengl32 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(APPLE)
    # find_package may pick XQuartz
    set(OPENGL_LIBS "-framework OpenGL")
else()
    find_package(OpenGL REQUIRED)
    set(OPENGL_LIBS OpenGL::GL OpenGL::GLU)
endif()

target_link_libraries(opengl32 PRIVATE
    dows
    user32
    gdi32
    win32u
    ${OPENGL_LIBS}
)