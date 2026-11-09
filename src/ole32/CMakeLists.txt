cmake_minimum_required(VERSION 3.24)
project(ole32 LANGUAGES C)

set(COMMON_SOURCES
	antimoniker.c
	bindctx.c
	classmoniker.c
	clipboard.c
	comcat.c
	compobj.c
	compositemoniker.c
	datacache.c
	defaulthandler.c
	dictionary.c
	filelockbytes.c
	filemoniker.c
	ftmarshal.c
	git.c
	itemmoniker.c
	marshal.c
	moniker.c
	ole2.c
	ole2stubs.c
	ole32_main.c
	ole32res.rc
	oleobj.c
	oleproxy.c
	pointermoniker.c
	stg_prop.c
	stg_stream.c
	storage32.c
	usrmarshal.c
)

add_library(ole32 SHARED ${COMMON_SOURCES})
set_target_properties(ole32 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(ole32 PRIVATE
    -D_OLE32_
)

target_include_directories(ole32 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
