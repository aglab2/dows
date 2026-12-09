cmake_minimum_required(VERSION 3.24)
project(dows LANGUAGES CXX)

set(COMMON_SOURCES
    _alias.c
	main.c
    critical_section.c
    directory.c
    strings.c
    tls.cpp
    alloc.c
    rsrc.cpp
    user.c
    sysinfo.c
    virtual.c
    locale.c
    error.c
    modules.cpp
    rsrc.cpp
    ntcallback.cpp
    sync.c
    sync_unix.c
    registry.c
    dbg.c
    server.c
    explorer.c
    registry_adv.c
    registry_unix.c
    uuid.c
    file.c
    config.c
    setjmp.c
    atom.c
    atom_nt.c
    handletable.c
    thread.cpp
    mbstring.c
    file_kb.c
    thread.c
    services.cpp
    iomanager.cpp
    kesync.c
)

add_library(dows SHARED ${COMMON_SOURCES})
set_target_properties(dows PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_compile_definitions(dows PRIVATE
    -D_ATL_ -D_KERNEL32_ -D_ADVAPI32_ -D_OLE32_
)
