#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <string.h>
#include <strings.h>

#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(profile);

namespace {

std::string trim(const std::string &s)
{
    size_t b = s.find_first_not_of(" \t\n");
    if (b == std::string::npos) return {};
    size_t e = s.find_last_not_of(" \t\n");
    return s.substr(b, e - b + 1);
}

bool iequals(const std::string &a, const std::string &b)
{
    return a.size() == b.size() && strcasecmp(a.c_str(), b.c_str()) == 0;
}

// If the line is "[name]" returns true and fills name.
bool parse_section(const std::string &line, std::string &name)
{
    std::string t = trim(line);
    if (t.size() < 2 || t[0] != '[') return false;
    size_t close = t.find(']');
    if (close == std::string::npos) return false;
    name = trim(t.substr(1, close - 1));
    return true;
}

// If the line is "key=value" returns true and fills key.
bool parse_key(const std::string &line, std::string &key)
{
    std::string t = trim(line);
    if (t.empty() || t[0] == ';') return false;
    size_t eq = t.find('=');
    if (eq == std::string::npos) return false;
    key = trim(t.substr(0, eq));
    return true;
}

std::vector<std::string> read_lines(const char *path)
{
    std::vector<std::string> lines;
    std::ifstream in(path, std::ios::binary);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

} // namespace

WINBASEAPI BOOL WINAPI WritePrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR path)
{
    if (!path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!section)
    {
        return TRUE;
    }

    std::vector<std::string> lines = read_lines(path);

    // Locate the section: [start, end) covers its header and body.
    size_t start = lines.size(), end = lines.size();
    for (size_t i = 0; i < lines.size(); i++)
    {
        std::string name;
        if (!parse_section(lines[i], name)) continue;
        if (start == lines.size())
        {
            if (iequals(name, section)) start = i;
        }
        else
        {
            end = i;
            break;
        }
    }
    bool found = start != lines.size();

    if (!key)
    {
        // Delete the whole section.
        if (found) lines.erase(lines.begin() + start, lines.begin() + end);
    }
    else
    {
        size_t key_line = lines.size();
        size_t last_body = start; // last non-blank line in the section
        if (found)
        {
            for (size_t i = start + 1; i < end; i++)
            {
                std::string k;
                if (!trim(lines[i]).empty()) last_body = i;
                if (key_line == lines.size() && parse_key(lines[i], k) && iequals(k, key)) key_line = i;
            }
        }

        if (!value)
        {
            if (key_line != lines.size()) lines.erase(lines.begin() + key_line);
        }
        else
        {
            std::string entry = std::string(key) + "=" + value;
            if (key_line != lines.size())
                lines[key_line] = entry;
            else if (found)
                lines.insert(lines.begin() + last_body + 1, entry);
            else
            {
                if (!lines.empty() && !trim(lines.back()).empty()) lines.push_back("");
                lines.push_back(std::string("[") + section + "]");
                lines.push_back(entry);
            }
        }
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
    {
        WARN("cannot open %s for writing\n", debugstr_a(path));
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }

    for (const std::string &l : lines) out << l << "\n";

    if (!out)
    {
        SetLastError(ERROR_WRITE_FAULT);
        return FALSE;
    }
    return TRUE;
}

WINBASEAPI INT WINAPI GetPrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR def, LPSTR buffer, UINT size, LPCSTR path)
{
    if (!buffer || !size) return 0;

    std::string result;
    bool multi = !section || !key; // result is a double-NUL terminated list
    bool found = false;

    {
        std::vector<std::string> lines;
        if (path) lines = read_lines(path);

        bool in_section = false;
        for (const std::string &line : lines)
        {
            std::string name, k;
            if (parse_section(line, name))
            {
                if (!section)
                {
                    result.append(name).push_back('\0');
                    found = true;
                    continue;
                }
                if (in_section) break;
                in_section = iequals(name, section);
                continue;
            }
            if (!section || !in_section || !parse_key(line, k)) continue;

            if (!key)
            {
                result.append(k).push_back('\0');
                found = true;
            }
            else if (iequals(k, key))
            {
                std::string t = trim(line);
                std::string v = trim(t.substr(t.find('=') + 1));
                if (v.size() >= 2 && (v[0] == '"' || v[0] == '\'') && v.back() == v[0])
                    v = v.substr(1, v.size() - 2);
                result = v;
                found = true;
                break;
            }
        }
    }

    if (!found)
    {
        multi = false;
        result = def ? def : "";
    }

    if (multi)
    {
        // Need room for the final extra NUL terminator.
        if (size < 2)
        {
            buffer[0] = 0;
            return 0;
        }
        size_t n = result.size();
        if (n > size - 2)
        {
            n = size - 2;
            result.resize(n);
        }
        memcpy(buffer, result.data(), n);
        buffer[n] = 0;
        buffer[n + 1] = 0;
        return (INT)n;
    }

    size_t n = result.size();
    if (n > size - 1) n = size - 1;
    memcpy(buffer, result.data(), n);
    buffer[n] = 0;
    return (INT)n;
}
