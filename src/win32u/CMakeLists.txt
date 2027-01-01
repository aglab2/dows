cmake_minimum_required(VERSION 3.24)
project(win32u LANGUAGES C)

find_package(Freetype REQUIRED)

set(COMMON_SOURCES
	_lin.c
	bitblt.c
	bitmap.c
	brush.c
	class.c
	clipboard.c
	clipping.c
	cursoricon.c
	d3dkmt.c
	dc.c
	dce.c
	defwnd.c
	dib.c
	dibdrv/bitblt.c
	dibdrv/dc.c
	dibdrv/graphics.c
	dibdrv/objects.c
	dibdrv/primitives.c
	driver.c
	emfdrv.c
	font.c
	freetype.c
	gdiobj.c
	hook.c
	imm.c
	input.c
	mapping.c
	menu.c
	metal.c
	message.c
	opengl.c
	opentype.c
	painting.c
	palette.c
	path.c
	pen.c
	printdrv.c
	rawinput.c
	region.c
	scroll.c
	spy.c
	syscall.c
	sysparams.c
	systray.c
	vertical.c
	vulkan.c
	window.c
	winstation.c
)

add_library(win32u SHARED ${COMMON_SOURCES})
set_target_properties(win32u PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
dows_version_script(win32u ${CMAKE_CURRENT_SOURCE_DIR}/win32u.sym)

target_compile_definitions(win32u PRIVATE
    -D_WIN32U_ -DWINE_MAKEINTRESOURCE
)

target_include_directories(win32u PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(win32u ${FREETYPE_LIBRARIES} server dows)
target_include_directories(win32u PRIVATE ${FREETYPE_INCLUDE_DIRS})
if(APPLE)
    target_link_libraries(win32u "-framework CoreFoundation" "-framework CoreText")
endif()
