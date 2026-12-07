cmake_minimum_required(VERSION 3.24)
project(hidparse LANGUAGES C)

# PARENTSRC = ../hid
set(COMMON_SOURCES
    main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../hid/hidp.c
)

add_library(hidparse SHARED ${COMMON_SOURCES})
set_target_properties(hidparse PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

target_link_options(hidparse PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/hidparse.sym")

target_include_directories(hidparse PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../hid
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(hidparse PRIVATE
    hid
    dows
)