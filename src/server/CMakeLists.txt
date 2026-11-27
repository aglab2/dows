cmake_minimum_required(VERSION 3.24)
project(server LANGUAGES C)

set(SERVER_SOURCES
    _server.c
    _stubs.c
    async.c
    atom.c
    #change.c
    class.c
    clipboard.c
    #completion.c
    #console.c
    d3dkmt.c
    #debugger.c
    #device.c
    directory.c
    event.c
    fd.c
    file.c
    handle.c
    hook.c
    inproc_sync.c
    #mach.c
    #mailslot.c
    #main.c
    mapping.c
    mutex.c
    #named_pipe.c
    object.c
    process.c
    #procfs.c
    #ptrace.c
    queue.c
    region.c
    registry.c
    #request.c
    #semaphore.c
    #serial.c
    signal.c
    #sock.c
    symlink.c
    thread.c
    #timer.c
    token.c
    #trace.c
    unicode.c
    user.c
    window.c
    winstation.c
    _thread.cpp
    _thread.c
)

add_library(server SHARED ${SERVER_SOURCES})
set_target_properties(server PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(server PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/server.sym")

target_include_directories(server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(server PRIVATE ../include)
