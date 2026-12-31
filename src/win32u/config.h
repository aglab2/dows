#define HAVE_FT2BUILD_H

#ifdef __APPLE__

#define SONAME_LIBFREETYPE "@rpath/libfreetype.6.dylib"
#define SONAME_LIBVULKAN "@rpath/libMoltenVK.dylib"

#else

#define SONAME_LIBFREETYPE "libfreetype.so.6"
#define SONAME_LIBFONTCONFIG "libfontconfig.so.1"

#define SONAME_LIBVULKAN "libvulkan.so.1"
#define SONAME_LIBEGL "libEGL.so.1"

#endif
