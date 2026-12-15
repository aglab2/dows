cmake_minimum_required(VERSION 3.24)
project(oleaut32 LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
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

	dlldata.c
	oleaut32_oaidl_p.c
    oleaut32_ocidl_p.c
)

add_library(oleaut32 SHARED ${COMMON_SOURCES})
set_target_properties(oleaut32 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(oleaut32 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/oleaut32.sym")
target_link_libraries(oleaut32 PRIVATE dows)

target_compile_definitions(oleaut32 PRIVATE
    -D_OLEAUT32_ -DENTRY_PREFIX=OLEAUTPS_ -DPROXY_DELEGATION -DWINE_REGISTER_DLL -DPROXY_CLSID=CLSID_PSFactoryBuffer
)

target_include_directories(oleaut32 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
