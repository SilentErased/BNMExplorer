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
    std::vector<std::string> aliases;
    bool observation_only=false;
    bool returns_void=false;
    nlohmann::json schema=nlohmann::json::array();
    const MethodInfo* method = nullptr;
    std::atomic<uint64_t> generation{1};
    bool is_static = false;
    std::atomic<bool> dead{false};
    int param_count = 0;
    value_kind kinds[16];
    Il2CppClass* expected[17]{};
    std::atomic<unsigned> failures{0};
    std::atomic<int64_t> ignore_until{0};
    std::atomic<bool> ignored{false};
    std::atomic<uint64_t> count{0};
    std::atomic<uint64_t> dropped{0}, recorded{0}, muted{0};
    calls_capture::meter capture;
    std::atomic<int> stride{1};
    std::atomic<uint64_t> filtered{0};
};

static const int call_stack_depth = 1;


struct recorded_ref {
    Il2CppGCHandle handle{};
    Il2CppClass* actual=nullptr;
    unsigned slot=0;
    static inline std::mutex release_mutex;
    static inline std::vector<Il2CppGCHandle> pending;
    static inline bool scheduled = false;

    static bool drain() {
        if (!mt_on_main_thread()) return false;
        Il2CppGCHandle batch[128]{};
        size_t count = 0;
        bool done;
        {
            std::lock_guard lock(release_mutex);
            while (!pending.empty() && count < 128) {
                batch[count++] = pending.back();
                pending.pop_back();
            }
            done = pending.empty();
            scheduled = !done;
        }
        for (size_t i = 0; i < count; ++i) free_handle(batch[i]);
        return done;
    }

    ~recorded_ref() noexcept {
        if (!handle) return;
        if (mt_on_main_thread()) {
            free_handle(handle);
            return;
        }
        try {
            std::lock_guard lock(release_mutex);
            pending.push_back(handle);
            if (!scheduled) scheduled = mt_post(drain, true);
        } catch (...) {}
    }
};
struct call_record {
    uint64_t seq;
    int64_t t_ms;
    int tid;
    int entry_id;
    uint64_t self;
    uint64_t stack[call_stack_depth];
    std::string args;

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
static uint64_t g_call_clear_generation = 0;
static uint64_t g_call_cleared_through = 0;
static std::atomic<bool> g_call_paused{false};
static std::atomic<int> g_call_rate_limit{300};
static std::atomic<size_t> g_call_max_log{10000};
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
    if(slot >= 17 || !mt_on_main_thread()) return;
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
    ssize_t r;
    do { r = read(pipe_holder.fds[0], out, n); } while (r < 0 && errno == EINTR);
    if (r != (ssize_t)n) pipe_holder.failed = true;
    return !pipe_holder.failed;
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

static std::atomic<uint64_t> call_busy{0}, call_reentered{0};

static std::atomic<int> calls_total_limit{1200};
static std::atomic<uint64_t> calls_throttled{0};
static std::atomic<int64_t> calls_next_us{0};

static std::atomic<size_t> calls_capacity{64};
static size_t calls_active = 0;

static bool calls_full_locked() {
    const auto limit = calls_capacity.load();
    return limit && calls_active >= limit;
}

static bool calls_full() {
    std::shared_lock lock(g_call_mtx);
    return calls_full_locked();
}

static bool calls_auto_ignore(call_entry& entry, int64_t now) {
    const auto deadline = entry.ignore_until.load(std::memory_order_relaxed);
    if (deadline < 0) return true;
    if (!deadline || now >= deadline) return false;
    entry.ignored.store(true, std::memory_order_release);
    return true;
}

#include "native_trace.hpp"
static void calls_on_enter(void* address, DobbyRegisterContext* ctx) noexcept {
    static thread_local bool in_callback = false;
    if (in_callback) { ++call_reentered; return; }
    if (!ctx || !address) return;
    in_callback = true;
    struct callback_scope {
        bool& value;
        ~callback_scope() { value = false; }
    } scope{in_callback};
    static thread_local call_entry* hot[64]{};
    auto index = ((uintptr_t)address >> 4) & 63;
    call_entry* entry = hot[index];
    try {
        if (!entry || entry->address != address || entry->dead.load(std::memory_order_acquire)) {
            std::shared_lock<std::shared_mutex> lock(g_call_mtx, std::try_to_lock);
            if (!lock.owns_lock()) { ++calls_diagnostics::lost[2]; ++call_busy; return; }
            auto it = g_call_by_addr.find(address);
            if (it == g_call_by_addr.end()) return;
            entry = it->second;
            hot[index] = entry;
        }
        if (!entry || entry->dead.load(std::memory_order_acquire)) return;
        if (!entry->observation_only) native_hit(entry,ctx);
        const auto generation = entry->generation.load();
        const auto hit = entry->count.fetch_add(1, std::memory_order_relaxed);
        const int64_t now = calls_now_ms();
        static thread_local const int thread_id = (int)syscall(SYS_gettid);
        entry->capture.last_thread.store(thread_id,std::memory_order_relaxed);
        entry->capture.last_hit_ms.store(now,std::memory_order_relaxed);
        if (entry->ignored.load(std::memory_order_relaxed) || calls_auto_ignore(*entry,now)) {
            ++entry->capture.ignored;
            ++calls_diagnostics::lost[5];
            ++entry->muted;
            return;
        }
        if (g_call_paused.load(std::memory_order_relaxed)) {
            ++entry->capture.paused;
            ++calls_diagnostics::lost[5];
            ++entry->muted;
            return;
        }
        const int stride = entry->stride.load(std::memory_order_relaxed);
        if (!stride || hit % stride) { ++entry->filtered; return; }
        const auto decision = calls_capture::admit(entry->capture,calls_next_us,now,g_call_rate_limit.load(),calls_total_limit.load());
        if (decision != calls_capture::decision::accept) {
            const bool global = decision == calls_capture::decision::total_limit;
            if (global) ++calls_throttled;
            ++calls_diagnostics::lost[global ? 1 : 0];
            ++entry->dropped;
            return;
        }
        call_record record{};
        record.t_ms = now;
        record.tid = thread_id;
        record.entry_id = entry->id;
        record.self = 0;
#if defined(__aarch64__)
        record.stack[0] = ctx->lr;
#endif
        record.args = calls_format_args(entry, ctx, record);
        {
            if (calls_now_ms() - now > 2) {
                ++calls_diagnostics::lost[3];
                ++entry->capture.slow_drops;
                ++entry->dropped;
                if (++entry->failures >= 3) { entry->ignored.store(true); ++g_call_callback_errors; }
                return;
            }
            entry->failures.store(0);
            std::unique_lock lock(g_call_log_mtx, std::try_to_lock);
            if (!lock.owns_lock()) { ++calls_diagnostics::lost[2]; ++entry->capture.lock_drops; ++entry->dropped; return; }
            if (entry->generation.load() != generation || entry->dead.load() || entry->ignored.load() || g_call_paused.load()) {
                if (entry->generation.load() != generation || entry->dead.load()) ++entry->capture.stale;
                else if (entry->ignored.load()) ++entry->capture.ignored;
                else ++entry->capture.paused;
                ++calls_diagnostics::lost[5];
                ++entry->muted;
                return;
            }
            record.seq = g_call_seq + 1;
            g_call_log.push_back(std::move(record));
            ++g_call_seq;
            entry->capture.last_record_ms.store(now,std::memory_order_relaxed);
            entry->capture.last_seq.store(g_call_seq,std::memory_order_relaxed);
            ++entry->recorded;
            size_t max_log = g_call_max_log.load(std::memory_order_relaxed);
            while (g_call_log.size() > max_log) { ++calls_diagnostics::lost[4]; g_call_log.pop_front(); }
        }
    } catch (...) {
        g_call_callback_errors.fetch_add(1, std::memory_order_relaxed);
        if (entry) { ++entry->capture.errors; ++entry->dropped; if (++entry->failures >= 3) entry->ignored.store(true); }
    }
}

static std::string calls_short_type(const std::string& full) {
    size_t dot = full.rfind('.');
    return dot == std::string::npos ? full : full.substr(dot + 1);
}

static std::mutex calls_control;
static std::atomic<uint64_t> calls_stop_epoch{0}, calls_unsafe{0}, calls_installed{0};

static bool calls_safe_prologue(const uint32_t (&words)[4], unsigned* reason = nullptr) {
    const auto first = words[0];
    const bool frame = (first & 0xffc003ffu) == 0xd10003ffu && (first & 0x003ffc00u);
    const bool pair = (first & 0xffc003e0u) == 0xa98003e0u && (first & 0x00200000u);
    if (!frame && !pair) {
        if (reason) *reason = (first & 0x3b000000u) == 0x39000000u || (first & 0x3a000000u) == 0x28000000u ||
            (first & 0x3b000000u) == 0x38000000u || first == 0xd65f03c0u ? 3 : 1;
        return false;
    }
    if (reason) *reason = 2;
    for (auto op : words) {
        if ((op & 0x1c000000u) == 0x14000000u ||
            (op & 0x1f000000u) == 0x10000000u ||
            (op & 0x3b000000u) == 0x18000000u ||
            (op & 0x1e000000u) == 0) return false;
    }
    return true;
}

static bool calls_safe_entry(void* address, uint32_t (&words)[4], unsigned& reason) {
    reason = 4;
    const auto pc = reinterpret_cast<uintptr_t>(address);
    if ((pc & 3) || (pc & 4095) > 4080) return false;
    static thread_local uintptr_t begin = 0, end = 0;
    Dl_info info{};
    if (!dladdr(address, &info) || !info.dli_fname || !info.dli_fbase ||
        !std::string_view(info.dli_fname).ends_with("/libil2cpp.so") ||
        ((pc < begin || pc >= end) && !arm64_get_executable_region(pc, begin, end)) ||
        end - pc < sizeof(words)) return false;
    return calls_safe_read(pc, words, sizeof(words)) && calls_safe_prologue(words, &reason);
}

static bool calls_name_skipped(const char*);
static bool calls_reject(MethodInfo* mi, const std::string& cls, unsigned reason, const std::string& detail, std::string* message = nullptr) {
    char name[512];
    const bool valid = method_metadata_readable(mi) && safe_copy_cstring(mi->name, name, sizeof(name));
    return calls_diagnostics::reject(reason, cls + "::" + (valid ? name : "?"), detail, message);
}

static bool calls_method_allowed(MethodInfo* mi, const std::string& cls, std::string* message = nullptr) {
    auto refuse = [&](unsigned reason, const char* detail) { return calls_reject(mi, cls, reason, detail, message); };
    if (!method_metadata_readable(mi)) return refuse(6, "Unreadable method metadata");
    char name[512];
    if (!safe_copy_cstring(mi->name, name, sizeof(name)) || !name[0]) return refuse(6, "Missing method name");
    if (calls_name_skipped(name)) return refuse(5, "Excluded callback");
    if (name[0] == '.') return refuse(6, "Constructor");
    if (mi->is_generic || mi->is_inflated) return refuse(6, mi->is_generic ? "Generic" : "Inflated");
    if (mi->flags & 0x0400) return refuse(6, "Abstract");
    if (mi->flags & 0x2000) return refuse(6, "P/Invoke");
    if (!mi->methodPointer) return refuse(6, "No native entry");
    if (mi->parameters_count > 16) return refuse(6, "More than 16 parameters");
    return true;
}

static bool calls_hook_method(MethodInfo* mi, const std::string& cls_full, int& out_id, int64_t ignore_until = 0, std::string* message = nullptr, bool native_control = false) {
    out_id = -1;
    auto refuse = [&](unsigned reason, const std::string& detail) { return calls_reject(mi, cls_full, reason, detail, message); };
    if (!mt_pumping() || !BNM::CurrentIl2CppThread()) return refuse(6, "Unity thread unavailable");
    if (!calls_method_allowed(mi, cls_full, message)) return false;
    char method_name[512];
    if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) return refuse(6, "Unreadable name");
    void* addr = (void*)mi->methodPointer;
    {
        std::unique_lock lk(g_call_mtx);
        if (calls_full_locked()) return refuse(10, "Active hook limit");
        auto existing = g_call_by_addr.find(addr);
        if (existing != g_call_by_addr.end()) {
            auto* prior = existing->second;
            if (!prior->dead || prior->method != mi || prior->cls != cls_full || prior->name != method_name) {
                std::string alias = cls_full + "::" + method_name;
                if (prior->method != mi && std::find(prior->aliases.begin(), prior->aliases.end(), alias) == prior->aliases.end())
                    prior->aliases.push_back(std::move(alias));
                return refuse(9, "Address owned by " + prior->cls + "::" + prior->name);
            }

            if (native_control && prior->observation_only) return refuse(3,"Floating-point save frame supports Calls logging only");
            prior->generation.fetch_add(1);
            prior->capture.clear();
            prior->count.store(0);
            prior->stride.store(1);
            prior->filtered.store(0);
            prior->recorded.store(0);
            prior->muted.store(0);
            prior->dropped.store(0);
            prior->ignore_until.store(ignore_until);
            prior->ignored.store(false);
            prior->failures.store(0);
            ++calls_active;
            prior->dead.store(false, std::memory_order_release);
            out_id = prior->id;
            return true;
        }
    }
    uint32_t words[4]{};
    unsigned reason = 4;
    if (mt_owns_hook_target(addr)) return refuse(11, "Tick hook owns address");
    bool observation_only = false;
    if (!calls_safe_entry(addr, words, reason)) {
        observation_only = reason == 3 && calls_capture::saved_register_frame(words);
        if (!observation_only || native_control) {
            ++calls_unsafe;
            if (observation_only) return refuse(3,"Floating-point save frame supports Calls logging only");
            return refuse(reason, reason == 1 ? "Unrecognized frame" : reason == 2 ? "Unsupported instruction in first four words" :
                reason == 3 ? "Unsupported stack or leaf entry" : "Outside readable executable libil2cpp range or misaligned");
        }
    }
    auto entry = std::make_unique<call_entry>();
    entry->observation_only = observation_only;
    entry->ignore_until.store(ignore_until);
    entry->address = addr;
    entry->cls = cls_full;
    entry->name = method_name;
    entry->method = mi;
    entry->is_static = (mi->flags & 0x10) != 0;
    auto* owner=method_owner_class(mi,0);
    if (!class_metadata_readable(owner)) return refuse(6, "Unreadable signature");
    entry->owner=lua_class_full_name(owner);
    if (!type_metadata_readable(mi->return_type)) return refuse(6, "Unreadable signature");
    entry->returns_void=kind_from_type(mi->return_type)==value_kind::nothing;
    if(owner->image && is_readable_bytes(owner->image,sizeof(Il2CppImage)))
        entry->assembly=reflect_safe_string(owner->image->name);
    if(entry->assembly.empty() || entry->owner=="?")
        entry->replay_error="Missing method metadata.";
    if(!entry->is_static && is_unity_object_class(owner)) entry->expected[0]=owner;
    else if(!entry->is_static) entry->replay_error="Unsupported receiver layout.";
#ifndef __aarch64__
    entry->replay_error="Argument recording requires ARM64.";
#endif
    entry->param_count = (int)mi->parameters_count;
    for (int i = 0; i < entry->param_count; i++) {
        const Il2CppType* parameter_type = bnm_method_parameter_type(mi, static_cast<uint32_t>(i));
        if (!type_metadata_readable(parameter_type)) return refuse(6, "Unreadable signature");
        entry->kinds[i] = parameter_type->byref || parameter_type->type == IL2CPP_TYPE_BYREF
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
    if (observation_only) entry->replay_error="This entry supports observation only.";
    journal_scope marker("watch", cls_full + "." + method_name);
    uint32_t current[4]{};
    if (!marker.ok) return refuse(12, "Watch journal blocked or unavailable");
    if (!calls_safe_read((uintptr_t)addr, current, sizeof(current)) ||
        std::memcmp(words, current, sizeof(words))) return refuse(4, "Entry changed");
    if (!native_hook_target_reserve(addr)) return refuse(11, "Native hook conflict");
    call_entry* raw = entry.get();
    {
        std::unique_lock<std::shared_mutex> lk(g_call_mtx);
        raw->id = (int)g_call_entries.size();
        g_call_entries.push_back(std::move(entry));
        g_call_by_addr[addr] = raw;
        ++calls_active;
    }
    int rc = DobbyInstrument(addr, calls_on_enter);
    if (rc != RT_SUCCESS) {
        std::unique_lock<std::shared_mutex> lk(g_call_mtx);
        native_hook_target_release(addr);
        g_call_by_addr.erase(addr);
        --calls_active;
        raw->dead = true;
        return refuse(11, "Instrument failed " + std::to_string(rc));
    }
    const auto installed = ++calls_installed;
    if (installed == 1 || installed % 64 == 0)
        __android_log_print(ANDROID_LOG_INFO, "BNMCalls", "installed=%llu skipped=%llu",
            (unsigned long long)installed, (unsigned long long)calls_unsafe.load());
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
        if (calls_method_allowed(mi, full)) out.push_back({mi, full});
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

static int calls_unwatch(int target_id);
static void calls_target_add(int target_id, int entry_id);

static int calls_new_target(const std::string& label) {
    std::unique_lock lock(g_call_mtx);
    const int id = g_call_next_target++;
    g_call_targets.push_back({id, label, {}});
    return id;
}

static void calls_finish_job(const char* error = nullptr) {
    std::lock_guard lock(g_call_job.mtx);
    g_call_job.running = false;
    if (error) g_call_job.error = error;
}

static void calls_run_watch_job_impl(std::string asm_name, std::string ns, std::string cls_name) {
    il2cpp_thread_scope thread_scope;
    if (!BNM::CurrentIl2CppThread()) return calls_finish_job("IL2CPP unavailable");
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
    if ((int)methods.size() > call_max_assembly_methods) {
        for (size_t i = call_max_assembly_methods; i < methods.size(); ++i)
            calls_reject(methods[i].first, methods[i].second, 10, "Assembly scan limit");
        methods.resize(call_max_assembly_methods);
        std::lock_guard lock(g_call_job.mtx);
        g_call_job.error = "Scan truncated at 40000 candidates";
    }
    {
        std::lock_guard<std::mutex> lk(g_call_job.mtx);
        g_call_job.total = (int)methods.size();
        g_call_job.label = label;
        if (methods.empty()) g_call_job.error = "nothing to hook: class or assembly not found";
    }
    if (methods.empty()) return calls_finish_job();
    std::lock_guard control(calls_control);
    {
        std::lock_guard lock(g_call_job.mtx);
        if (g_call_job.cancel) {
            g_call_job.running = false;
            return;
        }
    }
    const int tid = calls_new_target(label);
    const bool queued = mt_post([methods=std::move(methods), tid, cursor=size_t{}, hooked=0]() mutable {
        std::unique_lock gate(calls_control, std::try_to_lock);
        if (!gate.owns_lock()) return false;
        try {
            bool cancelled;
            {
                std::lock_guard lock(g_call_job.mtx);
                cancelled = g_call_job.cancel;
            }
            {
                std::shared_lock lock(g_call_mtx);
                if (std::none_of(g_call_targets.begin(), g_call_targets.end(), [tid](const auto& target) { return target.id == tid; })) cancelled = true;
            }
            if (!cancelled && cursor < methods.size() && !calls_full()) {
                auto& item = methods[cursor++];
                int id = -1;
                if (calls_hook_method(item.first, item.second, id)) {
                    calls_target_add(tid, id);
                    ++hooked;
                }
            }
            if (!cancelled && calls_full()) {
                for (int n = 0; n < 16 && cursor < methods.size(); ++n, ++cursor)
                    calls_reject(methods[cursor].first, methods[cursor].second, 10, "Active hook limit");
            }
            const bool done = cancelled || cursor == methods.size();
            if (done && !hooked) calls_unwatch(tid);
            std::lock_guard lock(g_call_job.mtx);
            g_call_job.done = done && !cancelled ? (int)methods.size() : (int)cursor;
            g_call_job.hooked = hooked;
            g_call_job.failed = g_call_job.done - hooked;
            g_call_job.running = !done;
            return done;
        } catch (...) {
            calls_unwatch(tid);
            calls_finish_job("Watch interrupted");
            return true;
        }
    }, false);
    if (!queued) {
        calls_unwatch(tid);
        calls_finish_job("Unity queue unavailable");
    }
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



struct scene_watch_state {
    std::atomic<bool> on{false};
    std::atomic<int64_t> ignore_until{0};
    std::atomic<bool> auto_new{true};
    std::atomic<bool> mute_active{false}, preparing{false};
    std::atomic<int> seconds{0};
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

static void calls_unhook_entry(call_entry* e);

static void calls_target_add(int target_id, int entry_id) {
    std::unique_lock<std::shared_mutex> lk(g_call_mtx);
    for (auto& t : g_call_targets)
        if (t.id == target_id) {
            t.entries.push_back(entry_id);
            return;
        }
    if (entry_id >= 0 && size_t(entry_id) < g_call_entries.size()) calls_unhook_entry(g_call_entries[entry_id].get());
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

static void calls_start_scene_watch(bool auto_new, std::string filter, int seconds, bool mute_active) {
    const auto schedule = std::make_shared<calls_capture::scene_schedule>(calls_now_ms(),seconds,mute_active);
    __android_log_print(ANDROID_LOG_INFO, "BNMCalls", "watch limit=%zu ignore=%d auto=%d mute_active=%d",
        calls_capacity.load(), seconds, int(auto_new), int(mute_active));
    g_scene_watch.ignore_until.store(schedule->delay_until);
    g_scene_watch.mute_active.store(mute_active && seconds > 0);
    g_scene_watch.seconds.store(seconds);
    g_scene_watch.preparing.store(true);
    g_scene_watch.matched.store(0);
    g_scene_watch.excluded.store(0);
    int gen = g_scene_watch.generation.fetch_add(1) + 1;
    g_scene_watch.on.store(true);
    g_scene_watch.auto_new.store(auto_new);
    g_scene_watch.classes.store(0);
    g_scene_watch.queued.store(0);
    g_scene_watch.hooked.store(0);
    g_scene_watch.failed.store(0);
    const int tid = calls_new_target(filter.empty() ? "scene components" : "scene: " + filter);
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
        std::unique_lock gate(calls_control, std::try_to_lock);
        if (!gate.owns_lock()) return false;
        if (!g_scene_watch.on.load() || g_scene_watch.generation.load() != gen) return true;
        if (g_call_paused.load()) return false;
        try {
            int64_t now = calls_now_ms();
            if (schedule->waiting(now)) return false;
            if (schedule->initial && schedule->delay_until) {
                __android_log_print(ANDROID_LOG_INFO,"BNMCalls","delay finished, starting scene scan");
                schedule->delay_until = 0;
            }
            if (!schedule->initial && now < g_scene_watch.ignore_until.load()) return false;
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds(900);
            auto& w = *work;
            if (!w.scan.handle && w.cursor == w.fresh.size() && w.buckets.empty()) {
                if (*last_scan >= 0 && (!auto_new || now - *last_scan < 1500)) return !auto_new;
                *last_scan = now;
                if (calls_full()) {
                    g_scene_watch.preparing.store(false);
                    return !auto_new;
                }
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
                auto* next_class = w.fresh[w.cursor++];
                if (!class_metadata_readable(next_class)) continue;
                Class cls(next_class);
                std::vector<candidate> found;
                calls_collect_class(cls, found, &filter);
                if (found.empty()) continue;
                ++g_scene_watch.matched;
                std::deque<candidate> normal, accessors;
                for (auto& f : found) {
                    int priority = scene_method_priority(f.first);
                    if (priority == 2) { calls_reject(f.first, f.second, 7, "Scene lifecycle excluded"); ++g_scene_watch.excluded; continue; }
                    (priority ? accessors : normal).push_back(std::move(f));
                }
                while (!accessors.empty()) {
                    normal.push_back(std::move(accessors.front()));
                    accessors.pop_front();
                }
                w.remaining += (int)normal.size();
                if (!normal.empty()) w.buckets.push_back(std::move(normal));
            }
            unsigned installs = 0;
            while (!w.buckets.empty()) {
                if (installs >= 4 || std::chrono::steady_clock::now() >= deadline) break;
                auto& bucket = w.buckets.front();
                if (g_scene_watch.generation.load() != gen) return true;
                if (calls_full()) {
                    calls_reject(bucket.front().first, bucket.front().second, 10, "Active hook limit");
                    bucket.pop_front();
                    --w.remaining;
                    ++g_scene_watch.failed;
                    if (bucket.empty()) w.buckets.pop_front();
                    continue;
                }
                auto item = std::move(bucket.front());
                bucket.pop_front();
                --w.remaining;
                if (!bucket.empty()) w.buckets.push_back(std::move(bucket));
                w.buckets.pop_front();
                int id = -1;
                ++installs;
                bool ok = false;
                try {
                    ok = calls_hook_method(item.first, item.second, id, schedule->entry_timer());
                } catch (...) {
                    ok = false;
                }
                if (ok) {
                    g_scene_watch.hooked.fetch_add(1);
                    calls_target_add(tid, id);
                    break;
                } else {
                    g_scene_watch.failed.fetch_add(1);
                }
            }
            g_scene_watch.queued.store(w.remaining);
            if (w.buckets.empty()) {
                *last_scan = calls_now_ms();
                if (schedule->initial) {
                    const auto until = schedule->finish_setup(*last_scan);
                    if (until) {
                        std::shared_lock lock(g_call_mtx);
                        for (const auto& target : g_call_targets) {
                            if (target.id != tid) continue;
                            for (int id : target.entries) {
                                if (id < 0 || size_t(id) >= g_call_entries.size()) continue;
                                auto& entry = *g_call_entries[id];
                                int64_t pending = -1;
                                if (!entry.dead) entry.ignore_until.compare_exchange_strong(pending,until);
                            }
                        }
                    }
                    g_scene_watch.ignore_until.store(until);
                    g_scene_watch.preparing.store(false);
                    __android_log_print(ANDROID_LOG_INFO,"BNMCalls","scene ready hooked=%d failed=%d sample_ms=%lld",
                        g_scene_watch.hooked.load(),g_scene_watch.failed.load(),(long long)schedule->sample_ms);
                }
                if (!auto_new) return true;
            }
            return false;
        } catch (...) {
            g_scene_watch.on.store(false);
            g_scene_watch.target_id.store(0);
            g_scene_watch.queued.store(0);
            ++g_scene_watch.failed;
            calls_capacity.store(64);
            calls_unwatch(tid);
            return true;
        }
    }, false);
    if (!queued) {
        calls_capacity.store(64);
        g_scene_watch.on.store(false);
        g_scene_watch.failed.store(1);
        calls_unwatch(tid);
        g_scene_watch.target_id.store(0);
    }
}

static void calls_stop_scene_watch() {
    calls_capacity.store(64);
    g_scene_watch.on.store(false);
    g_scene_watch.generation.fetch_add(1);
    int tid = g_scene_watch.target_id.exchange(0);
    if (tid > 0) calls_unwatch(tid);
}

static void calls_unhook_entry(call_entry* e) {
    if (!e || e->dead) return;
    e->generation.fetch_add(1);
    e->ignored.store(true);
    --calls_active;
    e->dead = true;
}

static int calls_unwatch(int target_id) {
    {
        std::lock_guard lock(native_debug.mutex);
        if (!target_id || native_debug.target == target_id) {
            native_debug.pc = 0;
            native_debug.target = -1;
            native_debug.armed = false;
            native_debug.resume = true;
            native_debug.sample.dirty = 0;
            native_debug.changed.notify_all();
        }
    }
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

static void calls_reply(httplib::Response& res, const nlohmann::json& j, int status = 200) {
    res.status = status;
    res.set_content(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
}

static nlohmann::json calls_capture_counts() {
    uint64_t hits = 0, recorded = 0, muted = 0, dropped = 0;
    size_t live = 0, ignored = 0;
    for (const auto& entry : g_call_entries) {
        if (entry->dead.load()) continue;
        ++live;
        if (entry->ignored.load()) ++ignored;
        hits += entry->count.load();
        recorded += entry->recorded.load();
        muted += entry->muted.load();
        dropped += entry->dropped.load();
    }
    return {{"hooked",live},{"ignored",ignored},{"hits",hits},{"recorded",recorded},
        {"muted",muted},{"dropped",dropped},{"occupied",g_call_by_addr.size()}};
}

struct calls_log_snapshot {
    uint64_t generation, cleared_through, latest, oldest;
    size_t retained;
};

static calls_log_snapshot calls_log_capture() noexcept {
    return {g_call_clear_generation,g_call_cleared_through,g_call_seq,
        g_call_log.empty()?0:g_call_log.front().seq,g_call_log.size()};
}

static nlohmann::json calls_log_metadata(const calls_log_snapshot& snapshot) {
    return {{"session",calls_session},{"generation",snapshot.generation},
        {"cleared_through",snapshot.cleared_through},{"latest",snapshot.latest},
        {"retained",snapshot.retained},{"oldest",snapshot.oldest}};
}

static void register_calls_routes(httplib::Server& svr) {
    svr.Get("/api/calls/reasons", +[](const httplib::Request& req, httplib::Response& res) {
        calls_reply(res, calls_diagnostics::snapshot(req.get_param_value("q").substr(0,128),
            strtoull(req.get_param_value("offset").c_str(), nullptr, 10), true, req.get_param_value("export") == "1" ? 4096 : 100));
    });
    svr.Get("/api/calls/status", +[](const httplib::Request&, httplib::Response& res) {
        nlohmann::json j;
        nlohmann::json targets = nlohmann::json::array();
        {
            std::shared_lock<std::shared_mutex> lk(g_call_mtx);
            j = calls_capture_counts();
            for (auto& t : g_call_targets) {
                nlohmann::json item;
                item["id"] = t.id;
                item["label"] = t.label;
                item["count"] = t.entries.size();
                targets.push_back(item);
            }
        }
        j["reasons"] = calls_diagnostics::snapshot({}, 0, false);
        j["throttled"] = calls_throttled.load();
        j["callback_errors"] = g_call_callback_errors.load();
        j["busy"] = call_busy.load();
        j["reentered"] = call_reentered.load();
        j["capacity"] = calls_capacity.load();
        j["unsafe_skipped"] = calls_unsafe.load();
        j["installed"] = calls_installed.load();
        {
            nlohmann::json sc;
            sc["on"] = g_scene_watch.on.load();
            sc["auto"] = g_scene_watch.auto_new.load();
            sc["classes"] = g_scene_watch.classes.load();
            sc["matched"] = g_scene_watch.matched.load();
            sc["excluded"] = g_scene_watch.excluded.load();
            sc["queued"] = g_scene_watch.queued.load();
            sc["preparing"] = g_scene_watch.on.load() && g_scene_watch.preparing.load();
            sc["mute_active"] = g_scene_watch.mute_active.load();
            sc["ignore_seconds"] = g_scene_watch.seconds.load();
            sc["ignore_left"] = g_scene_watch.on.load() ? std::max<int64_t>(0, (g_scene_watch.ignore_until.load() - calls_now_ms() + 999) / 1000) : 0;
            sc["hooked"] = g_scene_watch.hooked.load();
            sc["failed"] = g_scene_watch.failed.load();
            sc["main_thread"] = g_mt_ready.load();
            std::lock_guard status_lock(g_mt_install_mtx);
            sc["main_thread_hook"] = g_mt_hooked_name;
            sc["main_thread_error"] = g_mt_error;
            j["scene"] = sc;
        }
        j["targets"] = targets;
        j["paused"] = g_call_paused.load();
        j["limit"] = g_call_rate_limit.load();
        j["total_limit"] = calls_total_limit.load();
        j["max_log"] = g_call_max_log.load();
        calls_log_snapshot snapshot{};
        {
            std::lock_guard<std::mutex> lk(g_call_log_mtx);
            snapshot = calls_log_capture();
        }
        j.update(calls_log_metadata(snapshot));
        j["seq"] = snapshot.latest;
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

    svr.Get("/api/calls/log", +[](const httplib::Request& req, httplib::Response& res) {
        const bool compact = req.get_param_value("compact") == "1";
        nlohmann::json methods = nlohmann::json::object();
        uint64_t since = strtoull(req.get_param_value("since").c_str(), nullptr, 10);
        std::vector<call_record> batch;
        uint64_t last = 0;
        calls_log_snapshot snapshot{};
        {
            std::lock_guard<std::mutex> lk(g_call_log_mtx);
            snapshot = calls_log_capture();
            last = snapshot.latest;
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
                        meta["address"]=arm64_hex((uintptr_t)e->address);
                        { std::shared_lock lock(g_call_mtx); meta["aliases"]=e->aliases; }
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
        auto j = calls_log_metadata(snapshot);
        j["items"] = std::move(items);
        if (compact) j["methods"] = std::move(methods);
        j["seq"] = batch.empty() ? last : batch.back().seq;
        j["latest"] = last;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/watch_method", +[](const httplib::Request& req, httplib::Response& res) {
        const auto epoch = calls_stop_epoch.load();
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
        std::vector<MethodInfo*> matches;
        for (auto& m : cls.GetMethods(false)) {
            MethodInfo* mi = m.GetInfo();
            if (!method_metadata_readable(mi)) continue;
            char method_name[512];
            if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) continue;
            if (wanted ? (symbol_strip((uintptr_t)mi->methodPointer) != wanted) : name != method_name) continue;
            matches.push_back(mi);
        }
        if (matches.empty()) {
            j["error"] = "method not found";
            calls_reply(res, j, 404);
            return;
        }
        if (matches.size() != 1) {
            for (auto* mi : matches) calls_reject(mi, cls_full, wanted ? 9 : 6, wanted ? "Shared address" : "Choose overload");
            calls_reply(res, {{"error",wanted ? "N9 Shared address" : "N6 Choose an overload"}}, 409);
            return;
        }
        const int tid = calls_new_target(cls_full + "::" + reflect_safe_string(matches.front()->name));
        std::string result;
        bool ok = mt_call_string([mi=matches.front(),cls_full,epoch,tid]() -> std::string {
            std::unique_lock gate(calls_control, std::try_to_lock);
            if (!gate.owns_lock() || epoch != calls_stop_epoch.load()) return {};
            int id = -1;
            std::string message;
            if (!calls_hook_method(mi, cls_full, id, 0, &message)) return message;
            calls_target_add(tid, id);
            return std::to_string(id);
        }, result, 5000);
        if (!ok || result.empty() || result.front() == 'N') {
            calls_unwatch(tid);
            calls_reply(res, {{"error",ok && !result.empty() ? result : "Unity queue unavailable or watch cancelled"}},409);
            return;
        }
        j["target"] = tid;
        j["m"] = std::stoi(result);
        j["ok"] = true;
        calls_reply(res, j);
    });

    svr.Get("/api/calls/callers", +[](const httplib::Request& req, httplib::Response& res) {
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

    svr.Post("/api/calls/unwatch_method", +[](const httplib::Request& req, httplib::Response& res) {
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

    svr.Post("/api/calls/mode", +[](const httplib::Request& req, httplib::Response& res) {
        auto body = nlohmann::json::parse(req.body, nullptr, false);
        if (!body.is_object() || !body["id"].is_number_unsigned() || !body["stride"].is_number_unsigned() ||
            body["stride"].get<uint64_t>() > 100000) return calls_reply(res, {{"error","Expected id and stride 0..100000"}},400);
        const auto id = body["id"].get<uint64_t>();
        std::shared_lock lock(g_call_mtx);
        if (id >= g_call_entries.size() || g_call_entries[id]->dead) return calls_reply(res, {{"error","Inactive method"}},404);
        g_call_entries[id]->stride.store(body["stride"].get<int>());
        calls_reply(res, {{"ok",true}});
    });

    svr.Get("/api/calls/methods", +[](const httplib::Request&, httplib::Response& res) {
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
                item["address"] = arm64_hex((uintptr_t)e->address);
                item["aliases"] = e->aliases;
                item["st"] = e->is_static;
                item["n"] = e->count.load();
                item["recorded"] = e->recorded.load();
                item["filtered"] = e->filtered.load();
                item["stride"] = e->stride.load();
                item["muted"] = e->muted.load();
                item["failures"] = e->failures.load();
                item["d"] = e->dropped.load();
                item["observation_only"] = e->observation_only;
                item["method_limit"] = e->capture.method_drops.load();
                item["global_limit"] = e->capture.global_drops.load();
                item["lock_busy"] = e->capture.lock_drops.load();
                item["slow"] = e->capture.slow_drops.load();
                item["errors"] = e->capture.errors.load();
                item["last_seq"] = e->capture.last_seq.load();
                item["last_hit_ms"] = e->capture.last_hit_ms.load();
                item["last_thread"] = e->capture.last_thread.load();
                item["ignored_hits"] = e->capture.ignored.load();
                item["paused_hits"] = e->capture.paused.load();
                item["stale_hits"] = e->capture.stale.load();
                item["i"] = e->ignored.load();
                char addr_buf[24];
                snprintf(addr_buf, sizeof(addr_buf), "%llX", (unsigned long long)symbol_strip((uintptr_t)e->address));
                item["a"] = addr_buf;
                list.push_back(item);
            }
        }
        nlohmann::json j;
        j["methods"] = std::move(list);
        j["total"] = rows.size();
        {
            std::lock_guard lock(g_call_log_mtx);
            j.update(calls_log_metadata(calls_log_capture()));
        }
        calls_reply(res, j);
    });

    svr.Post("/api/calls/watch", +[](const httplib::Request& req, httplib::Response& res) {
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

    svr.Post("/api/calls/scene", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        std::lock_guard control(calls_control);
        bool on = true;
        bool auto_new = true;
        if (body.is_object()) {
            if (body.contains("on") && body["on"].is_boolean()) on = body["on"].get<bool>();
            if (body.contains("auto") && body["auto"].is_boolean()) auto_new = body["auto"].get<bool>();
        }
        if (on) {
            const auto capacity = body.is_object() && body.contains("capacity") ? body["capacity"] : nlohmann::json(64);
            if (!capacity.is_number_integer() || capacity < 0 || capacity > 9007199254740991ULL) {
                calls_reply(res, {{"ok",false},{"error","Invalid watch limit"}}, 400);
                return;
            }
            const auto seconds = body.is_object() && body.contains("ignore_seconds") ? body["ignore_seconds"] : nlohmann::json(0);
            if (!seconds.is_number_integer() || seconds < 0 || seconds > 86400) {
                calls_reply(res, {{"ok",false},{"error","Invalid ignore duration"}}, 400);
                return;
            }
            if (body.is_object() && body.contains("mute_active") && !body["mute_active"].is_boolean()) {
                calls_reply(res, {{"ok",false},{"error","Invalid mute mode"}}, 400);
                return;
            }
            const bool mute_active = body.is_object() && body.value("mute_active",false);
            if (g_scene_watch.on.load()) calls_stop_scene_watch();
            calls_capacity.store(capacity.get<size_t>());
            std::string filter;
            if (body.is_object() && body.contains("classes") && body["classes"].is_string())
                filter = body["classes"].get<std::string>().substr(0,512);
            calls_start_scene_watch(auto_new,filter,seconds.get<int>(),mute_active);
        } else {
            calls_stop_scene_watch();
        }
        nlohmann::json j;
        j["ok"] = true;
        j["on"] = g_scene_watch.on.load();
        calls_reply(res, j);
    });

    svr.Post("/api/calls/cancel", +[](const httplib::Request&, httplib::Response& res) {
        {
            std::lock_guard<std::mutex> lk(g_call_job.mtx);
            g_call_job.cancel = true;
        }
        nlohmann::json j;
        j["ok"] = true;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/unwatch", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        std::lock_guard control(calls_control);
        int target = 0;
        if (body.is_object() && body.contains("target") && body["target"].is_number_integer()) target = body["target"].get<int>();
        nlohmann::json j;
        if (target == 0) {
            ++calls_stop_epoch;
            std::lock_guard lock(g_call_job.mtx);
            g_call_job.cancel = true;
        }
        if (target == 0 || target == g_scene_watch.target_id.load()) {
            calls_capacity.store(64);
            g_scene_watch.on.store(false);
            g_scene_watch.generation.fetch_add(1);
            g_scene_watch.target_id.store(0);
        }
        j["ok"] = true;
        j["removed"] = calls_unwatch(target);
        calls_reply(res, j);
    });

    svr.Post("/api/calls/ignore", +[](const httplib::Request& req, httplib::Response& res) {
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
                    g_call_entries[id]->ignore_until.store(0);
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
                e->ignore_until.store(0);
                e->ignored.store(ignored);
                changed++;
            }
        }
        if (body.contains("all") && body["all"].is_boolean() && body["all"].get<bool>()) {
            for (auto& e : g_call_entries) {
                if (e->dead) continue;
                e->ignore_until.store(0);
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

    svr.Post("/api/calls/pause", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        if (body.is_object() && body.contains("paused") && body["paused"].is_boolean()) g_call_paused.store(body["paused"].get<bool>());
        nlohmann::json j;
        j["ok"] = true;
        j["paused"] = g_call_paused.load();
        calls_reply(res, j);
    });

    svr.Post("/api/calls/clear", +[](const httplib::Request&, httplib::Response& res) {
        calls_log_snapshot snapshot{};
        {
            std::lock_guard<std::mutex> lk(g_call_log_mtx);
            g_call_log.clear();
            ++g_call_clear_generation;
            g_call_cleared_through = g_call_seq;
            snapshot = calls_log_capture();
            calls_diagnostics::clear();
            calls_next_us.store(0);
            calls_throttled.store(0);
            call_busy.store(0);
            call_reentered.store(0);
        }
        {
            std::shared_lock<std::shared_mutex> lk(g_call_mtx);
            for (auto& e : g_call_entries) {
                e->capture.clear();
                e->count.store(0);
                e->filtered.store(0);
                e->dropped.store(0);
                e->recorded.store(0);
                e->muted.store(0);
            }
        }
        auto j = calls_log_metadata(snapshot);
        j["seq"] = snapshot.latest;
        j["ok"] = true;
        calls_reply(res, j);
    });

    svr.Post("/api/calls/config", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body = nlohmann::json::parse(req.body, nullptr, false);
        if (body.is_object()) {
            if (body.contains("limit") && body["limit"].is_number_integer()) {
                auto rate = std::clamp(body["limit"].get<int>(),0,100000);
                if (g_call_rate_limit.exchange(rate) != rate) {
                    std::shared_lock lock(g_call_mtx);
                    for (auto& entry : g_call_entries) entry->capture.next_us.store(0);
                }
            }
            if (body.contains("total_limit") && body["total_limit"].is_number_integer()) {
                const auto total = std::clamp(body["total_limit"].get<int>(),0,100000);
                if (calls_total_limit.exchange(total) != total) calls_next_us.store(0);
            }
            if (body.contains("max_log") && body["max_log"].is_number_integer()) {
                const auto cap = size_t(std::clamp(body["max_log"].get<int>(),100,50000));
                std::lock_guard lock(g_call_log_mtx);
                g_call_max_log.store(cap);
                while (g_call_log.size() > cap) { ++calls_diagnostics::lost[4]; g_call_log.pop_front(); }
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
