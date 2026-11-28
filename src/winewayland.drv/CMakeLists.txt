cmake_minimum_required(VERSION 3.24)
project(winewayland LANGUAGES C)

find_package(Threads REQUIRED)
#find_package(PNG REQUIRED)

#find_package(Wayland REQUIRED Client)
#find_package(Wayland-Client REQUIRED)

find_path(WAYLAND_EGL_INCLUDE_DIR wayland-egl.h)
find_library(WAYLAND_EGL_LIBRARY wayland-egl)

find_package(OpenGL REQUIRED)

find_path(XKBCOMMON_INCLUDE_DIR xkbcommon/xkbcommon.h)
find_library(XKBCOMMON_LIBRARY xkbcommon)

find_path(XKBREGISTRY_INCLUDE_DIR xkbcommon/xkbcommon-registries.h)
find_library(XKBREGISTRY_LIBRARY xkbregistry)

find_package(Vulkan REQUIRED)

set(COMMON_SOURCES
    ../_dll/_lin.c
    cursor-shape-v1.c
    display.c
    dllmain.c
    opengl.c
    pointer-constraints-unstable-v1.c
    pointer-warp-v1.c
    relative-pointer-unstable-v1.c
    text-input-unstable-v3.c
    viewporter.c
    vulkan.c
    wayland.c
    wayland_data_device.c
    wayland_keyboard.c
    wayland_output.c
    wayland_pointer.c
    wayland_surface.c
    wayland_text_input.c
    waylanddrv_main.c
    window.c
    window_surface.c
    wlr-data-control-unstable-v1.c
    xdg-output-unstable-v1.c
    xdg-shell.c
    xdg-toplevel-icon-v1.c
)

add_library(winewayland SHARED ${COMMON_SOURCES} ${PROTOCOL_SOURCES})
set_target_properties(winewayland PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

target_include_directories(winewayland PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
    ${Wayland_INCLUDE_DIRS}
    ${Wayland-Client_INCLUDE_DIRS}
    ${XKBCOMMON_INCLUDE_DIR}
    #${XKBREGISTRY_INCLUDE_DIR}
)

if(WAYLAND_EGL_INCLUDE_DIR)
    target_include_directories(winewayland PRIVATE ${WAYLAND_EGL_INCLUDE_DIR})
endif()

if(WAYLAND_CURSOR_INCLUDE_DIR)
    target_include_directories(winewayland PRIVATE ${WAYLAND_CURSOR_INCLUDE_DIR})
endif()

#target_compile_definitions(winewayland PRIVATE
#    -D_WINEX11DRV_
#)

set(WAYLAND_LIBS
    ${Wayland_LIBRARIES}
    ${Wayland-Client_LIBRARIES}
    ${XKBCOMMON_LIBRARY}
    Threads::Threads
    ${CMAKE_DL_LIBS}
    m
)

if(XKBREGISTRY_LIBRARY)
    list(APPEND WAYLAND_LIBS ${XKBREGISTRY_LIBRARY})
endif()

if(WAYLAND_EGL_LIBRARY)
    list(APPEND WAYLAND_LIBS ${WAYLAND_EGL_LIBRARY})
endif()

if(WAYLAND_CURSOR_LIBRARY)
    list(APPEND WAYLAND_LIBS ${WAYLAND_CURSOR_LIBRARY})
endif()

target_link_libraries(winewayland PRIVATE 
    ${WAYLAND_LIBS}
    OpenGL::GL
    ${Vulkan_LIBRARIES}
    win32u
)

install(TARGETS winewayland
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
)
