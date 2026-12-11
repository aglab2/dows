#include <windows.h>

#include <winternl.h>

#include <dlfcn.h>
#include <wchar.h>

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "dbt.h"
#include "dows.h"
#include "wine/plugplay.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(services);
extern "C"
{
#include "ddk/wdm.h"
}

#include <stdio.h>

extern "C"
{

struct device_notify
{
    HANDLE handle;
    device_notify_callback callback;
    std::vector<char> header;  /* the filter, dbch_size bytes */
};

static std::mutex g_device_notify_cs;
static std::map<HDEVNOTIFY, std::unique_ptr<device_notify>> g_device_notifications;

static bool notification_filter_matches( const device_notify &notify, const DEV_BROADCAST_HDR *event )
{
    const DEV_BROADCAST_HDR *filter = (const DEV_BROADCAST_HDR *)notify.header.data();

    if (!filter->dbch_devicetype) return true;  /* empty filter matches everything */
    if (filter->dbch_devicetype != event->dbch_devicetype) return false;

    if (filter->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE)
    {
        const auto *filter_iface = (const DEV_BROADCAST_DEVICEINTERFACE_W *)filter;
        const auto *event_iface = (const DEV_BROADCAST_DEVICEINTERFACE_W *)event;

        /* a filter that stops at dbcc_classguid (DEVICE_NOTIFY_ALL_INTERFACE_CLASSES)
         * matches any interface */
        if (filter_iface->dbcc_size == FIELD_OFFSET(DEV_BROADCAST_DEVICEINTERFACE_W, dbcc_classguid))
            return true;
        return IsEqualGUID( filter_iface->dbcc_classguid, event_iface->dbcc_classguid );
    }

    FIXME( "filter dbch_devicetype %#lx not implemented\n", filter->dbch_devicetype );
    return false;
}

HDEVNOTIFY __stdcall I_ScRegisterDeviceNotification( HANDLE handle, DEV_BROADCAST_HDR *filter,
                                                     device_notify_callback callback )
{
    TRACE( "handle %p, devicetype %#lx, callback %p\n",
           handle, filter ? filter->dbch_devicetype : 0, callback );

    if (!filter || !filter->dbch_size)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }

    auto notify = std::make_unique<device_notify>();
    notify->handle = handle;
    notify->callback = callback;
    notify->header.assign( (char *)filter, (char *)filter + filter->dbch_size );

    std::lock_guard<std::mutex> lock( g_device_notify_cs );
    auto slot = g_device_notifications.emplace( (HDEVNOTIFY)notify.get(), std::move( notify ) );
    return (HDEVNOTIFY)slot.first->second.get();
}

BOOL WINAPI I_ScUnregisterDeviceNotification( HDEVNOTIFY handle )
{
    TRACE( "%p\n", handle );

    if (!handle)
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    std::lock_guard<std::mutex> lock( g_device_notify_cs );

    auto it = g_device_notifications.find( handle );
    if (it == g_device_notifications.end())
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return FALSE;
    }

    g_device_notifications.erase( it );
    return TRUE;
}

void dows_send_device_change( DWORD code, DEV_BROADCAST_HDR *event )
{
    struct delivery
    {
        HANDLE handle;
        device_notify_callback callback;
    };
    std::vector<delivery> events;
    {
        std::lock_guard<std::mutex> lock( g_device_notify_cs );

        for (const auto &entry : g_device_notifications)
        {
            const auto &notify = entry.second;
            if (!notification_filter_matches( *notify, event )) continue;
            events.push_back( { notify->handle, notify->callback } );
        }
    }

    for (const auto &e : events)
        e.callback( e.handle, code, event );
}

PVOID WINAPI RtlReAllocateHeap(HANDLE hndl, ULONG flags, PVOID ptr, SIZE_T size)
{
    if (flags) abort();

    return realloc(ptr, size);
}

void WINAPI ExFreePool(PVOID ptr)
{
    free(ptr);
}

PVOID WINAPI ExAllocatePool(POOL_TYPE pt, SIZE_T sz)
{
    return malloc(sz);
}

/* dows has no object manager: device objects are reference counted through
 * their ReferenceCount field. Devices are created with a single reference
 * held by their owner (the PnP manager or the driver that created them),
 * devices attached on top of them hold an additional reference which is
 * released by IoDetachDevice(), and consumers of DEVICE_RELATIONS release
 * the references taken by the bus driver with ObDereferenceObject(). */
void    FASTCALL ObfReferenceObject(void *object)
{
    ((DEVICE_OBJECT *)object)->ReferenceCount++;
}

void    WINAPI ObDereferenceObject(void *object)
{
    DEVICE_OBJECT *device = (DEVICE_OBJECT *)object;

    if (!device) return;

    TRACE( "%p (refcount %d)\n", device, device->ReferenceCount - 1 );

    if (!--device->ReferenceCount)
    {
        free( device );
    }
}

}  /* extern "C" */

/***********************************************************************
 *              driver loading (dows.@)
 */

namespace {

struct registry_key_closer
{
    void operator()(HANDLE key) const { if (key) NtClose( key ); }
};
using RegistryKey = std::unique_ptr<std::remove_pointer_t<HANDLE>, registry_key_closer>;

struct driver_image_closer
{
    void operator()(void *hndl) const { if (hndl) dlclose( hndl ); }
};
using DriverImage = std::unique_ptr<void, driver_image_closer>;

#define CONTROL_SET_PATH L"\\Registry\\Machine\\System\\CurrentControlSet"
constexpr const wchar_t control_set_path[] = CONTROL_SET_PATH;
constexpr const wchar_t services_key_path[] = CONTROL_SET_PATH L"\\Services";

std::wstring service_nt_path( const std::wstring &service_name )
{
    std::wstring path( services_key_path );
    path += L"\\";
    path += service_name;
    return path;
}

UNICODE_STRING make_unicode_string( const std::wstring &str )
{
    UNICODE_STRING us;
    RtlInitUnicodeString( &us, str.c_str() );
    return us;
}

/* Creates all the keys of a full NT object path. dows' NtCreateKey always
 * adds OBJ_OPENIF, so existing keys are simply re-opened. */
NTSTATUS create_key_path( RegistryKey *key, const std::wstring &nt_path )
{
    RegistryKey parent;
    size_t pos = 1;  /* skip the leading backslash */

    while (pos <= nt_path.size())
    {
        size_t end = nt_path.find( L'\\', pos );
        if (end == std::wstring::npos) end = nt_path.size();

        std::wstring element = nt_path.substr( pos, end - pos );
        UNICODE_STRING name;
        OBJECT_ATTRIBUTES attr = {0};
        HANDLE hndl = nullptr;

        /* names relative to a parent key must not start with a backslash,
         * whereas the root namespace requires one */
        std::wstring name_str = parent ? element : L"\\" + element;
        RtlInitUnicodeString( &name, name_str.c_str() );
        attr.Length = sizeof(attr);
        attr.RootDirectory = parent.get();
        attr.ObjectName = &name;
        attr.Attributes = OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE;

        NTSTATUS status = NtCreateKey( &hndl, KEY_ALL_ACCESS, &attr, 0, nullptr, 0, nullptr );
        if (status != STATUS_SUCCESS && status != STATUS_OBJECT_NAME_EXISTS)
            return status;

        parent.reset( hndl );
        pos = end + 1;
    }

    key->reset( parent.release() );
    return STATUS_SUCCESS;
}

NTSTATUS set_registry_string( HANDLE key, const wchar_t *name, const std::wstring &value,
                              ULONG type )
{
    UNICODE_STRING value_name, data = {0};
    RtlInitUnicodeString( &value_name, name );
    data.Length = value.size() * sizeof(wchar_t);
    data.MaximumLength = data.Length + sizeof(wchar_t);
    data.Buffer = const_cast<PWSTR>( value.c_str() );
    return NtSetValueKey( key, &value_name, 0, type, data.Buffer, data.Length );
}

std::wstring guid_to_string( const GUID &guid )
{
    wchar_t buf[40];
    swprintf( buf, ARRAYSIZE(buf),
              L"{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
              guid.Data1, guid.Data2, guid.Data3,
              guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
              guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7] );
    return buf;
}

/* Creates CurrentControlSet\Enum\<hardware_id> and records which service
 * handles that hardware id and its class. This is the only inf data the
 * device enumeration APIs will need (SetupDiEnumDeviceInterfaces,
 * CM_Get_Device_Interface_List* resolve interface -> Service -> driver from
 * exactly these two values), so nothing else of the .inf is written. */
NTSTATUS register_device_values( const struct dows_driver_info &info )
{
    if (!info.hardware_id) return STATUS_SUCCESS;

    std::wstring enum_path( control_set_path );
    enum_path += L"\\Enum\\";
    enum_path += info.hardware_id;

    RegistryKey enum_key;
    NTSTATUS status = create_key_path( &enum_key, enum_path );
    if (status != STATUS_SUCCESS) return status;

    if (info.class_guid)
        status = set_registry_string( enum_key.get(), L"ClassGUID",
                                      guid_to_string( *info.class_guid ), REG_SZ );
    if (status == STATUS_SUCCESS)
        status = set_registry_string( enum_key.get(), L"Service", info.service_name, REG_SZ );

    return status;
}

extern "C"
{
NTSTATUS dows_boot_root_device( PDRIVER_OBJECT driver, const wchar_t *hardware_id,
                                DEVICE_OBJECT **pdo );
NTSTATUS dows_shutdown_root_device( DEVICE_OBJECT *pdo );
}

/* An image loaded with DriverEntry invoked and a DRIVER_OBJECT instantiated */
class LoadedDriver
{
public:
    LoadedDriver( DriverImage image,
                  std::unique_ptr<DRIVER_OBJECT> driver,
                  std::unique_ptr<DRIVER_EXTENSION> extension,
                  std::wstring nt_path )
        : m_image( std::move( image ) ),
          m_driver( std::move( driver ) ), m_extension( std::move( extension ) ),
          m_nt_path( std::move( nt_path ) )
    {
        m_driver->Type = IO_TYPE_DRIVER;
        m_driver->Size = sizeof( DRIVER_OBJECT );
        m_driver->DriverStart = m_image.get();
        m_driver->DriverSection = m_image.get();
        m_driver->DriverExtension = m_extension.get();
        m_extension->DriverObject = m_driver.get();
        m_extension->Count = 1;
        m_driver->DriverName = make_unicode_string( m_nt_path );
    }

    PDRIVER_OBJECT driver() const { return m_driver.get(); }

    /* PDO of the root-enumerated device, if the driver was booted */
    DEVICE_OBJECT *pdo() const { return m_pdo; }
    void set_pdo( DEVICE_OBJECT *pdo ) { m_pdo = pdo; }

    /* hardware id of the pending root-enumerated device, if any; the device
     * stack is started later by dows_boot_root_devices(), once all drivers
     * have been loaded */
    const std::wstring &pending_hardware_id() const { return m_pending_hardware_id; }
    void set_pending_hardware_id( const std::wstring &id ) { m_pending_hardware_id = id; }

    /* creates the PDO, calls AddDevice and starts the device stack;
     * returns STATUS_SUCCESS when no boot is pending */
    NTSTATUS boot_root_device()
    {
        if (m_pending_hardware_id.empty() || m_pdo) return STATUS_SUCCESS;

        NTSTATUS status;
        DEVICE_OBJECT *pdo = nullptr;
        if ((status = dows_boot_root_device( m_driver.get(), m_pending_hardware_id.c_str(),
                                             &pdo )) != STATUS_SUCCESS)
            return status;

        m_pdo = pdo;
        return STATUS_SUCCESS;
    }

    NTSTATUS start( PDRIVER_INITIALIZE entry )
    {
        m_driver->DriverInit = entry;
        return entry( m_driver.get(), &m_driver->DriverName );
    }

    void unload()
    {
        /* tear the device stack down before unloading the driver image */
        if (m_pdo) dows_shutdown_root_device( m_pdo );
        m_pdo = nullptr;

        if (m_driver->DriverUnload) m_driver->DriverUnload( m_driver.get() );
    }

private:
    DriverImage m_image;
    std::unique_ptr<DRIVER_OBJECT> m_driver;
    std::unique_ptr<DRIVER_EXTENSION> m_extension;
    std::wstring m_nt_path;  /* DriverName points here */
    DEVICE_OBJECT *m_pdo = nullptr;
    std::wstring m_pending_hardware_id;
};

using LoadedDriverPtr = std::unique_ptr<LoadedDriver>;

static std::map<std::wstring, LoadedDriverPtr> g_drivers;

}  // anonymous namespace

extern "C"
{

NTSTATUS dows_load_driver( const char *path, const struct dows_driver_info *info )
{
    if (!path || !info || !info->service_name) return STATUS_INVALID_PARAMETER;

    const std::wstring service_name = info->service_name;

    /* refuse double-loading the same service */
    if (g_drivers.count( service_name ))
        return STATUS_OBJECT_NAME_EXISTS;

    DriverImage image( static_cast<void *>( dlopen( path, RTLD_NOW | RTLD_LOCAL ) ) );
    if (!image)
    {
        ERR( "failed to load driver %s: %s\n", path, dlerror() );
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    auto entry = reinterpret_cast<PDRIVER_INITIALIZE>( dlsym( image.get(), "DriverEntry" ) );
    if (!entry)
    {
        ERR( "driver %s has no DriverEntry: %s\n", path, dlerror() );
        return STATUS_PROCEDURE_NOT_FOUND;
    }

    RegistryKey service_key;
    NTSTATUS status = create_key_path( &service_key, service_nt_path( service_name ) );
    if (status != STATUS_SUCCESS)
    {
        ERR( "failed to create service key for %ls: %#lx\n", service_name.c_str(), status );
        return status;
    }

    /* only the device installation data is recorded; the service key itself
     * just needs to exist for DriverEntry's NtOpenKey() */
    if ((status = register_device_values( *info )) != STATUS_SUCCESS)
    {
        ERR( "failed to register device values for %ls: %#lx\n", service_name.c_str(), status );
        return status;
    }

    auto loaded = std::make_unique<LoadedDriver>(
            std::move( image ),
            std::make_unique<DRIVER_OBJECT>(),
            std::make_unique<DRIVER_EXTENSION>(),
            service_nt_path( service_name ) );

    TRACE( "calling DriverEntry(%p, %ls) for %s\n", loaded->driver(),
           loaded->driver()->DriverName.Buffer, path );

    if ((status = loaded->start( entry )) != STATUS_SUCCESS)
    {
        ERR( "DriverEntry of %s failed: %#lx\n", path, status );
        return status;
    }

    PDRIVER_OBJECT driver = loaded->driver();
    TRACE( "loaded driver %ls: pnp=%p internal=%p AddDevice=%p\n",
           service_name.c_str(),
           driver->MajorFunction[IRP_MJ_PNP],
           driver->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL],
           driver->DriverExtension->AddDevice );

    /* root-enumerated device: remember the hardware id; the PDO is created,
     * AddDevice called and the device stack started by dows_boot_root_devices()
     * once all drivers have been loaded, mirroring the PnP manager which does
     * not start devices before its dependent services are loaded. Only ids
     * under the root enumerator are root-enumerated; e.g. winehid installs
     * for WINEBUS\WINE_COMP_HID and is started later by the PnP manager when
     * winebus reports the child device. */
    if (info->hardware_id && driver->DriverExtension->AddDevice &&
        !wcsnicmp( info->hardware_id, L"root\\", 5 ))
        loaded->set_pending_hardware_id( info->hardware_id );

    g_drivers.emplace( service_name, std::move( loaded ) );
    return STATUS_SUCCESS;
}

NTSTATUS dows_boot_root_devices( void )
{
    NTSTATUS last_error = STATUS_SUCCESS;

    for (auto &entry : g_drivers)
    {
        NTSTATUS status = entry.second->boot_root_device();
        if (status != STATUS_SUCCESS)
        {
            ERR( "failed to boot root device %ls of %ls: %#lx\n",
                 entry.second->pending_hardware_id().c_str(), entry.first.c_str(), status );
            last_error = status;
        }
    }
    return last_error;
}

NTSTATUS dows_unload_driver( const wchar_t *service_name )
{
    if (!service_name) return STATUS_INVALID_PARAMETER;

    const std::wstring name = service_name;
    auto it = g_drivers.find( name );
    if (it == g_drivers.end()) return STATUS_OBJECT_NAME_NOT_FOUND;

    it->second->unload();
    g_drivers.erase( it );  /* ~LoadedDriver: dlclose() through DriverImage */
    return STATUS_SUCCESS;
}

PDRIVER_OBJECT dows_get_driver_object( const wchar_t *service_name )
{
    if (!service_name) return nullptr;

    const std::wstring name = service_name;
    auto it = g_drivers.find( name );
    return it == g_drivers.end() ? nullptr : it->second->driver();
}

}
