add_library(playground SHARED
    ../_dll/_lin.c
    playground.cpp
    SdcardFsUI.cpp
    Common/StrKit.cpp
    Common/WinEscape.cpp
    ff.cpp
    diskio.cpp
    ffunicode.cpp
    ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/playground.res
)

add_executable(run main.cpp GitHubUpdater.cpp)

set_target_properties(playground PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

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
target_link_libraries(run PRIVATE dows)
target_link_libraries(run PRIVATE user32)
target_link_libraries(run PRIVATE win32u)
target_link_libraries(run PRIVATE gdi32)
target_link_libraries(run PRIVATE imm32)
target_link_libraries(run PRIVATE atlthunk)
target_link_libraries(run PRIVATE idl)
target_link_libraries(run PRIVATE ole32)
target_link_libraries(run PRIVATE oleaut32)
target_link_libraries(run PRIVATE combase)
target_link_libraries(run PRIVATE coml2)
target_link_libraries(run PRIVATE comctl32)
target_link_libraries(run PRIVATE shcore)
#target_link_libraries(run PRIVATE dinput)
#target_link_libraries(run PRIVATE xinput)
#target_link_libraries(run PRIVATE opengl32)

target_link_libraries(playground PRIVATE atl)

target_link_options(playground PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/playground.sym")

target_include_directories(playground PRIVATE ${CMAKE_SOURCE_DIR}/include/atl)

add_dependencies(playground playground_res)
