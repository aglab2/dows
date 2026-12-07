cmake_minimum_required(VERSION 3.24)
project(ntoskrnl LANGUAGES C)

set(COMMON_SOURCES
    #instr.c
    #ntoskrnl.c
    pnp.c
    #sync.c
    ${CMAKE_SOURCE_DIR}/idl/wine/plugplay_c.c
)

add_library(ntoskrnl SHARED ${COMMON_SOURCES})
set_target_properties(ntoskrnl PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

target_link_options(ntoskrnl PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/ntoskrnl.sym")

target_include_directories(ntoskrnl PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/idl
    ${CMAKE_SOURCE_DIR}/idl/wine
)

target_link_libraries(ntoskrnl PRIVATE
    dows
)