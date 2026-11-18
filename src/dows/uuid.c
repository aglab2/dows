#include "rpc.h"

#include <uuid/uuid.h>
#include <fcntl.h>
#include <unistd.h>
#include "wine/debug.h"

BOOL WINAPI RtlGenRandom(PVOID RandomBuffer, ULONG RandomBufferLength)
{
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return FALSE;

    char *buf = RandomBuffer;
    ULONG remaining = RandomBufferLength;

    while (remaining > 0)
    {
        ssize_t ret = read(fd, buf, remaining);
        if (ret < 0)
        {
            close(fd);
            return FALSE;
        }
        buf += ret;
        remaining -= ret;
    }

    close(fd);
    return TRUE;
}

RPC_STATUS WINAPI UuidCreate(UUID *Uuid)
{
    RtlGenRandom(Uuid, sizeof(*Uuid));

    /* Clear the version bits and set the version (4) */
    Uuid->Data3 &= 0x0fff;
    Uuid->Data3 |= (4 << 12);
    /* Set the topmost bits of Data4 (clock_seq_hi_and_reserved) as
     * specified in RFC 4122, section 4.4.
     */
    Uuid->Data4[0] &= 0x3f;
    Uuid->Data4[0] |= 0x80;

    TRACE("%s\n", debugstr_guid(Uuid));

    return RPC_S_OK;
}
