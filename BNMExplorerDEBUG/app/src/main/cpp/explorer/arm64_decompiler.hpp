/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                ./arm64_decompiler.hpp
              Decode ARM64 instructions
*/

#ifndef BNM_EXPLORER_ARM64_DECOMPILER_HPP
#define BNM_EXPLORER_ARM64_DECOMPILER_HPP

struct arm64_method_symbol {
    std::string qualified_name;
    uint32_t parameter_count = 0;
    bool is_static = false;
    bool returns_void = false;
};

struct arm64_analysis_context {
    std::unordered_map<uintptr_t, arm64_method_symbol> method_symbols;
    size_t analyzed_methods = 0;
    size_t method_limit = 96;
};

enum class arm64_opcode : uint8_t {
    unknown,
    nop,
    ret,
    br,
    blr,
    b,
    bl,
    b_cond,
    cbz,
    cbnz,
    tbz,
    tbnz,
    adr,
    adrp,
    add_imm,
    sub_imm,
    add_reg,
    sub_reg,
    movz,
    movn,
    movk,
    ldr,
    str,
    ldur,
    stur,
    ldr_fp,
    str_fp,
    ldur_fp,
    stur_fp,
    ldp,
    stp,
    cmp_imm,
    cmp_reg,
    and_reg,
    orr_reg,
    eor_reg,
    ands_reg,
    csel,
    madd,
    msub,
    fadd,
    fsub,
    fmul,
    fdiv
};

struct arm64_instruction {
    uintptr_t address = 0;
    uint32_t word = 0;
    arm64_opcode opcode = arm64_opcode::unknown;
    uint8_t rd = 0;
    uint8_t rn = 0;
    uint8_t rm = 0;
    uint8_t rt2 = 0;
    uint8_t condition = 0;
    uint8_t width = 64;
    uint8_t shift = 0;
    uint8_t shift_type = 0;
    uint8_t pair_mode = 0;
    bool has_target = false;
    bool is_signed_load = false;
    bool is_64 = true;
    bool set_flags = false;
    bool is_fp = false;
    int64_t immediate = 0;
    uintptr_t target = 0;
    std::string mnemonic;
    std::string operands;
};

struct arm64_basic_block {
    uintptr_t start = 0;
    std::vector<arm64_instruction> instructions;
    std::vector<uintptr_t> successors;
};

struct arm64_method_analysis {
    bool available = false;
    std::string status;
    uintptr_t entry = 0;
    size_t instruction_count = 0;
    size_t basic_block_count = 0;
    std::string disassembly;
    std::string pseudocode;
};

static inline int64_t arm64_sign_extend(uint64_t value, unsigned bits) {
    if (bits == 0 || bits >= 64) return static_cast<int64_t>(value);
    const uint64_t sign = uint64_t(1) << (bits - 1);
    return static_cast<int64_t>((value ^ sign) - sign);
}

static inline std::string arm64_hex(uint64_t value) {
    std::ostringstream out;
    out << "0x" << std::hex << std::uppercase << value;
    return out.str();
}

static inline std::string arm64_register(uint8_t index, uint8_t width, bool stack_allowed = false) {
    if (index == 31) return stack_allowed ? "sp" : (width == 32 ? "wzr" : "xzr");
    return std::string(width >= 64 ? "x" : "w") + std::to_string(index);
}

static inline const char* arm64_condition_name(uint8_t condition) {
    static const char* names[] = {"eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "al", "nv"};
    return names[condition & 0x0f];
}

static inline std::string arm64_address_label(uintptr_t entry, uintptr_t address) {
    char buffer[32];
    if (address >= entry) snprintf(buffer, sizeof(buffer), "loc_%04llX", static_cast<unsigned long long>(address - entry));
    else snprintf(buffer, sizeof(buffer), "loc_m%04llX", static_cast<unsigned long long>(entry - address));
    return buffer;
}

static inline bool arm64_get_executable_region(uintptr_t address, uintptr_t& region_start, uintptr_t& region_end) {
    FILE* maps = fopen("/proc/self/maps", "r");
    if (!maps) return false;
    char line[768];
    bool found = false;
    while (fgets(line, sizeof(line), maps)) {
        unsigned long long start = 0;
        unsigned long long end = 0;
        char permissions[5] = {};
        if (sscanf(line, "%llx-%llx %4s", &start, &end, permissions) != 3) continue;
        if (address < static_cast<uintptr_t>(start) || address >= static_cast<uintptr_t>(end)) continue;
        if (permissions[0] != 'r' || permissions[2] != 'x') break;
        region_start = static_cast<uintptr_t>(start);
        region_end = static_cast<uintptr_t>(end);
        found = true;
        break;
    }
    fclose(maps);
    return found;
}

static inline uintptr_t arm64_canonical_address(uintptr_t address) {
#if UINTPTR_MAX > 0xffffffffu
    return address & static_cast<uintptr_t>(0x00FFFFFFFFFFFFFFULL);
#else
    return address;
#endif
}

static inline bool arm64_safe_read(const void* source, void* destination, size_t size) {
    if (!source || !destination || size == 0 || size > 4096 || !is_valid_pointer(source)) return false;
#if defined(__linux__)
    iovec local_vector{};
    iovec remote_vector{};
    local_vector.iov_base = destination;
    local_vector.iov_len = size;
    remote_vector.iov_base = const_cast<void*>(source);
    remote_vector.iov_len = size;
    ssize_t copied = process_vm_readv(getpid(), &local_vector, 1, &remote_vector, 1, 0);
    if (copied == static_cast<ssize_t>(size)) return true;
    if (copied >= 0) return false;
#endif
    if (!is_readable(source, size)) return false;
    memcpy(destination, source, size);
    return true;
}

static inline std::string arm64_format_instruction(const arm64_instruction& instruction) {
    const std::string rd = arm64_register(instruction.rd, instruction.width);
    const std::string rn = arm64_register(instruction.rn, instruction.width, true);
    const std::string rm = arm64_register(instruction.rm, instruction.width);
    const std::string rt2 = arm64_register(instruction.rt2, instruction.width);
    switch (instruction.opcode) {
        case arm64_opcode::nop: return "nop";
        case arm64_opcode::ret: return "ret " + arm64_register(instruction.rn, 64);
        case arm64_opcode::br: return "br " + arm64_register(instruction.rn, 64);
        case arm64_opcode::blr: return "blr " + arm64_register(instruction.rn, 64);
        case arm64_opcode::b:
        case arm64_opcode::bl:
            return instruction.mnemonic + " " + arm64_hex(instruction.target);
        case arm64_opcode::b_cond:
            return "b." + std::string(arm64_condition_name(instruction.condition)) + " " + arm64_hex(instruction.target);
        case arm64_opcode::cbz:
        case arm64_opcode::cbnz:
            return instruction.mnemonic + " " + rd + ", " + arm64_hex(instruction.target);
        case arm64_opcode::tbz:
        case arm64_opcode::tbnz:
            return instruction.mnemonic + " " + rd + ", #" + std::to_string(instruction.shift) + ", " + arm64_hex(instruction.target);
        case arm64_opcode::adr:
        case arm64_opcode::adrp:
            return instruction.mnemonic + " " + rd + ", " + arm64_hex(instruction.target);
        case arm64_opcode::add_imm:
        case arm64_opcode::sub_imm:
            return instruction.mnemonic + " " + rd + ", " + rn + ", #" + arm64_hex(static_cast<uint64_t>(instruction.immediate));
        case arm64_opcode::add_reg:
        case arm64_opcode::sub_reg:
            return instruction.mnemonic + " " + rd + ", " + arm64_register(instruction.rn, instruction.width) + ", " + rm + (instruction.shift ? ", lsl #" + std::to_string(instruction.shift) : "");
        case arm64_opcode::movz:
        case arm64_opcode::movn:
        case arm64_opcode::movk:
            return instruction.mnemonic + " " + rd + ", #" + arm64_hex(static_cast<uint64_t>(instruction.immediate) >> instruction.shift) + (instruction.shift ? ", lsl #" + std::to_string(instruction.shift) : "");
        case arm64_opcode::ldr:
        case arm64_opcode::str:
        case arm64_opcode::ldur:
        case arm64_opcode::stur:
            return instruction.mnemonic + " " + rd + ", [" + rn + (instruction.immediate ? ", #" + std::to_string(instruction.immediate) : "") + "]";
        case arm64_opcode::ldp:
        case arm64_opcode::stp:
            return instruction.mnemonic + " " + rd + ", " + rt2 + ", [" + rn + (instruction.immediate ? ", #" + std::to_string(instruction.immediate) : "") + "]";
        case arm64_opcode::cmp_imm:
            return "cmp " + rn + ", #" + arm64_hex(static_cast<uint64_t>(instruction.immediate));
        case arm64_opcode::cmp_reg:
            return "cmp " + arm64_register(instruction.rn, instruction.width) + ", " + rm;
        case arm64_opcode::and_reg:
        case arm64_opcode::orr_reg:
        case arm64_opcode::eor_reg:
        case arm64_opcode::ands_reg:
            return instruction.mnemonic + " " + rd + ", " + arm64_register(instruction.rn, instruction.width) + ", " + rm;
        case arm64_opcode::csel:
            return "csel " + rd + ", " + arm64_register(instruction.rn, instruction.width) + ", " + rm + ", " + arm64_condition_name(instruction.condition);
        case arm64_opcode::madd:
        case arm64_opcode::msub:
            return instruction.mnemonic + " " + rd + ", " + rn + ", " + rm + ", " + arm64_register(instruction.rt2, instruction.width);
        case arm64_opcode::ldr_fp:
        case arm64_opcode::str_fp:
        case arm64_opcode::ldur_fp:
        case arm64_opcode::stur_fp: {
            std::string prefix = instruction.width == 64 ? "d" : "s";
            return instruction.mnemonic + " " + prefix + std::to_string(instruction.rd) + ", [" + rn +
                   (instruction.immediate ? ", #" + std::to_string(instruction.immediate) : "") + "]";
        }
        case arm64_opcode::fadd:
        case arm64_opcode::fsub:
        case arm64_opcode::fmul:
        case arm64_opcode::fdiv: {
            std::string prefix = instruction.width == 64 ? "d" : "s";
            return instruction.mnemonic + " " + prefix + std::to_string(instruction.rd) + ", " + prefix + std::to_string(instruction.rn) + ", " + prefix + std::to_string(instruction.rm);
        }
        default: return ".word " + arm64_hex(instruction.word);
    }
}

static inline arm64_instruction arm64_decode_instruction(uint32_t word, uintptr_t address) {
    arm64_instruction result;
    result.address = address;
    result.word = word;
    result.is_64 = (word >> 31) != 0;
    result.width = result.is_64 ? 64 : 32;
    result.rd = static_cast<uint8_t>(word & 0x1f);
    result.rn = static_cast<uint8_t>((word >> 5) & 0x1f);
    result.rm = static_cast<uint8_t>((word >> 16) & 0x1f);
    result.rt2 = static_cast<uint8_t>((word >> 10) & 0x1f);
    result.mnemonic = ".word";
    if (word == 0xD503201Fu) {
        result.opcode = arm64_opcode::nop;
        result.mnemonic = "nop";
    } else if ((word & 0xfffffc1fu) == 0xd65f0000u) {
        result.opcode = arm64_opcode::ret;
        result.mnemonic = "ret";
        result.width = 64;
    } else if ((word & 0xfffffc1fu) == 0xd61f0000u) {
        result.opcode = arm64_opcode::br;
        result.mnemonic = "br";
        result.width = 64;
    } else if ((word & 0xfffffc1fu) == 0xd63f0000u) {
        result.opcode = arm64_opcode::blr;
        result.mnemonic = "blr";
        result.width = 64;
    } else if ((word & 0x7c000000u) == 0x14000000u) {
        result.opcode = (word & 0x80000000u) ? arm64_opcode::bl : arm64_opcode::b;
        result.mnemonic = result.opcode == arm64_opcode::bl ? "bl" : "b";
        result.immediate = arm64_sign_extend(word & 0x03ffffffu, 26) * 4;
        result.target = static_cast<uintptr_t>(static_cast<int64_t>(address) + result.immediate);
        result.has_target = true;
    } else if ((word & 0xff000010u) == 0x54000000u) {
        result.opcode = arm64_opcode::b_cond;
        result.mnemonic = "b.cond";
        result.condition = static_cast<uint8_t>(word & 0x0f);
        result.immediate = arm64_sign_extend((word >> 5) & 0x7ffffu, 19) * 4;
        result.target = static_cast<uintptr_t>(static_cast<int64_t>(address) + result.immediate);
        result.has_target = true;
    } else if ((word & 0x7e000000u) == 0x34000000u) {
        result.opcode = (word & 0x01000000u) ? arm64_opcode::cbnz : arm64_opcode::cbz;
        result.mnemonic = result.opcode == arm64_opcode::cbnz ? "cbnz" : "cbz";
        result.immediate = arm64_sign_extend((word >> 5) & 0x7ffffu, 19) * 4;
        result.target = static_cast<uintptr_t>(static_cast<int64_t>(address) + result.immediate);
        result.has_target = true;
    } else if ((word & 0x7e000000u) == 0x36000000u) {
        result.opcode = (word & 0x01000000u) ? arm64_opcode::tbnz : arm64_opcode::tbz;
        result.mnemonic = result.opcode == arm64_opcode::tbnz ? "tbnz" : "tbz";
        result.shift = static_cast<uint8_t>(((word >> 19) & 0x1f) | ((word >> 26) & 0x20));
        result.immediate = arm64_sign_extend((word >> 5) & 0x3fffu, 14) * 4;
        result.target = static_cast<uintptr_t>(static_cast<int64_t>(address) + result.immediate);
        result.has_target = true;
    } else if ((word & 0x1f000000u) == 0x10000000u) {
        result.opcode = (word & 0x80000000u) ? arm64_opcode::adrp : arm64_opcode::adr;
        result.mnemonic = result.opcode == arm64_opcode::adrp ? "adrp" : "adr";
        uint64_t encoded = (((word >> 5) & 0x7ffffu) << 2) | ((word >> 29) & 0x3u);
        result.immediate = arm64_sign_extend(encoded, 21);
        if (result.opcode == arm64_opcode::adrp) {
            result.target = static_cast<uintptr_t>((static_cast<int64_t>(address & ~uintptr_t(0xfff)) + (result.immediate * 4096)));
        } else {
            result.target = static_cast<uintptr_t>(static_cast<int64_t>(address) + result.immediate);
        }
        result.has_target = true;
    } else if ((word & 0x1f000000u) == 0x11000000u) {
        result.set_flags = (word & 0x20000000u) != 0;
        result.opcode = result.set_flags && result.rd == 31 ? ((word & 0x40000000u) ? arm64_opcode::cmp_imm : arm64_opcode::cmp_imm) : ((word & 0x40000000u) ? arm64_opcode::sub_imm : arm64_opcode::add_imm);
        result.mnemonic = result.opcode == arm64_opcode::sub_imm ? "sub" : result.opcode == arm64_opcode::add_imm ? "add" : "cmp";
        uint64_t immediate = (word >> 10) & 0xfffu;
        if (word & 0x00400000u) immediate <<= 12;
        result.immediate = static_cast<int64_t>(immediate);
    } else if ((word & 0x1f200000u) == 0x0b000000u) {
        result.set_flags = (word & 0x20000000u) != 0;
        result.opcode = result.set_flags && result.rd == 31 ? arm64_opcode::cmp_reg : ((word & 0x40000000u) ? arm64_opcode::sub_reg : arm64_opcode::add_reg);
        result.mnemonic = result.opcode == arm64_opcode::sub_reg ? "sub" : result.opcode == arm64_opcode::add_reg ? "add" : "cmp";
        result.shift = static_cast<uint8_t>((word >> 10) & 0x3f);
        result.shift_type = static_cast<uint8_t>((word >> 22) & 0x3);
    } else if ((word & 0x1f800000u) == 0x12800000u) {
        uint8_t opc = static_cast<uint8_t>((word >> 29) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::movn : opc == 2 ? arm64_opcode::movz : opc == 3 ? arm64_opcode::movk : arm64_opcode::unknown;
        result.mnemonic = result.opcode == arm64_opcode::movn ? "movn" : result.opcode == arm64_opcode::movz ? "movz" : result.opcode == arm64_opcode::movk ? "movk" : ".word";
        result.shift = static_cast<uint8_t>(((word >> 21) & 0x3) * 16);
        result.immediate = static_cast<int64_t>((word >> 5) & 0xffffu);
        result.immediate <<= result.shift;
    } else if ((word & 0x1f000000u) == 0x0a000000u) {
        uint8_t opc = static_cast<uint8_t>((word >> 29) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::and_reg : opc == 1 ? arm64_opcode::orr_reg : opc == 2 ? arm64_opcode::eor_reg : arm64_opcode::ands_reg;
        result.mnemonic = result.opcode == arm64_opcode::and_reg ? "and" : result.opcode == arm64_opcode::orr_reg ? "orr" : result.opcode == arm64_opcode::eor_reg ? "eor" : "ands";
        result.shift = static_cast<uint8_t>((word >> 10) & 0x3f);
        result.shift_type = static_cast<uint8_t>((word >> 22) & 0x3);
        if (result.opcode == arm64_opcode::orr_reg && result.rn == 31) result.mnemonic = "mov";
    } else if ((word & 0x3b000000u) == 0x39000000u && (word & 0x04000000u) != 0 && ((word >> 30) & 0x3) >= 2) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        uint8_t opc = static_cast<uint8_t>((word >> 22) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::str_fp : arm64_opcode::ldr_fp;
        result.mnemonic = result.opcode == arm64_opcode::str_fp ? "str" : "ldr";
        result.width = size_shift == 3 ? 64 : 32;
        result.immediate = static_cast<int64_t>(((word >> 10) & 0xfffu) << size_shift);
        result.is_fp = true;
    } else if ((word & 0x3b200000u) == 0x38000000u && (word & 0x04000000u) != 0 && ((word >> 30) & 0x3) >= 2) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        uint8_t opc = static_cast<uint8_t>((word >> 22) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::stur_fp : arm64_opcode::ldur_fp;
        result.mnemonic = result.opcode == arm64_opcode::stur_fp ? "stur" : "ldur";
        result.width = size_shift == 3 ? 64 : 32;
        result.immediate = arm64_sign_extend((word >> 12) & 0x1ffu, 9);
        result.is_fp = true;
    } else if ((word & 0x3b000000u) == 0x39000000u && (word & 0x04000000u) == 0) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        uint8_t opc = static_cast<uint8_t>((word >> 22) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::str : arm64_opcode::ldr;
        result.mnemonic = result.opcode == arm64_opcode::str ? "str" : (opc == 2 ? "ldrsw" : "ldr");
        result.width = static_cast<uint8_t>(8u << size_shift);
        result.immediate = static_cast<int64_t>(((word >> 10) & 0xfffu) << size_shift);
        result.is_signed_load = opc == 2;
    } else if ((word & 0x3b200000u) == 0x38000000u && (word & 0x04000000u) == 0) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        uint8_t opc = static_cast<uint8_t>((word >> 22) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::stur : arm64_opcode::ldur;
        result.mnemonic = result.opcode == arm64_opcode::stur ? "stur" : "ldur";
        result.width = static_cast<uint8_t>(8u << size_shift);
        result.immediate = arm64_sign_extend((word >> 12) & 0x1ffu, 9);
        result.is_signed_load = opc == 2;
    } else if ((word & 0x3a000000u) == 0x28000000u && (word & 0x04000000u) == 0) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        result.opcode = (word & 0x00400000u) ? arm64_opcode::ldp : arm64_opcode::stp;
        result.mnemonic = result.opcode == arm64_opcode::ldp ? "ldp" : "stp";
        result.width = static_cast<uint8_t>(8u << size_shift);
        result.pair_mode = static_cast<uint8_t>((word >> 23) & 0x3);
        result.immediate = arm64_sign_extend((word >> 15) & 0x7fu, 7) * (int64_t(1) << size_shift);
    } else if ((word & 0x1fe00c00u) == 0x1a800000u) {
        result.opcode = arm64_opcode::csel;
        result.mnemonic = "csel";
        result.condition = static_cast<uint8_t>((word >> 12) & 0x0f);
    } else if ((word & 0x1fe00000u) == 0x1b000000u) {
        result.opcode = (word & 0x00008000u) ? arm64_opcode::msub : arm64_opcode::madd;
        result.mnemonic = result.opcode == arm64_opcode::msub ? "msub" : "madd";
        result.rt2 = static_cast<uint8_t>((word >> 10) & 0x1f);
    } else if ((word & 0xff20fc00u) == 0x1e202800u) {
        result.opcode = arm64_opcode::fadd;
        result.mnemonic = "fadd";
        result.is_fp = true;
        result.width = (word & 0x00400000u) ? 64 : 32;
    } else if ((word & 0xff20fc00u) == 0x1e203800u) {
        result.opcode = arm64_opcode::fsub;
        result.mnemonic = "fsub";
        result.is_fp = true;
        result.width = (word & 0x00400000u) ? 64 : 32;
    } else if ((word & 0xff20fc00u) == 0x1e200800u) {
        result.opcode = arm64_opcode::fmul;
        result.mnemonic = "fmul";
        result.is_fp = true;
        result.width = (word & 0x00400000u) ? 64 : 32;
    } else if ((word & 0xff20fc00u) == 0x1e201800u) {
        result.opcode = arm64_opcode::fdiv;
        result.mnemonic = "fdiv";
        result.is_fp = true;
        result.width = (word & 0x00400000u) ? 64 : 32;
    }
    return result;
}

static inline bool arm64_is_conditional_branch(arm64_opcode opcode) {
    return opcode == arm64_opcode::b_cond || opcode == arm64_opcode::cbz || opcode == arm64_opcode::cbnz ||
           opcode == arm64_opcode::tbz || opcode == arm64_opcode::tbnz;
}

static inline bool arm64_is_terminator(arm64_opcode opcode) {
    return opcode == arm64_opcode::ret || opcode == arm64_opcode::br || opcode == arm64_opcode::b ||
           arm64_is_conditional_branch(opcode);
}

static inline bool arm64_target_in_window(uintptr_t target, uintptr_t entry, uintptr_t scan_end) {
    return (target & 3u) == 0 && target >= entry && target < scan_end;
}

static inline bool arm64_read_word(uintptr_t address, uint32_t& word) {
    if ((address & 3u) != 0) return false;
    return arm64_safe_read(reinterpret_cast<const void*>(address), &word, sizeof(word));
}

static inline std::string arm64_offset_expression(const std::string& base, int64_t offset) {
    if (offset == 0) return base;
    if (offset > 0) return "(" + base + " + " + arm64_hex(static_cast<uint64_t>(offset)) + ")";
    return "(" + base + " - " + arm64_hex(static_cast<uint64_t>(-offset)) + ")";
}

static inline std::string arm64_compare_expression(const std::string& left, const std::string& right, uint8_t condition) {
    switch (condition & 0x0f) {
        case 0x0: return left + " == " + right;
        case 0x1: return left + " != " + right;
        case 0x2: return left + " >= " + right;
        case 0x3: return left + " < " + right;
        case 0x4: return left + " < " + right;
        case 0x5: return left + " >= " + right;
        case 0x8: return left + " > " + right;
        case 0x9: return left + " <= " + right;
        case 0xa: return left + " >= " + right;
        case 0xb: return left + " < " + right;
        case 0xc: return left + " > " + right;
        case 0xd: return left + " <= " + right;
        case 0xe: return "true";
        default: return "condition_" + std::string(arm64_condition_name(condition));
    }
}

static inline std::string arm64_pseudo_method_name(const arm64_method_symbol* symbol, const std::vector<std::string>& registers) {
    if (!symbol) return {};
    std::ostringstream call;
    if (symbol->is_static) {
        call << symbol->qualified_name << '(';
        for (uint32_t i = 0; i < symbol->parameter_count && i < 8; ++i) {
            if (i) call << ", ";
            call << registers[i];
        }
    } else {
        size_t dot = symbol->qualified_name.rfind('.');
        std::string method_name = dot == std::string::npos ? symbol->qualified_name : symbol->qualified_name.substr(dot + 1);
        call << registers[0] << '.' << method_name << '(';
        for (uint32_t i = 0; i < symbol->parameter_count && i < 7; ++i) {
            if (i) call << ", ";
            call << registers[i + 1];
        }
    }
    call << ')';
    return call.str();
}

static inline arm64_method_analysis arm64_analyze_method(Il2CppClass* klass, const MethodInfo* method,
                                                          const arm64_analysis_context& context) {
    arm64_method_analysis analysis;
    if (!method || !is_valid_pointer(method) || !is_readable(method, sizeof(MethodInfo)) || !method->methodPointer) {
        analysis.status = "no_method_pointer";
        return analysis;
    }
#if !defined(__aarch64__)
    analysis.status = "unsupported_runtime_architecture";
    return analysis;
#else
    uintptr_t entry = arm64_canonical_address(reinterpret_cast<uintptr_t>(method->methodPointer));
    uintptr_t region_start = 0;
    uintptr_t region_end = 0;
    if (!is_valid_pointer(reinterpret_cast<const void*>(entry)) || !arm64_get_executable_region(entry, region_start, region_end)) {
        analysis.status = "method_pointer_not_in_readable_executable_mapping";
        return analysis;
    }
    if (entry < region_start || entry >= region_end || region_end - entry < sizeof(uint32_t)) {
        analysis.status = "invalid_executable_range";
        return analysis;
    }
    constexpr size_t max_instructions = 128;
    constexpr size_t max_blocks = 24;
    constexpr uintptr_t max_function_window = 0x1000;
    uintptr_t window_end = entry > UINTPTR_MAX - max_function_window ? region_end : entry + max_function_window;
    uintptr_t scan_end = std::min<uintptr_t>(region_end, window_end);
    size_t code_size = static_cast<size_t>((scan_end - entry) & ~uintptr_t(3));
    if (code_size < sizeof(uint32_t)) {
        analysis.status = "empty_function_window";
        return analysis;
    }
    std::vector<uint8_t> code_snapshot(code_size);
    if (!arm64_safe_read(reinterpret_cast<const void*>(entry), code_snapshot.data(), code_snapshot.size())) {
        analysis.status = "code_snapshot_unreadable";
        return analysis;
    }

    std::deque<uintptr_t> pending;
    std::unordered_set<uintptr_t> block_starts;
    std::unordered_map<uintptr_t, arm64_instruction> decoded;
    pending.push_back(entry);
    block_starts.insert(entry);
    std::vector<arm64_basic_block> blocks;
    while (!pending.empty() && blocks.size() < max_blocks && decoded.size() < max_instructions) {
        uintptr_t block_start = pending.front();
        pending.pop_front();
        if (!arm64_target_in_window(block_start, entry, scan_end)) continue;
        arm64_basic_block block;
        block.start = block_start;
        uintptr_t pc = block_start;
        for (size_t block_instruction = 0; block_instruction < 48 && decoded.size() < max_instructions; ++block_instruction) {
            if (!arm64_target_in_window(pc, entry, scan_end)) break;
            auto existing = decoded.find(pc);
            if (existing != decoded.end()) {
                if (pc != block_start) block.successors.push_back(pc);
                break;
            }
            uint32_t word = 0;
            size_t code_offset = static_cast<size_t>(pc - entry);
            if (code_offset > code_snapshot.size() || sizeof(word) > code_snapshot.size() - code_offset) break;
            memcpy(&word, code_snapshot.data() + code_offset, sizeof(word));
            arm64_instruction instruction = arm64_decode_instruction(word, pc);
            if (instruction.has_target && instruction.target < entry) instruction.has_target = false;
            decoded.emplace(pc, instruction);
            block.instructions.push_back(instruction);
            ++analysis.instruction_count;
            uintptr_t fallthrough = pc + 4;
            if (instruction.opcode == arm64_opcode::b) {
                if (instruction.has_target) {
                    block.successors.push_back(instruction.target);
                    if (arm64_target_in_window(instruction.target, entry, scan_end) && block_starts.insert(instruction.target).second)
                        pending.push_back(instruction.target);
                }
                break;
            }
            if (arm64_is_conditional_branch(instruction.opcode)) {
                if (instruction.has_target) {
                    block.successors.push_back(instruction.target);
                    if (arm64_target_in_window(instruction.target, entry, scan_end) && block_starts.insert(instruction.target).second)
                        pending.push_back(instruction.target);
                }
                if (fallthrough < scan_end) {
                    block.successors.push_back(fallthrough);
                    if (block_starts.insert(fallthrough).second) pending.push_back(fallthrough);
                }
                break;
            }
            if (instruction.opcode == arm64_opcode::ret || instruction.opcode == arm64_opcode::br) break;
            pc = fallthrough;
            if (block_instruction == 47 && pc < scan_end) {
                block.successors.push_back(pc);
                if (block_starts.insert(pc).second) pending.push_back(pc);
            }
        }
        if (!block.instructions.empty()) blocks.push_back(std::move(block));
    }
    if (blocks.empty() || analysis.instruction_count == 0) {
        analysis.status = "no_readable_instructions";
        return analysis;
    }
    std::sort(blocks.begin(), blocks.end(), [](const arm64_basic_block& left, const arm64_basic_block& right) {
        return left.start < right.start;
    });
    analysis.entry = entry;
    analysis.basic_block_count = blocks.size();
    analysis.available = true;
    analysis.status = decoded.size() >= max_instructions || blocks.size() >= max_blocks ? "partial_limit_reached" : "partial_native_analysis";

    std::ostringstream disassembly;
    for (const auto& block : blocks) {
        disassembly << arm64_address_label(entry, block.start) << ":\n";
        for (const auto& instruction : block.instructions) {
            disassembly << "    " << arm64_hex(instruction.address) << "  "
                        << arm64_format_instruction(instruction) << "\n";
        }
    }
    analysis.disassembly = disassembly.str();

    std::unordered_map<int64_t, std::string> instance_fields;
    std::unordered_set<Il2CppClass*> seen_classes;
    for (Il2CppClass* current = klass; current && is_valid_pointer(current) &&
         is_readable(current, sizeof(Il2CppClass)) && seen_classes.insert(current).second && seen_classes.size() <= 48;
         current = current->parent) {
        if (!current->fields || !is_valid_pointer(current->fields)) continue;
        for (uint16_t i = 0; i < current->field_count; ++i) {
            FieldInfo* field = &current->fields[i];
            if (!is_valid_pointer(field) || !is_readable(field, sizeof(FieldInfo)) || !field->name ||
                !is_valid_pointer(field->name) || !field->type || !is_valid_pointer(field->type) ||
                !is_readable(field->type, sizeof(Il2CppType)) || (field->type->attrs & 0x10u) || field->offset < 0) continue;
            instance_fields.emplace(static_cast<int64_t>(field->offset), dummy_dll_builder::safe_cstr(field->name));
        }
    }

    const bool is_static_method = (method->flags & 0x10u) != 0;
    std::string integer_args[31];
    std::string float_args[32];
    for (int i = 0; i < 31; ++i) integer_args[i] = "x" + std::to_string(i);
    for (int i = 0; i < 32; ++i) float_args[i] = "v" + std::to_string(i);
    integer_args[0] = is_static_method ? "arg0" : "this";
    uint32_t integer_parameter = is_static_method ? 0 : 1;
    uint32_t float_parameter = 0;
    for (uint32_t parameter = 0; parameter < method->parameters_count && parameter < 16; ++parameter) {
        const Il2CppType* parameter_type = bnm_method_parameter_type(method, parameter);
        std::string parameter_name = get_param_name(method, static_cast<int>(parameter));
        if (parameter_type && is_valid_pointer(parameter_type) &&
            (parameter_type->type == IL2CPP_TYPE_R4 || parameter_type->type == IL2CPP_TYPE_R8) && float_parameter < 8) {
            float_args[float_parameter] = parameter_name;
            ++float_parameter;
        } else if (integer_parameter < 8) {
            integer_args[integer_parameter] = parameter_name;
            ++integer_parameter;
        }
    }

    std::ostringstream pseudo;
    std::string return_type = type_name(method->return_type);
    bool returns_void = return_type == "void";
    std::vector<std::string> registers(integer_args, integer_args + 31);
    std::vector<std::string> float_registers(float_args, float_args + 32);
    std::vector<uint64_t> constants(31, 0);
    std::vector<bool> has_constant(31, false);
    for (const auto& block : blocks) {
        pseudo << arm64_address_label(entry, block.start) << ":\n";
        std::string compare_left;
        std::string compare_right;
        for (const auto& instruction : block.instructions) {
            const uint8_t rd = instruction.rd;
            const uint8_t rn = instruction.rn;
            const uint8_t rm = instruction.rm;
            const std::string destination = rd < 31 ? "x" + std::to_string(rd) : "xzr";
            auto register_value = [&](uint8_t index, bool stack_allowed = false) -> std::string {
                if (index < registers.size()) return registers[index];
                return stack_allowed ? "sp" : "xzr";
            };
            auto set_register = [&](uint8_t index, const std::string& value) {
                if (index < 31) {
                    registers[index] = value;
                    has_constant[index] = false;
                }
            };
            if (instruction.opcode == arm64_opcode::movz || instruction.opcode == arm64_opcode::movn) {
                uint64_t value = static_cast<uint64_t>(instruction.immediate);
                if (instruction.opcode == arm64_opcode::movn) value = ~value;
                if (instruction.width == 32) value &= 0xffffffffu;
                if (rd < 31) {
                    constants[rd] = value;
                    has_constant[rd] = true;
                    registers[rd] = arm64_hex(value);
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::movk) {
                if (rd < 31 && has_constant[rd]) {
                    uint64_t mask = uint64_t(0xffff) << instruction.shift;
                    constants[rd] = (constants[rd] & ~mask) | (static_cast<uint64_t>(instruction.immediate) & mask);
                    if (instruction.width == 32) constants[rd] &= 0xffffffffu;
                    registers[rd] = arm64_hex(constants[rd]);
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::adr || instruction.opcode == arm64_opcode::adrp) {
                if (rd < 31) {
                    constants[rd] = instruction.target;
                    has_constant[rd] = true;
                    registers[rd] = arm64_hex(instruction.target);
                    pseudo << "    " << destination << " = " << arm64_hex(instruction.target) << ";\n";
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::add_imm || instruction.opcode == arm64_opcode::sub_imm) {
                if (instruction.opcode == arm64_opcode::cmp_imm) {
                    compare_left = register_value(rn, true);
                    compare_right = arm64_hex(static_cast<uint64_t>(instruction.immediate));
                } else if (rd < 31) {
                    if (instruction.set_flags) {
                        compare_left = register_value(rn, true);
                        compare_right = arm64_hex(static_cast<uint64_t>(instruction.immediate));
                    }
                    if (rn < 31 && has_constant[rn]) {
                        uint64_t value = instruction.opcode == arm64_opcode::add_imm
                            ? constants[rn] + static_cast<uint64_t>(instruction.immediate)
                            : constants[rn] - static_cast<uint64_t>(instruction.immediate);
                        constants[rd] = value;
                        has_constant[rd] = true;
                        registers[rd] = arm64_hex(value);
                    } else {
                        std::string expression = arm64_offset_expression(register_value(rn, true), instruction.immediate);
                        if (instruction.opcode == arm64_opcode::sub_imm)
                            expression = arm64_offset_expression(register_value(rn, true), -instruction.immediate);
                        set_register(rd, expression);
                        pseudo << "    " << destination << " = " << expression << ";\n";
                    }
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::add_reg || instruction.opcode == arm64_opcode::sub_reg || instruction.opcode == arm64_opcode::cmp_reg) {
                if (instruction.opcode == arm64_opcode::cmp_reg) {
                    compare_left = register_value(rn);
                    compare_right = register_value(rm);
                } else if (rd < 31) {
                    if (instruction.set_flags) {
                        compare_left = register_value(rn);
                        compare_right = register_value(rm);
                    }
                    std::string operation = instruction.opcode == arm64_opcode::add_reg ? " + " : " - ";
                    std::string expression = "(" + register_value(rn) + operation + register_value(rm) + ")";
                    set_register(rd, expression);
                    pseudo << "    " << destination << " = " << expression << ";\n";
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::orr_reg && rn == 31) {
                set_register(rd, register_value(rm));
                if (rd < 31) pseudo << "    " << destination << " = " << register_value(rm) << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::and_reg || instruction.opcode == arm64_opcode::orr_reg ||
                instruction.opcode == arm64_opcode::eor_reg || instruction.opcode == arm64_opcode::ands_reg) {
                const char* operation = instruction.opcode == arm64_opcode::and_reg || instruction.opcode == arm64_opcode::ands_reg ? " & " :
                                        instruction.opcode == arm64_opcode::orr_reg ? " | " : " ^ ";
                std::string expression = "(" + register_value(rn) + operation + register_value(rm) + ")";
                set_register(rd, expression);
                if (rd < 31) pseudo << "    " << destination << " = " << expression << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::csel) {
                std::string condition = arm64_compare_expression(compare_left.empty() ? "flags" : compare_left,
                                                                 compare_right.empty() ? "0" : compare_right,
                                                                 instruction.condition);
                std::string expression = "(" + condition + " ? " + register_value(rn) + " : " + register_value(rm) + ")";
                set_register(rd, expression);
                if (rd < 31) pseudo << "    " << destination << " = " << expression << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::ldr || instruction.opcode == arm64_opcode::ldur) {
                std::string base = register_value(rn, true);
                std::string expression;
                auto field = instance_fields.find(instruction.immediate);
                if (base == "this" && field != instance_fields.end()) expression = "this." + field->second;
                else expression = "load" + std::to_string(instruction.width) + "(" + arm64_offset_expression(base, instruction.immediate) + ")";
                set_register(rd, expression);
                if (rd < 31) pseudo << "    " << destination << " = " << expression << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::str || instruction.opcode == arm64_opcode::stur) {
                std::string base = register_value(rn, true);
                auto field = instance_fields.find(instruction.immediate);
                if (base == "this" && field != instance_fields.end())
                    pseudo << "    this." << field->second << " = " << register_value(rd) << ";\n";
                else
                    pseudo << "    store" << std::to_string(instruction.width) << "(" << arm64_offset_expression(base, instruction.immediate) << ", " << register_value(rd) << ");\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::ldr_fp || instruction.opcode == arm64_opcode::ldur_fp) {
                std::string base = register_value(rn, true);
                auto field = instance_fields.find(instruction.immediate);
                std::string expression = base == "this" && field != instance_fields.end()
                    ? "this." + field->second
                    : "load" + std::to_string(instruction.width) + "(" + arm64_offset_expression(base, instruction.immediate) + ")";
                if (rd < 32) float_registers[rd] = expression;
                pseudo << "    " << (instruction.width == 64 ? "d" : "s") << static_cast<int>(rd) << " = " << expression << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::str_fp || instruction.opcode == arm64_opcode::stur_fp) {
                std::string base = register_value(rn, true);
                auto field = instance_fields.find(instruction.immediate);
                if (base == "this" && field != instance_fields.end())
                    pseudo << "    this." << field->second << " = " << float_registers[rd] << ";\n";
                else
                    pseudo << "    store" << std::to_string(instruction.width) << "(" << arm64_offset_expression(base, instruction.immediate) << ", " << float_registers[rd] << ");\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::ldp || instruction.opcode == arm64_opcode::stp) {
                std::string base = register_value(rn, true);
                if (base != "sp") {
                    auto first_field = instance_fields.find(instruction.immediate);
                    auto second_field = instance_fields.find(instruction.immediate + instruction.width / 8);
                    if (instruction.opcode == arm64_opcode::ldp) {
                        std::string left = first_field != instance_fields.end() && base == "this" ? "this." + first_field->second : "load" + std::to_string(instruction.width) + "(" + arm64_offset_expression(base, instruction.immediate) + ")";
                        std::string right = second_field != instance_fields.end() && base == "this" ? "this." + second_field->second : "load" + std::to_string(instruction.width) + "(" + arm64_offset_expression(base, instruction.immediate + instruction.width / 8) + ")";
                        set_register(rd, left);
                        set_register(instruction.rt2, right);
                        pseudo << "    x" << static_cast<int>(rd) << " = " << left << ";\n";
                        pseudo << "    x" << static_cast<int>(instruction.rt2) << " = " << right << ";\n";
                    } else {
                        if (first_field != instance_fields.end() && base == "this") pseudo << "    this." << first_field->second << " = " << register_value(rd) << ";\n";
                        if (second_field != instance_fields.end() && base == "this") pseudo << "    this." << second_field->second << " = " << register_value(instruction.rt2) << ";\n";
                    }
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::fadd || instruction.opcode == arm64_opcode::fsub ||
                instruction.opcode == arm64_opcode::fmul || instruction.opcode == arm64_opcode::fdiv) {
                const char* operation = instruction.opcode == arm64_opcode::fadd ? " + " : instruction.opcode == arm64_opcode::fsub ? " - " : instruction.opcode == arm64_opcode::fmul ? " * " : " / ";
                std::string expression = "(" + float_registers[rn] + operation + float_registers[rm] + ")";
                if (rd < 32) float_registers[rd] = expression;
                pseudo << "    " << (instruction.width == 64 ? "d" : "s") << static_cast<int>(rd) << " = " << expression << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::madd || instruction.opcode == arm64_opcode::msub) {
                std::string expression = "(" + register_value(rn) + " * " + register_value(rm) +
                    (instruction.opcode == arm64_opcode::madd ? " + " : " - ") + register_value(instruction.rt2) + ")";
                set_register(rd, expression);
                if (rd < 31) pseudo << "    " << destination << " = " << expression << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::cmp_imm) {
                compare_left = register_value(rn, true);
                compare_right = arm64_hex(static_cast<uint64_t>(instruction.immediate));
                continue;
            }
            if (instruction.opcode == arm64_opcode::b_cond) {
                std::string condition = arm64_compare_expression(compare_left.empty() ? "flags" : compare_left,
                                                                 compare_right.empty() ? "0" : compare_right,
                                                                 instruction.condition);
                pseudo << "    if (" << condition << ") goto "
                       << (instruction.has_target ? arm64_address_label(entry, instruction.target) : arm64_hex(instruction.target)) << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::cbz || instruction.opcode == arm64_opcode::cbnz) {
                pseudo << "    if (" << register_value(rd) << (instruction.opcode == arm64_opcode::cbz ? " == 0" : " != 0")
                       << ") goto " << (instruction.has_target ? arm64_address_label(entry, instruction.target) : arm64_hex(instruction.target)) << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::tbz || instruction.opcode == arm64_opcode::tbnz) {
                pseudo << "    if (((" << register_value(rd) << " >> " << static_cast<int>(instruction.shift) << ") & 1) "
                       << (instruction.opcode == arm64_opcode::tbz ? "== 0" : "!= 0") << ") goto "
                       << (instruction.has_target ? arm64_address_label(entry, instruction.target) : arm64_hex(instruction.target)) << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::b) {
                if (instruction.has_target) pseudo << "    goto " << arm64_address_label(entry, instruction.target) << ";\n";
                else pseudo << "    goto " << arm64_hex(instruction.target) << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::bl) {
                auto symbol = context.method_symbols.find(instruction.target);
                if (symbol != context.method_symbols.end()) {
                    std::string call = arm64_pseudo_method_name(&symbol->second, registers);
                    if (symbol->second.returns_void) pseudo << "    " << call << ";\n";
                    else {
                        set_register(0, call);
                        pseudo << "    x0 = " << call << ";\n";
                    }
                } else {
                    std::ostringstream call;
                    call << "native_call_" << arm64_hex(instruction.target) << '(';
                    for (int i = 0; i < 4; ++i) {
                        if (i) call << ", ";
                        call << registers[i];
                    }
                    call << ')';
                    set_register(0, call.str());
                    pseudo << "    x0 = " << call.str() << ";\n";
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::blr) {
                auto symbol = rn < 31 && has_constant[rn] ? context.method_symbols.find(static_cast<uintptr_t>(constants[rn])) : context.method_symbols.end();
                if (symbol != context.method_symbols.end()) {
                    std::string call = arm64_pseudo_method_name(&symbol->second, registers);
                    if (symbol->second.returns_void) pseudo << "    " << call << ";\n";
                    else {
                        set_register(0, call);
                        pseudo << "    x0 = " << call << ";\n";
                    }
                } else {
                    set_register(0, "indirect_call(" + register_value(rn) + ")");
                    pseudo << "    x0 = indirect_call(" << register_value(rn) << ");\n";
                }
                continue;
            }
            if (instruction.opcode == arm64_opcode::ret) {
                if (returns_void) pseudo << "    return;\n";
                else if (return_type == "float" || return_type == "System.Single") pseudo << "    return " << float_registers[0] << ";\n";
                else if (return_type == "double" || return_type == "System.Double") pseudo << "    return " << float_registers[0] << ";\n";
                else pseudo << "    return " << registers[0] << ";\n";
                continue;
            }
            if (instruction.opcode == arm64_opcode::br) {
                pseudo << "    goto *" << register_value(rn) << ";\n";
                continue;
            }
        }
    }
    analysis.pseudocode = pseudo.str();
    if (analysis.pseudocode.empty()) analysis.pseudocode = "entry:\n    native_body_unclassified();\n";
    return analysis;
#endif
}

static inline std::string dummy_arm64_method_analysis_attribute_source() {
    return "namespace BNMExplorerDump\n{\n"
           "    [global::System.AttributeUsage(global::System.AttributeTargets.Method, AllowMultiple = false)]\n"
           "    internal sealed class arm64_method_analysis_attribute : global::System.Attribute\n"
           "    {\n"
           "        public string architecture { get; }\n"
           "        public string status { get; }\n"
           "        public string method_pointer { get; }\n"
           "        public int instruction_count { get; }\n"
           "        public int basic_block_count { get; }\n"
           "        public string pseudocode { get; }\n"
           "        public string disassembly { get; }\n"
           "        public arm64_method_analysis_attribute(string architecture, string status, string method_pointer, int instruction_count, int basic_block_count, string pseudocode, string disassembly)\n"
           "        {\n"
           "            this.architecture = architecture;\n"
           "            this.status = status;\n"
           "            this.method_pointer = method_pointer;\n"
           "            this.instruction_count = instruction_count;\n"
           "            this.basic_block_count = basic_block_count;\n"
           "            this.pseudocode = pseudocode;\n"
           "            this.disassembly = disassembly;\n"
           "        }\n"
           "    }\n"
           "}\n\n";
}

#endif
