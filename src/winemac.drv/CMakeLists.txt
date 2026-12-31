cmake_minimum_required(VERSION 3.24)
project(winemac LANGUAGES C OBJC)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winemac.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winemac.res
        ${CMAKE_CURRENT_SOURCE_DIR}/winemac.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/winemac.rc
    COMMENT "Compiling winemac.rc with wrc"
    VERBATIM
)
add_custom_target(winemac_res ALL DEPENDS ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winemac.res)
add_dependencies(winemac_res wrc)

add_library(winemac SHARED
    ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/winemac.res
    ../_dll/_lin.c
    clipboard.c
    cocoa_app.m
    cocoa_clipboard.m
    cocoa_cursorclipping.m
    cocoa_display.m
    cocoa_event.m
    cocoa_gcmouse.m
    cocoa_main.m
    cocoa_opengl.m
    cocoa_status_item.m
    cocoa_window.m
    display.c
    dllmain.c
    event.c
    gdi.c
    image.c
    ime.c
    keyboard.c
    macdrv_main.c
    mouse.c
    opengl.c
    surface.c
    systray.c
    vulkan.c
    window.c
)

add_dependencies(winemac winemac_res)

target_include_directories(winemac PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(winemac PRIVATE GL_SILENCE_DEPRECATION)

target_link_libraries(winemac PRIVATE
    dows
    server
    win32u
    user32
    gdi32
    objc
    "-framework Accelerate"
    "-framework AppKit"
    "-framework Carbon"
    "-framework CoreVideo"
    "-framework GameController"
    "-framework IOKit"
    "-framework IOSurface"
    "-framework Metal"
    "-framework OpenGL"
    "-framework QuartzCore"
    "-framework Security"
    "-framework UniformTypeIdentifiers"
)
