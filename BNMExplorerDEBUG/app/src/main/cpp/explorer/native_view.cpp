#include "native_view.hpp"
#include "arm64_decode.hpp"
#include <charconv>
#include <dlfcn.h>
#include <link.h>
#include <mutex>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

namespace native_view {
using namespace arm64_decode;
using json = nlohmann::json;

static uintptr_t module_base() {
    uintptr_t base = 0;
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* data) {
        if (!info->dlpi_name || !std::string_view(info->dlpi_name).ends_with("/libil2cpp.so")) return 0;
        *static_cast<uintptr_t*>(data) = info->dlpi_addr;
        return 1;
    }, &base);
    return base;
}

static size_t upper(source s, uintptr_t pc) {
    size_t left = 0, right = s.size;
    while (left < right) {
        auto middle = left + (right - left) / 2;
        if (s.address(middle) <= pc) left = middle + 1;
        else right = middle;
    }
    return left;
}

static std::string bytes(uint32_t word) {
    char out[12];
    snprintf(out,sizeof(out),"%02X %02X %02X %02X", word & 255, (word >> 8) & 255, (word >> 16) & 255, word >> 24);
    return out;
}

static bool in_module(uintptr_t pc, uintptr_t base) {
    Dl_info info{};
    return pc >= base && dladdr(reinterpret_cast<const void*>(pc), &info) && uintptr_t(info.dli_fbase) == base;
}

struct patch_record {
    uintptr_t address;
    uintptr_t entry;
    std::vector<uint32_t> original;
    std::vector<uint32_t> patched;
};

static std::mutex patch_mutex;
static std::vector<patch_record> patch_records;

static bool parse_words(const std::string& value, std::vector<uint32_t>& words) {
    if (value == "nop") words = {0xD503201F};
    else if (value == "ret") words = {0xD65F03C0};
    else if (value == "true") words = {0x52800020, 0xD65F03C0};
    else if (value == "false") words = {0x52800000, 0xD65F03C0};
    else {
        std::string digits;
        for (char c : value) {
            if (c == ' ') continue;
            if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
            digits += c;
        }
        if (digits.empty() || digits.size() % 8 || digits.size() > 64) return false;
        for (size_t i = 0; i < digits.size(); i += 8) {
            uint32_t word = 0;
            for (size_t byte = 0; byte < 4; ++byte)
                word |= static_cast<uint32_t>(std::stoul(digits.substr(i + byte * 2, 2), nullptr, 16)) << (byte * 8);
            words.push_back(word);
        }
    }
    return true;
}

static int page_protection(uintptr_t start, uintptr_t end) {
    FILE* maps = fopen("/proc/self/maps", "r");
    if (!maps) return -1;
    char line[512];
    int result = -1;
    while (fgets(line, sizeof(line), maps)) {
        unsigned long long from = 0, to = 0;
        char flags[5] = {};
        if (sscanf(line, "%llx-%llx %4s", &from, &to, flags) != 3 || start < from || end > to) continue;
        result = (flags[0] == 'r' ? PROT_READ : 0) | (flags[1] == 'w' ? PROT_WRITE : 0) | (flags[2] == 'x' ? PROT_EXEC : 0);
        break;
    }
    fclose(maps);
    return result;
}

static bool write_words(uintptr_t address, const std::vector<uint32_t>& words) {
    auto page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    auto end = address + words.size() * 4;
    auto start = address & ~(page - 1);
    auto span = ((end + page - 1) & ~(page - 1)) - start;
    int protection = page_protection(start, start + span);
    if (protection < 0 || mprotect(reinterpret_cast<void*>(start), span, protection | PROT_WRITE)) return false;
    for (size_t i = 0; i < words.size(); ++i)
        __atomic_store_n(reinterpret_cast<uint32_t*>(address + i * 4), words[i], __ATOMIC_SEQ_CST);
    mprotect(reinterpret_cast<void*>(start), span, protection);
    __builtin___clear_cache(reinterpret_cast<char*>(address), reinterpret_cast<char*>(end));
    return true;
}

static bool entry_in_use(uintptr_t entry) {
    for (auto& record : patch_records)
        if (record.entry == entry) return true;
    return false;
}

static json apply_patch(const std::string& address, const std::string& value, source s) {
    std::vector<uint32_t> words;
    if (!parse_words(value, words)) return {{"error","Use nop, ret, true, false or whole 4 byte words in hex"}};
    auto info = query(address, "resolve", 0, s);
    if (info.contains("error") || info.contains("pending")) return info;
    uintptr_t pc = std::stoull(info.at("address").get<std::string>(), nullptr, 16);
    uintptr_t entry = pc - std::stoull(info.at("delta").get<std::string>(), nullptr, 16);
    auto size = words.size() * 4;
    auto next = upper(s, pc);
    uintptr_t start = 0, stop = 0;
    if (!s.region(pc, start, stop) || pc + size > stop || (next < s.size && pc + size > s.address(next)))
        return {{"error","Patch does not fit inside this method"}};
    patch_record* existing = nullptr;
    for (auto& record : patch_records) {
        if (record.address == pc && record.patched.size() == words.size()) existing = &record;
        else if (pc < record.address + record.patched.size() * 4 && record.address < pc + size)
            return {{"error","Overlaps another patch. Restore it first."}};
    }
    std::vector<uint32_t> original(words.size());
    if (!s.read(pc, original.data(), size)) return {{"error","Unable to read the original bytes"}};
    bool claimed = !entry_in_use(entry);
    if (claimed && s.claim && !s.claim(entry)) return {{"error","A hook already uses this method"}};
    if (!write_words(pc, words)) {
        if (claimed && s.release) s.release(entry);
        return {{"error","Unable to write code memory"}};
    }
    if (existing) existing->patched = words;
    else patch_records.push_back({pc, entry, original, words});
    return {{"ok",true},{"address",arm64_hex(pc)},{"name",info.at("name")}};
}

static json restore_patch(const std::string& address, source s) {
    uintptr_t pc = 0;
    if (address != "all") {
        auto info = query(address, "resolve", 0, s);
        if (info.contains("error") || info.contains("pending")) return info;
        pc = std::stoull(info.at("address").get<std::string>(), nullptr, 16);
    }
    size_t restored = 0;
    for (auto i = patch_records.size(); i-- > 0;) {
        if (pc && patch_records[i].address != pc) continue;
        if (!write_words(patch_records[i].address, patch_records[i].original)) continue;
        auto entry = patch_records[i].entry;
        patch_records.erase(patch_records.begin() + static_cast<std::ptrdiff_t>(i));
        if (!entry_in_use(entry) && s.release) s.release(entry);
        ++restored;
    }
    if (!restored) return {{"error","No patch at this address"}};
    return {{"ok",true},{"restored",restored}};
}

json edit(const std::string& action, const std::string& address, const std::string& value, source s) {
    std::lock_guard<std::mutex> lock(patch_mutex);
    if (action == "patch") return apply_patch(address, value, s);
    if (action == "restore") return restore_patch(address, s);
    json items = json::array();
    auto base = module_base();
    for (auto& record : patch_records)
        items.push_back({{"address",arm64_hex(record.address)},{"offset",arm64_hex(record.address - base)},{"size",record.patched.size() * 4}});
    return {{"items",items}};
}

static uintptr_t address_pair(uint32_t prior, const arm64_instruction& ins) {
    if (ins.opcode != arm64_opcode::add_imm || !ins.is_64 || ins.set_flags || ins.rn==31 ||
        (prior & 0x9f000000u)!=0x90000000u || (prior & 31)!=ins.rn) return 0;
    return arm64_decode_instruction(prior,ins.address-4).target + ins.immediate;
}

json query(std::string text, const std::string& action, size_t offset, source s) {
    if (text.size() > 512 || (!s.size)) return {{"error","Invalid query or empty index"}};
    auto base = module_base();
    if (!base) return {{"error","libil2cpp.so is unavailable"}};
    if (action == "list") {
        json items = json::array();
        size_t index = std::max(offset, upper(s, base - 1));
        for (; index < s.size && items.size() < 80; ++index) {
            auto address = s.address(index);
            if (!in_module(address,base)) break;
            items.push_back({{"name",s.name(index)},{"address",arm64_hex(address)}});
        }
        return {{"items",items},{"next",index < s.size && items.size() == 80 ? index : 0}};
    }
    uintptr_t pc = 0;
    constexpr std::string_view prefix = "libil2cpp.so+";
    bool relative = text.starts_with(prefix);
    if (relative) text.erase(0,prefix.size());
    if (text.starts_with("0x") || text.starts_with("0X")) text.erase(0,2);
    auto end = text.data()+text.size();
    auto parsed = std::from_chars(text.data(), end, pc, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        if (relative || text.empty() || (text.find(".") == std::string::npos && text.find("::") == std::string::npos)) return {{"error","Expected Class.Method or a hex address"}};
        if (text.find("::") == std::string::npos) text.replace(text.rfind('.'),1,"::");
        pc = 0;
        for (auto i = upper(s,base-1); i < s.size; ++i) {
            auto name = s.name(i);
            if (name != text && !name.ends_with("." + text)) continue;
            if (!in_module(s.address(i),base)) continue;
            if (pc) return {{"error","Ambiguous method. Select an address."}};
            pc = s.address(i);
        }
    } else if (relative) {
        if (pc > UINTPTR_MAX - base) return {{"error","Offset overflow"}};
        pc += base;
    }
    auto next = upper(s,pc);
    uintptr_t start = 0, stop = 0;
    if (!next || (pc & 3) || !in_module(pc,base) || !s.region(pc,start,stop) || stop <= pc)
        return {{"error","Expected an aligned IL2CPP method address"}};
    auto entry = s.address(next-1);
    if (entry < start) return {{"error","Outside indexed region"}};
    if (action == "xrefs") {
        auto begin = (start+3)&~uintptr_t(3);
        if ((offset&3) || offset >= stop-begin) return {{"error","Invalid reference cursor"}};
        uintptr_t cursor = begin+offset;
        auto limit = cursor+std::min<uintptr_t>(stop-cursor,1<<20);
        json items = json::array();
        uint32_t chunk[128], prior = 0;
        if (offset >= 4 && !s.read(cursor-4,&prior,4)) return {{"error","Unreadable reference boundary"}};
        while (cursor+4 <= limit && items.size()<128) {
            size_t length = std::min<uintptr_t>(sizeof(chunk),limit-cursor)&~uintptr_t(3);
            if (!s.read(cursor,chunk,length)) return {{"error","Unreadable reference page"}};
            for (size_t i=0;i<length/4 && items.size()<128;++i,cursor+=4) {
                auto word = chunk[i];
                auto previous = prior;
                prior = word;
                if ((previous&0x9f000000u)!=0x90000000u && (word&0x7c000000u)!=0x14000000u &&
                    (word&0xff000010u)!=0x54000000u && (word&0x7c000000u)!=0x34000000u &&
                    (word&0x9f000000u)!=0x10000000u) continue;
                auto decoded = arm64_decode_instruction(word,cursor);
                if (address_pair(previous,decoded)==pc) decoded.mnemonic = "adrp + add";
                else if (decoded.opcode == arm64_opcode::adrp || !decoded.has_target || decoded.target != pc) continue;
                if (decoded.opcode == arm64_opcode::b_cond) decoded.mnemonic = std::string("b.")+arm64_condition_name(decoded.condition);
                auto k = upper(s,cursor);
                items.push_back({{"address",arm64_hex(cursor)},{"op",decoded.mnemonic},
                    {"name",k && s.address(k-1)>=start ? s.name(k-1)+"+"+arm64_hex(cursor-s.address(k-1)) : "Unindexed"}});
            }
        }
        return {{"items",items},{"next",cursor+4<=stop ? cursor-begin : 0},{"size",stop-begin}};
    }
    if (next < s.size) stop = std::min(stop,s.address(next));
    if (offset % 4 || offset >= stop-pc) return {{"error","Invalid page offset"}};
    pc += offset;
    auto count = std::min<uintptr_t>(stop-pc,512)/4;
    json out = {{"name",s.name(next-1)},{"address",arm64_hex(pc)},{"offset",arm64_hex(pc-base)},{"delta",arm64_hex(pc-entry)}};
    if (action == "resolve") return out;
    out["entry"] = arm64_hex(entry);
    out["size"] = stop-entry;
    out["next"] = pc+count*4 < stop ? arm64_hex(pc+count*4) : "";
    out["previous"] = pc > entry ? arm64_hex(pc-std::min<uintptr_t>(pc-entry,512)) : "";
    uint32_t words[128]{};
    if (!count || !s.read(pc, words, count*4)) return {{"error","Unable to read complete preview"}};
    auto& rows = out["rows"] = json::array();
    uint32_t prior = 0;
    if (action != "read" && pc > entry) s.read(pc-4,&prior,4);
    for (size_t i = 0; i < count; ++i) {
        auto address = pc + i*4;
        json row = {{"address",arm64_hex(address)},{"offset",arm64_hex(address-base)},{"bytes",bytes(words[i])}};
        if (action != "read") {
            auto ins = arm64_decode_instruction(words[i],address);
            row["instruction"] = arm64_format_instruction(ins);
            if (s.field && ins.rn == 0 && (ins.opcode == arm64_opcode::ldr || ins.opcode == arm64_opcode::str)) {
                auto field = s.field(next-1,ins.immediate);
                if (!field.empty()) row["field"] = field;
            }
            uintptr_t literal = ins.opcode == arm64_opcode::adr ? ins.target : address_pair(prior,ins);
            prior = words[i];
            if (literal && in_module(literal,base)) {
                char buf[64]{};
                if (s.read(literal,buf,sizeof(buf))) {
                    size_t n = 0;
                    while (n < sizeof(buf) && buf[n] >= 32 && buf[n] <= 126) ++n;
                    if (n >= 3 && n < sizeof(buf) && !buf[n]) row["literal"] = std::string(buf,n);
                }
            } else if (ins.opcode != arm64_opcode::adrp && ins.has_target && in_module(ins.target,base)) {
                auto k = upper(s,ins.target);
                if (k && ins.target >= start && in_module(s.address(k-1),base)) {
                    row["target"] = arm64_hex(ins.target);
                    row["note"] = s.name(k-1) + "+" + arm64_hex(ins.target-s.address(k-1));
                }
            }
        }
        rows.push_back(std::move(row));
    }
    return out;
}
}
