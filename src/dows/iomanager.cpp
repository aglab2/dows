/*
 * Minimal I/O manager and PnP boot sequence.
 *
 * dows has no kernel: device stacks are chains of DEVICE_OBJECTs linked via
 * AttachedDevice (lower device -> device attached above it) and IRPs are
 * dispatched synchronously through the driver dispatch tables. The IRP
 * stack conventions (IoGetCurrentIrpStackLocation etc. from ddk/wdm.h) and
 * the device attach semantics mirror Wine's ntoskrnl.exe implementation.
 *
 * This file implements the pieces needed to bring up root-enumerated devices
 * loaded with dows_load_driver() and started with dows_boot_root_devices():
 *
 *   1. a PDO is created for the root device (owned by a stand-in "PnP
 *      manager" driver object whose PnP dispatch answers the PDO's IRPs),
 *   2. the driver's DriverExtension->AddDevice() is called with the PDO,
 *   3. IRP_MN_START_DEVICE is sent down the stack, which is what kicks off
 *      the bus driver (e.g. winebus starts its bus threads there).
 */

#define INITGUID

#include <assert.h>
#include <windows.h>
#include <winioctl.h>
#include <winternl.h>
#include <cfgmgr32.h>
#include <devpkey.h>
#include <setupapi.h>
#include <wchar.h>

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <list>
#include <string>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "dows.h"
#include "wine/debug.h"

extern "C" void dows_thread_init();

WINE_DEFAULT_DEBUG_CHANNEL(pnp);

template<typename T>
struct ObCnt
{
public:
    ObCnt() : inner_(nullptr) {}
    ObCnt(std::nullptr_t) : inner_(nullptr) {}
    explicit ObCnt(T* i) : inner_(i) { if (i) ObfReferenceObject(i); }
    ObCnt(const ObCnt& o) : inner_(o.inner_) { if (inner_) ObfReferenceObject(inner_); }
    ObCnt(ObCnt&& o) : inner_(o.inner_) { o.inner_ = nullptr; }
    ~ObCnt() { release(); }

    ObCnt &operator=(const ObCnt& o)
    {
        T *i = o.inner_;
        if (i != inner_)
        {
            release();
            inner_ = i;
            if (inner_) ObfReferenceObject(inner_);
        }
        return *this;
    }

    ObCnt &operator=(ObCnt&& o)
    {
        if (this != &o)
        {
            release();
            inner_ = o.inner_;
            o.inner_ = nullptr;
        }
        return *this;
    }

    T *get() const { return inner_; }
    operator T *() const { return inner_; }
    T *operator->() const { return inner_; }
    explicit operator bool() const { return inner_ != nullptr; }

private:
    void release()
    {
        T *i = inner_;
        inner_ = nullptr;
        ObDereferenceObject( i );
    }

    T *inner_;
};

extern "C"
{
#include "ddk/wdm.h"
}

/***********************************************************************
 *              IRP allocation
 */

void WINAPI IoInitializeIrp( IRP *irp, USHORT size, CCHAR stack_size )
{
    TRACE( "%p, %u, %d\n", irp, size, stack_size );

    RtlZeroMemory( irp, size );

    irp->Type = IO_TYPE_IRP;
    irp->Size = size;
    InitializeListHead( &irp->ThreadListEntry );
    irp->StackCount = stack_size;
    irp->CurrentLocation = stack_size + 1;
    irp->Tail.Overlay.CurrentStackLocation =
            (PIO_STACK_LOCATION)(irp + 1) + stack_size;
}

PIRP WINAPI IoAllocateIrp( CCHAR stack_size, BOOLEAN charge_quota )
{
    SIZE_T size;
    PIRP irp;
    CCHAR loc_count = stack_size;

    if (loc_count < 8 && loc_count != 1) loc_count = 8;

    size = sizeof(IRP) + loc_count * sizeof(IO_STACK_LOCATION);
    if (!(irp = (IRP *)ExAllocatePool( NonPagedPool, size ))) return NULL;

    IoInitializeIrp( irp, size, stack_size );
    if (stack_size >= 1 && stack_size <= 8)
        irp->AllocationFlags = IRP_ALLOCATED_FIXED_SIZE;
    return irp;
}

/* IRP lifetime: an IRP is owned by whoever created it (IoAllocateIrp(),
 * IoBuildDeviceIoControlRequest(), ...) until the first IoCompleteRequest(),
 * which frees it. There is no reference counting: unlike Windows, where a
 * STATUS_PENDING return hands IRP ownership to the receiver (who must call
 * IoFreeIrp() later), dows drivers must follow the discipline that a driver
 * either completes an IRP exactly once, or returns without completing it and
 * never touches it again - in particular not after IoCallDriver() returned a
 * non-pending status. Results must be taken from the IOSB (copied by
 * IoCompleteRequest() before the IRP is freed) or from a completion routine's
 * context. */
void WINAPI IoFreeIrp( IRP *irp )
{
    /* FIXME: free buffered I/O once that is implemented */
    MDL *mdl;

    while ((mdl = irp->MdlAddress))
    {
        irp->MdlAddress = mdl->Next;
        free( mdl );
    }

    free( irp );
}

/* MDLs: dows has no paging, so an MDL just wraps a caller-supplied buffer. */

MDL *WINAPI IoAllocateMdl( void *virtual_address, ULONG length, BOOLEAN secondary,
                           BOOLEAN irq_buffer, IRP *irp )
{
    MDL *mdl;

    TRACE( "%p, %lu, %u, %u, %p\n", virtual_address, length, secondary, irq_buffer, irp );

    if (!(mdl = (MDL *)calloc( 1, sizeof(MDL) ))) return NULL;

    mdl->Size = sizeof(MDL);
    mdl->StartVa = virtual_address;
    mdl->MappedSystemVa = virtual_address;
    mdl->MdlFlags = MDL_MAPPED_TO_SYSTEM_VA;
    mdl->ByteCount = length;

    if (irp)
    {
        mdl->Next = irp->MdlAddress;
        irp->MdlAddress = mdl;
    }

    return mdl;
}

void WINAPI IoFreeMdl( MDL *mdl )
{
    free( mdl );
}

PVOID WINAPI MmMapLockedPagesSpecifyCache( PMDLX mdl, KPROCESSOR_MODE access_mode,
                                           MEMORY_CACHING_TYPE cache_type,
                                           PVOID requested_address, ULONG fixup,
                                           MM_PAGE_PRIORITY priority )
{
    /* nothing is paged, so the MDL is already mapped to system VA */
    return mdl->MappedSystemVa;
}

/***********************************************************************
 *              synchronous IRP builders
 *
 * Ports of Wine's ntoskrnl implementations, adapted to dows' IRP layout.
 */

PIRP WINAPI IoBuildDeviceIoControlRequest( ULONG code, PDEVICE_OBJECT device,
                                           PVOID in_buff, ULONG in_len,
                                           PVOID out_buff, ULONG out_len,
                                           BOOLEAN internal, PKEVENT event,
                                           PIO_STATUS_BLOCK iosb )
{
    PIRP irp;
    PIO_STACK_LOCATION irpsp;
    MDL *mdl;

    TRACE( "%lx, %p, %p, %lu, %p, %lu, %u, %p, %p\n",
           code, device, in_buff, in_len, out_buff, out_len, internal, event, iosb );

    if (!device) return NULL;

    if (!(irp = IoAllocateIrp( device->StackSize, FALSE ))) return NULL;

    irpsp = IoGetNextIrpStackLocation( irp );
    irpsp->MajorFunction = internal ? IRP_MJ_INTERNAL_DEVICE_CONTROL : IRP_MJ_DEVICE_CONTROL;
    irpsp->Parameters.DeviceIoControl.IoControlCode = code;
    irpsp->Parameters.DeviceIoControl.InputBufferLength = in_len;
    irpsp->Parameters.DeviceIoControl.OutputBufferLength = out_len;
    irpsp->DeviceObject = NULL;
    irpsp->CompletionRoutine = NULL;

    switch (code & 3)
    {
    case METHOD_BUFFERED:
        /* dows does not allocate a system buffer and copy into it: drivers
         * use the caller buffers directly, like the MDLs below. Output-only
         * requests pass a NULL input buffer, so fall back to the output. */
        irp->AssociatedIrp.SystemBuffer = in_buff ? in_buff : out_buff;
        break;

    case METHOD_IN_DIRECT:
    case METHOD_OUT_DIRECT:
        irp->AssociatedIrp.SystemBuffer = in_buff;

        if (!(mdl = IoAllocateMdl( out_buff, out_len, FALSE, FALSE, irp )))
        {
            IoFreeIrp( irp );
            return NULL;
        }

        mdl->MdlFlags |= MDL_MAPPED_TO_SYSTEM_VA;
        mdl->MappedSystemVa = out_buff;
        break;

    case METHOD_NEITHER:
        irpsp->Parameters.DeviceIoControl.Type3InputBuffer = in_buff;
        break;
    }

    irp->RequestorMode = KernelMode;
    irp->UserBuffer = out_buff;
    irp->UserIosb = iosb;
    irp->UserEvent = event;
    irp->Tail.Overlay.Thread = (PETHREAD)KeGetCurrentThread();
    return irp;
}

PIRP WINAPI IoBuildAsynchronousFsdRequest( ULONG major_function, DEVICE_OBJECT *device,
                                           void *buffer, ULONG length,
                                           LARGE_INTEGER *start_offset,
                                           IO_STATUS_BLOCK *iosb )
{
    PIRP irp;
    PIO_STACK_LOCATION irpsp;

    TRACE( "%lu, %p, %p, %lu, %p, %p\n",
           major_function, device, buffer, length, start_offset, iosb );

    if (!(irp = IoAllocateIrp( device->StackSize, FALSE ))) return NULL;

    irpsp = IoGetNextIrpStackLocation( irp );
    irpsp->MajorFunction = major_function;
    irpsp->DeviceObject = NULL;
    irpsp->CompletionRoutine = NULL;

    irp->AssociatedIrp.SystemBuffer = buffer;

    if (device->Flags & DO_DIRECT_IO)
    {
        MDL *mdl = IoAllocateMdl( buffer, length, FALSE, FALSE, irp );
        if (!mdl)
        {
            IoFreeIrp( irp );
            return NULL;
        }

        mdl->MdlFlags |= MDL_MAPPED_TO_SYSTEM_VA;
        mdl->MappedSystemVa = buffer;
    }

    switch (major_function)
    {
    case IRP_MJ_READ:
        irpsp->Parameters.Read.Length = length;
        irpsp->Parameters.Read.ByteOffset.QuadPart = start_offset ? start_offset->QuadPart : 0;
        break;

    case IRP_MJ_WRITE:
        irpsp->Parameters.Write.Length = length;
        irpsp->Parameters.Write.ByteOffset.QuadPart = start_offset ? start_offset->QuadPart : 0;
        break;
    }

    irp->RequestorMode = KernelMode;
    irp->UserIosb = iosb;
    irp->UserEvent = NULL;
    irp->UserBuffer = buffer;
    irp->Tail.Overlay.Thread = (PETHREAD)KeGetCurrentThread();
    return irp;
}

PIRP WINAPI IoBuildSynchronousFsdRequest( ULONG major_function, PDEVICE_OBJECT device,
                                          PVOID buffer, ULONG length,
                                          PLARGE_INTEGER start_offset, PKEVENT event,
                                          PIO_STATUS_BLOCK iosb )
{
    PIRP irp;

    TRACE( "%lu, %p, %p, %lu, %p, %p\n",
           major_function, device, buffer, length, start_offset, iosb );

    if (!(irp = IoBuildAsynchronousFsdRequest( major_function, device, buffer, length,
                                               start_offset, iosb )))
        return NULL;

    irp->UserEvent = event;
    return irp;
}

/***********************************************************************
 *              device objects
 */

NTSTATUS WINAPI IoCreateDevice( DRIVER_OBJECT *driver, ULONG ext_size,
                                UNICODE_STRING *name, DEVICE_TYPE type,
                                ULONG characteristics, BOOLEAN exclusive,
                                DEVICE_OBJECT **ret_device )
{
    DEVICE_OBJECT *device;

    TRACE( "(%p, %lu, %s, %lu, %lx, %u, %p)\n", driver, ext_size,
           name ? debugstr_us(name) : "(null)", type, characteristics, exclusive, ret_device );

    if (!(device = (DEVICE_OBJECT *)calloc( 1, sizeof(DEVICE_OBJECT) + ext_size )))
        return STATUS_NO_MEMORY;

    device->Type = IO_TYPE_DEVICE;
    device->Size = sizeof(DEVICE_OBJECT);
    device->ReferenceCount = 1;
    device->DriverObject = driver;
    device->Characteristics = characteristics;
    device->DeviceExtension = device + 1;
    device->DeviceType = type;
    device->StackSize = 1;

    *ret_device = device;
    return STATUS_SUCCESS;
}

void WINAPI IoDeleteDevice( DEVICE_OBJECT *device )
{
    TRACE( "%p (refcount %d)\n", device, device->ReferenceCount );

    if (!--device->ReferenceCount) free( device );
}

DEVICE_OBJECT *WINAPI IoGetAttachedDevice( DEVICE_OBJECT *device )
{
    DEVICE_OBJECT *result = device;

    while (result->AttachedDevice) result = result->AttachedDevice;
    return result;
}

PDEVICE_OBJECT WINAPI IoAttachDeviceToDeviceStack( DEVICE_OBJECT *source,
                                                   DEVICE_OBJECT *target )
{
    TRACE( "%p, %p\n", source, target );

    target = IoGetAttachedDevice( target );
    /* the device above holds a reference to the device it attaches to, so
     * that the lower device survives until it is detached from */
    ObfReferenceObject( target );
    target->AttachedDevice = source;
    source->StackSize = target->StackSize + 1;
    return target;
}

void WINAPI IoDetachDevice( DEVICE_OBJECT *device )
{
    TRACE( "%p\n", device );
    device->AttachedDevice = NULL;
    ObDereferenceObject( device );
}

/***********************************************************************
 *              bus relation invalidation and child enumeration
 *
 * A bus driver calls IoInvalidateDeviceRelations() when the set of child
 * devices of a device changed (a device was plugged in or unplugged). dows
 * plays the role of the PnP manager here and re-enumerates synchronously:
 *
 *   1. send IRP_MN_QUERY_DEVICE_RELATIONS (BusRelations) to the top of the
 *      stack of the invalidated device; the bus driver answers with a
 *      DEVICE_RELATIONS array of its child PDOs,
 *   2. for each child that is not known yet, find the function driver to
 *      install: query the child's hardware and compatible IDs and look the
 *      ID up in the registry under Enum\<id>\Service (the entries written by
 *      dows_load_driver()), resolve the service to a DRIVER_OBJECT and call
 *      its AddDevice(); then start the new stack with IRP_MN_START_DEVICE,
 *   3. for each known child that the bus no longer reports, reap its device
 *      subtree depth-first, children first (like Wine's
 *      send_remove_device_irp): IRP_MN_SURPRISE_REMOVAL down the whole tree,
 *      then IRP_MN_REMOVE_DEVICE down it again. Drivers delete their own
 *      device objects while handling these IRPs.
 */

static NTSTATUS query_device_id( DEVICE_OBJECT *device, BUS_QUERY_ID_TYPE type, WCHAR **ret );
static NTSTATUS dows_send_pnp_irp( DEVICE_OBJECT *device, UCHAR minor );
static NTSTATUS query_bus_relations( DEVICE_OBJECT *device, DEVICE_RELATIONS **ret );

static std::mutex g_pnp_cs;
static std::map<const DEVICE_OBJECT *, std::vector<ObCnt<DEVICE_OBJECT>>> pnp_children;

static std::vector<ObCnt<DEVICE_OBJECT>> get_pnp_children( const DEVICE_OBJECT *parent )
{
    std::lock_guard<std::mutex> lock( g_pnp_cs );
    auto it = pnp_children.find( parent );
    if (it == pnp_children.end()) return {};
    return it->second;
}

static bool is_pnp_child( const DEVICE_OBJECT *parent, const DEVICE_OBJECT *child )
{
    std::lock_guard<std::mutex> lock( g_pnp_cs );
    auto it = pnp_children.find( parent );
    if (it == pnp_children.end()) return false;

    auto &children = it->second;
    return std::find( children.begin(), children.end(), child ) != children.end();
}

static void record_pnp_child( const DEVICE_OBJECT *parent, const ObCnt<DEVICE_OBJECT> &child )
{
    std::lock_guard<std::mutex> lock( g_pnp_cs );
    pnp_children[ parent ].push_back( child );
}

/* Collects the devices of the subtree rooted at a device that is going away,
 * children first (post-order), like Wine's send_remove_device_irp(). The
 * children the PnP manager installed itself are known through pnp_children();
 * additionally, the PDOs a function driver created for the device (hidclass.sys
 * and winexinput.sys create child PDOs from their IRP_MN_START_DEVICE handler)
 * are discovered by querying the device's bus relations: any PDO the driver
 * reports that the manager did not install is part of the driver's own stack
 * and gets reaped with it. */
/* Bus drivers reference the child devices they report in DEVICE_RELATIONS;
 * the consumer of the array (the PnP manager) must release those references. */
static void free_device_relations( DEVICE_RELATIONS *relations )
{
    for (ULONG i = 0; i < relations->Count; i++)
        if (relations->Objects[i]) ObDereferenceObject( relations->Objects[i] );
    ExFreePool( relations );
}

static void collect_device_subtree( DEVICE_OBJECT *device, std::vector<ObCnt<DEVICE_OBJECT>> &devices )
{
    std::vector<ObCnt<DEVICE_OBJECT>> children = get_pnp_children( device );

    {
        DEVICE_RELATIONS *relations = NULL;
        if (!query_bus_relations( device, &relations ))
        {
            for (ULONG i = 0; i < relations->Count; i++)
            {
                DEVICE_OBJECT *child = relations->Objects[i];
                if (child && !is_pnp_child( device, child ))
                    children.push_back( ObCnt<DEVICE_OBJECT>( child ) );
            }
            free_device_relations( relations );
        }
    }

    for (const ObCnt<DEVICE_OBJECT> &child : children)
        collect_device_subtree( child, devices );

    /* ownership begins here: *devices* keeps the subtree alive while it is
     * torn down */
    devices.emplace_back( device );
}

/* defined in the device interfaces section: drops the interface entries
 * of the given devices */
static void unregister_device_interfaces( const std::vector<ObCnt<DEVICE_OBJECT>> &devices );

/* Tears down the device subtree rooted at a device that is going away,
 * mirroring remove_device() in Wine's PnP manager: IRP_MN_SURPRISE_REMOVAL is
 * sent to the whole subtree (children first) first, then IRP_MN_REMOVE_DEVICE
 * to it again. Drivers delete their own device objects while handling the
 * removal IRPs, so the stack falls apart on its own; the manager drops its
 * bookkeeping for every device of the subtree. */
static void remove_device_subtree( DEVICE_OBJECT *device )
{
    std::vector<ObCnt<DEVICE_OBJECT>> devices;

    collect_device_subtree( device, devices );

    std::vector<ObCnt<DEVICE_OBJECT>> dropped;
    {
        std::lock_guard<std::mutex> lock( g_pnp_cs );
        for (const ObCnt<DEVICE_OBJECT> &dev : devices)
        {
            auto node = pnp_children.find( dev.get() );
            if (node != pnp_children.end())
            {
                for (auto &c : node->second) dropped.push_back( std::move( c ) );
                pnp_children.erase( node );
            }
            for (auto it = pnp_children.begin(); it != pnp_children.end();)
            {
                auto &vec = it->second;
                for (auto v = vec.begin(); v != vec.end();)
                {
                    if (*v == dev) { dropped.push_back( std::move( *v ) ); v = vec.erase( v ); }
                    else ++v;
                }
                if (vec.empty()) it = pnp_children.erase( it );
                else ++it;
            }
        }
    }
    dropped.clear();

    for (const ObCnt<DEVICE_OBJECT> &dev : devices)
        dows_send_pnp_irp( dev, IRP_MN_SURPRISE_REMOVAL );

    for (const ObCnt<DEVICE_OBJECT> &dev : devices)
        dows_send_pnp_irp( dev, IRP_MN_REMOVE_DEVICE );

    /* drop the interface entries of the subtree: they hold references on
     * their devices and would otherwise keep them alive forever */
    unregister_device_interfaces( devices );
}

/* Returns the name of the service that handles the given hardware ID, as
 * recorded by dows_load_driver() under Enum\<id>, or NULL. The returned
 * string is ExAllocatePool()ed. */
static WCHAR *find_service_for_hardware_id( const WCHAR *hardware_id )
{
    static const WCHAR enum_path[] = L"\\Registry\\Machine\\System\\CurrentControlSet\\Enum\\";
    static const WCHAR service_name[] = L"Service";
    WCHAR path[sizeof(enum_path) / sizeof(WCHAR) - 1 + MAX_DEVICE_ID_LEN + 1];
    UNICODE_STRING key_name, value_name;
    OBJECT_ATTRIBUTES attr = {0};
    HANDLE key;
    NTSTATUS status;
    ULONG size = 0;
    WCHAR *service = NULL;

    wcscpy( path, enum_path );
    wcscat( path, hardware_id );

    RtlInitUnicodeString( &key_name, path );
    RtlInitUnicodeString( &value_name, service_name );
    attr.Length = sizeof(attr);
    attr.ObjectName = &key_name;
    attr.Attributes = OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE;

    if ((status = NtOpenKey( &key, KEY_READ, &attr )))
    {
        TRACE( "no enum key for %ls: %#lx\n", debugstr_w( hardware_id ), status );
        return NULL;
    }

    NtQueryValueKey( key, &value_name, KeyValuePartialInformation, NULL, 0, &size );
    if (size)
    {
        KEY_VALUE_PARTIAL_INFORMATION *info;

        if ((info = (KEY_VALUE_PARTIAL_INFORMATION *)ExAllocatePool( NonPagedPool, size )))
        {
            status = NtQueryValueKey( key, &value_name, KeyValuePartialInformation, info, size, &size );
            if (!status && info->Type == REG_SZ && info->DataLength >= sizeof(WCHAR))
            {
                /* the stored value may not be NUL-terminated */
                ULONG len = info->DataLength / sizeof(WCHAR);

                if ((service = (WCHAR *)ExAllocatePool( NonPagedPool,
                        (len + 1) * sizeof(WCHAR) )))
                {
                    memcpy( service, info->Data, len * sizeof(WCHAR) );
                    service[len] = 0;
                }
            }
            ExFreePool( info );
        }
    }

    NtClose( key );
    return service;
}

/* Finds the function driver to install on a child PDO: queries its hardware
 * and compatible IDs and matches them against the services registered by
 * dows_load_driver(). */
static PDRIVER_OBJECT find_driver_for_device( DEVICE_OBJECT *device )
{
    static const BUS_QUERY_ID_TYPE id_types[] = { BusQueryHardwareIDs, BusQueryCompatibleIDs };
    unsigned int i;

    for (i = 0; i < ARRAYSIZE(id_types); i++)
    {
        WCHAR *ids;
        const WCHAR *id;

        if (query_device_id( device, id_types[i], &ids )) continue;

        /* the IDs may be a MULTI_SZ list */
        for (id = ids; *id; id += wcslen( id ) + 1)
        {
            WCHAR *service = find_service_for_hardware_id( id );
            PDRIVER_OBJECT driver;

            if (!service) continue;

            TRACE( "child %p id %ls is handled by service %ls\n", device, id, service );
            driver = dows_get_driver_object( service );
            ExFreePool( service );

            if (driver)
            {
                ExFreePool( ids );
                return driver;
            }

            TRACE( "service %ls for id %ls is not loaded\n", service, id );
        }

        ExFreePool( ids );
    }

    return NULL;
}

/* Installs a function driver on a newly reported child PDO and starts the
 * resulting device stack. The child is recorded so that it is not installed
 * again on the next invalidation. Takes ownership of a reference on the
 * child. */
static void install_child_device( const DEVICE_OBJECT *parent, const ObCnt<DEVICE_OBJECT>& child )
{
    PDRIVER_OBJECT driver = find_driver_for_device( child );
    NTSTATUS status;

    if (!driver)
    {
        TRACE( "no service installed for child %p, leaving it uninstalled\n", child );
        /* start the stack anyway: the PDOs created by hidclass.sys register
         * their device interfaces from their IRP_MN_START_DEVICE handler */
        record_pnp_child( parent, child );
        if ((status = dows_send_pnp_irp( child, IRP_MN_START_DEVICE )) != STATUS_SUCCESS)
            ERR( "IRP_MN_START_DEVICE on driverless child %p failed: %#lx\n", child.get(), status );
        return;
    }

    if (!driver->DriverExtension || !driver->DriverExtension->AddDevice)
    {
        ERR( "driver %p has no AddDevice for child %p\n", driver, child.get() );
        return;
    }

    TRACE( "installing child %p of %p with driver %p\n", child, parent, driver );

    if ((status = driver->DriverExtension->AddDevice( driver, child.get() )) != STATUS_SUCCESS)
    {
        ERR( "AddDevice of driver %p for child %p failed: %#lx\n", driver, child.get(), status );
        return;
    }

    record_pnp_child( parent, child );

    /* start the new stack from its topmost device */
    if ((status = dows_send_pnp_irp( child, IRP_MN_START_DEVICE )) != STATUS_SUCCESS)
        ERR( "IRP_MN_START_DEVICE on child %p failed: %#lx\n", child.get(), status );
}

struct relations_query
{
    NTSTATUS status;
    ULONG_PTR information;
};

/* dows frees the IRP in IoCompleteRequest(), so its IoStatus cannot be read
 * after IoCallDriver() returned: copy the result in the completion routine,
 * which runs before the IRP is freed. */
static NTSTATUS relations_query_complete( DEVICE_OBJECT *device, IRP *irp, void *context )
{
    relations_query *query = (relations_query *)context;

    query->status = irp->IoStatus.Status;
    query->information = irp->IoStatus.Information;
    return STATUS_SUCCESS;
}

/* Sends IRP_MN_QUERY_DEVICE_RELATIONS (BusRelations) to the top of the stack
 * of a device. On success *ret receives the ExAllocatePool()ed
 * DEVICE_RELATIONS, which the caller must ExFreePool(). */
static NTSTATUS query_bus_relations( DEVICE_OBJECT *device, DEVICE_RELATIONS **ret )
{
    relations_query query = { STATUS_NOT_SUPPORTED, 0 };
    NTSTATUS status;
    IRP *irp;
    IO_STACK_LOCATION *irpsp;

    ObCnt top( IoGetAttachedDevice( device ) );

    if (!(irp = IoAllocateIrp( 8, FALSE ))) return STATUS_NO_MEMORY;

    irpsp = IoGetNextIrpStackLocation( irp );
    irpsp->MajorFunction = IRP_MJ_PNP;
    irpsp->MinorFunction = IRP_MN_QUERY_DEVICE_RELATIONS;
    irpsp->Parameters.QueryDeviceRelations.Type = BusRelations;

    IoSetCompletionRoutine( irp, relations_query_complete, &query, TRUE, TRUE, FALSE );

    TRACE( "querying relations of %p\n", device );
    if ((status = IoCallDriver( top, irp )) == STATUS_PENDING)
    {
        ERR( "device %p returned STATUS_PENDING for QUERY_DEVICE_RELATIONS\n", device );
        status = STATUS_DEVICE_PROTOCOL_ERROR;
    }
    else status = query.status;

    if (!status)
    {
        if (!query.information) status = STATUS_NO_SUCH_DEVICE;
        else *ret = (DEVICE_RELATIONS *)query.information;
    }
    return status;
}

/* Serializes all device tree changes (child install / removal). Held by the
 * PnP worker while it processes a request, and by dows_shutdown_root_device(). */
static std::mutex g_pnp_work_cs;

static void process_bus_relations( DEVICE_OBJECT *device )
{
    ObCnt top( IoGetAttachedDevice( device ) );
    DEVICE_RELATIONS *relations = NULL;
    NTSTATUS status;
    ULONG i;

    if ((status = query_bus_relations( top, &relations )))
    {
        ERR( "failed to query relations of device %p: %#lx\n", device, status );
        return;
    }

    /* remove the children that are no longer reported by the bus, reaping
     * their whole device subtrees. Iterate over a copy: reaping drops the
     * bookkeeping entries as it goes. */
    std::vector<ObCnt<DEVICE_OBJECT>> children = get_pnp_children( top.get() );

    for (const ObCnt<DEVICE_OBJECT> &child : children)
    {
        for (i = 0; i < relations->Count; i++)
            if (relations->Objects[i] == child.get()) break;

        if (i == relations->Count)
        {
            remove_device_subtree( child.get() );
        }
    }

    for (i = 0; i < relations->Count; i++)
    {
        DEVICE_OBJECT *child = relations->Objects[i];

        if (child && !is_pnp_child( top.get(), child ))
            install_child_device( top.get(), ObCnt<DEVICE_OBJECT>( child ) );
    }

    free_device_relations( relations );
}

namespace {

class PnpWorker
{
public:
    void post( DEVICE_OBJECT *device )
    {
        std::lock_guard<std::mutex> lock( mutex_ );
        for (const auto &queued : queue_)
            if (queued.get() == device) return;  /* the pending request will see the latest state */

        queue_.emplace_back( device );
        if (!started_)
        {
            started_ = true;
            std::thread( [this] { run(); } ).detach();
        }
        cv_.notify_one();
    }

private:
    void run()
    {
        dows_thread_init();
        for (;;)
        {
            ObCnt<DEVICE_OBJECT> device;
            {
                std::unique_lock<std::mutex> lock( mutex_ );
                cv_.wait( lock, [this] { return !queue_.empty(); } );
                device = std::move( queue_.front() );
                queue_.pop_front();
            }

            std::lock_guard<std::mutex> work( g_pnp_work_cs );
            process_bus_relations( device.get() );
        }
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<ObCnt<DEVICE_OBJECT>> queue_;
    bool started_ = false;
};

PnpWorker &get_pnp_worker()
{
    static PnpWorker *worker = new PnpWorker;
    return *worker;
}

}  /* anonymous namespace */

void WINAPI IoInvalidateDeviceRelations( DEVICE_OBJECT *device, DEVICE_RELATION_TYPE type )
{
    TRACE( "device %p, relation %#x\n", device, type );

    if (type != BusRelations)
    {
        FIXME( "unsupported relation %#x on device %p\n", type, device );
        return;
    }

    get_pnp_worker().post( device );
}

/***********************************************************************
 *              device interfaces
 *
 * Wine's ntoskrnl keeps a red-black tree of device interfaces, creates
 * registry entries and symlinks and broadcasts device change notifications.
 * dows only records the registered interfaces, which is enough for class
 * drivers to bring their device stacks up. The interfaces are exposed to
 * the user-mode SetupDi/CM APIs below. The arrival/removal broadcasts are
 * sent by IoSetDeviceInterfaceState() below.
 */

struct DeviceInterface
{
    ObCnt<DEVICE_OBJECT> device;  /* keeps the device alive while registered */
    GUID class_guid;
    std::wstring link_name;
    bool enabled = false;

    bool matches_filter( const GUID *filter_class_guid, const WCHAR *instance_id, ULONG flags ) const
    {
        if (!(flags & CM_GET_DEVICE_INTERFACE_LIST_ALL_DEVICES) && !enabled) return FALSE;
        if (!IsEqualGUID( *filter_class_guid, class_guid )) return FALSE;

        if (instance_id && *instance_id)
        {
            size_t len = wcslen( instance_id );
            if (link_name.size() < len || link_name.compare( 0, len, instance_id, len ))
                return FALSE;
        }

        return TRUE;
    }
};

static std::mutex g_iface_cs;
static std::map<DEVICE_OBJECT *, std::vector<std::unique_ptr<DeviceInterface>>> g_device_interfaces;

struct CMNotification;

namespace {

const WCHAR *strip_nt_prefix( const WCHAR *path )
{
    if (!wcsncmp( path, L"\\??\\", 4 )) return path + 4;
    if (!wcsncmp( path, L"\\\\?\\", 4 )) return path + 4;
    return path;
}

bool interface_paths_equal( const WCHAR *a, const WCHAR *b )
{
    for (;; a++, b++)
    {
        WCHAR ca = towupper( *a ), cb = towupper( *b );

        if (ca != cb) return false;
        if (!ca) return true;
    }
}

struct InterfaceEvent
{
    GUID class_guid;
    std::wstring link;
    bool arrival;
    std::shared_ptr<CMNotification> target;

    void deliver();
};

class EventDispatcher
{
public:
    void post( InterfaceEvent event )
    {
        std::lock_guard<std::mutex> lock( mutex_ );
        queue_.push_back( std::move( event ) );
        if (!started_)
        {
            started_ = true;
            std::thread( [this] { run(); } ).detach();
        }
        cv_.notify_one();
    }

    static bool on_dispatcher_thread() { return in_dispatcher_; }

private:
    void run()
    {
        dows_thread_init();
        in_dispatcher_ = true;
        for (;;)
        {
            std::optional<InterfaceEvent> event;
            {
                std::unique_lock<std::mutex> lock( mutex_ );
                cv_.wait( lock, [this] { return !queue_.empty(); } );
                event = std::move( queue_.front() );
                queue_.pop_front();
            }
            event->deliver();
        }
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<InterfaceEvent> queue_;
    bool started_ = false;
    static thread_local bool in_dispatcher_;
};

thread_local bool EventDispatcher::in_dispatcher_ = false;

EventDispatcher &get_event_dispatcher()
{
    static EventDispatcher *dispatcher = new EventDispatcher;
    return *dispatcher;
}

}  /* anonymous namespace */

/* Sends a synchronous BusQueryDeviceID/BusQueryInstanceID request down the
 * stack of a device and returns the ExAllocatePool()ed id. */
static NTSTATUS query_device_id( DEVICE_OBJECT *device, BUS_QUERY_ID_TYPE type, WCHAR **ret )
{
    IRP *irp;
    IO_STACK_LOCATION *irpsp;
    IO_STATUS_BLOCK io;
    KEVENT event;

    KeInitializeEvent( &event, NotificationEvent, FALSE );

    if (!(irp = IoBuildSynchronousFsdRequest( IRP_MJ_PNP, device, NULL, 0, NULL, &event, &io )))
        return STATUS_NO_MEMORY;

    irpsp = IoGetNextIrpStackLocation( irp );
    irpsp->MinorFunction = IRP_MN_QUERY_ID;
    irpsp->Parameters.QueryId.IdType = type;

    if (IoCallDriver( device, irp ) == STATUS_PENDING)
        KeWaitForSingleObject( &event, Executive, KernelMode, FALSE, NULL );

    if (io.Status != STATUS_SUCCESS || !io.Information)
        return io.Status ? io.Status : STATUS_NO_MEMORY;

    *ret = (WCHAR *)io.Information;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI IoRegisterDeviceInterface( DEVICE_OBJECT *device, const GUID *class_guid,
                                           UNICODE_STRING *refstr, UNICODE_STRING *symbolic_link )
{
    WCHAR device_instance_id[MAX_DEVICE_ID_LEN];
    WCHAR *id;
    int len;
    NTSTATUS status;

    TRACE( "device %p, class_guid %s, refstr %s, symbolic_link %p\n",
           device, debugstr_guid( class_guid ), debugstr_us( refstr ), symbolic_link );

    /* build "<device id>\<instance id>" like Wine does */
    if ((status = query_device_id( device, BusQueryDeviceID, &id )))
    {
        ERR( "failed to get device id, status %#lx\n", status );
        return status;
    }
    wcscpy( device_instance_id, id );
    ExFreePool( id );

    len = wcslen( device_instance_id );
    if ((status = query_device_id( device, BusQueryInstanceID, &id )))
    {
        ERR( "failed to get instance id, status %#lx\n", status );
        return status;
    }
    device_instance_id[len] = '\\';
    wcscpy( device_instance_id + len + 1, id );
    ExFreePool( id );

    /* append "#{class guid}" */
    {
        size_t prefix_len = wcslen( device_instance_id );

        len = swprintf( device_instance_id + prefix_len,
                        MAX_DEVICE_ID_LEN - prefix_len,
                        L"#{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x}",
                        class_guid->Data1, class_guid->Data2, class_guid->Data3,
                        class_guid->Data4[0], class_guid->Data4[1], class_guid->Data4[2], class_guid->Data4[3],
                        class_guid->Data4[4], class_guid->Data4[5], class_guid->Data4[6], class_guid->Data4[7] );
        if (len < 0 || (size_t)len >= MAX_DEVICE_ID_LEN - prefix_len)
            return STATUS_BUFFER_TOO_SMALL;
    }

    if (refstr)
    {
        if (wcslen( device_instance_id ) + refstr->Length / sizeof(WCHAR) + 2 >= MAX_DEVICE_ID_LEN)
            return STATUS_BUFFER_TOO_SMALL;
        wcscat( device_instance_id, L"\\" );
        wcscat( device_instance_id, refstr->Buffer );
    }

    TRACE( "interface %s\n", debugstr_w( device_instance_id ) );

    auto iface = std::make_unique<DeviceInterface>();

    /* the entry keeps the device alive for as long as the interface is
     * registered: assigning an ObCnt to the member takes a reference */
    iface->device = ObCnt<DEVICE_OBJECT>( device );
    iface->class_guid = *class_guid;
    iface->link_name = device_instance_id;

    {
        std::lock_guard<std::mutex> lock( g_iface_cs );
        g_device_interfaces[device].push_back( std::move( iface ) );
    }

    if (symbolic_link)
    {
        WCHAR *buf = (WCHAR *)RtlAllocateHeap( GetProcessHeap(), 0,
                                               (wcslen( device_instance_id ) + 5) * sizeof(WCHAR) );
        if (!buf)
        {
            /* the interface stays registered, like Wine does */
            FIXME( "out of memory duplicating interface link name\n" );
        }
        else
        {
            swprintf( buf, wcslen( device_instance_id ) + 5, L"\\??\\%ls", device_instance_id );
            RtlInitUnicodeString( symbolic_link, buf );
        }
    }

    return STATUS_SUCCESS;
}

/***********************************************************************
 *              CM_Register_Notification / CM_Unregister_Notification
 *
 * Only device interface filters produce events: they are fired from
 * IoSetDeviceInterfaceState() and, like on Windows, a new registration
 * is also told about the interfaces that are already enabled.
 */

struct CMNotification
{
    CM_NOTIFY_FILTER filter;
    void *context;
    PCM_NOTIFY_CALLBACK callback;
    /* protected by dispatch_cs */
    std::mutex dispatch_cs;
    std::condition_variable dispatch_cv;
    bool cancelled = false;
    bool running = false;

    bool matches( const GUID &class_guid ) const
    {
        if (filter.FilterType != CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE) return false;
        if (filter.Flags & CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES) return true;
        return IsEqualGUID( filter.u.DeviceInterface.ClassGuid, class_guid );
    }

    void notify_interface( const GUID &class_guid, const std::wstring &link, bool arrival )
    {
        {
            std::lock_guard<std::mutex> lock( dispatch_cs );
            if (cancelled) return;
            running = true;
        }

        std::wstring path = L"\\\\?\\" + link;
        DWORD size = FIELD_OFFSET( CM_NOTIFY_EVENT_DATA, u.DeviceInterface.SymbolicLink[path.size() + 1] );
        std::vector<BYTE> buffer( size );
        auto data = (CM_NOTIFY_EVENT_DATA *)buffer.data();

        data->FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
        data->Reserved = 0;
        data->u.DeviceInterface.ClassGuid = class_guid;
        wcscpy( data->u.DeviceInterface.SymbolicLink, path.c_str() );

        callback( (HCMNOTIFICATION)this, context,
                  arrival ? CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL
                          : CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL,
                  data, size );

        {
            std::lock_guard<std::mutex> lock( dispatch_cs );
            running = false;
        }
        dispatch_cv.notify_all();
    }
};

static std::mutex g_cm_notify_cs;
static std::map<HCMNOTIFICATION, std::shared_ptr<CMNotification>> g_cm_notifications;

void InterfaceEvent::deliver()
{
    if (target)
    {
        target->notify_interface( class_guid, link, arrival );
        return;
    }
    else
    {
        std::wstring path = L"\\\\?\\" + link;
        size_t len = FIELD_OFFSET( DEV_BROADCAST_DEVICEINTERFACE_W, dbcc_name[path.size() + 1] );

        std::vector<BYTE> broadcast( len );
        auto hdr = (DEV_BROADCAST_DEVICEINTERFACE_W *)broadcast.data();

        hdr->dbcc_size = len;
        hdr->dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
        hdr->dbcc_reserved = 0;
        hdr->dbcc_classguid = class_guid;
        wcscpy( hdr->dbcc_name, path.c_str() );

        dows_send_device_change( arrival ? DBT_DEVICEARRIVAL : DBT_DEVICEREMOVECOMPLETE, (DEV_BROADCAST_HDR *)hdr );
    }
}

typedef std::vector<std::pair<HCMNOTIFICATION, std::shared_ptr<CMNotification>>> cm_targets;

/* g_cm_notify_cs must be held */
static cm_targets cm_collect_targets( const GUID &class_guid )
{
    cm_targets targets;
    for (auto &entry : g_cm_notifications)
        if (entry.second->matches( class_guid ))
            targets.emplace_back( entry.first, entry.second );
    return targets;
}


CONFIGRET WINAPI CM_Register_Notification( CM_NOTIFY_FILTER *filter, void *context,
                                           PCM_NOTIFY_CALLBACK callback, HCMNOTIFICATION *notify )
{
    TRACE( "%p, %p, %p, %p\n", filter, context, callback, notify );

    if (!filter || !callback || !notify) return CR_FAILURE;
    if (filter->cbSize < sizeof(*filter)) return CR_INVALID_DATA;
    if (filter->Flags & ~CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES) return CR_INVALID_FLAG;
    if (filter->FilterType >= CM_NOTIFY_FILTER_TYPE_MAX) return CR_INVALID_DATA;
    if (filter->FilterType != CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE)
    {
        if (filter->Flags) return CR_INVALID_FLAG;
        FIXME( "filter type %d only registers, no events are delivered\n", filter->FilterType );
    }

    auto entry = std::make_shared<CMNotification>();
    entry->filter = *filter;
    entry->context = context;
    entry->callback = callback;

    HCMNOTIFICATION handle = (HCMNOTIFICATION)entry.get();
    *notify = handle;
    {
        std::lock_guard<std::mutex> lock( g_cm_notify_cs );
        g_cm_notifications[handle] = entry;

        if (filter->FilterType == CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE)
        {
            std::lock_guard<std::mutex> ilock( g_iface_cs );
            for (auto &dev : g_device_interfaces)
                for (auto &iface : dev.second)
                    if (iface->enabled && entry->matches( iface->class_guid ))
                        get_event_dispatcher().post( { iface->class_guid, iface->link_name, true, entry } );
        }
    }

    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Unregister_Notification( HCMNOTIFICATION notify )
{
    TRACE( "%p\n", notify );

    std::shared_ptr<CMNotification> entry;
    {
        std::lock_guard<std::mutex> lock( g_cm_notify_cs );
        auto it = g_cm_notifications.find( notify );
        if (it == g_cm_notifications.end()) return CR_INVALID_POINTER;
        entry = std::move( it->second );
        g_cm_notifications.erase( it );
    }

    std::unique_lock<std::mutex> lock( entry->dispatch_cs );
    entry->cancelled = true;
    if (!EventDispatcher::on_dispatcher_thread())
        entry->dispatch_cv.wait( lock, [&entry] { return !entry->running; } );
    return CR_SUCCESS;
}

NTSTATUS WINAPI IoSetDeviceInterfaceState( UNICODE_STRING *name, BOOLEAN enable )
{
    WCHAR *buffer;
    ULONG length;
    bool found = false;
    GUID class_guid;

    TRACE( "interface %s, enable %u\n", debugstr_w( name->Buffer ), enable );

    /* callers pass the symbolic link name built by IoRegisterDeviceInterface(),
     * which may have the "\??\" prefix that is not part of the stored name */
    buffer = name->Buffer;
    length = name->Length;

    {
        static const WCHAR prefix[] = L"\\??\\";
        ULONG prefix_len = sizeof(prefix) / sizeof(WCHAR) - 1;

        if (length >= prefix_len * sizeof(WCHAR) &&
            !memcmp( buffer, prefix, prefix_len * sizeof(WCHAR) ))
        {
            buffer += prefix_len;
            length -= prefix_len * sizeof(WCHAR);
        }
    }

    std::wstring link( buffer, length / sizeof(WCHAR) );

    {
        /* g_cm_notify_cs first: see CM_Register_Notification() */
        std::lock_guard<std::mutex> cm_lock( g_cm_notify_cs );
        std::lock_guard<std::mutex> lock( g_iface_cs );

        for (auto &entry : g_device_interfaces)
        {
            for (auto &iface : entry.second)
            {
                if (iface->link_name != link) continue;
                found = true;

                if (iface->enabled == enable)
                    return enable ? STATUS_OBJECT_NAME_EXISTS : STATUS_OBJECT_NAME_NOT_FOUND;
                iface->enabled = enable;
                class_guid = iface->class_guid;
            }
        }

        if (!found)
        {
            ERR( "interface %s not found\n", debugstr_w( name->Buffer ) );
            return STATUS_OBJECT_NAME_NOT_FOUND;
        }

        get_event_dispatcher().post( { class_guid, link, (bool)enable, nullptr } );
        for (auto &target : cm_collect_targets( class_guid ))
            get_event_dispatcher().post( { class_guid, link, (bool)enable, target.second } );
    }

    return STATUS_SUCCESS;
}

/***********************************************************************
 *              device interface enumeration (cfgmgr32)
 *
 * Exposes the interfaces registered above to user-mode consumers through
 * the CM_Get_Device_Interface_*() APIs. dinput's joystick enumeration,
 * for example, lists the GUID_DEVINTERFACE_HID interfaces this way.
 */

/* Size in characters of the multi-string buffer that CM_Get_Device_Interface_ListW()
 * produces for the interfaces matching the filter, including the trailing
 * double null terminator. */
static ULONG device_interface_list_size( const GUID *class_guid, const WCHAR *instance_id, ULONG flags )
{
    ULONG size = 1;

    std::lock_guard<std::mutex> lock( g_iface_cs );
    for (auto &entry : g_device_interfaces)
        for (auto &iface : entry.second)
            if (iface->matches_filter( class_guid, instance_id, flags ))
                size += iface->link_name.size() + 1;
    return size + 1;
}

static std::wstring find_device_interface_link( const WCHAR *name )
{
    name = strip_nt_prefix( name );

    std::lock_guard<std::mutex> lock( g_iface_cs );
    for (auto &entry : g_device_interfaces)
        for (auto &iface : entry.second)
            if (interface_paths_equal( iface->link_name.c_str(), name )) return iface->link_name;
    return {};
}

/* Frees the interface entries of the given devices: the entries hold a
 * reference on their device, so they must go away with it. Called by
 * remove_device_subtree() once the devices have been torn down. */
static void unregister_device_interfaces( const std::vector<ObCnt<DEVICE_OBJECT>> &devices )
{
    std::vector<std::unique_ptr<DeviceInterface>> dropped;
    {
        std::lock_guard<std::mutex> lock( g_iface_cs );
        for (const ObCnt<DEVICE_OBJECT> &device : devices)
        {
            auto it = g_device_interfaces.find( device.get() );
            if (it == g_device_interfaces.end()) continue;
            for (auto &iface : it->second) dropped.push_back( std::move( iface ) );
            g_device_interfaces.erase( it );
        }
    }
}

CONFIGRET WINAPI CM_Get_Device_Interface_List_SizeW( ULONG *size, GUID *class_guid,
                                                     DEVINSTID_W instance_id, ULONG flags )
{
    TRACE( "%p, %s, %s, %#lx\n", size, debugstr_guid( class_guid ),
           debugstr_w( instance_id ), flags );

    if (!size || !class_guid) return CR_INVALID_POINTER;
    if (flags & ~CM_GET_DEVICE_INTERFACE_LIST_BITS) return CR_INVALID_FLAG;

    *size = device_interface_list_size( class_guid, instance_id, flags );
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Get_Device_Interface_ListW( GUID *class_guid, DEVINSTID_W instance_id,
                                                WCHAR *buffer, ULONG size, ULONG flags )
{
    ULONG used = 0;

    TRACE( "%s, %s, %p, %lu, %#lx\n", debugstr_guid( class_guid ), debugstr_w( instance_id ),
           buffer, size, flags );

    if (!class_guid || !buffer) return CR_INVALID_POINTER;
    if (flags & ~CM_GET_DEVICE_INTERFACE_LIST_BITS) return CR_INVALID_FLAG;

    std::lock_guard<std::mutex> lock( g_iface_cs );
    for (auto &entry : g_device_interfaces)
        for (auto &iface : entry.second)
        {
            ULONG len;

            if (!iface->matches_filter( class_guid, instance_id, flags )) continue;

            len = iface->link_name.size();
            if (used + len + 2 > size) return CR_BUFFER_SMALL;

            wmemcpy( buffer + used, iface->link_name.c_str(), len + 1 );
            used += len + 1;
        }

    buffer[used] = 0;  /* terminate the (possibly empty) list */
    return CR_SUCCESS;
}

CONFIGRET WINAPI CM_Get_Device_Interface_PropertyW( const WCHAR *iface, const DEVPROPKEY *key,
                                                    DEVPROPTYPE *type, BYTE *buffer, ULONG *size,
                                                    ULONG flags )
{
    const WCHAR *start;
    ULONG len;

    TRACE( "%s, %s, %p, %p, %lu, %#lx\n", debugstr_w( iface ), debugstr_guid( (const GUID *)key ),
           type, buffer, size ? *size : 0, flags );

    if (!iface || !key || !type || !size) return CR_INVALID_POINTER;

    if (!IsEqualDevPropKey( *key, DEVPKEY_Device_InstanceId ))
    {
        FIXME( "interface property %s not implemented\n", debugstr_guid( (const GUID *)key ) );
        return CR_NO_SUCH_VALUE;
    }

    std::wstring link = find_device_interface_link( iface );
    if (link.empty()) return CR_INVALID_RESOURCEID;

    /* the instance id is the "<device id>\<instance id>" part of the link
     * name, i.e. everything before the "#{class guid}" suffix */
    start = link.c_str();
    len = wcschr( start, L'#' ) ? wcschr( start, L'#' ) - start : link.size();

    /* the size is in bytes */
    ULONG needed = (len + 1) * sizeof(WCHAR);
    *type = DEVPROP_TYPE_STRING;
    if (!buffer || *size < needed)
    {
        *size = needed;
        return CR_BUFFER_SMALL;
    }

    wmemcpy( (WCHAR *)buffer, start, len );
    ((WCHAR *)buffer)[len] = 0;
    *size = needed;
    return CR_SUCCESS;
}

/***********************************************************************
 *              device interface enumeration (setupapi)
 *
 * User-mode consumers (xinput's controller enumeration, class drivers,
 * ...) enumerate the interfaces registered with IoRegisterDeviceInterface()
 * through the SetupDi* APIs. The set snapshots the link names of the
 * matching interfaces, so it owns its data and does not depend on the
 * lifetime of the interface registry.
 */

namespace {

struct device_info_set
{
    GUID class_guid;
    std::vector<std::wstring> paths;  /* "\\\\?\<interface link name>" */
};

}  // anonymous namespace

HDEVINFO WINAPI SetupDiGetClassDevsW(const GUID *clas, LPCWSTR enumstr, HWND parent, DWORD flags)
{
    TRACE( "%p, %s, %p, %#lx\n", clas, debugstr_w( enumstr ), parent, flags );

    if (!(flags & DIGCF_DEVICEINTERFACE) || !clas) abort();
    if (enumstr) FIXME( "enumerator %s ignored\n", debugstr_w( enumstr ) );

    auto set = new device_info_set();
    set->class_guid = *clas;

    /* enumerate the registered interfaces directly */
    {
        std::lock_guard<std::mutex> lock( g_iface_cs );
        for (auto &entry : g_device_interfaces)
            for (auto &iface : entry.second)
            {
                if (!IsEqualGUID( *clas, iface->class_guid )) continue;
                if ((flags & DIGCF_PRESENT) && !iface->enabled) continue;

                set->paths.emplace_back( L"\\\\?\\" );
                set->paths.back() += iface->link_name;
            }
    }

    TRACE( "set %p with %zu interface(s)\n", (void *)set, set->paths.size() );
    return (HDEVINFO)set;
}

BOOL WINAPI SetupDiEnumDeviceInterfaces(HDEVINFO set_handle, PSP_DEVINFO_DATA devinfo,
                                        const GUID *class_guid, DWORD index,
                                        PSP_DEVICE_INTERFACE_DATA data)
{
    const device_info_set *set = (const device_info_set *)set_handle;

    TRACE( "%p, %p, %s, %lu, %p\n", set_handle, devinfo, debugstr_guid( class_guid ), index, data );

    if (class_guid && !IsEqualGUID( *class_guid, set->class_guid ))
        abort();
    if (index >= set->paths.size())
        return FALSE;

    data->InterfaceClassGuid = set->class_guid;
    data->Flags = 0;
    data->Reserved = index;
    return TRUE;
}

BOOL WINAPI SetupDiGetDeviceInterfaceDetailW(HDEVINFO set_handle, PSP_DEVICE_INTERFACE_DATA data,
                                             PSP_DEVICE_INTERFACE_DETAIL_DATA_W detail,
                                             DWORD size, PDWORD required_size,
                                             PSP_DEVINFO_DATA devinfo)
{
    const device_info_set *set = (const device_info_set *)set_handle;
    std::wstring path;
    DWORD needed;

    TRACE( "%p, %p, %p, %lu, %p, %p\n", set_handle, data, detail, size, required_size, devinfo );

    if (data->Reserved >= set->paths.size())
    { SetLastError( ERROR_NO_MORE_ITEMS ); return FALSE; }

    path = set->paths[data->Reserved];

    needed = FIELD_OFFSET( SP_DEVICE_INTERFACE_DETAIL_DATA_W, DevicePath ) + (path.size() + 1) * sizeof(WCHAR);

    if (size < needed)
    {
        if (required_size) *required_size = needed;
        SetLastError( ERROR_INSUFFICIENT_BUFFER );
        return FALSE;
    }

    detail->cbSize = FIELD_OFFSET( SP_DEVICE_INTERFACE_DETAIL_DATA_W, DevicePath ) + sizeof(WCHAR);
    wmemcpy( detail->DevicePath, path.c_str(), path.size() + 1 );

    if (devinfo)
    {
        /* no per-device information set is tracked, only the class is known */
        if (devinfo->cbSize >= offsetof( SP_DEVINFO_DATA, ClassGuid ) + sizeof(GUID))
            devinfo->ClassGuid = set->class_guid;

        devinfo->DevInst = 0;
        devinfo->Reserved = 0;
    }

    return TRUE;
}

BOOL WINAPI SetupDiDestroyDeviceInfoList(HDEVINFO set_handle)
{
    TRACE( "%p\n", set_handle );

    if (set_handle && set_handle != INVALID_HANDLE_VALUE)
        delete (device_info_set *)set_handle;
    return TRUE;
}

/***********************************************************************
 *              IRP dispatch
 */

NTSTATUS WINAPI IoCallDriver( DEVICE_OBJECT *device, IRP *irp )
{
    PDRIVER_DISPATCH dispatch;
    IO_STACK_LOCATION *irpsp;

    --irp->CurrentLocation;
    irpsp = --irp->Tail.Overlay.CurrentStackLocation;
    irpsp->DeviceObject = device;

    if (!device->DriverObject || !device->DriverObject->MajorFunction[irpsp->MajorFunction])
    {
        ERR( "device %p has no dispatch for major function %#x\n",
             device, irpsp->MajorFunction );
        irp->IoStatus.Status = STATUS_INVALID_DEVICE_REQUEST;
        return STATUS_INVALID_DEVICE_REQUEST;
    }

    /* NB: do not assign dispatch inside the TRACE() arguments; TRACE is a
     * no-op in non-debug builds and would remove the assignment */
    dispatch = device->DriverObject->MajorFunction[irpsp->MajorFunction];

    TRACE_(relay)( "\1Call driver dispatch %p (device=%p,irp=%p)\n",
                   dispatch, device, irp );

    return dispatch( device, irp );
}

VOID WINAPI IoCompleteRequest( IRP *irp, UCHAR priority_boost )
{
    IO_STACK_LOCATION *irpsp;
    PIO_COMPLETION_ROUTINE routine;
    NTSTATUS status, stat;
    DEVICE_OBJECT *device;
    int call_flag = 0;

    TRACE( "%p %u\n", irp, priority_boost );

    status = irp->IoStatus.Status;
    while (irp->CurrentLocation <= irp->StackCount)
    {
        irpsp = irp->Tail.Overlay.CurrentStackLocation;
        routine = irpsp->CompletionRoutine;
        call_flag = 0;
        if (routine)
        {
            if ((irpsp->Control & SL_INVOKE_ON_SUCCESS) && STATUS_SUCCESS == status)
                call_flag = 1;
            if ((irpsp->Control & SL_INVOKE_ON_ERROR) && STATUS_SUCCESS != status)
                call_flag = 1;
            if ((irpsp->Control & SL_INVOKE_ON_CANCEL) && irp->Cancel)
                call_flag = 1;
        }
        ++irp->CurrentLocation;
        ++irp->Tail.Overlay.CurrentStackLocation;
        if (irp->CurrentLocation <= irp->StackCount)
            device = IoGetCurrentIrpStackLocation(irp)->DeviceObject;
        else
            device = NULL;
        irp->PendingReturned = !!(irpsp->Control & SL_PENDING_RETURNED);
        irpsp->Control = 0;
        if (call_flag)
        {
            TRACE( "calling %p( %p, %p, %p )\n", routine, device, irp, irpsp->Context );
            stat = routine( device, irp, irpsp->Context );
            TRACE( "CompletionRoutine returned %lx\n", stat );
            if (STATUS_MORE_PROCESSING_REQUIRED == stat) return;
        }
    }

    if (irp->Flags & IRP_DEALLOCATE_BUFFER)
        HeapFree( GetProcessHeap(), 0, irp->AssociatedIrp.SystemBuffer );
    if (irp->UserIosb) *irp->UserIosb = irp->IoStatus;
    if (irp->UserEvent) KeSetEvent( irp->UserEvent, IO_NO_INCREMENT, FALSE );

    IoFreeIrp( irp );
}

/* Sends a PnP minor-function IRP to the top of a device stack and returns
 * its (synchronous) status. The IRP is freed by IoCompleteRequest(). */
static NTSTATUS dows_send_pnp_irp( DEVICE_OBJECT *device, UCHAR minor )
{
    NTSTATUS status;
    IRP *irp;
    IO_STACK_LOCATION *irpsp;

    /* hold a reference on the device the IRP is sent to for the duration */
    ObCnt top( IoGetAttachedDevice( device ) );

    if (!(irp = IoAllocateIrp( 8, FALSE ))) return STATUS_NO_MEMORY;

    irpsp = IoGetNextIrpStackLocation( irp );
    irpsp->MajorFunction = IRP_MJ_PNP;
    irpsp->MinorFunction = minor;

    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;

    TRACE( "sending PnP minor %#x to %p\n", minor, device );
    if ((status = IoCallDriver( top, irp )) == STATUS_PENDING)
    {
        ERR( "device %p returned STATUS_PENDING for synchronous minor %#x\n", device, minor );
        status = STATUS_DEVICE_PROTOCOL_ERROR;
    }
    return status;
}

namespace {

/* Device extension of a root-enumerated PDO */
struct root_device
{
    WCHAR id[MAX_DEVICE_ID_LEN];  /* hardware id, e.g. L"root\\winebus" */
};

/* PnP dispatch of a root-enumerated PDO. The function driver above handles
 * everything of interest and passes IRPs down here, so most of this just
 * acknowledges them. */
NTSTATUS WINAPI root_pnp_dispatch( DEVICE_OBJECT *device, IRP *irp )
{
    IO_STACK_LOCATION *irpsp = IoGetCurrentIrpStackLocation( irp );
    struct root_device *root = (struct root_device *)device->DeviceExtension;
    NTSTATUS status = irp->IoStatus.Status;

    TRACE( "device %p, minor %#x\n", device, irpsp->MinorFunction );

    switch (irpsp->MinorFunction)
    {
    case IRP_MN_QUERY_DEVICE_RELATIONS:
        /* the function driver above already answered; keep its status */
        break;

    case IRP_MN_START_DEVICE:
    case IRP_MN_SURPRISE_REMOVAL:
    case IRP_MN_REMOVE_DEVICE:
        status = STATUS_SUCCESS;
        break;

    case IRP_MN_QUERY_CAPABILITIES:
    {
        PDEVICE_CAPABILITIES caps = irpsp->Parameters.DeviceCapabilities.Capabilities;
        if (caps)
        {
            ULONG size = caps->Size;
            memset( caps, 0, size );
            caps->Size = size;
            caps->Version = 1;
            caps->Address = 0xffffffff;
            caps->UINumber = 0xffffffff;
        }
        status = STATUS_SUCCESS;
        break;
    }

    case IRP_MN_QUERY_ID:
    {
        BUS_QUERY_ID_TYPE type = irpsp->Parameters.QueryId.IdType;
        const WCHAR *p;
        WCHAR *id = NULL;

        switch (type)
        {
        case BusQueryDeviceID:  /* enumerator, e.g. L"root" */
            p = wcsrchr( root->id, '\\' );
            if ((id = (WCHAR *)ExAllocatePool( NonPagedPool,
                    ((p ? p - root->id : wcslen( root->id )) + 1) * sizeof(WCHAR) )))
            {
                size_t len = p ? p - root->id : wcslen( root->id );
                memcpy( id, root->id, len * sizeof(WCHAR) );
                id[len] = 0;
            }
            break;

        case BusQueryInstanceID:  /* instance, e.g. L"winebus" */
            p = wcsrchr( root->id, '\\' );
            if ((id = (WCHAR *)ExAllocatePool( NonPagedPool,
                    (wcslen( p + 1 ) + 1) * sizeof(WCHAR) )))
                wcscpy( id, p + 1 );
            break;

        default:
            FIXME( "unhandled ID type %#x\n", type );
            break;
        }

        if (id)
        {
            irp->IoStatus.Information = (ULONG_PTR)id;
            status = STATUS_SUCCESS;
        }
        else status = STATUS_NO_MEMORY;
        break;
    }

    default:
        FIXME( "unhandled PnP minor function %#x\n", irpsp->MinorFunction );
        break;
    }

    irp->IoStatus.Status = status;
    IoCompleteRequest( irp, IO_NO_INCREMENT );
    return status;
}

/* Stand-in for the PnP manager: owns the root PDOs created by
 * dows_boot_root_device(). */
DRIVER_OBJECT *get_pnp_manager_driver( void )
{
    static DRIVER_OBJECT driver;
    static bool initialized;

    if (!initialized)
    {
        initialized = true;
        driver.Type = IO_TYPE_DRIVER;
        driver.Size = sizeof(driver);
        driver.MajorFunction[IRP_MJ_PNP] = root_pnp_dispatch;
    }
    return &driver;
}

}  // anonymous namespace

/* Creates the PDO of a root-enumerated device, calls the driver's AddDevice
 * with it and starts the device stack with IRP_MN_START_DEVICE. The PDO is
 * returned in *pdo so that it can be torn down with dows_shutdown_root_device(). */
NTSTATUS dows_boot_root_device( PDRIVER_OBJECT driver, const wchar_t *hardware_id,
                                DEVICE_OBJECT **pdo )
{
    NTSTATUS status;
    DEVICE_OBJECT *root_pdo = NULL;
    struct root_device *root;

    if (!driver || !hardware_id || !*hardware_id) return STATUS_INVALID_PARAMETER;
    if (!driver->DriverExtension || !driver->DriverExtension->AddDevice)
        return STATUS_NOT_IMPLEMENTED;

    status = IoCreateDevice( get_pnp_manager_driver(), sizeof(*root), NULL,
                             FILE_DEVICE_CONTROLLER, 0, FALSE, &root_pdo );
    if (status != STATUS_SUCCESS) return status;

    root = (struct root_device *)root_pdo->DeviceExtension;
    wcsncpy( root->id, hardware_id, ARRAYSIZE(root->id) - 1 );
    root->id[ARRAYSIZE(root->id) - 1] = 0;

    TRACE( "created PDO %p for root device %ls\n", root_pdo, hardware_id );

    if ((status = driver->DriverExtension->AddDevice( driver, root_pdo )) != STATUS_SUCCESS)
    {
        ERR( "AddDevice of driver %ls failed: %#lx\n", hardware_id, status );
        IoDeleteDevice( root_pdo );
        if (pdo) *pdo = NULL;
        return status;
    }

    /* start the device stack from its topmost device */
    if ((status = dows_send_pnp_irp( root_pdo, IRP_MN_START_DEVICE )) != STATUS_SUCCESS)
        ERR( "IRP_MN_START_DEVICE on %ls stack failed: %#lx\n", hardware_id, status );

    if (pdo) *pdo = root_pdo;
    return status;
}

/* Stops a root device started with dows_boot_root_device(): reaps the whole
 * device subtree rooted at the PDO (children first) and deletes the PDO.
 * The function drivers are expected to delete their own device objects while
 * handling the removal IRPs. */
NTSTATUS dows_shutdown_root_device( DEVICE_OBJECT *root_pdo )
{
    if (!root_pdo) return STATUS_INVALID_PARAMETER;

    std::lock_guard<std::mutex> work( g_pnp_work_cs );
    remove_device_subtree( root_pdo );
    IoDeleteDevice( root_pdo );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *              File handle detours for device I/O
 *
 * The HID consumers (dinput's joystick_hid.c, xinput's main.c and the hid
 * library) open device interface paths - the symbolic links returned by
 * CM_Get_Device_Interface_ListW() - with CreateFileW(), then issue
 * overlapped reads, synchronous writes, ioctls, cancels and closes
 * against them. The same files also use ordinary win32 handles (events,
 * threads, mutexes), so the entry points below must only detour handles
 * that were created by dows_CreateFileW() for a device interface path;
 * every other handle is passed through to the original implementation.
 *
 * A detoured handle is the address of a heap-allocated device_file: the
 * class driver (hidclass.sys) treats the FILE_OBJECT as an opaque queue
 * context, so each open creates its own hid_queue via IRP_MJ_CREATE.
 * Overlapped reads leave STATUS_PENDING in OVERLAPPED->Internal, matching
 * the convention dows_GetOverlappedResult() uses, and signal hEvent from
 * the IRP completion routine running in the device thread.
 */

namespace {

struct device_file;

/* An in-flight IRP against a device file. The result is copied into the
 * IOSB (the caller's OVERLAPPED viewed as one for overlapped requests, or
 * the caller's stack block for synchronous ones). Overlapped records are
 * freed by the completion routine, which owns them; synchronous records
 * wait on the record's event and are freed by the completion routine too,
 * once the last reference (held by concurrent cancels) is dropped. */
struct device_io_record
{
    IRP *irp;
    ObCnt<DEVICE_OBJECT> device; /* holds a reference on the PDO the IRP goes to */
    device_file *file;
    OVERLAPPED *overlapped;    /* NULL for synchronous requests */
    IO_STATUS_BLOCK *iosb;
    HANDLE event;              /* auto-reset, signalled on completion */
    HANDLE user_event;         /* overlapped->hEvent, signalled on completion */
    bool sync;
    bool done;
    LONG ref;                  /* one for the record list, one for the submitter while it runs,
                                * plus one per in-progress cancel */
};

struct device_file
{
    ObCnt<DEVICE_OBJECT> device; /* PDO the interface was registered on */
    FILE_OBJECT file_object;   /* zeroed; the class driver stores its queue in FsContext */
    LONG outstanding;          /* in-flight IRPs, decremented by the completion routine */
    LONG users;                /* detour calls currently using the file, see device_file_ref;
                                * protected by g_device_io_cs */
};

std::mutex g_device_io_cs;
std::map<HANDLE, device_file *> g_device_files;
std::list<device_io_record *> g_device_io_records;

/* Completion routine of a device IRP: copies the result into the IOSB,
 * removes the record from the global list and signals the waiters. Runs
 * inside IoCompleteRequest(), before the IRP is freed. Only stack-local
 * data is touched once the lock is dropped, so the record may be freed by
 * the last reference drop while this function is still unwinding. */
NTSTATUS WINAPI device_io_complete( DEVICE_OBJECT *device, IRP *irp, void *context )
{
    device_io_record *record = (device_io_record *)context;
    IO_STATUS_BLOCK *iosb;
    HANDLE event, user_event;
    bool sync, last_ref;

    {
        std::lock_guard<std::mutex> lock( g_device_io_cs );
        iosb = record->iosb;
        event = record->event;
        user_event = record->user_event;
        sync = record->sync;
        if (iosb)
        {
            if (record->overlapped)
            {
                /* Publish the result so the lock-free ReadAcquire() of
                 * overlapped->Internal in dows_GetOverlappedResult() can
                 * safely pair with a release store: InternalHigh first,
                 * then Internal as the last store. */
                record->overlapped->InternalHigh = irp->IoStatus.Information;
                WriteRelease( (LONG volatile *)&record->overlapped->Internal,
                              irp->IoStatus.Status );
            }
            else
                *iosb = irp->IoStatus;
        }

        g_device_io_records.remove( record );
        record->file->outstanding--;
        record->done = true;
        last_ref = !--record->ref;
    }

    if (user_event)
        SetEvent( user_event );

    if (sync)
        SetEvent( event );

    CloseHandle( event );
    if (last_ref) delete record;
    return STATUS_SUCCESS;
}

/* Issues an IRP against a device file. For overlapped requests the result
 * is copied into the OVERLAPPED by the completion routine, which also owns
 * the record; synchronous requests wait for completion and take the result
 * from *local_io. Returns the status IoCallDriver() returned. */
NTSTATUS device_io_submit( device_file *file, IRP *irp, OVERLAPPED *overlapped,
                           IO_STATUS_BLOCK *local_io )
{
    device_io_record *record = new device_io_record;
    NTSTATUS status;

    record->irp = irp;
    record->device = file->device;
    record->file = file;
    record->overlapped = overlapped;
    record->iosb = overlapped ? (IO_STATUS_BLOCK *)overlapped : local_io;
    record->event = CreateEventW( NULL, FALSE, FALSE, NULL );
    record->user_event = (overlapped && (ULONG_PTR)overlapped->hEvent > 1) ? overlapped->hEvent : NULL;
    record->sync = !overlapped;
    record->done = false;
    record->ref = 2;   /* one for the record list, one for this call */

    {
        std::lock_guard<std::mutex> lock( g_device_io_cs );
        file->outstanding++;
        g_device_io_records.push_back( record );
    }

    IoSetCompletionRoutine( irp, device_io_complete, record, TRUE, TRUE, TRUE );

    if (overlapped)
    {
        overlapped->Internal = STATUS_PENDING;
        overlapped->InternalHigh = 0;
    }

    status = IoCallDriver( record->device.get(), irp );

    if (status == STATUS_PENDING && !overlapped)
        WaitForSingleObject( record->event, INFINITE );

    {
        std::lock_guard<std::mutex> lock( g_device_io_cs );
        if (!record->done && status != STATUS_PENDING)
        {
            /* The driver failed without calling IoCompleteRequest(): discard
             * the record ourselves, nobody else will ever touch it again. */
            g_device_io_records.remove( record );
            file->outstanding--;
            CloseHandle( record->event );
        }
        if (!--record->ref) delete record;
    }
    return status;
}

/* Cancels an IRP the way the kernel's IoCancelIrp() does: marks it
 * cancelled and invokes the driver's cancel routine under the cancel
 * spinlock, if it still has one. */
void device_io_cancel_irp( DEVICE_OBJECT *device, IRP *irp )
{
    KIRQL irql;
    PDRIVER_CANCEL routine;

    IoAcquireCancelSpinLock( &irql );
    irp->Cancel = TRUE;
    routine = (PDRIVER_CANCEL)IoSetCancelRoutine( irp, NULL );
    if (routine)
    {
        irp->CancelIrql = irql;
        routine( device, irp );
    }
    else IoReleaseCancelSpinLock( irql );
}

/* Takes a reference on the in-flight requests of a device file, optionally
 * only the one associated with an overlapped structure, so that the
 * records survive their completion while their IRPs are cancelled. */
std::vector<device_io_record *> device_io_collect_pending( device_file *file, LPOVERLAPPED overlapped )
{
    std::vector<device_io_record *> records;
    std::lock_guard<std::mutex> lock( g_device_io_cs );

    for (device_io_record *record : g_device_io_records)
    {
        if (record->file != file) continue;
        if (overlapped && record->overlapped != overlapped) continue;
        record->ref++;
        records.push_back( record );
    }
    return records;
}

/* Cancels the collected records and drops the references. */
void device_io_release_cancelled( std::vector<device_io_record *> &records )
{
    for (device_io_record *record : records)
    {
        device_io_cancel_irp( record->device, record->irp );
        std::lock_guard<std::mutex> lock( g_device_io_cs );
        if (!--record->ref) delete record;
    }
}

/* Returns a handle on the PDO of the enabled device interface with the
 * given path, or an empty handle if the path does not name a registered
 * device interface. Only such paths may be detoured; everything else goes
 * to the real CreateFileW(). The caller owns the returned reference. */
ObCnt<DEVICE_OBJECT> find_interface_device( const WCHAR *path )
{
    const WCHAR *name = strip_nt_prefix( path );

    std::lock_guard<std::mutex> lock( g_iface_cs );
    for (auto &entry : g_device_interfaces)
        for (auto &iface : entry.second)
            if (iface->enabled && interface_paths_equal( name, strip_nt_prefix( iface->link_name.c_str() )))
            {
                /* the caller keeps a reference on the PDO for as long as it uses
                 * the device; it is released when the file handle is closed */
                return ObCnt<DEVICE_OBJECT>( IoGetAttachedDevice( iface->device ));
            }
    return nullptr;
}

/* Opens a device interface path: creates the FILE_OBJECT the class driver
 * turns into a queue context with IRP_MJ_CREATE and registers the handle.
 * Takes ownership of the PDO reference held by *device. */
device_file *device_file_create( ObCnt<DEVICE_OBJECT> &&device )
{
    device_file *file = new device_file();
    IO_STATUS_BLOCK io = { STATUS_PENDING, 0 };
    IRP *irp;
    NTSTATUS status;

    file->device = std::move( device );

    if (!(irp = IoBuildSynchronousFsdRequest( IRP_MJ_CREATE, file->device, NULL, 0, NULL, NULL, NULL )))
        goto error;
    irp->Tail.Overlay.OriginalFileObject = &file->file_object;

    status = device_io_submit( file, irp, NULL, &io );
    if (status != STATUS_SUCCESS || io.Status != STATUS_SUCCESS)
    {
        ERR( "IRP_MJ_CREATE on device failed: %#lx (%#lx)\n", status, io.Status );
        goto error;
    }

    {
        std::lock_guard<std::mutex> lock( g_device_io_cs );
        g_device_files[(HANDLE)file] = file;
    }
    return file;

error:
    delete file;
    return NULL;
}

class device_file_ref
{
public:
    device_file_ref() : file_( NULL ) {}
    explicit device_file_ref( device_file *file ) : file_( file ) {}
    device_file_ref( const device_file_ref & ) = delete;
    device_file_ref &operator=( const device_file_ref & ) = delete;
    ~device_file_ref()
    {
        if (!file_) return;
        std::lock_guard<std::mutex> lock( g_device_io_cs );
        file_->users--;
    }

    device_file *operator->() const { return file_; }
    operator device_file *() const { return file_; }
    explicit operator bool() const { return file_ != NULL; }

private:
    device_file *file_;
};

device_file_ref get_device_file( HANDLE handle )
{
    std::lock_guard<std::mutex> lock( g_device_io_cs );

    auto it = g_device_files.find( handle );
    if (it == g_device_files.end()) return device_file_ref();
    it->second->users++;
    return device_file_ref( it->second );
}

}  /* anonymous namespace */

extern "C" {

/*****************************************************************************
 *              dows_CreateFileW detour
 */
HANDLE WINAPI dows_CreateFileW( LPCWSTR filename, DWORD access, DWORD sharing,
                                LPSECURITY_ATTRIBUTES sa, DWORD creation, DWORD flags,
                                HANDLE template_file )
{
    device_file *file;

    if (!filename)
        return NULL;

    /* the reference on the PDO is owned by device; it is either moved into
     * the file handle below or released here */
    ObCnt<DEVICE_OBJECT> device( find_interface_device( filename ) );
    if (!device)
        return NULL;

    TRACE( "opening device interface %ls\n", debugstr_w( filename ) );

    if (!(file = device_file_create( std::move( device ))))
    {
        SetLastError( ERROR_ACCESS_DENIED );
        return INVALID_HANDLE_VALUE;
    }
    return (HANDLE)file;
}

/*****************************************************************************
 *              dows_ReadFile detour
 */
BOOL WINAPI dows_ReadFile( HANDLE file, LPVOID buffer, DWORD count, LPDWORD result,
                           LPOVERLAPPED overlapped )
{
    device_file_ref df = get_device_file( file );
    IO_STATUS_BLOCK io = { STATUS_PENDING, 0 };
    PIO_STATUS_BLOCK iosb;
    NTSTATUS status;
    IRP *irp;

    if (!df) return ReadFile( file, buffer, count, result, overlapped );

    if (result) *result = 0;

    if (!(irp = IoBuildSynchronousFsdRequest( IRP_MJ_READ, df->device, buffer, count,
                                              NULL, NULL, NULL )))
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    irp->Tail.Overlay.OriginalFileObject = &df->file_object;

    if (overlapped)
    {
        ResetEvent(overlapped->hEvent);
    }

    /* overlapped requests return as soon as the IRP is queued; the class
     * driver signals hEvent from the IRP completion routine */
    status = device_io_submit( df, irp, overlapped, &io );

    if (overlapped)
    {
        /* pairs with the WriteRelease() in device_io_complete() */
        status = ReadAcquire( (LONG *)&overlapped->Internal );
        if (status == STATUS_PENDING)
        {
            SetLastError( ERROR_IO_PENDING );
            return FALSE;
        }

        iosb = (PIO_STATUS_BLOCK)overlapped;
    }
    else
    {
        /* a failed dispatch never completes the IRP, so io.Status is still
         * STATUS_PENDING and the IoCallDriver() status is the real one */
        status = io.Status != STATUS_PENDING ? io.Status : status;
        iosb = &io;
    }

    if (result && NT_SUCCESS(status)) *result = iosb->Information;
    if (NT_SUCCESS(status)) return TRUE;

    SetLastError( RtlNtStatusToDosError( status ));
    return FALSE;
}

/*****************************************************************************
 *              dows_WriteFile detour
 */
BOOL WINAPI dows_WriteFile( HANDLE file, LPCVOID buffer, DWORD count, LPDWORD result,
                            LPOVERLAPPED overlapped )
{
    device_file_ref df = get_device_file( file );
    IO_STATUS_BLOCK io = { STATUS_PENDING, 0 };
    PIO_STATUS_BLOCK iosb;
    NTSTATUS status;
    IRP *irp;

    if (!df) return WriteFile( file, buffer, count, result, overlapped );

    if (result) *result = 0;

    if (!(irp = IoBuildSynchronousFsdRequest( IRP_MJ_WRITE, df->device, (PVOID)buffer, count,
                                              NULL, NULL, NULL )))
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    irp->Tail.Overlay.OriginalFileObject = &df->file_object;

    status = device_io_submit( df, irp, overlapped, &io );

    if (overlapped)
    {
        /* pairs with the WriteRelease() in device_io_complete() */
        status = ReadAcquire( (LONG *)&overlapped->Internal );
        if (status == STATUS_PENDING)
        {
            SetLastError( ERROR_IO_PENDING );
            return FALSE;
        }
        iosb = (PIO_STATUS_BLOCK)overlapped;
    }
    else
    {
        status = io.Status != STATUS_PENDING ? io.Status : status;
        iosb = &io;
    }

    if (result && NT_SUCCESS(status)) *result = iosb->Information;
    if (NT_SUCCESS(status)) return TRUE;

    SetLastError( RtlNtStatusToDosError( status ));
    return FALSE;
}

/*****************************************************************************
 *              dows_DeviceIoControl detour
 */
BOOL WINAPI dows_DeviceIoControl( HANDLE file, DWORD code, LPVOID in_buffer, DWORD in_size,
                                  LPVOID out_buffer, DWORD out_size, LPDWORD returned,
                                  LPOVERLAPPED overlapped )
{
    device_file_ref df = get_device_file( file );
    IO_STATUS_BLOCK io = { STATUS_PENDING, 0 };
    NTSTATUS status;
    IRP *irp;

    if (!df) return DeviceIoControl( file, code, in_buffer, in_size, out_buffer, out_size,
                                     returned, overlapped );

    if (!(irp = IoBuildDeviceIoControlRequest( code, df->device, in_buffer, in_size,
                                               out_buffer, out_size, FALSE, NULL, NULL )))
    {
        SetLastError( ERROR_NOT_ENOUGH_MEMORY );
        return FALSE;
    }
    irp->Tail.Overlay.OriginalFileObject = &df->file_object;

    /* Run the IRP to completion even if the caller asked for overlapped I/O:
     * hidclass reports requests that go down to the minidriver complete
     * asynchronously, but the caller (hid's sync_ioctl()) only waits on
     * hEvent afterwards, so blocking here is equivalent. */
    device_io_submit( df, irp, NULL, &io );
    status = io.Status;

    if (returned && NT_SUCCESS(status)) *returned = io.Information;

    if (overlapped)
    {
        overlapped->Internal = status;
        overlapped->InternalHigh = io.Information;
        if ((ULONG_PTR)overlapped->hEvent > 1) SetEvent( overlapped->hEvent );
    }

    if (NT_SUCCESS(status)) return TRUE;

    SetLastError( RtlNtStatusToDosError( status ));
    return FALSE;
}

/*****************************************************************************
 *              dows_GetOverlappedResult detour
 */
BOOL WINAPI dows_GetOverlappedResult( HANDLE file, LPOVERLAPPED overlapped,
                                      LPDWORD result, BOOL wait )
{
    return GetOverlappedResult( overlapped->hEvent, overlapped, result, wait );
}

/*****************************************************************************
 *              dows_CancelIoEx detour
 */
BOOL WINAPI dows_CancelIoEx( HANDLE file, LPOVERLAPPED overlapped )
{
    std::vector<device_io_record *> records;
    device_file_ref df = get_device_file( file );

    if (!df) return CancelIoEx( file, overlapped );

    /* CancelIoEx(handle, NULL) cancels every in-flight request; a specific
     * overlapped structure cancels only the request issued with it. */
    records = device_io_collect_pending( df, overlapped );
    device_io_release_cancelled( records );
    return TRUE;
}

/*****************************************************************************
 *              dows_CloseHandle detour
 */
BOOL WINAPI dows_CloseHandle( HANDLE handle )
{
    std::vector<device_io_record *> records;
    device_file *file = NULL;
    IO_STATUS_BLOCK io = { STATUS_PENDING, 0 };
    IRP *irp;
    int spins;

    {
        std::lock_guard<std::mutex> lock( g_device_io_cs );

        auto it = g_device_files.find( handle );
        if (it != g_device_files.end())
        {
            file = it->second;
            g_device_files.erase( it );
        }
    }

    /* not a detoured handle: real kernel handles pass through unchanged */
    if (!file) return CloseHandle( handle );

    /* Cancel in-flight requests first: hid_queue_destroy() below completes
     * the queued ones and frees their IRPs, so cancelling afterwards would
     * touch dangling pointers. The references keep the records alive
     * meanwhile. */
    records = device_io_collect_pending( file, NULL );
    device_io_release_cancelled( records );

    /* tell the class driver to destroy the queue, completing any request
     * that raced with the cancel pass above */
    if ((irp = IoBuildSynchronousFsdRequest( IRP_MJ_CLOSE, file->device, NULL, 0,
                                             NULL, NULL, NULL )))
    {
        irp->Tail.Overlay.OriginalFileObject = &file->file_object;
        device_io_submit( file, irp, NULL, &io );
    }

    /* wait for the completion routines to drain the record list; the
     * records themselves are freed once our references are dropped */
    for (spins = 0; spins < 5000; spins++)
    {
        bool idle;

        {
            std::lock_guard<std::mutex> lock( g_device_io_cs );
            idle = !file->outstanding && !file->users;
        }
        if (idle) break;
        Sleep( 1 );
    }

    {
        std::lock_guard<std::mutex> lock( g_device_io_cs );
        if (file->outstanding || file->users)
        {
            /* a completion routine may still dereference the file later on;
             * leak it rather than risk a use-after-free */
            ERR( "leaking device file %p with %d outstanding requests, %d users\n", file,
                 (int)file->outstanding, (int)file->users );
            return TRUE;
        }
    }
    delete file;
    return TRUE;
}

}  /* extern "C" */
