cmake_minimum_required(VERSION 3.24)
project(windowscodecs LANGUAGES C)

find_package(JPEG REQUIRED)
find_package(TIFF REQUIRED)

set(COMMON_SOURCES
    ../_dll/_lin.c
    bitmap.c
    bmpdecode.c
    bmpencode.c
    clipper.c
    clsfactory.c
    colorcontext.c
    colortransform.c
    converter.c
    ddsformat.c
    decoder.c
    encoder.c
    fliprotate.c
    gifformat.c
    icoformat.c
    imgfactory.c
    info.c
    libjpeg.c
    libpng.c
    libtiff.c
    main.c
    metadatahandler.c
    metadataquery.c
    palette.c
    pngformat.c
    propertybag.c
    proxy.c
    regsvr.c
    scaler.c
    stream.c
    ungif.c
    uuid.c
    wincodecs_common.c

    dlldata.c
    windowscodecs_wincodec_i.c
    windowscodecs_wincodec_p.c
)

add_library(windowscodecs SHARED ${COMMON_SOURCES})
set_target_properties(windowscodecs PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_link_options(windowscodecs PRIVATE "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/windowscodecs.sym")
target_link_libraries(windowscodecs PRIVATE dows PNG::PNG JPEG::JPEG TIFF::TIFF)

target_compile_definitions(windowscodecs PRIVATE
    -DENTRY_PREFIX=WIC_ -DPROXY_DELEGATION -DWINE_REGISTER_DLL
)

target_include_directories(windowscodecs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
