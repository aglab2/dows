cmake_minimum_required(VERSION 3.24)
project(ole32 LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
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
    dlldata.c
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

    unknwn_p.c
    objidl_p.c
    oleidl_p.c
)

add_library(ole32 SHARED ${COMMON_SOURCES})
set_target_properties(ole32 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(ole32 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/ole32.sym")
target_link_libraries(ole32 PRIVATE dows)

target_compile_definitions(ole32 PRIVATE
    -D_OLE32_ -DENTRY_PREFIX=OLE32_ -DPROXY_CLSID=CLSID_PSFactoryBuffer -DWINE_REGISTER_DLL
)

target_include_directories(ole32 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
