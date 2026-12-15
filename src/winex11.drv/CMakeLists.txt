cmake_minimum_required(VERSION 3.24)
project(winex11 LANGUAGES C)

find_package(X11 REQUIRED)
find_package(Threads REQUIRED)

# Required X11 extensions - header AND library are mandatory
function(check_x11_ext_required name header lib)
    find_path(X11_${name}_INCLUDE ${header}
        PATHS ${X11_X11_INCLUDE_PATH} NO_DEFAULT_PATH)
    if(NOT X11_${name}_INCLUDE)
        message(FATAL_ERROR "Required X11 extension ${name} not found (missing ${header})")
    endif()
    find_library(${name}_LIBRARY ${lib} REQUIRED)
    if(NOT ${name}_LIBRARY)
        message(FATAL_ERROR "Required X11 extension library ${lib} not found for ${name}")
    endif()
    set(LIB_${name} ${${name}_LIBRARY} PARENT_SCOPE)
    set(HAVE_${name} ON PARENT_SCOPE)
endfunction()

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
    wintab.c
    x11drv_main.c
    xim.c
    xinerama.c
    xrandr.c
    xrender.c
    xvidmode.c
)

add_library(winex11 SHARED ${COMMON_SOURCES})
set_target_properties(winex11 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)

# All X11 extensions are required - their libraries are linked statically
check_x11_ext_required(XINERAMA X11/extensions/Xinerama.h Xinerama)
check_x11_ext_required(XRANDR X11/extensions/Xrandr.h Xrandr)
check_x11_ext_required(XRENDER X11/extensions/Xrender.h Xrender)
check_x11_ext_required(XFIXES X11/extensions/Xfixes.h Xfixes)
check_x11_ext_required(XSHM X11/extensions/XShm.h Xext)
check_x11_ext_required(XSHAPE X11/extensions/shape.h Xext)
check_x11_ext_required(XINPUT2 X11/extensions/XInput2.h Xi)
check_x11_ext_required(XCOMPOSITE X11/extensions/Xcomposite.h Xcomposite)
check_x11_ext_required(XVIDMODE X11/extensions/xf86vmode.h Xxf86vm)
check_x11_ext_required(XCURSOR X11/Xcursor/Xcursor.h Xcursor)

# Build the list of extension libraries
set(X11_EXT_LIBRARIES
    ${LIB_XINERAMA}
    ${LIB_XRANDR}
    ${LIB_XRENDER}
    ${LIB_XFIXES}
    ${LIB_XSHM}
    ${LIB_XSHAPE}
    ${LIB_XINPUT2}
    ${LIB_XCOMPOSITE}
    ${LIB_XVIDMODE}
    ${LIB_XCURSOR}
)

# Required libraries - fail loudly if missing
find_library(XKBCOMMON_LIBRARIES xkbcommon REQUIRED)
if(NOT XKBCOMMON_LIBRARIES)
    message(FATAL_ERROR "Required library libxkbcommon not found. Install libxkbcommon-dev.")
endif()
find_path(XKBCOMMON_INCLUDE_DIR xkbcommon/xkbcommon.h)
if(XKBCOMMON_INCLUDE_DIR)
    message(STATUS "xkbcommon found at ${XKBCOMMON_INCLUDE_DIR}")
else()
    message(FATAL_ERROR "xkbcommon headers not found. Install libxkbcommon-dev.")
endif()
find_package(OpenGL REQUIRED)
find_package(Vulkan REQUIRED)

function(find_and_define_soname SONAME_VAR LIB_NAME LIB_VAR SONAME)
    find_library(${LIB_VAR} ${LIB_NAME} REQUIRED)
    if(NOT ${LIB_VAR})
        message(FATAL_ERROR "Required library ${LIB_NAME} not found. Install development package for it.")
    endif()
    target_compile_definitions(winex11 PRIVATE "${SONAME_VAR}=\"${SONAME}\"")
endfunction()

# Define SONAMEs for all libraries used with dlopen in C source files
find_and_define_soname(SONAME_LIBX11 X11 LIB_X11_DLOPEN "libX11.so.6")
find_and_define_soname(SONAME_LIBXEXT Xext LIB_XEXT_DLOPEN "libXext.so.6")
find_and_define_soname(SONAME_LIBXINERAMA Xinerama LIB_XINERAMA_DLOPEN "libXinerama.so.1")
find_and_define_soname(SONAME_LIBXRANDR Xrandr LIB_XRANDR_DLOPEN "libXrandr.so.2")
find_and_define_soname(SONAME_LIBXRENDER Xrender LIB_XRENDER_DLOPEN "libXrender.so.1")
find_and_define_soname(SONAME_LIBXFIXES Xfixes LIB_XFIXES_DLOPEN "libXfixes.so.3")
find_and_define_soname(SONAME_LIBXI Xi LIB_XINPUT2_DLOPEN "libXi.so.6")
find_and_define_soname(SONAME_LIBXCOMPOSITE Xcomposite LIB_XCOMPOSITE_DLOPEN "libXcomposite.so.1")
find_and_define_soname(SONAME_LIBXCURSOR Xcursor LIB_XCURSOR_DLOPEN "libXcursor.so.1")
find_and_define_soname(SONAME_LIBXXF86VM Xxf86vm LIB_XVIDMODE_DLOPEN "libXxf86vm.so.1")
find_and_define_soname(SONAME_LIBGL GL LIB_GL_DLOPEN "libGL.so.1")
find_and_define_soname(SONAME_LIBVULKAN vulkan LIB_VULKAN_DLOPEN "libvulkan.so.1")

# libxkbregistry is dlopen'ed at runtime; only its header is needed at build time
find_path(XKBREGISTRY_INCLUDE_DIR xkbcommon/xkbregistry.h)
if(NOT XKBREGISTRY_INCLUDE_DIR)
    message(FATAL_ERROR "xkbcommon/xkbregistry.h not found. Install libxkbregistry-dev.")
endif()
target_compile_definitions(winex11 PRIVATE "SONAME_LIBXKBREGISTRY=\"libxkbregistry.so.0\"")
target_include_directories(winex11 PRIVATE ${XKBREGISTRY_INCLUDE_DIR})

target_compile_definitions(winex11 PRIVATE
    -D_WINEX11DRV_
    -DHAVE_SYS_UN_H
    -DHAVE_X11_EXTENSIONS_XF86VMPROTO_H
)

# Define HAVE_X11_EXTENSIONS_*_H for all required extensions
foreach(ext XINERAMA XRANDR XRENDER XFIXES XSHM XSHAPE XINPUT2 XCOMPOSITE XVIDMODE XCURSOR)
    target_compile_definitions(winex11 PRIVATE -DHAVE_X11_EXTENSIONS_${ext}_H)
endforeach()

# Define HAVE_LIBXSHAPE and HAVE_LIBXXSHM for compatibility
target_compile_definitions(winex11 PRIVATE -DHAVE_LIBXSHAPE)
target_compile_definitions(winex11 PRIVATE -DHAVE_LIBXXSHM)

target_include_directories(winex11 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${X11_INCLUDE_DIR})
if(XKBCOMMON_INCLUDE_DIR)
    target_include_directories(winex11 PRIVATE ${XKBCOMMON_INCLUDE_DIR})
endif()

target_link_libraries(winex11 PRIVATE 
    ${X11_LIBRARIES} 
    ${X11_EXT_LIBRARIES} 
    ${XKBCOMMON_LIBRARIES}
    Threads::Threads 
    ${CMAKE_DL_LIBS} 
    m
)

install(TARGETS winex11
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
)
