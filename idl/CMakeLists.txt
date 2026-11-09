cmake_minimum_required(VERSION 3.24)
project(idl LANGUAGES C)

set(COMMON_SOURCES
    comcat_i.c
    comcat_p.c
    objidl_i.c
    objidl_p.c
    oaidl_c.c
    oaidl_i.c
    oaidl_p.c
    oaidl_s.c
    ocidl_c.c
    ocidl_i.c
    ocidl_p.c
    ocidl_s.c
    oleidl_c.c
    oleidl_i.c
    oleidl_p.c
    oleidl_s.c
    rpcrt4/cstub.c
    rpcrt4/cproxy.c
    rpcrt4/ndr_ole.c
    rpcrt4/thunks.c
    uuid/uuid.c
    orpc_c.c
    orpc_i.c
    orpc_s.c
    propidl_i.c
    propidl_p.c
    unknwn_i.c
    unknwn_p.c
    wine/plugplay_c.c
    wine/plugplay_i.c
    wine/plugplay_s.c
    wtypes_c.c
    wtypes_i.c
    wtypes_s.c
    wtypesbase_c.c
    wtypesbase_i.c
    wtypesbase_s.c
)

add_library(idl SHARED ${COMMON_SOURCES})

set_target_properties(idl PROPERTIES 
    POSITION_INDEPENDENT_CODE ON
)
