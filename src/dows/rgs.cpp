#include <windows.h>
#include <winreg.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <string>
#include <vector>

namespace
{
[[noreturn]] void rgs_fail(const char *what, size_t pos)
{
    fprintf(stderr, "rgs: %s at offset %zu\n", what, pos);
    abort();
}

std::wstring widen(const std::string &s)
{
    std::vector<wchar_t> buf(s.size() + 1);
    size_t n = mbstowcs(buf.data(), s.c_str(), buf.size());
    if (n == (size_t)-1)
        rgs_fail("invalid multibyte sequence", 0);
    return std::wstring(buf.data(), n);
}

class Registrar
{
public:
    Registrar(const char *script, const std::wstring &module) : s_(script), module_(module) {}

    HRESULT run()
    {
        std::string root = word();
        HKEY hroot;
        if (root == "HKCR") hroot = HKEY_CLASSES_ROOT;
        else if (root == "HKCU") hroot = HKEY_CURRENT_USER;
        else if (root == "HKLM") hroot = HKEY_LOCAL_MACHINE;
        else rgs_fail("unknown root key", pos_);

        expect('{');
        keys(hroot);
        expect('}');
        skip_ws();
        if (s_[pos_]) rgs_fail("trailing data", pos_);
        return hr_;
    }

private:
    const std::string s_;
    std::wstring module_;
    size_t pos_ = 0;
    HRESULT hr_ = S_OK;

    void skip_ws() { while (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\r' || s_[pos_] == '\n') pos_++; }

    bool peek(char c) { skip_ws(); return s_[pos_] == c; }

    void expect(char c)
    {
        if (!peek(c)) rgs_fail("unexpected token", pos_);
        pos_++;
    }

    /* bare word or 'quoted' string */
    std::string word()
    {
        skip_ws();
        std::string out;
        if (s_[pos_] == '\'')
        {
            pos_++;
            for (;;)
            {
                char c = s_[pos_];
                if (!c) rgs_fail("unterminated string", pos_);
                pos_++;
                if (c == '\'')
                {
                    if (s_[pos_] != '\'') break;
                    pos_++; /* '' is an escaped quote */
                }
                out += c;
            }
            return out;
        }
        while (s_[pos_] && !strchr(" \t\r\n{}='", s_[pos_]))
            out += s_[pos_++];
        if (out.empty()) rgs_fail("expected a word", pos_);
        return out;
    }

    void note(LONG res)
    {
        if (res != ERROR_SUCCESS && SUCCEEDED(hr_))
            hr_ = HRESULT_FROM_WIN32(res);
    }

    /* '=' type value, applied to value `name` of `key` (NULL == default value) */
    void assign(HKEY key, const wchar_t *name)
    {
        std::string type = word();
        std::string value = word();

        if (type == "s")
        {
            std::wstring w = widen(value);
            for (size_t at; (at = w.find(L"%MODULE%")) != std::wstring::npos; )
                w.replace(at, 8, module_);
            note(RegSetValueExW(key, name, 0, REG_SZ, (const BYTE *)w.c_str(), (w.size() + 1) * sizeof(wchar_t)));
        }
        else if (type == "d")
        {
            DWORD d = (DWORD)strtoul(value.c_str(), NULL, 0);
            note(RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE *)&d, sizeof(d)));
        }
        else rgs_fail("unsupported value type", pos_);
    }

    void keys(HKEY parent)
    {
        while (!peek('}'))
        {
            std::string name = word();
            while (name == "NoRemove" || name == "ForceRemove")
                name = word();

            if (name == "val")
            {
                std::wstring vname = widen(word());
                expect('=');
                assign(parent, vname.c_str());
                continue;
            }

            HKEY key;
            std::wstring wname = widen(name);
            LONG res = RegCreateKeyExW(parent, wname.c_str(), 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL);
            if (res != ERROR_SUCCESS)
            {
                note(res);
                rgs_fail("cannot create registry key", pos_);
            }

            if (peek('='))
            {
                pos_++;
                assign(key, NULL);
            }
            if (peek('{'))
            {
                pos_++;
                keys(key);
                expect('}');
            }
            RegCloseKey(key);
        }
    }
};
}

extern "C" HRESULT dows_register_rgs(const char *script, const wchar_t *module_name)
{
    return Registrar(script, module_name).run();
}
