#include <windows.h>
#include <shlobj.h>

#include <cerrno>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>

namespace {

template<class C>
DWORD format_message_system(DWORD flags, DWORD msgid, C* buffer, DWORD size)
{
    constexpr DWORD supported = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_IGNORE_INSERTS;
    if (!(flags & FORMAT_MESSAGE_FROM_SYSTEM) || (flags & ~supported))
        abort();

    char tmp[256];
    const DWORD err = msgid & 0xffff;
    const char* text = "The operation completed successfully";
    if (err)
    {
#ifdef __GLIBC__
        text = strerror_r((int)err, tmp, sizeof(tmp));
#else
        strerror_r((int)err, tmp, sizeof(tmp));
        text = tmp;
#endif
    }

    std::basic_string<C> out;
    for (const char* p = text; *p; ++p) out.push_back((C)(unsigned char)*p);
    out.push_back('.');
    out.push_back('\r');
    out.push_back('\n');

    const size_t len = out.size();
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER)
    {
        C* p = (C*)LocalAlloc(LMEM_FIXED, (len + 1) * sizeof(C));
        if (!p) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
        memcpy(p, out.c_str(), (len + 1) * sizeof(C));
        *(C**)buffer = p;
        return (DWORD)len;
    }
    if (!buffer || len + 1 > size) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    memcpy(buffer, out.c_str(), (len + 1) * sizeof(C));
    return (DWORD)len;
}

} // namespace

DWORD WINAPI FormatMessageA(DWORD flags, LPCVOID src, DWORD id, DWORD lang, LPSTR buf, DWORD size, __ms_va_list* args)
{
    if (src || args) abort();
    (void)lang;
    return format_message_system<char>(flags, id, buf, size);
}

DWORD WINAPI FormatMessageW(DWORD flags, LPCVOID src, DWORD id, DWORD lang, LPWSTR buf, DWORD size, __ms_va_list* args)
{
    if (src || args) abort();
    (void)lang;
    return format_message_system<WCHAR>(flags, id, buf, size);
}
