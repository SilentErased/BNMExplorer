/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                  ./lua_reflect.hpp
          List classes and members from Lua
*/

#pragma once
#include "reflect.hpp"
#include "lua_objects.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

    static void lua_reflect_set_string(lua_State* L, const char* key, const std::string& value) {
        lua_pushstring(L, value.c_str());
        lua_setfield(L, -2, key);
    }

    static void lua_reflect_push_hit(lua_State* L, const reflect_hit& hit) {
        lua_newtable(L);
        lua_reflect_set_string(L, "kind", hit.kind);
        lua_reflect_set_string(L, "name", hit.name);
        lua_reflect_set_string(L, "type", hit.type);
        lua_reflect_set_string(L, "params", hit.params);
        lua_reflect_set_string(L, "class", hit.decl.empty() ? hit.cls : hit.decl);
        lua_reflect_set_string(L, "namespace", hit.ns);
        lua_reflect_set_string(L, "assembly", hit.asm_name);
        lua_pushboolean(L, hit.is_static);
        lua_setfield(L, -2, "static");
        if (hit.kind == "property") {
            lua_pushboolean(L, hit.has_getter ? 1 : 0);
            lua_setfield(L, -2, "getter");
            lua_pushboolean(L, hit.has_setter ? 1 : 0);
            lua_setfield(L, -2, "setter");
        }
        if (hit.kind == "field") {
            lua_pushinteger(L, hit.offset);
            lua_setfield(L, -2, "offset");
            lua_pushinteger(L, hit.boxed_offset);
            lua_setfield(L, -2, "boxed_offset");
            lua_pushinteger(L, hit.size);
            lua_setfield(L, -2, "size");
        }
        lua_push_uint64_exact(L, hit.address);
        lua_setfield(L, -2, "address");
    }

    static int lua_reflect_push_hits(lua_State* L, const reflect_result& result) {
        lua_newtable(L);
        int row = 0;
        for (const auto& hit : result.hits) {
            if (hit.kind == "class") push_ref(L, hit.klass, nullptr);
            else lua_reflect_push_hit(L, hit);
            lua_rawseti(L, -2, ++row);
        }
        lua_pushboolean(L, result.truncated || result.has_more);
        if (result.has_more) lua_pushinteger(L, (lua_Integer)result.next_cursor);
        else lua_pushnil(L);
        lua_pushinteger(L, (lua_Integer)result.scanned);
        return 4;
    }

    static int lua_reflect_find(lua_State* L, int kinds) {
        reflect_query query;
        query.text = luaL_optstring(L, 1, "");
        query.path = luaL_optstring(L, 2, "");
        query.kinds = kinds;
        query.limit = (size_t)std::max<lua_Integer>(1, std::min<lua_Integer>(5000, luaL_optinteger(L, 3, 200)));
        query.cursor = (size_t)std::max<lua_Integer>(0, luaL_optinteger(L, 4, 0));
        query.scan_limit = (size_t)std::max<lua_Integer>(1, std::min<lua_Integer>(4096, luaL_optinteger(L, 5, 64)));
        return lua_reflect_push_hits(L, reflect_search(query));
    }

    static int l_find_classes(lua_State* L) { return lua_reflect_find(L, reflect_class); }
    static int l_find_methods(lua_State* L) { return lua_reflect_find(L, reflect_method); }
    static int l_find_fields(lua_State* L) { return lua_reflect_find(L, reflect_field); }
    static int l_find_properties(lua_State* L) { return lua_reflect_find(L, reflect_property); }
    static int l_find_members(lua_State* L) { return lua_reflect_find(L, reflect_method | reflect_field | reflect_property); }

    static int l_list_assemblies(lua_State* L) {
        il2cpp_thread_scope thread_scope;
        if (!BNM::CurrentIl2CppThread()) return luaL_error(L, "IL2CPP thread attachment is unavailable");
        lua_newtable(L);
        int row = 0;
        for (auto& img : BNM::Image::GetImages()) {
            auto* info = img.IsValid() ? img.GetInfo() : nullptr;
            if (!info || !is_readable_bytes(info, sizeof(Il2CppImage))) continue;
            char image_name[512];
            if (!safe_copy_cstring(info->name, image_name, sizeof(image_name))) continue;
            lua_pushstring(L, image_name);
            lua_rawseti(L, -2, ++row);
        }
        return 1;
    }

    static int l_list_classes(lua_State* L) {
        reflect_query query;
        query.path = luaL_optstring(L, 1, "");
        query.kinds = reflect_class;
        query.limit = (size_t)std::max<lua_Integer>(1, std::min<lua_Integer>(20000, luaL_optinteger(L, 2, 2000)));
        query.cursor = (size_t)std::max<lua_Integer>(0, luaL_optinteger(L, 3, 0));
        query.scan_limit = (size_t)std::max<lua_Integer>(1, std::min<lua_Integer>(4096, luaL_optinteger(L, 4, 64)));
        return lua_reflect_push_hits(L, reflect_search(query));
    }

    static void lua_reflect_collect(Il2CppClass* k, int what, const std::string& filter, bool inherited, std::vector<reflect_hit>& out) {
        Il2CppClass* cur = k;
        std::vector<Il2CppClass*> seen;
        for (; class_metadata_readable(cur) && seen.size() < 128;) {
            if (std::find(seen.begin(), seen.end(), cur) != seen.end()) break;
            seen.push_back(cur);
            char class_name[512];
            if (!safe_copy_cstring(cur->name, class_name, sizeof(class_name))) break;
            Class cls(cur);
            std::string decl = reflect_full_name(cur);
            if (what & reflect_field) {
                for (auto& f : cls.GetFields(false)) {
                    FieldInfo* fi = f.GetInfo();
                    if (!field_metadata_readable(fi)) continue;
                    char member_name[512];
                    if (!safe_copy_cstring(fi->name, member_name, sizeof(member_name)) || !reflect_contains(member_name, filter)) continue;
                    reflect_hit hit = reflect_field_hit(cur, fi);
                    hit.decl = decl;
                    out.push_back(std::move(hit));
                }
            }
            if (what & reflect_property) {
                for (const auto& property : lua_properties(cls.GetClass())) {
                    const PropertyInfo* pi = &property;
                    if (!reflect_property_readable(pi)) continue;
                    PropertyInfo property_copy{};
                    if (!safe_copy_bytes(pi, &property_copy, sizeof(property_copy))) continue;
                    char member_name[512];
                    if (!safe_copy_cstring(property_copy.name, member_name, sizeof(member_name)) || !reflect_contains(member_name, filter)) continue;
                    reflect_hit hit = reflect_property_hit(cur, pi);
                    hit.decl = decl;
                    out.push_back(std::move(hit));
                }
            }
            if (what & reflect_method) {
                for (auto& m : cls.GetMethods(false)) {
                    MethodInfo* mi = m.GetInfo();
                    if (!method_metadata_readable(mi)) continue;
                    char member_name[512];
                    if (!safe_copy_cstring(mi->name, member_name, sizeof(member_name)) || !reflect_contains(member_name, filter)) continue;
                    reflect_hit hit = reflect_method_hit(cur, mi);
                    hit.decl = decl;
                    out.push_back(std::move(hit));
                }
            }
            if (!inherited) break;
            Il2CppClass* parent = nullptr;
            auto& methods = BNM::Internal::il2cppMethods;
            if (methods.il2cpp_class_get_parent) parent = methods.il2cpp_class_get_parent(cur);
            else if (class_metadata_readable(cur) && is_readable_bytes(&cur->parent, sizeof(cur->parent))) safe_copy_bytes(&cur->parent, &parent, sizeof(parent));
            cur = class_metadata_readable(parent) ? parent : nullptr;
        }
    }

    static int lua_reflect_list(lua_State* L, int what) {
        int off = 0;
        lua_ref* r = closure_self(L, off);
        if (!class_metadata_readable(r->klass)) return luaL_error(L, "invalid class");
        std::string filter;
        int flag_index = off + 1;
        if (lua_type(L, off + 1) == LUA_TSTRING) {
            filter = reflect_lower(lua_tostring(L, off + 1));
            flag_index = off + 2;
        }
        std::vector<reflect_hit> hits;
        lua_reflect_collect(r->klass, what, filter, lua_toboolean(L, flag_index) != 0, hits);
        lua_newtable(L);
        int row = 0;
        for (const auto& hit : hits) {
            lua_reflect_push_hit(L, hit);
            lua_rawseti(L, -2, ++row);
        }
        return 1;
    }

    static int l_ref_list_methods(lua_State* L) { return lua_reflect_list(L, reflect_method); }
    static int l_ref_list_fields(lua_State* L) { return lua_reflect_list(L, reflect_field); }
    static int l_ref_list_properties(lua_State* L) { return lua_reflect_list(L, reflect_property); }
    static int l_ref_list_members(lua_State* L) { return lua_reflect_list(L, reflect_method | reflect_field | reflect_property); }

    static int l_ref_list_parents(lua_State* L) {
        int off = 0;
        lua_ref* r = closure_self(L, off);
        lua_newtable(L);
        int row = 0;
        if (!class_metadata_readable(r->klass)) return 1;
        Il2CppClass* current = nullptr;
        if (BNM::Internal::il2cppMethods.il2cpp_class_get_parent)
            current = BNM::Internal::il2cppMethods.il2cpp_class_get_parent(r->klass);
        else if (is_readable_bytes(&r->klass->parent, sizeof(r->klass->parent)))
            safe_copy_bytes(&r->klass->parent, &current, sizeof(current));
        while (class_metadata_readable(current) && row < 64) {
            std::string full_name = reflect_full_name(current);
            lua_pushlstring(L, full_name.data(), full_name.size());
            lua_rawseti(L, -2, ++row);
            Il2CppClass* parent = nullptr;
            if (BNM::Internal::il2cppMethods.il2cpp_class_get_parent)
                parent = BNM::Internal::il2cppMethods.il2cpp_class_get_parent(current);
            else if (is_readable_bytes(&current->parent, sizeof(current->parent)))
                safe_copy_bytes(&current->parent, &parent, sizeof(parent));
            current = parent;
        }
        return 1;
    }

    static int l_ref_list_interfaces(lua_State* L) {
        int off = 0;
        lua_ref* r = closure_self(L, off);
        lua_newtable(L);

        Il2CppClass* klass = r->klass;
        if (!class_metadata_readable(klass) || !klass->interfaces_count || klass->interfaces_count > 4096) return 1;

        int row = 0;
#if UNITY_VER >= 606
        if (!klass->interfaces || !address_plausible((uintptr_t)klass->interfaces) ||
            !is_readable_bytes(klass->interfaces, (size_t)klass->interfaces_count * sizeof(klass->interfaces[0]))) return 1;
        for (uint16_t i = 0; i < klass->interfaces_count; ++i) {
            Il2CppRuntimeInterfaceData entry{};
            const void* slot = (const uint8_t*)klass->interfaces + (size_t)i * sizeof(entry);
            if (!safe_copy_bytes(slot, &entry, sizeof(entry))) continue;
            Il2CppClass* interface_class = entry.interfaceType;
            if (!class_metadata_readable(interface_class)) continue;
            std::string full_name = reflect_full_name(interface_class);
            lua_pushlstring(L, full_name.data(), full_name.size());
            lua_rawseti(L, -2, ++row);
        }
#else
        if (!klass->implementedInterfaces || !address_plausible((uintptr_t)klass->implementedInterfaces) ||
            !is_readable_bytes(klass->implementedInterfaces, (size_t)klass->interfaces_count * sizeof(Il2CppClass*))) return 1;
        for (uint16_t i = 0; i < klass->interfaces_count; ++i) {
            Il2CppClass* interface_class = nullptr;
            const void* slot = (const uint8_t*)klass->implementedInterfaces + (size_t)i * sizeof(Il2CppClass*);
            if (!safe_copy_bytes(slot, &interface_class, sizeof(interface_class)) || !class_metadata_readable(interface_class)) continue;
            std::string full_name = reflect_full_name(interface_class);
            lua_pushlstring(L, full_name.data(), full_name.size());
            lua_rawseti(L, -2, ++row);
        }
#endif
        return 1;
    }

    static int l_ref_list_nested(lua_State* L) {
        int off = 0;
        lua_ref* r = closure_self(L, off);
        lua_newtable(L);

        Il2CppClass* klass = r->klass;
        if (!class_metadata_readable(klass)) return 1;

        int row = 0;
        for (const Class& nested_class : Class(klass).GetInnerClasses(false)) {
            Il2CppClass* nested = nested_class.GetClass();
            if (!class_metadata_readable(nested)) continue;
            push_ref(L, nested, nullptr);
            lua_rawseti(L, -2, ++row);
        }
        return 1;
    }

    static int l_ref_class_info(lua_State* L) {
        int off = 0;
        lua_ref* r = closure_self(L, off);
        Il2CppClass* k = r->klass;
        if (!class_metadata_readable(k)) return luaL_error(L, "invalid class");
        lua_newtable(L);
        lua_reflect_set_string(L, "name", reflect_safe_string(k->name, "?"));
        lua_reflect_set_string(L, "namespace", reflect_ns(k));
        lua_reflect_set_string(L, "full_name", reflect_full_name(k));
        lua_reflect_set_string(L, "assembly", reflect_class_asm(k));
        lua_reflect_set_string(L, "kind", reflect_class_kind(k));
        Il2CppClass* parent = nullptr;
        if (BNM::Internal::il2cppMethods.il2cpp_class_get_parent)
            parent = BNM::Internal::il2cppMethods.il2cpp_class_get_parent(k);
        else if (is_readable_bytes(&k->parent, sizeof(k->parent)))
            safe_copy_bytes(&k->parent, &parent, sizeof(parent));
        lua_reflect_set_string(L, "parent", class_metadata_readable(parent) ? reflect_full_name(parent) : "");
        lua_pushboolean(L, (k->flags & 0x80) != 0);
        lua_setfield(L, -2, "abstract");
        lua_pushinteger(L, k->method_count);
        lua_setfield(L, -2, "method_count");
        lua_pushinteger(L, k->field_count);
        lua_setfield(L, -2, "field_count");
        lua_pushinteger(L, k->property_count);
        lua_setfield(L, -2, "property_count");
        lua_pushinteger(L, k->interfaces_count);
        lua_setfield(L, -2, "interface_count");
        return 1;
    }

    static std::string lua_reflect_dump_class(Il2CppClass* k) {
        std::vector<reflect_hit> hits;
        lua_reflect_collect(k, reflect_all & ~reflect_class, "", false, hits);
        std::string out = "// " + std::string(reflect_class_asm(k)) + "\n";
        out += std::string(reflect_class_kind(k)) + " " + reflect_full_name(k);
        if (class_metadata_readable(k->parent) && std::string(reflect_class_kind(k)) == "class")
            out += " : " + reflect_full_name(k->parent);
        out += "\n{\n";
        const char* sections[] = {"field", "property", "method"};
        for (const char* section : sections) {
            bool first = true;
            for (const auto& hit : hits) {
                if (hit.kind != section) continue;
                if (first) {
                    out += std::string("    // ") + section + "s\n";
                    first = false;
                }
                out += std::string("    ") + (hit.is_static ? "static " : "") + hit.type + " " + hit.name;
                if (hit.kind == "method") {
                    char address[32];
                    snprintf(address, sizeof(address), "%llX", (unsigned long long)hit.address);
                    out += "(" + hit.params + ");  // 0x" + address;
                }
                else if (hit.kind == "property") out += " { " + hit.params + " }";
                else out += ";";
                out += "\n";
            }
            if (!first) out += "\n";
        }
        return out + "}";
    }

    static int l_ref_dump(lua_State* L) {
        int off = 0;
        lua_ref* r = closure_self(L, off);
        if (!class_metadata_readable(r->klass)) return luaL_error(L, "invalid class");
        lua_pushstring(L, lua_reflect_dump_class(r->klass).c_str());
        return 1;
    }

    static int l_dump_class(lua_State* L) {
        Il2CppClass* k = class_from_arg(L, 1);
        if (!k) return luaL_error(L, "class not found");
        lua_pushstring(L, lua_reflect_dump_class(k).c_str());
        return 1;
    }

    static lua_CFunction lua_reflect_sugar(const char* key) {
        struct entry {
            const char* name;
            lua_CFunction fn;
        };
        static const entry table[] = {
                {"list_methods", l_ref_list_methods},
                {"list_fields", l_ref_list_fields},
                {"list_properties", l_ref_list_properties},
                {"list_members", l_ref_list_members},
                {"list_parents", l_ref_list_parents},
                {"list_interfaces", l_ref_list_interfaces},
                {"list_nested", l_ref_list_nested},
                {"class_info", l_ref_class_info},
                {"dump", l_ref_dump}
        };
        for (const auto& e : table)
            if (strcmp(key, e.name) == 0) return e.fn;
        return nullptr;
    }

    static void register_lua_reflect(lua_State* L) {
        static const luaL_Reg functions[] = {
                {"find_classes", l_find_classes},
                {"find_methods", l_find_methods},
                {"find_fields", l_find_fields},
                {"find_properties", l_find_properties},
                {"find_members", l_find_members},
                {"list_assemblies", l_list_assemblies},
                {"list_classes", l_list_classes},
                {"dump_class", l_dump_class},
                {nullptr, nullptr}
        };
        for (const luaL_Reg* f = functions; f->name; ++f) {
            lua_pushcfunction(L, f->func);
            lua_setglobal(L, f->name);
        }
    }

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
