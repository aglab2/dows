#ifndef __DOWS_METAL_H
#define __DOWS_METAL_H

#include <windef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct dows_metal_surface dows_metal_surface;

dows_metal_surface *dows_metal_surface_create( HWND hwnd, void **layer );
void dows_metal_surface_update( dows_metal_surface *surface );
void dows_metal_surface_present( dows_metal_surface *surface );
void dows_metal_surface_destroy( dows_metal_surface *surface );

#ifdef __cplusplus
}
#endif

#endif /* __DOWS_METAL_H */
