#pragma once
#include <sstream>
#include <cstdint>
#include <string>
namespace arm64_decode {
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
    ldp_fp,
    stp_fp,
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
    fdiv,
    vector_mov,
    fsqrt,
    fcmp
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
    if (index == 31) return stack_allowed ? (width == 32 ? "wsp" : "sp") : (width <= 32 ? "wzr" : "xzr");
    return std::string(width >= 64 ? "x" : "w") + std::to_string(index);
}

static inline const char* arm64_condition_name(uint8_t condition) {
    static const char* names[] = {"eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "al", "nv"};
    return names[condition & 0x0f];
}

static inline std::string arm64_format_logical_immediate(uint32_t word) {
    if ((word & 0x1f800000u) != 0x12000000u) return "";
    bool wide = word >> 31;
    unsigned n = (word >> 22) & 1, rotate = (word >> 16) & 63, ones = (word >> 10) & 63;
    unsigned combined = (n << 6) | (~ones & 63);
    if ((!wide && n) || combined < 2) return "";
    unsigned size = 1u << (31 - __builtin_clz(combined));
    unsigned run = ones & (size - 1), shift = rotate & (size - 1);
    if (run == size - 1) return "";
    uint64_t element = (uint64_t(1) << (run + 1)) - 1;
    uint64_t mask = size == 64 ? ~uint64_t(0) : (uint64_t(1) << size) - 1;
    if (shift) element = ((element >> shift) | (element << (size - shift))) & mask;
    for (unsigned filled = size; filled < 64; filled *= 2) element |= element << filled;
    if (!wide) element &= 0xffffffffu;
    static const char* const names[] = {"and", "orr", "eor", "ands"};
    uint8_t width = wide ? 64 : 32;
    unsigned opcode = (word >> 29) & 3;
    return std::string(names[opcode]) + " " + arm64_register(word & 31, width, opcode != 3) + ", " + arm64_register((word >> 5) & 31, width) + ", #" + arm64_hex(element);
}

static inline std::string arm64_format_instruction(const arm64_instruction& instruction) {
    bool memory = instruction.opcode >= arm64_opcode::ldr && instruction.opcode <= arm64_opcode::stp;
    bool immediate = instruction.opcode == arm64_opcode::add_imm || instruction.opcode == arm64_opcode::sub_imm;
    const std::string rd = arm64_register(instruction.rd, instruction.is_signed_load && ((instruction.word >> 22) & 3) == 2 ? 64 : instruction.width, immediate && !instruction.set_flags);
    static const char* shifts[] = {"lsl","lsr","asr","ror"};
    std::string suffix = instruction.shift || instruction.shift_type ? std::string(", ") + shifts[instruction.shift_type] + " #" + std::to_string(instruction.shift) : "";
    const std::string rn = arm64_register(instruction.rn, memory ? 64 : instruction.width, true);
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
            return instruction.mnemonic + " " + rd + ", " + arm64_register(instruction.rn, instruction.width) + ", " + rm + suffix;
        case arm64_opcode::movz:
        case arm64_opcode::movn:
        case arm64_opcode::movk:
            return instruction.mnemonic + " " + rd + ", #" + arm64_hex(static_cast<uint64_t>(instruction.immediate) >> instruction.shift) + suffix;
        case arm64_opcode::ldr:
        case arm64_opcode::str:
        case arm64_opcode::ldur:
        case arm64_opcode::stur:
        {
            unsigned mode = instruction.opcode == arm64_opcode::ldur || instruction.opcode == arm64_opcode::stur ? (instruction.word >> 10) & 3 : 0;
            std::string offset = ", #" + std::to_string(instruction.immediate);
            std::string head = instruction.mnemonic;
            if (mode == 2) head.replace(2, 1, "t");
            else if (mode) head.erase(2, 1);
            if (mode == 1) return head + " " + rd + ", [" + rn + "]" + offset;
            if (mode == 3) return head + " " + rd + ", [" + rn + offset + "]!";
            return head + " " + rd + ", [" + rn + (instruction.immediate ? offset : "") + "]";
        }
        case arm64_opcode::ldp_fp:
        case arm64_opcode::stp_fp:
        case arm64_opcode::ldp:
        case arm64_opcode::stp: {
            const char* prefix = instruction.width == 128 ? "q" : instruction.width == 64 ? "d" : "s";
            auto first = instruction.is_fp ? prefix + std::to_string(instruction.rd) : rd;
            auto second = instruction.is_fp ? prefix + std::to_string(instruction.rt2) : rt2;
            std::string head = instruction.mnemonic + " " + first + ", " + second + ", [" + rn;
            std::string offset = ", #" + std::to_string(instruction.immediate);
            if (instruction.pair_mode == 1) return head + "]" + offset;
            if (instruction.pair_mode == 3) return head + offset + "]!";
            return head + (instruction.immediate ? offset : "") + "]";
        }
        case arm64_opcode::cmp_imm:
            return instruction.mnemonic + " " + rn + ", #" + arm64_hex(static_cast<uint64_t>(instruction.immediate));
        case arm64_opcode::cmp_reg:
            return instruction.mnemonic + " " + arm64_register(instruction.rn, instruction.width) + ", " + rm + suffix;
        case arm64_opcode::and_reg:
        case arm64_opcode::orr_reg:
        case arm64_opcode::eor_reg:
        case arm64_opcode::ands_reg:
            if (instruction.opcode == arm64_opcode::orr_reg && instruction.rn == 31 && suffix.empty()) return "mov " + rd + ", " + rm;
            return instruction.mnemonic + " " + rd + ", " + arm64_register(instruction.rn, instruction.width) + ", " + rm + suffix;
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
            const auto head = instruction.mnemonic + " " + prefix + std::to_string(instruction.rd) + ", [" + rn;
            const auto offset = ", #" + std::to_string(instruction.immediate);
            if (instruction.pair_mode == 1) return head + "]" + offset;
            if (instruction.pair_mode == 3) return head + offset + "]!";
            return head + (instruction.immediate ? offset : "") + "]";
        }
        case arm64_opcode::vector_mov: {
            const std::string lanes = instruction.width == 128 ? ".16b" : ".8b";
            return "mov v" + std::to_string(instruction.rd) + lanes + ", v" + std::to_string(instruction.rn) + lanes;
        }
        case arm64_opcode::fsqrt:
        case arm64_opcode::fcmp: {
            const std::string prefix = instruction.width == 64 ? "d" : "s";
            const auto source = prefix + std::to_string(instruction.rn);
            if (instruction.opcode == arm64_opcode::fsqrt) return "fsqrt " + prefix + std::to_string(instruction.rd) + ", " + source;
            return "fcmp " + source + ", " + ((instruction.word & 8) ? "#0.0" : prefix + std::to_string(instruction.rm));
        }
        case arm64_opcode::fadd:
        case arm64_opcode::fsub:
        case arm64_opcode::fmul:
        case arm64_opcode::fdiv: {
            std::string prefix = instruction.width == 64 ? "d" : "s";
            return instruction.mnemonic + " " + prefix + std::to_string(instruction.rd) + ", " + prefix + std::to_string(instruction.rn) + ", " + prefix + std::to_string(instruction.rm);
        }
        default: {
            auto logical = arm64_format_logical_immediate(instruction.word);
            return logical.empty() ? ".word " + arm64_hex(instruction.word) : logical;
        }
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
        result.width = 64;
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
        result.mnemonic = result.opcode == arm64_opcode::sub_imm ? "sub" : result.opcode == arm64_opcode::add_imm ? "add" : (word & 0x40000000u ? "cmp" : "cmn");
        if (result.set_flags && result.rd != 31) result.mnemonic += "s";
        uint64_t immediate = (word >> 10) & 0xfffu;
        if (word & 0x00400000u) immediate <<= 12;
        result.immediate = static_cast<int64_t>(immediate);
    } else if ((word & 0x1f200000u) == 0x0b000000u) {
        result.set_flags = (word & 0x20000000u) != 0;
        result.opcode = result.set_flags && result.rd == 31 ? arm64_opcode::cmp_reg : ((word & 0x40000000u) ? arm64_opcode::sub_reg : arm64_opcode::add_reg);
        result.mnemonic = result.opcode == arm64_opcode::sub_reg ? "sub" : result.opcode == arm64_opcode::add_reg ? "add" : (word & 0x40000000u ? "cmp" : "cmn");
        if (result.set_flags && result.rd != 31) result.mnemonic += "s";
        result.shift = static_cast<uint8_t>((word >> 10) & 0x3f);
        result.shift_type = static_cast<uint8_t>((word >> 22) & 0x3);
    } else if ((word & 0x1f800000u) == 0x12800000u) {
        uint8_t opc = static_cast<uint8_t>((word >> 29) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::movn : opc == 2 ? arm64_opcode::movz : opc == 3 ? arm64_opcode::movk : arm64_opcode::unknown;
        result.mnemonic = result.opcode == arm64_opcode::movn ? "movn" : result.opcode == arm64_opcode::movz ? "movz" : result.opcode == arm64_opcode::movk ? "movk" : ".word";
        result.shift = static_cast<uint8_t>(((word >> 21) & 0x3) * 16);
        result.immediate = static_cast<int64_t>((word >> 5) & 0xffffu);
        result.immediate <<= result.shift;
    } else if ((word & 0x1f200000u) == 0x0a000000u) {
        uint8_t opc = static_cast<uint8_t>((word >> 29) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::and_reg : opc == 1 ? arm64_opcode::orr_reg : opc == 2 ? arm64_opcode::eor_reg : arm64_opcode::ands_reg;
        result.mnemonic = result.opcode == arm64_opcode::and_reg ? "and" : result.opcode == arm64_opcode::orr_reg ? "orr" : result.opcode == arm64_opcode::eor_reg ? "eor" : "ands";
        result.shift = static_cast<uint8_t>((word >> 10) & 0x3f);
        result.shift_type = static_cast<uint8_t>((word >> 22) & 0x3);
        if (result.opcode == arm64_opcode::orr_reg && result.rn == 31 && !result.shift && !result.shift_type) result.mnemonic = "mov";
    } else if ((word & 0x3b000000u) == 0x39000000u && (word & 0x04000000u) != 0 && ((word >> 30) & 0x3) >= 2) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        uint8_t opc = static_cast<uint8_t>((word >> 22) & 0x3);
        if (opc > 1) return result;
        result.opcode = opc == 0 ? arm64_opcode::str_fp : arm64_opcode::ldr_fp;
        result.mnemonic = result.opcode == arm64_opcode::str_fp ? "str" : "ldr";
        result.width = size_shift == 3 ? 64 : 32;
        result.immediate = static_cast<int64_t>(((word >> 10) & 0xfffu) << size_shift);
        result.is_fp = true;
    } else if ((word & 0x3b200000u) == 0x38000000u && (word & 0x04000000u) != 0 && ((word >> 30) & 0x3) >= 2) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        uint8_t opc = static_cast<uint8_t>((word >> 22) & 0x3);
        result.pair_mode = (word >> 10) & 3;
        if (opc > 1 || result.pair_mode == 2) return result;
        if (result.pair_mode) {
            result.opcode = opc ? arm64_opcode::ldr_fp : arm64_opcode::str_fp;
            result.mnemonic = opc ? "ldr" : "str";
        } else {
            result.opcode = opc ? arm64_opcode::ldur_fp : arm64_opcode::stur_fp;
            result.mnemonic = opc ? "ldur" : "stur";
        }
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
        result.is_signed_load = opc >= 2;
        if (size_shift == 3 && opc >= 2 || size_shift == 2 && opc == 3) result.opcode = arm64_opcode::unknown;
        else {
            bool scaled = (word >> 24) & 1;
            result.mnemonic = opc ? (scaled ? "ldr" : "ldur") : (scaled ? "str" : "stur");
            if (opc >= 2) result.mnemonic += "s";
            if (size_shift < 2) result.mnemonic += size_shift ? "h" : "b";
            else if (opc == 2) result.mnemonic += "w";
        }
    } else if ((word & 0x3b200000u) == 0x38000000u && (word & 0x04000000u) == 0) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        uint8_t opc = static_cast<uint8_t>((word >> 22) & 0x3);
        result.opcode = opc == 0 ? arm64_opcode::stur : arm64_opcode::ldur;
        result.mnemonic = result.opcode == arm64_opcode::stur ? "stur" : "ldur";
        result.width = static_cast<uint8_t>(8u << size_shift);
        result.immediate = arm64_sign_extend((word >> 12) & 0x1ffu, 9);
        result.is_signed_load = opc >= 2;
        if (size_shift == 3 && opc >= 2 || size_shift == 2 && opc == 3) result.opcode = arm64_opcode::unknown;
        else {
            bool scaled = (word >> 24) & 1;
            result.mnemonic = opc ? (scaled ? "ldr" : "ldur") : (scaled ? "str" : "stur");
            if (opc >= 2) result.mnemonic += "s";
            if (size_shift < 2) result.mnemonic += size_shift ? "h" : "b";
            else if (opc == 2) result.mnemonic += "w";
        }
    } else if ((word & 0x3e000000u) == 0x2c000000u && (word >> 30) < 3) {
        const auto scale = word >> 30;
        const bool load = word & 0x00400000u;
        result.is_fp = true;
        result.pair_mode = (word >> 23) & 3;
        result.opcode = load ? arm64_opcode::ldp_fp : arm64_opcode::stp_fp;
        result.mnemonic = result.pair_mode ? (load ? "ldp" : "stp") : (load ? "ldnp" : "stnp");
        result.width = 32u << scale;
        result.immediate = arm64_sign_extend((word >> 15) & 127u, 7) * (4 << scale);
    } else if ((word & 0x3a000000u) == 0x28000000u && (word & 0x04000000u) == 0) {
        uint8_t size_shift = static_cast<uint8_t>((word >> 30) & 0x3);
        result.opcode = (word & 0x00400000u) ? arm64_opcode::ldp : arm64_opcode::stp;
        result.mnemonic = result.opcode == arm64_opcode::ldp ? "ldp" : "stp";
        result.width = size_shift == 0 ? 32 : 64;
        result.pair_mode = static_cast<uint8_t>((word >> 23) & 0x3);
        result.immediate = arm64_sign_extend((word >> 15) & 0x7fu, 7) * (size_shift == 2 ? 8 : 4);
        if (size_shift == 1 && result.opcode == arm64_opcode::ldp) result.mnemonic = "ldpsw";
    } else if ((word & 0x1fe00c00u) == 0x1a800000u) {
        result.opcode = arm64_opcode::csel;
        result.mnemonic = "csel";
        result.condition = static_cast<uint8_t>((word >> 12) & 0x0f);
    } else if ((word & 0x1fe00000u) == 0x1b000000u) {
        result.opcode = (word & 0x00008000u) ? arm64_opcode::msub : arm64_opcode::madd;
        result.mnemonic = result.opcode == arm64_opcode::msub ? "msub" : "madd";
        result.rt2 = static_cast<uint8_t>((word >> 10) & 0x1f);
    } else if ((word & 0xbfe0fc00u) == 0x0ea01c00u && result.rn == result.rm) {
        result.opcode = arm64_opcode::vector_mov;
        result.mnemonic = "mov";
        result.is_fp = true;
        result.width = (word & 0x40000000u) ? 128 : 64;
    } else if ((word & 0xffbffc00u) == 0x1e21c000u || (word & 0xffa0fc1fu) == 0x1e202000u ||
               (word & 0xffbffc1fu) == 0x1e202008u) {
        const bool root = word & 0x8000u;
        result.opcode = root ? arm64_opcode::fsqrt : arm64_opcode::fcmp;
        result.mnemonic = root ? "fsqrt" : "fcmp";
        result.is_fp = true;
        result.width = (word & 0x00400000u) ? 64 : 32;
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

}
