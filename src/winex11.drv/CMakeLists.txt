cmake_minimum_required(VERSION 3.24)
project(winex11.drv LANGUAGES C)

find_package(X11 REQUIRED)
find_package(Threads REQUIRED)

# Required X11 extensions - these are mandatory for winex11.drv to function
function(check_x11_ext_required name header lib)
    find_path(X11_${name}_INCLUDE ${header}
        PATHS ${X11_X11_INCLUDE_PATH} NO_DEFAULT_PATH)
    if(X11_${name}_INCLUDE)
        set(HAVE_${name} ON PARENT_SCOPE)
        find_library(${name}_LIBRARY ${lib})
        if(${name}_LIBRARY)
            set(LIB_${name} ${${name}_LIBRARY} PARENT_SCOPE)
        endif()
    else()
        message(FATAL_ERROR "Required X11 extension ${name} not found (missing ${header})")
    endif()
endfunction()

# Optional X11 extensions - gracefully disabled if not found
function(check_x11_ext_optional name header lib)
    find_path(X11_${name}_INCLUDE ${header}
        PATHS ${X11_X11_INCLUDE_PATH} NO_DEFAULT_PATH)
    if(X11_${name}_INCLUDE)
        set(HAVE_${name} ON PARENT_SCOPE)
        find_library(${name}_LIBRARY ${lib})
        if(${name}_LIBRARY)
            set(LIB_${name} ${${name}_LIBRARY} PARENT_SCOPE)
        endif()
    else()
        set(HAVE_${name} OFF PARENT_SCOPE)
        message(STATUS "Optional X11 extension ${name} not found, some features will be disabled")
    endif()
endfunction()

# Required extensions - all used by winex11.drv source code
check_x11_ext_required(XINERAMA X11/extensions/Xinerama.h Xi)
check_x11_ext_required(XRANDR X11/extensions/Xrandr.h Xrandr)
check_x11_ext_required(XRENDER X11/extensions/Xrender.h Xrender)
check_x11_ext_required(XFIXES X11/extensions/Xfixes.h Xfixes)
check_x11_ext_required(XSHM X11/extensions/XShm.h X11)
check_x11_ext_required(XSHAPE X11/extensions/shape.h Xext)
check_x11_ext_required(XINPUT2 X11/extensions/XInput2.h Xi)

# Optional extensions - gracefully disabled if not found
check_x11_ext_optional(XCOMPOSITE X11/extensions/Xcomposite.h Xcomposite)
check_x11_ext_optional(XVIDMODE X11/extensions/xf86vmode.h Xxf86vm)

# Find xkbcommon (optional)
find_path(XKBCOMMON_INCLUDE_DIR xkbcommon/xkbregistry.h)
find_library(XKBCOMMON_LIBRARIES xkbcommon)
if(NOT XKBCOMMON_INCLUDE_DIR OR NOT XKBCOMMON_LIBRARIES)
    message(STATUS "xkbcommon not found, keyboard support will be limited")
else()
    target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIBXKBREGISTRY="libxkbregistry.so.0")
endif()

set(COMMON_SOURCES
    ../_dll/_lin.c
    bitblt.c
    brush.c
    clipboard.c
    desktop.c
    display.c
    dllmain.c
    event.c
    graphics.c
    init.c
    keyboard.c
    mouse.c
    opengl.c
    palette.c
    pen.c
    vulkan.c
    window.c
    x11drv_main.c
    xim.c
    xinerama.c
    xrandr.c
    xrender.c
)

if(HAVE_XVIDMODE)
    list(APPEND COMMON_SOURCES xvidmode.c)
endif()

add_library(winex11.drv SHARED ${COMMON_SOURCES})
set_target_properties(winex11.drv PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

# Build the list of extension libraries
set(X11_EXT_LIBRARIES)
foreach(ext XINERAMA XRANDR XRENDER XFIXES XSHM XSHAPE XINPUT2)
    if(LIB_${ext})
        list(APPEND X11_EXT_LIBRARIES ${LIB_${ext}})
    endif()
endforeach()
if(LIB_XCOMPOSITE)
    list(APPEND X11_EXT_LIBRARIES ${LIB_XCOMPOSITE})
endif()
if(LIB_XVIDMODE)
    list(APPEND X11_EXT_LIBRARIES ${LIB_XVIDMODE})
endif()

# Find optional libraries for dynamic loading
find_library(XCURSOR_LIBRARY Xcursor)
find_library(XEXT_LIBRARY Xext)
find_package(OpenGL QUIET)
find_package(Vulkan QUIET)

target_compile_definitions(winex11.drv PRIVATE
    -D_WINEX11DRV_
    -DHAVE_SYS_UN_H
    -DHAVE_X11_EXTENSIONS_XF86VMPROTO_H
    -DSONAME_LIBX11="libX11.so"
)

# Define HAVE_X11_EXTENSIONS_*_H for all detected extensions
# and SONAME_* for dynamic loading
foreach(ext XINERAMA XRANDR XRENDER XFIXES XSHM XSHAPE XINPUT2)
    if(HAVE_${ext})
        target_compile_definitions(winex11.drv PRIVATE -DHAVE_X11_EXTENSIONS_${ext}_H)
        target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIB${ext}="${CMAKE_SHARED_LIBRARY_PREFIX}${ext}${CMAKE_SHARED_LIBRARY_SUFFIX}")
    endif()
endforeach()
if(HAVE_XCOMPOSITE)
    target_compile_definitions(winex11.drv PRIVATE -DHAVE_X11_EXTENSIONS_XCOMPOSITE_H)
    target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIBXCOMPOSITE="${CMAKE_SHARED_LIBRARY_PREFIX}Xcomposite${CMAKE_SHARED_LIBRARY_SUFFIX}")
endif()
if(HAVE_XVIDMODE)
    target_compile_definitions(winex11.drv PRIVATE -DHAVE_X11_EXTENSIONS_XF86VMODE_H)
    target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIBXXF86VM="${CMAKE_SHARED_LIBRARY_PREFIX}Xxf86vm${CMAKE_SHARED_LIBRARY_SUFFIX}")
endif()

# Define HAVE_LIBXSHAPE for XShape support
if(HAVE_XSHAPE)
    target_compile_definitions(winex11.drv PRIVATE -DHAVE_LIBXSHAPE)
endif()

# Define HAVE_LIBXXSHM for shared memory support
if(HAVE_XSHM)
    target_compile_definitions(winex11.drv PRIVATE -DHAVE_LIBXXSHM)
endif()

# Define SONAME_* for optional dynamic loading libraries
if(XCURSOR_LIBRARY)
    target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIBXCURSOR="${CMAKE_SHARED_LIBRARY_PREFIX}Xcursor${CMAKE_SHARED_LIBRARY_SUFFIX}")
endif()
if(XEXT_LIBRARY)
    target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIBXEXT="${CMAKE_SHARED_LIBRARY_PREFIX}Xext${CMAKE_SHARED_LIBRARY_SUFFIX}")
endif()
if(OpenGL_GL_LIBRARY)
    target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIBGL="${OpenGL_GL_LIBRARY}")
endif()
if(Vulkan_LIBRARIES)
    target_compile_definitions(winex11.drv PRIVATE -DSONAME_LIBVULKAN="${Vulkan_LIBRARIES}")
endif()

target_include_directories(winex11.drv PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${X11_INCLUDE_DIR})
if(XKBCOMMON_INCLUDE_DIR)
    target_include_directories(winex11.drv PRIVATE ${XKBCOMMON_INCLUDE_DIR})
endif()

target_link_libraries(winex11.drv PRIVATE ${X11_LIBRARIES} ${X11_EXT_LIBRARIES} Threads::Threads ${CMAKE_DL_LIBS} m)
if(XKBCOMMON_LIBRARIES)
    target_link_libraries(winex11.drv PRIVATE ${XKBCOMMON_LIBRARIES})
endif()

install(TARGETS winex11.drv
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
)
