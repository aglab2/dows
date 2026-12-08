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
 * loaded with dows_load_driver():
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
    /* FIXME: free the MDL chain and buffered I/O once those are implemented */
    free( irp );
}

/* Minimal event signaling; the waiter bookkeeping of Wine's sync.c is not
 * implemented yet. */
LONG WINAPI KeSetEvent( PRKEVENT event, KPRIORITY increment, BOOLEAN wait )
{
    TRACE( "event %p, increment %ld, wait %u\n", event, increment, wait );
    return InterlockedExchange( &event->Header.SignalState, TRUE );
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
 * dows_load_driver(). */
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