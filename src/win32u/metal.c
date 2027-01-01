#if 0
#pragma makedep unix
#endif

#include "config.h"

#include "ntstatus.h"
#include "win32u_private.h"
#include "ntuser_private.h"
#include "dows_metal.h"

WINE_DEFAULT_DEBUG_CHANNEL(win);

static struct client_surface *client_from_metal_surface( dows_metal_surface *surface )
{
    return (struct client_surface *)surface;
}

dows_metal_surface *dows_metal_surface_create( HWND hwnd, void **layer )
{
    struct client_surface *client;

    TRACE( "hwnd %p, layer %p\n", hwnd, layer );

    *layer = NULL;
    if (!(client = get_unused_client_surface( hwnd, 0, FALSE ))) return NULL;
    if (client->funcs->get_metal_layer) *layer = client->funcs->get_metal_layer( client );
    use_window_client_surface( client, !!*layer );
    if (!*layer)
    {
        client_surface_release( client );
        return NULL;
    }
    set_window_pixel_format( hwnd, -1, TRUE );
    return (dows_metal_surface *)client;
}

void dows_metal_surface_update( dows_metal_surface *surface )
{
    client_surface_update( client_from_metal_surface( surface ) );
}

void dows_metal_surface_present( dows_metal_surface *surface )
{
    client_surface_present( client_from_metal_surface( surface ) );
}

void dows_metal_surface_destroy( dows_metal_surface *surface )
{
    struct client_surface *client = client_from_metal_surface( surface );

    TRACE( "surface %p\n", surface );

    use_window_client_surface( client, FALSE );
    client_surface_release( client );
}
