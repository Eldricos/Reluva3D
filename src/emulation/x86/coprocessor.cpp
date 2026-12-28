// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/coprocessor.h"

#include "common/bytes.h"

#include <cmath>
#include <cstring>

namespace reluva::x86 {

namespace {

// Where things are in its memory: 8 bytes of code for each opcode and
// ModRM, the operand, the stack.
constexpr uint32_t kCode = 0x1000;
constexpr uint32_t kOperand = 0x5000;
constexpr uint32_t kStack = 0x7000;
constexpr uint32_t kCpuMemory = 0x20000;

constexpr uint32_t kEnvironment16 = 14;
constexpr uint32_t kEnvironment32 = 28;
constexpr uint32_t kRegisters = 80;

// The control, status and tag words, and the four after them (the last
// instruction and operand's addresses): 32 bits apart as Cpu has them, 16
// in 16-bit code.
void widenEnvironment(const uint8_t *from, uint8_t *to) {
    std::memset(to, 0, kEnvironment32);
    for (size_t i = 0; i < 7; ++i)
        std::memcpy(to + i * 4, from + i * 2, 2);
}
void narrowEnvironment(const uint8_t *from, uint8_t *to) {
    for (size_t i = 0; i < 7; ++i)
        std::memcpy(to + i * 2, from + i * 4, 2);
}

} // namespace

Coprocessor::Coprocessor() : _cpu(kCpuMemory) {
    _cpu.setStack(kStack);
}

Coprocessor::Access Coprocessor::access(uint8_t opcode, int reg, int operandSize) {
    const uint32_t environment = operandSize == 4 ? kEnvironment32 : kEnvironment16;
    switch (opcode) {
    case 0xd8:
    case 0xda:
        return {4, false};
    case 0xdc:
        return {8, false};
    case 0xde:
        return {2, false};
    case 0xd9: {
        const std::array<Access, 8> all = {
            {{4, false}, {}, {4, true}, {4, true}, {environment, false}, {2, false}, {environment, true}, {2, true}}};
        return all[size_t(reg)];
    }
    case 0xdb: {
        static constexpr std::array<Access, 8> kAll = {
            {{4, false}, {}, {4, true}, {4, true}, {}, {10, false}, {}, {10, true}}};
        return kAll[size_t(reg)];
    }
    case 0xdd: {
        const uint32_t state = environment + kRegisters;
        const std::array<Access, 8> all = {
            {{8, false}, {}, {8, true}, {8, true}, {state, false}, {}, {state, true}, {2, true}}};
        return all[size_t(reg)];
    }
    default: {
        static constexpr std::array<Access, 8> kAll = {
            {{2, false}, {}, {2, true}, {2, true}, {10, false}, {8, false}, {10, true}, {8, true}}};
        return kAll[size_t(reg)];
    }
    }
}

Error Coprocessor::execute(uint8_t opcode, uint8_t modrm) {
    const uint32_t slot = uint32_t(opcode - 0xd8) << 8 | modrm;
    const uint32_t code = kCode + slot * 8;
    if (!_assembled[slot]) {
        _assembled[slot] = true;
        _cpu.write8(code, opcode);
        _cpu.write8(code + 1, modrm);
        const bool memory = modrm < 0xc0;
        if (memory)
            _cpu.write32(code + 2, kOperand);
        _cpu.write8(code + (memory ? 6 : 2), 0xc3); // RET
    }
    uint32_t result = 0;
    return _cpu.call(code, {}, result);
}

Error Coprocessor::run(uint8_t opcode, uint8_t modrm, uint16_t &ax) {
    if (Error e = execute(opcode, modrm))
        return e;
    if (opcode == 0xdf && modrm == 0xe0)
        ax = uint16_t(_cpu.reg[Cpu::EAX]);
    return Error::success();
}

Error Coprocessor::runOnMemory(uint8_t opcode, int reg, int operandSize, uint8_t *operand) {
    const Access a = access(opcode, reg, operandSize);
    uint8_t *buffer = _cpu.memory().data() + kOperand;
    const auto modrm = uint8_t(reg << 3 | 5); // [disp32]
    // FBLD and FBSTP, by way of 64-bit integers: 18 digits fit.
    if (opcode == 0xdf && reg == 4) {
        int64_t value = 0;
        for (int i = 8; i >= 0; --i)
            value = value * 100 + (operand[i] >> 4) * 10 + (operand[i] & 15);
        value = operand[9] & 0x80 ? -value : value;
        writeLE32(buffer, uint32_t(value));
        writeLE32(buffer + 4, uint32_t(uint64_t(value) >> 32));
        return execute(0xdf, 5 << 3 | 5);
    }
    if (opcode == 0xdf && reg == 6) {
        const bool negative = std::signbit(_cpu.fpu.regs[_cpu.fpu.top]); // of a zero too
        if (Error e = execute(0xdf, 7 << 3 | 5))
            return e;
        const auto value = int64_t(readLE64(buffer));
        uint64_t digits = value < 0 ? uint64_t(0) - uint64_t(value) : uint64_t(value);
        if (digits > 999999999999999999u) { // the "indefinite" number
            std::memset(operand, 0, 7);
            operand[7] = 0xc0;
            operand[8] = operand[9] = 0xff;
            return Error::success();
        }
        for (int i = 0; i < 9; ++i, digits /= 100)
            operand[i] = uint8_t(digits / 10 % 10 << 4 | digits % 10);
        operand[9] = negative ? 0x80 : 0;
        return Error::success();
    }
    // The environment by itself, or with the registers after it.
    const bool narrow = a.size == kEnvironment16 || a.size == kEnvironment16 + kRegisters;
    if (!a.writes) {
        if (narrow) {
            widenEnvironment(operand, buffer);
            std::memcpy(buffer + kEnvironment32, operand + kEnvironment16, a.size - kEnvironment16);
        } else {
            std::memcpy(buffer, operand, a.size);
        }
        return execute(opcode, modrm);
    }
    if (Error e = execute(opcode, modrm))
        return e;
    if (narrow) {
        narrowEnvironment(buffer, operand);
        std::memcpy(operand + kEnvironment16, buffer + kEnvironment32, a.size - kEnvironment16);
    } else {
        std::memcpy(operand, buffer, a.size);
    }
    return Error::success();
}

} // namespace reluva::x86
