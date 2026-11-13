#include <windows.h>
#include <winternl.h>
#include <ntstatus.h>

#include <stdlib.h>
#include <string.h>
#include <string>
#include <map>
#include <vector>
#include <memory>
#include <algorithm>
#include <atomic>
#include <mutex>

/* ========================================================================
 * Case-insensitive wide string comparison
 * ======================================================================== */

static int wcsicmp(const wchar_t* a, const wchar_t* b)
{
    while (*a && *b) {
        int ca = *a >= L'a' && *a <= L'z' ? *a - ('a' - 'A') : *a;
        int cb = *b >= L'a' && *b <= L'z' ? *b - ('a' - 'A') : *b;
        if (ca != cb)
            return ca - cb;
        a++; b++;
    }
    return *a - *b;
}

/* ========================================================================
 * Registry tree node - represents a key in the registry hierarchy
 * ======================================================================== */

struct RegistryValue
{
    std::wstring name;          // empty = default (null) value
    ULONG type;
    std::vector<BYTE> data;
};

struct RegistryNode
{
    mutable std::mutex mutex;
    std::wstring name;
    LARGE_INTEGER last_write_time;
    ULONG title_index = 0;
    std::map<std::wstring, std::shared_ptr<RegistryNode>> children;
    std::map<std::wstring, RegistryValue> values;

    RegistryNode() { memset(&last_write_time, 0, sizeof(last_write_time)); }
    RegistryNode(const std::wstring& n) : name(n) { memset(&last_write_time, 0, sizeof(last_write_time)); }
};

/* ========================================================================
 * Handle table API - defined in handles.cpp.
 *
 * handles.cpp internally stores each entry as a std::variant (registry,
 * file, etc.), but registry.cpp never sees that.  It only gets back a
 * shared_ptr<RegistryNode> (or nullptr on bad handle).
 * ======================================================================== */

extern "C"
{
HANDLE dows_add_handle_entry(std::shared_ptr<RegistryNode> node, ACCESS_MASK access);
}

std::shared_ptr<RegistryNode> dows_get_registry_node(HANDLE handle, ACCESS_MASK* out_access);

/* ========================================================================
 * Single root - all registry keys live under this tree.
 * We map HKEY roots to top-level subtrees:
 *   HKLM   -> "Machine"
 *   HKU    -> "Users"
 *   HKCR   -> "Classes"
 *   HKCU   -> "CurrentUser"
 * ======================================================================== */

static std::shared_ptr<RegistryNode> g_root;
static std::mutex g_registry_mutex;

/* ========================================================================
 * Path utilities
 * ======================================================================== */

/* Map HKEY handle to the top-level subtree name under g_root */
static const std::wstring& root_to_subtree(HKEY root)
{
    static const std::wstring machine_str    = L"Machine";
    static const std::wstring users_str      = L"Users";
    static const std::wstring classes_str    = L"Classes";
    static const std::wstring currentUser_str = L"CurrentUser";

    if (root == HKEY_CLASSES_ROOT)        return classes_str;
    if (root == HKEY_CURRENT_USER)        return currentUser_str;
    if (root == HKEY_LOCAL_MACHINE)       return machine_str;
    if (root == HKEY_USERS)               return users_str;
    if (root == HKEY_CURRENT_CONFIG)      return machine_str;
    return machine_str;
}

/* Map a path prefix to its root subtree name.
 * Handles:
 *   "\Registry\Machine\..."      -> "Machine"
 *   "\Users\..."                 -> "Users"
 *   "\Classes\..."               -> "Classes"
 *   "\CurrentUser\..."           -> "CurrentUser"
 *   "SOFTWARE\..."               -> preferred root subtree
 *   ""                           -> preferred root subtree
 */
static BOOL parse_registry_path(const UNICODE_STRING* path, HKEY preferred_root,
                                HKEY* out_root, std::wstring* out_subpath)
{
    if (!path || !out_root || !out_subpath)
        return FALSE;

    if (!path->Buffer || path->Length == 0) {
        *out_root = preferred_root;
        out_subpath->clear();
        return TRUE;
    }

    *out_subpath = std::wstring(path->Buffer, path->Length / sizeof(WCHAR));

    /* Leading backslash: extract root prefix */
    if (!out_subpath->empty() && (*out_subpath)[0] == L'\\') {
        out_subpath->erase(out_subpath->begin());

        size_t sep = out_subpath->find(L'\\');
        std::wstring prefix = out_subpath->substr(0, sep);

        if (wcsicmp(prefix.c_str(), L"Registry") == 0 ||
            wcsicmp(prefix.c_str(), L"REGISTRY") == 0) {
            /* \Registry\Machine\... -> Machine */
            if (sep != std::wstring::npos && sep + 1 < out_subpath->size()) {
                out_subpath->erase(out_subpath->begin(), out_subpath->begin() + static_cast<ptrdiff_t>(sep + 1));
            } else {
                out_subpath->clear();
            }
            /* Set root to HKLM for \Registry\... paths */
            *out_root = HKEY_LOCAL_MACHINE;
            return TRUE;
        }

        if (wcsicmp(prefix.c_str(), L"Users") == 0 ||
            wcsicmp(prefix.c_str(), L"USERS") == 0) {
            if (sep != std::wstring::npos)
                out_subpath->erase(out_subpath->begin(), out_subpath->begin() + static_cast<ptrdiff_t>(sep + 1));
            else
                out_subpath->clear();
            *out_root = HKEY_USERS;
            return TRUE;
        }

        if (wcsicmp(prefix.c_str(), L"Classes") == 0 ||
            wcsicmp(prefix.c_str(), L"CLASSES") == 0) {
            if (sep != std::wstring::npos)
                out_subpath->erase(out_subpath->begin(), out_subpath->begin() + static_cast<ptrdiff_t>(sep + 1));
            else
                out_subpath->clear();
            *out_root = HKEY_CLASSES_ROOT;
            return TRUE;
        }

        if (wcsicmp(prefix.c_str(), L"CurrentUser") == 0 ||
            wcsicmp(prefix.c_str(), L"CURRENTUSER") == 0) {
            if (sep != std::wstring::npos)
                out_subpath->erase(out_subpath->begin(), out_subpath->begin() + static_cast<ptrdiff_t>(sep + 1));
            else
                out_subpath->clear();
            *out_root = HKEY_CURRENT_USER;
            return TRUE;
        }

        /* Unknown prefix, fall through to preferred root */
    }

    /* No explicit root prefix - use preferred root */
    *out_root = preferred_root;
    return TRUE;
}

/* Resolve a subpath relative to a root node, optionally creating
 * intermediate nodes.  Returns the shared_ptr so ref counting keeps
 * the node alive for handles.
 * NOTE: Caller must hold g_registry_mutex for root operations.
 *       This function locks each node's mutex during traversal. */
static std::shared_ptr<RegistryNode> resolve_path(std::shared_ptr<RegistryNode> root,
                                                   const std::wstring& subpath,
                                                   bool create, PULONG disposition)
{
    std::shared_ptr<RegistryNode> current = root;

    if (subpath.empty())
        return current;

    std::wstring path = subpath;
    std::replace(path.begin(), path.end(), L'/', L'\\');

    while (!path.empty() && path.front() == L'\\')
        path.erase(path.begin());
    while (!path.empty() && path.back() == L'\\')
        path.pop_back();

    if (path.empty())
        return current;

    size_t pos = 0;
    while (pos < path.size()) {
        size_t next = path.find(L'\\', pos);
        std::wstring component = path.substr(pos, next == std::wstring::npos ? std::wstring::npos : next - pos);

        if (component.empty()) {
            pos = (next == std::wstring::npos) ? path.size() : next + 1;
            continue;
        }

        std::lock_guard<std::mutex> current_lock(current->mutex);
        auto it = current->children.find(component);
        if (it == current->children.end()) {
            if (create) {
                auto new_node = std::make_shared<RegistryNode>(component);
                if (disposition)
                    *disposition = REG_CREATED_NEW_KEY;
                current->children[component] = new_node;
                current = new_node;
            } else {
                return nullptr;
            }
        } else {
            current = it->second;
        }

        pos = (next == std::wstring::npos) ? path.size() : next + 1;
    }

    return current;
}

/* ========================================================================
 * Time utilities
 * ======================================================================== */

static void update_write_time(LARGE_INTEGER* time)
{
    static ULONG tick_count = 0;
    tick_count += 10000;
    time->QuadPart = static_cast<LONGLONG>(tick_count);
}

/* ========================================================================
 * Nt* Registry API implementations
 * ======================================================================== */

extern "C"
{

NTSTATUS WINAPI NtCreateKey(PHANDLE pKey, ACCESS_MASK DesiredAccess,
                            const OBJECT_ATTRIBUTES* ObjectAttributes,
                            ULONG TitleIndex, const UNICODE_STRING* Class,
                            ULONG CreateOptions, PULONG Disposition)
{
    if (!pKey || !ObjectAttributes)
        return STATUS_INVALID_PARAMETER;

    HANDLE root_dir = ObjectAttributes->RootDirectory;
    const UNICODE_STRING* obj_name = ObjectAttributes->ObjectName;

    /* Determine root and subpath */
    HKEY root_handle = root_dir ? reinterpret_cast<HKEY>(root_dir) : HKEY_LOCAL_MACHINE;
    std::wstring subpath;

    if (obj_name && obj_name->Length > 0 && obj_name->Buffer) {
        parse_registry_path(obj_name, root_handle, &root_handle, &subpath);
    }

    /* Resolve: g_root -> subtree -> subpath */
    const std::wstring& subtree = root_to_subtree(root_handle);
    std::shared_ptr<RegistryNode> node;
    {
        std::lock_guard<std::mutex> lock(g_registry_mutex);
        std::lock_guard<std::mutex> root_lock(g_root->mutex);
        auto it = g_root->children.find(subtree);
        if (it == g_root->children.end()) {
            /* Auto-create the subtree */
            g_root->children[subtree] = std::make_shared<RegistryNode>(subtree);
            it = g_root->children.find(subtree);
        }

        ULONG disp = REG_CREATED_NEW_KEY;
        node = resolve_path(it->second, subpath, true, &disp);

        if (!node)
            return STATUS_INVALID_PARAMETER;

        if (Disposition)
            *Disposition = disp;
    }

    HANDLE h = dows_add_handle_entry(std::move(node), DesiredAccess);
    *pKey = h;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtOpenKey(PHANDLE pKey, ACCESS_MASK DesiredAccess,
                          const OBJECT_ATTRIBUTES* ObjectAttributes)
{
    return NtOpenKeyEx(pKey, DesiredAccess, ObjectAttributes, 0);
}

NTSTATUS WINAPI NtOpenKeyEx(PHANDLE pKey, ACCESS_MASK DesiredAccess,
                            const OBJECT_ATTRIBUTES* ObjectAttributes, ULONG OpenOptions)
{
    if (!pKey || !ObjectAttributes)
        return STATUS_INVALID_PARAMETER;

    HANDLE root_dir = ObjectAttributes->RootDirectory;
    const UNICODE_STRING* obj_name = ObjectAttributes->ObjectName;

    /* Determine root and subpath */
    HKEY root_handle = root_dir ? reinterpret_cast<HKEY>(root_dir) : HKEY_LOCAL_MACHINE;
    std::wstring subpath;

    if (obj_name && obj_name->Length > 0 && obj_name->Buffer) {
        parse_registry_path(obj_name, root_handle, &root_handle, &subpath);
    }

    /* Resolve: g_root -> subtree -> subpath */
    const std::wstring& subtree = root_to_subtree(root_handle);
    std::shared_ptr<RegistryNode> node;
    {
        std::lock_guard<std::mutex> lock(g_registry_mutex);
        std::lock_guard<std::mutex> root_lock(g_root->mutex);
        auto it = g_root->children.find(subtree);
        if (it == g_root->children.end())
            return STATUS_OBJECT_NAME_NOT_FOUND;

        node = resolve_path(it->second, subpath, false, nullptr);
    }
    if (!node)
        return STATUS_OBJECT_NAME_NOT_FOUND;

    HANDLE h = dows_add_handle_entry(std::move(node), DesiredAccess);
    *pKey = h;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtSetValueKey(HANDLE KeyHandle, const UNICODE_STRING* ValueName,
                              ULONG TitleIndex, ULONG Type,
                              const void* Data, ULONG DataSize)
{
    if (!KeyHandle || !ValueName || DataSize > 0 && !Data)
        return STATUS_INVALID_PARAMETER;

    std::shared_ptr<RegistryNode> node = dows_get_registry_node(KeyHandle, nullptr);
    if (!node)
        return STATUS_INVALID_HANDLE;

    RegistryValue val;
    val.name = std::wstring(ValueName->Buffer, ValueName->Length / sizeof(WCHAR));
    val.type = Type;
    val.data.assign(static_cast<const BYTE*>(Data), static_cast<const BYTE*>(Data) + DataSize);

    std::lock_guard<std::mutex> lock(node->mutex);
    node->values[val.name] = val;
    update_write_time(&node->last_write_time);

    return STATUS_SUCCESS;
}

static void wcscpy_helper(PWSTR dst, size_t dst_size, const std::wstring& src)
{
    if (!dst || dst_size == 0) return;
    size_t copy_len = std::min(src.size() + 1, dst_size);
    memcpy(dst, src.c_str(), copy_len * sizeof(WCHAR));
}

NTSTATUS WINAPI NtQueryValueKey(HANDLE KeyHandle, const UNICODE_STRING* ValueName,
                                KEY_VALUE_INFORMATION_CLASS KeyValueInformationClass,
                                void* KeyValueInformation, ULONG Length, PULONG ResultLength)
{
    if (!KeyHandle || !ValueName || !ResultLength)
        return STATUS_INVALID_PARAMETER;

    *ResultLength = 0;

    std::shared_ptr<RegistryNode> node = dows_get_registry_node(KeyHandle, nullptr);
    if (!node)
        return STATUS_INVALID_HANDLE;

    std::wstring val_name(ValueName->Buffer, ValueName->Length / sizeof(WCHAR));
    std::lock_guard<std::mutex> lock(node->mutex);
    auto vit = node->values.find(val_name);
    if (vit == node->values.end())
        return STATUS_OBJECT_NAME_NOT_FOUND;

    const RegistryValue& val = vit->second;

    switch (KeyValueInformationClass) {
        case KeyValueBasicInformation:
        {
            size_t required = sizeof(KEY_VALUE_BASIC_INFORMATION) + val.name.length() * sizeof(WCHAR);
            if (Length < required)
                return STATUS_BUFFER_TOO_SMALL;

            auto info = reinterpret_cast<PKEY_VALUE_BASIC_INFORMATION>(KeyValueInformation);
            info->TitleIndex = node->title_index;
            info->Type = val.type;
            info->NameLength = static_cast<ULONG>(val.name.length() * sizeof(WCHAR));

            if (Length >= sizeof(KEY_VALUE_BASIC_INFORMATION) + info->NameLength) {
                wcscpy_helper(info->Name, Length / sizeof(WCHAR), val.name);
            }

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        case KeyValueFullInformation:
        {
            size_t required = sizeof(KEY_VALUE_FULL_INFORMATION) + val.name.length() * sizeof(WCHAR) + val.data.size();
            if (Length < required)
                return STATUS_BUFFER_TOO_SMALL;

            auto info = reinterpret_cast<PKEY_VALUE_FULL_INFORMATION>(KeyValueInformation);
            info->TitleIndex = node->title_index;
            info->Type = val.type;
            info->DataLength = static_cast<ULONG>(val.data.size());
            info->DataOffset = static_cast<ULONG>(sizeof(KEY_VALUE_FULL_INFORMATION) + val.name.length() * sizeof(WCHAR));
            info->NameLength = static_cast<ULONG>(val.name.length() * sizeof(WCHAR));

            if (Length >= required) {
                wcscpy_helper(info->Name, Length / sizeof(WCHAR), val.name);
                memcpy(reinterpret_cast<BYTE*>(info) + info->DataOffset, val.data.data(), val.data.size());
            }

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        case KeyValuePartialInformation:
        {
            size_t required = sizeof(KEY_VALUE_PARTIAL_INFORMATION) + val.data.size();
            if (Length < sizeof(KEY_VALUE_PARTIAL_INFORMATION))
                return STATUS_BUFFER_TOO_SMALL;

            auto info = reinterpret_cast<PKEY_VALUE_PARTIAL_INFORMATION>(KeyValueInformation);
            info->TitleIndex = node->title_index;
            info->Type = val.type;
            ULONG copy_size = static_cast<ULONG>(std::min(val.data.size(),
                                    static_cast<size_t>(Length - sizeof(KEY_VALUE_PARTIAL_INFORMATION))));
            info->DataLength = copy_size;

            if (copy_size > 0)
                memcpy(info->Data, val.data.data(), copy_size);

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        default:
            abort();
    }
}

NTSTATUS WINAPI NtEnumerateValueKey(HANDLE KeyHandle, ULONG Index,
                                    KEY_VALUE_INFORMATION_CLASS KeyValueInformationClass,
                                    PVOID KeyValueInformation, ULONG Length, PULONG ResultLength)
{
    if (!KeyHandle || !ResultLength)
        return STATUS_INVALID_PARAMETER;

    *ResultLength = 0;

    std::shared_ptr<RegistryNode> node = dows_get_registry_node(KeyHandle, nullptr);
    if (!node)
        return STATUS_INVALID_HANDLE;

    std::lock_guard<std::mutex> lock(node->mutex);

    if (Index >= node->values.size())
        return STATUS_NO_MORE_ENTRIES;

    size_t count = 0;
    auto vit = node->values.begin();
    while (vit != node->values.end()) {
        if (count == Index)
            break;
        ++vit;
        ++count;
    }

    if (vit == node->values.end())
        return STATUS_NO_MORE_ENTRIES;

    const RegistryValue& val = vit->second;

    switch (KeyValueInformationClass) {
        case KeyValueBasicInformation:
        {
            size_t required = sizeof(KEY_VALUE_BASIC_INFORMATION) + val.name.length() * sizeof(WCHAR);
            if (Length < required) {
                *ResultLength = static_cast<ULONG>(required);
                return STATUS_BUFFER_TOO_SMALL;
            }

            auto info = reinterpret_cast<PKEY_VALUE_BASIC_INFORMATION>(KeyValueInformation);
            info->TitleIndex = node->title_index;
            info->Type = val.type;
            info->NameLength = static_cast<ULONG>(val.name.length() * sizeof(WCHAR));
            wcscpy_helper(info->Name, Length / sizeof(WCHAR), val.name);

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        case KeyValueFullInformation:
        {
            size_t required = sizeof(KEY_VALUE_FULL_INFORMATION) + val.name.length() * sizeof(WCHAR) + val.data.size();
            if (Length < required) {
                *ResultLength = static_cast<ULONG>(required);
                return STATUS_BUFFER_TOO_SMALL;
            }

            auto info = reinterpret_cast<PKEY_VALUE_FULL_INFORMATION>(KeyValueInformation);
            info->TitleIndex = node->title_index;
            info->Type = val.type;
            info->DataLength = static_cast<ULONG>(val.data.size());
            info->DataOffset = static_cast<ULONG>(sizeof(KEY_VALUE_FULL_INFORMATION) + val.name.length() * sizeof(WCHAR));
            info->NameLength = static_cast<ULONG>(val.name.length() * sizeof(WCHAR));
            wcscpy_helper(info->Name, Length / sizeof(WCHAR), val.name);
            memcpy(reinterpret_cast<BYTE*>(info) + info->DataOffset, val.data.data(), val.data.size());

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        case KeyValuePartialInformation:
        {
            size_t required = sizeof(KEY_VALUE_PARTIAL_INFORMATION) + val.data.size();
            if (Length < sizeof(KEY_VALUE_PARTIAL_INFORMATION)) {
                *ResultLength = static_cast<ULONG>(required);
                return STATUS_BUFFER_TOO_SMALL;
            }

            auto info = reinterpret_cast<PKEY_VALUE_PARTIAL_INFORMATION>(KeyValueInformation);
            info->TitleIndex = node->title_index;
            info->Type = val.type;
            ULONG copy_size = static_cast<ULONG>(std::min(val.data.size(),
                                    static_cast<size_t>(Length - sizeof(KEY_VALUE_PARTIAL_INFORMATION))));
            info->DataLength = copy_size;
            memcpy(info->Data, val.data.data(), copy_size);

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        default:
            return STATUS_INVALID_PARAMETER;
    }
}

NTSTATUS WINAPI NtDeleteValueKey(HANDLE KeyHandle, const UNICODE_STRING* ValueName)
{
    if (!KeyHandle || !ValueName)
        return STATUS_INVALID_PARAMETER;

    std::shared_ptr<RegistryNode> node = dows_get_registry_node(KeyHandle, nullptr);
    if (!node)
        return STATUS_INVALID_HANDLE;

    std::wstring val_name(ValueName->Buffer, ValueName->Length / sizeof(WCHAR));
    std::lock_guard<std::mutex> lock(node->mutex);
    auto vit = node->values.find(val_name);
    if (vit == node->values.end())
        return STATUS_OBJECT_NAME_NOT_FOUND;

    node->values.erase(vit);
    update_write_time(&node->last_write_time);

    return STATUS_SUCCESS;
}

/* Find and remove a shared_ptr from the tree.
 * The node will remain alive as long as handles reference it.
 * NOTE: Caller must hold g_registry_mutex. */
static bool remove_node_from_tree(std::shared_ptr<RegistryNode> target)
{
    std::lock_guard<std::mutex> root_lock(g_root->mutex);
    for (auto& [name, child] : g_root->children) {
        if (child == target) {
            g_root->children.erase(name);
            return true;
        }
        /* TODO: BFS to find parent, unoptimal */
        std::vector<std::pair<std::shared_ptr<RegistryNode>, std::wstring>> queue;
        {
            std::lock_guard<std::mutex> child_lock(child->mutex);
            for (auto& [cname, cchild] : child->children)
                queue.push_back({cchild, cname});
        }

        while (!queue.empty()) {
            auto [current, cur_name] = queue.front();
            queue.erase(queue.begin());

            std::lock_guard<std::mutex> current_lock(current->mutex);
            for (auto& [cname, cchild] : current->children) {
                if (cchild == target) {
                    current->children.erase(cname);
                    return true;
                }
                queue.push_back({cchild, cname});
            }
        }
    }
    return false;
}

NTSTATUS WINAPI NtDeleteKey(HANDLE KeyHandle)
{
    if (!KeyHandle)
        return STATUS_INVALID_PARAMETER;

    /* Get the shared_ptr for this node to remove from tree.
     * The node stays alive as long as handles hold references. */
    std::shared_ptr<RegistryNode> target = dows_get_registry_node(KeyHandle, nullptr);
    if (!target)
        return STATUS_INVALID_HANDLE;

    std::lock_guard<std::mutex> lock(g_registry_mutex);
    if (!remove_node_from_tree(target))
        return STATUS_OBJECT_NAME_NOT_FOUND;

    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtQueryKey(HANDLE KeyHandle, KEY_INFORMATION_CLASS KeyInformationClass,
                           PVOID KeyInformation, ULONG Length, PULONG ResultLength)
{
    if (!KeyHandle || !ResultLength)
        return STATUS_INVALID_PARAMETER;

    *ResultLength = 0;

    std::shared_ptr<RegistryNode> node = dows_get_registry_node(KeyHandle, nullptr);
    if (!node)
        return STATUS_INVALID_HANDLE;

    std::lock_guard<std::mutex> lock(node->mutex);

    switch (KeyInformationClass) {
        case KeyBasicInformation:
        {
            size_t required = sizeof(KEY_BASIC_INFORMATION) + node->name.length() * sizeof(WCHAR);
            if (Length < required) {
                *ResultLength = static_cast<ULONG>(required);
                return STATUS_BUFFER_TOO_SMALL;
            }

            auto info = reinterpret_cast<PKEY_BASIC_INFORMATION>(KeyInformation);
            info->LastWriteTime = node->last_write_time;
            info->TitleIndex = node->title_index;
            info->NameLength = static_cast<ULONG>(node->name.length() * sizeof(WCHAR));
            wcscpy_helper(info->Name, Length / sizeof(WCHAR), node->name);

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        case KeyNodeInformation:
        {
            size_t required = sizeof(KEY_NODE_INFORMATION) + node->name.length() * sizeof(WCHAR);
            if (Length < required) {
                *ResultLength = static_cast<ULONG>(required);
                return STATUS_BUFFER_TOO_SMALL;
            }

            auto info = reinterpret_cast<PKEY_NODE_INFORMATION>(KeyInformation);
            info->LastWriteTime = node->last_write_time;
            info->TitleIndex = node->title_index;
            info->ClassOffset = 0;
            info->ClassLength = 0;
            info->NameLength = static_cast<ULONG>(node->name.length() * sizeof(WCHAR));
            wcscpy_helper(info->Name, Length / sizeof(WCHAR), node->name);

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        case KeyFullInformation:
        {
            size_t required = sizeof(KEY_FULL_INFORMATION);
            if (Length < required) {
                *ResultLength = static_cast<ULONG>(required);
                return STATUS_BUFFER_TOO_SMALL;
            }

            auto info = reinterpret_cast<PKEY_FULL_INFORMATION>(KeyInformation);
            info->LastWriteTime = node->last_write_time;
            info->TitleIndex = node->title_index;
            info->ClassOffset = 0;
            info->ClassLength = 0;
            info->SubKeys = static_cast<ULONG>(node->children.size());
            info->MaxNameLen = static_cast<ULONG>(node->name.length() * sizeof(WCHAR));
            info->MaxClassLen = 0;
            info->Values = static_cast<ULONG>(node->values.size());
            info->MaxValueNameLen = 0;
            info->MaxValueDataLen = 0;

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        case KeyNameInformation:
        {
            size_t required = sizeof(KEY_NAME_INFORMATION) + node->name.length() * sizeof(WCHAR);
            if (Length < required) {
                *ResultLength = static_cast<ULONG>(required);
                return STATUS_BUFFER_TOO_SMALL;
            }

            auto info = reinterpret_cast<PKEY_NAME_INFORMATION>(KeyInformation);
            info->NameLength = static_cast<ULONG>(node->name.length() * sizeof(WCHAR));
            wcscpy_helper(info->Name, Length / sizeof(WCHAR), node->name);

            *ResultLength = static_cast<ULONG>(required);
            return STATUS_SUCCESS;
        }

        default:
            return STATUS_INVALID_PARAMETER;
    }
}

/* ========================================================================
 * Helper to add a value to a node
 * ======================================================================== */

static void add_value(std::shared_ptr<RegistryNode> node, const std::wstring& name, ULONG type,
                      const void* data, size_t data_size)
{
    if (!node)
        return;

    RegistryValue val;
    val.name = name;
    val.type = type;
    if (data && data_size > 0)
        val.data.assign(static_cast<const BYTE*>(data),
                        static_cast<const BYTE*>(data) + data_size);
    else if (type == REG_SZ && !name.empty())
    {
        /* Empty string: NUL-terminated */
        const BYTE zero = 0;
        val.data.push_back(zero);
    }
    std::lock_guard<std::mutex> lock(node->mutex);
    node->values[name] = val;
    update_write_time(&node->last_write_time);
}

static void add_value(std::shared_ptr<RegistryNode> node, const std::wstring& name, ULONG type,
                      const std::wstring& wide_str)
{
    if (!node) return;
    size_t size = (wide_str.size() + 1) * sizeof(WCHAR);
    add_value(node, name, type, wide_str.c_str(), size);
}

static void add_value(std::shared_ptr<RegistryNode> node, ULONG type, const char* str)
{
    if (!node || !str) return;
    int len = MultiByteToWideChar(CP_ACP, 0, str, -1, NULL, 0);
    if (len <= 0) return;
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_ACP, 0, str, -1, &w[0], len);
    add_value(node, L"", type, w.c_str(), w.size() * sizeof(WCHAR));
}

static void add_value(std::shared_ptr<RegistryNode> node, const std::wstring& name, ULONG type,
                      const char* str)
{
    if (!node || !str) return;
    int len = MultiByteToWideChar(CP_ACP, 0, str, -1, NULL, 0);
    if (len <= 0) return;
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_ACP, 0, str, -1, &w[0], len);
    add_value(node, name, type, w.c_str(), w.size() * sizeof(WCHAR));
}

static void add_value(std::shared_ptr<RegistryNode> node, const std::wstring& name, ULONG type,
                      DWORD dword_val)
{
    add_value(node, name, type, &dword_val, sizeof(DWORD));
}

/* ========================================================================
 * Registry initialization - populate default registry tree
 * ======================================================================== */

static void init_hkcr(std::shared_ptr<RegistryNode> root)
{
    /* HKCR\CLSID\ - empty, created dynamically by COM */
    /* HKCR\Interface\ - empty, created dynamically */
    /* HKCR\TypeLib\ - empty, created dynamically */
    /* HKCR\AppId\ - empty */
}

static void init_hkcu(std::shared_ptr<RegistryNode> root)
{
    /* --- HKCU\Keyboard Layout --- */
    auto kl_preload = resolve_path(root, L"Keyboard Layout\\Preload", true, nullptr);
    add_value(kl_preload, L"1", REG_SZ, "00000409");

    /* --- HKCU\Control Panel --- */
    /* Control Panel\Desktop */
    auto desktop = resolve_path(root, L"Control Panel\\Desktop", true, nullptr);
    add_value(desktop, L"TileWallPaper", REG_SZ, "0");
    add_value(desktop, L"Wallpaper", REG_SZ, L"");
    add_value(desktop, L"SCRNSAVE.EXE", REG_SZ, L"");

    /* Control Panel\Desktop\WindowMetrics */
    auto wm = resolve_path(root, L"Control Panel\\Desktop\\WindowMetrics",
                                    true, nullptr);
    add_value(wm, L"BorderWidth", REG_SZ, "-1");
    add_value(wm, L"ScrollHeight", REG_SZ, "-15");
    add_value(wm, L"ScrollWidth", REG_SZ, "-15");
    add_value(wm, L"CaptionHeight", REG_SZ, "-21");
    add_value(wm, L"CaptionWidth", REG_SZ, "-15");
    add_value(wm, L"MenuHeight", REG_SZ, "-21");
    add_value(wm, L"MenuWidth", REG_SZ, "-15");
    add_value(wm, L"IconSpacingX", REG_SZ, "-15");
    add_value(wm, L"IconSpacingY", REG_SZ, "-15");

    /* Control Panel\Colors */
    auto colors = resolve_path(root, L"Control Panel\\Colors", true, nullptr);
    add_value(colors, L"BACKGROUND", REG_SZ, "206 234 246");
    add_value(colors, L"APPWORKSPACE", REG_SZ, "128 128 128");
    add_value(colors, L"HIGHLIGHT", REG_SZ, "0 0 128");
    add_value(colors, L"HIGHLIGHTTEXT", REG_SZ, "255 255 255");
    add_value(colors, L"BUTTONFACE", REG_SZ, "212 208 200");
    add_value(colors, L"BUTTONTEXT", REG_SZ, "0 0 0");
    add_value(colors, L"DESKTOP", REG_SZ, "0 0 128");
    add_value(colors, L"GRAYTEXT", REG_SZ, "128 128 128");
    add_value(colors, L"INFOTEXT", REG_SZ, "0 0 0");
    add_value(colors, L"MENU", REG_SZ, "212 208 200");
    add_value(colors, L"MENUTEXT", REG_SZ, "0 0 0");
    add_value(colors, L"SCROLLBAR", REG_SZ, "212 208 200");
    add_value(colors, L"WINDOW", REG_SZ, "255 255 255");
    add_value(colors, L"WINDOWTEXT", REG_SZ, "0 0 0");

    /* Control Panel\Keyboard */
    auto keyboard = resolve_path(root, L"Control Panel\\Keyboard",
                                          true, nullptr);
    add_value(keyboard, L"Keyboard Delay", REG_SZ, "1");
    add_value(keyboard, L"Keyboard Speed", REG_SZ, "31");
    add_value(keyboard, L"InitialKeyboardIndicators", REG_SZ, "2");

    /* Control Panel\Mouse */
    auto mouse = resolve_path(root, L"Control Panel\\Mouse", true, nullptr);
    add_value(mouse, L"MouseSpeed", REG_SZ, "0");
    add_value(mouse, L"MouseThreshold1", REG_SZ, "0");
    add_value(mouse, L"MouseThreshold2", REG_SZ, "0");
    add_value(mouse, L"MouseSensitivity", REG_SZ, "10");
    add_value(mouse, L"DoubleClickHeight", REG_SZ, "4");
    add_value(mouse, L"DoubleClickWidth", REG_SZ, "4");
    add_value(mouse, L"DoubleClickTime", REG_SZ, "500");

    /* Control Panel\Sound */
    auto sound = resolve_path(root, L"Control Panel\\Sound", true, nullptr);
    add_value(sound, L"SoundSentry", REG_SZ, "0");
    add_value(sound, L"FallbackMode", REG_SZ, "0");
    add_value(sound, L"AlertSound", REG_SZ, "windows.wav");

    /* Control Panel\Accessibility */
    auto accessibility = resolve_path(root,
                                               L"Control Panel\\Accessibility",
                                               true, nullptr);
    auto show_sounds = resolve_path(root,
                                              L"Control Panel\\Accessibility\\ShowSounds",
                                              true, nullptr);
    add_value(show_sounds, L"StartupSound", REG_SZ, "0");

    auto keyboard_pref = resolve_path(root,
                                               L"Control Panel\\Accessibility\\Keyboard Preference",
                                               true, nullptr);
    add_value(keyboard_pref, L"Alternate Function Keys", REG_SZ, "0");

    auto blind_access = resolve_path(root,
                                              L"Control Panel\\Accessibility\\Blind Access",
                                              true, nullptr);
    add_value(blind_access, L"On", REG_SZ, "0");

    /* --- HKCU\Software --- */
    /* Software\Wine */
    auto wine = resolve_path(root, L"Software\\Wine", true, nullptr);

    /* Software\Wine\Fonts */
    auto wine_fonts = resolve_path(root, L"Software\\Wine\\Fonts", true, nullptr);
    add_value(wine_fonts, L"LogPixels", REG_DWORD, 96);
    add_value(wine_fonts, L"Path", REG_SZ, L"");
    add_value(wine_fonts, L"Codepages", REG_SZ, "437;850;1252");

    /* Software\Wine\Fonts\Replacements */
    resolve_path(root, L"Software\\Wine\\Fonts\\Replacements", true, nullptr);

    /* Software\Wine\Fonts\Cache */
    resolve_path(root, L"Software\\Wine\\Fonts\\Cache", true, nullptr);

    /* Software\Wine\Explorer */
    auto wine_explorer = resolve_path(root, L"Software\\Wine\\Explorer",
                                               true, nullptr);
    add_value(wine_explorer, L"Desktop", REG_SZ, L"ScreenSaver");

    /* Software\Wine\Explorer\Desktops */
    auto wine_desktops = resolve_path(root,
                                               L"Software\\Wine\\Explorer\\Desktops",
                                               true, nullptr);
    add_value(wine_desktops, L"Default", REG_SZ, "1024,768");

    /* Software\Wine\X11 Driver */
    resolve_path(root, L"Software\\Wine\\X11 Driver", true, nullptr);

    /* Software\Wine\AppDefaults */
    resolve_path(root, L"Software\\Wine\\AppDefaults", true, nullptr);

    /* Software\Wine\Temporary System Parameters */
    resolve_path(root, L"Software\\Wine\\Temporary System Parameters", true, nullptr);

    /* Software\Wine\Uniscribe\Fallback */
    auto uniscribe_fb = resolve_path(root,
                                              L"Software\\Wine\\Uniscribe\\Fallback",
                                              true, nullptr);
    add_value(uniscribe_fb, L"Default", REG_SZ, L"Arial");
}

static void init_hklm(std::shared_ptr<RegistryNode> root)
{
    /* --- HKLM\Software --- */
    auto sw = resolve_path(root, L"Software", true, nullptr);
    auto microsoft = resolve_path(root, L"Software\\Microsoft",
                                          true, nullptr);

    /* Software\Fonts */
    auto sw_fonts = resolve_path(root, L"Software\\Fonts", true, nullptr);
    add_value(sw_fonts, L"FIXEDFON.FON", REG_SZ, "vgafix.fon");
    add_value(sw_fonts, L"FONTS.FON", REG_SZ, "vgasys.fon");
    add_value(sw_fonts, L"OEMFONT.FON", REG_SZ, "vga850.fon");
    add_value(sw_fonts, L"LogPixels", REG_DWORD, 96);

    /* Software\Microsoft\Windows NT\CurrentVersion */
    auto nt_cv = resolve_path(root,
                                       L"Software\\Microsoft\\Windows NT\\CurrentVersion",
                                       true, nullptr);

    /* Windows */
    auto cv_windows = resolve_path(root,
                                            L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Windows",
                                            true, nullptr);
    add_value(cv_windows, L"Run", REG_SZ, L"");

    /* Fonts - default entries */
    auto cv_fonts = resolve_path(root,
                                          L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts",
                                          true, nullptr);
    add_value(cv_fonts, L"Arial (TrueType)", REG_SZ, L"arial.ttf");
    add_value(cv_fonts, L"Arial Narrow (TrueType)", REG_SZ, L"arialnr.ttf");
    add_value(cv_fonts, L"Arial Black (TrueType)", REG_SZ, L"arialbd.ttf");
    add_value(cv_fonts, L"Courier New (TrueType)", REG_SZ, L"cour.ttf");
    add_value(cv_fonts, L"Comic Sans MS (TrueType)", REG_SZ, L"comic.ttf");
    add_value(cv_fonts, L"Times New Roman (TrueType)", REG_SZ, L"times.ttf");
    add_value(cv_fonts, L"Tahoma (TrueType)", REG_SZ, L"tahomabd.ttf");
    add_value(cv_fonts, L"Verdana (TrueType)", REG_SZ, L"verdana.ttf");
    add_value(cv_fonts, L"Webdings (TrueType)", REG_SZ, L"webdings.ttf");

    /* FontDPI */
    auto font_dpi = resolve_path(root,
                                          L"Software\\Microsoft\\Windows NT\\CurrentVersion\\FontDPI",
                                          true, nullptr);
    add_value(font_dpi, L"LogPixels", REG_DWORD, 96);

    /* ICM\mntr - empty, iterated by enumerate */
    resolve_path(root, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\ICM\\mntr",
                 true, nullptr);

    /* AppCompatFlags\Layers - empty, queried per-app */
    resolve_path(root, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers",
                 true, nullptr);

    /* Software\Microsoft\WindowsRuntime\ActivatableClassId - empty */
    resolve_path(root, L"Software\\Microsoft\\WindowsRuntime\\ActivatableClassId",
                 true, nullptr);

    /* --- HKLM\System --- */
    auto sys = resolve_path(root, L"System", true, nullptr);
    auto ccs = resolve_path(root, L"System\\CurrentControlSet", true, nullptr);

    /* System\CurrentControlSet\Control */
    auto control = resolve_path(root, L"System\\CurrentControlSet\\Control",
                                         true, nullptr);

    /* System\CurrentControlSet\Control\Keyboard Layouts */
    resolve_path(root, L"System\\CurrentControlSet\\Control\\Keyboard Layouts",
                 true, nullptr);

    /* System\CurrentControlSet\Control\Video */
    resolve_path(root, L"System\\CurrentControlSet\\Control\\Video",
                 true, nullptr);

    /* System\CurrentControlSet\Control\Hardware Profiles\Current */
    resolve_path(root, L"System\\CurrentControlSet\\Control\\Hardware Profiles\\Current",
                 true, nullptr);

    /* --- HKLM\CurrentConfig --- */
    auto cc = resolve_path(root, L"CurrentConfig", true, nullptr);
    auto cc_sw = resolve_path(root, L"CurrentConfig\\Software", true, nullptr);
    auto cc_fonts = resolve_path(root, L"CurrentConfig\\Software\\Fonts",
                                          true, nullptr);
    add_value(cc_fonts, L"FIXEDFON.FON", REG_SZ, "vgafix.fon");
    add_value(cc_fonts, L"FONTS.FON", REG_SZ, "vgasys.fon");
    add_value(cc_fonts, L"OEMFONT.FON", REG_SZ, "vga850.fon");
    add_value(cc_fonts, L"LogPixels", REG_DWORD, 96);
}

void registry_init()
{
    g_root = std::make_shared<RegistryNode>(L"");

    /* Get the root node's subtrees */
    auto machine = resolve_path(g_root, L"Machine", true, nullptr);
    auto users = resolve_path(g_root, L"Users", true, nullptr);
    auto classes = resolve_path(g_root, L"Classes", true, nullptr);
    auto current_user = resolve_path(g_root, L"CurrentUser", true, nullptr);

    init_hklm(machine);
    init_hkcu(current_user);
    init_hkcr(classes);
}

}
