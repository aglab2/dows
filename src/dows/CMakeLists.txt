cmake_minimum_required(VERSION 3.24)
project(dows LANGUAGES CXX)

set(COMMON_SOURCES
    _alias.c
	main.c
    critical_section.c
    strings.c
    tls.cpp
    alloc.c
    rsrc.cpp
    user.c
    sysinfo.c
    ntdll/unix/virtual.c
    locale.c
    ntdll/error.c
    modules.cpp
    rsrc.cpp
    ntcallback.cpp
    ntdll/sync.c
    ntdll/unix/sync.c
    kernelbase/registry.c
    dbg.c
    server.c
    explorer.c
    advapi32/registry.c
    ntdll/unix/registry.c
    uuid.c
    ntdll/unix/file.c
    config.c
    setjmp.c
    kernel32/atom.c
    ntdll/atom.c
    ntdll/handletable.c
    thread.cpp
    mbstring.c
    kernelbase/file.c
    thread.c
    services.cpp
    iomanager.cpp
    ntoskrnl/sync.c
    kernelbase/sync.c
    kernelbase/memory.c
)

include_directories(dows ./)

add_library(dows SHARED ${COMMON_SOURCES})
set_target_properties(dows PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(dows PRIVATE
    -D_ATL_ -D_KERNEL32_ -D_ADVAPI32_ -D_OLE32_
)
