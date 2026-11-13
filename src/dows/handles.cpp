#include <windows.h>
#include <winternl.h>
#include <ntstatus.h>

#include <map>
#include <memory>
#include <variant>
#include <atomic>
#include <mutex>

/* Forward declaration - defined in registry.cpp */
struct RegistryNode;

/* ========================================================================
 * Handle table - maps fake handles to typed node wrappers via std::variant.
 *
 * Each HANDLE can represent a registry key, a file handle, or any other
 * object. The variant discriminates between them. registry.cpp only
 * ever sees the unwrapped shared_ptr<RegistryNode> so it stays ignorant
 * of this dispatch.
 * ======================================================================== */

static std::atomic<DWORD> g_key_counter{1};

/* ---- Variant tag types ---- */

struct HandleNodeRegistry {
    std::shared_ptr<RegistryNode> node;
};

/* TODO: add more node types when needed:
 * struct HandleNodeFile   { HANDLE os_handle; };
 * struct HandleNodeEvent  { HANDLE os_handle; };
 */

/* Single-slot variant so far; can grow freely */
typedef std::variant<HandleNodeRegistry> HandleNodeVariant;

struct HandleEntry
{
    HANDLE handle;
    HandleNodeVariant node_variant;
    ACCESS_MASK access;
};

static std::map<HANDLE, HandleEntry> g_handle_table;
static std::mutex g_handle_mutex;

extern "C"
{

BOOL dows_query_handle_entry(HANDLE handle, HandleEntry* out_entry)
{
    std::lock_guard<std::mutex> lock(g_handle_mutex);
    auto it = g_handle_table.find(handle);
    if (it == g_handle_table.end())
        return FALSE;

    if (out_entry)
        *out_entry = it->second;

    return TRUE;
}

const HandleEntry* dows_find_handle_entry(HANDLE handle)
{
    std::lock_guard<std::mutex> lock(g_handle_mutex);
    auto it = g_handle_table.find(handle);
    if (it == g_handle_table.end())
        return nullptr;

    return &it->second;
}

HANDLE dows_add_handle_entry(std::shared_ptr<RegistryNode> node, ACCESS_MASK access)
{
    std::lock_guard<std::mutex> lock(g_handle_mutex);
    HANDLE h = reinterpret_cast<HANDLE>(g_key_counter++);
    HandleNodeRegistry registry_node;
    registry_node.node = std::move(node);

    g_handle_table[h] = {h, HandleNodeVariant{registry_node}, access};
    return h;
}

BOOL dows_remove_handle_entry(HANDLE handle)
{
    std::lock_guard<std::mutex> lock(g_handle_mutex);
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

/* ------------------------------------------------------------------
 * dows_get_registry_node
 *
 * Unwraps the variant, returning the shared_ptr and access mask only
 * when the handle actually refers to a RegistryNode.  Returns
 * nullptr for mismatched or invalid handles.
 * ------------------------------------------------------------------ */
std::shared_ptr<RegistryNode> dows_get_registry_node(HANDLE handle, ACCESS_MASK* out_access)
{
    std::lock_guard<std::mutex> lock(g_handle_mutex);
    auto it = g_handle_table.find(handle);
    if (it == g_handle_table.end())
        return nullptr;

    const HandleEntry& entry = it->second;

    /* Check variant index is the registry type */
    const HandleNodeRegistry* reg = std::get_if<HandleNodeRegistry>(&entry.node_variant);
    if (!reg)
        return nullptr;

    if (out_access)
        *out_access = entry.access;

    return reg->node;
}
