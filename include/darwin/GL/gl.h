#ifndef __DOWS_DARWIN_GL_H
#define __DOWS_DARWIN_GL_H

/* gl.h of Mesa declares OpenGL 1.3 and leaves the rest to glext.h and glcorearb.h. Apple declares
 * 2.1 without PFNGL* types, make those headers add them. */
#define GL_GLEXT_LEGACY
#define GL_DO_NOT_WARN_IF_MULTI_GL_VERSION_HEADERS_INCLUDED
#include <OpenGL/gl.h>
#undef GL_GLEXT_LEGACY

#undef GL_VERSION_1_4
#undef GL_VERSION_1_5
#undef GL_VERSION_2_0
#undef GL_VERSION_2_1

#endif
