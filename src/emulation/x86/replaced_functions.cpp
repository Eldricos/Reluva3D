// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Host functions run in place of a program's own, where its bytes are the
// ones a record names (docs/common/x86/replaced-functions.md).

#include "emulation/x86/replaced_functions.h"

#include "common/md5.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace reluva::x86 {

namespace {

constexpr uint32_t kDirectionFlag = 0x400;

// memcpy(destination, source, count), copying forwards: any forward copy
// gives the same bytes unless the destination starts inside the source,
// past its start, which is left to the program's own (its order of loads
// and stores decides those). The flags but DF, EAX, ECX, EDX and the MMX and x87
// registers aren't the program's: its callers don't read them, as the
// function returns nothing (UT2003's, 0x109037f0), and the x87 stack is
// empty across a call.
bool memcpyForward(Cpu &c) {
    const uint32_t to = c.arg(0);
    const uint32_t from = c.arg(1);
    const uint32_t count = c.arg(2);
    if (count && ((to > from && to - from < count) || !c.valid(to, count) || !c.valid(from, count)))
        return false;
    if (count) {
        std::memmove(c.memory().data() + to, c.memory().data() + from, count);
        c.noteWrite(to, count);
    }
    c.setFlags(c.flags() & ~kDirectionFlag); // its CLD
    return true;
}

constexpr std::array<HostFunction, 1> kHostFunctions = {{
    {"memcpy-forward", &memcpyForward, 0},
}};

} // namespace

const HostFunction *hostFunction(std::string_view id) {
    for (const HostFunction &f : kHostFunctions)
        if (f.id == id)
            return &f;
    return nullptr;
}

std::string functionMd5(const Cpu &cpu, const Win32Process::Module &module, uint32_t rva, uint32_t length) {
    const uint32_t address = module.base + rva;
    if (length == 0 || rva + length > module.size || !cpu.valid(address, length))
        return {};
    std::vector<uint8_t> bytes(length);
    for (uint32_t i = 0; i < length; ++i)
        bytes[i] = cpu.read8(address + i);
    const auto moved = uint32_t(module.base - uint32_t(module.image.imageBase));
    // A relocated value may start up to 3 bytes before the function.
    for (uint32_t at : module.image.relocations) {
        if (at + 4 <= rva || at >= rva + length)
            continue;
        const uint32_t value = cpu.read32(module.base + at) - moved;
        for (uint32_t i = 0; i < 4; ++i)
            if (at + i >= rva && at + i < rva + length)
                bytes[at + i - rva] = uint8_t(value >> (8 * i));
    }
    Md5 md5;
    md5.update(bytes.data(), bytes.size());
    return md5.hexDigest();
}

std::vector<std::string> replaceFunctions(Cpu &cpu, const Win32Process::Module &module,
                                          const std::vector<FunctionReplacement> &list) {
    std::vector<std::string> notes;
    for (const FunctionReplacement &r : list) {
        if (text::toLower(r.module) != text::toLower(module.name))
            continue;
        char where[64];
        std::snprintf(where, sizeof where, "%s+%x", module.name.c_str(), r.rva);
        const HostFunction *f = hostFunction(r.with);
        if (!f) {
            notes.push_back(std::string(where) + ": no host function " + r.with);
            continue;
        }
        const std::string md5 = functionMd5(cpu, module, r.rva, r.length);
        if (md5 != r.md5) {
            notes.push_back(std::string(where) + ": its bytes aren't " + r.with + "'s (MD5 " +
                            (md5.empty() ? "none" : md5) + ")");
            continue;
        }
        if (!cpu.replaceFunction(module.base + r.rva, r.length, r.with, f->fn, f->popBytes))
            notes.push_back(std::string(where) + ": not in memory");
    }
    return notes;
}

} // namespace reluva::x86
