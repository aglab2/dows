cmake_minimum_required(VERSION 3.24)
project(imm32 LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
	ime.c
	imm.c
)

add_library(imm32 SHARED ${COMMON_SOURCES})
set_target_properties(imm32 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(imm32 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/imm32.sym")
target_link_libraries(imm32 PRIVATE dows)

target_include_directories(imm32 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../include)
