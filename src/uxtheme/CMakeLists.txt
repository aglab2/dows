cmake_minimum_required(VERSION 3.24)
project(uxtheme LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
	buffer.c
	dialog.c
	draw.c
	main.c
	metric.c
	msstyles.c
	property.c
	scrollbar.c
	stylemap.c
	system.c
	uxini.c
	window.c
    commoncontrols_i.c
)

add_library(uxtheme SHARED ${COMMON_SOURCES})
set_target_properties(uxtheme PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(uxtheme PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/uxtheme.sym")
target_link_libraries(uxtheme PRIVATE dows)

target_compile_definitions(uxtheme PRIVATE
    -D_UXTHEME_
)

target_include_directories(uxtheme PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
