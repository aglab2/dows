#include <windows.h>

#include <cfgmgr32.h>
#include <setupapi.h>
#include <winternl.h>

#include "wine/plugplay.h"
extern "C"
{
#include "ddk/wdm.h"
}

#include <stdio.h>

extern "C"
{

HDEVNOTIFY __stdcall  I_ScRegisterDeviceNotification(HANDLE handle,DEV_BROADCAST_HDR *filter,device_notify_callback callback)
{
    printf("%s\n", __func__);
    return (HDEVNOTIFY) 1;
}

BOOL WINAPI I_ScUnregisterDeviceNotification(HDEVNOTIFY handle)
{
    printf("%s\n", __func__);
    return TRUE;
}

HDEVINFO WINAPI SetupDiGetClassDevsW(const GUID *clas, LPCWSTR enumstr, HWND parent, DWORD flags)
{
    printf("%s\n", __func__);
    return (HDEVINFO) 1;
}

BOOL WINAPI SetupDiEnumDeviceInterfaces(HDEVINFO, PSP_DEVINFO_DATA, const GUID *, DWORD, PSP_DEVICE_INTERFACE_DATA)
{
    printf("%s\n", __func__);
    return FALSE;
}

BOOL WINAPI SetupDiGetDeviceInterfaceDetailW(HDEVINFO, PSP_DEVICE_INTERFACE_DATA, PSP_DEVICE_INTERFACE_DETAIL_DATA_W, DWORD, PDWORD, PSP_DEVINFO_DATA)
{
    printf("%s\n", __func__);
    abort();
}

BOOL WINAPI SetupDiDestroyDeviceInfoList(HDEVINFO)
{
    printf("%s\n", __func__);
    return TRUE;
}

CONFIGRET WINAPI CM_Get_Device_Interface_PropertyW(const WCHAR *iface, const DEVPROPKEY *key, DEVPROPTYPE *type, BYTE *buffer, ULONG *size, ULONG flags)
{
    printf("%s\n", __func__);
    abort();
}

CONFIGRET WINAPI CM_Get_Device_Interface_ListW(GUID *class_, DEVINSTID_W interface_id, WCHAR *buffer, ULONG len, ULONG flags)
{
    printf("%s\n", __func__);
    abort();
}

CONFIGRET WINAPI CM_Get_Device_Interface_List_SizeW(ULONG *len, GUID *class_, DEVINSTID_W interface_id, ULONG flags)
{
    printf("%s\n", __func__);
    return -1;
}

void WINAPI IoDetachDevice(PDEVICE_OBJECT pdo)
{
    abort();
}

void WINAPI IoInvalidateDeviceRelations(PDEVICE_OBJECT,DEVICE_RELATION_TYPE)
{
    abort();
}

PDEVICE_OBJECT WINAPI IoAttachDeviceToDeviceStack(PDEVICE_OBJECT,PDEVICE_OBJECT)
{
    abort();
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

VOID      WINAPI IoCompleteRequest(IRP*,UCHAR)
{
    abort();
}

NTSTATUS  WINAPI IoCreateDevice(DRIVER_OBJECT*,ULONG,UNICODE_STRING*,DEVICE_TYPE,ULONG,BOOLEAN,DEVICE_OBJECT**)
{
    abort();
}

void      WINAPI IoDeleteDevice(DEVICE_OBJECT*)
{
    abort();
}

NTSTATUS  WINAPI IoCallDriver(DEVICE_OBJECT*,IRP*)
{
    abort();
}

void    FASTCALL ObfReferenceObject(void*)
{
    abort();
}

}
