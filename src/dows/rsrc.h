#pragma once

#define NOMINMAX

#include <string>
#include <cstdint>
#include <vector>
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
    std::vector<uint8_t> data;
};

struct ResourceKey {
    ResIdent type;
    ResIdent name;
    DWORD    language;

    bool operator==(const ResourceKey& other) const noexcept {
        return type == other.type && name == other.name && language == other.language;
    }
};

struct ResourceKeyHash {
    size_t hash_ident(const ResIdent& id) const noexcept {
        return std::visit(
            overloaded{
                [](DWORD v) { return std::hash<DWORD>{}(v); },
                [](const std::string& s) { return std::hash<std::string>{}(s); }
            },
            id
        );
    }

    size_t operator()(const ResourceKey& k) const noexcept {
        size_t h = hash_ident(k.type) ^ (hash_ident(k.name) << 1) ^ (k.language << 2);
        h ^= h >> 16;
        h *= 0x5bd1e995;
        h ^= h >> 15;
        return h;
    }
};

struct Resources {
    std::unordered_map<ResourceKey, ResourceData, ResourceKeyHash> resources;

    void insert(const ResIdent& type, const ResIdent& name, DWORD lang, std::vector<uint8_t> data);
    const ResourceData* find(const ResIdent& type, const ResIdent& name, DWORD lang = 0) const;
};

struct Resources dows_load_resource(const std::string& dll_path);
