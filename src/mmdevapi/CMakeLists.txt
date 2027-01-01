cmake_minimum_required(VERSION 3.24)
project(mmdevapi LANGUAGES C CXX)

add_custom_target(mmdevapi_rgs ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/mmdevapi.rgs
        ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/mmdevapi.rgs
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/mmdevapi.rgs
    COMMENT "Copying mmdevapi.rgs"
)

add_library(mmdevapi SHARED
    ../_dll/_lin_ex.c
    main.cpp
)
add_dependencies(mmdevapi mmdevapi_rgs)
set_target_properties(mmdevapi PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
dows_version_script(mmdevapi ${CMAKE_CURRENT_SOURCE_DIR}/mmdevapi.sym)
target_link_libraries(mmdevapi PRIVATE dows combase)
