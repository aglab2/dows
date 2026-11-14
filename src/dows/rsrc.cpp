#include "rsrc.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <fstream>
#include <iostream>

/* Read a little-endian 16-bit value from buffer */
static uint16_t read_word(const uint8_t *p) {
    return p[0] | (p[1] << 8);
}

/* Read a little-endian 32-bit value from buffer (UTF-32LE character) */
static uint32_t read_dword(const uint8_t *p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24);
}

/*
 * Convert a UTF-32LE code point (uint32_t from disk) to UTF-8.
 * On Linux glibc, wchar_t IS UTF-32, so we can use glibc's wide char functions.
 */
static void utf32_to_utf8(uint32_t ch, std::string& out) {
    wchar_t wc = (wchar_t)ch;  /* wchar_t is UTF-32 on Linux glibc */
    char buf[4];
    size_t n = wcrtomb(buf, wc, nullptr);
    if (n > 0 && n <= 4) {
        out.append(buf, n);
    }
}

/* Read a null-terminated UTF-32LE string and convert to UTF-8 */
static std::string read_unicode_string(const uint8_t *p, size_t max_bytes) {
    std::string result;
    result.reserve(max_bytes / 4);
    size_t i = 0;
    
    while (i + 4 <= max_bytes) {
        uint32_t ch = read_dword(p + i);
        if (ch == 0) break;
        utf32_to_utf8(ch, result);
        i += 4;
    }
    return result;
}

/* Get human-readable type name for standard types */
static const char* type_name(uint16_t t) {
    switch(t) {
        case 1: return "CURSOR";
        case 2: return "BITMAP";
        case 3: return "ICON";
        case 4: return "MENU";
        case 5: return "DIALOG";
        case 6: return "STRING";
        case 7: return "FONTDIR";
        case 8: return "FONT";
        case 9: return "ACCELERATOR";
        case 10: return "RCDATA";
        case 11: return "MESSAGETABLE";
        case 12: return "GROUP_CURSOR";
        case 14: return "GROUP_ICON";
        case 16: return "VERSION";
        default: return nullptr;
    }
}

void Resources::insert(const ResIdent& type, const ResIdent& name, DWORD lang, std::vector<uint8_t> data) {
    resources[{type, name, lang}] = {std::move(data)};
}

const ResourceData* Resources::find(const ResIdent& type, const ResIdent& name, DWORD lang) const {
    auto it = resources.find({type, name, lang});
    return it != resources.end() ? &it->second : nullptr;
}

static bool load_res(const std::string& path, Resources& resources) {
    std::ifstream fp(path, std::ios::binary | std::ios::ate);
    if (!fp.is_open()) {
        fprintf(stderr, "Cannot open %s\n", path.c_str());
        return false;
    }

    std::streamsize file_size = fp.tellg();
    fp.seekg(0, std::ios::beg);

    std::vector<uint8_t> buf(file_size);
    if (!fp.read(reinterpret_cast<char*>(buf.data()), file_size)) {
        fprintf(stderr, "Read error from %s\n", path.c_str());
        return false;
    }
    fp.close();

    size_t offset = 0;

    while (offset < (size_t)file_size) {
        if (offset + 8 > (size_t)file_size) break;

        uint32_t res_size = read_dword(buf.data() + offset);
        uint32_t header_size = read_dword(buf.data() + offset + 4);

        /* Root entry: ResSize=0, HeaderSize=32 */
        if (res_size == 0 && header_size == 32) {
            offset += header_size;
            continue;
        }

        if (header_size < 32) {
            fprintf(stderr, "Entry at 0x%zx: invalid header_size=%u\n", offset, header_size);
            break;
        }

        size_t raw_entry_size = (size_t)res_size + header_size;
        size_t aligned_entry_size = (raw_entry_size + 3) & ~((size_t)3);

        if (offset + aligned_entry_size > (size_t)file_size) {
            fprintf(stderr, "Entry at 0x%zx: OVERFLOW\n", offset);
            break;
        }

        /* Parse entry */
        uint16_t res_type = read_word(buf.data() + offset + 8);
        uint16_t type_val = read_word(buf.data() + offset + 10);

        /* Determine type identifier */
        ResIdent type_ident;
        if (res_type == 0xffff) {
            /* User-defined type: use the string name from Type field */
            const char* tn = type_name(type_val);
            if (tn) {
                /* ASCII strings are their own UTF-8 */
                type_ident = std::string(tn);
            } else {
                type_ident = (DWORD)type_val;
            }
        } else {
            /* Standard type: use the numeric value */
            type_ident = res_type;
        }

        /* Parse name: first 2 bytes are the name identifier */
        uint16_t name_word = read_word(buf.data() + offset + 12);
        ResIdent name_ident;

        if (name_word == 0xffff) {
            /* Ordinal name: next 2 bytes are the ordinal */
            uint16_t ord = read_word(buf.data() + offset + 14);
            name_ident = (DWORD)ord;
        } else {
            /* String name: null-terminated UTF-32, starts at offset+12 */
            size_t name_bytes = header_size > 12 ? header_size - 12 : 0;
            if (name_bytes > 0) {
                name_ident = read_unicode_string(buf.data() + offset + 12, name_bytes);
            } else {
                name_ident = (DWORD)0;
            }
        }

        /* Extract language from end of header */
        const uint8_t *hdr_end = buf.data() + offset + header_size;
        uint16_t language = read_word(hdr_end - 10);

        /* Extract data payload */
        std::vector<uint8_t> data(buf.data() + offset + header_size,
                                   buf.data() + offset + header_size + res_size);

        resources.insert(type_ident, name_ident, language, std::move(data));

        offset += aligned_entry_size;
    }

    return true;
}

struct Resources dows_load_resource(const std::string& dll_path) {
    /* Transform dllPath to .res path:
     * e.g., /home/admin/Documents/dows/buildx/src/user32/libuser32.so
     *   -> /home/admin/Documents/dows/buildx/src/user32/user32.res */
    std::string res_path;
    
    size_t dir_end = dll_path.find_last_of('/');
    std::string dir = (dir_end != std::string::npos) ? dll_path.substr(0, dir_end + 1) : "";
    
    std::string basename = (dir_end != std::string::npos) ? dll_path.substr(dir_end + 1) : dll_path;
    
    if (basename.substr(0, 3) == "lib") {
        basename = basename.substr(3);
    }
    
    if (basename.size() >= 3 && basename.substr(basename.size() - 3) == ".so") {
        basename = basename.substr(0, basename.size() - 3) + ".res";
    }
    
    res_path = dir + basename;
    
    Resources resources;
    if (!load_res(res_path, resources)) {
        fprintf(stderr, "Failed to load resources from %s\n", res_path.c_str());
    }
    
    return resources;
}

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
