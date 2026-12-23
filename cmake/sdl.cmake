include(ExternalProject)

set(SDL_SOURCE_DIR "${CMAKE_SOURCE_DIR}/SDL")
set(SDL_BINARY_DIR "${CMAKE_BINARY_DIR}/SDL")

if(NOT EXISTS "${SDL_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "SDL submodule is missing, run: git submodule update --init SDL")
endif()

ExternalProject_Add(sdl_build
    SOURCE_DIR "${SDL_SOURCE_DIR}"
    BINARY_DIR "${SDL_BINARY_DIR}"
    CMAKE_ARGS
        -DCMAKE_BUILD_TYPE=Release
        -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
        -DCMAKE_PLATFORM_NO_VERSIONED_SONAME=ON
        -DSDL_UNIX_CONSOLE_BUILD=ON
        -DSDL_SHARED=ON
        -DSDL_STATIC=OFF
        -DSDL_INSTALL=OFF
        -DSDL_VIDEO=OFF
        -DSDL_DIALOG=OFF
        -DSDL_TRAY=OFF
        -DSDL_POWER=OFF
        -DSDL_SENSOR=OFF
        -DSDL_TEST_LIBRARY=OFF
    INSTALL_COMMAND ""
    BUILD_ALWAYS ON
    BUILD_BYPRODUCTS "${SDL_BINARY_DIR}/libSDL3.so"
)

add_library(SDL3::SDL3 SHARED IMPORTED GLOBAL)
set_target_properties(SDL3::SDL3 PROPERTIES
    IMPORTED_LOCATION "${SDL_BINARY_DIR}/libSDL3.so"
    IMPORTED_SONAME "libSDL3.so"
    INTERFACE_INCLUDE_DIRECTORIES "${SDL_SOURCE_DIR}/include"
)
add_dependencies(SDL3::SDL3 sdl_build)
