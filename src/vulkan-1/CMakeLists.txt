cmake_minimum_required(VERSION 3.24)
project(vulkan-1 LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
    loader.c
    loader_thunks.c
    vulkan.c
    vulkan_thunks.c
)

add_library(vulkan-1 SHARED ${COMMON_SOURCES})
set_target_properties(vulkan-1 PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(vulkan-1 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/vulkan-1.sym")

target_compile_definitions(vulkan-1 PRIVATE
    -D_GNU_SOURCE
)

target_include_directories(vulkan-1 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(vulkan-1 PRIVATE
    dows
    user32
    win32u
)
