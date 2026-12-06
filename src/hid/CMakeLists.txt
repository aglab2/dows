cmake_minimum_required(VERSION 3.24)
project(hid LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
    hidd.c
    hidp.c
)

add_library(hid SHARED ${COMMON_SOURCES})
set_target_properties(hid PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(hid PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/hid.sym")

target_include_directories(hid PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../include)