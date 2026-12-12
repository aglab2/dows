cmake_minimum_required(VERSION 3.24)
project(xinput LANGUAGES C CXX)

set(COMMON_SOURCES
    ../_dll/_lin.c
    main.cpp
)

add_library(xinput SHARED ${COMMON_SOURCES})
set_target_properties(xinput PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(xinput PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/xinput.sym")

target_link_libraries(xinput PRIVATE
    dows
)

target_include_directories(xinput PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../include)
