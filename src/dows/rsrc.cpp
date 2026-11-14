#include "rsrc.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <stdlib.h>

HRSRC       WINAPI FindResourceW(HMODULE hm, LPCWSTR type, LPCWSTR name)
{
    abort();
}

HRSRC       WINAPI FindResourceA(HMODULE,LPCSTR,LPCSTR)
{
    abort();
}

HGLOBAL     WINAPI LoadResource(HMODULE hm, HRSRC rs)
{
    abort();
}

LPVOID      WINAPI LockResource(HGLOBAL rs)
{
    abort();
}

DWORD       WINAPI SizeofResource(HMODULE hm, HRSRC rs)
{
    abort();
}

BOOL        WINAPI FreeResource(HGLOBAL hm)
{
    abort();
}

HRSRC       WINAPI FindResourceExW(HMODULE hm, LPCWSTR type, LPCWSTR name, WORD lang)
{
    (void) hm;
    (void) type;
    (void) name;
    (void) lang;
    abort();
}

#include "../../tools/wrc/wrctypes.h"

static const char* type_name(uint16_t t) {
    switch(t) {
        case WRC_RT_CURSOR: return "CURSOR";
        case WRC_RT_BITMAP: return "BITMAP";
        case WRC_RT_ICON: return "ICON";
        case WRC_RT_MENU: return "MENU";
        case WRC_RT_DIALOG: return "DIALOG";
        case WRC_RT_STRING: return "STRING";
        case WRC_RT_FONTDIR: return "FONTDIR";
        case WRC_RT_FONT: return "FONT";
        case WRC_RT_ACCELERATOR: return "ACCELERATOR";
        case WRC_RT_RCDATA: return "RCDATA";
        case WRC_RT_MESSAGETABLE: return "MESSAGETABLE";
        case WRC_RT_GROUP_CURSOR: return "GROUP_CURSOR";
        case WRC_RT_GROUP_ICON: return "GROUP_ICON";
        case WRC_RT_VERSION: return "VERSION";
        default: return "?";
    }
}

/* Read a little-endian 16-bit value from buffer */
static uint16_t read_word(const uint8_t *p) {
    return p[0] | (p[1] << 8);
}

/* Read a little-endian 32-bit value from buffer */
static uint32_t read_dword(const uint8_t *p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24);
}

/* Read a null-terminated Unicode string (DWORD-aligned, no size prefix) */
static void read_unicode_string(const uint8_t *p, size_t max_bytes, char *out, size_t out_size) {
    size_t i = 0;
    size_t pos = 0;
    while (i + 4 <= max_bytes && pos < out_size - 2) {
        uint32_t dw = read_dword(p + i);
        if (dw == 0) break;
        if (dw < 0x80) {
            out[pos++] = (char)dw;
        } else if (dw < 0x100) {
            /* Single-byte extended ASCII */
            out[pos++] = (char)dw;
        } else if (dw < 0x10000) {
            /* BMP Unicode - store as UTF-8 approximation or just hex */
            snprintf(out + pos, out_size - pos, "<0x%04x>", dw);
            pos += strlen(out + pos);
        } else {
            snprintf(out + pos, out_size - pos, "<0x%04x>", dw);
            pos += strlen(out + pos);
        }
        i += 4;
    }
    out[pos] = '\0';
}

static void dump_header(const uint8_t *buf, size_t offset, size_t file_size) {
    uint32_t res_size = read_dword(buf + offset);
    uint32_t header_size = read_dword(buf + offset + 4);
    uint32_t res_type = read_word(buf + offset + 8);
    uint32_t type = read_word(buf + offset + 10);

    /* Total entry size: aligned to 4 bytes */
    size_t raw_entry_size = (size_t)res_size + header_size;
    size_t aligned_entry_size = (raw_entry_size + 3) & ~((size_t)3);
    size_t padding = aligned_entry_size - raw_entry_size;

    printf("=== Entry at offset 0x%04zx (entry #%d) ===\n", offset,
           (int)((offset == 0) ? 0 : 0)); /* filled in by caller */

    printf("  ResSize   = 0x%08x (%u bytes, content)\n", res_size, res_size);
    printf("  HeaderSize= 0x%08x (%u bytes, header)\n", header_size, header_size);
    printf("  Raw total = %zu bytes\n", raw_entry_size);
    printf("  Padded total = %zu bytes (%zu-byte padding to 4-byte align)\n",
           aligned_entry_size, padding);

    printf("  ResType   = 0x%04x", res_type);
    if (res_type == 0xffff) {
        printf(" (RT_USEVALUE)");
    } else {
        printf(" (RT_USERDEFINED)");
    }
    printf("\n");

    printf("  Type      = 0x%04x (%s)\n", type, type_name(type));

    /* Parse name field */
    /* The name starts at offset+12 and extends for (header_size - 12) bytes */
    size_t name_bytes = header_size - 12;
    uint32_t res_name = read_word(buf + offset + 12);

    if (res_name == 0xffff) {
        /* Ordinal name: 0xffff + ordinal (2 bytes) */
        uint32_t name_val = read_word(buf + offset + 14);
        printf("  Name      = ORDINAL %u\n", name_val);
    } else {
        /* String name: DWORD-aligned null-terminated Unicode, no size prefix */
        char name_str[256];
        read_unicode_string(buf + offset + 12, name_bytes, name_str, sizeof(name_str));
        printf("  Name      = STRING \"%s\" (%zu DWORDs)\n", name_str, name_bytes / 4);
    }

    /* Read fields at the END of the header */
    const uint8_t *hdr_end = buf + offset + header_size;
    uint32_t data_version = read_dword(hdr_end - 16);
    uint16_t mem_options = read_word(hdr_end - 12);
    uint16_t language = read_word(hdr_end - 10);
    uint32_t version = read_dword(hdr_end - 8);
    uint32_t characteristics = read_dword(hdr_end - 4);

    printf("  DataVersion = %u\n", data_version);
    printf("  MemOptions  = 0x%04x\n", mem_options);
    printf("  Language    = 0x%04x\n", language);
    printf("  Version     = %u\n", version);
    printf("  Characteristics = 0x%08x\n", characteristics);

    /* Data section (content) */
    if (res_size > 0) {
        printf("  Content: %u bytes at offset 0x%04zx\n", res_size, offset + header_size);
        /* Show first 32 bytes of content */
        if (res_size > 0) {
            printf("    ");
            for (int i = 0; i < 32 && i < res_size; i++) {
                printf("%02x ", buf[offset + header_size + i]);
                if ((i + 1) % 16 == 0) printf("\n    ");
            }
            if (res_size > 32) printf("...");
            printf("\n");
        }
    }

    printf("\n");
}

static int dump(const char* path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) { perror(path); return 1; }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    uint8_t *buf = (uint8_t*) malloc(file_size);
    if ((long)fread(buf, 1, file_size, fp) != file_size) {
        fprintf(stderr, "Read error\n");
        free(buf);
        fclose(fp);
        return 1;
    }
    fclose(fp);

    printf("File size: %ld bytes (0x%lx)\n\n", file_size, file_size);

    size_t offset = 0;

    while (offset < (size_t)file_size) {
        if (offset + 8 > (size_t)file_size) break;

        uint32_t res_size = read_dword(buf + offset);
        uint32_t header_size = read_dword(buf + offset + 4);

        /* The root entry has ResSize=0 and HeaderSize=32 */
        if (res_size == 0 && header_size == 32) {
            dump_header(buf, offset, file_size);
            printf("  *** Root entry (no content, just header) ***\n\n");
            offset += header_size;
            continue;
        }

        if (header_size < 32 || header_size == 0) {
            fprintf(stderr, "Entry %d at 0x%zx: invalid header_size=%u, stopping\n",
                    offset, header_size);
            break;
        }

        size_t raw_entry_size = (size_t)res_size + header_size;
        size_t aligned_entry_size = (raw_entry_size + 3) & ~((size_t)3);

        if (offset + aligned_entry_size > (size_t)file_size) {
            fprintf(stderr, "Entry %d at 0x%zx: OVERFLOW (entry_size=%zu, remaining=%zu)\n",
                    offset, aligned_entry_size, (size_t)file_size - offset);
            break;
        }

        dump_header(buf, offset, file_size);

        offset += aligned_entry_size;
    }

    printf("Final offset: 0x%zx, File size: 0x%lx\n", offset, file_size);

    free(buf);
    return 0;
}

struct Resources dows_load_resource(const std::string& dllPath)
{
    /* Transform dllPath to .res path:
     * e.g., /home/admin/Documents/dows/buildx/src/user32/libuser32.so
     *   -> /home/admin/Documents/dows/buildx/src/user32/user32.res */
    std::string resPath;
    
    /* Find the last '/' to get the directory */
    size_t dir_end = dllPath.find_last_of('/');
    std::string dir = (dir_end != std::string::npos) ? dllPath.substr(0, dir_end + 1) : "";
    
    /* Get the basename */
    std::string basename = (dir_end != std::string::npos) ? dllPath.substr(dir_end + 1) : dllPath;
    
    /* Remove 'lib' prefix if present */
    if (basename.substr(0, 3) == "lib") {
        basename = basename.substr(3);
    }
    
    /* Replace '.so' with '.res' */
    if (basename.size() >= 3 && basename.substr(basename.size() - 3) == ".so") {
        basename = basename.substr(0, basename.size() - 3) + ".res";
    }
    
    resPath = dir + basename;
    
    dump(resPath.c_str());
    
    return Resources{};
}
