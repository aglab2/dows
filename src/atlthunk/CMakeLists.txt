cmake_minimum_required(VERSION 3.24)
project(atlthunk LANGUAGES C)

set(COMMON_SOURCES
    atlthunk.c
)

add_library(atlthunk SHARED ${COMMON_SOURCES})
set_target_properties(atlthunk PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(atlthunk PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/atlthunk.sym")
target_link_libraries(atlthunk PRIVATE dows)

target_include_directories(atlthunk PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include/atl
)
