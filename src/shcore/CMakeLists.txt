cmake_minimum_required(VERSION 3.24)
project(shcore LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
    main.c
)

add_library(shcore SHARED ${COMMON_SOURCES})
set_target_properties(shcore PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(shcore PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/shcore.sym")
target_link_libraries(shcore PRIVATE dows)

target_include_directories(shcore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
