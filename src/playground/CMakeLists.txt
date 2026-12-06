add_executable(playground
    playground.cpp
    SdcardFsUI.cpp
    Common/StrKit.cpp
    Common/WinEscape.cpp
    ff.cpp
    diskio.cpp
    ffunicode.cpp
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/playground.res
)

add_custom_command(
    OUTPUT ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/playground.res
    COMMAND env ASAN_OPTIONS=detect_leaks=0 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/wrc
        -I${CMAKE_CURRENT_SOURCE_DIR}
        -I${CMAKE_SOURCE_DIR}/include
        -I${CMAKE_SOURCE_DIR}/idl
        -o ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/playground.res
        ${CMAKE_CURRENT_SOURCE_DIR}/playground.rc
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/playground.rc
    COMMENT "Compiling playground.rc with wrc"
    VERBATIM
)
add_custom_target(playground_res ALL DEPENDS ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/playground.res)
add_dependencies(playground_res wrc)
target_compile_definitions(playground PRIVATE UNICODE _UNICODE)
target_link_libraries(playground PRIVATE dows)
target_link_libraries(playground PRIVATE user32)
target_link_libraries(playground PRIVATE win32u)
target_link_libraries(playground PRIVATE gdi32)
target_link_libraries(playground PRIVATE imm32)
target_link_libraries(playground PRIVATE atl)
target_link_libraries(playground PRIVATE atlthunk)
target_link_libraries(playground PRIVATE idl)
target_link_libraries(playground PRIVATE ole32)
target_link_libraries(playground PRIVATE oleaut32)
target_link_libraries(playground PRIVATE combase)
target_link_libraries(playground PRIVATE coml2)
target_link_libraries(playground PRIVATE comctl32)
target_link_libraries(playground PRIVATE dinput)
target_link_libraries(playground PRIVATE xinput)
target_link_libraries(playground PRIVATE opengl32)

target_include_directories(playground PRIVATE ${CMAKE_SOURCE_DIR}/include/atl)

add_dependencies(playground playground_res)
