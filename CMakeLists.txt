cmake_minimum_required(VERSION 3.24)

set(CMAKE_C_COMPILER "clang" CACHE STRING "C compiler" FORCE)
set(CMAKE_CXX_COMPILER "clang++" CACHE STRING "C++ compiler" FORCE)

# set (CMAKE_C_FLAGS "" CACHE STRING "C flags" FORCE)
# set (CMAKE_CXX_FLAGS "" CACHE STRING "C++ flags" FORCE)

project(dows LANGUAGES C CXX)

set(CMAKE_C_STANDARD 17)

# Optional: keep the source tree clean by using an out-of-source build.
if("${CMAKE_SOURCE_DIR}" STREQUAL "${CMAKE_BINARY_DIR}")
    message(WARNING "In-source build detected. It is recommended to build in a separate directory.")
endif()

add_compile_options(
    -mssse3
    -fms-extensions
    -Wno-incompatible-pointer-types
)

include_directories(include idl)

add_compile_definitions(__WINESRC__ WINE_UNICODE_NATIVE WINE_UNIX_LIB _M_X64 _WCHAR_T_DEFINED _WCTYPE_T_DEFINED)

# TODO: enable LTO for Release when ready.
# add_compile_options($<$<CONFIG:Release>:-flto=thin>)

add_subdirectory(idl)
add_subdirectory(src/win32u)
add_subdirectory(src/gdi32)
add_subdirectory(src/user32)
add_subdirectory(src/atl)

add_library(dows SHARED src/dows/main.c)
target_link_libraries(dows idl)
target_link_libraries(dows win32u)
target_link_libraries(dows gdi32)
target_link_libraries(dows "$<LINK_LIBRARY:WHOLE_ARCHIVE,user32>")
target_link_libraries(dows "$<LINK_LIBRARY:WHOLE_ARCHIVE,atl>")
