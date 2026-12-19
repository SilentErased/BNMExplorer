/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                     ./calls.hpp
             Record watched method calls
*/

#pragma once
#include <atomic>
#include <chrono>
#include <deque>
#include <memory>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <algorithm>
#include <cstddef>
#include <fcntl.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <dobby.h>
#include "json.hpp"
#include "lua_values.hpp"
#include "main_thread.hpp"

#include "symbols.hpp"
#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

struct call_entry {
    int id = -1;
    void* address = nullptr;
    std::string cls;
    std::string name;
    std::string params;
    std::string assembly, owner, replay_error;
    bool returns_void=false;
    nlohmann::json schema=nlohmann::json::array();
    std::string target;
    bool is_static = false;
    std::atomic<bool> dead{false};
    int param_count = 0;
    value_kind kinds[16];
    Il2CppClass* expected[17]{};
    std::atomic<unsigned> failures{0};
    std::atomic<bool> ignored{false};
    std::atomic<uint64_t> count{0};
    std::atomic<uint64_t> dropped{0}, recorded{0}, muted{0};
    std::atomic<int64_t> window_start{0};
    std::atomic<int> window_recorded{0};
};

static const int call_stack_depth = 3;

// Shared between the bounded log and temporary poll batches. Never root a scene
// object for the lifetime of the log, and never reconstruct it from a text address.
struct recorded_ref {
    Il2CppGCHandle handle{};
    Il2CppClass* actual=nullptr;
    unsigned slot=0;
    ~recorded_ref(){free_handle(handle);}
};
struct call_record {
    uint64_t seq;
    int64_t t_ms;
    int tid;
    int entry_id;
    uint64_t self;
    uint64_t stack[call_stack_depth];
    std::string args;
    // End positions in the display text preserve boundaries even for commas inside strings.
    uint16_t ends[16]{};
    uint16_t incomplete=0;
    std::vector<std::pair<int,std::string>> full_strings;
    std::vector<std::shared_ptr<recorded_ref>> references;
};

struct call_target {
    int id;
    std::string label;
    std::vector<int> entries;
};

struct call_job_state {
    std::mutex mtx;
    bool running = false;
    bool cancel = false;
    int total = 0;
    int done = 0;
    int hooked = 0;
    int failed = 0;
    std::string label;
    std::string error;
};

static std::vector<std::unique_ptr<call_entry>> g_call_entries;
static std::unordered_map<void*, call_entry*> g_call_by_addr;
static std::vector<call_target> g_call_targets;
static std::shared_mutex g_call_mtx;
static std::deque<call_record> g_call_log;
static std::mutex g_call_log_mtx;
static uint64_t g_call_seq = 0;
static std::atomic<bool> g_call_paused{false};
static std::atomic<int> g_call_rate_limit{100};
static std::atomic<size_t> g_call_max_log{5000};
static int g_call_next_target = 1;
static call_job_state g_call_job;
static std::atomic<uint64_t> g_call_callback_errors{0};

static const int call_max_assembly_methods = 40000;

static const std::string calls_session=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());

static int l_recorded_object(lua_State* L){
    if(!mt_on_main_thread()) return luaL_error(L,"Recorded objects require the Unity main thread");
    if(calls_session!=luaL_checkstring(L,1)) return luaL_error(L,"Call belongs to another game session");
    auto seq=luaL_checknumber(L,2);
    int slot=luaL_checkinteger(L,3);
    std::shared_ptr<recorded_ref> ref;
    {
        std::lock_guard lock(g_call_log_mtx);
        auto it=std::lower_bound(g_call_log.begin(),g_call_log.end(),seq,
            [](const call_record& row,double id){return row.seq<id;});
        if(it!=g_call_log.end() && it->seq==seq)
            for(const auto& item:it->references) if(item->slot==slot){ref=item;break;}
    }
    if(!ref) return luaL_error(L,"Call expired or cleared. Record a fresh call.");
    auto get=BNM::Internal::il2cppMethods.il2cpp_gchandle_get_target;
    auto* obj=get?get(ref->handle):nullptr;
    Il2CppClass* actual=nullptr;
    if(!obj || !safe_copy_bytes(obj,&actual,sizeof(actual)) || actual!=ref->actual || !unity_object_alive(obj)){
        ref.reset();
        return luaL_error(L,"Recorded object expired. Record again or choose another live object.");
    }
    push_object(L,obj);
    ref.reset();
    if(lua_isnil(L,-1)) return luaL_error(L,"Recorded object unavailable");
    return 1;
}

static void calls_remember(call_record& row,const call_entry* entry,unsigned slot,uintptr_t address){
    auto expected=entry->expected[slot];
    auto& api=BNM::Internal::il2cppMethods;
    if(!expected || !address_plausible(address) || !api.il2cpp_gchandle_new_weakref ||
       !api.il2cpp_gchandle_free || !api.il2cpp_gchandle_get_target || !BNM::CurrentIl2CppThread()) return;
    Il2CppClass* actual=nullptr;
    if(!safe_copy_bytes((void*)address,&actual,sizeof(actual))) return;
    auto* k=actual;
    for(int depth=0;k && k!=expected && depth<32;++depth){
        if(!class_metadata_readable(k) || !safe_copy_bytes(&k->parent,&k,sizeof(k))) return;
    }
    if(k!=expected) return;
    auto ref=std::make_shared<recorded_ref>();
    ref->slot=slot;
    ref->actual=actual;
    ref->handle=api.il2cpp_gchandle_new_weakref(reinterpret_cast<Il2CppObject*>(address),false);
    if(ref->handle) row.references.push_back(std::move(ref));
}

static int64_t calls_now_ms() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

struct calls_pipe_holder {
    int fds[2] = {-1, -1};
    bool failed = false;
    ~calls_pipe_holder() {
        if (fds[0] >= 0) close(fds[0]);
        if (fds[1] >= 0) close(fds[1]);
    }
};

static bool calls_safe_read(uintptr_t addr, void* out, size_t n) {
    uintptr_t clean = addr & 0x00FFFFFFFFFFFFFFULL;
    if (n == 0 || n > 512 || clean < 0x10000 || clean >= 0x0001000000000000ULL) return false;
    static thread_local calls_pipe_holder pipe_holder;
    if (pipe_holder.failed) return false;
    if (pipe_holder.fds[0] < 0) {
        if (pipe2(pipe_holder.fds, O_CLOEXEC | O_NONBLOCK) != 0) {
            pipe_holder.failed = true;
            return false;
        }
    }
    ssize_t w = write(pipe_holder.fds[1], (const void*)addr, n);
    if (w < 0) return false;
    if ((size_t)w != n) {
        char sink[512];
        ssize_t left = w;
        while (left > 0) {
            ssize_t r = read(pipe_holder.fds[0], sink, std::min<size_t>(sizeof(sink), (size_t)left));
            if (r <= 0) break;
            left -= r;
        }
        return false;
    }
    ssize_t r = read(pipe_holder.fds[0], out, n);
    return r == (ssize_t)n;
}

static bool calls_read_cstring(uintptr_t addr, std::string& out, size_t max_len) {
    out.clear();
    char chunk[16];
    size_t step = 16;
    while (out.size() < max_len) {
        if (!calls_safe_read(addr + out.size(), chunk, step)) {
            if (step == 1) return !out.empty();
            step = 1;
            continue;
        }
        for (size_t i = 0; i < step; i++) {
            if (chunk[i] == '\0') return true;
            out += chunk[i];
            if (out.size() >= max_len) return true;
        }
    }
    return true;
}

static void calls_append_utf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) out += (char)cp;
    else if (cp < 0x800) {
        out += (char)(0xC0 | (cp >> 6));
        out += (char)(0x80 | (cp & 0x3F));
    } else {
        out += (char)(0xE0 | (cp >> 12));
        out += (char)(0x80 | ((cp >> 6) & 0x3F));
        out += (char)(0x80 | (cp & 0x3F));
    }
}

static std::string calls_format_string(uint64_t ptr, bool& complete,call_record& record,int index) {
    if (!ptr) return "null";
    int32_t length=0;
    if (!calls_safe_read(ptr+0x10,&length,sizeof(length))) return "<unreadable string>";
    if(length<0 || length>100000) return "<invalid string>";
    constexpr int preview=120;
    size_t remaining=16384;
    for(const auto& item:record.full_strings) remaining-=item.second.size();
    complete=length<=4096;
    int count=complete?length:std::min(length,preview);
    std::string text,short_text;
    uint16_t buf[256];
    uint16_t high=0;
    for(int pos=0;pos<count;){
        int n=std::min(256,count-pos);
        if(!calls_safe_read(ptr+0x14+2*pos,buf,n*2)) return "<unreadable string>";
        for(int i=0;i<n;++i){
            uint16_t c=buf[i];
            if(high && c>=0xdc00 && c<=0xdfff){
                unsigned cp=0x10000+((high-0xd800)<<10)+(c-0xdc00);
                text+=char(0xf0|(cp>>18));text+=char(0x80|((cp>>12)&63));
                text+=char(0x80|((cp>>6)&63));text+=char(0x80|(cp&63));
                high=0;
            }else{
                if(high){complete=false;high=0;}
                if(c>=0xd800 && c<=0xdbff) high=c;
                else if(!c || (c>=0xdc00 && c<=0xdfff)){complete=false;text+='?';}
                else calls_append_utf8(text,c);
            }
            if(pos+i+1==preview && length>preview) short_text=text+"...";
        }
        pos+=n;
    }
    if(high)complete=false;
    if(length<=preview)return nlohmann::json(text).dump();
    if(complete){
        auto encoded=nlohmann::json(text).dump();
        if(encoded.size()<=remaining)record.full_strings.emplace_back(index,std::move(encoded));
        else complete=false;
    }
    return nlohmann::json(short_text).dump();
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
static std::string calls_format_object(uint64_t ptr) {
    if (!ptr) return "null";
    char addr_buf[32];
    snprintf(addr_buf, sizeof(addr_buf), "0x%llX", (unsigned long long)ptr);
    uint64_t klass = 0;
    if (!calls_safe_read((uintptr_t)ptr, &klass, sizeof(klass))) return addr_buf;
    uint64_t name_ptr = 0;
    if (!calls_safe_read((uintptr_t)klass + offsetof(Il2CppClass, name), &name_ptr, sizeof(name_ptr))) return addr_buf;
    struct name_slot { uint64_t ptr{}; std::string text; };
    static thread_local name_slot names[16];
    if (!name_ptr) return addr_buf;
    auto& slot = names[(klass >> 4) & 15];
    if (slot.ptr != name_ptr) {
        std::string name;
        if (!calls_read_cstring((uintptr_t)name_ptr, name, 80)) return addr_buf;
        slot.text = std::move(name);
        slot.ptr = name_ptr;
    }
    return slot.text + "@" + addr_buf;
}
#pragma GCC diagnostic pop

static std::string calls_format_float(double v) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%.17g", v);
    return buf;
}

#if defined(__aarch64__)
static std::string calls_format_args(const call_entry* e, DobbyRegisterContext* ctx, call_record& record) {
    auto& self_out=record.self;
    int gi = 0;
    int fi = 0;
    self_out = 0;
    if (!e->is_static) {
        self_out = ctx->general.x[gi++];
        calls_remember(record,e,0,self_out);
    }
    std::string out;
    bool stop = false;
    for (int i = 0; i < e->param_count && !stop; i++) {
        if (i) out += ", ";
        bool complete=true;
        value_kind k = e->kinds[i];
        std::string v;
        auto take_int = [&](uint64_t& dst) -> bool {
            if (gi >= 8) return false;
            dst = ctx->general.x[gi++];
            return true;
        };
        auto take_float = [&](float& dst) -> bool {
            if (fi >= 8) return false;
            dst = ctx->floating.q[fi++].f.f1;
            return true;
        };
        uint64_t x = 0;
        switch (k) {
            case value_kind::boolean:
                v = take_int(x) ? ((x & 1) ? "true" : "false") : "?";
                break;
            case value_kind::int8:
                v = take_int(x) ? std::to_string((int)(int8_t)x) : "?";
                break;
            case value_kind::uint8:
                v = take_int(x) ? std::to_string((unsigned)(uint8_t)x) : "?";
                break;
            case value_kind::int16:
                v = take_int(x) ? std::to_string((int)(int16_t)x) : "?";
                break;
            case value_kind::uint16:
                v = take_int(x) ? std::to_string((unsigned)(uint16_t)x) : "?";
                break;
            case value_kind::int32:
            case value_kind::enumeration:
                v = take_int(x) ? std::to_string((int)(int32_t)x) : "?";
                break;
            case value_kind::uint32:
                v = take_int(x) ? std::to_string((unsigned)(uint32_t)x) : "?";
                break;
            case value_kind::int64:
                v = take_int(x) ? std::to_string((long long)(int64_t)x) : "?";
                break;
            case value_kind::uint64:
                v = take_int(x) ? std::to_string((unsigned long long)x) : "?";
                break;
            case value_kind::float32: {
                float f = 0;
                v = take_float(f) ? calls_format_float(f) : "?";
                break;
            }
            case value_kind::float64: {
                double d = 0;
                if (fi < 8) {
                    d = ctx->floating.q[fi++].d.d1;
                    v = calls_format_float(d);
                } else {
                    v = "?";
                }
                break;
            }
            case value_kind::vec2:
            case value_kind::vec3:
            case value_kind::vec4:
            case value_kind::color: {
                int n = kind_components(k);
                v = "(";
                for (int c = 0; c < n; c++) {
                    float f = 0;
                    if (c) v += ", ";
                    v += take_float(f) ? calls_format_float(f) : "?";
                }
                v += ")";
                break;
            }
            case value_kind::string:
                v = take_int(x) ? calls_format_string(x,complete,record,i) : "?";
                break;
            case value_kind::object:
                if(take_int(x)) {
                    v=calls_format_object(x);
                    if(x && e->replay_error.empty()) calls_remember(record,e,i+1,x);
                } else v="?";
                break;
            default:
                v = "<struct>";
                stop = true;
                break;
        }
        out += v;
        record.ends[i]=static_cast<uint16_t>(out.size());
        if (!complete || v=="?" || v.starts_with("<")) record.incomplete |= uint16_t(1u<<i);
    }
    if (stop) out += ", ...";
    return out;
}
#else
static std::string calls_format_args(const call_entry*, DobbyRegisterContext*, call_record& record) {
    auto& self_out=record.self;
    self_out = 0;
    return "";
}
#endif

static void calls_capture_stack(DobbyRegisterContext* ctx, uint64_t* out) {
    for (int i = 0; i < call_stack_depth; i++) out[i] = 0;
#if defined(__aarch64__)
    out[0] = ctx->lr;
    uint64_t fp = ctx->fp;
    for (int i = 1; i < call_stack_depth && fp; i++) {
        uint64_t frame[2] = {0, 0};
        if ((fp & 7) || !calls_safe_read((uintptr_t)fp, frame, sizeof(frame))) break;
        out[i] = frame[1];
        fp = frame[0];
    }
#else
    (void)ctx;
#endif
}

static std::atomic<uint64_t> call_busy{0}, call_reentered{0};

static std::atomic<int> calls_total_limit{800};
static std::atomic<uint64_t> calls_throttled{0};
static std::atomic<int64_t> calls_next_us{0};

static bool calls_admit(int64_t now_ms, int limit) {
    if (limit <= 0) return true;
    const int64_t now = now_ms * 1000;
    const int64_t step = (1000000 + limit - 1) / limit;
    const int64_t floor = now - (std::max(1, limit / 40) - 1) * step;
    auto due = calls_next_us.load(std::memory_order_relaxed);
    while (due <= now) {
        if (calls_next_us.compare_exchange_weak(due, std::max(due, floor) + step, std::memory_order_relaxed)) return true;
    }
    return false;
}

static bool calls_full() {
    std::shared_lock lock(g_call_mtx);
    if (g_call_by_addr.size() < 64) return false;
    for (auto& pair : g_call_by_addr)
        if (pair.second->dead.load(std::memory_order_relaxed)) return false;
    return true;
}

static void calls_on_enter(void* address, DobbyRegisterContext* ctx) noexcept {
    static thread_local bool in_callback = false;
    if (in_callback) { ++call_reentered; return; }
    if (!ctx) return;
    in_callback = true;
    struct callback_scope {
        bool& value;
        ~callback_scope() { value = false; }
    } scope{in_callback};
    static thread_local call_entry* hot[64]{};
    auto index = ((uintptr_t)address >> 4) & 63;
    call_entry* entry = hot[index];
    try {
        if (!entry || entry->address != address) {
            std::shared_lock<std::shared_mutex> lock(g_call_mtx, std::try_to_lock);
            if (!lock.owns_lock()) { ++call_busy; return; }
            auto it = g_call_by_addr.find(address);
            if (it == g_call_by_addr.end()) return;
            entry = it->second;
            hot[index] = entry;
        }
        if (!entry || entry->dead.load(std::memory_order_acquire)) return;
        entry->count.fetch_add(1, std::memory_order_relaxed);
        if (g_call_paused.load(std::memory_order_relaxed) || entry->ignored.load(std::memory_order_relaxed)) { ++entry->muted; return; }
        int64_t now = calls_now_ms();
        int64_t window = entry->window_start.load(std::memory_order_relaxed);
        if (now - window >= 1000) {
            entry->window_start.store(now, std::memory_order_relaxed);
            entry->window_recorded.store(0, std::memory_order_relaxed);
        }
        int limit = g_call_rate_limit.load(std::memory_order_relaxed);
        if (limit > 0 && entry->window_recorded.load(std::memory_order_relaxed) >= limit) {
            entry->dropped.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        if (!calls_admit(now, calls_total_limit.load(std::memory_order_relaxed))) {
            calls_throttled.fetch_add(1, std::memory_order_relaxed);
            entry->dropped.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        if (limit > 0 && entry->window_recorded.fetch_add(1, std::memory_order_relaxed) >= limit) {
            entry->dropped.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        call_record record{};
        record.t_ms = now;
        static thread_local const int thread_id = (int)syscall(SYS_gettid);
        record.tid = thread_id;
        record.entry_id = entry->id;
        record.self = 0;
#if defined(__aarch64__)
        record.stack[0] = ctx->lr;
#endif
        record.args = calls_format_args(entry, ctx, record);
        {
            if (calls_now_ms() - now > 2) {
                ++entry->dropped;
                if (++entry->failures >= 3) { entry->ignored.store(true); ++g_call_callback_errors; }
                return;
            }
            entry->failures.store(0);
            std::unique_lock lock(g_call_log_mtx, std::try_to_lock);
            if (!lock.owns_lock()) { ++entry->dropped; return; }
            if (entry->ignored.load()) { ++entry->muted; return; }
            record.seq = ++g_call_seq;
            g_call_log.push_back(std::move(record));
            ++entry->recorded;
            size_t max_log = g_call_max_log.load(std::memory_order_relaxed);
            while (g_call_log.size() > max_log) g_call_log.pop_front();
        }
    } catch (...) {
        g_call_callback_errors.fetch_add(1, std::memory_order_relaxed);
        if (entry) { ++entry->dropped; if (++entry->failures >= 3) entry->ignored.store(true); }
    }
}

static std::string calls_short_type(const std::string& full) {
    size_t dot = full.rfind('.');
    return dot == std::string::npos ? full : full.substr(dot + 1);
}

static bool calls_hook_method(MethodInfo* mi, const std::string& cls_full, const std::string& target_label, int& out_id) {
    out_id = -1;
    if (!method_metadata_readable(mi) || !mi->methodPointer || mi->is_generic) return false;
    if (mi->parameters_count > 16) return false;
    char method_name[512];
    if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) return false;
    void* addr = (void*)mi->methodPointer;
    static std::mutex install_mutex;
    std::lock_guard install(install_mutex);
    {
        std::unique_lock lk(g_call_mtx);
        auto existing = g_call_by_addr.find(addr);
        if (existing != g_call_by_addr.end()) {
            auto* prior = existing->second;
            if (!prior->dead || prior->cls != cls_full || prior->name != method_name) return false;

            prior->count.store(0);
            prior->recorded.store(0);
            prior->muted.store(0);
            prior->dropped.store(0);
            prior->window_recorded.store(0);
            prior->ignored.store(false);
            prior->failures.store(0);
            prior->dead.store(false, std::memory_order_release);
            out_id = prior->id;
            return true;
        }
        if (g_call_by_addr.size() >= 64) return false;
    }
    std::string reason;
    if (!lua_hook_target_patchable(addr, nullptr, reason)) return false;
    auto entry = std::make_unique<call_entry>();
    entry->address = addr;
    entry->cls = cls_full;
    entry->name = method_name;
    entry->target = target_label;
    entry->is_static = (mi->flags & 0x10) != 0;
    auto* owner=method_owner_class(mi,0);
    if (!class_metadata_readable(owner)) return false;
    entry->owner=lua_class_full_name(owner);
    entry->returns_void=kind_from_type(mi->return_type)==value_kind::nothing;
    if(owner->image && is_readable_bytes(owner->image,sizeof(Il2CppImage)))
        entry->assembly=reflect_safe_string(owner->image->name);
    if(entry->assembly.empty() || entry->owner=="?" || entry->name.starts_with(".") || mi->is_inflated)
        entry->replay_error="Missing metadata, constructor or generic method.";
    if(!entry->is_static && is_unity_object_class(owner)) entry->expected[0]=owner;
    else if(!entry->is_static) entry->replay_error="Unsupported receiver layout.";
#ifndef __aarch64__
    entry->replay_error="Argument recording requires ARM64.";
#endif
    entry->param_count = (int)mi->parameters_count;
    for (int i = 0; i < entry->param_count; i++) {
        const Il2CppType* parameter_type = bnm_method_parameter_type(mi, static_cast<uint32_t>(i));
        entry->kinds[i] = !parameter_type || parameter_type->byref || parameter_type->type == IL2CPP_TYPE_BYREF
            ? value_kind::unsupported : kind_from_type(parameter_type);
        if (entry->kinds[i] == value_kind::enumeration) entry->kinds[i] = enum_underlying_kind(parameter_type);
        const auto kind=entry->kinds[i];
        const char* editor="number";
        switch(kind){
            case value_kind::string: editor="string"; break;
            case value_kind::boolean: editor="bool"; break;
            case value_kind::object: editor="object"; break;
            case value_kind::vec2: case value_kind::vec3: case value_kind::vec4: case value_kind::color: editor="vector";break;
            case value_kind::float32: case value_kind::float64: break;
            default:
                if(kind<value_kind::int8 || kind>value_kind::uint64)
                    entry->replay_error="Unsupported parameter layout. No call was made.";
                else editor=(kind==value_kind::int8 || kind==value_kind::int16 || kind==value_kind::int32 || kind==value_kind::int64)?"int":"uint";
        }
        if(!parameter_type || parameter_type->byref || parameter_type->type==IL2CPP_TYPE_BYREF ||
           parameter_type->type==IL2CPP_TYPE_PTR || parameter_type->type==IL2CPP_TYPE_FNPTR || parameter_type->type==IL2CPP_TYPE_I || parameter_type->type==IL2CPP_TYPE_U)
            entry->replay_error="Pointer and ref/out parameters cannot be reconstructed.";
        auto full=type_full_name(parameter_type);
        if(full.empty() || full.find('\x60')!=std::string::npos)
            entry->replay_error="Missing or generic parameter type. Exact overload cannot be verified.";
        std::string objectAssembly;
        if(kind==value_kind::object && parameter_type && !parameter_type->byref){
            Class cls(parameter_type);
            auto* k=cls.IsValid()?cls.GetClass():nullptr;
            if(class_metadata_readable(k)) entry->expected[i+1]=k;
            if(class_metadata_readable(k) && is_unity_object_class(k) && k->image && is_readable_bytes(k->image,sizeof(Il2CppImage)))
                objectAssembly=reflect_safe_string(k->image->name);
        }
        entry->schema.push_back({{"type",full},{"editor",editor},{"assembly",objectAssembly},
            {"size",kind_size(kind)},{"components",kind_components(kind)}});
        if (i) entry->params += ", ";
        entry->params += calls_short_type(full);
    }
    journal_scope marker("watch", cls_full + "." + method_name);
    if (!marker.ok || !native_hook_target_reserve(addr)) return false;
    call_entry* raw = entry.get();
    {
        std::unique_lock<std::shared_mutex> lk(g_call_mtx);
        raw->id = (int)g_call_entries.size();
        g_call_entries.push_back(std::move(entry));
        g_call_by_addr[addr] = raw;
    }
    int rc = DobbyInstrument(addr, calls_on_enter);
    if (rc != RT_SUCCESS) {
        std::unique_lock<std::shared_mutex> lk(g_call_mtx);
        native_hook_target_release(addr);
        g_call_by_addr.erase(addr);
        raw->dead = true;
        return false;
    }
    out_id = raw->id;
    return true;
}

static const char* calls_skip_names[] = {
    "Update", "LateUpdate", "FixedUpdate", "OnGUI", "OnPreRender", "OnPostRender", "OnPreCull",
    "OnRenderObject", "OnWillRenderObject", "OnRenderImage", "OnAnimatorMove", "OnAnimatorIK",
    "OnDrawGizmos", "OnDrawGizmosSelected", "OnValidate", "OnAudioFilterRead", ".cctor", nullptr
};

static bool calls_name_skipped(const char* n) {

    for (auto** s = calls_skip_names; *s; s++)
        if (strcmp(n, *s) == 0) return true;
    return false;
}

static bool calls_method_allowed(MethodInfo* mi) {
    if (!method_metadata_readable(mi) || !mi->methodPointer || mi->is_generic) return false;
    char method_name[512];
    if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) return false;
    if (method_name[0] == '\0' || calls_name_skipped(method_name)) return false;
    if (mi->flags & 0x0400) return false;
    if (mi->parameters_count > 16) return false;
    uint8_t probe[16];
    if (!calls_safe_read((uintptr_t)mi->methodPointer, probe, sizeof(probe))) return false;
    return true;
}

static bool calls_class_is_engine(Il2CppClass* k) {
    if (!class_metadata_readable(k)) return true;
    char class_name[512];
    char image_name[512] = {};
    if (!safe_copy_cstring(k->name, class_name, sizeof(class_name))) return true;
    if (k->image && is_readable_bytes(k->image, sizeof(Il2CppImage)))
        safe_copy_cstring(k->image->name, image_name, sizeof(image_name));
    if (strncmp(image_name, "UnityEngine", 11) == 0 || strncmp(image_name, "Unity.", 6) == 0 || strncmp(image_name, "mscorlib", 8) == 0 ||
        strncmp(image_name, "System", 6) == 0 || strncmp(image_name, "netstandard", 11) == 0)
        return true;
    return strcmp(class_name, "MonoBehaviour") == 0 || strcmp(class_name, "Behaviour") == 0 || strcmp(class_name, "Component") == 0 ||
           strcmp(class_name, "Object") == 0 || strcmp(class_name, "ScriptableObject") == 0;
}

static auto scene_class_match(const std::string&, const std::string&) -> bool;
static void calls_collect_class(Class& cls, std::vector<std::pair<MethodInfo*, std::string>>& out, const std::string* filter=nullptr) {
    auto* k = cls.IsValid() ? cls.GetClass() : nullptr;
    if (!class_metadata_readable(k)) return;
    char class_name[512];
    char namespace_name[512] = {};
    if (!safe_copy_cstring(k->name, class_name, sizeof(class_name)) || class_name[0] == '<') return;
    std::string full = class_name;
    if (k->namespaze && safe_copy_cstring(k->namespaze, namespace_name, sizeof(namespace_name)) && namespace_name[0] != '\0')
        full = std::string(namespace_name) + "." + full;
    if (filter && !scene_class_match(full,*filter)) return;
    for (auto& m : cls.GetMethods(false)) {
        auto* mi = m.GetInfo();
        if (calls_method_allowed(mi)) out.push_back({mi, full});
    }
}

static Class calls_resolve_class(const std::string& asm_name, const std::string& ns, const std::string& cls_name) {
    Class c = asm_name.empty() ? Class(ns.c_str(), cls_name.c_str()) : Class(ns.c_str(), cls_name.c_str(), Image(asm_name.c_str()));
    if (c.IsValid()) return c;
    for (auto& img : Image::GetImages()) {
        if (!img.IsValid()) continue;
        Class candidate(ns.c_str(), cls_name.c_str(), img);
        if (candidate.IsValid()) return candidate;
    }
    return c;
}

static void calls_run_watch_job_impl(std::string asm_name, std::string ns, std::string cls_name) {
    il2cpp_thread_scope thread_scope;
    if (calls_full()) {
        std::lock_guard lk(g_call_job.mtx);
        g_call_job.error = "All 64 slots are active";
        g_call_job.running = false;
        return;
    }
    std::vector<std::pair<MethodInfo*, std::string>> methods;
    std::string label;
    try {
        if (!cls_name.empty()) {
            label = ns.empty() ? cls_name : ns + "." + cls_name;
            Class c = calls_resolve_class(asm_name, ns, cls_name);
            calls_collect_class(c, methods);
        } else {
            label = asm_name;
            Image img(asm_name);
            if (img.IsValid()) {
                for (auto& c : img.GetClasses(false)) {
                    calls_collect_class(c, methods);
                    if ((int)methods.size() > call_max_assembly_methods) break;
                }
            }
        }
    } catch (...) {
    }
    if ((int)methods.size() > call_max_assembly_methods) methods.resize(call_max_assembly_methods);
    {
        std::lock_guard<std::mutex> lk(g_call_job.mtx);
        g_call_job.total = (int)methods.size();
        g_call_job.label = label;
        if (methods.empty()) g_call_job.error = "nothing to hook: class or assembly not found";
    }
    call_target target;
    target.label = label;
    int hooked = 0;
    int failed = 0;
    for (size_t i = 0; i < methods.size(); i++) {
        {
            std::lock_guard<std::mutex> lk(g_call_job.mtx);
            if (g_call_job.cancel) break;
        }
        if ((i & 15) == 0 && calls_full()) { failed += (int)(methods.size() - i); break; }
        int id = -1;
        try {
            if (calls_hook_method(methods[i].first, methods[i].second, label, id)) {
                hooked++;
                target.entries.push_back(id);
            } else {
                failed++;
            }
        } catch (...) {
            failed++;
        }
        if ((i & 31) == 0) {
            std::lock_guard<std::mutex> lk(g_call_job.mtx);
            g_call_job.done = (int)i + 1;
            g_call_job.hooked = hooked;
            g_call_job.failed = failed;
        }
    }
    if (hooked > 0) {
        std::unique_lock<std::shared_mutex> lk(g_call_mtx);
        target.id = g_call_next_target++;
        g_call_targets.push_back(std::move(target));
    }
    std::lock_guard<std::mutex> lk(g_call_job.mtx);
    g_call_job.done = (int)methods.size();
    g_call_job.hooked = hooked;
    g_call_job.failed = failed;
    g_call_job.running = false;
}


static void calls_run_watch_job(std::string asm_name, std::string ns, std::string cls_name) noexcept {
    try {
        calls_run_watch_job_impl(std::move(asm_name), std::move(ns), std::move(cls_name));
    } catch (const std::exception& e) {
        try {
            std::lock_guard<std::mutex> lk(g_call_job.mtx);
            g_call_job.error = e.what() ? e.what() : "native hook worker exception";
            g_call_job.running = false;
        } catch (...) {
        }
    } catch (...) {
        try {
            std::lock_guard<std::mutex> lk(g_call_job.mtx);
            g_call_job.error = "unknown native hook worker exception";
            g_call_job.running = false;
        } catch (...) {
        }
    }
}
static bool calls_start_watch(const std::string& asm_name, const std::string& ns, const std::string& cls_name, std::string& error) {
    std::lock_guard<std::mutex> lk(g_call_job.mtx);
    if (g_call_job.running) {
        error = "another hook job is still running";
        return false;
    }
    g_call_job.running = true;
    g_call_job.cancel = false;
    g_call_job.total = 0;
    g_call_job.done = 0;
    g_call_job.hooked = 0;
    g_call_job.failed = 0;
    g_call_job.error.clear();
    g_call_job.label = cls_name.empty() ? asm_name : cls_name;
    try {
        std::thread(calls_run_watch_job, asm_name, ns, cls_name).detach();
        return true;
    } catch (const std::exception& e) {
        g_call_job.running = false;
        g_call_job.error = e.what() ? e.what() : "unable to start hook worker";
        error = g_call_job.error;
        return false;
    } catch (...) {
        g_call_job.running = false;
        g_call_job.error = "unable to start hook worker";
        error = g_call_job.error;
        return false;
    }
}

static int calls_unwatch(int target_id);
static void calls_unwatch_forward(int target_id) { calls_unwatch(target_id); }

struct scene_watch_state {
    std::atomic<bool> on{false};
    std::atomic<bool> auto_new{true};
    std::atomic<int> generation{0};
    std::atomic<int> classes{0}, matched{0}, excluded{0};
    std::atomic<int> queued{0};
    std::atomic<int> hooked{0};
    std::atomic<int> failed{0};
    std::atomic<int> target_id{0};
};

static scene_watch_state g_scene_watch;

static Array<Il2CppObject*>* calls_scene_array() {
    Il2CppObject* mono_type = nullptr;
    Class mc("UnityEngine", "MonoBehaviour");
    if (mc.IsValid()) mono_type = (Il2CppObject*)mc.GetMonoType();
    if (!mono_type) mono_type = sys_type_of("UnityEngine.MonoBehaviour, UnityEngine.CoreModule");
    if (!mono_type) return nullptr;
    Array<Il2CppObject*>* arr = nullptr;
    auto with_inactive = find_objs_method_inactive();
    if (with_inactive.IsValid()) {
        try {
            arr = Method<Array<Il2CppObject*>*>(with_inactive)(mono_type, true);
        } catch (...) {
            arr = nullptr;
        }
    }
    if (!arr) {
        auto plain = find_objs_method();
        if (plain.IsValid()) {
            try {
                arr = Method<Array<Il2CppObject*>*>(plain)(mono_type);
            } catch (...) {
                arr = nullptr;
            }
        }
    }
    return arr;
}

struct calls_scene_cursor {
    Il2CppGCHandle handle{};
    size_t cursor = 0;
    ~calls_scene_cursor() { free_handle(handle); }
    bool advance(std::unordered_set<Il2CppClass*>& seen, std::vector<Il2CppClass*>& out,
                 std::chrono::steady_clock::time_point deadline) {
        auto visit = [&](Il2CppObject* object) {
            Il2CppObject snapshot{};
            if (!object || !safe_copy_bytes(object,&snapshot,sizeof(snapshot))) return;
            if (seen.contains(snapshot.klass)) return;
            size_t depth = 0;
            for (auto* cur = snapshot.klass; depth++ < 64 && class_metadata_readable(cur); cur = cur->parent) {
                if (calls_class_is_engine(cur)) break;
                if (!seen.insert(cur).second) break;
                out.push_back(cur);
            }
        };
        auto& api = BNM::Internal::il2cppMethods;
        auto* arr = handle ? reinterpret_cast<Array<Il2CppObject*>*>(api.il2cpp_gchandle_get_target(handle)) : calls_scene_array();
        if (arr && !handle) {
            cursor = 0;
            if (api.il2cpp_gchandle_get_target && api.il2cpp_gchandle_free)
                handle = new_handle(reinterpret_cast<Il2CppObject*>(arr));
            if (!handle) {
                std::vector<Il2CppObject*> objects;
                if (scene_copy_object_array(arr, objects)) for (auto* object : objects) visit(object);
                return true;
            }
        }
        struct header_t {
            Il2CppObject object;
            decltype(arr->bounds) bounds;
            decltype(arr->capacity) capacity;
        } header{};
        if (arr && safe_copy_bytes(arr,&header,sizeof(header)) && header.capacity < 250000) {
            while (cursor < size_t(header.capacity)) {
                if (std::chrono::steady_clock::now() >= deadline) return false;
                Il2CppObject* block[32]{};
                size_t count = std::min<size_t>(32, size_t(header.capacity)-cursor);
                size_t offset = sizeof(header) + cursor * sizeof(void*);
                if (uintptr_t(arr) > UINTPTR_MAX-offset ||
                    !safe_copy_bytes((void*)(uintptr_t(arr)+offset),block,count*sizeof(void*))) break;
                for (size_t i=0; i<count; ++i) visit(block[i]);
                cursor += count;
            }
        }
        free_handle(handle);
        handle = {};
        return true;
    }
};

static void calls_target_add(int target_id, int entry_id) {
    std::unique_lock<std::shared_mutex> lk(g_call_mtx);
    for (auto& t : g_call_targets)
        if (t.id == target_id) {
            t.entries.push_back(entry_id);
            return;
        }
}

static bool scene_class_match(const std::string& full, const std::string& filter) {
    if (filter.empty()) return true;
    std::istringstream input(filter);
    std::string token;
    while (std::getline(input,token,',')) {
        auto start = token.find_first_not_of(" \t");
        if (start == std::string::npos) continue;
        token = token.substr(start,token.find_last_not_of(" \t")-start+1);
        if (full == token || full.substr(full.rfind('.')+1) == token) return true;
    }
    return false;
}

static int scene_method_priority(MethodInfo* method) {
    char name[512];
    if (!method || !safe_copy_cstring(method->name,name,sizeof(name))) return 2;
    if (name[0]=='.' || !strcmp(name,"Awake") || !strcmp(name,"OnEnable") ||
        !strcmp(name,"OnDisable") || !strcmp(name,"OnDestroy")) return 2;
    return !strncmp(name,"get_",4) || !strncmp(name,"set_",4) ? 1 : 0;
}

static void calls_start_scene_watch(bool auto_new, std::string filter) {
    g_scene_watch.matched.store(0);
    g_scene_watch.excluded.store(0);
    int gen = g_scene_watch.generation.fetch_add(1) + 1;
    g_scene_watch.on.store(true);
    g_scene_watch.auto_new.store(auto_new);
    g_scene_watch.classes.store(0);
    g_scene_watch.queued.store(0);
    g_scene_watch.hooked.store(0);
    g_scene_watch.failed.store(0);
    int tid = 0;
    {
        std::unique_lock<std::shared_mutex> lk(g_call_mtx);
        call_target target;
        target.id = g_call_next_target++;
        target.label = filter.empty() ? "scene components" : "scene: " + filter;
        tid = target.id;
        g_call_targets.push_back(std::move(target));
    }
    g_scene_watch.target_id.store(tid);
    auto seen = std::make_shared<std::unordered_set<Il2CppClass*>>();
    using candidate = std::pair<MethodInfo*, std::string>;
    struct scene_work {
        calls_scene_cursor scan;
        std::vector<Il2CppClass*> fresh;
        size_t cursor = 0;
        std::deque<std::deque<candidate>> buckets;
        int remaining = 0;
    };
    auto work = std::make_shared<scene_work>();
    auto last_scan = std::make_shared<int64_t>(-1);
    bool queued = mt_post([=]() -> bool {
        if (!g_scene_watch.on.load() || g_scene_watch.generation.load() != gen) return true;
        int64_t now = calls_now_ms();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds(900);
        auto& w = *work;
        if (!w.scan.handle && w.cursor == w.fresh.size() && w.buckets.empty()) {
            if (*last_scan >= 0 && (!auto_new || now - *last_scan < 1500)) return !auto_new;
            *last_scan = now;
            if (calls_full()) return !auto_new;
            w.fresh.clear();
            w.cursor = 0;
        }
        if (w.scan.handle || (w.fresh.empty() && w.buckets.empty())) {
            if (!w.scan.advance(*seen, w.fresh, deadline)) return false;
            g_scene_watch.classes.store((int)seen->size());
        }
        while (w.cursor < w.fresh.size()) {
            if (std::chrono::steady_clock::now() >= deadline) {
                g_scene_watch.queued.store(w.remaining);
                return false;
            }
            Class cls(w.fresh[w.cursor++]);
            std::vector<candidate> found;
            calls_collect_class(cls, found, &filter);
            if (found.empty()) continue;
            ++g_scene_watch.matched;
            std::deque<candidate> normal, accessors;
            for (auto& f : found) {
                int priority = scene_method_priority(f.first);
                if (priority == 2) { ++g_scene_watch.excluded; continue; }
                (priority ? accessors : normal).push_back(std::move(f));
            }
            while (!accessors.empty()) {
                normal.push_back(std::move(accessors.front()));
                accessors.pop_front();
            }
            w.remaining += (int)normal.size();
            if (!normal.empty()) w.buckets.push_back(std::move(normal));
        }
        while (!w.buckets.empty()) {
            if (std::chrono::steady_clock::now() >= deadline) break;
            auto& bucket = w.buckets.front();
            if (calls_full()) {
                w.remaining -= (int)bucket.size();
                g_scene_watch.failed.fetch_add((int)bucket.size());
                w.buckets.pop_front();
                continue;
            }
            auto item = std::move(bucket.front());
            bucket.pop_front();
            --w.remaining;
            if (!bucket.empty()) w.buckets.push_back(std::move(bucket));
            w.buckets.pop_front();
            int id = -1;
            bool ok = false;
            try {
                ok = calls_hook_method(item.first, item.second, "scene components", id);
            } catch (...) {
                ok = false;
            }
            if (ok) {
                g_scene_watch.hooked.fetch_add(1);
                calls_target_add(tid, id);
            } else {
                g_scene_watch.failed.fetch_add(1);
            }
        }
        g_scene_watch.queued.store(w.remaining);
        if (w.buckets.empty()) {
            *last_scan = calls_now_ms();
            if (!auto_new) return true;
        }
        return false;
    }, false);
    if (!queued) {
        g_scene_watch.on.store(false);
        g_scene_watch.failed.store(1);
        calls_unwatch_forward(tid);
        g_scene_watch.target_id.store(0);
    }
}

static void calls_stop_scene_watch() {
    g_scene_watch.on.store(false);
    g_scene_watch.generation.fetch_add(1);
    int tid = g_scene_watch.target_id.exchange(0);
    if (tid > 0) calls_unwatch_forward(tid);
}

static void calls_unhook_entry(call_entry* e) {
    if (!e || e->dead) return;
    e->ignored.store(true);
    e->dead = true;
}

static int calls_unwatch(int target_id) {
    std::unique_lock<std::shared_mutex> lk(g_call_mtx);
    int removed = 0;
    for (size_t i = 0; i < g_call_targets.size();) {
        if (target_id == 0 || g_call_targets[i].id == target_id) {
            for (int id : g_call_targets[i].entries) {
                if (id >= 0 && id < (int)g_call_entries.size()) {
                    calls_unhook_entry(g_call_entries[id].get());
                    removed++;
                }
            }
            g_call_targets.erase(g_call_targets.begin() + i);
        } else {
            i++;
        }
    }
    return removed;
}

static std::string calls_entry_name(const call_entry* e) {
    return e->cls + "::" + e->name;
}

static void calls_reply(httplib::Response& res, const nlohmann::json& j, int status = 200) {
    res.status = status;
    res.set_content(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
}

static void register_calls_routes(httplib::Server& svr) {
    svr.Get("/api/calls/status", [](const httplib::Request&, httplib::Response& res) {
        nlohmann::json j;
        int live = 0;
        nlohmann::json targets = nlohmann::json::array();
        {
            std::shared_lock<std::shared_mutex> lk(g_call_mtx);
            for (auto& e : g_call_entries)
                if (!e->dead) live++;
            for (auto& t : g_call_targets) {
                nlohmann::json item;
                item["id"] = t.id;
                item["label"] = t.label;
                item["count"] = t.entries.size();
                targets.push_back(item);
            }
        }
        j["throttled"] = calls_throttled.load();
        j["callback_errors"] = g_call_callback_errors.load();
        j["busy"] = call_busy.load();
        j["reentered"] = call_reentered.load();
        {
            std::shared_lock lock(g_call_mtx);
            j["occupied"] = g_call_by_addr.size();
        }
        j["capacity"] = 64;
        j["hooked"] = live;
        {
            nlohmann::json sc;
            sc["on"] = g_scene_watch.on.load();
            sc["auto"] = g_scene_watch.auto_new.load();
            sc["classes"] = g_scene_watch.classes.load();
            sc["matched"] = g_scene_watch.matched.load();
            sc["excluded"] = g_scene_watch.excluded.load();
            sc["queued"] = g_scene_watch.queued.load();
            sc["hooked"] = g_scene_watch.hooked.load();
            sc["failed"] = g_scene_watch.failed.load();
            sc["main_thread"] = g_mt_ready.load();
            sc["main_thread_hook"] = g_mt_hooked_name;
            sc["main_thread_error"] = g_mt_error;
            j["scene"] = sc;
        }
        j["targets"] = targets;
        j["paused"] = g_call_paused.load();
        j["limit"] = g_call_rate_limit.load();
        j["total_limit"] = calls_total_limit.load();
        j["max_log"] = g_call_max_log.load();
        {
            std::lock_guard<std::mutex> lk(g_call_log_mtx);
            j["seq"] = g_call_seq;
        }
        {
            std::lock_guard<std::mutex> lk(g_call_job.mtx);
            nlohmann::json job;
            job["running"] = g_call_job.running;
            job["total"] = g_call_job.total;
            job["done"] = g_call_job.done;
            job["hooked"] = g_call_job.hooked;
            job["failed"] = g_call_job.failed;
            job["label"] = g_call_job.label;
            job["error"] = g_call_job.error;
            j["job"] = job;
        }
        calls_reply(res, j);
    });

    svr.Get("/api/calls/log", [](const httplib::Request& req, httplib::Response& res) {
        const bool compact = req.get_param_value("compact") == "1";
        nlohmann::json methods = nlohmann::json::object();
        uint64_t since = strtoull(req.get_param_value("since").c_str(), nullptr, 10);
        std::vector<call_record> batch;
        uint64_t last = 0;
        {
            std::lock_guard<std::mutex> lk(g_call_log_mtx);
            last = g_call_seq;
            if (last > since) {
                auto from = std::upper_bound(g_call_log.begin(), g_call_log.end(), since,
                    [](uint64_t seq, const call_record& row){return seq < row.seq;});
                batch.assign(from, from + std::min<size_t>(800, g_call_log.end() - from));
            }
        }
        nlohmann::json items = nlohmann::json::array();
        {
            if (!batch.empty()) symbols_ensure();
            std::vector<const call_entry*> entries(batch.size());
            if (!batch.empty()) {
                std::shared_lock lk(g_call_mtx);
                for (size_t i=0;i<batch.size();++i) {
                    const auto id = batch[i].entry_id;
                    if (id >= 0 && size_t(id)<g_call_entries.size()) entries[i]=g_call_entries[id].get();
                }
            }
            std::unordered_map<uintptr_t,std::string> symbols;
            size_t index=0;
            for (auto& r : batch) {
                nlohmann::json item;
                item["s"] = r.seq;
                item["t"] = r.t_ms;
                item["th"] = r.tid;
                item["m"] = r.entry_id;
                if (auto* e = entries[index++]) {
                    const auto key = compact ? std::to_string(r.entry_id) : std::string{};
                    if (!compact || !methods.contains(key)) {
                        auto& meta = compact ? methods[key] : item;
                        meta["c"] = e->cls;
                        meta["f"] = e->name;
                        meta["st"] = e->is_static;
                        meta["owner"]=e->owner;
                        meta["assembly"]=e->assembly;
                        meta["blocked"]=e->replay_error;
                        meta["schema"]=e->schema;
                        meta["session"]=calls_session;
                        meta["void"]=e->returns_void;
                    }
                    auto& slots=item["refs"]=nlohmann::json::array();
                    for(auto& ref:r.references) slots.push_back(ref->slot);
                    auto& values=item["values"]=nlohmann::json::array();
                    size_t start=0;
                    for(int i=0;i<e->param_count;++i) {
                        auto end=r.ends[i];
                        if(end<=start || end>r.args.size() || (r.incomplete & (1u<<i))) values.push_back(nullptr);
                        else values.push_back(r.args.substr(start,end-start));
                        start=end+2;
                    }
                    for(const auto& item:r.full_strings) values[item.first]=item.second;
                }
                char self_buf[24];
                snprintf(self_buf, sizeof(self_buf), "0x%llX", (unsigned long long)r.self);
                if (r.self) item["i"] = self_buf;
                item["a"] = r.args;
                nlohmann::json callers = nlohmann::json::array();
                for (int d = 0; d < call_stack_depth && r.stack[d]; d++) {
                    auto [it, fresh] = symbols.try_emplace(r.stack[d]);
                    if (fresh) it->second = symbols_describe(r.stack[d]);
                    callers.push_back(it->second);
                }
                item["cb"] = std::move(callers);
                items.push_back(std::move(item));
            }
        }
        nlohmann::json j;
        j["items"] = std::move(items);
        if (compact) j["methods"] = std::move(methods);
        j["seq"] = batch.empty() ? last : batch.back().seq;
        j["latest"] = last;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/watch_method", [](const httplib::Request& req, httplib::Response& res) {
        il2cpp_thread_scope thread_scope;
        if (!BNM::CurrentIl2CppThread()) {
            nlohmann::json unavailable;
            unavailable["error"] = "IL2CPP thread attachment is unavailable";
            calls_reply(res, unavailable, 503);
            return;
        }
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        nlohmann::json j;
        if (!body.is_object()) {
            j["error"] = "invalid request";
            calls_reply(res, j, 400);
            return;
        }
        auto get = [&](const char* key) -> std::string {
            auto it = body.find(key);
            return (it != body.end() && it->is_string()) ? it->get<std::string>() : "";
        };
        std::string name = get("method");
        std::string addr_text = get("addr");
        uintptr_t wanted = addr_text.empty() ? 0 : (uintptr_t)strtoull(addr_text.c_str(), nullptr, 16);
        Class cls = calls_resolve_class(get("asm"), get("ns"), get("cls"));
        if (!cls.IsValid() || (!wanted && name.empty())) {
            j["error"] = "class or method not found";
            calls_reply(res, j, 404);
            return;
        }
        std::string cls_full = symbol_class_name(cls.GetClass());
        call_target target;
        int found = 0;
        for (auto& m : cls.GetMethods(false)) {
            MethodInfo* mi = m.GetInfo();
            if (!method_metadata_readable(mi) || !mi->methodPointer) continue;
            char method_name[512];
            if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) continue;
            if (wanted ? (symbol_strip((uintptr_t)mi->methodPointer) != wanted) : name != method_name) continue;
            found++;
            int id = -1;
            std::string method_label = cls_full + "::" + method_name;
            if (calls_hook_method(mi, cls_full, method_label, id)) {
                target.entries.push_back(id);
                target.label = std::move(method_label);
            }
        }
        if (!found) {
            j["error"] = "method not found";
            calls_reply(res, j, 404);
            return;
        }
        if (target.entries.empty()) {
            j["error"] = "already watched or not hookable";
            calls_reply(res, j, 409);
            return;
        }
        {
            std::unique_lock<std::shared_mutex> lk(g_call_mtx);
            target.id = g_call_next_target++;
            j["target"] = target.id;
            j["m"] = target.entries.front();
            g_call_targets.push_back(std::move(target));
        }
        j["ok"] = true;
        calls_reply(res, j);
    });

    svr.Get("/api/calls/callers", [](const httplib::Request& req, httplib::Response& res) {
        symbols_ensure();
        int method_id = atoi(req.get_param_value("m").c_str());
        std::unordered_map<uint64_t, int> counts;
        {
            std::lock_guard<std::mutex> lk(g_call_log_mtx);
            for (auto& r : g_call_log)
                if (r.entry_id == method_id && r.stack[0]) counts[r.stack[0]]++;
        }
        std::vector<std::pair<uint64_t, int>> sorted(counts.begin(), counts.end());
        std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        nlohmann::json list = nlohmann::json::array();
        for (size_t i = 0; i < sorted.size() && i < 50; i++) list.push_back({{"c", symbols_describe(sorted[i].first)}, {"n", sorted[i].second}});
        calls_reply(res, {{"callers", list}});
    });

    svr.Post("/api/calls/unwatch_method", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        int id = (body.is_object() && body.contains("m") && body["m"].is_number_integer()) ? body["m"].get<int>() : -1;
        std::unique_lock<std::shared_mutex> lk(g_call_mtx);
        bool ok = id >= 0 && id < (int)g_call_entries.size() && !g_call_entries[id]->dead;
        if (ok) {
            calls_unhook_entry(g_call_entries[id].get());
            for (auto& t : g_call_targets) t.entries.erase(std::remove(t.entries.begin(), t.entries.end(), id), t.entries.end());
        }
        calls_reply(res, {{"ok", ok}});
    });

    svr.Get("/api/calls/methods", [](const httplib::Request&, httplib::Response& res) {
        struct row {
            int id;
            uint64_t count;
        };
        std::vector<row> rows;
        nlohmann::json list = nlohmann::json::array();
        {
            std::shared_lock<std::shared_mutex> lk(g_call_mtx);
            for (auto& e : g_call_entries)
                if (!e->dead) rows.push_back({e->id, e->count.load()});
            std::sort(rows.begin(), rows.end(), [](const row& a, const row& b) { return a.count > b.count; });
            size_t limit = 4000;
            for (size_t i = 0; i < rows.size() && i < limit; i++) {
                const call_entry* e = g_call_entries[rows[i].id].get();
                nlohmann::json item;
                item["id"] = e->id;
                item["c"] = e->cls;
                item["f"] = e->name;
                item["p"] = e->params;
                item["st"] = e->is_static;
                item["n"] = e->count.load();
                item["recorded"] = e->recorded.load();
                item["muted"] = e->muted.load();
                item["failures"] = e->failures.load();
                item["d"] = e->dropped.load();
                item["i"] = e->ignored.load();
                char addr_buf[24];
                snprintf(addr_buf, sizeof(addr_buf), "%llX", (unsigned long long)symbol_strip((uintptr_t)e->address));
                item["a"] = addr_buf;
                list.push_back(item);
            }
        }
        nlohmann::json j;
        j["methods"] = list;
        j["total"] = rows.size();
        calls_reply(res, j);
    });

    svr.Post("/api/calls/watch", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        nlohmann::json j;
        if (!body.is_object()) {
            j["error"] = "invalid request";
            calls_reply(res, j, 400);
            return;
        }
        auto get = [&](const char* key) -> std::string {
            auto it = body.find(key);
            return (it != body.end() && it->is_string()) ? it->get<std::string>() : "";
        };
        std::string asm_name = get("asm");
        std::string ns = get("ns");
        std::string cls = get("cls");
        if (asm_name.empty() && cls.empty()) {
            j["error"] = "specify a class or an assembly";
            calls_reply(res, j, 400);
            return;
        }
        std::string error;
        if (!calls_start_watch(asm_name, ns, cls, error)) {
            j["error"] = error;
            calls_reply(res, j, 409);
            return;
        }
        j["ok"] = true;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/scene", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        bool on = true;
        bool auto_new = true;
        if (body.is_object()) {
            if (body.contains("on") && body["on"].is_boolean()) on = body["on"].get<bool>();
            if (body.contains("auto") && body["auto"].is_boolean()) auto_new = body["auto"].get<bool>();
        }
        if (on) {
            if (g_scene_watch.on.load()) calls_stop_scene_watch();
            std::string filter;
            if (body.is_object() && body.contains("classes") && body["classes"].is_string())
                filter = body["classes"].get<std::string>().substr(0,512);
            calls_start_scene_watch(auto_new,filter);
        } else {
            calls_stop_scene_watch();
        }
        nlohmann::json j;
        j["ok"] = true;
        j["on"] = g_scene_watch.on.load();
        calls_reply(res, j);
    });

    svr.Post("/api/calls/cancel", [](const httplib::Request&, httplib::Response& res) {
        {
            std::lock_guard<std::mutex> lk(g_call_job.mtx);
            g_call_job.cancel = true;
        }
        nlohmann::json j;
        j["ok"] = true;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/unwatch", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        int target = 0;
        if (body.is_object() && body.contains("target") && body["target"].is_number_integer()) target = body["target"].get<int>();
        nlohmann::json j;
        if (target == 0 || target == g_scene_watch.target_id.load()) {
            g_scene_watch.on.store(false);
            g_scene_watch.generation.fetch_add(1);
            g_scene_watch.target_id.store(0);
        }
        j["ok"] = true;
        j["removed"] = calls_unwatch(target);
        calls_reply(res, j);
    });

    svr.Post("/api/calls/ignore", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        nlohmann::json j;
        if (!body.is_object() || !body.contains("ignored") || !body["ignored"].is_boolean()) {
            j["error"] = "invalid request";
            calls_reply(res, j, 400);
            return;
        }
        bool ignored = body["ignored"].get<bool>();
        int changed = 0;
        std::shared_lock<std::shared_mutex> lk(g_call_mtx);
        if (body.contains("ids") && body["ids"].is_array()) {
            for (auto& v : body["ids"]) {
                if (!v.is_number_integer()) continue;
                int id = v.get<int>();
                if (id >= 0 && id < (int)g_call_entries.size() && !g_call_entries[id]->dead) {
                    g_call_entries[id]->ignored.store(ignored);
                    changed++;
                }
            }
        }
        std::string name = body.contains("name") && body["name"].is_string() ? body["name"].get<std::string>() : "";
        std::string cls = body.contains("cls") && body["cls"].is_string() ? body["cls"].get<std::string>() : "";
        if (!name.empty() || !cls.empty()) {
            for (auto& e : g_call_entries) {
                if (e->dead) continue;
                if (!name.empty() && e->name != name) continue;
                if (!cls.empty() && e->cls != cls) continue;
                e->ignored.store(ignored);
                changed++;
            }
        }
        if (body.contains("all") && body["all"].is_boolean() && body["all"].get<bool>()) {
            for (auto& e : g_call_entries) {
                if (e->dead) continue;
                e->ignored.store(ignored);
                changed++;
            }
        }
        j["ok"] = true;
        if (ignored && changed) {
            std::lock_guard<std::mutex> guard(g_call_log_mtx);
            std::erase_if(g_call_log, [](const auto& record) {
                auto id = record.entry_id;
                return size_t(id) < g_call_entries.size() && g_call_entries[id]->ignored.load();
            });
        }
        j["changed"] = changed;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/pause", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        if (body.is_object() && body.contains("paused") && body["paused"].is_boolean()) g_call_paused.store(body["paused"].get<bool>());
        nlohmann::json j;
        j["ok"] = true;
        j["paused"] = g_call_paused.load();
        calls_reply(res, j);
    });

    svr.Post("/api/calls/clear", [](const httplib::Request&, httplib::Response& res) {
        {
            std::lock_guard<std::mutex> lk(g_call_log_mtx);
            g_call_log.clear();
            calls_throttled.store(0);
            call_busy.store(0);
            call_reentered.store(0);
        }
        {
            std::shared_lock<std::shared_mutex> lk(g_call_mtx);
            for (auto& e : g_call_entries) {
                e->count.store(0);
                e->dropped.store(0);
                e->recorded.store(0);
                e->muted.store(0);
            }
        }
        nlohmann::json j;
        j["ok"] = true;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/config", [](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        if (body.is_object()) {
            if (body.contains("limit") && body["limit"].is_number_integer()) g_call_rate_limit.store(std::max(0, std::min(100000, body["limit"].get<int>())));
            if (body.contains("total_limit") && body["total_limit"].is_number_integer()) { calls_total_limit.store(std::clamp(body["total_limit"].get<int>(),0,100000)); calls_next_us.store(0); }
            if (body.contains("max_log") && body["max_log"].is_number_integer()) {
                const auto cap = size_t(std::clamp(body["max_log"].get<int>(),100,50000));
                std::lock_guard lock(g_call_log_mtx);
                g_call_max_log.store(cap);
                while (g_call_log.size() > cap) g_call_log.pop_front();
            }
        }
        nlohmann::json j;
        j["ok"] = true;
        j["limit"] = g_call_rate_limit.load();
        j["total_limit"] = calls_total_limit.load();
        j["max_log"] = g_call_max_log.load();
        calls_reply(res, j);
    });
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
