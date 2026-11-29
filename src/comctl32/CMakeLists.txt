cmake_minimum_required(VERSION 3.24)
project(comctl32 LANGUAGES C)

set(COMMON_SOURCES
    ../_dll/_lin.c
    animate.c
    button.c
    combo.c
    comboex.c
    commctrl.c
    datetime.c
    dpa.c
    draglist.c
    dsa.c
    edit.c
    flatsb.c
    header.c
    hotkey.c
    imagelist.c
    ipaddress.c
    listbox.c
    listview.c
    monthcal.c
    nativefont.c
    pager.c
    progress.c
    propsheet.c
    rebar.c
    smoothscroll.c
    static.c
    status.c
    string.c
    syslink.c
    tab.c
    taskdialog.c
    toolbar.c
    tooltips.c
    trackbar.c
    treeview.c
    updown.c
)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/comctl32.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/comctl32.res
        ${CMAKE_CURRENT_SOURCE_DIR}/comctl32.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/comctl32.rc
    COMMENT "Compiling comctl32.rc with wrc"
    VERBATIM
)

add_custom_target(comctl32_res ALL
    DEPENDS
        ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/comctl32.res
)
add_dependencies(comctl32_res wrc)

add_library(comctl32 SHARED
    ${COMMON_SOURCES}
    ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/comctl32.res
)
set_target_properties(comctl32 PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(comctl32 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/comctl32.sym")

target_compile_definitions(comctl32 PRIVATE
    -D_COMCTL32_ -D__WINE_COMCTL32_VERSION=6
)

target_include_directories(comctl32 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../uxtheme
    ${CMAKE_SOURCE_DIR}/include/atl
)
target_link_libraries(comctl32 PRIVATE
    dows
    user32
    gdi32
    imm32
    oleaut32
    uxtheme
)
add_dependencies(comctl32 comctl32_res)
