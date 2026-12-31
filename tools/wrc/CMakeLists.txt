cmake_minimum_required(VERSION 3.15)

project(wrc LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(APPLE)
    # The bison of Xcode is too old
    find_program(BISON_EXECUTABLE bison PATHS "${DOWS_DEPS}/bin" NO_DEFAULT_PATH)
endif()

find_package(BISON 2.4)
find_package(FLEX)

if(BISON_FOUND AND FLEX_FOUND)
    bison_target(parser parser.y ${CMAKE_CURRENT_BINARY_DIR}/parser.tab.c
        COMPILE_FLAGS "-Wno-yacc")
    flex_target(parser_lexer parser.l ${CMAKE_CURRENT_BINARY_DIR}/lex.parser.c)
    add_flex_bison_dependency(parser_lexer parser)

    bison_target(ppy ppy.y ${CMAKE_CURRENT_BINARY_DIR}/ppy.tab.c
        COMPILE_FLAGS "-Wno-yacc")
    flex_target(ppl_lexer ppl.l ${CMAKE_CURRENT_BINARY_DIR}/lex.ppl.c)
    add_flex_bison_dependency(ppl_lexer ppy)

    set(GENERATED_SOURCES
        ${BISON_parser_OUTPUTS}
        ${FLEX_parser_lexer_OUTPUTS}
        ${BISON_ppy_OUTPUTS}
        ${FLEX_ppl_lexer_OUTPUTS}
    )
else()
    message(WARNING "BISON and/or FLEX not found; skipping generated sources")
    set(GENERATED_SOURCES "")
endif()

add_executable(wrc
    ${GENERATED_SOURCES}
    genres.c
    newstruc.c
    po.c
    utils.c
    wpp.c
    wrc.c
)

target_include_directories(wrc PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

install(TARGETS wrc DESTINATION bin)
