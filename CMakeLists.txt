cmake_minimum_required(VERSION 3.24)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_COMPILER "clang" CACHE STRING "C compiler" FORCE)
set(CMAKE_CXX_COMPILER "clang++" CACHE STRING "C++ compiler" FORCE)

# set (CMAKE_C_FLAGS "" CACHE STRING "C flags" FORCE)
# set (CMAKE_CXX_FLAGS "" CACHE STRING "C++ flags" FORCE)

project(dows LANGUAGES C CXX)

include(cmake/dows.cmake)

set(CMAKE_C_STANDARD 17)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(CMAKE_BUILD_RPATH_USE_ORIGIN ON)
set(CMAKE_INSTALL_RPATH "${DOWS_ORIGIN}")
set(CMAKE_BUILD_RPATH "${DOWS_ORIGIN}")
if(APPLE)
    # freetype and MoltenVK are loaded in run time, the bundled SDK has its own copies
    list(APPEND CMAKE_BUILD_RPATH "${DOWS_DEPS}/lib")
endif()

# Optional: keep the source tree clean by using an out-of-source build.
if("${CMAKE_SOURCE_DIR}" STREQUAL "${CMAKE_BINARY_DIR}")
    message(WARNING "In-source build detected. It is recommended to build in a separate directory.")
endif()

add_compile_options(
    ${DOWS_ARCH_OPTIONS}
    -fms-extensions
    -Wno-incompatible-pointer-types
    -Wno-ignored-attributes
    -ggdb
    -ivfsoverlay ${CMAKE_SOURCE_DIR}/win.yaml
    -I/dows
#    -fsanitize=address
)
#add_link_options(-fsanitize=address)

include_directories(include idl)

find_package(PNG REQUIRED)
include(cmake/sdl.cmake)

add_compile_definitions(__WINESRC__ WINE_UNICODE_NATIVE WINE_UNIX_LIB ${DOWS_ARCH_DEFINITIONS} _WCHAR_T_DEFINED _WCTYPE_T_DEFINED _ATL_NO_DOCHOSTUIHANDLER)
add_compile_definitions(WINVER=0x0600 _WIN32_WINNT=0x0600 _WIN32_IE=0x0600 _RICHEDIT_VER=0x0300)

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
add_subdirectory(src/playground)
add_subdirectory(src/server)
if(APPLE)
    add_subdirectory(src/winemac.drv)
else()
    add_subdirectory(src/winex11.drv)
    add_subdirectory(src/winewayland.drv)
endif()

# Copy Fonts directory to build directory for runtime font access
file(COPY Fonts DESTINATION .)

add_subdirectory(tools/wrc)
