cmake_minimum_required(VERSION 3.24)
project(dows LANGUAGES CXX)

set(COMMON_SOURCES
	main.c
    critical_section.c
    directory.c
    strings.c
    tls.c
    alloc.c
    rsrc.cpp
    user.c
    sysinfo.c
    virtual.c
    registry.cpp
    handles.cpp
    locale.c
    error.c
    modules.cpp
    rsrc.cpp
    ntcallback.c
    sync.c
    sync_unix.c
    dbg.c
)

add_library(dows SHARED ${COMMON_SOURCES})
set_target_properties(dows PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(dows PRIVATE
    -D_ATL_ -D_UNICODE -DUNICODE -D_KERNEL32_ -D_ADVAPI32_ -D_OLE32_
)
