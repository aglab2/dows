#pragma once

#define NOMINMAX

#include <string>
#include <cstdint>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <unordered_map>
#include <variant>

#include "minwindef.h"
#include "windef.h"

template<class... Ts> struct overloaded : Ts... { using Ts::operator()...; };
template<class... Ts> overloaded(Ts...) -> overloaded<Ts...>;

using ResIdent = std::variant<DWORD, std::string>;

struct ResourceData {
    std::vector<uint32_t> storage;
    size_t data_size = 0;

    void assign(std::vector<uint8_t> bytes);
    const uint8_t *data() const;
    size_t size() const;
};

struct ResourceKey {
    ResIdent type;
    ResIdent name;

    bool operator==(const ResourceKey& other) const noexcept {
        return type == other.type && name == other.name;
    }
};

struct ResourceKeyHash {
    static size_t hash_ident(const ResIdent& id) noexcept {
        return std::visit(
            overloaded{
                [](DWORD v) { return std::hash<DWORD>{}(v); },
                [](const std::string& s) { return std::hash<std::string>{}(s); }
            },
            id
        );
    }

    size_t operator()(const ResourceKey& k) const noexcept {
        size_t h = hash_ident(k.type) ^ (hash_ident(k.name) << 1);
        h ^= h >> 16;
        h *= 0x5bd1e995;
        h ^= h >> 15;
        return h;
    }
};

struct Resources {
    using Languages = std::map<DWORD, ResourceData>;
    std::unordered_map<ResourceKey, Languages, ResourceKeyHash> resources;

    void insert(const ResIdent& type, const ResIdent& name, DWORD lang, std::vector<uint8_t> data);
    const ResourceData* find(const ResIdent& type, const ResIdent& name, DWORD lang = 0) const;
};

struct Resources dows_load_resource(const std::string& dll_path);
struct Resources dows_load_executable_resource();
