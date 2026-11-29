add_executable(playground
    playground.cpp
    SdcardFsUI.cpp
    Common/StrKit.cpp
    Common/WinEscape.cpp
    ff.cpp
    diskio.cpp
    ffunicode.cpp
)
target_compile_definitions(playground PRIVATE UNICODE _UNICODE)
target_link_libraries(playground PRIVATE dows)
target_link_libraries(playground PRIVATE user32)
target_link_libraries(playground PRIVATE win32u)
target_link_libraries(playground PRIVATE gdi32)
target_link_libraries(playground PRIVATE imm32)
target_link_libraries(playground PRIVATE atl)
target_link_libraries(playground PRIVATE idl)
target_link_libraries(playground PRIVATE ole32)
target_link_libraries(playground PRIVATE oleaut32)
target_link_libraries(playground PRIVATE combase)
target_link_libraries(playground PRIVATE coml2)

target_include_directories(playground PRIVATE ${CMAKE_SOURCE_DIR}/include/atl)
