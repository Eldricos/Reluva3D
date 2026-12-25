// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Windows a program is told it runs on
// (docs/common/x86/windows.md#windows-versions): GetVersion, GetVersionEx,
// VerifyVersionInfo and the C runtimes' variables. Without a version each
// gives the default's answer, which the engine tests' records rest on:
// those answers are pinned here first, byte for byte.
//
//   reluva-tests common.unit.windows_version

#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

using namespace reluva;

namespace {

using x86::Cpu;

constexpr const char *kKernel = "KERNEL32.dll";
constexpr uint8_t kFill = 0xaa;
constexpr uint32_t kSomeError = 0x1234;

// VerifyVersionInfo's type bits and conditions (Microsoft's VerSetConditionMask page).
constexpr uint32_t kMinor = 0x01;
constexpr uint32_t kMajor = 0x02;
constexpr uint32_t kBuild = 0x04;
constexpr uint32_t kPlatform = 0x08;
constexpr uint32_t kServicePackMinor = 0x10;
constexpr uint32_t kServicePackMajor = 0x20;
constexpr uint32_t kSuite = 0x40;
constexpr uint32_t kProduct = 0x80;
constexpr uint32_t kEqual = 1;
constexpr uint32_t kGreater = 2;
constexpr uint32_t kGreaterEqual = 3;
constexpr uint32_t kLess = 4;
constexpr uint32_t kLessEqual = 5;
constexpr uint32_t kAnd = 6;
constexpr uint32_t kOr = 7;

// A process whose stand-ins tests call.
struct Machine {
    Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};

    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(process.provides(dll, name));
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    // A block of `size` bytes, each kFill, but for its first word.
    uint32_t filled(uint32_t size, uint32_t first) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, kFill);
        cpu.write32(a, first);
        return a;
    }
    std::vector<uint8_t> bytes(uint32_t address, uint32_t size) const {
        std::vector<uint8_t> out(size);
        for (uint32_t i = 0; i < size; ++i)
            out[i] = cpu.read8(address + i);
        return out;
    }
    uint32_t lastError() { return call(kKernel, "GetLastError", {}); }
    // VerSetConditionMask for each type bit in `types`, all with `condition`.
    uint64_t conditions(uint32_t types, uint32_t condition) {
        uint64_t mask = 0;
        for (uint32_t type = 1; type <= 0x80; type <<= 1)
            if (types & type) {
                const uint32_t low =
                    call(kKernel, "VerSetConditionMask", {uint32_t(mask), uint32_t(mask >> 32), type, condition});
                mask = uint64_t(cpu.reg[Cpu::EDX]) << 32 | low;
            }
        return mask;
    }
    // VerifyVersionInfoA over an OSVERSIONINFOEXA of the given fields.
    uint32_t verify(uint32_t types, uint64_t mask, uint32_t major, uint32_t minor, uint32_t build, uint32_t platform,
                    uint16_t servicePackMajor, uint16_t servicePackMinor, uint16_t suites, uint8_t product) {
        const uint32_t info = filled(156, 156);
        cpu.write32(info + 4, major);
        cpu.write32(info + 8, minor);
        cpu.write32(info + 12, build);
        cpu.write32(info + 16, platform);
        cpu.write16(info + 148, servicePackMajor);
        cpu.write16(info + 150, servicePackMinor);
        cpu.write16(info + 152, suites);
        cpu.write8(info + 154, product);
        const uint32_t r = call(kKernel, "VerifyVersionInfoA", {info, types, uint32_t(mask), uint32_t(mask >> 32)});
        process.memory().free(info);
        return r;
    }
};

// GetVersionExA's answer, after `size` was put in a block of kFill: its
// result, the last error after it (kSomeError before) and the block.
struct Answer {
    uint32_t result = 0;
    uint32_t error = 0;
    std::vector<uint8_t> bytes;
};

Answer versionEx(Machine &m, const char *name, uint32_t size, uint32_t room) {
    const uint32_t info = m.filled(room, size);
    m.process.setLastError(kSomeError);
    Answer a;
    a.result = m.call(kKernel, name, {info});
    a.error = m.lastError();
    a.bytes = m.bytes(info, room);
    m.process.memory().free(info);
    return a;
}

uint32_t word(const std::vector<uint8_t> &b, size_t at) {
    return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
}

// Without a version: Windows XP with no service pack, as the C runtimes
// the records ran were told. GetVersionExA takes any size from 148 up,
// writes the four numbers and szCSDVersion's first byte alone, and never
// sets the last error; the rest of the block, OSVERSIONINFOEXA's fields
// too, keeps what the program had there.
void testLegacyKernel() {
    Machine m;
    CHECK(m.call(kKernel, "GetVersion", {}) == 0x0a280105u);
    {
        const Answer a = versionEx(m, "GetVersionExA", 147, 156);
        CHECK(a.result == 0 && a.error == kSomeError);
        CHECK(word(a.bytes, 0) == 147);
        for (size_t i = 4; i < a.bytes.size(); ++i)
            CHECK(a.bytes[i] == kFill);
    }
    for (const uint32_t size : {148u, 156u, 400u}) {
        const Answer a = versionEx(m, "GetVersionExA", size, size < 156 ? 156 : size);
        CHECK(a.result == 1 && a.error == kSomeError);
        CHECK(word(a.bytes, 0) == size);
        CHECK(word(a.bytes, 4) == 5 && word(a.bytes, 8) == 1 && word(a.bytes, 12) == 2600 && word(a.bytes, 16) == 2);
        CHECK(a.bytes[20] == 0);
        for (size_t i = 21; i < a.bytes.size(); ++i)
            CHECK(a.bytes[i] == kFill);
    }
    // A block past memory's end.
    m.process.setLastError(kSomeError);
    CHECK(m.call(kKernel, "GetVersionExA", {uint32_t(m.cpu.memory().size()) - 100}) == 0);
    CHECK(m.lastError() == kSomeError);
}

// Windows XP's calls, without a version: GetVersionExW takes 276 or 284
// bytes alone, copies the four numbers from GetVersionExA, zeroes the
// rest and calls the product a workstation; VerifyVersionInfo knows of
// no service pack and no suite.
void testLegacyXpCalls() {
    Machine m;
    m.process.provideXpCalls();
    for (const uint32_t size : {276u, 284u}) {
        const Answer a = versionEx(m, "GetVersionExW", size, 300);
        CHECK(a.result == 1 && a.error == kSomeError);
        CHECK(word(a.bytes, 4) == 5 && word(a.bytes, 8) == 1 && word(a.bytes, 12) == 2600 && word(a.bytes, 16) == 2);
        for (size_t i = 20; i < size; ++i)
            CHECK(a.bytes[i] == (i == 282 ? 1 : 0));
        for (size_t i = size; i < a.bytes.size(); ++i)
            CHECK(a.bytes[i] == kFill);
    }
    for (const uint32_t size : {148u, 156u, 275u, 280u, 300u}) {
        const Answer a = versionEx(m, "GetVersionExW", size, 300);
        CHECK(a.result == 0 && a.error == 122);
        for (size_t i = 4; i < a.bytes.size(); ++i)
            CHECK(a.bytes[i] == kFill);
    }

    const uint64_t atLeast = m.conditions(kMajor | kMinor | kServicePackMajor | kServicePackMinor, kGreaterEqual);
    const uint32_t version = kMajor | kMinor;
    CHECK(m.verify(version, atLeast, 5, 0, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, atLeast, 5, 1, 0, 0, 0, 0, 0, 0) == 1);
    m.process.setLastError(0);
    CHECK(m.verify(version, atLeast, 5, 2, 0, 0, 0, 0, 0, 0) == 0 && m.lastError() == 1150);
    CHECK(m.verify(version, atLeast, 4, 90, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, atLeast, 6, 0, 0, 0, 0, 0, 0, 0) == 0);
    const uint64_t below = m.conditions(version, kLess);
    CHECK(m.verify(version, below, 5, 2, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, below, 6, 0, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, below, 5, 1, 0, 0, 0, 0, 0, 0) == 0);
    CHECK(m.verify(version, below, 4, 90, 0, 0, 0, 0, 0, 0) == 0);
    const uint64_t atMost = m.conditions(version, kLessEqual);
    CHECK(m.verify(version, atMost, 5, 1, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, atMost, 6, 0, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, atMost, 5, 0, 0, 0, 0, 0, 0, 0) == 0);
    // A condition on the major version that orders stands for the minor's
    // and the service pack's (VerifyVersionInfo's page): greater than 5
    // with a minor version at most 1 is greater than 5.1, and at most 0
    // greater than 5.0.
    const uint64_t greaterAtMost = m.conditions(kMajor, kGreater) | m.conditions(kMinor, kLessEqual);
    CHECK(m.verify(version, greaterAtMost, 5, 1, 0, 0, 0, 0, 0, 0) == 0);
    CHECK(m.verify(version, greaterAtMost, 5, 0, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, greaterAtMost, 4, 90, 0, 0, 0, 0, 0, 0) == 1);
    const uint64_t atMostAtLeast =
        m.conditions(kMajor, kLessEqual) | m.conditions(kMinor | kServicePackMajor, kGreaterEqual);
    CHECK(m.verify(version | kServicePackMajor, atMostAtLeast, 5, 2, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version | kServicePackMajor, atMostAtLeast, 5, 1, 0, 0, 1, 0, 0, 0) == 1);
    CHECK(m.verify(version | kServicePackMajor, atMostAtLeast, 5, 0, 0, 0, 0, 0, 0, 0) == 0);
    // Its VER_EQUAL leaves theirs: the page's range, 5 with a minor version
    // greater than 0, then 5 with one at most 1.
    const uint64_t sameAbove = m.conditions(kMajor, kEqual) | m.conditions(kMinor, kGreater);
    const uint64_t sameAtMost = m.conditions(kMajor, kEqual) | m.conditions(kMinor, kLessEqual);
    CHECK(m.verify(version, sameAbove, 5, 0, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, sameAtMost, 5, 1, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(version, sameAbove, 5, 1, 0, 0, 0, 0, 0, 0) == 0);
    // A greater minor version ends the test, as the page's 5.2 is at least
    // 5.1 SP1: 5.1 SP0 is at least 5.0 SP1.
    CHECK(m.verify(version | kServicePackMajor, atLeast, 5, 0, 0, 0, 1, 0, 0, 0) == 1);
    // XP, but with a service pack asked for: there's none.
    CHECK(m.verify(version | kServicePackMajor, atLeast, 5, 1, 0, 0, 1, 0, 0, 0) == 0);
    CHECK(m.verify(version | kServicePackMajor, atLeast, 5, 1, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(kServicePackMajor, atLeast, 0, 0, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(kServicePackMinor, m.conditions(kServicePackMinor, kGreater), 0, 0, 0, 0, 0, 0, 0, 0) == 0);
    const uint64_t equal = m.conditions(kBuild | kPlatform | kProduct, kEqual);
    CHECK(m.verify(kBuild, equal, 0, 0, 2600, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(kBuild, equal, 0, 0, 2195, 0, 0, 0, 0, 0) == 0);
    CHECK(m.verify(kBuild, m.conditions(kBuild, kGreater), 0, 0, 2195, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(kPlatform, equal, 0, 0, 0, 2, 0, 0, 0, 0) == 1);
    CHECK(m.verify(kPlatform, equal, 0, 0, 0, 1, 0, 0, 0, 0) == 0);
    CHECK(m.verify(kProduct, equal, 0, 0, 0, 0, 0, 0, 0, 1) == 1);
    CHECK(m.verify(kProduct, equal, 0, 0, 0, 0, 0, 0, 0, 3) == 0);
    CHECK(m.verify(kSuite, m.conditions(kSuite, kAnd), 0, 0, 0, 0, 0, 0, 0, 0) == 1);
    CHECK(m.verify(kSuite, m.conditions(kSuite, kAnd), 0, 0, 0, 0, 0, 0, 0x100, 0) == 0);
    CHECK(m.verify(kSuite, m.conditions(kSuite, kOr), 0, 0, 0, 0, 0, 0, 0x100, 0) == 0);
    CHECK(m.verify(kSuite, m.conditions(kSuite, kOr), 0, 0, 0, 0, 0, 0, 0, 0) == 0);
    // No type at all: nothing to fail.
    CHECK(m.verify(0, 0, 9, 9, 9, 9, 9, 9, 9, 9) == 1);
    // VerifyVersionInfoW's service pack is at 276.
    const uint32_t wide = m.filled(284, 284);
    m.cpu.write32(wide + 4, 5);
    m.cpu.write32(wide + 8, 1);
    m.cpu.write16(wide + 276, 1);
    CHECK(m.call(kKernel, "VerifyVersionInfoW",
                 {wide, version | kServicePackMajor, uint32_t(atLeast), uint32_t(atLeast >> 32)}) == 0);
    m.cpu.write16(wide + 276, 0);
    CHECK(m.call(kKernel, "VerifyVersionInfoW",
                 {wide, version | kServicePackMajor, uint32_t(atLeast), uint32_t(atLeast >> 32)}) == 1);
    // A block past memory's end.
    m.process.setLastError(0);
    CHECK(m.call(kKernel, "VerifyVersionInfoA",
                 {uint32_t(m.cpu.memory().size()) - 100, version, uint32_t(atLeast), uint32_t(atLeast >> 32)}) == 0);
    CHECK(m.lastError() == 87);
}

// The variables Visual C++ .NET's runtimes keep of the version, and the
// functions that give their addresses.
struct RuntimeVersion {
    uint32_t platform = 0;
    uint32_t osver = 0;
    uint32_t major = 0;
    uint32_t minor = 0;
    uint32_t winver = 0;
    bool operator==(const RuntimeVersion &) const = default;
};

RuntimeVersion runtimeVersion(Machine &m, const char *dll) {
    const auto read = [&](const char *name) {
        const uint32_t at = m.process.provided(dll, name);
        CHECK(at != 0);
        CHECK(m.call(dll, ("__p_" + std::string(name)).c_str(), {}) == at);
        return m.cpu.read32(at);
    };
    return {read("_osplatform"), read("_osver"), read("_winmajor"), read("_winminor"), read("_winver")};
}

void testLegacyRuntimes() {
    for (const bool first : {true, false}) {
        Machine m;
        const char *dll = first ? "MSVCR70.dll" : "MSVCR71.dll";
        if (first)
            x86::addMsvcr70(m.process);
        else
            x86::addMsvcr71(m.process);
        CHECK(runtimeVersion(m, dll) == (RuntimeVersion{2, 2600, 5, 1, 0x501}));
    }
}

const x86::WindowsVersion &version(std::string_view id) {
    const x86::WindowsVersion *v = x86::findWindowsVersion(id);
    CHECK(v != nullptr);
    return v ? *v : x86::windowsVersions().front();
}

// What each version is expected to answer, typed from the sources
// (docs/common/x86/windows.md#windows-versions) rather than read back from
// the table.
struct Expected {
    std::string_view id;
    uint32_t packed; // GetVersion's
    uint32_t major;
    uint32_t minor;
    uint32_t buildNumber; // GetVersionEx's dwBuildNumber
    uint32_t platform;
    std::string_view servicePack;
    // OSVERSIONINFOEX's, where GetVersionEx takes one
    bool extended;
    uint16_t servicePackMajor;
    uint16_t servicePackMinor;
    uint16_t suites;
    uint8_t productType;
    RuntimeVersion runtime;
};

const std::vector<Expected> &expected() {
    static const std::vector<Expected> kList = {
        {"95", 0xc0000004u, 4, 0, 0x040003b6u, 1, "", false, 0, 0, 0, 0, {1, 950, 4, 0, 0x400}},
        {"95osr2", 0xc0000004u, 4, 0, 0x04000457u, 1, " B", false, 0, 0, 0, 0, {1, 1111, 4, 0, 0x400}},
        {"98", 0xc0000a04u, 4, 10, 0x040a07ceu, 1, "", false, 0, 0, 0, 0, {1, 1998, 4, 10, 0x40a}},
        {"98se", 0xc0000a04u, 4, 10, 0x040a08aeu, 1, " A ", false, 0, 0, 0, 0, {1, 2222, 4, 10, 0x40a}},
        {"me", 0xc0005a04u, 4, 90, 0x045a0bb8u, 1, "", false, 0, 0, 0, 0, {1, 3000, 4, 90, 0x45a}},
        {"nt4sp6", 0x05650004u, 4, 0, 1381, 2, "Service Pack 6", true, 6, 0, 0, 1, {2, 1381, 4, 0, 0x400}},
        {"2000sp4", 0x08930005u, 5, 0, 2195, 2, "Service Pack 4", true, 4, 0, 0, 1, {2, 2195, 5, 0, 0x500}},
        {"xp", 0x0a280105u, 5, 1, 2600, 2, "", true, 0, 0, 0x110, 1, {2, 2600, 5, 1, 0x501}},
        {"xpsp1", 0x0a280105u, 5, 1, 2600, 2, "Service Pack 1", true, 1, 0, 0x110, 1, {2, 2600, 5, 1, 0x501}},
        {"xpsp2", 0x0a280105u, 5, 1, 2600, 2, "Service Pack 2", true, 2, 0, 0x110, 1, {2, 2600, 5, 1, 0x501}},
    };
    return kList;
}

// The ids, oldest first; nothing else, and "legacy" no version at all.
void testListed() {
    const auto versions = x86::windowsVersions();
    CHECK(versions.size() == expected().size());
    std::set<std::string_view> names;
    for (size_t i = 0; i < versions.size() && i < expected().size(); ++i) {
        const x86::WindowsVersion &v = versions[i];
        CHECK(v.id == expected()[i].id);
        CHECK(x86::findWindowsVersion(v.id) == &v);
        CHECK(!v.name.empty() && names.insert(v.name).second);
        CHECK(v.nt() == (expected()[i].platform == 2));
        // GetVersion's packing: the major version in the low byte, the
        // minor above it; on NT the build in the high word, else bit 31.
        CHECK((v.packed & 0xffff) == (v.minor << 8 | v.major));
        CHECK(((v.packed >> 31) != 0) == !v.nt());
        if (v.nt())
            CHECK(v.packed >> 16 == v.build);
        CHECK(v.buildNumber() == expected()[i].buildNumber);
    }
    for (const std::string_view id : {"legacy", "", "vista", "XP", "2000", "nt4"})
        CHECK(x86::findWindowsVersion(id) == nullptr);
    CHECK(x86::kLegacyWindows == "legacy");
}

// szCSDVersion, and what's after it up to `end`: the text, then zeros.
void checkServicePack(const std::vector<uint8_t> &b, std::string_view text, bool wide, size_t end) {
    const size_t unit = wide ? 2 : 1;
    for (size_t i = 20; i < end; ++i) {
        const size_t character = (i - 20) / unit;
        const bool high = wide && (i - 20) % 2;
        const uint8_t wanted = character < text.size() && !high ? uint8_t(text[character]) : 0;
        CHECK(b[i] == wanted);
    }
}

// GetVersion, GetVersionExA and W, and VerifyVersionInfo under each
// version: the structures' own sizes alone, the rest of szCSDVersion
// zeroed, OSVERSIONINFOEX only where the version has it.
void testEachVersion() {
    for (const Expected &e : expected()) {
        Machine m;
        m.process.setWindowsVersion(&version(e.id));
        m.process.provideXpCalls();
        CHECK(m.process.windowsVersion() == &version(e.id));
        CHECK(m.call(kKernel, "GetVersion", {}) == e.packed);
        for (const bool wide : {false, true}) {
            const char *name = wide ? "GetVersionExW" : "GetVersionExA";
            const uint32_t base = wide ? 276 : 148;
            const Answer a = versionEx(m, name, base, base + 16);
            CHECK(a.result == 1 && a.error == kSomeError);
            CHECK(word(a.bytes, 0) == base && word(a.bytes, 4) == e.major && word(a.bytes, 8) == e.minor);
            CHECK(word(a.bytes, 12) == e.buildNumber && word(a.bytes, 16) == e.platform);
            checkServicePack(a.bytes, e.servicePack, wide, base);
            for (size_t i = base; i < a.bytes.size(); ++i)
                CHECK(a.bytes[i] == kFill);
            const Answer ex = versionEx(m, name, base + 8, base + 16);
            if (e.extended) {
                CHECK(ex.result == 1 && ex.error == kSomeError);
                CHECK(word(ex.bytes, 4) == e.major && word(ex.bytes, 12) == e.buildNumber);
                checkServicePack(ex.bytes, e.servicePack, wide, base);
                CHECK((ex.bytes[base] | ex.bytes[base + 1] << 8) == e.servicePackMajor);
                CHECK((ex.bytes[base + 2] | ex.bytes[base + 3] << 8) == e.servicePackMinor);
                CHECK((ex.bytes[base + 4] | ex.bytes[base + 5] << 8) == e.suites);
                CHECK(ex.bytes[base + 6] == e.productType && ex.bytes[base + 7] == 0);
                for (size_t i = base + 8; i < ex.bytes.size(); ++i)
                    CHECK(ex.bytes[i] == kFill);
            } else {
                CHECK(ex.result == 0 && ex.error == 122);
                for (size_t i = 4; i < ex.bytes.size(); ++i)
                    CHECK(ex.bytes[i] == kFill);
            }
            for (const uint32_t size : {0u, base - 1, base + 4, base + 9, 400u, wide ? 148u : 276u}) {
                const Answer refused = versionEx(m, name, size, 400);
                CHECK(refused.result == 0 && refused.error == 122);
                for (size_t i = 4; i < refused.bytes.size(); ++i)
                    CHECK(refused.bytes[i] == kFill);
            }
        }
        if (const x86::WindowsVersion &v = version(e.id); !v.servicePack.empty()) {
            // A program's own block of exactly 148 bytes, at the end of memory.
            const uint32_t end = uint32_t(m.cpu.memory().size()) - 148;
            m.cpu.write32(end, 148);
            CHECK(m.call(kKernel, "GetVersionExA", {end}) == 1 && m.cpu.string(end + 20) == v.servicePack);
        }

        // Its own version, exactly; a later service pack, a later minor version.
        const uint32_t numbers = kMajor | kMinor | kServicePackMajor | kServicePackMinor;
        const uint64_t equal = m.conditions(0xff, kEqual);
        CHECK(m.verify(numbers | kBuild | kPlatform | kProduct, equal, e.major, e.minor, e.buildNumber, e.platform,
                       e.servicePackMajor, e.servicePackMinor, 0, e.productType) == 1);
        const uint64_t atLeast = m.conditions(numbers, kGreaterEqual);
        CHECK(m.verify(numbers, atLeast, e.major, e.minor, 0, 0, e.servicePackMajor, e.servicePackMinor, 0, 0) == 1);
        m.process.setLastError(0);
        CHECK(m.verify(numbers, atLeast, e.major, e.minor, 0, 0, e.servicePackMajor + 1, 0, 0, 0) == 0);
        CHECK(m.lastError() == 1150);
        CHECK(m.verify(numbers, atLeast, e.major, e.minor + 1, 0, 0, 0, 0, 0, 0) == 0);
        CHECK(m.verify(kPlatform, equal, 0, 0, 0, 3 - e.platform, 0, 0, 0, 0) == 0);
        // Windows XP or later; XP's second service pack or later.
        const bool xp = e.major == 5 && e.minor == 1;
        CHECK(m.verify(numbers, atLeast, 5, 1, 0, 0, 0, 0, 0, 0) == (xp ? 1u : 0u));
        CHECK(m.verify(numbers, atLeast, 5, 1, 0, 0, 2, 0, 0, 0) == (e.id == "xpsp2" ? 1u : 0u));
        // VerifyVersionInfo's page: a major version's condition that orders
        // stands for the minor's and the service pack's, so greater than 5
        // with a minor version at most 1 is greater than 5.1, less than 5
        // with one at least 1 is less than 5.1, and at least 5 with the
        // rest at most 5.1 SP1 is at least 5.1 SP1; its VER_EQUAL leaves
        // theirs, for the page's range of 5.0 to 5.1.
        const auto mixed = [&](uint32_t major, uint32_t rest) {
            return m.conditions(kMajor, major) | m.conditions(kMinor | kServicePackMajor, rest);
        };
        const auto ours = std::tuple(e.major, e.minor);
        const uint32_t two = kMajor | kMinor;
        CHECK(m.verify(two, mixed(kGreater, kLessEqual), 5, 1, 0, 0, 0, 0, 0, 0) ==
              (ours > std::tuple(5u, 1u) ? 1u : 0u));
        CHECK(m.verify(two, mixed(kLess, kGreaterEqual), 5, 1, 0, 0, 0, 0, 0, 0) ==
              (ours < std::tuple(5u, 1u) ? 1u : 0u));
        CHECK(m.verify(two | kServicePackMajor, mixed(kGreaterEqual, kLessEqual), 5, 1, 0, 0, 1, 0, 0, 0) ==
              (std::tuple(e.major, e.minor, uint32_t(e.servicePackMajor)) >= std::tuple(5u, 1u, 1u) ? 1u : 0u));
        CHECK(m.verify(two, mixed(kEqual, kGreater), 5, 0, 0, 0, 0, 0, 0, 0) ==
              (e.major == 5 && e.minor > 0 ? 1u : 0u));
        CHECK(m.verify(two, mixed(kEqual, kLessEqual), 5, 1, 0, 0, 0, 0, 0, 0) ==
              (e.major == 5 && e.minor <= 1 ? 1u : 0u));
        // The suites: all of its own, or one of them, and none it hasn't.
        const uint64_t all = m.conditions(kSuite, kAnd);
        const uint64_t any = m.conditions(kSuite, kOr);
        CHECK(m.verify(kSuite, all, 0, 0, 0, 0, 0, 0, e.suites, 0) == 1);
        CHECK(m.verify(kSuite, all, 0, 0, 0, 0, 0, 0, uint16_t(e.suites | 0x200), 0) == 0);
        CHECK(m.verify(kSuite, any, 0, 0, 0, 0, 0, 0, 0x300, 0) == (e.suites & 0x300 ? 1u : 0u));
        // VerifyVersionInfoW's service pack is at 276.
        const uint32_t wide = m.filled(284, 284);
        m.cpu.write32(wide + 4, e.major);
        m.cpu.write32(wide + 8, e.minor);
        m.cpu.write16(wide + 276, e.servicePackMajor);
        m.cpu.write16(wide + 278, e.servicePackMinor);
        CHECK(m.call(kKernel, "VerifyVersionInfoW", {wide, numbers, uint32_t(equal), uint32_t(equal >> 32)}) == 1);
        m.cpu.write16(wide + 276, uint16_t(e.servicePackMajor + 1));
        CHECK(m.call(kKernel, "VerifyVersionInfoW", {wide, numbers, uint32_t(equal), uint32_t(equal >> 32)}) == 0);
    }
}

// The runtimes' variables follow the version, whether it's given before
// they're added or after; a version given after rewrites only them.
void testRuntimes() {
    for (const Expected &e : expected()) {
        for (const bool first : {true, false}) {
            const char *dll = first ? "MSVCR70.dll" : "MSVCR71.dll";
            const auto add = [first](Machine &m) {
                if (first)
                    x86::addMsvcr70(m.process);
                else
                    x86::addMsvcr71(m.process);
            };
            Machine before;
            before.process.setWindowsVersion(&version(e.id));
            add(before);
            CHECK(runtimeVersion(before, dll) == e.runtime);
            Machine after;
            add(after);
            after.process.setWindowsVersion(&version(e.id));
            CHECK(runtimeVersion(after, dll) == e.runtime);
            CHECK(after.cpu.memory() == before.cpu.memory());
            // And back to the answer without one.
            after.process.setWindowsVersion(nullptr);
            CHECK(runtimeVersion(after, dll) == (RuntimeVersion{2, 2600, 5, 1, 0x501}));
        }
    }
    // Both runtimes in one process follow it.
    Machine m;
    x86::addMsvcr70(m.process);
    x86::addMsvcr71(m.process);
    m.process.setWindowsVersion(&version("98se"));
    CHECK(runtimeVersion(m, "MSVCR70.dll") == (RuntimeVersion{1, 2222, 4, 10, 0x40a}));
    CHECK(runtimeVersion(m, "MSVCR71.dll") == (RuntimeVersion{1, 2222, 4, 10, 0x40a}));
}

// After a version, null gives the legacy answers again, GetVersionExA's
// untouched tail and unset error with them.
void testBackToLegacy() {
    Machine m;
    m.process.provideXpCalls();
    m.process.setWindowsVersion(&version("98"));
    CHECK(m.call(kKernel, "GetVersion", {}) == 0xc0000a04u);
    m.process.setWindowsVersion(nullptr);
    CHECK(m.process.windowsVersion() == nullptr);
    CHECK(m.call(kKernel, "GetVersion", {}) == 0x0a280105u);
    const Answer a = versionEx(m, "GetVersionExA", 400, 400);
    CHECK(a.result == 1 && a.error == kSomeError && word(a.bytes, 12) == 2600 && a.bytes[20] == 0);
    for (size_t i = 21; i < a.bytes.size(); ++i)
        CHECK(a.bytes[i] == kFill);
    const Answer w = versionEx(m, "GetVersionExW", 284, 284);
    CHECK(w.result == 1 && w.bytes[282] == 1 && w.bytes[276] == 0);
}

// Setting a version, or none, adds no function, takes no memory and writes
// none of the program's: the next function provided has the address it
// would have had, and memory is byte for byte the same. Without one, what
// the calls leave is pinned: the free memory, the addresses and a hash of
// every byte, the values the engine tests' records were made with.
void testAddsNothing() {
    auto probe = [](Machine &m) { return m.process.provide("PROBE.dll", "Probe", [](Cpu &) { return 0u; }); };
    // The calls a program makes of the version, as a C runtime and a game would.
    auto use = [](Machine &m) {
        const uint32_t info = m.filled(300, 156);
        m.call(kKernel, "GetVersion", {});
        m.call(kKernel, "GetVersionExA", {info});
        m.cpu.write32(info, 284);
        m.call(kKernel, "GetVersionExW", {info});
        m.call(kKernel, "VerifyVersionInfoA", {info, 0xff, 0x1b6db6db, 0});
        x86::addMsvcr71(m.process);
    };
    Machine plain;
    const uint32_t free = plain.process.memory().freeBytes();
    const uint32_t first = probe(plain);
    plain.process.provideXpCalls();
    const uint32_t afterXp = probe(plain);
    use(plain);
    const uint32_t afterUse = probe(plain);
    CHECK(free == 12439504 && first == 0xff1ba0 && afterXp == 0xff2cb0 && afterUse == 0xff49e0);
    CHECK(plain.process.memory().freeBytes() == 12435328);
    CHECK(test::Hash().bytes(plain.cpu.memory().data(), plain.cpu.memory().size()).hex() == "8e13c42daba35060");
    std::vector<const x86::WindowsVersion *> all = {nullptr};
    for (const x86::WindowsVersion &v : x86::windowsVersions())
        all.push_back(&v);
    for (const x86::WindowsVersion *v : all) {
        Machine m;
        m.process.setWindowsVersion(v);
        CHECK(m.process.memory().freeBytes() == free);
        CHECK(probe(m) == first);
        m.process.provideXpCalls();
        CHECK(probe(m) == afterXp);
        use(m);
        CHECK(probe(m) == afterUse);
    }
    // A version set before anything else leaves memory as it was.
    for (const x86::WindowsVersion *v : all) {
        Machine fresh;
        Machine m;
        m.process.setWindowsVersion(v);
        CHECK(m.cpu.memory() == fresh.cpu.memory());
    }
}

} // namespace

static const test::Suite kSuite("common.unit.windows_version",
                                {{"legacy kernel", [](const std::filesystem::path &) { testLegacyKernel(); }},
                                 {"legacy xp calls", [](const std::filesystem::path &) { testLegacyXpCalls(); }},
                                 {"legacy runtimes", [](const std::filesystem::path &) { testLegacyRuntimes(); }},
                                 {"listed", [](const std::filesystem::path &) { testListed(); }},
                                 {"each version", [](const std::filesystem::path &) { testEachVersion(); }},
                                 {"runtimes", [](const std::filesystem::path &) { testRuntimes(); }},
                                 {"back to legacy", [](const std::filesystem::path &) { testBackToLegacy(); }},
                                 {"adds nothing", [](const std::filesystem::path &) { testAddsNothing(); }}});
