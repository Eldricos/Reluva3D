// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/module_loader.h"

#include "emulation/dos/dpmi.h"
#include "emulation/x86/cpu.h"

#include <array>
#include <cctype>
#include <cstring>

namespace reluva::dos {

namespace {

using x86::Cpu;

// Where things are in the block, from place()'s address. The kernel's
// fields are where GTA's demo reads them (its search at 119EE8h).
constexpr uint32_t kPackageList = 0x42; // the first package's 16:16 pointer
constexpr uint32_t kPackage = 0x80;     // in the kernel's segment
constexpr uint32_t kPackageName = 0xc0;
constexpr uint32_t kData = 0x100; // the package's segment
constexpr uint32_t kDataBytes = 0x200;
constexpr uint32_t kCode = 0x400;
constexpr uint32_t kStubBytes = 4;
// The demo (11A0B4h) patches a package segment's loader to take DLLs. It
// needs the refusal it patches, with "DOS/4G" in the 32 bytes before;
// the patches of the loader's code it looks for, in a code segment of
// 100h bytes or more, are skipped in a smaller one.
constexpr uint32_t kBrand = 0x150;
constexpr uint32_t kRefusal = 0x160;

constexpr std::array<const char *, 4> kNames = {"LINEXE_LOADMODULE", "LINEXE_FREEMODULE", "LINEXE_GETMODHANDLE",
                                                "LINEXE_GETPROCADDR"};

void put(Cpu &cpu, uint32_t at, const void *bytes, size_t size) {
    std::memcpy(cpu.memory().data() + at, bytes, size);
    cpu.noteWrite(at, uint32_t(size));
}

void put16(Cpu &cpu, uint32_t at, uint16_t v) {
    const std::array<uint8_t, 2> b = {uint8_t(v), uint8_t(v >> 8)};
    put(cpu, at, b.data(), b.size());
}

std::string upper(std::string s) {
    for (char &c : s)
        c = char(std::toupper(uint8_t(c)));
    return s;
}

// A selector's base; 0 for one that isn't there.
uint32_t baseOf(const Dpmi &dpmi, uint16_t selector) {
    const Dpmi::Descriptor *d = dpmi.descriptor(selector);
    return d ? d->base : 0;
}

} // namespace

Error ModuleLoader::place(Cpu &cpu, Dpmi &dpmi, uint32_t at, uint8_t vector) {
    if (!cpu.valid(at, kBytes))
        return Error::fail("there's no memory for DOS/16M's module loader");
    _at = at;
    _vector = vector;
    _kernel = dpmi.allocate(at, kData - 1, 0xf2, true);
    _package = dpmi.allocate(at + kData, kDataBytes - 1, 0xf2, true);
    _code = dpmi.allocate(at + kCode, kProcedures * kStubBytes - 1, 0xfa, true);
    if (!_kernel || !_package || !_code)
        return Error::fail("there are no selectors for DOS/16M's module loader");
    std::memset(cpu.memory().data() + at, 0, kBytes);
    cpu.noteWrite(at, kBytes);

    // The kernel: its list of packages, of one.
    put16(cpu, at + kPackageList, uint16_t(kPackage));
    put16(cpu, at + kPackageList + 2, _kernel);
    // The package: no next one, its name, and its procedures (a count,
    // then a 16:16 pointer to 8-byte entries: a name's and a procedure's
    // 16:16 pointers).
    const char name[] = "LINEXE_LOADER";
    put(cpu, at + kPackageName, name, sizeof name);
    put16(cpu, at + kPackage + 4, uint16_t(kPackageName));
    put16(cpu, at + kPackage + 6, _kernel);
    put16(cpu, at + kPackage + 0x10, uint16_t(kNames.size()));
    put16(cpu, at + kPackage + 0x12, 0);
    put16(cpu, at + kPackage + 0x14, _package);
    uint32_t names = uint32_t(kNames.size()) * 8;
    for (size_t i = 0; i < kNames.size(); ++i) {
        const uint32_t entry = at + kData + uint32_t(i) * 8;
        put16(cpu, entry, uint16_t(names));
        put16(cpu, entry + 2, _package);
        put16(cpu, entry + 4, uint16_t(i * kStubBytes));
        put16(cpu, entry + 6, _code);
        put(cpu, at + kData + names, kNames[i], std::strlen(kNames[i]) + 1);
        names += uint32_t(std::strlen(kNames[i])) + 1;
    }
    const char brand[] = "DOS/4GW";
    const char refusal[] = "DLL modules not supported";
    put(cpu, at + kData + kBrand, brand, sizeof brand);
    put(cpu, at + kData + kRefusal, refusal, sizeof refusal);
    // Each procedure: INT `vector`, which call() answers, then RETF.
    for (uint32_t i = 0; i < kProcedures; ++i) {
        const std::array<uint8_t, kStubBytes> stub = {0xcd, vector, 0xcb, 0x90};
        put(cpu, at + kCode + i * kStubBytes, stub.data(), stub.size());
    }
    return {};
}

std::string ModuleLoader::string(const Cpu &cpu, const Dpmi &dpmi, uint16_t selector, uint32_t offset) const {
    std::string s;
    for (uint32_t at = baseOf(dpmi, selector) + offset; s.size() < 128 && cpu.valid(at, 1) && cpu.read8(at); ++at)
        s += char(cpu.read8(at));
    return s;
}

// A module by its path, loaded once: its handle from 1, or FFFFh, the
// failure the demo checks for, if it isn't the machine's.
uint16_t ModuleLoader::handle(const std::string &path) {
    std::string module = upper(path.substr(path.find_last_of("\\/:") + 1));
    module = module.substr(0, module.find('.'));
    if (!has || !has(module))
        return 0xffff;
    for (size_t i = 0; i < _loaded.size(); ++i)
        if (_loaded[i] == module)
            return uint16_t(i + 1);
    _loaded.push_back(module);
    return uint16_t(_loaded.size());
}

bool ModuleLoader::call(Cpu &cpu, Dpmi &dpmi, uint8_t vector) {
    const uint32_t at = cpu.eip - 2;
    if (!_code || vector != _vector || cpu.sreg[Cpu::kCs] != _code || at % kStubBytes != 0 ||
        at >= kProcedures * kStubBytes)
        return false;
    const auto procedure = Procedure(at / kStubBytes);
    // The arguments, past the far return: on a 16-bit stack, as the
    // demo's thunk makes it, by SP.
    const Dpmi::Descriptor *stack = dpmi.descriptor(cpu.sreg[Cpu::kSs]);
    const uint32_t sp = stack && !(stack->extended & 0x4) ? cpu.reg[Cpu::ESP] & 0xffff : cpu.reg[Cpu::ESP];
    const uint32_t args = cpu.segmentBase(Cpu::kSs) + sp + 4;
    const auto word = [&](uint32_t i) { return cpu.read16(args + 2 * i); };
    uint16_t result = 0;
    std::string said;
    switch (procedure) {
    case kLoadModule:
    case kGetModHandle: {
        // A 16:16 pointer to the module's path.
        const std::string path = string(cpu, dpmi, word(1), word(0));
        result = handle(path);
        said = path;
        break;
    }
    case kFreeModule:
        break;
    case kGetProcAddr: {
        // Three dwords: the handle, the name's selector and the result's,
        // each from offset 0; the result a 16:32 pointer *(seen, not traced)*.
        const uint16_t h = word(0);
        const std::string name = string(cpu, dpmi, word(2), 0);
        const uint32_t to = baseOf(dpmi, word(4));
        std::optional<uint32_t> address;
        if (h >= 1 && h <= _loaded.size() && find)
            address = find(_loaded[h - 1], name);
        if (cpu.valid(to, 6)) {
            cpu.write32(to, address.value_or(0));
            cpu.write16(to + 4, address ? Dpmi::kCode : 0);
        }
        result = address ? 0 : 1;
        said = name + (address ? "" : " (not there)");
        break;
    }
    case kProcedures:
        return false;
    }
    cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffff0000u) | result;
    if (log)
        log(std::string(kNames[procedure]) + " " + said + ": " + std::to_string(result));
    return true;
}

} // namespace reluva::dos
