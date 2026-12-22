/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./dummy_dll.hpp
             Write managed metadata stubs
*/

#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <chrono>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <tuple>
#include <unordered_set>
#include <vector>
#include "json.hpp"
#include "dump_layout.hpp"
#include <dlfcn.h>
#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

struct dummy_field_row {
    uint16_t flags = 0;
    uint32_t name = 0;
    uint32_t signature = 0;
    uint32_t rid = 0;
    FieldInfo* source = nullptr;
};

struct dummy_param_row {
    uint16_t flags = 0;
    uint16_t sequence = 0;
    uint32_t name = 0;
};

struct dummy_method_row {
    uint32_t rva = 0;
    uint16_t impl_flags = 0;
    uint16_t flags = 0;
    uint32_t name = 0;
    uint32_t signature = 0;
    uint32_t param_list = 1;
    uint32_t rid = 0;
    const MethodInfo* source = nullptr;
    Il2CppClass* owner = nullptr;
};

struct dummy_property_row {
    uint16_t flags = 0;
    uint32_t name = 0;
    uint32_t signature = 0;
    uint32_t rid = 0;
    const PropertyInfo* source = nullptr;
};

struct dummy_event_row {
    uint16_t flags = 0;
    uint32_t name = 0;
    uint32_t event_type = 0;
    uint32_t rid = 0;
    const EventInfo* source = nullptr;
};

struct dummy_typedef_row {
    uint32_t flags = 0;
    uint32_t name = 0;
    uint32_t namespaze = 0;
    uint32_t extends = 0;
    uint32_t field_list = 1;
    uint32_t method_list = 1;
    uint32_t rid = 0;
    Il2CppClass* source = nullptr;
};

struct dummy_typeref_row {
    uint32_t scope = 0;
    uint32_t name = 0;
    uint32_t namespaze = 0;
};

struct dummy_memberref_row {
    uint32_t parent = 0;
    uint32_t name = 0;
    uint32_t signature = 0;
};

struct dummy_custom_attribute_row {
    uint32_t parent = 0;
    uint32_t type = 0;
    uint32_t value = 0;
};

struct dummy_assemblyref_row {
    uint16_t major = 0;
    uint16_t minor = 0;
    uint16_t build = 0;
    uint16_t revision = 0;
    uint32_t flags = 0;
    uint32_t public_key = 0;
    uint32_t name = 0;
    uint32_t culture = 0;
    uint32_t hash = 0;
};

struct dummy_blob_heap {
    std::vector<uint8_t> bytes{0};

    static void append_compressed(std::vector<uint8_t>& out, uint32_t value) {
        if (value <= 0x7f) out.push_back(static_cast<uint8_t>(value));
        else if (value <= 0x3fff) {
            out.push_back(static_cast<uint8_t>((value >> 8) | 0x80));
            out.push_back(static_cast<uint8_t>(value));
        } else {
            out.push_back(static_cast<uint8_t>((value >> 24) | 0xc0));
            out.push_back(static_cast<uint8_t>(value >> 16));
            out.push_back(static_cast<uint8_t>(value >> 8));
            out.push_back(static_cast<uint8_t>(value));
        }
    }

    uint32_t add(const std::vector<uint8_t>& value) {
        if (value.empty()) return 0;
        uint32_t index = static_cast<uint32_t>(bytes.size());
        append_compressed(bytes, static_cast<uint32_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
        return index;
    }

    uint32_t add_text(const std::string& value) {
        return add(std::vector<uint8_t>(value.begin(), value.end()));
    }
};

struct dummy_string_heap {
    std::vector<uint8_t> bytes{0};
    std::unordered_map<std::string, uint32_t> indices;

    uint32_t add(const std::string& value) {
        if (value.empty()) return 0;
        auto found = indices.find(value);
        if (found != indices.end()) return found->second;
        uint32_t index = static_cast<uint32_t>(bytes.size());
        bytes.insert(bytes.end(), value.begin(), value.end());
        bytes.push_back(0);
        indices.emplace(value, index);
        return index;
    }
};

static void dummy_put_u8(std::vector<uint8_t>& out, uint8_t value) { out.push_back(value); }
static void dummy_put_u16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value));
    out.push_back(static_cast<uint8_t>(value >> 8));
}
static void dummy_put_u32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>(value));
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value >> 16));
    out.push_back(static_cast<uint8_t>(value >> 24));
}
static void dummy_put_u64(std::vector<uint8_t>& out, uint64_t value) {
    dummy_put_u32(out, static_cast<uint32_t>(value));
    dummy_put_u32(out, static_cast<uint32_t>(value >> 32));
}
static void dummy_patch_u16(std::vector<uint8_t>& out, size_t offset, uint16_t value) {
    if (offset + 2 > out.size()) return;
    out[offset] = static_cast<uint8_t>(value);
    out[offset + 1] = static_cast<uint8_t>(value >> 8);
}
static void dummy_patch_u32(std::vector<uint8_t>& out, size_t offset, uint32_t value) {
    if (offset + 4 > out.size()) return;
    out[offset] = static_cast<uint8_t>(value);
    out[offset + 1] = static_cast<uint8_t>(value >> 8);
    out[offset + 2] = static_cast<uint8_t>(value >> 16);
    out[offset + 3] = static_cast<uint8_t>(value >> 24);
}
static void dummy_align(std::vector<uint8_t>& out, size_t alignment) {
    while (out.size() % alignment) out.push_back(0);
}
static uint32_t dummy_crc32(const uint8_t* data, size_t size) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

struct dummy_dll_builder;
static void dummy_apply_advanced_content(dummy_dll_builder& builder);

struct dummy_dll_builder {
    Il2CppImage* image = nullptr;
    std::vector<Il2CppClass*> classes;
    std::vector<Il2CppImage*> loaded_images;
    std::vector<dummy_typedef_row> type_defs;
    std::vector<dummy_typeref_row> type_refs;
    std::vector<dummy_memberref_row> member_refs;
    std::vector<dummy_custom_attribute_row> custom_attributes;
    std::vector<dummy_assemblyref_row> assembly_refs;
    std::vector<dummy_field_row> fields;
    std::vector<dummy_method_row> methods;
    std::vector<dummy_param_row> params;
    std::vector<dummy_property_row> properties;
    std::vector<dummy_event_row> events;
    std::vector<std::pair<uint32_t, uint32_t>> interface_impls;
    std::vector<std::pair<uint32_t, uint32_t>> nested_classes;
    std::vector<std::pair<uint32_t, uint32_t>> event_maps;
    std::vector<std::pair<uint32_t, uint32_t>> property_maps;
    std::vector<std::tuple<uint16_t, uint32_t, uint32_t>> method_semantics;
    std::vector<std::tuple<uint32_t, uint32_t, uint32_t>> constants;
    std::vector<std::tuple<uint16_t, uint32_t, uint32_t>> generic_params;
    std::unordered_map<Il2CppClass*, uint32_t> class_rids;
    std::unordered_map<const FieldInfo*, uint32_t> field_rids;
    std::unordered_map<const MethodInfo*, uint32_t> method_rids;
    std::unordered_map<const MethodInfo*, std::string> recovered_method_sources;
    std::unordered_map<const FieldInfo*, std::string> runtime_field_descriptions;
    uint32_t reconstructed_attribute_ctor_rid = 0;
    bool advanced_dump = false;
    std::map<std::string, uint32_t> assembly_ref_rids;
    std::map<std::string, uint32_t> type_ref_rids;
    dummy_string_heap strings;
    dummy_blob_heap blobs;
    std::vector<uint8_t> guid_heap;
    std::vector<std::vector<uint8_t>> method_bodies;
    std::vector<uint32_t> method_body_offsets;
    uint32_t assembly_name = 0;
    uint32_t module_name = 0;
    uint32_t mvid_index = 1;
    uint32_t failed_types = 0;

    static std::string safe_cstr(const char* value, const std::string& fallback = {}) {
        char buffer[1024];
        if (!safe_copy_cstring(value, buffer, sizeof(buffer))) return fallback;
        return std::string(buffer);
    }

    static std::string image_assembly_name(const Il2CppImage* target) {
        if (!target || !is_valid_pointer(target)) return "mscorlib";
        std::string name = safe_cstr(target->nameNoExt, safe_cstr(target->name, "Assembly"));
        size_t dot = name.rfind('.');
        if (dot != std::string::npos) name.resize(dot);
        return name.empty() ? "Assembly" : name;
    }

    static const Il2CppGenericInst* generic_class_inst(const Il2CppGenericClass* generic) {
        if (!generic || !is_valid_pointer(generic) || !is_readable(generic, sizeof(Il2CppGenericClass))) return nullptr;
#if UNITY_VER == 606
        return generic->class_inst;
#else
        return generic->context.class_inst;
#endif
    }

    static Il2CppClass* generic_definition_class(const Il2CppType* type, const Il2CppGenericClass* generic) {
        if (!type || !is_valid_pointer(type) || !is_readable(type, sizeof(Il2CppType)) || !generic || !is_valid_pointer(generic) || !is_readable(generic, sizeof(Il2CppGenericClass))) return nullptr;
#if UNITY_VER >= 202 && UNITY_VER != 606
        if (generic->type && is_valid_pointer(generic->type)) {
            Il2CppClass* definition = Class(generic->type).GetClass();
            if (definition && is_valid_pointer(definition)) return definition;
        }
#endif
        if (generic->cached_class && is_valid_pointer(generic->cached_class)) return generic->cached_class;
        Il2CppClass* resolved = Class(type).GetClass();
        return resolved && is_valid_pointer(resolved) ? resolved : nullptr;
    }

    static std::string image_file_name(const Il2CppImage* target) {
        std::string name = safe_cstr(target ? target->name : nullptr, "Assembly.dll");
        if (name.empty()) name = "Assembly.dll";
        for (char& ch : name) {
            unsigned char c = static_cast<unsigned char>(ch);
            if (c < 32 || ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' || ch == '|') ch = '_';
        }
        if (name.size() < 4 || name.substr(name.size() - 4) != ".dll") name += ".dll";
        return name;
    }

    static uint16_t clamp_version(int32_t value) {
        if (value < 0) return 0;
        if (value > 65535) return 65535;
        return static_cast<uint16_t>(value);
    }

    uint32_t ensure_assembly_ref(const Il2CppImage* target) {
        std::string name = image_assembly_name(target);
        auto found = assembly_ref_rids.find(name);
        if (found != assembly_ref_rids.end()) return found->second;
        dummy_assemblyref_row row;
        row.name = strings.add(name);
        uint32_t rid = static_cast<uint32_t>(assembly_refs.size() + 1);
        assembly_refs.push_back(row);
        assembly_ref_rids.emplace(name, rid);
        return rid;
    }

    uint32_t ensure_reconstructed_code_attribute_ctor() {
        if (reconstructed_attribute_ctor_rid) return reconstructed_attribute_ctor_rid;

        uint32_t base_type = ensure_type_ref(nullptr, "System", "Attribute");
        dummy_typedef_row type_row;
        type_row.flags = 0x00100100u;
        type_row.name = strings.add("reconstructed_code_attribute");
        type_row.namespaze = strings.add("BNMExplorerDump");
        type_row.extends = base_type;
        type_row.field_list = static_cast<uint32_t>(fields.size() + 1);
        type_row.method_list = static_cast<uint32_t>(methods.size() + 1);
        type_row.rid = static_cast<uint32_t>(type_defs.size() + 1);
        type_defs.push_back(type_row);

        dummy_field_row field_row;
        field_row.flags = 0x0001u;
        field_row.name = strings.add("_code");
        field_row.rid = static_cast<uint32_t>(fields.size() + 1);
        field_row.signature = blobs.add(std::vector<uint8_t>{0x06, 0x0e});
        fields.push_back(field_row);

        const uint32_t base_type_rid = base_type >> 2;
        dummy_memberref_row base_ctor;
        base_ctor.parent = (base_type_rid << 3) | 1u;
        base_ctor.name = strings.add(".ctor");
        base_ctor.signature = blobs.add(std::vector<uint8_t>{0x20, 0x00, 0x01});
        member_refs.push_back(base_ctor);
        const uint32_t base_ctor_rid = static_cast<uint32_t>(member_refs.size());

        dummy_method_row ctor_row;
        ctor_row.impl_flags = 0;
        ctor_row.flags = 0x1886u;
        ctor_row.name = strings.add(".ctor");
        ctor_row.signature = blobs.add(std::vector<uint8_t>{0x20, 0x01, 0x01, 0x0e});
        ctor_row.param_list = static_cast<uint32_t>(params.size() + 1);
        ctor_row.rid = static_cast<uint32_t>(methods.size() + 1);
        const uint32_t field_rid = field_row.rid;
        methods.push_back(ctor_row);
        reconstructed_attribute_ctor_rid = ctor_row.rid;

        dummy_param_row parameter;
        parameter.sequence = 1;
        parameter.name = strings.add("code");
        params.push_back(parameter);

        std::vector<uint8_t> il{0x02, 0x28};
        dummy_put_u32(il, 0x0a000000u | base_ctor_rid);
        il.push_back(0x02);
        il.push_back(0x03);
        il.push_back(0x7d);
        dummy_put_u32(il, 0x04000000u | field_rid);
        il.push_back(0x2a);
        if (il.empty() || il.size() > 63) throw std::runtime_error("generated metadata attribute constructor is too large");
        std::vector<uint8_t> body;
        body.reserve(il.size() + 1);
        body.push_back(static_cast<uint8_t>((il.size() << 2) | 0x02u));
        body.insert(body.end(), il.begin(), il.end());
        method_bodies.push_back(std::move(body));
        return reconstructed_attribute_ctor_rid;
    }

    void add_reconstructed_code_attribute(uint32_t parent, uint32_t constructor_rid, const std::string& source) {
        if (!parent || !constructor_rid || source.empty()) return;
        const size_t max_text = 16000;
        std::string value = source.substr(0, max_text);
        std::vector<uint8_t> blob{0x01, 0x00};
        dummy_blob_heap::append_compressed(blob, static_cast<uint32_t>(value.size()));
        blob.insert(blob.end(), value.begin(), value.end());
        blob.push_back(0x00);
        blob.push_back(0x00);
        dummy_custom_attribute_row row;
        row.parent = parent;
        row.type = (constructor_rid << 3) | 2u;
        row.value = blobs.add(blob);
        custom_attributes.push_back(row);
    }

    uint32_t ensure_type_ref(const Il2CppImage* target, const std::string& ns, const std::string& name) {
        const Il2CppImage* actual_image = target;
        std::string asm_name = image_assembly_name(actual_image);
        std::string key = asm_name + "\x1f" + ns + "\x1f" + name;
        auto found = type_ref_rids.find(key);
        if (found != type_ref_rids.end()) return found->second;
        uint32_t asm_rid = ensure_assembly_ref(actual_image);
        dummy_typeref_row row;
        row.scope = (asm_rid << 2) | 2u;
        row.name = strings.add(name);
        row.namespaze = strings.add(ns);
        uint32_t rid = static_cast<uint32_t>(type_refs.size() + 1);
        type_refs.push_back(row);
        type_ref_rids.emplace(std::move(key), rid);
        return (rid << 2) | 1u;
    }

    static const Il2CppType* safe_parameter_type(const MethodInfo* method, uint32_t index) {
        if (!method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo)) || index >= method->parameters_count || !method->parameters || !is_valid_pointer(method->parameters)) return nullptr;
#if UNITY_VER < 212
        const ParameterInfo* parameter = &method->parameters[index];
        if (!is_readable(parameter, sizeof(ParameterInfo))) return nullptr;
        const Il2CppType* type = parameter->parameter_type;
#else
        const Il2CppType* const* parameters = method->parameters;
        if (!is_readable(&parameters[index], sizeof(Il2CppType*))) return nullptr;
        const Il2CppType* type = parameters[index];
#endif
        return type && is_valid_pointer(type) && is_readable(type, sizeof(Il2CppType)) ? type : nullptr;
    }

    static const Il2CppType* class_byval_type(Il2CppClass* klass) {
        if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass))) return nullptr;
#if UNITY_VER < 181
        return klass->byval_arg;
#else
        return &klass->byval_arg;
#endif
    }

    uint32_t type_def_or_ref(Il2CppClass* klass) {
        if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass))) return ensure_type_ref(nullptr, "System", "Object");
        auto local = class_rids.find(klass);
        if (local != class_rids.end()) return local->second << 2;
        std::string ns = safe_cstr(klass->namespaze);
        std::string name = safe_cstr(klass->name, "UnknownType");
        return ensure_type_ref(klass->image, ns, name);
    }

    uint32_t type_def_or_ref(const Il2CppType* type) {
        if (!type || !is_valid_pointer(type) || !is_readable(type, sizeof(Il2CppType))) return ensure_type_ref(nullptr, "System", "Object");
        Il2CppClass* klass = nullptr;
        if (type->type == IL2CPP_TYPE_GENERICINST && type->data.generic_class && is_valid_pointer(type->data.generic_class)) {
            klass = generic_definition_class(type, type->data.generic_class);
        } else {
            klass = Class(type).GetClass();
        }
        return type_def_or_ref(klass);
    }

    static uint32_t compressed_uint(uint32_t value, std::vector<uint8_t>& out) {
        if (value <= 0x7f) out.push_back(static_cast<uint8_t>(value));
        else if (value <= 0x3fff) {
            out.push_back(static_cast<uint8_t>((value >> 8) | 0x80));
            out.push_back(static_cast<uint8_t>(value));
        } else {
            out.push_back(static_cast<uint8_t>((value >> 24) | 0xc0));
            out.push_back(static_cast<uint8_t>(value >> 16));
            out.push_back(static_cast<uint8_t>(value >> 8));
            out.push_back(static_cast<uint8_t>(value));
        }
        return value;
    }

    static uint32_t generic_variable_index(const Il2CppType* type) {
        if (!type || !is_valid_pointer(type) || !is_readable(type, sizeof(Il2CppType))) return 0;
#if UNITY_VER < 202
        int32_t index = type->data.genericParameterIndex;
#else
        int32_t index = type->data.__genericParameterIndex;
#endif
        return index >= 0 && index < 128 ? static_cast<uint32_t>(index) : 0u;
    }

    void encode_type(const Il2CppType* type, std::vector<uint8_t>& sig, int depth = 0) {
        if (depth > 24 || !type || !is_valid_pointer(type) || !is_readable(type, sizeof(Il2CppType))) {
            sig.push_back(0x1c);
            return;
        }
        if (type->byref && type->type != IL2CPP_TYPE_BYREF) sig.push_back(0x10);
        switch (type->type) {
            case IL2CPP_TYPE_VOID: sig.push_back(0x01); return;
            case IL2CPP_TYPE_BOOLEAN: sig.push_back(0x02); return;
            case IL2CPP_TYPE_CHAR: sig.push_back(0x03); return;
            case IL2CPP_TYPE_I1: sig.push_back(0x04); return;
            case IL2CPP_TYPE_U1: sig.push_back(0x05); return;
            case IL2CPP_TYPE_I2: sig.push_back(0x06); return;
            case IL2CPP_TYPE_U2: sig.push_back(0x07); return;
            case IL2CPP_TYPE_I4: sig.push_back(0x08); return;
            case IL2CPP_TYPE_U4: sig.push_back(0x09); return;
            case IL2CPP_TYPE_I8: sig.push_back(0x0a); return;
            case IL2CPP_TYPE_U8: sig.push_back(0x0b); return;
            case IL2CPP_TYPE_R4: sig.push_back(0x0c); return;
            case IL2CPP_TYPE_R8: sig.push_back(0x0d); return;
            case IL2CPP_TYPE_STRING: sig.push_back(0x0e); return;
            case IL2CPP_TYPE_PTR:
                sig.push_back(0x0f);
                encode_type(type->data.type, sig, depth + 1);
                return;
            case IL2CPP_TYPE_BYREF:
                sig.push_back(0x10);
                encode_type(type->data.type, sig, depth + 1);
                return;
            case IL2CPP_TYPE_VALUETYPE:
            case IL2CPP_TYPE_ENUM:
                sig.push_back(0x11);
                compressed_uint(type_def_or_ref(type), sig);
                return;
            case IL2CPP_TYPE_CLASS:
                sig.push_back(0x12);
                compressed_uint(type_def_or_ref(type), sig);
                return;
            case IL2CPP_TYPE_VAR:
                sig.push_back(0x13);
                compressed_uint(generic_variable_index(type), sig);
                return;
            case IL2CPP_TYPE_ARRAY: {
                sig.push_back(0x14);
                const Il2CppArrayType* array = type->data.array;
                if (!array || !is_valid_pointer(array)) {
                    sig.push_back(0x1c);
                    compressed_uint(1, sig);
                    compressed_uint(0, sig);
                    compressed_uint(0, sig);
                    return;
                }
                encode_type(array->etype, sig, depth + 1);
                compressed_uint(array->rank ? array->rank : 1, sig);
                uint32_t sizes = array->numsizes > 16 ? 16 : array->numsizes;
                compressed_uint(sizes, sig);
                for (uint32_t i = 0; i < sizes; ++i) compressed_uint(array->sizes && is_valid_pointer(array->sizes) ? static_cast<uint32_t>(std::max(0, array->sizes[i])) : 0, sig);
                uint32_t lowers = array->numlobounds > 16 ? 16 : array->numlobounds;
                compressed_uint(lowers, sig);
                for (uint32_t i = 0; i < lowers; ++i) compressed_uint(array->lobounds && is_valid_pointer(array->lobounds) ? static_cast<uint32_t>(std::max(0, array->lobounds[i])) : 0, sig);
                return;
            }
            case IL2CPP_TYPE_GENERICINST: {
                sig.push_back(0x15);
                Il2CppClass* klass = nullptr;
                const Il2CppGenericInst* inst = nullptr;
                if (type->data.generic_class && is_valid_pointer(type->data.generic_class)) {
                    const Il2CppGenericClass* generic = type->data.generic_class;
                    klass = generic_definition_class(type, generic);
                    inst = generic_class_inst(generic);
                }
                if (!klass) {
                    sig.push_back(0x12);
                    compressed_uint(type_def_or_ref(type), sig);
                    compressed_uint(0, sig);
                    return;
                }
                sig.push_back((klass->enumtype || bnm_class_is_value_type(klass)) ? 0x11 : 0x12);
                compressed_uint(type_def_or_ref(klass), sig);
                uint32_t argc = inst && is_valid_pointer(inst) && inst->type_argc <= 128 ? inst->type_argc : 0;
                compressed_uint(argc, sig);
                for (uint32_t i = 0; i < argc; ++i) {
                    const Il2CppType* arg = inst->type_argv && is_valid_pointer(inst->type_argv) ? inst->type_argv[i] : nullptr;
                    encode_type(arg, sig, depth + 1);
                }
                return;
            }
            case IL2CPP_TYPE_TYPEDBYREF: sig.push_back(0x16); return;
            case IL2CPP_TYPE_I: sig.push_back(0x18); return;
            case IL2CPP_TYPE_U: sig.push_back(0x19); return;
            case IL2CPP_TYPE_OBJECT: sig.push_back(0x1c); return;
            case IL2CPP_TYPE_SZARRAY:
                sig.push_back(0x1d);
                encode_type(type->data.type, sig, depth + 1);
                return;
            case IL2CPP_TYPE_MVAR:
                sig.push_back(0x1e);
                compressed_uint(generic_variable_index(type), sig);
                return;
            case IL2CPP_TYPE_FNPTR:
                sig.push_back(0x1b);
                sig.push_back(0x00);
                compressed_uint(0, sig);
                sig.push_back(0x01);
                return;
            default:
                sig.push_back(0x1c);
                return;
        }
    }

    std::string type_display(const Il2CppType* type, int depth = 0) {
        if (depth > 16 || !type || !is_valid_pointer(type) || !is_readable(type, sizeof(Il2CppType))) return "object";
        static const std::pair<int, const char*> aliases[] = {
            {IL2CPP_TYPE_VOID,"void"},{IL2CPP_TYPE_BOOLEAN,"bool"},{IL2CPP_TYPE_CHAR,"char"},{IL2CPP_TYPE_I1,"sbyte"},
            {IL2CPP_TYPE_U1,"byte"},{IL2CPP_TYPE_I2,"short"},{IL2CPP_TYPE_U2,"ushort"},{IL2CPP_TYPE_I4,"int"},
            {IL2CPP_TYPE_U4,"uint"},{IL2CPP_TYPE_I8,"long"},{IL2CPP_TYPE_U8,"ulong"},{IL2CPP_TYPE_R4,"float"},
            {IL2CPP_TYPE_R8,"double"},{IL2CPP_TYPE_STRING,"string"},{IL2CPP_TYPE_OBJECT,"object"},{IL2CPP_TYPE_I,"nint"},{IL2CPP_TYPE_U,"nuint"}
        };
        for (const auto& alias : aliases) if (type->type == alias.first) return alias.second;
        if (type->type == IL2CPP_TYPE_PTR) return type_display(type->data.type, depth + 1) + "*";
        if (type->type == IL2CPP_TYPE_BYREF || type->byref) return type_display(type->data.type, depth + 1) + "&";
        if (type->type == IL2CPP_TYPE_SZARRAY) return type_display(type->data.type, depth + 1) + "[]";
        if (type->type == IL2CPP_TYPE_ARRAY) {
            const Il2CppArrayType* array = type->data.array;
            uint32_t rank = array && is_valid_pointer(array) && array->rank ? std::min<uint32_t>(array->rank, 8) : 1;
            std::string suffix = "[";
            for (uint32_t i = 1; i < rank; ++i) suffix += ",";
            return type_display(array && is_valid_pointer(array) ? array->etype : nullptr, depth + 1) + suffix + "]";
        }
        if (type->type == IL2CPP_TYPE_VAR) return "T" + std::to_string(generic_variable_index(type));
        if (type->type == IL2CPP_TYPE_MVAR) return "M" + std::to_string(generic_variable_index(type));
        Il2CppClass* klass = nullptr;
        if (type->type == IL2CPP_TYPE_GENERICINST && type->data.generic_class && is_valid_pointer(type->data.generic_class)) {
            auto* generic = type->data.generic_class;
            klass = generic_definition_class(type, generic);
            if (klass) {
                std::string name = safe_cstr(klass->name, "UnknownType");
                size_t tick = name.rfind('`');
                if (tick != std::string::npos) name.resize(tick);
                std::string ns = safe_cstr(klass->namespaze);
                if (!ns.empty()) name = ns + "." + name;
                const Il2CppGenericInst* inst = generic_class_inst(generic);
                uint32_t argc = inst && is_valid_pointer(inst) && inst->type_argc <= 128 ? inst->type_argc : 0;
                if (argc) {
                    name += "<";
                    for (uint32_t i = 0; i < argc; ++i) {
                        if (i) name += ", ";
                        name += type_display(inst->type_argv && is_valid_pointer(inst->type_argv) ? inst->type_argv[i] : nullptr, depth + 1);
                    }
                    name += ">";
                }
                return name;
            }
        }
        klass = Class(type).GetClass();
        if (klass && is_valid_pointer(klass) && is_readable(klass, sizeof(Il2CppClass)) && klass->name && is_valid_pointer(klass->name)) {
            std::string name = safe_cstr(klass->name, "UnknownType");
            std::string ns = safe_cstr(klass->namespaze);
            if (!ns.empty()) name = ns + "." + name;
            return name;
        }
        return "object";
    }

    uint32_t method_generic_arity(const MethodInfo* method) {
        uint32_t max_index = 0;
        bool found = false;
        auto check = [&](const Il2CppType* type, auto&& self, int depth) -> void {
            if (!type || !is_valid_pointer(type) || depth > 16) return;
            if (type->type == IL2CPP_TYPE_MVAR) {
                max_index = std::max(max_index, generic_variable_index(type));
                found = true;
            } else if (type->type == IL2CPP_TYPE_SZARRAY || type->type == IL2CPP_TYPE_PTR || type->type == IL2CPP_TYPE_BYREF) {
                self(type->data.type, self, depth + 1);
            } else if (type->type == IL2CPP_TYPE_ARRAY && type->data.array && is_valid_pointer(type->data.array)) {
                self(type->data.array->etype, self, depth + 1);
            } else if (type->type == IL2CPP_TYPE_GENERICINST && type->data.generic_class && is_valid_pointer(type->data.generic_class)) {
                const auto* inst = generic_class_inst(type->data.generic_class);
                if (inst && is_valid_pointer(inst) && inst->type_argc <= 128 && inst->type_argv)
                    for (uint32_t i = 0; i < inst->type_argc; ++i) self(inst->type_argv[i], self, depth + 1);
            }
        };
        if (!method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo))) return 0;
        check(method->return_type, check, 0);
        for (uint32_t i = 0; i < method->parameters_count; ++i) check(safe_parameter_type(method, i), check, 0);
        return found ? max_index + 1 : (method->is_generic ? 1u : 0u);
    }

    uint32_t class_generic_arity(Il2CppClass* klass) {
        uint32_t max_index = 0;
        bool found = false;
        auto check = [&](const Il2CppType* type, auto&& self, int depth) -> void {
            if (!type || !is_valid_pointer(type) || depth > 16) return;
            if (type->type == IL2CPP_TYPE_VAR) {
                max_index = std::max(max_index, generic_variable_index(type));
                found = true;
            } else if (type->type == IL2CPP_TYPE_SZARRAY || type->type == IL2CPP_TYPE_PTR || type->type == IL2CPP_TYPE_BYREF) {
                self(type->data.type, self, depth + 1);
            } else if (type->type == IL2CPP_TYPE_ARRAY && type->data.array && is_valid_pointer(type->data.array)) {
                self(type->data.array->etype, self, depth + 1);
            }
        };
        if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass))) return 0;
        for (uint16_t i = 0; i < klass->field_count && klass->fields && is_valid_pointer(klass->fields); ++i) {
            if (is_readable(&klass->fields[i], sizeof(FieldInfo))) check(klass->fields[i].type, check, 0);
        }
        for (uint16_t i = 0; i < klass->method_count && klass->methods && is_valid_pointer(klass->methods); ++i) {
            if (!is_readable(&klass->methods[i], sizeof(MethodInfo*))) continue;
            const MethodInfo* method = klass->methods[i];
            if (!method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo))) continue;
            check(method->return_type, check, 0);
            for (uint32_t p = 0; p < method->parameters_count; ++p) check(safe_parameter_type(method, p), check, 0);
        }
        if (found) return max_index + 1;
        std::string class_name = safe_cstr(klass->name);
        size_t tick = class_name.rfind('`');
        if (tick != std::string::npos && tick + 1 < class_name.size()) {
            char* end = nullptr;
            unsigned long count = std::strtoul(class_name.c_str() + tick + 1, &end, 10);
            if (end && *end == 0 && count <= 64) return static_cast<uint32_t>(count);
        }
        return 0;
    }

    std::vector<uint8_t> method_signature(const MethodInfo* method) {
        std::vector<uint8_t> sig;
        if (!method || !is_valid_pointer(method)) {
            sig = {0x00, 0x00, 0x01};
            return sig;
        }
        uint32_t generic_count = method_generic_arity(method);
        sig.push_back(static_cast<uint8_t>(((method->flags & 0x10) ? 0x00 : 0x20) | (generic_count ? 0x10 : 0x00)));
        if (generic_count) compressed_uint(generic_count, sig);
        compressed_uint(method->parameters_count, sig);
        encode_type(method->return_type, sig);
        for (uint32_t i = 0; i < method->parameters_count; ++i) encode_type(safe_parameter_type(method, i), sig);
        return sig;
    }

    uint32_t ensure_type_from_class(Il2CppClass* klass) {
        if (!klass || !is_valid_pointer(klass)) return ensure_type_ref(nullptr, "System", "Object");
        return type_def_or_ref(klass);
    }

    void collect_type_rows() {
        if (classes.size() > 150000) throw std::runtime_error("assembly type limit exceeded");
        type_defs.clear();
        dummy_typedef_row module;
        module.flags = 0;
        module.name = strings.add("<Module>");
        module.namespaze = 0;
        module.field_list = 1;
        module.method_list = 1;
        module.rid = 1;
        type_defs.push_back(module);
        uint32_t next_rid = 2;
        for (Il2CppClass* klass : classes) {
            if (klass && is_valid_pointer(klass) && is_readable(klass, sizeof(Il2CppClass)) && !safe_cstr(klass->name).empty()) class_rids.emplace(klass, next_rid++);
        }
        for (Il2CppClass* klass : classes) {
            if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass)) || safe_cstr(klass->name).empty()) continue;
            uint32_t rid = class_rids[klass];
            dummy_typedef_row row;
            row.source = klass;
            row.flags = klass->flags;
            if ((row.flags & 0x7u) == 0) row.flags |= 0x1u;
            row.name = strings.add(safe_cstr(klass->name, "UnknownType"));
            row.namespaze = klass->declaringType ? 0 : strings.add(safe_cstr(klass->namespaze));
            row.extends = klass->parent && is_valid_pointer(klass->parent) ? ensure_type_from_class(klass->parent) : 0;
            row.field_list = 1;
            row.method_list = 1;
            row.rid = rid;
            type_defs.push_back(row);
        }
    }

    void collect_members() {
        static auto field_flags_fn = reinterpret_cast<uint32_t(*)(FieldInfo*)>(dlsym(RTLD_DEFAULT, "il2cpp_field_get_flags"));
        fields.clear();
        methods.clear();
        params.clear();
        properties.clear();
        events.clear();
        interface_impls.clear();
        nested_classes.clear();
        event_maps.clear();
        property_maps.clear();
        method_semantics.clear();
        constants.clear();
        generic_params.clear();
        field_rids.clear();
        method_rids.clear();
        for (Il2CppClass* klass : classes) {
            if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass))) continue;
            uint32_t type_rid = class_rids[klass];
            if (type_rid < type_defs.size()) {
                type_defs[type_rid - 1].field_list = static_cast<uint32_t>(fields.size() + 1);
                type_defs[type_rid - 1].method_list = static_cast<uint32_t>(methods.size() + 1);
            }
            for (uint16_t i = 0; i < klass->field_count && klass->fields && is_valid_pointer(klass->fields); ++i) {
                FieldInfo* source = &klass->fields[i];
                if (!source || !is_valid_pointer(source) || !is_readable(source, sizeof(FieldInfo)) || !source->name || !is_valid_pointer(source->name)) continue;
                dummy_field_row row;
                row.source = source;
                row.rid = static_cast<uint32_t>(fields.size() + 1);
                row.name = strings.add(safe_cstr(source->name, "UnknownMember"));
                std::vector<uint8_t> signature{0x06};
                encode_type(source->type, signature);
                row.signature = blobs.add(signature);
                uint32_t flags = 0x0006;
                if (field_flags_fn) {
                    flags = field_flags_fn(source) & 0xffffu;
                } else {
                    if (source->type && is_valid_pointer(source->type) && (source->type->attrs & 0x10)) flags |= 0x10;
                    if (source->offset < 0) flags |= 0x10;
                }
                if ((flags & 0x7u) == 0) flags |= 0x0006;
                row.flags = static_cast<uint16_t>(flags);
                if (fields.size() >= 500000) throw std::runtime_error("assembly field limit exceeded");
                fields.push_back(row);
                field_rids[source] = row.rid;
            }
            for (uint16_t i = 0; i < klass->method_count && klass->methods && is_valid_pointer(klass->methods); ++i) {
                if (!is_readable(&klass->methods[i], sizeof(MethodInfo*))) continue;
                const MethodInfo* source = klass->methods[i];
                if (!source || !is_valid_pointer(source) || !is_readable(source, sizeof(MethodInfo)) || !source->name || !is_valid_pointer(source->name)) continue;
                dummy_method_row row;
                row.source = source;
                row.owner = klass;
                row.rid = static_cast<uint32_t>(methods.size() + 1);
                row.name = strings.add(safe_cstr(source->name, "UnknownMember"));
                row.flags = source->flags;
                row.impl_flags = source->iflags;
                row.param_list = static_cast<uint32_t>(params.size() + 1);
                row.signature = blobs.add(method_signature(source));
                bool no_body = (row.flags & 0x0400u) != 0 || (row.flags & 0x2000u) != 0 || (row.impl_flags & 0x0003u) == 0x0003u || (row.impl_flags & 0x1000u) != 0;
                if (!no_body) method_bodies.push_back({0x0a, 0x14, 0x7a});
                else method_bodies.push_back({});
                if (methods.size() >= 500000) throw std::runtime_error("assembly method limit exceeded");
                methods.push_back(row);
                method_rids[source] = row.rid;
                for (uint32_t p = 0; p < source->parameters_count; ++p) {
                    dummy_param_row param;
                    param.sequence = static_cast<uint16_t>(p + 1);
                    std::string pname = "arg" + std::to_string(p);
                    if (BNM::Internal::il2cppMethods.il2cpp_method_get_param_name) {
                        const char* current = BNM::Internal::il2cppMethods.il2cpp_method_get_param_name(source, p);
                        std::string resolved_name = safe_cstr(current);
                        if (!resolved_name.empty()) pname = std::move(resolved_name);
                    }
                    param.name = strings.add(pname);
                    if (params.size() >= 2000000) throw std::runtime_error("assembly parameter limit exceeded");
                    params.push_back(param);
                }
            }
            uint32_t property_start = static_cast<uint32_t>(properties.size() + 1);
            const PropertyInfo* property_array = reinterpret_cast<const PropertyInfo*>(klass->properties);
            for (uint16_t i = 0; i < klass->property_count && property_array && is_valid_pointer(property_array); ++i) {
                const PropertyInfo* source = &property_array[i];
                if (!source || !is_valid_pointer(source) || !is_readable(source, sizeof(PropertyInfo)) || !source->name || !is_valid_pointer(source->name)) continue;
                dummy_property_row row;
                row.source = source;
                row.flags = static_cast<uint16_t>(source->attrs & 0xffffu);
                row.rid = static_cast<uint32_t>(properties.size() + 1);
                row.name = strings.add(safe_cstr(source->name, "UnknownMember"));
                const MethodInfo* getter = source->get && is_valid_pointer(source->get) && is_readable(source->get, sizeof(MethodInfo)) ? source->get : nullptr;
                const MethodInfo* setter = source->set && is_valid_pointer(source->set) && is_readable(source->set, sizeof(MethodInfo)) ? source->set : nullptr;
                bool has_this = (getter && !(getter->flags & 0x10u)) || (setter && !(setter->flags & 0x10u));
                std::vector<uint8_t> signature{static_cast<uint8_t>(has_this ? 0x28 : 0x08)};
                uint32_t index_count = getter ? getter->parameters_count : (setter && setter->parameters_count ? setter->parameters_count - 1 : 0);
                compressed_uint(index_count, signature);
                const Il2CppType* property_type = getter ? getter->return_type : (setter && setter->parameters_count ? safe_parameter_type(setter, setter->parameters_count - 1) : nullptr);
                encode_type(property_type, signature);
                if (getter) for (uint32_t p = 0; p < getter->parameters_count; ++p) encode_type(safe_parameter_type(getter, p), signature);
                else if (setter) for (uint32_t p = 0; p + 1 < setter->parameters_count; ++p) encode_type(safe_parameter_type(setter, p), signature);
                row.signature = blobs.add(signature);
                if (properties.size() >= 250000) throw std::runtime_error("assembly property limit exceeded");
                properties.push_back(row);
                if (getter) {
                    auto found = method_rids.find(getter);
                    if (found != method_rids.end()) method_semantics.emplace_back(0x0002, found->second, (row.rid << 1) | 1u);
                }
                if (setter) {
                    auto found = method_rids.find(setter);
                    if (found != method_rids.end()) method_semantics.emplace_back(0x0001, found->second, (row.rid << 1) | 1u);
                }
            }
            if (properties.size() + 1 > property_start) property_maps.emplace_back(type_rid, property_start);
            uint32_t event_start = static_cast<uint32_t>(events.size() + 1);
            const EventInfo* event_array = reinterpret_cast<const EventInfo*>(klass->events);
            for (uint16_t i = 0; i < klass->event_count && event_array && is_valid_pointer(event_array); ++i) {
                const EventInfo* source = &event_array[i];
                if (!source || !is_valid_pointer(source) || !is_readable(source, sizeof(EventInfo)) || !source->name || !is_valid_pointer(source->name)) continue;
                dummy_event_row row;
                row.source = source;
                row.rid = static_cast<uint32_t>(events.size() + 1);
                row.name = strings.add(safe_cstr(source->name, "UnknownMember"));
                row.event_type = type_def_or_ref(source->eventType);
                if (events.size() >= 250000) throw std::runtime_error("assembly event limit exceeded");
                events.push_back(row);
                const MethodInfo* methods_for_event[] = {source->add, source->remove, source->raise};
                const uint16_t semantics[] = {0x0008, 0x0010, 0x0020};
                for (int e = 0; e < 3; ++e) {
                    const MethodInfo* current = methods_for_event[e];
                    if (!current || !is_valid_pointer(current)) continue;
                    auto found = method_rids.find(current);
                    if (found != method_rids.end()) method_semantics.emplace_back(semantics[e], found->second, (row.rid << 1));
                }
            }
            if (events.size() + 1 > event_start) event_maps.emplace_back(type_rid, event_start);
#if UNITY_VER == 606
            if (klass->interfaces_count && klass->interfaces && is_valid_pointer(klass->interfaces)) {
                for (uint16_t i = 0; i < klass->interfaces_count; ++i) {
                    if (!is_readable(&klass->interfaces[i], sizeof(Il2CppRuntimeInterfaceData))) continue;
                    Il2CppClass* interface_class = klass->interfaces[i].interfaceType;
                    if (!interface_class || !is_valid_pointer(interface_class)) continue;
                    interface_impls.emplace_back(type_rid, type_def_or_ref(interface_class));
                }
            }
#else
            if (klass->interfaces_count && klass->implementedInterfaces && is_valid_pointer(klass->implementedInterfaces)) {
                for (uint16_t i = 0; i < klass->interfaces_count; ++i) {
                    if (!is_readable(&klass->implementedInterfaces[i], sizeof(Il2CppClass*))) continue;
                    Il2CppClass* interface_class = klass->implementedInterfaces[i];
                    if (!interface_class || !is_valid_pointer(interface_class)) continue;
                    interface_impls.emplace_back(type_rid, type_def_or_ref(interface_class));
                }
            }
#endif
            const Il2CppClass* const* nested_array = reinterpret_cast<const Il2CppClass* const*>(klass->nestedTypes);
            if (klass->nested_type_count && nested_array && is_valid_pointer(nested_array)) {
                for (uint16_t i = 0; i < klass->nested_type_count; ++i) {
                    if (!is_readable(&nested_array[i], sizeof(Il2CppClass*))) continue;
                    Il2CppClass* nested = const_cast<Il2CppClass*>(nested_array[i]);
                    auto found = class_rids.find(nested);
                    if (found != class_rids.end()) nested_classes.emplace_back(found->second, type_rid);
                }
            }
            uint32_t generic_count = class_generic_arity(klass);
            for (uint32_t i = 0; i < generic_count && i < 64; ++i)
                generic_params.emplace_back(static_cast<uint16_t>(i), type_rid << 1, strings.add("T" + std::to_string(i)));
        }
        for (const auto& method : methods) {
            if (!method.source) continue;
            uint32_t generic_count = method_generic_arity(method.source);
            for (uint32_t i = 0; i < generic_count && i < 64; ++i)
                generic_params.emplace_back(static_cast<uint16_t>(i), (method.rid << 1) | 1u, strings.add("M" + std::to_string(i)));
        }
        std::stable_sort(interface_impls.begin(), interface_impls.end());
        std::stable_sort(nested_classes.begin(), nested_classes.end());
        std::stable_sort(event_maps.begin(), event_maps.end());
        std::stable_sort(property_maps.begin(), property_maps.end());
        std::stable_sort(method_semantics.begin(), method_semantics.end(), [](const auto& a, const auto& b) { return std::get<2>(a) < std::get<2>(b); });
        std::stable_sort(generic_params.begin(), generic_params.end(), [](const auto& a, const auto& b) {
            if (std::get<1>(a) != std::get<1>(b)) return std::get<1>(a) < std::get<1>(b);
            return std::get<0>(a) < std::get<0>(b);
        });
    }

    static uint32_t row_count(const std::vector<dummy_typedef_row>& v) { return static_cast<uint32_t>(v.size()); }
    static uint32_t row_count(const std::vector<dummy_typeref_row>& v) { return static_cast<uint32_t>(v.size()); }

    void build_method_bodies(std::vector<uint8_t>& section, uint32_t section_rva) {
        method_body_offsets.assign(methods.size() + 1, 0);
        for (size_t i = 0; i < methods.size(); ++i) {
            if (method_bodies[i].empty()) continue;
            dummy_align(section, 4);
            method_body_offsets[i + 1] = section_rva + static_cast<uint32_t>(section.size());
            section.insert(section.end(), method_bodies[i].begin(), method_bodies[i].end());
        }
        dummy_align(section, 4);
    }

    std::vector<uint8_t> build_tables_stream() {
        enum : uint8_t { t_module = 0, t_typeref = 1, t_typedef = 2, t_field = 4, t_method = 6, t_param = 8, t_interface = 9, t_memberref = 10, t_constant = 11, t_customattribute = 12, t_classlayout = 15, t_fieldlayout = 16, t_eventmap = 18, t_event = 20, t_propertymap = 21, t_property = 23, t_semantics = 24, t_assembly = 32, t_assemblyref = 35, t_nested = 41, t_genericparam = 42 };
        uint32_t counts[45]{};
        counts[t_module] = 1;
        counts[t_typeref] = static_cast<uint32_t>(type_refs.size());
        counts[t_typedef] = static_cast<uint32_t>(type_defs.size());
        counts[t_field] = static_cast<uint32_t>(fields.size());
        counts[t_method] = static_cast<uint32_t>(methods.size());
        counts[t_param] = static_cast<uint32_t>(params.size());
        counts[t_interface] = static_cast<uint32_t>(interface_impls.size());
        counts[t_memberref] = static_cast<uint32_t>(member_refs.size());
        counts[t_constant] = static_cast<uint32_t>(constants.size());
        counts[t_customattribute] = static_cast<uint32_t>(custom_attributes.size());
        counts[t_classlayout] = 0;
        counts[t_fieldlayout] = 0;
        counts[t_eventmap] = static_cast<uint32_t>(event_maps.size());
        counts[t_event] = static_cast<uint32_t>(events.size());
        counts[t_propertymap] = static_cast<uint32_t>(property_maps.size());
        counts[t_property] = static_cast<uint32_t>(properties.size());
        counts[t_semantics] = static_cast<uint32_t>(method_semantics.size());
        counts[t_assembly] = 1;
        counts[t_assemblyref] = static_cast<uint32_t>(assembly_refs.size());
        counts[t_nested] = static_cast<uint32_t>(nested_classes.size());
        counts[t_genericparam] = static_cast<uint32_t>(generic_params.size());
        uint64_t valid = 0;
        for (uint32_t i = 0; i < 45; ++i) if (counts[i]) valid |= (1ull << i);
        uint64_t sorted = 0;
        const uint8_t sorted_tables[] = {t_interface, t_constant, t_customattribute, t_fieldlayout, t_eventmap, t_propertymap, t_semantics, t_nested, t_genericparam};
        for (uint8_t id : sorted_tables) if (counts[id]) sorted |= (1ull << id);
        uint8_t heap_sizes = 0;
        if (strings.bytes.size() >= 65536) heap_sizes |= 0x01;
        if (guid_heap.size() / 16 >= 65536) heap_sizes |= 0x02;
        if (blobs.bytes.size() >= 65536) heap_sizes |= 0x04;
        auto table_width = [&](uint8_t id) -> size_t { return counts[id] < 65536 ? 2 : 4; };
        auto str_width = [&]() -> size_t { return (heap_sizes & 1) ? 4 : 2; };
        auto guid_width = [&]() -> size_t { return (heap_sizes & 2) ? 4 : 2; };
        auto blob_width = [&]() -> size_t { return (heap_sizes & 4) ? 4 : 2; };
        auto coded_width = [&](std::initializer_list<uint8_t> tables, uint8_t tag_bits) -> size_t {
            uint32_t max_rows = 0;
            for (uint8_t id : tables) max_rows = std::max(max_rows, counts[id]);
            return max_rows < (1u << (16 - tag_bits)) ? 2 : 4;
        };
        const size_t w_type_def_or_ref = coded_width({t_typedef, t_typeref, 27}, 2);
        const size_t w_resolution_scope = coded_width({0, 26, t_assemblyref, t_typeref}, 2);
        const size_t w_has_constant = coded_width({t_field, t_param, t_property}, 2);
        const size_t w_has_semantics = coded_width({t_event, t_property}, 1);
        const size_t w_method_def_or_ref = coded_width({t_method, t_memberref}, 1);
        const size_t w_type_or_method_def = coded_width({t_typedef, t_method}, 1);
        const size_t w_memberref_parent = coded_width({t_typedef, t_typeref, 26, t_method, 27}, 3);
        const size_t w_has_custom_attribute = coded_width({t_method, t_field, t_typeref, t_typedef, t_param, t_interface, t_memberref, t_module, 14, t_property, t_event, 17, 26, 27, t_assembly, t_assemblyref, 38, 39, 40, t_genericparam, 44, 43}, 5);
        const size_t w_custom_attribute_type = coded_width({t_method, t_memberref}, 3);
        std::vector<uint8_t> out;
        dummy_put_u32(out, 0);
        dummy_put_u8(out, 2);
        dummy_put_u8(out, 0);
        dummy_put_u8(out, heap_sizes);
        dummy_put_u8(out, 1);
        dummy_put_u64(out, valid);
        dummy_put_u64(out, sorted);
        for (uint32_t i = 0; i < 45; ++i) if (counts[i]) dummy_put_u32(out, counts[i]);
        auto put_index = [&](uint32_t value, size_t width) { if (width == 2) dummy_put_u16(out, static_cast<uint16_t>(value)); else dummy_put_u32(out, value); };
        auto put_string = [&](uint32_t value) { put_index(value, str_width()); };
        auto put_blob = [&](uint32_t value) { put_index(value, blob_width()); };
        auto put_guid = [&](uint32_t value) { put_index(value, guid_width()); };
        for (uint32_t i = 0; i < counts[t_module]; ++i) {
            dummy_put_u16(out, 0);
            put_string(module_name);
            put_guid(mvid_index);
            put_guid(0);
            put_guid(0);
        }
        for (const auto& row : type_refs) {
            put_index(row.scope, w_resolution_scope);
            put_string(row.name);
            put_string(row.namespaze);
        }
        for (const auto& row : type_defs) {
            dummy_put_u32(out, row.flags);
            put_string(row.name);
            put_string(row.namespaze);
            put_index(row.extends, w_type_def_or_ref);
            put_index(row.field_list, table_width(t_field));
            put_index(row.method_list, table_width(t_method));
        }
        for (const auto& row : fields) {
            dummy_put_u16(out, row.flags);
            put_string(row.name);
            put_blob(row.signature);
        }
        for (const auto& row : methods) {
            dummy_put_u32(out, row.rva);
            dummy_put_u16(out, row.impl_flags);
            dummy_put_u16(out, row.flags);
            put_string(row.name);
            put_blob(row.signature);
            put_index(row.param_list, table_width(t_param));
        }
        for (const auto& row : params) {
            dummy_put_u16(out, row.flags);
            dummy_put_u16(out, row.sequence);
            put_string(row.name);
        }
        for (const auto& row : interface_impls) {
            put_index(row.first, table_width(t_typedef));
            put_index(row.second, w_type_def_or_ref);
        }
        for (const auto& row : member_refs) {
            put_index(row.parent, w_memberref_parent);
            put_string(row.name);
            put_blob(row.signature);
        }
        for (const auto& row : constants) {
            dummy_put_u8(out, static_cast<uint8_t>(std::get<0>(row)));
            dummy_put_u8(out, 0);
            put_index(std::get<1>(row), w_has_constant);
            put_blob(std::get<2>(row));
        }
        for (const auto& row : custom_attributes) {
            put_index(row.parent, w_has_custom_attribute);
            put_index(row.type, w_custom_attribute_type);
            put_blob(row.value);
        }
        for (const auto& row : event_maps) {
            put_index(row.first, table_width(t_typedef));
            put_index(row.second, table_width(t_event));
        }
        for (const auto& row : events) {
            dummy_put_u16(out, row.flags);
            put_string(row.name);
            put_index(row.event_type, w_type_def_or_ref);
        }
        for (const auto& row : property_maps) {
            put_index(row.first, table_width(t_typedef));
            put_index(row.second, table_width(t_property));
        }
        for (const auto& row : properties) {
            dummy_put_u16(out, row.flags);
            put_string(row.name);
            put_blob(row.signature);
        }
        for (const auto& row : method_semantics) {
            dummy_put_u16(out, std::get<0>(row));
            put_index(std::get<1>(row), w_method_def_or_ref);
            put_index(std::get<2>(row), w_has_semantics);
        }
        dummy_put_u32(out, 0x00008004u);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u32(out, 0);
        put_blob(0);
        put_string(assembly_name);
        put_string(0);
        for (const auto& row : assembly_refs) {
            dummy_put_u16(out, row.major);
            dummy_put_u16(out, row.minor);
            dummy_put_u16(out, row.build);
            dummy_put_u16(out, row.revision);
            dummy_put_u32(out, row.flags);
            put_blob(row.public_key);
            put_string(row.name);
            put_string(row.culture);
            put_blob(row.hash);
        }
        for (const auto& row : nested_classes) {
            put_index(row.first, table_width(t_typedef));
            put_index(row.second, table_width(t_typedef));
        }
        for (const auto& row : generic_params) {
            dummy_put_u16(out, std::get<0>(row));
            dummy_put_u16(out, 0);
            put_index(std::get<1>(row), w_type_or_method_def);
            put_string(std::get<2>(row));
        }
        return out;
    }

    std::vector<uint8_t> build_metadata(uint32_t method_rva_base) {
        for (size_t i = 0; i < methods.size(); ++i) {
            methods[i].rva = method_body_offsets.size() > i + 1 ? method_body_offsets[i + 1] : 0;
        }
        std::vector<uint8_t> tables = build_tables_stream();
        std::vector<uint8_t> version{'v','4','.','0','.','3','0','3','1','9',0};
        while (version.size() % 4) version.push_back(0);
        struct stream_data { std::string name; std::vector<uint8_t>* data; uint32_t offset = 0; };
        std::vector<uint8_t> strings_copy = strings.bytes;
        std::vector<uint8_t> blobs_copy = blobs.bytes;
        std::vector<uint8_t> guid_copy = guid_heap;
        stream_data streams[] = {{"#~", &tables}, {"#Strings", &strings_copy}, {"#Blob", &blobs_copy}, {"#GUID", &guid_copy}};
        std::vector<uint8_t> metadata;
        dummy_put_u32(metadata, 0x424a5342u);
        dummy_put_u16(metadata, 1);
        dummy_put_u16(metadata, 1);
        dummy_put_u32(metadata, 0);
        dummy_put_u32(metadata, static_cast<uint32_t>(version.size()));
        metadata.insert(metadata.end(), version.begin(), version.end());
        dummy_put_u16(metadata, 0);
        dummy_put_u16(metadata, 4);
        size_t stream_header_start = metadata.size();
        for (auto& stream : streams) {
            dummy_put_u32(metadata, 0);
            dummy_put_u32(metadata, static_cast<uint32_t>(stream.data->size()));
            metadata.insert(metadata.end(), stream.name.begin(), stream.name.end());
            metadata.push_back(0);
            dummy_align(metadata, 4);
        }
        dummy_align(metadata, 4);
        for (auto& stream : streams) {
            stream.offset = static_cast<uint32_t>(metadata.size());
            metadata.insert(metadata.end(), stream.data->begin(), stream.data->end());
            dummy_align(metadata, 4);
        }
        size_t cursor = stream_header_start;
        for (auto& stream : streams) {
            dummy_patch_u32(metadata, cursor, stream.offset);
            dummy_patch_u32(metadata, cursor + 4, static_cast<uint32_t>(stream.data->size()));
            size_t name_len = stream.name.size() + 1;
            cursor += 8 + ((name_len + 3) & ~3u);
        }
        (void)method_rva_base;
        return metadata;
    }

    std::vector<uint8_t> build_pe() {
        class_rids.clear();
        type_refs.clear();
        member_refs.clear();
        custom_attributes.clear();
        reconstructed_attribute_ctor_rid = 0;
        assembly_refs.clear();
        type_ref_rids.clear();
        assembly_ref_rids.clear();
        fields.clear();
        methods.clear();
        params.clear();
        properties.clear();
        events.clear();
        method_bodies.clear();
        method_body_offsets.clear();
        strings = dummy_string_heap{};
        blobs = dummy_blob_heap{};
        guid_heap.assign(16, 0);
        std::string stable_assembly_name = image_assembly_name(image);
        uint32_t seed = dummy_crc32(reinterpret_cast<const uint8_t*>(stable_assembly_name.data()), stable_assembly_name.size());
        for (size_t i = 0; i < guid_heap.size(); ++i) guid_heap[i] = static_cast<uint8_t>((seed >> ((i % 4) * 8)) ^ (i * 37u));
        assembly_name = strings.add(image_assembly_name(image));
        module_name = strings.add(image_file_name(image));
        ensure_assembly_ref(nullptr);
        collect_type_rows();
        collect_members();
        if (advanced_dump) dummy_apply_advanced_content(*this);
        std::vector<uint8_t> section(72, 0);
        dummy_patch_u32(section, 0, 72);
        dummy_patch_u16(section, 4, 2);
        dummy_patch_u16(section, 6, 5);
        dummy_patch_u32(section, 16, 1);
        build_method_bodies(section, 0x2000);
        uint32_t metadata_rva = 0x2000 + static_cast<uint32_t>(section.size());
        std::vector<uint8_t> metadata = build_metadata(0);
        if (metadata.size() > 48u * 1024u * 1024u || section.size() > 48u * 1024u * 1024u) throw std::runtime_error("assembly output limit exceeded");
        uint32_t metadata_size = static_cast<uint32_t>(metadata.size());
        section.insert(section.end(), metadata.begin(), metadata.end());
        dummy_patch_u32(section, 8, metadata_rva);
        dummy_patch_u32(section, 12, metadata_size);
        uint32_t virtual_size = static_cast<uint32_t>(section.size());
        dummy_align(section, 0x200);
        uint32_t raw_size = static_cast<uint32_t>(section.size());
        std::vector<uint8_t> pe(0x84, 0);
        pe[0] = 'M'; pe[1] = 'Z';
        dummy_patch_u32(pe, 0x3c, 0x80);
        pe[0x80] = 'P'; pe[0x81] = 'E';
        dummy_put_u16(pe, 0x014c);
        dummy_put_u16(pe, 1);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, 0);
        dummy_put_u16(pe, 224);
        dummy_put_u16(pe, 0x2102);
        size_t optional = pe.size();
        dummy_put_u16(pe, 0x010b);
        dummy_put_u8(pe, 8);
        dummy_put_u8(pe, 0);
        dummy_put_u32(pe, raw_size);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, 0x2000);
        dummy_put_u32(pe, 0x2000);
        dummy_put_u32(pe, 0x00400000);
        dummy_put_u32(pe, 0x2000);
        dummy_put_u32(pe, 0x200);
        dummy_put_u16(pe, 4); dummy_put_u16(pe, 0);
        dummy_put_u16(pe, 0); dummy_put_u16(pe, 0);
        dummy_put_u16(pe, 4); dummy_put_u16(pe, 0);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, (0x2000 + virtual_size + 0x1fff) & ~0x1fffu);
        dummy_put_u32(pe, 0x200);
        dummy_put_u32(pe, 0);
        dummy_put_u16(pe, 3);
        dummy_put_u16(pe, 0);
        dummy_put_u32(pe, 0x100000);
        dummy_put_u32(pe, 0x1000);
        dummy_put_u32(pe, 0x100000);
        dummy_put_u32(pe, 0x1000);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, 16);
        for (int i = 0; i < 16; ++i) {
            if (i == 14) {
                dummy_put_u32(pe, 0x2000);
                dummy_put_u32(pe, 72);
            } else {
                dummy_put_u32(pe, 0);
                dummy_put_u32(pe, 0);
            }
        }
        dummy_put_u8(pe, '.'); dummy_put_u8(pe, 't'); dummy_put_u8(pe, 'e'); dummy_put_u8(pe, 'x'); dummy_put_u8(pe, 't');
        dummy_put_u8(pe, 0); dummy_put_u8(pe, 0); dummy_put_u8(pe, 0);
        dummy_put_u32(pe, virtual_size);
        dummy_put_u32(pe, 0x2000);
        dummy_put_u32(pe, raw_size);
        dummy_put_u32(pe, 0x200);
        dummy_put_u32(pe, 0);
        dummy_put_u32(pe, 0);
        dummy_put_u16(pe, 0);
        dummy_put_u16(pe, 0);
        dummy_put_u32(pe, 0x60000020);
        if (pe.size() < 0x200) pe.resize(0x200, 0);
        if (pe.size() > 0x200) pe.resize(0x200);
        pe.insert(pe.end(), section.begin(), section.end());
        (void)optional;
        return pe;
    }

    void initialize(Il2CppImage* target, const std::vector<Il2CppImage*>& all_images) {
        image = target;
        loaded_images = all_images;
        classes.clear();
        if (!target || !is_valid_pointer(target) || !is_readable(target, sizeof(Il2CppImage))) throw std::runtime_error("invalid IL2CPP image");
        auto found = BNM::Image(target).GetClasses(true);
        if (found.size() > 150000) throw std::runtime_error("assembly type limit exceeded");
        classes.reserve(found.size());
        std::unordered_set<Il2CppClass*> seen;
        for (auto& item : found) {
            Il2CppClass* klass = item.IsValid() ? item.GetClass() : nullptr;
            if (klass && is_valid_pointer(klass) && is_readable(klass, sizeof(Il2CppClass)) && klass->name && is_valid_pointer(klass->name) && seen.insert(klass).second)
                classes.push_back(klass);
        }
        std::stable_sort(classes.begin(), classes.end(), [](Il2CppClass* a, Il2CppClass* b) {
            bool a_nested = a && a->declaringType;
            bool b_nested = b && b->declaringType;
            if (a_nested != b_nested) return !a_nested;
            std::string an = a ? dummy_dll_builder::safe_cstr(a->namespaze) : "";
            std::string bn = b ? dummy_dll_builder::safe_cstr(b->namespaze) : "";
            if (an != bn) return an < bn;
            std::string ac = a ? dummy_dll_builder::safe_cstr(a->name) : "";
            std::string bc = b ? dummy_dll_builder::safe_cstr(b->name) : "";
            return ac < bc;
        });
    }
};

static std::string dummy_access_name(uint32_t flags) {
    switch (flags & 0x7u) {
        case 0x1: return "private";
        case 0x2: return "private protected";
        case 0x3: return "internal";
        case 0x4: return "protected";
        case 0x5: return "protected internal";
        case 0x6: return "public";
        default: return "private";
    }
}

static std::string dummy_type_access_name(uint32_t flags) {
    switch (flags & 0x7u) {
        case 0x1: return "public";
        case 0x2: return "public";
        case 0x3: return "private";
        case 0x4: return "protected";
        case 0x5: return "internal";
        case 0x6: return "private protected";
        case 0x7: return "protected internal";
        default: return "internal";
    }
}

#include "arm64_decompiler.hpp"

struct dummy_runtime_snapshot_value {
    uintptr_t instance = 0;
    std::string value;
};

struct dummy_runtime_snapshot_context {
    std::unordered_map<const FieldInfo*, std::vector<dummy_runtime_snapshot_value>> fields;
    std::unordered_map<const FieldInfo*, std::string> static_fields;
    size_t scanned_objects = 0;
    size_t scanned_fields = 0;
};

static uintptr_t dummy_snapshot_object_address(const std::string& raw_value) {
    nlohmann::json parsed = nlohmann::json::parse(raw_value, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_string()) return 0;
    std::string address_text = parsed.get<std::string>();
    if (address_text.size() < 3 || address_text[0] != '0' ||
        (address_text[1] != 'x' && address_text[1] != 'X')) return 0;
    char* address_end = nullptr;
    uintptr_t address = static_cast<uintptr_t>(strtoull(address_text.c_str(), &address_end, 16));
    if (!address_end || address_end == address_text.c_str() + 2) return 0;
    return address;
}

static size_t dummy_field_storage_size(const Il2CppType* type) {
    if (!type || !is_valid_pointer(type) || !is_readable(type, sizeof(Il2CppType))) return sizeof(uintptr_t);
    switch (type->type) {
        case IL2CPP_TYPE_BOOLEAN:
        case IL2CPP_TYPE_I1:
        case IL2CPP_TYPE_U1:
            return 1;
        case IL2CPP_TYPE_CHAR:
        case IL2CPP_TYPE_I2:
        case IL2CPP_TYPE_U2:
            return 2;
        case IL2CPP_TYPE_I4:
        case IL2CPP_TYPE_U4:
        case IL2CPP_TYPE_R4:
            return 4;
        case IL2CPP_TYPE_I8:
        case IL2CPP_TYPE_U8:
        case IL2CPP_TYPE_R8:
            return 8;
        case IL2CPP_TYPE_VALUETYPE:
        case IL2CPP_TYPE_GENERICINST: {
            if (!bnm_type_is_value_type(type)) return sizeof(uintptr_t);
            try {
                Class value_class(type);
                Il2CppClass* value_info = value_class.IsValid() ? value_class.GetClass() : nullptr;
                if (value_info && is_valid_pointer(value_info) && is_readable(value_info, sizeof(Il2CppClass))) {
                    size_t value_size = value_info->actualSize ? value_info->actualSize : value_info->instance_size;
                    if (value_size > 0 && value_size <= 1024) return value_size;
                }
            } catch (...) {
            }
            return sizeof(uintptr_t);
        }
        default:
            return sizeof(uintptr_t);
    }
}

static std::string dummy_cs_string_literal(const std::string& value) {
    std::string out = "\"";
    for (unsigned char ch : value) {
        if (ch == '\\') out += "\\\\";
        else if (ch == '"') out += "\\\"";
        else if (ch == '\n') out += "\\n";
        else if (ch == '\r') out += "\\r";
        else if (ch == '\t') out += "\\t";
        else if (ch < 0x20) {
            char buffer[8];
            snprintf(buffer, sizeof(buffer), "\\u%04x", ch);
            out += buffer;
        } else out += static_cast<char>(ch);
    }
    out += '"';
    return out;
}

static std::string dummy_number_literal(const nlohmann::json& value, const std::string& type_name_value) {
    std::string out = value.dump();
    if (type_name_value == "System.Single" || type_name_value == "Single" || type_name_value == "float") out += "f";
    else if (type_name_value == "System.UInt32" || type_name_value == "UInt32" || type_name_value == "uint") out += "u";
    else if (type_name_value == "System.Int64" || type_name_value == "Int64" || type_name_value == "long") out += "L";
    else if (type_name_value == "System.UInt64" || type_name_value == "UInt64" || type_name_value == "ulong") out += "UL";
    return out;
}

static std::string dummy_snapshot_literal(const std::string& raw_value, const std::string& type_name_value) {
    nlohmann::json value = nlohmann::json::parse(raw_value, nullptr, false);
    if (value.is_discarded()) return dummy_cs_string_literal(raw_value);
    if (value.is_null()) return "null";
    if (value.is_boolean()) return value.get<bool>() ? "true" : "false";
    if (value.is_number()) return dummy_number_literal(value, type_name_value);
    if (value.is_string()) return dummy_cs_string_literal(value.get<std::string>());

    auto array_literal = [&](const std::string& type_name, size_t count) -> std::string {
        if (!value.is_array() || value.size() != count) return {};
        std::string out = "new " + type_name + "(";
        for (size_t i = 0; i < count; ++i) {
            if (i) out += ", ";
            out += dummy_number_literal(value[i], "System.Single");
        }
        out += ")";
        return out;
    };
    if (type_name_value == "UnityEngine.Vector2" || type_name_value == "Vector2") {
        std::string out = array_literal("UnityEngine.Vector2", 2);
        if (!out.empty()) return out;
    }
    if (type_name_value == "UnityEngine.Vector2Int" || type_name_value == "Vector2Int" ||
        type_name_value == "UnityEngine.Vector3Int" || type_name_value == "Vector3Int") {
        size_t count = type_name_value.find("Vector2") != std::string::npos ? 2 : 3;
        if (value.is_array() && value.size() == count) {
            std::string result = std::string("new UnityEngine.") + (count == 2 ? "Vector2Int(" : "Vector3Int(");
            for (size_t i = 0; i < count; ++i) {
                if (i) result += ", ";
                result += value[i].is_number() ? value[i].dump() : "0";
            }
            result += ")";
            return result;
        }
    }
    if (type_name_value == "UnityEngine.Vector3" || type_name_value == "Vector3") {
        std::string out = array_literal("UnityEngine.Vector3", 3);
        if (!out.empty()) return out;
    }
    if (type_name_value == "UnityEngine.Vector4" || type_name_value == "Vector4" ||
        type_name_value == "UnityEngine.Quaternion" || type_name_value == "Quaternion" ||
        type_name_value == "UnityEngine.Color" || type_name_value == "Color") {
        std::string type_name = type_name_value.find("Quaternion") != std::string::npos ? "UnityEngine.Quaternion" :
                                (type_name_value.find("Color") != std::string::npos ? "UnityEngine.Color" : "UnityEngine.Vector4");
        std::string out = array_literal(type_name, 4);
        if (!out.empty()) return out;
    }
    if (value.is_object()) {
        auto component = [&](const char* key) -> std::string {
            auto it = value.find(key);
            return it == value.end() || !it->is_number() ? "0f" : dummy_number_literal(*it, "System.Single");
        };
        if (type_name_value == "UnityEngine.Rect" || type_name_value == "Rect")
            return "new UnityEngine.Rect(" + component("x") + ", " + component("y") + ", " + component("w") + ", " + component("h") + ")";
        if (type_name_value == "UnityEngine.Quaternion" || type_name_value == "Quaternion")
            return "new UnityEngine.Quaternion(" + component("x") + ", " + component("y") + ", " + component("z") + ", " + component("w") + ")";
        if (type_name_value == "UnityEngine.Vector4" || type_name_value == "Vector4")
            return "new UnityEngine.Vector4(" + component("x") + ", " + component("y") + ", " + component("z") + ", " + component("w") + ")";
    }
    return dummy_cs_string_literal(value.dump());
}

static std::string dummy_runtime_snapshot_attribute_source() {
    return "namespace BNMExplorerDump\n{\n"
           "    [global::System.AttributeUsage(global::System.AttributeTargets.Field | global::System.AttributeTargets.Property, AllowMultiple = true)]\n"
           "    internal sealed class runtime_snapshot_attribute : global::System.Attribute\n"
           "    {\n"
           "        public string source { get; }\n"
           "        public string instance { get; }\n"
           "        public string value { get; }\n"
           "        public runtime_snapshot_attribute(string source, string instance, string value)\n"
           "        {\n"
           "            this.source = source;\n"
           "            this.instance = instance;\n"
           "            this.value = value;\n"
           "        }\n"
           "    }\n"
           "}\n\n";
}

static void dummy_collect_runtime_values(const std::unordered_set<const Il2CppImage*>& selected_images,
                                         dummy_runtime_snapshot_context& context) {
    if (selected_images.empty()) return;

    std::vector<Il2CppObject*> objects;
    std::unordered_set<uintptr_t> seen_objects;
    auto add_object = [&](Il2CppObject* object, size_t limit) {
        if (!object || objects.size() >= limit || !is_valid_pointer(object) ||
            !is_readable(object, sizeof(Il2CppObject)) || !is_object_alive(object)) return;
        uintptr_t address = reinterpret_cast<uintptr_t>(object);
        if (seen_objects.insert(address).second) objects.push_back(object);
    };

    const auto root_scan_started = std::chrono::steady_clock::now();
    auto within_root_budget = [&]() {
        return std::chrono::steady_clock::now() - root_scan_started < std::chrono::milliseconds(80);
    };

    size_t static_field_reads = 0;
    size_t static_field_limit = 2500;
    size_t static_roots_added = 0;
    size_t static_object_limit = 500;
    auto is_static_root_name = [](const std::string& raw_name) {
        std::string name = raw_name;
        for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return name == "instance" || name == "_instance" || name == "singleton" ||
               name == "player" || name == "_player" || name == "localplayer" ||
               name == "local_player" || name == "current" || name == "currentplayer" ||
               name.find("instance") != std::string::npos || name.find("player") != std::string::npos;
    };

    for (const Il2CppImage* selected_image : selected_images) {
        if (!within_root_budget() || static_field_reads >= static_field_limit) break;
        if (!selected_image || !is_valid_pointer(selected_image) || !is_readable(selected_image, sizeof(Il2CppImage))) continue;
        try {
            BNM::Image source(const_cast<Il2CppImage*>(selected_image));
            auto all_classes = source.GetClasses(true);
            for (auto& class_ref : all_classes) {
                if (!within_root_budget() || static_field_reads >= static_field_limit) break;
                Il2CppClass* owner = class_ref.IsValid() ? class_ref.GetClass() : nullptr;
                if (!owner || !is_valid_pointer(owner) || !is_readable(owner, sizeof(Il2CppClass)) ||
                    !owner->static_fields || !is_valid_pointer(owner->static_fields) || !is_readable(owner->static_fields, 1)) continue;
                try {
                    Class owner_class(owner);
                    for (auto& field_ref : owner_class.GetFields(false)) {
                        if (!within_root_budget() || static_field_reads >= static_field_limit) break;
                        FieldInfo* field = field_ref.GetInfo();
                        if (!field || !is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo)) ||
                            !field->name || !is_valid_pointer(field->name) || !field->type || !is_valid_pointer(field->type) ||
                            !is_readable(field->type, sizeof(Il2CppType)) || (field->type->attrs & 0x10u) == 0 || field->offset < 0) continue;

                        std::string field_name = dummy_dll_builder::safe_cstr(field->name);
                        std::string field_type = type_name(field->type);
                        if (field_name.empty() || field_type.empty() || field_type == "?") continue;
                        size_t static_offset = static_cast<size_t>(field->offset);
                        size_t field_size = dummy_field_storage_size(field->type);
                        if (!field_size || static_offset > owner->static_fields_size ||
                            field_size > owner->static_fields_size - static_offset ||
                            !is_readable(reinterpret_cast<const uint8_t*>(owner->static_fields) + static_offset, field_size)) continue;

                        bool value_ok = false;
                        std::string raw_value = read_field(field_type, owner_class, nullptr, field_name, nullptr, true, value_ok, field->type);
                        ++static_field_reads;
                        if (!value_ok || raw_value.empty()) continue;
                        context.static_fields[field] = raw_value;

                        bool is_reference_field = field->type->type == IL2CPP_TYPE_CLASS || field->type->type == IL2CPP_TYPE_OBJECT ||
                                                  (field->type->type == IL2CPP_TYPE_GENERICINST && !bnm_type_is_value_type(field->type));
                        if (!is_reference_field || !is_static_root_name(field_name) || static_roots_added >= static_object_limit) continue;
                        uintptr_t address = dummy_snapshot_object_address(raw_value);
                        if (!address) continue;
                        Il2CppObject* target = reinterpret_cast<Il2CppObject*>(address);
                        if (!target || !is_valid_pointer(target) || !is_readable(target, sizeof(Il2CppObject)) || !is_object_alive(target)) continue;
                        if (!target->klass || !is_valid_pointer(target->klass) || !is_readable(target->klass, sizeof(Il2CppClass)) ||
                            !selected_images.count(target->klass->image)) continue;
                        size_t old_size = objects.size();
                        add_object(target, 5000);
                        if (objects.size() > old_size) ++static_roots_added;
                    }
                } catch (...) {
                }
            }
        } catch (...) {
        }
    }

    std::vector<Il2CppObject*> indexed_components;
    std::vector<std::shared_ptr<const component_index_entry>> component_roots;
    try {
        std::lock_guard<std::mutex> lock(g_component_index_mutex);
        double cache_age = now_seconds() - g_component_index_updated;
        if (g_component_index_updated > 0.0 && cache_age >= 0.0 && cache_age < 8.0) {
            indexed_components.reserve(std::min<size_t>(2000, g_component_index.size() * 4));
            component_roots.reserve(g_component_index.size());
            auto& il2cpp_methods = BNM::Internal::il2cppMethods;
            for (const auto& entry : g_component_index) {
                if (!entry.second || !il2cpp_methods.il2cpp_gchandle_get_target) continue;
                component_roots.push_back(entry.second);
                for (Il2CppGCHandle handle : entry.second->component_handles) {
                    if (indexed_components.size() >= 2000) break;
                    Il2CppObject* component = il2cpp_methods.il2cpp_gchandle_get_target(handle);
                    if (component && is_valid_pointer(component) && is_object_alive(component)) indexed_components.push_back(component);
                }
                if (indexed_components.size() >= 2000) break;
            }
        }
    } catch (...) {
        indexed_components.clear();
        component_roots.clear();
    }

    const auto object_scan_started = std::chrono::steady_clock::now();
    auto within_object_budget = [&]() {
        return std::chrono::steady_clock::now() - object_scan_started < std::chrono::milliseconds(100);
    };
    for (Il2CppObject* component : indexed_components) {
        if (!within_object_budget()) break;
        add_object(component, 5000);
    }

    size_t total_reads = 0;
    size_t graph_objects_added = 0;
    for (size_t object_index = 0; object_index < objects.size() && object_index < 5000; ++object_index) {
        if (!within_object_budget() || context.scanned_objects >= 5000 || total_reads >= 10000) break;
        Il2CppObject* object = objects[object_index];
        if (!object || !is_valid_pointer(object) || !is_readable(object, sizeof(Il2CppObject)) || !is_object_alive(object)) continue;
        Il2CppClass* object_klass = object->klass;
        if (!object_klass || !is_valid_pointer(object_klass) || !is_readable(object_klass, sizeof(Il2CppClass)) ||
            !selected_images.count(object_klass->image)) continue;
        ++context.scanned_objects;

        std::unordered_set<Il2CppClass*> seen_classes;
        for (Il2CppClass* current = object_klass; current && is_valid_pointer(current) &&
             is_readable(current, sizeof(Il2CppClass)) && seen_classes.insert(current).second && seen_classes.size() <= 48; ) {
            const std::string current_name = dummy_dll_builder::safe_cstr(current->name);
            const std::string current_namespace = dummy_dll_builder::safe_cstr(current->namespaze);
            if (current_namespace == "UnityEngine" &&
                (current_name == "Component" || current_name == "MonoBehaviour" || current_name == "Behaviour" || current_name == "Object")) break;

            try {
                Class owner_class(current);
                for (auto& field_ref : owner_class.GetFields(false)) {
                    if (!within_object_budget() || total_reads >= 10000) break;
                    FieldInfo* field = field_ref.GetInfo();
                    if (!field || !is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo)) ||
                        !field->name || !is_valid_pointer(field->name) || !field->type || !is_valid_pointer(field->type) ||
                        !is_readable(field->type, sizeof(Il2CppType))) continue;
                    if (field->type->attrs & 0x10u) continue;
                    if (field->offset < static_cast<int32_t>(sizeof(Il2CppObject))) continue;
                    uintptr_t object_address = reinterpret_cast<uintptr_t>(object);
                    uintptr_t field_offset = static_cast<uintptr_t>(field->offset);
                    if (object_address > UINTPTR_MAX - field_offset) continue;
                    size_t readable_field_size = std::min<size_t>(dummy_field_storage_size(field->type), 256);
                    if (!readable_field_size ||
                        !is_readable(reinterpret_cast<const void*>(object_address + field_offset), readable_field_size)) continue;
                    auto found = context.fields.find(field);
                    if (found != context.fields.end() && found->second.size() >= 3) continue;

                    bool value_ok = false;
                    std::string field_name = dummy_dll_builder::safe_cstr(field->name);
                    std::string field_type = type_name(field->type);
                    if (field_name.empty() || field_type.empty()) continue;
                    std::string value = read_field(field_type, owner_class, object, field_name, nullptr, false, value_ok, field->type);
                    ++total_reads;
                    ++context.scanned_fields;
                    if (!value_ok || value.empty()) continue;
                    auto& values = context.fields[field];
                    if (values.size() < 3) values.push_back({reinterpret_cast<uintptr_t>(object), value});

                    bool reference_field = field->type->type == IL2CPP_TYPE_CLASS || field->type->type == IL2CPP_TYPE_OBJECT ||
                                           (field->type->type == IL2CPP_TYPE_GENERICINST && !bnm_type_is_value_type(field->type));
                    if (reference_field && graph_objects_added < 1000 && objects.size() < 5000) {
                        uintptr_t reference_address = dummy_snapshot_object_address(value);
                        Il2CppObject* referenced_object = reinterpret_cast<Il2CppObject*>(reference_address);
                        if (referenced_object && is_valid_pointer(referenced_object) &&
                            is_readable(referenced_object, sizeof(Il2CppObject)) && is_object_alive(referenced_object) &&
                            referenced_object->klass && is_valid_pointer(referenced_object->klass) &&
                            is_readable(referenced_object->klass, sizeof(Il2CppClass)) &&
                            selected_images.count(referenced_object->klass->image)) {
                            size_t old_size = objects.size();
                            add_object(referenced_object, 5000);
                            if (objects.size() > old_size) ++graph_objects_added;
                        }
                    }
                }
            } catch (...) {
            }
            current = current->parent;
        }
    }
}

static FieldInfo* dummy_find_accessor_field(Il2CppClass* klass, const std::string& property_name, bool want_static) {
    if (!klass || !is_valid_pointer(klass)) return nullptr;
    std::string lower_first = property_name;
    if (!lower_first.empty()) lower_first[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(lower_first[0])));
    std::vector<std::string> candidates = {
        property_name,
        lower_first,
        "_" + lower_first,
        "m_" + property_name,
        "<" + property_name + ">k__BackingField",
        "<" + lower_first + ">k__BackingField"
    };
    std::unordered_set<Il2CppClass*> seen;
    for (Il2CppClass* current = klass; current && is_valid_pointer(current) &&
         is_readable(current, sizeof(Il2CppClass)) && seen.insert(current).second && seen.size() <= 48; current = current->parent) {
        try {
            Class owner(current);
            for (auto& field_ref : owner.GetFields(false)) {
                FieldInfo* field = field_ref.GetInfo();
                if (!field || !is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo)) ||
                    !field->name || !is_valid_pointer(field->name) || !field->type || !is_valid_pointer(field->type)) continue;
                bool is_static = (field->type->attrs & 0x10u) != 0;
                if (is_static != want_static) continue;
                std::string field_name = dummy_dll_builder::safe_cstr(field->name);
                if (std::find(candidates.begin(), candidates.end(), field_name) != candidates.end()) return field;
            }
        } catch (...) {
        }
    }
    return nullptr;
}

static FieldInfo* dummy_find_auto_backing_field(Il2CppClass* klass, const std::string& property_name, bool want_static) {
    if (!klass || !is_valid_pointer(klass) || property_name.empty()) return nullptr;
    const std::string expected_name = "<" + property_name + ">k__BackingField";
    std::unordered_set<Il2CppClass*> seen;
    for (Il2CppClass* current = klass; current && is_valid_pointer(current) &&
         is_readable(current, sizeof(Il2CppClass)) && seen.insert(current).second && seen.size() <= 48; current = current->parent) {
        try {
            Class owner(current);
            for (auto& field_ref : owner.GetFields(false)) {
                FieldInfo* field = field_ref.GetInfo();
                if (!field || !is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo)) ||
                    !field->name || !is_valid_pointer(field->name) || !field->type ||
                    !is_valid_pointer(field->type) || !is_readable(field->type, sizeof(Il2CppType))) continue;
                if (dummy_dll_builder::safe_cstr(field->name) != expected_name) continue;
                const bool is_static = (field->type->attrs & 0x10u) != 0 && field->offset != -1;
                if (is_static == want_static) return field;
            }
        } catch (...) {
        }
    }
    return nullptr;
}

static std::vector<uint8_t> dummy_make_tiny_method_body(const std::vector<uint8_t>& il) {
    if (il.empty() || il.size() > 63) return {};
    std::vector<uint8_t> body;
    body.reserve(il.size() + 1);
    body.push_back(static_cast<uint8_t>((il.size() << 2) | 0x02u));
    body.insert(body.end(), il.begin(), il.end());
    return body;
}

static void dummy_apply_advanced_content(dummy_dll_builder& builder) {
    if (!builder.advanced_dump) return;
    const bool has_recovered_methods = !builder.recovered_method_sources.empty();
    const bool has_runtime_fields = !builder.runtime_field_descriptions.empty();
    if (!has_recovered_methods && !has_runtime_fields) return;
    const uint32_t attribute_ctor = builder.ensure_reconstructed_code_attribute_ctor();

    for (const auto& method_row : builder.methods) {
        const MethodInfo* method = method_row.source;
        auto source = method ? builder.recovered_method_sources.find(method) : builder.recovered_method_sources.end();
        if (source != builder.recovered_method_sources.end() && !source->second.empty()) {
            builder.add_reconstructed_code_attribute((method_row.rid << 5) | 0u, attribute_ctor, source->second);
        }
    }

    for (const auto& field_row : builder.fields) {
        const FieldInfo* field = field_row.source;
        auto description = field ? builder.runtime_field_descriptions.find(field) : builder.runtime_field_descriptions.end();
        if (description != builder.runtime_field_descriptions.end() && !description->second.empty()) {
            builder.add_reconstructed_code_attribute((field_row.rid << 5) | 1u, attribute_ctor, description->second);
        }
    }

    for (size_t index = 0; index < builder.methods.size() && index < builder.method_bodies.size(); ++index) {
        const dummy_method_row& row = builder.methods[index];
        const MethodInfo* method = row.source;
        Il2CppClass* owner = row.owner;
        if (!method || !owner || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo)) ||
            !is_valid_pointer(owner) || !is_readable(owner, sizeof(Il2CppClass)) || builder.method_bodies[index].empty()) continue;
        if ((row.flags & 0x0400u) || (row.flags & 0x2000u) || (row.impl_flags & 0x0003u) == 0x0003u ||
            (row.impl_flags & 0x1000u) || method->is_generic || method->is_inflated) continue;

        const std::string name = dummy_dll_builder::safe_cstr(method->name);
        const bool is_static = (row.flags & 0x0010u) != 0;
        FieldInfo* field = nullptr;
        std::vector<uint8_t> il;

        const Il2CppType* return_type = method->return_type;
        const bool valid_return_type = return_type && is_valid_pointer(return_type) && is_readable(return_type, sizeof(Il2CppType));
        if (name.rfind("get_", 0) == 0 && method->parameters_count == 0 && valid_return_type &&
            return_type->type != IL2CPP_TYPE_VOID) {
            field = dummy_find_auto_backing_field(owner, name.substr(4), is_static);
            auto field_rid = field ? builder.field_rids.find(field) : builder.field_rids.end();
            if (field && field_rid != builder.field_rids.end() &&
                builder.type_display(field->type) == builder.type_display(return_type)) {
                if (is_static) {
                    il.push_back(0x7e);
                } else {
                    il.push_back(0x02);
                    il.push_back(0x7b);
                }
                dummy_put_u32(il, 0x04000000u | field_rid->second);
                il.push_back(0x2a);
            }
        } else if (name.rfind("set_", 0) == 0 && method->parameters_count == 1) {
            const Il2CppType* parameter_type = dummy_dll_builder::safe_parameter_type(method, 0);
            field = dummy_find_auto_backing_field(owner, name.substr(4), is_static);
            auto field_rid = field ? builder.field_rids.find(field) : builder.field_rids.end();
            if (field && field_rid != builder.field_rids.end() && parameter_type &&
                builder.type_display(field->type) == builder.type_display(parameter_type) &&
                valid_return_type && return_type->type == IL2CPP_TYPE_VOID) {
                if (is_static) {
                    il.push_back(0x02);
                    il.push_back(0x80);
                } else {
                    il.push_back(0x02);
                    il.push_back(0x03);
                    il.push_back(0x7d);
                }
                dummy_put_u32(il, 0x04000000u | field_rid->second);
                il.push_back(0x2a);
            }
        }

        if (!il.empty()) {
            std::vector<uint8_t> body = dummy_make_tiny_method_body(il);
            if (!body.empty()) builder.method_bodies[index] = std::move(body);
        }
    }

    std::stable_sort(builder.custom_attributes.begin(), builder.custom_attributes.end(),
        [](const dummy_custom_attribute_row& left, const dummy_custom_attribute_row& right) {
            return left.parent < right.parent;
        });
}

static void dummy_prepare_advanced_method_sources(dummy_dll_builder& builder) {
    builder.recovered_method_sources.clear();
    arm64_analysis_context context;
    context.method_limit = 64;
    for (Il2CppClass* klass : builder.classes) {
        if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass)) ||
            !klass->methods || !is_valid_pointer(klass->methods)) continue;
        const std::string ns = dummy_dll_builder::safe_cstr(klass->namespaze);
        const std::string class_name = dummy_dll_builder::safe_cstr(klass->name, "UnknownType");
        const std::string class_prefix = ns.empty() ? class_name : ns + "." + class_name;
        for (uint16_t i = 0; i < klass->method_count; ++i) {
            if (!is_readable(&klass->methods[i], sizeof(MethodInfo*))) break;
            const MethodInfo* method = klass->methods[i];
            if (!method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo)) ||
                !method->methodPointer || !is_valid_pointer(reinterpret_cast<const void*>(method->methodPointer))) continue;
            arm64_method_symbol symbol;
            symbol.qualified_name = class_prefix + "." + dummy_dll_builder::safe_cstr(method->name, "unknown_method");
            symbol.parameter_count = method->parameters_count;
            symbol.is_static = (method->flags & 0x10u) != 0;
            symbol.returns_void = method->return_type && is_valid_pointer(method->return_type) &&
                                  is_readable(method->return_type, sizeof(Il2CppType)) && method->return_type->type == IL2CPP_TYPE_VOID;
            context.method_symbols.emplace(reinterpret_cast<uintptr_t>(method->methodPointer), std::move(symbol));
        }
    }

    size_t total_bytes = 0;
    for (Il2CppClass* klass : builder.classes) {
        if (context.analyzed_methods >= context.method_limit || total_bytes >= 768u * 1024u ||
            !klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass)) ||
            !klass->methods || !is_valid_pointer(klass->methods)) continue;
        for (uint16_t i = 0; i < klass->method_count && context.analyzed_methods < context.method_limit; ++i) {
            if (total_bytes >= 768u * 1024u || !is_readable(&klass->methods[i], sizeof(MethodInfo*))) break;
            const MethodInfo* method = klass->methods[i];
            if (!method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo)) || !method->methodPointer) continue;
            try {
                arm64_method_analysis analysis = arm64_analyze_method(klass, method, context);
                ++context.analyzed_methods;
                if (!analysis.available) continue;
                std::string text = "BNMExplorer partial ARM64 reconstruction. This is not original source code.\n";
                text += "Status: " + analysis.status + "\n";
                text += "Entry: " + arm64_hex(analysis.entry) + "\n\nPseudo C#:\n";
                text += analysis.pseudocode;
                text += "\nARM64 disassembly:\n";
                text += analysis.disassembly;
                if (text.size() > 16000) text.resize(16000);
                total_bytes += text.size();
                builder.recovered_method_sources.emplace(method, std::move(text));
            } catch (...) {
            }
        }
    }
}

static void dummy_prepare_runtime_field_descriptions(dummy_dll_builder& builder,
                                                      const dummy_runtime_snapshot_context& runtime_values) {
    builder.runtime_field_descriptions.clear();
    size_t total_bytes = 0;
    const size_t max_fields = 256;
    for (const auto& entry : runtime_values.static_fields) {
        if (builder.runtime_field_descriptions.size() >= max_fields || total_bytes >= 512u * 1024u) break;
        const FieldInfo* field = entry.first;
        if (!field || !is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo))) continue;
        std::string text = "BNMExplorer runtime snapshot; this is not the declared/default field value.\n";
        text += "Source: static field\nType: " + builder.type_display(field->type) + "\nValue: ";
        text += dummy_snapshot_literal(entry.second, builder.type_display(field->type));
        if (text.size() > 4000) text.resize(4000);
        total_bytes += text.size();
        builder.runtime_field_descriptions.emplace(field, std::move(text));
    }
    for (const auto& entry : runtime_values.fields) {
        if (builder.runtime_field_descriptions.size() >= max_fields || total_bytes >= 512u * 1024u) break;
        const FieldInfo* field = entry.first;
        if (!field || !is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo)) || entry.second.empty()) continue;
        std::string text = "BNMExplorer runtime snapshot; this is not the declared/default field value.\n";
        text += "Source: instance field\nType: " + builder.type_display(field->type) + "\nSamples:\n";
        size_t samples = std::min<size_t>(entry.second.size(), 3);
        for (size_t i = 0; i < samples; ++i) {
            char address[32];
            snprintf(address, sizeof(address), "0x%llX", static_cast<unsigned long long>(entry.second[i].instance));
            text += "  " + std::string(address) + " => " + dummy_snapshot_literal(entry.second[i].value, builder.type_display(field->type)) + "\n";
        }
        if (text.size() > 4000) text.resize(4000);
        total_bytes += text.size();
        builder.runtime_field_descriptions.emplace(field, std::move(text));
    }
}

static bool dummy_emit_advanced_method_body(std::ostringstream& out, Il2CppClass* klass, const MethodInfo* method,
                                            dummy_dll_builder& types, const std::string& indent,
                                            arm64_analysis_context* arm64_context) {
    if (!klass || !method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo))) return false;
    if (arm64_context && arm64_context->analyzed_methods < arm64_context->method_limit && method->methodPointer) {
        arm64_method_analysis analysis = arm64_analyze_method(klass, method, *arm64_context);
        if (analysis.available) {
            char pointer_text[32];
            snprintf(pointer_text, sizeof(pointer_text), "0x%llX", static_cast<unsigned long long>(analysis.entry));
            out << indent << "    [global::BNMExplorerDump.arm64_method_analysis_attribute(\"AArch64\", "
                << dummy_cs_string_literal(analysis.status) << ", " << dummy_cs_string_literal(pointer_text) << ", "
                << analysis.instruction_count << ", " << analysis.basic_block_count << ", "
                << dummy_cs_string_literal(analysis.pseudocode) << ", "
                << dummy_cs_string_literal(analysis.disassembly) << ")]\n";
            ++arm64_context->analyzed_methods;
        }
    }
    const std::string method_name = dummy_dll_builder::safe_cstr(method->name);
    const bool is_static = (method->flags & 0x10u) != 0;
    if (method_name.rfind("get_", 0) == 0 && method->parameters_count == 0) {
        FieldInfo* field = dummy_find_accessor_field(klass, method_name.substr(4), is_static);
        if (field && types.type_display(field->type) == types.type_display(method->return_type)) {
            out << " {\n" << indent << "        return " << (is_static ? dummy_dll_builder::safe_cstr(klass->name) : "this")
                << "." << dummy_dll_builder::safe_cstr(field->name) << ";\n" << indent << "    }\n";
            return true;
        }
    }
    if (method_name.rfind("set_", 0) == 0 && method->parameters_count == 1) {
        FieldInfo* field = dummy_find_accessor_field(klass, method_name.substr(4), is_static);
        const Il2CppType* parameter_type = dummy_dll_builder::safe_parameter_type(method, 0);
        if (field && types.type_display(field->type) == types.type_display(parameter_type)) {
            out << " {\n" << indent << "        " << (is_static ? dummy_dll_builder::safe_cstr(klass->name) : "this")
                << "." << dummy_dll_builder::safe_cstr(field->name) << " = " << get_param_name(method, 0) << ";\n"
                << indent << "    }\n";
            return true;
        }
    }

    if (!method->methodPointer || !is_valid_pointer(reinterpret_cast<const void*>(method->methodPointer))) return false;
    char address[32];
    snprintf(address, sizeof(address), "0x%llX", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(method->methodPointer)));
    const std::string return_type = types.type_display(method->return_type);
    out << " {\n" << indent << "        ";
    if (return_type != "void") out << "return __native_call<" << return_type << ">(" << address;
    else out << "__native_call(" << address;
    if (!is_static) out << ", this";
    for (uint32_t i = 0; i < method->parameters_count && i < 128; ++i)
        out << ", " << get_param_name(method, static_cast<int>(i));
    out << ");\n" << indent << "    }\n";
    return true;
}

static void dummy_dump_class_body(std::ostringstream& out, Il2CppClass* klass, dummy_dll_builder& types, int depth,
                                  std::unordered_set<Il2CppClass*>& visited, bool advanced,
                                  const dummy_runtime_snapshot_context* runtime_values,
                                  arm64_analysis_context* arm64_context, const std::vector<dump_load_segment>& dump_segments) {
    if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass)) || depth > 64 || !visited.insert(klass).second) return;
    std::string class_name = dummy_dll_builder::safe_cstr(klass->name);
    if (class_name.empty()) return;
    std::string indent(static_cast<size_t>(depth) * 4, ' ');
    uint32_t flags = klass->flags;
    out << indent << dummy_type_access_name(flags) << ' ';
    if (flags & 0x80u) out << "abstract ";
    if (flags & 0x100u) out << "sealed ";
    const char* kind = klass->enumtype ? "enum" : ((flags & 0x20u) ? "interface" : (bnm_class_is_value_type(klass) ? "struct" : "class"));
    out << kind << ' ' << class_name;
    uint32_t generic_count = types.class_generic_arity(klass);
    if (generic_count) {
        out << '<';
        for (uint32_t i = 0; i < generic_count && i < 64; ++i) {
            if (i) out << ", ";
            out << 'T' << i;
        }
        out << '>';
    }
    bool first_base = true;
    std::string parent_name = klass->parent && is_valid_pointer(klass->parent) && is_readable(klass->parent, sizeof(Il2CppClass)) ? dummy_dll_builder::safe_cstr(klass->parent->name) : std::string();
    if (!parent_name.empty() && parent_name != "Object" && parent_name != "ValueType" && parent_name != "Enum") {
        out << " : " << types.type_display(dummy_dll_builder::class_byval_type(klass->parent));
        first_base = false;
    }
#if UNITY_VER == 606
    if (klass->interfaces_count && klass->interfaces && is_valid_pointer(klass->interfaces)) {
        for (uint16_t i = 0; i < klass->interfaces_count; ++i) {
            Il2CppClass* interface_class = klass->interfaces[i].interfaceType;
            if (!interface_class || !is_valid_pointer(interface_class) || !interface_class->name || !is_valid_pointer(interface_class->name)) continue;
            out << (first_base ? " : " : ", ") << types.type_display(dummy_dll_builder::class_byval_type(interface_class));
            first_base = false;
        }
    }
#else
    if (klass->interfaces_count && klass->implementedInterfaces && is_valid_pointer(klass->implementedInterfaces)) {
        for (uint16_t i = 0; i < klass->interfaces_count; ++i) {
            Il2CppClass* interface_class = klass->implementedInterfaces[i];
            if (!interface_class || !is_valid_pointer(interface_class) || !interface_class->name || !is_valid_pointer(interface_class->name)) continue;
            out << (first_base ? " : " : ", ") << types.type_display(dummy_dll_builder::class_byval_type(interface_class));
            first_base = false;
        }
    }
#endif
    out << "\n" << indent << "{\n";
    static auto field_flags_fn = reinterpret_cast<uint32_t(*)(FieldInfo*)>(dlsym(RTLD_DEFAULT, "il2cpp_field_get_flags"));
    for (uint16_t i = 0; i < klass->field_count && klass->fields && is_valid_pointer(klass->fields); ++i) {
        FieldInfo* field = &klass->fields[i];
        if (!is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo)) || !field->name || !is_valid_pointer(field->name) ||
            !field->type || !is_valid_pointer(field->type) || !is_readable(field->type, sizeof(Il2CppType))) continue;
        uint32_t field_flags = field_flags_fn ? field_flags_fn(field) : field->type->attrs;
        field_flags |= field->type->attrs & (0x10u | 0x40u);
        bool is_static = (field_flags & 0x10u) != 0;
        std::string field_name = dummy_dll_builder::safe_cstr(field->name, "unknown_field");
        std::string field_type_name = type_name(field->type);
        if (advanced && field_type_name != "?" && runtime_values) {
            if (is_static) {
                auto value = runtime_values->static_fields.find(field);
                if (value != runtime_values->static_fields.end()) {
                    std::string literal = dummy_snapshot_literal(value->second, field_type_name);
                    out << indent << "    [global::BNMExplorerDump.runtime_snapshot_attribute(\"static\", \"0x0\", "
                        << dummy_cs_string_literal(literal) << ")]\n";
                }
            } else {
                auto values = runtime_values->fields.find(field);
                if (values != runtime_values->fields.end()) {
                    for (const auto& value : values->second) {
                        std::string instance_address;
                        char address[32];
                        snprintf(address, sizeof(address), "0x%llX", static_cast<unsigned long long>(value.instance));
                        instance_address = address;
                        std::string literal = dummy_snapshot_literal(value.value, field_type_name);
                        out << indent << "    [global::BNMExplorerDump.runtime_snapshot_attribute(\"instance\", "
                            << dummy_cs_string_literal(instance_address) << ", " << dummy_cs_string_literal(literal) << ")]\n";
                    }
                }
            }
        }
        out << indent << "    " << dummy_access_name(field_flags) << ' ';
        if (is_static) out << "static ";
        if (field_flags & 0x40u) out << "literal ";
        if (field_flags & 0x20u) out << "readonly ";
        out << types.type_display(field->type) << ' ' << field_name << ';';
        dump_write_field_layout(out, field->offset, field_flags);
        out << '\n';
    }
    const PropertyInfo* property_array = reinterpret_cast<const PropertyInfo*>(klass->properties);
    for (uint16_t i = 0; i < klass->property_count && property_array && is_valid_pointer(property_array); ++i) {
        const PropertyInfo* property = &property_array[i];
        if (!is_valid_pointer(property) || !is_readable(property, sizeof(PropertyInfo)) || !property->name || !is_valid_pointer(property->name)) continue;
        const MethodInfo* getter = property->get && is_valid_pointer(property->get) && is_readable(property->get, sizeof(MethodInfo)) ? property->get : nullptr;
        const MethodInfo* setter = property->set && is_valid_pointer(property->set) && is_readable(property->set, sizeof(MethodInfo)) ? property->set : nullptr;
        const Il2CppType* property_type = getter ? getter->return_type : (setter && setter->parameters_count ? dummy_dll_builder::safe_parameter_type(setter, setter->parameters_count - 1) : nullptr);
        std::string property_name = dummy_dll_builder::safe_cstr(property->name, "unknown_property");
        bool property_static = getter ? (getter->flags & 0x10u) != 0 : (setter && (setter->flags & 0x10u) != 0);
        if (advanced && property_type && runtime_values) {
            FieldInfo* backing_field = dummy_find_accessor_field(klass, property_name, property_static);
            if (backing_field && types.type_display(backing_field->type) == types.type_display(property_type)) {
                std::string backing_name = dummy_dll_builder::safe_cstr(backing_field->name);
                std::string backing_type = type_name(backing_field->type);
                if (property_static) {
                    auto value = runtime_values->static_fields.find(backing_field);
                    if (value != runtime_values->static_fields.end() && !backing_name.empty() && !backing_type.empty()) {
                        std::string literal = dummy_snapshot_literal(value->second, backing_type);
                        out << indent << "    [global::BNMExplorerDump.runtime_snapshot_attribute(\"static\", \"0x0\", "
                            << dummy_cs_string_literal(literal) << ")]\n";
                    }
                } else if (!property_static) {
                    auto values = runtime_values->fields.find(backing_field);
                    if (values != runtime_values->fields.end()) {
                        for (const auto& value : values->second) {
                            char address[32];
                            snprintf(address, sizeof(address), "0x%llX", static_cast<unsigned long long>(value.instance));
                            std::string literal = dummy_snapshot_literal(value.value, backing_type);
                            out << indent << "    [global::BNMExplorerDump.runtime_snapshot_attribute(\"instance\", "
                                << dummy_cs_string_literal(address) << ", " << dummy_cs_string_literal(literal) << ")]\n";
                        }
                    }
                }
            }
        }
        out << indent << "    " << types.type_display(property_type) << ' ' << property_name << " {";
        if (getter) out << " get;";
        if (setter) out << " set;";
        out << " }\n";
    }
    const EventInfo* event_array = reinterpret_cast<const EventInfo*>(klass->events);
    for (uint16_t i = 0; i < klass->event_count && event_array && is_valid_pointer(event_array); ++i) {
        const EventInfo* event = &event_array[i];
        if (!is_valid_pointer(event) || !is_readable(event, sizeof(EventInfo)) || !event->name || !is_valid_pointer(event->name)) continue;
        out << indent << "    event " << types.type_display(event->eventType) << ' ' << dummy_dll_builder::safe_cstr(event->name, "unknown_event") << ";\n";
    }
    for (uint16_t i = 0; i < klass->method_count && klass->methods && is_valid_pointer(klass->methods); ++i) {
        if (!is_readable(&klass->methods[i], sizeof(MethodInfo*))) continue;
        const MethodInfo* method = klass->methods[i];
        if (!method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo)) || !method->name || !is_valid_pointer(method->name)) continue;
        uint32_t method_flags = method->flags;
        const auto address = method_flags & 0x400u ? 0 : reinterpret_cast<uintptr_t>(method->methodPointer);
        dump_write_native_location(out, indent + "    ", dump_find_native_location(address, dump_segments));
        out << indent << "    " << dummy_access_name(method_flags) << ' ';
        if (method_flags & 0x10u) out << "static ";
        if (method_flags & 0x400u) out << "abstract ";
        else if (method_flags & 0x40u) out << "virtual ";
        out << types.type_display(method->return_type) << ' ' << dummy_dll_builder::safe_cstr(method->name, "unknown_method");
        uint32_t generic_arity = types.method_generic_arity(method);
        if (generic_arity) {
            out << '<';
            for (uint32_t g = 0; g < generic_arity && g < 64; ++g) {
                if (g) out << ", ";
                out << 'M' << g;
            }
            out << '>';
        }
        out << '(';
        for (uint32_t p = 0; p < method->parameters_count; ++p) {
            if (p) out << ", ";
            out << types.type_display(dummy_dll_builder::safe_parameter_type(method, p)) << ' ' << get_param_name(method, static_cast<int>(p));
        }
        if (advanced && !(method_flags & 0x400u)) {
            out << ")";
            if (!dummy_emit_advanced_method_body(out, klass, method, types, indent, arm64_context)) out << ";\n";
        } else {
            out << ");\n";
        }
    }
    const Il2CppClass* const* nested_array = reinterpret_cast<const Il2CppClass* const*>(klass->nestedTypes);
    if (klass->nested_type_count && nested_array && is_valid_pointer(nested_array)) {
        for (uint16_t i = 0; i < klass->nested_type_count; ++i) {
            if (!is_readable(&nested_array[i], sizeof(Il2CppClass*))) continue;
            Il2CppClass* nested = const_cast<Il2CppClass*>(nested_array[i]);
            if (!nested || !is_valid_pointer(nested)) continue;
            dummy_dump_class_body(out, nested, types, depth + 1, visited, advanced, runtime_values, arm64_context, dump_segments);
        }
    }
    out << indent << "}\n";
}

static std::string dummy_build_dump_cs(Il2CppImage* image, bool advanced, const dummy_runtime_snapshot_context* runtime_values,
                                       std::string* error_out, const std::vector<dump_load_segment>& dump_segments) {
    if (error_out) error_out->clear();
    std::ostringstream out;
    try {
        BNM::Image source(image);
        auto all_classes = source.GetClasses(true);
        dummy_dll_builder types;
        arm64_analysis_context arm64_context;
        arm64_context.method_limit = 32;
        if (advanced) {
            size_t skipped_symbol_classes = 0;
            size_t skipped_symbol_methods = 0;
            for (auto& item : all_classes) {
                try {
                    Il2CppClass* symbol_class = item.IsValid() ? item.GetClass() : nullptr;
                    if (!symbol_class || !is_valid_pointer(symbol_class) || !is_readable(symbol_class, sizeof(Il2CppClass)) ||
                        !symbol_class->name || !is_valid_pointer(symbol_class->name) || !symbol_class->methods ||
                        !is_valid_pointer(symbol_class->methods)) continue;
                    std::string namespace_name = dummy_dll_builder::safe_cstr(symbol_class->namespaze);
                    std::string type_name_value = dummy_dll_builder::safe_cstr(symbol_class->name);
                    if (type_name_value.empty()) continue;
                    std::string type_prefix = namespace_name.empty() ? type_name_value : namespace_name + "." + type_name_value;
                    for (uint16_t method_index = 0; method_index < symbol_class->method_count; ++method_index) {
                        try {
                            if (!is_readable(&symbol_class->methods[method_index], sizeof(MethodInfo*))) break;
                            const MethodInfo* symbol_method = symbol_class->methods[method_index];
                            if (!symbol_method || !is_valid_pointer(symbol_method) || !is_readable(symbol_method, sizeof(MethodInfo)) ||
                                !symbol_method->methodPointer || !is_valid_pointer(reinterpret_cast<const void*>(symbol_method->methodPointer)) ||
                                !symbol_method->name || !is_valid_pointer(symbol_method->name)) continue;
                            uintptr_t method_address = arm64_canonical_address(reinterpret_cast<uintptr_t>(symbol_method->methodPointer));
                            arm64_method_symbol symbol;
                            symbol.qualified_name = type_prefix + "." + dummy_dll_builder::safe_cstr(symbol_method->name);
                            symbol.parameter_count = symbol_method->parameters_count;
                            symbol.is_static = (symbol_method->flags & 0x10u) != 0;
                            symbol.returns_void = type_name(symbol_method->return_type) == "void";
                            arm64_context.method_symbols.emplace(method_address, std::move(symbol));
                        } catch (...) {
                            ++skipped_symbol_methods;
                        }
                    }
                } catch (...) {
                    ++skipped_symbol_classes;
                }
            }
            if (error_out && (skipped_symbol_classes || skipped_symbol_methods)) {
                *error_out = "advanced ARM64 symbol scan skipped " + std::to_string(skipped_symbol_classes) +
                             " class(es) and " + std::to_string(skipped_symbol_methods) + " method(s)";
            }
        }
        std::unordered_set<Il2CppClass*> visited;
        size_t skipped_classes = 0;
        for (auto& item : all_classes) {
            try {
                Il2CppClass* klass = item.IsValid() ? item.GetClass() : nullptr;
                if (!klass || !is_valid_pointer(klass) || !is_readable(klass, sizeof(Il2CppClass)) ||
                    !klass->name || !is_valid_pointer(klass->name) || klass->declaringType) continue;
                std::string ns = dummy_dll_builder::safe_cstr(klass->namespaze);
                std::ostringstream class_output;
                if (!ns.empty()) class_output << "namespace " << ns << "\n{\n";
                dummy_dump_class_body(class_output, klass, types, ns.empty() ? 0 : 1, visited, advanced, runtime_values,
                                      advanced ? &arm64_context : nullptr, dump_segments);
                if (!ns.empty()) class_output << "}\n";
                out << class_output.str();
            } catch (const std::exception& error) {
                ++skipped_classes;
                if (error_out && error_out->size() < 8192) {
                    if (!error_out->empty()) error_out->append("; ");
                    error_out->append("class export skipped: ");
                    error_out->append(error.what() ? error.what() : "unknown error");
                }
            } catch (...) {
                ++skipped_classes;
                if (error_out && error_out->size() < 8192) {
                    if (!error_out->empty()) error_out->append("; ");
                    error_out->append("class export skipped: unknown error");
                }
            }
        }
        if (skipped_classes > 0) {
            if (error_out && error_out->size() < 8192) {
                if (!error_out->empty()) error_out->append("; ");
                error_out->append(std::to_string(skipped_classes));
                error_out->append(" class(es) skipped");
            }
        }
    } catch (const std::exception& error) {
        if (error_out) *error_out = error.what() ? error.what() : "assembly dump failed";
        return {};
    } catch (...) {
        if (error_out) *error_out = "unknown assembly dump failure";
        return {};
    }
    return out.str();
}

static std::string dummy_lower(std::string value) {
    for (char& ch : value) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return value;
}

static bool dummy_is_core_assembly(const std::string& raw_name) {
    std::string name = dummy_lower(raw_name);
    if (name.size() >= 4 && name.substr(name.size() - 4) == ".dll") name.resize(name.size() - 4);
    if (name == "mscorlib" || name == "netstandard" || name == "system" || name == "system.core" || name == "system.private.corelib") return true;
    if (name.rfind("system.", 0) == 0 || name.rfind("microsoft.", 0) == 0 || name.rfind("mono.", 0) == 0) return true;
    return false;
}

static std::set<std::string> dummy_parse_name_set(const std::string& value) {
    std::set<std::string> result;
    size_t start = 0;
    while (start < value.size()) {
        size_t end = value.find(',', start);
        if (end == std::string::npos) end = value.size();
        std::string name = value.substr(start, end - start);
        while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front()))) name.erase(name.begin());
        while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) name.pop_back();
        if (!name.empty()) result.insert(dummy_lower(name));
        start = end + 1;
    }
    return result;
}

static std::vector<uint8_t> dummy_build_zip(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
    struct central_entry {
        std::string name;
        uint32_t crc = 0;
        uint32_t size = 0;
        uint32_t offset = 0;
    };
    constexpr size_t max_archive_bytes = 128u * 1024u * 1024u;
    if (files.size() > 65535) throw std::runtime_error("too many entries for a standard ZIP archive");
    size_t estimated_size = 22;
    for (const auto& file : files) {
        if (file.first.empty() || file.first.size() > 65535 || file.second.size() > 0xffffffffu)
            throw std::runtime_error("invalid ZIP entry name or size");
        const size_t overhead = 30u + file.first.size() + 46u + file.first.size();
        if (file.second.size() > max_archive_bytes || estimated_size > max_archive_bytes - overhead ||
            estimated_size + overhead > max_archive_bytes - file.second.size())
            throw std::runtime_error("DummyDll archive exceeds the 128 MiB safe-mode limit");
        estimated_size += overhead + file.second.size();
    }
    std::vector<uint8_t> out;
    out.reserve(estimated_size);
    std::vector<central_entry> central;
    central.reserve(files.size());
    for (const auto& file : files) {
        central_entry entry;
        entry.name = file.first;
        entry.crc = dummy_crc32(file.second.data(), file.second.size());
        entry.size = static_cast<uint32_t>(file.second.size());
        entry.offset = static_cast<uint32_t>(out.size());
        dummy_put_u32(out, 0x04034b50u);
        dummy_put_u16(out, 20);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0x0021);
        dummy_put_u32(out, entry.crc);
        dummy_put_u32(out, entry.size);
        dummy_put_u32(out, entry.size);
        dummy_put_u16(out, static_cast<uint16_t>(entry.name.size()));
        dummy_put_u16(out, 0);
        out.insert(out.end(), entry.name.begin(), entry.name.end());
        out.insert(out.end(), file.second.begin(), file.second.end());
        central.push_back(std::move(entry));
    }
    uint32_t central_offset = static_cast<uint32_t>(out.size());
    for (const auto& entry : central) {
        dummy_put_u32(out, 0x02014b50u);
        dummy_put_u16(out, 20);
        dummy_put_u16(out, 20);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0x0021);
        dummy_put_u32(out, entry.crc);
        dummy_put_u32(out, entry.size);
        dummy_put_u32(out, entry.size);
        dummy_put_u16(out, static_cast<uint16_t>(entry.name.size()));
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u16(out, 0);
        dummy_put_u32(out, 0x81a40000u);
        dummy_put_u32(out, entry.offset);
        out.insert(out.end(), entry.name.begin(), entry.name.end());
    }
    uint32_t central_size = static_cast<uint32_t>(out.size()) - central_offset;
    dummy_put_u32(out, 0x06054b50u);
    dummy_put_u16(out, 0);
    dummy_put_u16(out, 0);
    dummy_put_u16(out, static_cast<uint16_t>(central.size()));
    dummy_put_u16(out, static_cast<uint16_t>(central.size()));
    dummy_put_u32(out, central_size);
    dummy_put_u32(out, central_offset);
    dummy_put_u16(out, 0);
    return out;
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
