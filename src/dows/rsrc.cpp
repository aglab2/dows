#include "rsrc.h"

#include <windows.h>

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <unistd.h>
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

static size_t read_res_identifier(const uint8_t *p, size_t available, ResIdent& ident) {
    if (available < 2)
        return 0;

    uint16_t first = read_word(p);
    if (first == 0xffff) {
        if (available < 4)
            return 0;
        ident = (DWORD)read_word(p + 2);
        return 4;
    }

    size_t i = 0;
    while (i + 4 <= available) {
        if (read_dword(p + i) == 0)
            break;
        i += 4;
    }
    if (i + 4 > available)
        return 0;

    ident = read_unicode_string(p, i + 4);
    return i + 4;
}

void ResourceData::assign(std::vector<uint8_t> bytes) {
    data_size = bytes.size();
    storage.assign((data_size + 3) / 4, 0);
    if (data_size) memcpy(storage.data(), bytes.data(), data_size);
}

const uint8_t *ResourceData::data() const {
    return reinterpret_cast<const uint8_t *>(storage.data());
}

size_t ResourceData::size() const {
    return data_size;
}

void Resources::insert(const ResIdent& type, const ResIdent& name, DWORD lang, std::vector<uint8_t> data) {
    ResourceData resource_data;
    resource_data.assign(std::move(data));
    resources[{type, name}][lang] = std::move(resource_data);
}

const ResourceData* Resources::find(const ResIdent& type, const ResIdent& name, DWORD lang) const {
    /* Exact match */
    auto it = resources.find({type, name});
    if (it == resources.end())
        return nullptr;

    auto langIt = it->second.find(lang);
    if (langIt == it->second.end())
        langIt = it->second.begin();

    return &langIt->second;
}

static bool load_res(const std::string& path, Resources& resources) {
    std::ifstream fp(path, std::ios::binary | std::ios::ate);
    if (!fp.is_open()) {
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
        size_t entry_pos = offset + 8;
        size_t entry_available = header_size - 8;
        ResIdent type_ident;
        size_t type_size = read_res_identifier(buf.data() + entry_pos, entry_available, type_ident);
        if (!type_size) {
            fprintf(stderr, "Entry at 0x%zx: invalid resource type\n", offset);
            break;
        }

        entry_pos += type_size;
        entry_available -= type_size;

        ResIdent name_ident;
        size_t name_size = read_res_identifier(buf.data() + entry_pos, entry_available, name_ident);
        if (!name_size) {
            fprintf(stderr, "Entry at 0x%zx: invalid resource name\n", offset);
            break;
        }

        /* Extract language from end of header */
        const uint8_t *hdr_end = buf.data() + offset + header_size;
        uint16_t language = read_word(hdr_end - 10);

        /* Extract data payload */
        std::vector<uint8_t> data(buf.data() + offset + header_size,
                                   buf.data() + offset + header_size + res_size);

        if (!res_size)
            abort();

        resources.insert(type_ident, name_ident, language, std::move(data));

        offset += aligned_entry_size;
    }

    return true;
}

static std::string get_exe_path() {
    char buf[4096];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len != -1) {
        buf[len] = '\0';
        return std::string(buf);
    }
    return "";
}

/* Get the directory containing the executable */
static std::string get_exe_dir() {
    std::string path = get_exe_path();
    size_t last_slash = path.find_last_of('/');
    return (last_slash != std::string::npos) ? path.substr(0, last_slash) : ".";
}

struct Resources dows_load_resource(const std::string& dll_path) {
    /* Transform dllPath to .res path:
     * e.g., /home/admin/Documents/dows/build/src/user32/libuser32.so
     *   -> /home/admin/Documents/dows/build/src/user32/user32.res
     * 
     * We resolve relative paths relative to the executable's directory,
     * since the current working directory may differ from where the DLL is located. */
    if (dll_path.empty())
        return {};

    std::string res_path;
    
    size_t dir_end = dll_path.find_last_of('/');
    std::string dir = (dir_end != std::string::npos) ? dll_path.substr(0, dir_end + 1) : "";
    
    std::string basename = (dir_end != std::string::npos) ? dll_path.substr(dir_end + 1) : dll_path;
    
    if (basename.size() >= 3 && basename.substr(basename.size() - 3) == ".so") {
        if (basename.substr(0, 3) == "lib")
            basename = basename.substr(3);
        basename = basename.substr(0, basename.size() - 3) + ".res";
    } else {
        basename += ".res";
    }
    
    res_path = dir + basename;
    
    /* If relative path, resolve relative to executable directory */
    if (res_path[0] != '/') {
        std::string exe_dir = get_exe_dir();
        res_path = exe_dir + "/" + res_path;
    }
    
    /* Resolve to canonical absolute path */
    char* abs_path = realpath(res_path.c_str(), nullptr);
    if (abs_path) {
        res_path = abs_path;
        free(abs_path);
    }
    
    Resources resources;
    if (!load_res(res_path, resources)) {
        // fprintf(stderr, "Failed to load resources from %s\n", res_path.c_str());
    }
    
    return resources;
}

struct Resources dows_load_executable_resource() {
    return dows_load_resource(get_exe_path());
}
