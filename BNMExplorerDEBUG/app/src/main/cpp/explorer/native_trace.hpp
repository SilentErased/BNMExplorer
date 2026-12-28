struct native_sample {
    uintptr_t pc{}, regs[32]{}, frames[12]{}, stack[9]{}, vectors[64]{}, flags{}, fpcr{};
    uint64_t serial{};
    int tid{}, depth{}, slots{};
    unsigned editable{}, dirty{};
};
static struct native_session {
    std::mutex mutex;
    std::condition_variable changed;
    std::atomic<uintptr_t> pc{};
    uint64_t sequence{}, expected{};
    int64_t last_sample{};
    int condition = -1, target = -1;
    bool armed{}, paused{}, resume{}, allow_main{}, main_refused{};
    native_sample sample;
} native_debug;

static void native_hit(call_entry* entry, DobbyRegisterContext* ctx) {
#if defined(__aarch64__)
    auto pc = uintptr_t(entry->address);
    if (native_debug.pc.load(std::memory_order_relaxed) != pc || native_guard::server_thread) return;
    std::unique_lock lock(native_debug.mutex,std::try_to_lock);
    if (!lock || native_debug.pc != pc || native_debug.paused ||
        (native_debug.condition >= 0 && ctx->general.x[native_debug.condition] != native_debug.expected)) return;
    auto now = calls_now_ms();
    if (!native_debug.armed && now-native_debug.last_sample < 16) return;
    native_debug.last_sample = now;
    auto& hit = native_debug.sample;
    hit = {};
    hit.pc = pc;
    hit.serial = ++native_debug.sequence;
    hit.tid = syscall(SYS_gettid);
    memcpy(hit.regs,ctx->general.x,sizeof(ctx->general.x));
    hit.regs[29] = ctx->fp;
    hit.regs[30] = ctx->lr;
    hit.regs[31] = ctx->sp;
    hit.flags = ctx->dmmpy_0;
    hit.fpcr = ctx->dmmpy_1;
    memcpy(hit.vectors,ctx->floating.q,sizeof(hit.vectors));
    hit.frames[hit.depth++] = symbol_strip(ctx->lr);
    uintptr_t frame = ctx->fp, pair[2];
    while (hit.depth < 12 && !(frame & 15) && frame >= ctx->sp && frame-ctx->sp < 1048576 &&
           calls_safe_read(frame,pair,sizeof(pair)) && pair[1]) {
        hit.frames[hit.depth++] = symbol_strip(pair[1]);
        if (pair[0] <= frame) break;
        frame = pair[0];
    }
    int first = entry->is_static ? 0 : 1;
    for (int i=0;i<entry->param_count;++i) {
        auto kind = entry->kinds[i];
        if (kind < value_kind::boolean || kind > value_kind::uint64) break;
        int slot = first+i;
        if (slot >= 8) {
            if (!calls_safe_read(ctx->sp+8*(slot-8),hit.stack+slot-8,8)) break;
            ++hit.slots;
        }
        hit.editable |= 1u << slot;
    }
    if (!native_debug.armed) return;
    native_debug.armed = false;
    const bool main = mt_on_main_thread();
    if (main && !native_debug.allow_main) {
        native_debug.main_refused = true;
        return;
    }
    struct pause_scope {
        bool active;
        ~pause_scope() { if (active) native_guard::unity_paused.store(false,std::memory_order_release); }
    } scope{main};
    if (main) native_guard::unity_paused.store(true,std::memory_order_release);
    native_debug.resume = false;
    native_debug.paused = true;
    auto serial = hit.serial;
    native_debug.changed.wait_for(lock,std::chrono::seconds(3),[&]{
        return native_debug.resume || hit.serial != serial;
    });
    if (serial != hit.serial) return;
    native_debug.paused = false;
    for (int i=0;i<8;++i) if (hit.dirty & (1u<<i)) ctx->general.x[i] = hit.regs[i];
    for (int i=0;i<hit.slots;++i) if (hit.dirty & (256u<<i)) memcpy(reinterpret_cast<void*>(ctx->sp+8*i),hit.stack+i,8);
#endif
}
