cmake_minimum_required(VERSION 3.24)
project(coml2 LANGUAGES C)

set(COMMON_SOURCES
    memlockbytes.c
    stg_prop.c
    storage32.c
)

add_library(coml2 SHARED ${COMMON_SOURCES})
set_target_properties(coml2 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(coml2 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/coml2.sym")
target_link_libraries(coml2 PRIVATE dows)

target_include_directories(coml2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
