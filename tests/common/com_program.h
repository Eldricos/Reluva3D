// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A process to call COM methods in by their names, as a program would
// through its interfaces' tables.

#pragma once

#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace reluva::test {

struct ComProgram {
    x86::Cpu cpu{48u << 20, 2 * x86::Cpu::kUsualNatives};
    x86::Win32Process process{cpu};

    uint32_t memory(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        std::memset(cpu.memory().data() + a, 0, size);
        return a;
    }
    uint32_t guid(const std::string &g) {
        const uint32_t a = memory(16);
        x86::ComHost::writeGuid(cpu, a, g);
        return a;
    }
    // A method's name, "Interface::Method"; empty past the vtable's end.
    std::string method(uint32_t pointer, uint32_t index) const {
        const std::string *name = cpu.nativeName(cpu.read32(cpu.read32(pointer) + 4 * index));
        return name ? *name : std::string();
    }
    std::string interfaceOf(uint32_t pointer) const {
        const std::string first = method(pointer, 0);
        return first.substr(0, first.find("::"));
    }
    // Calls a method by its name; its result, or all ones if the call failed.
    uint32_t call(uint32_t pointer, const std::string &name, std::vector<uint32_t> args) {
        args.insert(args.begin(), pointer);
        const std::string in = interfaceOf(pointer);
        uint32_t r = 0xffffffffu;
        for (uint32_t i = 0; method(pointer, i).rfind(in + "::", 0) == 0; ++i)
            if (method(pointer, i) == in + "::" + name) {
                CHECK(!cpu.call(cpu.read32(cpu.read32(pointer) + 4 * i), args, r));
                return r;
            }
        test::fail(in + " has no " + name);
        return r;
    }
};

} // namespace reluva::test
