cmake_minimum_required(VERSION 3.24)
project(gdi32 LANGUAGES C)

set(COMMON_SOURCES
	_alias.c
    ../_dll/_lin.c
	dc.c
	emfdc.c
	enhmetafile.c
	gdi32.rc
	icm.c
	metadc.c
	metafile.c
	objects.c
	opengl.c
	text.c
	uniscribe/bidi.c
	uniscribe/bracket.c
	uniscribe/breaking.c
	uniscribe/direction.c
	uniscribe/indic.c
	uniscribe/indicsyllable.c
	uniscribe/linebreak.c
	uniscribe/mirror.c
	uniscribe/opentype.c
	uniscribe/shape.c
	uniscribe/shaping.c
	uniscribe/usp10.c
)

add_library(gdi32 SHARED ${COMMON_SOURCES})
set_target_properties(gdi32 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(gdi32 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/gdi32.sym")
target_link_libraries(gdi32 PRIVATE dows)

target_compile_definitions(gdi32 PRIVATE
    -D_GDI32_
)

target_include_directories(gdi32 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
