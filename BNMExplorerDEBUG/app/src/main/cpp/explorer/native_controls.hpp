static bool native_number(std::string text, uint64_t& value) {
    int base = text.starts_with("0x") ? 16 : 10;
    if (base == 16) text.erase(0,2);
    auto end = text.data()+text.size();
    auto parsed = std::from_chars(text.data(),end,value,base);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

static nlohmann::json native_state() {
    native_sample hit;
    nlohmann::json out;
    {
        std::lock_guard lock(native_debug.mutex);
        hit = native_debug.sample;
        out = {{"ok",true},{"entry",arm64_hex(native_debug.pc.load())},{"paused",native_debug.paused && !native_debug.resume},
               {"main_refused",native_debug.main_refused},{"armed",native_debug.armed},{"serial",hit.serial}};
    }
    if (!hit.pc) return out;
    out["address"] = arm64_hex(hit.pc);
    out["tid"] = hit.tid;
    out["editable"] = hit.editable;
    for (int i=0;i<32;++i) {
        out["registers"][i==31 ? "sp" : "x"+std::to_string(i)] = arm64_hex(hit.regs[i]);
        out["vectors"]["q"+std::to_string(i)] = arm64_hex(hit.vectors[2*i+1])+" "+arm64_hex(hit.vectors[2*i]);
    }
    out["registers"]["nzcv"] = arm64_hex(hit.flags);
    out["registers"]["fpcr"] = arm64_hex(uint32_t(hit.fpcr));
    out["registers"]["fpsr"] = arm64_hex(hit.fpcr >> 32);
    for (int i=0;i<hit.depth;++i) out["frames"].push_back(arm64_hex(hit.frames[i])+" "+symbols_describe(hit.frames[i]));
    for (int i=0;i<hit.slots;++i) out["registers"]["sp+"+std::to_string(i*8)] = arm64_hex(hit.stack[i]);
    return out;
}

static nlohmann::json native_control(const std::string& action,const std::string& address,const std::string& value,bool confirm_main = false) {
    if (action == "state") return native_state();
    if (action == "stop") {
        std::lock_guard gate(calls_control);
        int target;
        {
            std::lock_guard lock(native_debug.mutex);
            target = native_debug.target;
        }
        if (target > 0) calls_unwatch(target);
        return {{"ok",true}};
    }
    if (action == "resume" || action == "set") {
        std::lock_guard lock(native_debug.mutex);
        auto& hit = native_debug.sample;
        if (!native_debug.paused || native_debug.resume || address != std::to_string(hit.serial)) return {{"error","Pause expired"}};
        if (action == "resume") {
            native_debug.resume = true;
            native_debug.changed.notify_all();
        } else {
            auto split = value.find('=');
            uint64_t slot, number;
            if (split == std::string::npos || !native_number(value.substr(0,split),slot) || slot >= 17 ||
                !(hit.editable & (1u<<slot)) || !native_number(value.substr(split+1),number))
                return {{"error","Choose an integer argument and enter an unsigned decimal or hex value"}};
            if (slot < 8) hit.regs[slot] = number;
            else hit.stack[slot-8] = number;
            hit.dirty |= 1u<<slot;
        }
        return {{"ok",true}};
    }
    if (action != "hook" && action != "pause") return {{"error","Unknown debug action"}};
    uint64_t reg = 0, expected = 0;
    auto split = value.find("==");
    if (!value.empty() && (!value.starts_with("x") || split == std::string::npos ||
        !native_number(value.substr(1,split-1),reg) || reg > 28 || !native_number(value.substr(split+2),expected)))
        return {{"error","Condition format: x1==0x10"}};
    auto info = native_query(address,"resolve",0);
    if (!info.contains("address")) return info;
    uintptr_t pc = std::stoull(info["address"].get<std::string>(),nullptr,16);
    auto symbol = symbols_find(pc);
    if (!symbol || symbol->address != pc) return {{"error","Select a method entry"}};
    auto configure = [=](int target) {
        native_debug.target = target;
        native_debug.condition = value.empty() ? -1 : int(reg);
        native_debug.expected = expected;
        native_debug.armed = action == "pause";
        native_debug.allow_main = confirm_main;
        native_debug.main_refused = false;
        native_debug.pc = pc;
    };
    {
        std::lock_guard lock(native_debug.mutex);
        if (native_debug.paused) return {{"error","Resume first"}};
        if (native_debug.pc == pc) {
            configure(native_debug.target);
            return {{"ok",true}};
        }
        if (native_debug.pc) return {{"error","Stop the current trace first"}};
    }
    std::string result;
    auto epoch = calls_stop_epoch.load();
    bool ok = mt_call_string([=]() -> std::string {
        std::unique_lock gate(calls_control,std::try_to_lock);
        if (!gate || calls_stop_epoch != epoch || native_debug.pc) return "Watch busy or cancelled";
        auto method = symbol->method;
        if (!method_metadata_readable(method)) return "Unreadable method";
        int id = -1;
        std::string error;
        if (!calls_hook_method(method,symbol_class_name(bnm_method_class(method)),id,0,&error,true))
            return error.empty() ? "Unsupported method" : error;
        int target = calls_new_target("Native "+symbols_describe(pc));
        calls_target_add(target,id);
        std::lock_guard lock(native_debug.mutex);
        native_debug.sample = {};
        configure(target);
        return "ok";
    },result,5000);
    if (!ok || result != "ok") return {{"error",result.empty() ? "Unity queue unavailable" : result}};
    return {{"ok",true}};
}
