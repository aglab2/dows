cmake_minimum_required(VERSION 3.24)
project(combase LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
    apartment.c
    combase.c
    errorinfo.c
    hglobalstream.c
    malloc.c
    marshal.c
    #roapi.c
    rpc.c
    string.c
    stubmanager.c
    usrmarshal.c
)

add_library(combase SHARED ${COMMON_SOURCES})
set_target_properties(combase PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(combase PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/combase.sym")
target_link_libraries(combase PRIVATE dows)

target_include_directories(combase PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
