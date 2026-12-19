/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                    ./reflect.hpp
         Inspect managed types and instances
*/

#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <mutex>
#include <memory>
#include <string>
#include <vector>
#include "lua_values.hpp"
#include "symbols.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

enum reflect_kind : int {
    reflect_class = 1,
    reflect_method = 2,
    reflect_field = 4,
    reflect_property = 8,
    reflect_all = 15
};

struct reflect_hit {
    std::string kind;
    std::string asm_name;
    std::string ns;
    std::string cls;
    std::string name;
    std::string type;
    std::string params;
    std::string decl;
    bool is_static = false;
    bool has_getter = false;
    bool has_setter = false;
    int offset = -1;
    int boxed_offset = -1;
    size_t size = 0;
    uintptr_t address = 0;
    Il2CppClass* klass = nullptr;
};

struct reflect_result {
    std::vector<reflect_hit> hits;
    size_t indexed = 0;
    bool indexing = false;
    size_t scanned = 0;
    bool truncated = false;
    bool has_more = false;
    size_t next_cursor = 0;
};

static std::string reflect_lower(std::string text) {
    for (auto& c : text) c = (char)tolower((unsigned char)c);
    return text;
}

static std::string reflect_safe_string(const char* value, const std::string& fallback = {}) {
    char buffer[1024];
    if (!safe_copy_cstring(value, buffer, sizeof(buffer))) return fallback;
    return std::string(buffer);
}

static bool reflect_contains(const std::string& haystack, const std::string& needle_lower) {
    if (needle_lower.empty()) return true;
    if (needle_lower.size() > haystack.size()) return false;
    for (size_t i = 0; i <= haystack.size() - needle_lower.size(); ++i) {
        size_t j = 0;
        while (j < needle_lower.size() && (char)tolower((unsigned char)haystack[i + j]) == needle_lower[j]) ++j;
        if (j == needle_lower.size()) return true;
    }
    return false;
}

static std::vector<std::string> reflect_split_path(const std::string& text) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= text.size()) {
        size_t next = text.find('/', start);
        if (next == std::string::npos) next = text.size();
        parts.push_back(reflect_lower(text.substr(start, next - start)));
        start = next + 1;
    }
    while (!parts.empty() && parts.back().empty()) parts.pop_back();
    return parts;
}

static bool reflect_contains_lower(const std::string& haystack_lower, const std::string& needle_lower) {
    return needle_lower.empty() || haystack_lower.find(needle_lower) != std::string::npos;
}

static bool reflect_path_match_lower(const std::string& asm_name, const std::string& ns, const std::string& cls, const std::vector<std::string>& parts) {
    switch (parts.size()) {
        case 0: return true;
        case 1: return reflect_contains_lower(asm_name, parts[0]) || reflect_contains_lower(ns, parts[0]) || reflect_contains_lower(cls, parts[0]);
        case 2: return reflect_contains_lower(asm_name, parts[0]) && (reflect_contains_lower(ns, parts[1]) || reflect_contains_lower(cls, parts[1]));
        default: return reflect_contains_lower(asm_name, parts[0]) && reflect_contains_lower(ns, parts[1]) && reflect_contains_lower(cls, parts[2]);
    }
}

static std::string reflect_type_name(const Il2CppType* type) {
    if (!type || !symbol_plausible(type)) return "?";
    std::string full = type_full_name(type);
    static const char* aliases[][2] = {
        {"System.Void", "void"}, {"System.Int32", "int"}, {"System.UInt32", "uint"}, {"System.Int64", "long"},
        {"System.UInt64", "ulong"}, {"System.Int16", "short"}, {"System.UInt16", "ushort"}, {"System.Byte", "byte"},
        {"System.SByte", "sbyte"}, {"System.Single", "float"}, {"System.Double", "double"}, {"System.Boolean", "bool"},
        {"System.String", "string"}, {"System.Object", "object"}, {"System.Char", "char"}
    };
    for (auto& a : aliases)
        if (full == a[0]) return a[1];
    return full;
}

static std::string reflect_param_name(const MethodInfo* mi, int index) {
    if (!method_metadata_readable(mi) || index < 0 || index >= (int)mi->parameters_count) return "arg" + std::to_string(index);
    auto& methods = BNM::Internal::il2cppMethods;
    if (methods.il2cpp_method_get_param_name) {
        const char* name = methods.il2cpp_method_get_param_name(mi, (uint32_t)index);
        std::string copied = reflect_safe_string(name);
        if (!copied.empty()) return copied;
    }
    return "arg" + std::to_string(index);
}

static std::string reflect_method_params(const MethodInfo* mi) {
    if (!method_metadata_readable(mi)) return "";
    std::string out;
    for (int i = 0; i < (int)mi->parameters_count; ++i) {
        if (i) out += ", ";
        out += reflect_type_name(bnm_method_parameter_type(mi, static_cast<uint32_t>(i))) + " " + reflect_param_name(mi, i);
    }
    return out;
}

static const char* reflect_class_kind(Il2CppClass* k) {
    if (!class_metadata_readable(k)) return "?";
    if (k->enumtype) return "enum";
    if (bnm_class_is_value_type(k)) return "struct";
    if (k->flags & 0x20) return "interface";
    return "class";
}

static std::string reflect_ns(Il2CppClass* k) {
    if (!class_metadata_readable(k)) return "";
    return reflect_safe_string(k->namespaze);
}

static std::string reflect_full_name(Il2CppClass* k) {
    if (!class_metadata_readable(k)) return "?";
    std::string name = reflect_safe_string(k->name);
    if (name.empty()) return "?";
    std::string ns = reflect_ns(k);
    return ns.empty() ? name : ns + "." + name;
}

static std::string reflect_class_asm(Il2CppClass* k) {
    if (!class_metadata_readable(k) || !k->image || !is_readable_bytes(k->image, sizeof(Il2CppImage))) return "";
    return reflect_safe_string(k->image->name);
}

static reflect_hit reflect_make_hit(Il2CppClass* k, const char* kind, const std::string& name) {
    reflect_hit hit;
    hit.kind = kind;
    hit.asm_name = reflect_class_asm(k);
    hit.ns = reflect_ns(k);
    hit.cls = reflect_safe_string(k && class_metadata_readable(k) ? k->name : nullptr, "?");
    hit.name = name;
    hit.klass = k;
    return hit;
}

static reflect_hit reflect_method_hit(Il2CppClass* k, const MethodInfo* mi) {
    std::string name = method_metadata_readable(mi) ? reflect_safe_string(mi->name, "?") : "?";
    reflect_hit hit = reflect_make_hit(k, "method", name);
    hit.type = (mi && method_metadata_readable(mi)) ? reflect_type_name(mi->return_type) : "?";
    hit.params = reflect_method_params(mi);
    hit.is_static = mi && method_metadata_readable(mi) && (mi->flags & 0x10) != 0;
    hit.address = mi && method_metadata_readable(mi) && mi->methodPointer ? (uintptr_t)mi->methodPointer & 0x00FFFFFFFFFFFFFFULL : 0;
    return hit;
}

static reflect_hit reflect_field_hit(Il2CppClass* k, FieldInfo* fi) {
    std::string name = field_metadata_readable(fi) ? reflect_safe_string(fi->name, "?") : "?";
    reflect_hit hit = reflect_make_hit(k, "field", name);
    hit.type = (fi && field_metadata_readable(fi)) ? reflect_type_name(fi->type) : "?";
    hit.is_static = fi && field_metadata_readable(fi) && (fi->type->attrs & 0x10) != 0;
    if (field_metadata_readable(fi)) {
        hit.boxed_offset = fi->offset;
        hit.offset = fi->offset;
        auto& api = BNM::Internal::il2cppMethods;
        if (!hit.is_static && api.il2cpp_class_is_valuetype && api.il2cpp_class_is_valuetype(k) && hit.offset >= (int)sizeof(Il2CppObject))
            hit.offset -= sizeof(Il2CppObject);
        hit.size = lua_type_storage_size(fi->type);
    }
    return hit;
}

static bool reflect_property_readable(const PropertyInfo* property) {
    if (!property || !symbol_plausible(property) || !is_readable_bytes(property, sizeof(PropertyInfo))) return false;
    PropertyInfo copy{};
    if (!safe_copy_bytes(property, &copy, sizeof(copy))) return false;
    char property_name[512];
    if (!safe_copy_cstring(copy.name, property_name, sizeof(property_name))) return false;
    if (copy.get && !method_metadata_readable(copy.get)) return false;
    if (copy.set && !method_metadata_readable(copy.set)) return false;
    return true;
}

static reflect_hit reflect_property_hit(Il2CppClass* k, const PropertyInfo* pi) {
    PropertyInfo copy{};
    if (!pi || !safe_copy_bytes(pi, &copy, sizeof(copy))) return reflect_make_hit(k, "property", "?");
    std::string name = reflect_safe_string(copy.name, "?");
    reflect_hit hit = reflect_make_hit(k, "property", name);
    const MethodInfo* getter = copy.get && method_metadata_readable(copy.get) ? copy.get : nullptr;
    const MethodInfo* setter = copy.set && method_metadata_readable(copy.set) ? copy.set : nullptr;
    if (getter && getter->return_type) hit.type = reflect_type_name(getter->return_type);
    else if (setter && setter->parameters_count) hit.type = reflect_type_name(bnm_method_parameter_type(setter, 0));
    else hit.type = "?";
    hit.params = std::string(getter ? "get" : "") + (getter && setter ? ";" : "") + (setter ? "set" : "");
    hit.is_static = (getter && (getter->flags & 0x10)) || (setter && (setter->flags & 0x10));
    hit.has_getter = getter != nullptr;
    hit.has_setter = setter != nullptr;
    return hit;
}

struct reflect_query {
    std::string text;
    std::string path;
    int kinds = reflect_all;
    size_t limit = 400;
    size_t cursor = 0;
    int budget_ms = 25;
    size_t scan_limit = 64;
    std::string assembly;
    bool full_class_name = false;
};

struct reflect_class_record {
    Il2CppClass* klass = nullptr;
    std::string name;
    std::string namespace_name;
    std::string assembly_name;
    std::string name_lower;
    std::string namespace_lower;
    std::string assembly_lower;
};

static size_t reflect_pack_cursor(size_t class_index, uint32_t hit_index) {
    return static_cast<size_t>(((static_cast<uint64_t>(class_index) << 32) | hit_index) + 1ULL);
}

static void reflect_unpack_cursor(size_t cursor, size_t& class_index, uint32_t& hit_index) {
    uint64_t value = cursor ? static_cast<uint64_t>(cursor - 1) : 0;
    class_index = static_cast<size_t>(value >> 32);
    hit_index = static_cast<uint32_t>(value & 0xffffffffULL);
}

struct reflect_class_cache {
    std::vector<BNM::Image> images;
    std::vector<BNM::Class> active_classes;
    std::vector<reflect_class_record> records;
    size_t image_index = 0;
    size_t class_index = 0;
    bool initialized = false;
};

static std::mutex g_reflect_mutex;
static reflect_class_cache g_reflect_cache;

static const std::vector<reflect_class_record>* reflect_classes(size_t build_budget, bool& has_more) {
    auto images = BNM::Image::GetImages();
    bool images_changed = !g_reflect_cache.initialized || images.size() != g_reflect_cache.images.size();
    if (!images_changed) {
        for (size_t i = 0; i < images.size(); ++i) {
            if (images[i].GetInfo() != g_reflect_cache.images[i].GetInfo()) {
                images_changed = true;
                break;
            }
        }
    }
    if (images_changed) {
        g_reflect_cache.images = std::move(images);
        g_reflect_cache.active_classes.clear();
        g_reflect_cache.records.clear();
        g_reflect_cache.image_index = 0;
        g_reflect_cache.class_index = 0;
        g_reflect_cache.initialized = true;
    }

    size_t built = 0;
    const size_t budget = std::max<size_t>(1, build_budget);
    while (built < budget && (g_reflect_cache.image_index < g_reflect_cache.images.size() || g_reflect_cache.class_index < g_reflect_cache.active_classes.size())) {
        if (g_reflect_cache.class_index >= g_reflect_cache.active_classes.size()) {
            g_reflect_cache.active_classes.clear();
            g_reflect_cache.class_index = 0;
            BNM::Image image = g_reflect_cache.images[g_reflect_cache.image_index++];
            if (!image.IsValid()) continue;
            g_reflect_cache.active_classes = image.GetClasses(true);
            if (g_reflect_cache.active_classes.empty()) continue;
        }

        while (built < budget && g_reflect_cache.class_index < g_reflect_cache.active_classes.size()) {
            BNM::Class cls = g_reflect_cache.active_classes[g_reflect_cache.class_index++];
            ++built;
            Il2CppClass* k = cls.IsValid() ? cls.GetClass() : nullptr;
            if (!class_metadata_readable(k)) continue;
            char name[512];
            if (!safe_copy_cstring(k->name, name, sizeof(name)) || name[0] == '<') continue;
            reflect_class_record record;
            record.klass = k;
            record.name = name;
            record.namespace_name = reflect_ns(k);
            record.assembly_name = reflect_class_asm(k);
            record.name_lower = reflect_lower(record.name);
            record.namespace_lower = reflect_lower(record.namespace_name);
            record.assembly_lower = reflect_lower(record.assembly_name);
            g_reflect_cache.records.push_back(std::move(record));
        }
    }

    has_more = g_reflect_cache.image_index < g_reflect_cache.images.size() ||
               g_reflect_cache.class_index < g_reflect_cache.active_classes.size();
    return &g_reflect_cache.records;
}

static void warm_symbol_index() noexcept {
    try {
        il2cpp_thread_scope scope;
        if (!BNM::CurrentIl2CppThread()) return;
        bool more = true;
        while (more) {
            {
                std::lock_guard lock(g_reflect_mutex);
                reflect_classes(64, more);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(12));
        }
    } catch (...) {}
}

static reflect_result reflect_search(const reflect_query& query) {
    il2cpp_thread_scope thread_scope;
    if (!BNM::CurrentIl2CppThread()) return {};
    std::lock_guard<std::mutex> cache_lock(g_reflect_mutex);
    reflect_result result;
    std::string member_part = reflect_lower(query.text);
    std::string class_part;
    size_t split_at = member_part.find("::");
    size_t skip = 2;
    if (split_at == std::string::npos) {
        split_at = member_part.rfind('.');
        skip = 1;
    }
    if (!query.full_class_name && split_at != std::string::npos && split_at > 0 && split_at + skip < member_part.size()) {
        class_part = member_part.substr(0, split_at);
        member_part = member_part.substr(split_at + skip);
    }
    const bool qualified = !class_part.empty();
    const auto path_parts = reflect_split_path(query.path);

    bool cache_has_more = false;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(query.budget_ms);
    const auto* class_records = reflect_classes(std::min<size_t>(query.scan_limit, 128), cache_has_more);
    const size_t class_count = class_records->size();
    result.indexed = class_count;
    result.indexing = cache_has_more;
    size_t cursor_class = 0;
    uint32_t cursor_hit = 0;
    reflect_unpack_cursor(query.cursor, cursor_class, cursor_hit);
    cursor_class = std::min(cursor_class, class_count);
    size_t scanned = 0;
    size_t active_class_index = cursor_class;
    uint32_t active_hit_index = 0;

    auto push = [&](reflect_hit&& hit) {
        const uint32_t current_hit_index = active_hit_index++;
        if (active_class_index == cursor_class && current_hit_index < cursor_hit) return true;
        if (result.hits.size() >= query.limit) {
            result.truncated = true;
            result.has_more = true;
            result.next_cursor = reflect_pack_cursor(active_class_index, current_hit_index);
            return false;
        }
        result.hits.push_back(std::move(hit));
        return true;
    };

    for (size_t class_index = cursor_class; class_index < class_count; ++class_index) {
        if (scanned >= std::max<size_t>(1, query.scan_limit) || (scanned && std::chrono::steady_clock::now() >= deadline)) {
            result.has_more = true;
            result.next_cursor = reflect_pack_cursor(class_index, 0);
            break;
        }
        active_class_index = class_index;
        active_hit_index = 0;
        const auto& record = (*class_records)[class_index];
        Il2CppClass* k = record.klass;
        ++scanned;
        ++result.scanned;
        if (!class_metadata_readable(k)) continue;
        if (!query.assembly.empty() && record.assembly_name != query.assembly) continue;
        if (record.name.empty() || !reflect_path_match_lower(record.assembly_lower, record.namespace_lower, record.name_lower, path_parts)) continue;
        if (qualified && !reflect_contains_lower(record.name_lower, class_part)) continue;

        if (!qualified && (query.kinds & reflect_class) && reflect_contains_lower(query.full_class_name ? record.namespace_lower + "." + record.name_lower : record.name_lower, member_part)) {
            reflect_hit hit = reflect_make_hit(k, "class", record.name);
            hit.type = reflect_class_kind(k);
            if (!push(std::move(hit))) return result;
        }
        if (query.kinds & (reflect_method | reflect_field | reflect_property)) {
            if ((query.kinds & reflect_method) && k->methods && k->method_count <= 8192 &&
                address_plausible((uintptr_t)k->methods) && is_readable_bytes(k->methods, (size_t)k->method_count * sizeof(MethodInfo*))) {
                for (uint16_t i = 0; i < k->method_count; ++i) {
                    MethodInfo* mi = nullptr;
                    uintptr_t slot = (uintptr_t)k->methods + (size_t)i * sizeof(MethodInfo*);
                    if (!safe_copy_bytes((const void*)slot, &mi, sizeof(mi)) || !method_metadata_readable(mi)) continue;
                    std::string name = reflect_safe_string(mi->name);
                    if (name.empty() || !reflect_contains(name, member_part)) continue;
                    if (!push(reflect_method_hit(k, mi))) return result;
                }
            }
            if ((query.kinds & reflect_field) && k->fields && k->field_count <= 8192 &&
                address_plausible((uintptr_t)k->fields) && is_readable_bytes(k->fields, (size_t)k->field_count * sizeof(FieldInfo))) {
                for (uint16_t i = 0; i < k->field_count; ++i) {
                    FieldInfo field_copy{};
                    uintptr_t source_address = (uintptr_t)k->fields + (size_t)i * sizeof(FieldInfo);
                    const auto* source = reinterpret_cast<const uint8_t*>(source_address);
                    if (!safe_copy_bytes(source, &field_copy, sizeof(field_copy))) continue;
                    FieldInfo* fi = reinterpret_cast<FieldInfo*>(source_address);
                    if (!field_metadata_readable(fi)) continue;
                    std::string name = reflect_safe_string(field_copy.name);
                    if (name.empty() || !reflect_contains(name, member_part)) continue;
                    if (!push(reflect_field_hit(k, fi))) return result;
                }
            }
            if ((query.kinds & reflect_property) && k->properties && k->property_count <= 8192 &&
                address_plausible((uintptr_t)k->properties) && is_readable_bytes(k->properties, (size_t)k->property_count * sizeof(PropertyInfo))) {
                for (uint16_t i = 0; i < k->property_count; ++i) {
                    uintptr_t property_address = (uintptr_t)k->properties + (size_t)i * sizeof(PropertyInfo);
                    const PropertyInfo* pi = reinterpret_cast<const PropertyInfo*>(property_address);
                    PropertyInfo property_copy{};
                    if (!safe_copy_bytes(pi, &property_copy, sizeof(property_copy)) || !reflect_property_readable(pi)) continue;
                    std::string name = reflect_safe_string(property_copy.name);
                    if (name.empty() || !reflect_contains(name, member_part)) continue;
                    if (!push(reflect_property_hit(k, pi))) return result;
                }
            }
        }
    }
    if (!result.has_more && cursor_class + scanned < class_count) {
        result.has_more = true;
        result.next_cursor = reflect_pack_cursor(cursor_class + scanned, 0);
    } else if (!result.has_more && cache_has_more) {
        result.has_more = true;
        result.next_cursor = reflect_pack_cursor(class_count, 0);
    }
    if (result.has_more) result.truncated = true;
    return result;
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
