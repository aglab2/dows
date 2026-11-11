#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#include "tools/wrc/wrctypes.h"

#pragma pack(push, 1)
struct ResourceHeader
{
    uint32_t ResSize;      /* 0x00: Total size of resource in bytes */
    uint32_t HeaderSize;   /* 0x04: Size of this header (0x20 = 32) */
    uint16_t ResType;      /* 0x08: Resource type (0xffff = RT_USEVALUE) */
    uint16_t Type;         /* 0x0A: Actual type value or RT_CUSTOM */
    uint16_t ResName;      /* 0x0C: Resource name (0xffff = use ordinal) */
    uint16_t Name;         /* 0x0E: Actual name/ordinal value */
    uint32_t DataVersion;  /* 0x10: Version number of the resource data format */
    uint16_t MemOptions;   /* 0x14: Memory options (WRC_MO_* flags) */
    uint16_t Language;     /* 0x16: Language ID */
    uint32_t Version;      /* 0x18: Resource version */
    uint32_t Characteristics; /* 0x1C: Resource characteristics */
};
#pragma pack(pop)

static void dump_rsrc_header(const struct ResourceHeader* hdr)
{
    printf("ResSize=%u\n", hdr->ResSize);
    printf("HeaderSize=%u\n", hdr->HeaderSize);
    printf("ResType=0x%04x (%s)\n", hdr->ResType, hdr->ResType == 0xffff ? "RT_USEVALUE" : "RT_CUSTOM");
    printf("Type=%u\n", hdr->Type);
    printf("ResName=0x%04x (%s)\n", hdr->ResName, hdr->ResName == 0xffff ? "name is ordinal" : "name is string");
    printf("Name=%u\n", hdr->Name);
    printf("DataVersion=%u\n", hdr->DataVersion);
    printf("MemOptions=0x%04x\n", hdr->MemOptions);
    printf("Language=0x%04x\n", hdr->Language);
    printf("Version=%u\n", hdr->Version);
    printf("Characteristics=0x%08x\n", hdr->Characteristics);
    printf("\n");

}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.res>\n", argv[0]);
        return 1;
    }

    const char* filename = argv[1];
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror(filename);
        return 1;
    }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    uint8_t *buf = malloc(file_size);
    if (!buf) {
        fprintf(stderr, "Memory allocation failed\n");
        fclose(fp);
        return 1;
    }

    fread(buf, file_size, 1, fp);
    fclose(fp);

    printf("file_size=%d\n", file_size);

    struct ResourceHeader* hdr = (struct ResourceHeader*) buf;
    dump_rsrc_header(hdr);

    size_t hdr_size = hdr->HeaderSize + hdr->ResSize;
    struct ResourceHeader* rsrc = (struct ResourceHeader*) (buf + hdr_size);
    size_t consumed_size = hdr_size;
    while (consumed_size < file_size)
    {
        printf("%d\n", consumed_size);
        dump_rsrc_header(rsrc);
        size_t sz = rsrc->ResSize + rsrc->HeaderSize;
        rsrc = (struct ResourceHeader*) ((uint8_t*) rsrc + sz);
        consumed_size += sz;
    }

    printf("%d\n", consumed_size);

    free(buf);
    return 0;
}
