#include "windows.h"
#include <winternl.h>
#include "ntstatus.h"

#include <sys/sysinfo.h>
#include <stdlib.h>

NTSTATUS WINAPI NtQuerySystemInformation(SYSTEM_INFORMATION_CLASS SystemInformationClass, PVOID info, ULONG silen, PULONG ReturnLength)
{
    NTSTATUS ret;
    switch (SystemInformationClass)
    {
    case SystemBasicInformation:
    {
        SYSTEM_BASIC_INFORMATION sbi = (SYSTEM_BASIC_INFORMATION){};
        struct sysinfo sinfo;
        const int page_size = 4096;
        const int granularity_mask = 0xffff;

        if (!sysinfo(&sinfo))
        {
            ULONG64 total = (ULONG64)sinfo.totalram * sinfo.mem_unit;
            sbi.MmHighestPhysicalPage = max(1, total / page_size);
        }

        sbi.PageSize                = 4096;
        sbi.MmLowestPhysicalPage    = 1;
        sbi.MmNumberOfPhysicalPages = sbi.MmHighestPhysicalPage - sbi.MmLowestPhysicalPage;
        sbi.AllocationGranularity   = granularity_mask + 1;
        sbi.LowestUserAddress       = (void *)0x10000;
        sbi.HighestUserAddress      = (void*) 0x7ffffffffffff000;

        ULONG len = sizeof(sbi);
        if (silen == len)
        {
            if (!info) ret = STATUS_ACCESS_VIOLATION;
            else memcpy( info, &sbi, len);
        }
        else ret = STATUS_INFO_LENGTH_MISMATCH;
        break;
    }
    default:
        abort();
    }

    return ret;
}
