cmake_minimum_required(VERSION 3.24)
project(oleaut32 LANGUAGES C)

set(COMMON_SOURCES
	connpt.c
	dispatch.c
	hash.c
	oleaut.c
	oleaut32.rc
	oleaut32.rgs
	olefont.c
	olepicture.c
	olepropframe.c
	recinfo.c
	safearray.c
	thunks.c
	typelib.c
	usrmarshal.c
	varformat.c
	variant.c
	vartype.c
)

add_library(oleaut32 SHARED ${COMMON_SOURCES})
set_target_properties(oleaut32 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(oleaut32 PRIVATE
    -D_OLEAUT32_
)

target_include_directories(oleaut32 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
