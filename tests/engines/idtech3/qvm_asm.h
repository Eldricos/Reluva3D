// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/vm/qvm.h"

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

// Small id Tech 3 programs (.qvm) for the tests, put together instruction
// by instruction.
namespace reluva::idtech3::fixtures {

// Builds a QVM from instructions, initialised data and literals.
struct QvmAsm {
    std::vector<std::pair<uint8_t, int32_t>> code;
    std::vector<uint8_t> data;
    std::vector<uint8_t> lit;
    int32_t bss = 0;
    int add(uint8_t op, int32_t operand = 0) {
        code.emplace_back(op, operand);
        return int(code.size()) - 1;
    }
    std::vector<uint8_t> build(int32_t magic = 0x12721444) const {
        std::vector<uint8_t> bytes;
        for (const auto &[op, v] : code) {
            bytes.push_back(op);
            const int n = qvmop::operandSize(op);
            for (int i = 0; i < n; ++i)
                bytes.push_back(uint8_t(uint32_t(v) >> (8 * i)));
        }
        while (bytes.size() % 4)
            bytes.push_back(0);
        std::vector<uint8_t> out;
        auto i32 = [&](int32_t x) {
            for (int i = 0; i < 4; ++i)
                out.push_back(uint8_t(uint32_t(x) >> (8 * i)));
        };
        const int32_t header = 32;
        i32(magic);
        i32(int32_t(code.size()));
        i32(header);
        i32(int32_t(bytes.size()));
        i32(header + int32_t(bytes.size()));
        i32(int32_t(data.size()));
        i32(int32_t(lit.size()));
        i32(bss);
        out.insert(out.end(), bytes.begin(), bytes.end());
        out.insert(out.end(), data.begin(), data.end());
        out.insert(out.end(), lit.begin(), lit.end());
        return out;
    }
};

// A program that does each command's part of `commands`, then gives 0.
inline std::vector<uint8_t>
commandProgram(const std::vector<std::pair<int32_t, std::function<void(QvmAsm &)>>> &commands, int32_t memory = 4096) {
    using namespace qvmop;
    constexpr int32_t kFrame = 64;
    QvmAsm a;
    a.bss = memory;
    a.add(kEnter, kFrame);
    for (const auto &[command, part] : commands) {
        a.add(kLocal, kFrame + 8), a.add(kLoad4), a.add(kConst, command);
        const int other = a.add(kNe, 0);
        part(a);
        a.add(kConst, 0), a.add(kLeave, kFrame);
        a.code[size_t(other)].second = int32_t(a.code.size());
    }
    a.add(kConst, 0), a.add(kLeave, kFrame);
    return a.build();
}

// A system call with these arguments, its result dropped.
inline void systemCall(QvmAsm &a, int32_t number, const std::vector<int32_t> &args) {
    using namespace qvmop;
    for (size_t i = 0; i < args.size(); ++i)
        a.add(kConst, args[i]), a.add(kArg, 8 + 4 * int32_t(i));
    a.add(kConst, -1 - number), a.add(kCall), a.add(kPop);
}

} // namespace reluva::idtech3::fixtures
