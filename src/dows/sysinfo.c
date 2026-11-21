#include "windows.h"
#include <winternl.h>
#include "ntstatus.h"

#include <sys/fcntl.h>
#include <sys/errno.h>
#include <sys/sysinfo.h>
#include <stdlib.h>
#include <unistd.h>

static void read_dev_urandom( void *buf, ULONG len )
{
    int fd = open( "/dev/urandom", O_RDONLY );
    if (fd != -1)
    {
        int ret;
        do
        {
            ret = read( fd, buf, len );
        }
        while (ret == -1 && errno == EINTR);
        close( fd );
    }
}

static void get_random( void *buf, ULONG len )
{
    read_dev_urandom( buf, len );
}

NTSTATUS WINAPI NtQuerySystemInformation(SYSTEM_INFORMATION_CLASS class,
                                          void *info, ULONG size, ULONG *ret_size)
{
    ULONG len = 0;
    NTSTATUS ret;
    switch (class)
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
        if (size == len)
        {
            if (!info) ret = STATUS_ACCESS_VIOLATION;
            else memcpy( info, &sbi, len);
        }
        else ret = STATUS_INFO_LENGTH_MISMATCH;
        break;
    }

    case SystemInterruptInformation: /* 23 */
    {
        len = 1 * sizeof(SYSTEM_INTERRUPT_INFORMATION);
        if (size >= len)
        {
            if (!info) ret = STATUS_ACCESS_VIOLATION;
            else get_random( info, len );
        }
        else ret = STATUS_INFO_LENGTH_MISMATCH;
        break;
    }

    default:
        abort();
    }

    return ret;
}
