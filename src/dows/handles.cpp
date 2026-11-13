#include <windows.h>
#include <winternl.h>
#include <ntstatus.h>

#include <map>
#include <atomic>

/* ========================================================================
 * Handle table - maps fake handles to registry nodes
 * ======================================================================== */

static std::atomic<DWORD> g_key_counter{1};

struct HandleEntry
{
    HANDLE handle;
    void* node;
    ACCESS_MASK access;
};

static std::map<HANDLE, HandleEntry> g_handle_table;

/* ========================================================================
 * DOWs API to query HandleEntry
 * ======================================================================== */

extern "C"
{

BOOL dows_query_handle_entry(HANDLE handle, HandleEntry* out_entry)
{
    auto it = g_handle_table.find(handle);
    if (it == g_handle_table.end())
        return FALSE;

    if (out_entry)
        *out_entry = it->second;

    return TRUE;
}

const HandleEntry* dows_find_handle_entry(HANDLE handle)
{
    auto it = g_handle_table.find(handle);
    if (it == g_handle_table.end())
        return nullptr;

    return &it->second;
}

void* dows_get_handle_node(HANDLE handle)
{
    auto it = g_handle_table.find(handle);
    if (it == g_handle_table.end())
        return nullptr;

    return it->second.node;
}

HANDLE dows_add_handle_entry(void* node, ACCESS_MASK access)
{
    HANDLE h = reinterpret_cast<HANDLE>(g_key_counter++);
    g_handle_table[h] = {h, node, access};
    return h;
}

BOOL dows_remove_handle_entry(HANDLE handle)
{
    auto it = g_handle_table.find(handle);
    if (it == g_handle_table.end())
        return FALSE;

    g_handle_table.erase(it);
    return TRUE;
}

NTSTATUS WINAPI NtClose(HANDLE Handle)
{
    if (Handle == nullptr)
        return STATUS_INVALID_PARAMETER;

    return dows_remove_handle_entry(Handle) ? STATUS_SUCCESS : STATUS_INVALID_HANDLE;
}

}
