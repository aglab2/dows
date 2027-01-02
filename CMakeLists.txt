cmake_minimum_required(VERSION 3.24)

set(CMAKE_C_COMPILER "clang" CACHE STRING "C compiler" FORCE)
set(CMAKE_CXX_COMPILER "clang++" CACHE STRING "C++ compiler" FORCE)

# set (CMAKE_C_FLAGS "" CACHE STRING "C flags" FORCE)
# set (CMAKE_CXX_FLAGS "" CACHE STRING "C++ flags" FORCE)

project(dows LANGUAGES C CXX)

include(cmake/dows.cmake)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(APPLE)
    set(CMAKE_INSTALL_RPATH "@loader_path")
    # freetype and MoltenVK are loaded in run time, the bundled SDK has its own copies
    set(CMAKE_BUILD_RPATH "@loader_path" "${DOWS_DEPS_LIB}")
else()
    set(CMAKE_INSTALL_RPATH "$ORIGIN")
    set(CMAKE_BUILD_RPATH "$ORIGIN")
endif()

add_compile_options(
    -Wno-incompatible-pointer-types
    -Wno-ignored-attributes
    -I/dows
#    -fsanitize=address
)
#add_link_options(-fsanitize=address)

include_directories(include idl)

find_package(PNG REQUIRED)
include(cmake/sdl.cmake)

link_libraries(dows::flags)

# TODO: enable LTO for Release when ready.
# add_compile_options($<$<CONFIG:Release>:-flto=thin>)

add_subdirectory(idl)
add_subdirectory(src/dows)
add_subdirectory(src/win32u)
add_subdirectory(src/gdi32)
add_subdirectory(src/user32)
add_subdirectory(src/atl)
add_subdirectory(src/atlthunk)
add_subdirectory(src/ole32)
add_subdirectory(src/oleaut32)
add_subdirectory(src/combase)
add_subdirectory(src/coml2)
add_subdirectory(src/imm32)
add_subdirectory(src/xinput)
add_subdirectory(src/dinput)
add_subdirectory(src/opengl32)
add_subdirectory(src/vulkan-1)
add_subdirectory(src/uxtheme)
add_subdirectory(src/shcore)
add_subdirectory(src/comctl32)
add_subdirectory(src/windowscodecs)
add_subdirectory(src/mmdevapi)
add_subdirectory(src/playground)
add_subdirectory(src/server)
if(APPLE)
    add_subdirectory(src/winemac.drv)
else()
    add_subdirectory(src/winex11.drv)
    add_subdirectory(src/winewayland.drv)
endif()

# Copy Fonts directory to build directory for runtime font access
file(REMOVE_RECURSE "${CMAKE_CURRENT_BINARY_DIR}/Fonts")
file(COPY Fonts DESTINATION .)

add_subdirectory(tools/wrc)
