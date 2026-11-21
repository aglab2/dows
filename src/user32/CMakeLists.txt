cmake_minimum_required(VERSION 3.24)
project(user32 LANGUAGES C)

#IMPORTS   = $(PNG_PE_LIBS) gdi32 sechost advapi32 kernelbase win32u uuid
#EXTRAINCL = $(PNG_PE_CFLAGS)
#DELAYIMPORTS = imm32 combase

set(COMMON_SOURCES
    ../_dll/_lin.c
	_alias.c
    button.c
	class.c
	clipboard.c
	combo.c
	cursoricon.c
	#dde_client.c
	#dde_misc.c
	#dde_server.c
	defdlg.c
	defwnd.c
	desktop.c
	dialog.c
	edit.c
	exticon.c
	hook.c
	icontitle.c
	input.c
	listbox.c
	lstr.c
	mdi.c
	menu.c
	message.c
	misc.c
	msgbox.c
	nonclient.c
	property.c
	resource.c
	resources/ocr_appstarting.svg
	resources/ocr_cross.svg
	resources/ocr_hand.svg
	resources/ocr_help.svg
	resources/ocr_ibeam.svg
	resources/ocr_no.svg
	resources/ocr_normal.svg
	resources/ocr_pen.svg
	resources/ocr_size.svg
	resources/ocr_sizeall.svg
	resources/ocr_sizenesw.svg
	resources/ocr_sizens.svg
	resources/ocr_sizenwse.svg
	resources/ocr_sizewe.svg
	resources/ocr_up.svg
	resources/ocr_wait.svg
	resources/oic_bang.svg
	resources/oic_hand.svg
	resources/oic_note.svg
	resources/oic_ques.svg
	resources/oic_sample.svg
	resources/oic_shield.svg
	resources/oic_winlogo.svg
	scroll.c
	static.c
	sysparams.c
	text.c
	uitools.c
	user32.rc
	user_main.c
	win.c
	winhelp.c
	winproc.c
	winstation.c
	wsprintf.c
)

add_custom_command(
    OUTPUT ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/user32.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/user32.res
        ${CMAKE_CURRENT_SOURCE_DIR}/user32.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/user32.rc
    COMMENT "Compiling user32.rc with wrc"
    VERBATIM
)
add_custom_target(user32_res ALL DEPENDS ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/user32.res)
add_dependencies(user32_res wrc)

add_library(user32 SHARED ${COMMON_SOURCES} ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/user32.res)
set_target_properties(user32 PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(user32 PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/user32.sym")

target_compile_definitions(user32 PRIVATE
    -D_USER32_
)

target_include_directories(user32 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(user32 PRIVATE ${PNG_LIBRARIES})

add_dependencies(user32 user32_res)

install(TARGETS user32
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
)
install(FILES ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/user32.res DESTINATION lib)
