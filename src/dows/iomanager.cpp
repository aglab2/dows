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

#include <windows.h>
#include <winioctl.h>
#include <winternl.h>
#include <cfgmgr32.h>
#include <wchar.h>

#include "dows.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(pnp);

extern "C"
{
#include "ddk/wdm.h"
}

extern "C" {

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
 *              kernel synchronization
 *
 * dows has no kernel, so kernel objects are plain flag variables. IRPs
 * dispatched through IoCallDriver() complete synchronously on the caller's
 * thread, but bus threads also complete IRPs asynchronously, so waits poll
 * the signal state.
 * FIXME: implement proper waiter bookkeeping like Wine's sync.c.
 */

void WINAPI KeInitializeEvent( PRKEVENT event, EVENT_TYPE type, BOOLEAN state )
{
    TRACE( "event %p, type %u, state %u\n", event, type, state );

    RtlZeroMemory( event, sizeof(*event) );
    event->Header.SignalState = state;
    InitializeListHead( &event->Header.WaitListHead );
}

void WINAPI KeClearEvent( PRKEVENT event )
{
    TRACE( "event %p\n", event );
    event->Header.SignalState = FALSE;
}

/* Minimal event signaling; the waiter bookkeeping of Wine's sync.c is not
 * implemented yet. */
LONG WINAPI KeSetEvent( PRKEVENT event, KPRIORITY increment, BOOLEAN wait )
{
    TRACE( "event %p, increment %ld, wait %u\n", event, increment, wait );
    return InterlockedExchange( &event->Header.SignalState, TRUE );
}

// TODO: This looks very broken, move to sync.c
static NTSTATUS ke_wait_for_events( ULONG count, void **objects, WAIT_TYPE wait_type,
                                    LARGE_INTEGER *timeout )
{
    ULONGLONG start = GetTickCount64();

    for (;;)
    {
        ULONG i, signaled = 0;

        for (i = 0; i < count; i++)
            signaled += ((PRKEVENT)objects[i])->Header.SignalState != FALSE;

        if (wait_type == WaitAll ? signaled == count : signaled != 0)
            return STATUS_SUCCESS;

        if (timeout)
        {
            /* timeouts are negative 100ns intervals */
            ULONGLONG ms = (ULONGLONG)(timeout->QuadPart / -10000);
            if (GetTickCount64() - start >= ms) return STATUS_TIMEOUT;
        }

        Sleep( 0 );
    }
}

NTSTATUS WINAPI KeWaitForMultipleObjects( ULONG count, void **objects, WAIT_TYPE wait_type,
                                          KWAIT_REASON reason, KPROCESSOR_MODE mode,
                                          BOOLEAN alertable, LARGE_INTEGER *timeout,
                                          KWAIT_BLOCK *wait_block )
{
    TRACE( "%u, %p, %u\n", count, objects, wait_type );
    return ke_wait_for_events( count, objects, wait_type, timeout );
}

NTSTATUS WINAPI KeWaitForSingleObject( void *obj, KWAIT_REASON reason,
                                       KPROCESSOR_MODE mode, BOOLEAN alertable,
                                       LARGE_INTEGER *timeout )
{
    return ke_wait_for_events( 1, &obj, WaitAny, timeout );
}

/* dows does not dispatch on multiple processors yet, so spin locks are no-ops.
 * FIXME: add real locking once driver code actually runs concurrently. */

KIRQL WINAPI KeAcquireSpinLockRaiseToDpc( KSPIN_LOCK *lock )
{
    return 0;  /* PASSIVE_LEVEL */
}

void WINAPI KeReleaseSpinLock( KSPIN_LOCK *lock, KIRQL old_irql )
{
}

void WINAPI IoReleaseCancelSpinLock( KIRQL irql )
{
}

PKTHREAD WINAPI KeGetCurrentThread( void )
{
    FIXME( "stub: no kernel threads in dows\n" );
    return NULL;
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
        irp->AssociatedIrp.SystemBuffer = in_buff;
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

/* Simplified version of Wine's IoCreateDevice: no wineserver object name is
 * registered for the device, it is just a heap allocation. */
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
    TRACE( "%p\n", device );
    free( device );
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
    target->AttachedDevice = source;
    source->StackSize = target->StackSize + 1;
    return target;
}

void WINAPI IoDetachDevice( DEVICE_OBJECT *device )
{
    TRACE( "%p\n", device );
    device->AttachedDevice = NULL;
}

/* Bus relation invalidation. The child-device enumeration (QUERY_DEVICE_RELATIONS
 * -> install function driver -> START_DEVICE) is not implemented yet, so for
 * now this only acknowledges the invalidation. */
void WINAPI IoInvalidateDeviceRelations( DEVICE_OBJECT *device, DEVICE_RELATION_TYPE type )
{
    FIXME( "device %p, relation %#x: not implemented, ignoring\n", device, type );
}

/***********************************************************************
 *              device interfaces
 *
 * Wine's ntoskrnl keeps a red-black tree of device interfaces, creates
 * registry entries and symlinks and broadcasts device change notifications.
 * dows only records the registered interfaces, which is enough for class
 * drivers to bring their device stacks up.
 * FIXME: expose registered interfaces to the user-mode SetupDi/CM APIs and
 * send the arrival/removal broadcasts.
 */

struct device_interface
{
    LIST_ENTRY entry;
    DEVICE_OBJECT *device;
    GUID class_guid;
    UNICODE_STRING link_name;
    BOOLEAN enabled;
};

static LIST_ENTRY device_interfaces;

static void init_device_interfaces( void )
{
    static bool initialized;

    if (!initialized)
    {
        InitializeListHead( &device_interfaces );
        initialized = true;
    }
}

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
    struct device_interface *iface;
    WCHAR device_instance_id[MAX_DEVICE_ID_LEN];
    WCHAR *id;
    int len;
    NTSTATUS status;

    TRACE( "device %p, class_guid %s, refstr %s, symbolic_link %p\n",
           device, debugstr_guid( class_guid ), debugstr_us( refstr ), symbolic_link );

    init_device_interfaces();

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
                        L"#{%08lx-%04x-%04x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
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

    iface = (struct device_interface *)calloc( 1, sizeof(*iface) );
    if (!iface) return STATUS_NO_MEMORY;

    iface->device = device;
    iface->class_guid = *class_guid;

    /* the link name lives in heap memory so that the caller can free it with
     * RtlFreeUnicodeString() */
    {
        WCHAR *buf = (WCHAR *)RtlAllocateHeap( GetProcessHeap(), 0,
                                               (wcslen( device_instance_id ) + 1) * sizeof(WCHAR) );
        if (!buf)
        {
            free( iface );
            return STATUS_NO_MEMORY;
        }
        wcscpy( buf, device_instance_id );
        RtlInitUnicodeString( &iface->link_name, buf );
    }

    InsertTailList( &device_interfaces, &iface->entry );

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
            swprintf( buf, wcslen( device_instance_id ) + 5, L"\\??\\%s", device_instance_id );
            RtlInitUnicodeString( symbolic_link, buf );
        }
    }

    return STATUS_SUCCESS;
}

static struct device_interface *device_interface_from_entry( LIST_ENTRY *entry )
{
    return (struct device_interface *)((char *)entry - offsetof( struct device_interface, entry ));
}

NTSTATUS WINAPI IoSetDeviceInterfaceState( UNICODE_STRING *name, BOOLEAN enable )
{
    struct device_interface *iface;
    LIST_ENTRY *entry;

    TRACE( "interface %s, enable %u\n", debugstr_w( name->Buffer ), enable );

    for (entry = device_interfaces.Flink;
         entry != &device_interfaces; entry = entry->Flink)
    {
        iface = device_interface_from_entry( entry );
        if (iface->link_name.Length == name->Length &&
            !memcmp( iface->link_name.Buffer, name->Buffer, name->Length ))
            break;
    }

    if (entry == &device_interfaces)
    {
        ERR( "interface %s not found\n", debugstr_w( name->Buffer ) );
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }

    if (iface->enabled == enable)
        return enable ? STATUS_OBJECT_NAME_EXISTS : STATUS_OBJECT_NAME_NOT_FOUND;

    iface->enabled = enable;

    /* FIXME: create/remove the device symlink and broadcast
     * DBT_DEVICEARRIVAL/DBT_DEVICEREMOVECOMPLETE like Wine does */

    return STATUS_SUCCESS;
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
NTSTATUS dows_send_pnp_irp( DEVICE_OBJECT *device, UCHAR minor )
{
    NTSTATUS status;
    IRP *irp;
    IO_STACK_LOCATION *irpsp;

    device = IoGetAttachedDevice( device );

    if (!(irp = IoAllocateIrp( 8, FALSE ))) return STATUS_NO_MEMORY;

    irpsp = IoGetNextIrpStackLocation( irp );
    irpsp->MajorFunction = IRP_MJ_PNP;
    irpsp->MinorFunction = minor;

    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;

    TRACE( "sending PnP minor %#x to %p\n", minor, device );
    if ((status = IoCallDriver( device, irp )) == STATUS_PENDING)
    {
        ERR( "device %p returned STATUS_PENDING for synchronous minor %#x\n", device, minor );
        status = STATUS_DEVICE_PROTOCOL_ERROR;
    }
    return status;
}

}  /* extern "C" */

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

extern "C" {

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

/* Stops a root device started with dows_boot_root_device(): sends the removal
 * IRPs down the stack and deletes the PDO. The function driver is expected
 * to delete its own device objects while handling IRP_MN_REMOVE_DEVICE. */
NTSTATUS dows_shutdown_root_device( DEVICE_OBJECT *root_pdo )
{
    if (!root_pdo) return STATUS_INVALID_PARAMETER;

    dows_send_pnp_irp( root_pdo, IRP_MN_SURPRISE_REMOVAL );
    dows_send_pnp_irp( root_pdo, IRP_MN_REMOVE_DEVICE );

    IoDeleteDevice( root_pdo );
    return STATUS_SUCCESS;
}

}  /* extern "C" */