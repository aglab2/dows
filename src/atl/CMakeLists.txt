cmake_minimum_required(VERSION 3.24)
project(atl LANGUAGES CXX)

set(COMMON_SOURCES
	atlbase.cpp
)

add_library(atl STATIC ${COMMON_SOURCES})
set_target_properties(atl PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(atl PRIVATE
    -D_ATL_ -D_UNICODE -DUNICODE
)

target_include_directories(atl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/include/atl ${CMAKE_SOURCE_DIR}/include/msvcrt)
