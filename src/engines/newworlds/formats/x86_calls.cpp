// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/x86_calls.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <unordered_map>

namespace reluva::newworlds {

namespace {

// Registers in encoding order.
enum Reg { kEax, kEcx, kEdx, kEbx, kEsp, kEbp, kEsi, kEdi };

// What the decoder found in one instruction.
struct Insn {
    int length = 0;
    int op = -1; // the opcode byte; 0x100 + byte for 0x0f xx
    bool opsize16 = false;
    bool addr16 = false;
    bool rep = false; // f2 or f3
    bool hasModrm = false;
    int mod = 0;
    int reg = 0;
    int rm = 0;
    bool hasSib = false;
    // memory operand registers (-1: none)
    int base = -1;
    int index = -1;
    int scale = 0;
    int32_t disp = 0;
    bool hasImm = false;
    uint32_t imm = 0; // sign-extended when the encoding says so
    int32_t rel = 0;  // for relative jumps and calls
    bool relative = false;
};

uint32_t rd32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// Operand shapes of the one-byte opcodes. M: has ModRM; then an immediate:
// b (1 byte), w (2), z (4, or 2 with the 66 prefix), p (far pointer, 6),
// o (a 4-byte memory offset), j (1-byte relative), J (4-byte relative),
// s (2 then 1: enter). X marks a prefix, 0 an opcode the decoder rejects.
constexpr const char *kOneByte[256] = {
    // 00
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "",
    "",
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "",
    "0F",
    // 10
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "",
    "",
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "",
    "",
    // 20
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "X",
    "",
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "X",
    "",
    // 30
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "X",
    "",
    "M",
    "M",
    "M",
    "M",
    "b",
    "z",
    "X",
    "",
    // 40
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // 50
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    // 60
    "",
    "",
    "M",
    "M",
    "X",
    "X",
    "X",
    "X",
    "z",
    "Mz",
    "b",
    "Mb",
    "",
    "",
    "",
    "",
    // 70
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    "j",
    // 80
    "Mb",
    "Mz",
    "Mb",
    "Mb",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    // 90
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "p",
    "",
    "",
    "",
    "",
    "",
    // a0
    "o",
    "o",
    "o",
    "o",
    "",
    "",
    "",
    "",
    "b",
    "z",
    "",
    "",
    "",
    "",
    "",
    "",
    // b0
    "b",
    "b",
    "b",
    "b",
    "b",
    "b",
    "b",
    "b",
    "z",
    "z",
    "z",
    "z",
    "z",
    "z",
    "z",
    "z",
    // c0
    "Mb",
    "Mb",
    "w",
    "",
    "M",
    "M",
    "Mb",
    "Mz",
    "s",
    "",
    "w",
    "",
    "",
    "b",
    "",
    "",
    // d0
    "M",
    "M",
    "M",
    "M",
    "b",
    "b",
    "",
    "",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    "M",
    // e0
    "j",
    "j",
    "j",
    "j",
    "b",
    "b",
    "b",
    "b",
    "J",
    "J",
    "p",
    "j",
    "",
    "",
    "",
    "",
    // f0
    "X",
    "",
    "X",
    "X",
    "",
    "",
    "M",
    "M",
    "",
    "",
    "",
    "",
    "",
    "",
    "M",
    "M",
};

// The two-byte (0f xx) opcodes: M (ModRM), Mb (ModRM and a byte), J
// (4-byte relative), "" (nothing more), 0 (rejected).
const char *twoByte(int b) {
    if (b == 0x38 || b == 0x3a || b == 0x04 || b == 0x0a || b == 0x0c || (b >= 0x24 && b <= 0x27) || b == 0x0f ||
        (b >= 0x39 && b <= 0x3f) || b == 0xff)
        return nullptr;
    if (b == 0x06 || b == 0x08 || b == 0x09 || b == 0x0b || b == 0x0e || (b >= 0x30 && b <= 0x37) || b == 0x77 ||
        b == 0xa0 || b == 0xa1 || b == 0xa2 || b == 0xa8 || b == 0xa9 || b == 0xaa || (b >= 0xc8 && b <= 0xcf))
        return "";
    if ((b >= 0x70 && b <= 0x73) || b == 0xa4 || b == 0xac || b == 0xba || b == 0xc2 || (b >= 0xc4 && b <= 0xc6))
        return "Mb";
    if (b >= 0x80 && b <= 0x8f)
        return "J";
    return "M";
}

bool decode(const uint8_t *c, size_t avail, Insn &in) {
    size_t p = 0;
    in = Insn{};
    for (;; ++p) {
        if (p >= avail || p > 14)
            return false;
        const uint8_t b = c[p];
        if (b == 0x66)
            in.opsize16 = true;
        else if (b == 0x67)
            in.addr16 = true;
        else if (b == 0xf2 || b == 0xf3)
            in.rep = true;
        else if (b == 0xf0 || b == 0x26 || b == 0x2e || b == 0x36 || b == 0x3e || b == 0x64 || b == 0x65)
            ;
        else
            break;
    }
    const char *shape;
    const uint8_t first = c[p++];
    if (first == 0x0f) {
        if (p >= avail)
            return false;
        in.op = 0x100 + c[p++];
        shape = twoByte(in.op - 0x100);
    } else {
        in.op = first;
        shape = kOneByte[first];
        if (shape[0] == 'X' || shape[0] == '0')
            return false;
    }
    if (!shape)
        return false;
    if (*shape == 'M') {
        ++shape;
        if (p >= avail)
            return false;
        const uint8_t m = c[p++];
        in.hasModrm = true;
        in.mod = m >> 6;
        in.reg = m >> 3 & 7;
        in.rm = m & 7;
        if (in.mod != 3) {
            if (in.addr16) {
                // 16-bit addressing: no SIB; the registers don't matter here.
                const int dispSize = in.mod == 1 ? 1 : in.mod == 2 || (in.mod == 0 && in.rm == 6) ? 2 : 0;
                if (p + dispSize > avail)
                    return false;
                p += dispSize;
            } else {
                in.base = in.rm;
                if (in.rm == 4) {
                    if (p >= avail)
                        return false;
                    const uint8_t s = c[p++];
                    in.hasSib = true;
                    in.scale = s >> 6;
                    in.index = (s >> 3 & 7) == 4 ? -1 : (s >> 3 & 7);
                    in.base = s & 7;
                    if (in.mod == 0 && in.base == 5)
                        in.base = -1; // disp32 with no base
                } else if (in.mod == 0 && in.rm == 5) {
                    in.base = -1;
                }
                const int dispSize = in.mod == 1 ? 1 : in.mod == 2 || in.base == -1 ? 4 : 0;
                if (p + dispSize > avail)
                    return false;
                if (dispSize == 1)
                    in.disp = int8_t(c[p]);
                else if (dispSize == 4)
                    in.disp = int32_t(rd32(c + p));
                p += dispSize;
            }
        }
        // Encodings no instruction has (they turn up when the walk reads data).
        if (in.op < 0x100 && (((first == 0xc6 || first == 0xc7 || first == 0x8f) && in.reg != 0) ||
                              (first == 0xfe && in.reg > 1) || (first == 0xff && in.reg == 7)))
            return false;
        // f6/f7 /0 and /1 (test) carry an immediate.
        if ((first == 0xf6 || first == 0xf7) && in.op < 0x100 && in.reg <= 1)
            shape = first == 0xf6 ? "b" : "z";
    }
    auto take = [&](size_t n, bool sign) {
        if (p + n > avail)
            return false;
        uint32_t v = 0;
        for (size_t i = 0; i < n; ++i)
            v |= uint32_t(c[p + i]) << (8 * i);
        if (sign && n == 1)
            v = uint32_t(int32_t(int8_t(v)));
        else if (sign && n == 2)
            v = uint32_t(int32_t(int16_t(v)));
        in.imm = v;
        in.hasImm = true;
        p += n;
        return true;
    };
    for (; *shape; ++shape) {
        bool ok = true;
        switch (*shape) {
        case 'b':
            ok = take(1, true);
            break;
        case 'w':
            ok = take(2, false);
            break;
        case 'z':
            ok = take(in.opsize16 ? 2 : 4, true);
            break;
        case 'o':
            ok = take(in.addr16 ? 2 : 4, false);
            break;
        case 'p': // offset, then a 2-byte segment
            ok = take(in.opsize16 ? 2 : 4, false) && p + 2 <= avail;
            p += 2;
            break;
        case 's':
            ok = take(2, false) && take(1, false);
            break;
        case 'j':
            ok = take(1, true);
            in.rel = int32_t(in.imm);
            in.relative = true;
            break;
        case 'J':
            ok = take(in.opsize16 ? 2 : 4, true);
            in.rel = int32_t(in.imm);
            in.relative = true;
            break;
        default:
            return false;
        }
        if (!ok)
            return false;
    }
    in.length = int(p);
    return true;
}

// The walk's model of one function's registers and stack.
struct State {
    std::array<X86Value, 8> regs{};
    // Stack cells, oldest first; esp points at the last.
    std::vector<X86Value> stack;
    // The call that built an object at a cell (by index), for in-place objects.
    std::unordered_map<uint32_t, int> objects;

    void reset() {
        regs = {};
        stack.clear();
        objects.clear();
    }
    uint32_t top() const { return uint32_t(stack.size()); } // index one past esp's cell
    // The cell index at [esp + disp]; false if outside the cells the walk knows.
    bool cellAt(int32_t disp, uint32_t &cell) const {
        if (disp < 0 || disp % 4 != 0 || uint32_t(disp / 4) >= stack.size())
            return false;
        cell = top() - 1 - uint32_t(disp / 4);
        return true;
    }
    X86Value stackAddress(uint32_t cell) const {
        X86Value v{X86Value::Kind::kStack, cell, -1};
        if (auto it = objects.find(cell); it != objects.end())
            v.object = it->second;
        return v;
    }
    void push(X86Value v) { stack.push_back(v); }
    X86Value pop() {
        if (stack.empty())
            return {};
        X86Value v = stack.back();
        objects.erase(top() - 1);
        stack.pop_back();
        return v;
    }
    void grow(uint32_t bytes) { stack.resize(stack.size() + bytes / 4); }
    void shrink(uint32_t bytes) {
        for (uint32_t i = 0; i < bytes / 4 && !stack.empty(); ++i)
            pop();
    }
    // The cell disp bytes above cell base; false if outside the cells the walk knows.
    bool offsetCell(uint32_t base, int32_t disp, uint32_t &cell) const {
        if (disp % 4 != 0)
            return false;
        const int64_t c = int64_t(base) - disp / 4;
        if (c < 0 || c >= int64_t(stack.size()))
            return false;
        cell = uint32_t(c);
        return true;
    }
    // The cell a register points at: esp's, or a stack address it holds (ebp in a frame).
    bool regCell(int r, uint32_t &cell) const {
        if (r == kEsp) {
            if (stack.empty())
                return false;
            cell = top() - 1;
            return true;
        }
        if (r < 0 || regs[size_t(r)].kind != X86Value::Kind::kStack)
            return false;
        cell = regs[size_t(r)].v;
        return true;
    }
    // The stack cell a memory operand names, if it names one.
    bool memCell(const Insn &in, uint32_t &cell) const {
        uint32_t base;
        return in.hasModrm && in.mod != 3 && in.index < 0 && regCell(in.base, base) && offsetCell(base, in.disp, cell);
    }
    // What a load from a memory operand gives when it is a stack cell: the
    // value stored there if the walk knows it, else a field of the local
    // object the cell belongs to.
    X86Value load(const Insn &in) const {
        uint32_t cell;
        if (!memCell(in, cell))
            return {};
        if (stack[cell].kind != X86Value::Kind::kUnknown)
            return stack[cell];
        // The object starting nearest at or above this cell (objects run to lower cells).
        for (uint32_t start = cell, n = 0; n < 64 && start < stack.size(); ++start, ++n)
            if (auto it = objects.find(start); it != objects.end())
                return {X86Value::Kind::kField, (start - cell) * 4, it->second};
        return {};
    }
};

// Registers an instruction writes (as a mask), for the ones the walk
// doesn't model, so stale values are never used.
uint32_t clobbers(const Insn &in) {
    const uint32_t eaxEdx = 1u << kEax | 1u << kEdx;
    const int op = in.op;
    const uint32_t rmReg = in.hasModrm && in.mod == 3 ? 1u << in.rm : 0;
    const uint32_t regReg = in.hasModrm ? 1u << in.reg : 0;
    if (op < 0x40 && (op & 7) < 6 && op != 0x0f) {
        const int alu = op >> 3; // add or adc and sub xor... cmp is 7
        if (alu == 7)
            return 0;
        if ((op & 7) == 4 || (op & 7) == 5)
            return 1u << kEax;
        return (op & 2) ? regReg : rmReg;
    }
    if (op >= 0x40 && op < 0x50)
        return 1u << (op & 7);
    if (op == 0x69 || op == 0x6b || op == 0x10f || op == 0x1af || (op >= 0x1b6 && op <= 0x1bf) ||
        (op >= 0x140 && op < 0x150) || op == 0x1bc || op == 0x1bd)
        return regReg;
    if (op == 0x80 || op == 0x81 || op == 0x83)
        return in.reg == 7 ? 0 : rmReg;
    if (op == 0x86 || op == 0x87)
        return regReg | rmReg;
    if (op == 0x8a || op == 0x8b || op == 0x8d)
        return regReg;
    if (op == 0x88 || op == 0x89 || op == 0x8c || op == 0x8f || op == 0xc6 || op == 0xc7)
        return rmReg;
    if (op >= 0x90 && op < 0x98)
        return 1u << kEax | 1u << (op & 7);
    if (op == 0x98 || op == 0x99)
        return eaxEdx;
    if (op >= 0xa0 && op <= 0xaf)
        return 1u << kEax | 1u << kEcx | 1u << kEsi | 1u << kEdi;
    if ((op >= 0xb0 && op < 0xb8))
        return 1u << (op & 3);
    if (op == 0xc0 || op == 0xc1 || (op >= 0xd0 && op <= 0xd3))
        return rmReg;
    if (op == 0xf6 || op == 0xf7)
        return in.reg <= 1 ? 0 : in.reg <= 3 ? rmReg : eaxEdx;
    if (op == 0xfe || op == 0xff)
        return in.reg <= 1 ? rmReg : 0;
    if (op >= 0x190 && op < 0x1a0)
        return rmReg;
    if (op == 0x1a2 || op == 0x131)
        return eaxEdx | 1u << kEcx | 1u << kEbx;
    if (op == 0xdf || op == 0xdd || op == 0xd9 || op == 0xdb)
        return 1u << kEax; // fnstsw ax and friends
    if (op == 0x1a3 || op == 0x1ab || op == 0x1b3 || op == 0x1bb || op == 0x1ba || op == 0x1a4 || op == 0x1a5 ||
        op == 0x1ac || op == 0x1ad || op == 0x1b0 || op == 0x1b1 || op == 0x1c0 || op == 0x1c1)
        return rmReg | 1u << kEax;
    if (op >= 0x1c8 && op <= 0x1cf)
        return 1u << (op & 7);
    return 0;
}

uint32_t target(uint32_t va, const Insn &in) {
    return va + uint32_t(in.length) + uint32_t(in.rel);
}

// The compiler's stack probe (called with a large frame's size in eax; it
// moves esp down by that much): push ecx; cmp eax, 0x1000.
bool isStackProbe(const ExeImage &exe, uint32_t va) {
    static constexpr uint8_t kStart[] = {0x51, 0x3d, 0x00, 0x10, 0x00, 0x00};
    const uint8_t *p = exe.data(va);
    return p && exe.available(va) >= sizeof kStart && std::equal(std::begin(kStart), std::end(kStart), p);
}

} // namespace

int x86Length(const uint8_t *code, size_t avail) {
    Insn in;
    return decode(code, avail, in) ? in.length : 0;
}

int x86CalleeArgBytes(const ExeImage &exe, uint32_t va) {
    for (int hops = 0; hops < 8; ++hops) {
        uint32_t at = va;
        bool jumped = false;
        for (int n = 0; n < 4000; ++n) {
            Insn in;
            if (!exe.inCode(at) || !decode(exe.data(at), exe.available(at), in))
                return -1;
            if (in.op == 0xc3)
                return 0;
            if (in.op == 0xc2)
                return int(in.imm & 0xffff);
            if ((in.op == 0xe9 || in.op == 0xeb) && n == 0) {
                va = target(at, in);
                jumped = true;
                break;
            }
            at += uint32_t(in.length);
        }
        if (!jumped)
            return -1;
    }
    return -1;
}

std::vector<X86Call> x86ScanCalls(const ExeImage &exe, uint32_t begin, uint32_t end, std::vector<X86Copy> *copies,
                                  std::vector<X86Store> *stores) {
    std::vector<X86Call> calls;
    std::unordered_map<uint32_t, int> argBytes;
    State st;
    uint32_t at = begin;
    while (at < end) {
        Insn in;
        if (!exe.inCode(at) || !decode(exe.data(at), std::min<size_t>(exe.available(at), end - at), in)) {
            st.reset();
            ++at;
            continue;
        }
        const uint32_t next = at + uint32_t(in.length);
        const int op = in.op;
        auto &R = st.regs;
        auto regValue = [&](int r) {
            if (r != kEsp)
                return R[size_t(r)];
            return st.stack.empty() ? X86Value{} : st.stackAddress(st.top() - 1);
        };

        if (op == 0x6a || op == 0x68) {
            st.push(X86Value::imm(in.imm));
        } else if (op >= 0x50 && op < 0x58) {
            st.push(regValue(op & 7));
        } else if (op >= 0x58 && op < 0x60) {
            const X86Value v = st.pop();
            if ((op & 7) != kEsp)
                R[size_t(op & 7)] = v;
        } else if (op == 0xff && in.reg == 6) { // push r/m32
            uint32_t cell;
            st.push(in.mod == 3 ? regValue(in.rm) : st.memCell(in, cell) ? st.stack[cell] : X86Value{});
        } else if (op >= 0xb8 && op < 0xc0) {
            R[size_t(op & 7)] = X86Value::imm(in.imm);
        } else if ((op == 0x31 || op == 0x33) && in.mod == 3 && in.reg == in.rm) {
            R[size_t(in.reg)] = X86Value::imm(0);
        } else if (op == 0x8b && !in.opsize16) { // mov reg, r/m
            const X86Value v = in.mod == 3 ? regValue(in.rm) : st.load(in);
            if (in.reg != kEsp)
                R[size_t(in.reg)] = v;
        } else if (op == 0x89 && !in.opsize16) { // mov r/m, reg
            uint32_t cell;
            const X86Value v = regValue(in.reg);
            if (in.mod == 3 && in.rm != kEsp)
                R[size_t(in.rm)] = v;
            else if (st.memCell(in, cell))
                st.stack[cell] = v;
            else if (stores && in.mod != 3 && in.base < 0 && in.index < 0 && v.known())
                stores->push_back({uint32_t(in.disp), v.v, at});
            else if (copies && in.mod != 3 && in.base < 0 && in.index < 0 && v.kind == X86Value::Kind::kField) {
                const uint32_t start = uint32_t(in.disp) - v.v;
                if (copies->empty() || copies->back().address != start || copies->back().object != v.object)
                    copies->push_back({start, v.object});
            }
        } else if (op == 0xc7 && !in.opsize16) { // mov r/m, imm32
            uint32_t cell;
            if (in.mod == 3 && in.rm != kEsp)
                R[size_t(in.rm)] = X86Value::imm(in.imm);
            else if (st.memCell(in, cell))
                st.stack[cell] = X86Value::imm(in.imm);
            else if (stores && in.base < 0 && in.index < 0)
                stores->push_back({uint32_t(in.disp), in.imm, at});
        } else if (op == 0x8d) { // lea
            uint32_t cell;
            X86Value v;
            if (st.memCell(in, cell))
                v = st.stackAddress(cell);
            else if (in.base >= 0 && in.index < 0 && R[size_t(in.base)].known())
                v = X86Value::imm(R[size_t(in.base)].v + uint32_t(in.disp));
            else if (in.base < 0 && in.index < 0)
                v = X86Value::imm(uint32_t(in.disp));
            if (in.reg != kEsp)
                R[size_t(in.reg)] = v;
        } else if ((op == 0x81 || op == 0x83) && in.mod == 3 && in.rm == kEsp && (in.reg == 0 || in.reg == 5)) {
            if (in.reg == 5)
                st.grow(in.imm);
            else
                st.shrink(in.imm);
        } else if ((op == 0x81 || op == 0x83) && in.mod == 3 && (in.reg == 0 || in.reg == 5) &&
                   R[size_t(in.rm)].known()) {
            R[size_t(in.rm)].v += in.reg == 0 ? in.imm : uint32_t(-int32_t(in.imm));
        } else if (op >= 0x40 && op < 0x50 && (op & 7) != kEsp) {
            X86Value &r = R[size_t(op & 7)];
            if (r.known())
                r.v += op < 0x48 ? 1 : uint32_t(-1);
        } else if (op == 0xe8 && isStackProbe(exe, target(at, in))) {
            // The stack probe: allocates eax bytes of frame.
            if (R[kEax].known() && R[kEax].v < 0x100000)
                st.grow(R[kEax].v);
            else
                st.reset();
        } else if (op == 0xe8) {
            const uint32_t to = target(at, in);
            auto it = argBytes.find(to);
            if (it == argBytes.end())
                it = argBytes.emplace(to, x86CalleeArgBytes(exe, to)).first;
            X86Call call;
            call.site = at;
            call.target = to;
            call.self = R[kEcx];
            const int n = it->second > 0 ? it->second / 4 : 0;
            for (int i = 0; i < n; ++i) {
                uint32_t cell;
                if (!st.cellAt(4 * i, cell)) {
                    call.args.push_back({});
                    continue;
                }
                if (auto o = st.objects.find(cell); o != st.objects.end()) {
                    call.args.push_back({X86Value::Kind::kInPlace, cell, o->second});
                } else {
                    // A pointer to a local: the object there now (it may have been built after the push).
                    X86Value v = st.stack[cell];
                    if (v.kind == X86Value::Kind::kStack)
                        v = st.stackAddress(v.v);
                    call.args.push_back(v);
                }
            }
            // An object built in place: ecx points at a stack cell.
            const int index = int(calls.size());
            if (call.self.kind == X86Value::Kind::kStack)
                st.objects[call.self.v] = index;
            calls.push_back(std::move(call));
            if (it->second < 0)
                st.reset(); // can't tell how much it takes
            else
                st.shrink(uint32_t(it->second));
            // A constructor returns its object.
            const X86Value self = calls.back().self;
            R[kEax] = R[kEcx] = R[kEdx] = {};
            if (self.kind == X86Value::Kind::kStack || self.kind == X86Value::Kind::kImm)
                R[kEax] = self;
        } else if (op == 0xc3 || op == 0xc2 || op == 0xe9 || op == 0xeb ||
                   (op == 0xff && (in.reg == 4 || in.reg == 5))) {
            st.reset();
        } else if (op == 0xff && (in.reg == 2 || in.reg == 3)) { // indirect call: its arguments are unknown
            R[kEax] = R[kEcx] = R[kEdx] = {};
        } else {
            const uint32_t mask = clobbers(in);
            for (int r = 0; r < 8; ++r)
                if (mask & (1u << r) && r != kEsp)
                    R[size_t(r)] = {};
            if (in.hasModrm && in.mod == 3 && in.rm == kEsp && op != 0x39 && op != 0x3b && op != 0x85)
                st.reset(); // esp changed in a way the walk doesn't follow
        }
        // A stack cell written by anything else the walk doesn't model.
        if (in.hasModrm && in.mod != 3 && op != 0x89 && op != 0xc7 && op != 0x8d && op != 0x8b && op != 0xff &&
            (op & 0xc7) != 0x02 && (op & 0xc7) != 0x03 && op != 0x38 && op != 0x39 && op != 0x3a && op != 0x3b &&
            op != 0x84 && op != 0x85 && !(op == 0x80 || op == 0x81 || op == 0x83 ? in.reg == 7 : false)) {
            uint32_t cell;
            if (st.memCell(in, cell))
                st.stack[cell] = {};
        }
        at = next;
    }
    return calls;
}

} // namespace reluva::newworlds
