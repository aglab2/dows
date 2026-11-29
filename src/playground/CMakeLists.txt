add_executable(playground playground.cpp SdcardFsUI.cpp)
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

target_compile_definitions(playground PRIVATE
    -D_UNICODE -DUNICODE
)
