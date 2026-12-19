/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                ./dummy_dll_build.hpp
              Build assembly export jobs
*/





#ifndef BNM_EXPLORER_DUMMY_DLL_BUILD_HPP
#define BNM_EXPLORER_DUMMY_DLL_BUILD_HPP

#include "dummy_dll.hpp"

namespace dummy_dll_build {

    using namespace dummy_dll;

    struct build_stats {
        uint32_t assemblies = 0, types = 0, fields = 0, methods = 0, props = 0, events = 0, skipped = 0;
    };

    struct image_result {
        std::string name;        
        std::vector<uint8_t> pe; 
    };

    static inline std::string strip_dll_ext(const std::string& s) {
        if (s.size() > 4 && s.compare(s.size() - 4, 4, ".dll") == 0) return s.substr(0, s.size() - 4);
        return s;
    }

    static inline const char* safe_cstr(const char* p) {
        return (p && is_valid_pointer(p)) ? p : "";
    }

    

    static inline TypeToken resolve_class_token(Model& m,
                                                const std::unordered_map<const void*, uint32_t>& cls_row,
                                                const Il2CppClass* k, int depth) {
        if (!k || !is_valid_pointer(k) || !k->name || !is_valid_pointer(k->name) || depth > 16)
            return m.ref("mscorlib", "System", "Object");
        auto it = cls_row.find((const void*)k);
        if (it != cls_row.end()) return m.def(it->second);
        if (k->declaringType && is_valid_pointer(k->declaringType)) {
            TypeToken parent = resolve_class_token(m, cls_row, k->declaringType, depth + 1);
            return m.ref("mscorlib", safe_cstr(k->namespaze), safe_cstr(k->name), parent);
        }
        std::string asm_name = "mscorlib";
        if (k->image && is_valid_pointer(k->image) && k->image->name && is_valid_pointer(k->image->name))
            asm_name = strip_dll_ext(safe_cstr(k->image->name));
        return m.ref(asm_name, safe_cstr(k->namespaze), safe_cstr(k->name));
    }

    static inline bool is_value_class(const Il2CppClass* k) {
        return bnm_class_is_value_type(k);
    }

    
    static inline bool encode_type_sig(Model& m,
                                       const std::unordered_map<const void*, uint32_t>& cls_row,
                                       const Il2CppType* t, std::vector<uint8_t>& out, int depth) {
        if (!t || !is_valid_pointer(t) || depth > 32) { out.push_back(0x1C); return true; } 
        switch (t->type) {
            case IL2CPP_TYPE_VOID: out.push_back(0x01); return true;
            case IL2CPP_TYPE_BOOLEAN: out.push_back(0x02); return true;
            case IL2CPP_TYPE_CHAR: out.push_back(0x03); return true;
            case IL2CPP_TYPE_I1: out.push_back(0x04); return true;
            case IL2CPP_TYPE_U1: out.push_back(0x05); return true;
            case IL2CPP_TYPE_I2: out.push_back(0x06); return true;
            case IL2CPP_TYPE_U2: out.push_back(0x07); return true;
            case IL2CPP_TYPE_I4: out.push_back(0x08); return true;
            case IL2CPP_TYPE_U4: out.push_back(0x09); return true;
            case IL2CPP_TYPE_I8: out.push_back(0x0A); return true;
            case IL2CPP_TYPE_U8: out.push_back(0x0B); return true;
            case IL2CPP_TYPE_R4: out.push_back(0x0C); return true;
            case IL2CPP_TYPE_R8: out.push_back(0x0D); return true;
            case IL2CPP_TYPE_STRING: out.push_back(0x0E); return true;
            case IL2CPP_TYPE_TYPEDBYREF: out.push_back(0x16); return true;
            case IL2CPP_TYPE_I: out.push_back(0x18); return true;
            case IL2CPP_TYPE_U: out.push_back(0x19); return true;
            case IL2CPP_TYPE_OBJECT: out.push_back(0x1C); return true;
            case IL2CPP_TYPE_PTR: {
                out.push_back(0x0F);
                const Il2CppType* e = t->data.type;
                return encode_type_sig(m, cls_row, (e && is_valid_pointer(e)) ? e : nullptr, out, depth + 1);
            }
            case IL2CPP_TYPE_BYREF: {
                out.push_back(0x10);
                const Il2CppType* e = t->data.type;
                return encode_type_sig(m, cls_row, (e && is_valid_pointer(e)) ? e : nullptr, out, depth + 1);
            }
            case IL2CPP_TYPE_VALUETYPE:
            case IL2CPP_TYPE_CLASS: {
                Il2CppClass* k = nullptr;
                try { Class c(t); k = c.GetClass(); } catch (...) { k = nullptr; }
                TypeToken tok = resolve_class_token(m, cls_row, (k && is_valid_pointer(k)) ? k : nullptr, 0);
                out.push_back(t->type == IL2CPP_TYPE_VALUETYPE ? 0x11 : 0x12);
                compress_u(out, tok.coded());
                return true;
            }
            case IL2CPP_TYPE_VAR:
            case IL2CPP_TYPE_MVAR: {
                out.push_back(t->type == IL2CPP_TYPE_VAR ? 0x13 : 0x1E);
#if UNITY_VER >= 202
                compress_u(out, (uint32_t)t->data.__genericParameterIndex);
#else
                compress_u(out, (uint32_t)t->data.genericParameterIndex);
#endif
                return true;
            }
            case IL2CPP_TYPE_SZARRAY: {
                out.push_back(0x1D);
                const Il2CppType* e = t->data.type;
                return encode_type_sig(m, cls_row, (e && is_valid_pointer(e)) ? e : nullptr, out, depth + 1);
            }
            case IL2CPP_TYPE_ARRAY: {
                
                auto* arr = t->data.array;
                uint8_t rank = 0;
                const Il2CppType* elem = nullptr;
                if (arr && is_valid_pointer(arr)) { rank = (uint8_t)arr->rank; elem = arr->etype; }
                if (rank == 0 || !elem) {
                    out.push_back(0x1D);
                    return encode_type_sig(m, cls_row, elem, out, depth + 1);
                }
                out.push_back(0x14);
                if (!encode_type_sig(m, cls_row, elem, out, depth + 1)) return false;
                compress_u(out, rank); 
                compress_u(out, 0);    
                compress_u(out, 0);    
                return true;
            }
            case IL2CPP_TYPE_GENERICINST: {
                auto* gc = t->data.generic_class;
                if (!gc || !is_valid_pointer(gc)) { out.push_back(0x1C); return true; }
                auto* cc = gc->cached_class;
                if (!cc || !is_valid_pointer(cc)) { out.push_back(0x1C); return true; }
                out.push_back(0x15);
                out.push_back(is_value_class(cc) ? 0x11 : 0x12);
                TypeToken tok = resolve_class_token(m, cls_row, cc, 0);
                compress_u(out, tok.coded());
#if UNITY_VER >= 606
                const Il2CppGenericInst* inst = gc->class_inst;
#else
                const Il2CppGenericInst* inst = gc->context.class_inst;
#endif
                if (!inst || !is_valid_pointer(inst) || !inst->type_argv || !is_valid_pointer(inst->type_argv) || inst->type_argc == 0) {
                    compress_u(out, 0);
                    return true;
                }
                compress_u(out, inst->type_argc);
                for (uint32_t i = 0; i < inst->type_argc; ++i) {
                    const Il2CppType* a = inst->type_argv[i];
                    if (!encode_type_sig(m, cls_row, (a && is_valid_pointer(a)) ? a : nullptr, out, depth + 1)) return false;
                }
                return true;
            }
            case IL2CPP_TYPE_FNPTR:
                out.push_back(0x1b);
                out.push_back(0x00);
                compress_u(out, 0);
                out.push_back(0x01);
                return true;
            default:
                out.push_back(0x1C);
                return true;
        }
    }

    static inline void encode_method_sig(Model& m,
                                         const std::unordered_map<const void*, uint32_t>& cls_row,
                                         const MethodInfo* mi, std::vector<uint8_t>& out,
                                         uint8_t& generic_count) {
        generic_count = 0;
        if (!mi || !is_valid_pointer(mi)) {
            out.push_back(0x20); compress_u(out, 0); out.push_back(0x01);
            return;
        }
        bool stat = (mi->flags & 0x10) != 0;
        uint8_t conv = stat ? 0x00 : 0x20;
        if (mi->is_generic) conv |= 0x10;
        out.push_back(conv);
        uint8_t pc = mi->parameters_count;
        compress_u(out, pc);
        const Il2CppType* rt = (mi->return_type && is_valid_pointer(mi->return_type)) ? mi->return_type : nullptr;
        encode_type_sig(m, cls_row, rt, out, 0);
        for (int i = 0; i < pc; ++i) {
            const Il2CppType* pt = bnm_method_parameter_type(mi, (uint32_t)i);
            encode_type_sig(m, cls_row, pt, out, 0);
        }
        
        for (size_t i = 1; i < out.size(); ++i) {
            if (out[i] == 0x1E && i + 1 < out.size()) {
                uint8_t b = out[i + 1];
                uint32_t idx;
                if (b < 0x80) idx = b;
                else if ((b & 0xC0) == 0x80) idx = ((uint32_t)(b & 0x3F) << 8) | (i + 2 < out.size() ? out[i + 2] : 0);
                else idx = ((uint32_t)(b & 0x1F) << 24);
                if (idx + 1 > generic_count && idx < 64) generic_count = (uint8_t)(idx + 1);
            }
        }
        if (generic_count) out[0] = (uint8_t)(conv | 0x10);
    }

    static inline uint16_t backtick_arity(const char* name) {
        if (!name) return 0;
        const char* bt = strchr(name, '`');
        if (!bt) return 0;
        int n = atoi(bt + 1);
        if (n <= 0 || n > 32) return 0;
        return (uint16_t)n;
    }

    
    static inline bool enum_member_values(Il2CppClass* r,
                                          std::vector<unsigned long long>& values,
                                          std::vector<std::string>& names) {
        try {
            Class self(r);
            auto* type_obj = (Il2CppObject*)self.GetMonoType();
            if (!type_obj || !is_valid_pointer(type_obj)) return false;
            Class enum_cls("System", "Enum");
            MethodBase gv = enum_cls.GetMethod("GetValues", 1);
            MethodBase gn = enum_cls.GetMethod("GetNames", 1);
            if (!gv.IsValid() || !gn.IsValid()) return false;
            Method<Il2CppObject*> vf(gv), nf(gn);
            Il2CppObject* av = vf(type_obj);
            Il2CppObject* an = nf(type_obj);
            if (!av || !an || !is_valid_pointer(av) || !is_valid_pointer(an)) return false;
            auto* arr_v = (BNM::Structures::Mono::Array<unsigned long long>*)av;
            auto* arr_n = (BNM::Structures::Mono::Array<BNM::Structures::Mono::String*>*)an;
            size_t count = std::min<size_t>(arr_v->GetCapacity(), arr_n->GetCapacity());
            if (count == 0 || count > 8192) return false;
            auto* vp = arr_v->GetData();
            auto* np = arr_n->GetData();
            unsigned elem = (r && is_valid_pointer(r)) ? r->instance_size : 4;
            if (elem == 0 || elem > 8) elem = 4;
            for (size_t i = 0; i < count; ++i) {
                if (!np[i] || !is_valid_pointer(np[i])) return false;
                unsigned long long val = 0;
                memcpy(&val, (const uint8_t*)vp + i * elem, elem);
                values.push_back(val);
                names.push_back(np[i]->str());
            }
            return true;
        } catch (...) {
            return false;
        }
    }

    static inline uint8_t const_et_for(const Il2CppType* t) {
        if (!t) return 0x08;
        switch (t->type) {
            case IL2CPP_TYPE_BOOLEAN: return 0x02;
            case IL2CPP_TYPE_CHAR: return 0x03;
            case IL2CPP_TYPE_I1: return 0x04;
            case IL2CPP_TYPE_U1: return 0x05;
            case IL2CPP_TYPE_I2: return 0x06;
            case IL2CPP_TYPE_U2: return 0x07;
            case IL2CPP_TYPE_I4: return 0x08;
            case IL2CPP_TYPE_U4: return 0x09;
            case IL2CPP_TYPE_I8: return 0x0A;
            case IL2CPP_TYPE_U8: return 0x0B;
            case IL2CPP_TYPE_R4: return 0x0C;
            case IL2CPP_TYPE_R8: return 0x0D;
            default: return 0x08;
        }
    }

    static inline void append_const_bytes(std::vector<uint8_t>& dst, uint8_t et, unsigned long long v) {
        switch (et) {
            case 0x02: dst.push_back((uint8_t)(v != 0)); break;
            case 0x03: case 0x06: case 0x07: { uint16_t x = (uint16_t)v; dst.insert(dst.end(), (uint8_t*)&x, (uint8_t*)&x + 2); break; }
            case 0x04: case 0x05: dst.push_back((uint8_t)v); break;
            case 0x08: case 0x09: { uint32_t x = (uint32_t)v; dst.insert(dst.end(), (uint8_t*)&x, (uint8_t*)&x + 4); break; }
            case 0x0A: case 0x0B: { uint64_t x = v; dst.insert(dst.end(), (uint8_t*)&x, (uint8_t*)&x + 8); break; }
            case 0x0C: { float x = (float)(double)v; dst.insert(dst.end(), (uint8_t*)&x, (uint8_t*)&x + 4); break; }
            case 0x0D: { double x = (double)v; dst.insert(dst.end(), (uint8_t*)&x, (uint8_t*)&x + 8); break; }
            default: { uint32_t x = (uint32_t)v; dst.insert(dst.end(), (uint8_t*)&x, (uint8_t*)&x + 4); break; }
        }
    }

    

    static inline bool build_for_image(BNM::Image img, Model& m, build_stats& st) {
        auto* d = img.GetInfo();
        if (!img.IsValid() || !d || !is_valid_pointer(d) || !d->name || !is_valid_pointer(d->name)) return false;
        m.assembly.name = safe_cstr(d->name);

        
        std::unordered_map<const void*, uint32_t> cls_row;
        std::vector<Il2CppClass*> classes;
        for (auto& cls : img.GetClasses(true)) {
            auto* r = cls.GetClass();
            if (!cls.IsValid() || !r || !is_valid_pointer(r) || !r->name || !is_valid_pointer(r->name)) continue;
            if (strcmp(r->name, "<Module>") == 0) continue;
            classes.push_back(r);
            cls_row.emplace((const void*)r, (uint32_t)classes.size()); 
        }
        m.assembly.types.resize(classes.size());

        
        for (size_t ti = 0; ti < classes.size(); ++ti) {
            Il2CppClass* r = classes[ti];
            try {
                TypeM& t = m.assembly.types[ti];
                bool nested = r->declaringType && is_valid_pointer(r->declaringType);
                t.name = safe_cstr(r->name);
                t.ns = nested ? std::string() : std::string(safe_cstr(r->namespaze));
                t.flags = r->flags;
                if (t.flags & 0x20) t.flags |= 0x80; 
                auto nested_it = cls_row.find((const void*)r->declaringType);
                if (nested && nested_it != cls_row.end()) t.nesting_parent = (int)nested_it->second - 1;

                if (!nested && r->parent && is_valid_pointer(r->parent) && r->parent->name && is_valid_pointer(r->parent->name)) {
                    t.extends_valid = true;
                    t.extends = resolve_class_token(m, cls_row, r->parent, 0);
                }
#if UNITY_VER >= 606
                if (r->interfaces && is_valid_pointer(r->interfaces)) {
                    uint16_t ic = r->interfaces_count;
                    for (uint16_t i = 0; i < ic; ++i) {
                        auto* ifc = r->interfaces[i].interfaceType;
                        if (ifc && is_valid_pointer(ifc)) t.interfaces.push_back(resolve_class_token(m, cls_row, ifc, 0));
                    }
                }
#else
                if (r->implementedInterfaces && is_valid_pointer(r->implementedInterfaces)) {
                    uint16_t ic = r->interfaces_count;
                    for (uint16_t i = 0; i < ic; ++i) {
                        auto* ifc = r->implementedInterfaces[i];
                        if (ifc && is_valid_pointer(ifc)) t.interfaces.push_back(resolve_class_token(m, cls_row, ifc, 0));
                    }
                }
#endif

                bool is_enum = r->enumtype != 0;
                std::vector<unsigned long long> enum_vals;
                std::vector<std::string> enum_names;
                bool have_enum_vals = false;
                if (is_enum) have_enum_vals = enum_member_values(r, enum_vals, enum_names);

                
                uint16_t arity = backtick_arity(r->name);
                for (uint16_t gi = 0; gi < arity; ++gi) {
                    GenericParamM g;
                    g.number = gi;
                    g.name = gi == 0 ? "T" : "T" + std::to_string(gi + 1);
                    t.generic_params.push_back(g);
                }

                if (r->fields && is_valid_pointer(r->fields)) {
                    uint16_t fc = Internal::SafeCount(r->field_count, r->fields);
                    for (uint16_t i = 0; i < fc; ++i) {
                        auto* fi = &r->fields[i];
                        if (!fi || !is_valid_pointer(fi) || !fi->name || !is_valid_pointer(fi->name) || !fi->type || !is_valid_pointer(fi->type)) continue;
                        FieldM f;
                        f.name = safe_cstr(fi->name);
                        f.flags = fi->type->attrs;
                        encode_type_sig(m, cls_row, fi->type, f.sig, 0);
                        bool is_literal = (f.flags & 0x40) != 0;
                        bool is_value__ = is_enum && strcmp(f.name.c_str(), "value__") == 0;
                        if (is_value__) {
                            f.flags |= 0x0200 | 0x1000; 
                        } else if (is_literal) {
                            f.flags |= 0x8000; 
                            if (have_enum_vals) {
                                
                                for (size_t ei = 0; ei < enum_names.size(); ++ei) {
                                    if (enum_names[ei] == f.name) {
                                        f.has_const = true;
                                        f.const_et = const_et_for(fi->type);
                                        append_const_bytes(f.const_bytes, f.const_et, enum_vals[ei]);
                                        break;
                                    }
                                }
                            }
                        }
                        t.fields.push_back(f);
                        st.fields++;
                    }
                }

                if (r->methods && is_valid_pointer(r->methods)) {
                    uint16_t mc = Internal::SafeCount(r->method_count, r->methods);
                    for (uint16_t i = 0; i < mc; ++i) {
                        auto* mi = r->methods[i];
                        if (!mi || !is_valid_pointer(mi) || !mi->name || !is_valid_pointer(mi->name)) continue;
                        MethodM mm;
                        mm.name = safe_cstr(mi->name);
                        mm.flags = mi->flags;
                        bool abstract_m = (mi->flags & 0x0400) != 0;
                        bool pinvoke = (mi->flags & 0x2000) != 0;
                        mm.has_body = !abstract_m && !pinvoke;
                        uint8_t gen_count = 0;
                        encode_method_sig(m, cls_row, mi, mm.sig, gen_count);
                        int pc = mi->parameters_count;
                        for (int pi = 0; pi < pc; ++pi) {
                            ParamM p;
                            p.seq = (uint16_t)(pi + 1);
                            p.name = get_param_name(mi, pi);
                            mm.params.push_back(p);
                        }
                        uint16_t g_arity = mi->is_generic ? (gen_count ? gen_count : 1) : 0;
                        for (uint16_t gi = 0; gi < g_arity; ++gi) {
                            GenericParamM g;
                            g.number = gi;
                            g.name = gi == 0 ? "T" : "T" + std::to_string(gi + 1);
                            mm.generic_params.push_back(g);
                        }
                        t.methods.push_back(mm);
                        st.methods++;
                    }
                }

                if (r->properties && is_valid_pointer(r->properties)) {
                    auto* props = (const IL2CPP::PropertyInfo*)r->properties;
                    uint16_t pc = Internal::SafeCount(r->property_count, props);
                    for (uint16_t i = 0; i < pc; ++i) {
                        auto* pi = &props[i];
                        if (!pi || !is_valid_pointer(pi) || !pi->name || !is_valid_pointer(pi->name)) continue;
                        PropertyM p;
                        p.name = safe_cstr(pi->name);
                        const MethodInfo* getter = (pi->get && is_valid_pointer(pi->get)) ? pi->get : nullptr;
                        const MethodInfo* setter = (pi->set && is_valid_pointer(pi->set)) ? pi->set : nullptr;
                        const MethodInfo* pm = getter ? getter : setter;
                        
                        
                        p.get = -1; p.set = -1;
                        if (getter || setter) {
                            uint16_t mc = Internal::SafeCount(r->method_count, r->methods);
                            for (uint16_t x = 0, mi_seen = 0; x < mc && mi_seen < t.methods.size(); ++x) {
                                auto* cand = r->methods[x];
                                if (!cand || !is_valid_pointer(cand) || !cand->name || !is_valid_pointer(cand->name)) continue;
                                if (getter && cand == getter) p.get = (int)mi_seen;
                                if (setter && cand == setter) p.set = (int)mi_seen;
                                mi_seen++;
                            }
                        }
                        uint16_t mf = pm ? pm->flags : 6;
                        p.flags = (uint16_t)((mf & 0x0007) | (mf & 0x0010));
                        
                        bool stat = pm && (pm->flags & 0x10);
                        p.sig.push_back((uint8_t)(0x08 | (stat ? 0x00 : 0x20)));
                        std::vector<uint8_t> type_part, param_part;
                        int indexers = 0;
                        if (getter) {
                            encode_type_sig(m, cls_row, getter->return_type, type_part, 0);
                            indexers = getter->parameters_count;
                            for (int q = 0; q < indexers; ++q)
                                encode_type_sig(m, cls_row, bnm_method_parameter_type(getter, (uint32_t)q), param_part, 0);
                        } else if (setter && setter->parameters_count > 0) {
                            int n = setter->parameters_count;
                            encode_type_sig(m, cls_row, bnm_method_parameter_type(setter, (uint32_t)(n - 1)), type_part, 0);
                            for (int q = 0; q < n - 1; ++q)
                                encode_type_sig(m, cls_row, bnm_method_parameter_type(setter, (uint32_t)q), param_part, 0);
                            indexers = n - 1;
                        } else {
                            type_part.push_back(0x1C);
                        }
                        compress_u(p.sig, (uint32_t)indexers + 1);
                        p.sig.insert(p.sig.end(), type_part.begin(), type_part.end());
                        p.sig.insert(p.sig.end(), param_part.begin(), param_part.end());
                        t.props.push_back(p);
                        st.props++;
                    }
                }

                if (r->events && is_valid_pointer(r->events)) {
                    auto* evs = (const IL2CPP::EventInfo*)r->events;
                    uint16_t ec = Internal::SafeCount(r->event_count, evs);
                    for (uint16_t i = 0; i < ec; ++i) {
                        auto* ei = &evs[i];
                        if (!ei || !is_valid_pointer(ei) || !ei->name || !is_valid_pointer(ei->name)) continue;
                        EventM e;
                        e.name = safe_cstr(ei->name);
                        e.type = [&]() {
                            Il2CppClass* k = nullptr;
                            if (ei->eventType && is_valid_pointer(ei->eventType)) {
                                try { Class ec(ei->eventType); k = ec.GetClass(); } catch (...) { k = nullptr; }
                            }
                            return resolve_class_token(m, cls_row, k, 0);
                        }();
                        const MethodInfo* add = (ei->add && is_valid_pointer(ei->add)) ? ei->add : nullptr;
                        const MethodInfo* rem = (ei->remove && is_valid_pointer(ei->remove)) ? ei->remove : nullptr;
                        const MethodInfo* fire = (ei->raise && is_valid_pointer(ei->raise)) ? ei->raise : nullptr;
                        uint16_t mc = Internal::SafeCount(r->method_count, r->methods);
                        for (uint16_t x = 0, mi_seen = 0; x < mc && mi_seen < t.methods.size(); ++x) {
                            auto* cand = r->methods[x];
                            if (!cand || !is_valid_pointer(cand) || !cand->name || !is_valid_pointer(cand->name)) continue;
                            if (add && cand == add) e.add = (int)mi_seen;
                            if (rem && cand == rem) e.remove = (int)mi_seen;
                            if (fire && cand == fire) e.fire = (int)mi_seen;
                            mi_seen++;
                        }
                        t.events.push_back(e);
                        st.events++;
                    }
                }
                st.types++;
            } catch (...) {
                st.skipped++;
            }
        }
        return true;
    }

    static inline bool build_one(const std::string& assembly_filter, image_result& out, build_stats& st) {
        attach_thread();
        std::string want = strip_dll_ext(assembly_filter);
        for (auto& img : BNM::Image::GetImages()) {
            auto* d = img.GetInfo();
            if (!img.IsValid() || !d || !is_valid_pointer(d) || !d->name || !is_valid_pointer(d->name)) continue;
            std::string iname = safe_cstr(d->name);
            if (!assembly_filter.empty() && strip_dll_ext(iname) != want && iname != want) continue;
            Model m;
            m.assembly.ver_major = 0;
            if (!build_for_image(img, m, st)) continue;
            st.assemblies++;
            out.name = m.assembly.name;
            out.pe = build_dll(m);
            return true;
        }
        return false;
    }

    static inline void build_all(std::vector<image_result>& out, build_stats& st) {
        attach_thread();
        for (auto& img : BNM::Image::GetImages()) {
            auto* d = img.GetInfo();
            if (!img.IsValid() || !d || !is_valid_pointer(d) || !d->name || !is_valid_pointer(d->name)) continue;
            try {
                Model m;
                if (!build_for_image(img, m, st)) continue;
                st.assemblies++;
                image_result r;
                r.name = m.assembly.name;
                r.pe = build_dll(m);
                out.push_back(std::move(r));
            } catch (...) {
                st.skipped++;
            }
        }
    }
}

#endif
