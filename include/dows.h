#ifndef __DOWS_H__
#define __DOWS_H__

#include <windows.h>
#include <winternl.h>

struct _DRIVER_OBJECT;

#ifdef __cplusplus
extern "C" {
#endif

/* Description of a driver as derived from a .inf file. dows does not parse
 * .inf files, so the caller (e.g. an inf parser living elsewhere) fills in
 * this struct and hands it to dows_load_driver().
 *
 * All string members are plain NUL-terminated UTF-32 strings and may be NULL
 * when the corresponding .inf entry is absent. */
struct dows_driver_info
{
    /* [Service] / AddService */
    const wchar_t *service_name;     /* service key name, e.g. L"winebus" (required) */
    const wchar_t *description;      /* svc_section Description */
    const wchar_t *display_name;     /* svc_section DisplayName */
    const wchar_t *service_binary;   /* svc_section ServiceBinary, used as ImagePath */
    const wchar_t *load_order_group; /* svc_section LoadOrderGroup */
    DWORD service_type;              /* svc_section ServiceType */
    DWORD start_type;                /* svc_section StartType */
    DWORD error_control;             /* svc_section ErrorControl */
    DWORD tag;                       /* svc_section Tag */

    /* device installation data */
    const GUID *class_guid;          /* [Version] ClassGuid */
    const wchar_t *hardware_id;      /* device hardware id the service is
                                      * installed for, e.g. L"root\\winebus"
                                      * or L"WINEBUS\\WINE_COMP_HID" */
};

/* Loads the driver image located at the given filesystem path, creates the
 * service key under HKLM\System\CurrentControlSet\Services and, when the inf
 * provides a hardware id, the device-enumeration data under
 * HKLM\System\CurrentControlSet\Enum\<hardware_id>, instantiates a
 * DRIVER_OBJECT and invokes the image's DriverEntry. Hardware ids under the
 * root enumerator (root\...) make the device root-enumerated when the image
 * provides an AddDevice entry point: its boot is deferred to
 * dows_boot_root_devices() so that all drivers are loaded before any device
 * stack is started. Other hardware ids (e.g. compatible ids reported by a
 * bus for its child devices) are only recorded; the matching child devices
 * are installed by the I/O manager when the bus invalidates its device
 * relations. */
NTSTATUS dows_load_driver( const char *path, const struct dows_driver_info *info );

/* Starts the root-enumerated devices of all drivers previously loaded with
 * dows_load_driver(): for each pending device a PDO is created, AddDevice is
 * called with the PDO and the device stack is started with
 * IRP_MN_START_DEVICE. Call this after all drivers have been loaded, once
 * every driver the device stacks depend on is present. */
NTSTATUS dows_boot_root_devices( void );

/* Unloads a driver previously loaded with dows_load_driver(): invokes
 * DriverUnload (when present) and closes the image. */
NTSTATUS dows_unload_driver( const wchar_t *service_name );

/* Returns the DRIVER_OBJECT of a loaded driver, or NULL if not loaded. */
struct _DRIVER_OBJECT *dows_get_driver_object( const wchar_t *service_name );

#ifdef __cplusplus
}  /* extern "C" */
#endif

#endif  /* __DOWS_H__ */