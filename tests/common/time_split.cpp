// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The x86 emulator's split of the wall clock by what it went on
// (x86::TimeSplit), on a clock of the test's own: parts inside parts,
// another thread moving between parts, a thread given its turn back, and
// the processor's own, the program's code and native functions (timed or
// not), each stand-in by its label.
//
//   reluva-tests common.unit.time_split

#include "emulation/x86/cpu.h"
#include "emulation/x86/time_split.h"
#include "tests/support/test.h"

#include <cstdint>
#include <string>
#include <thread>

using namespace reluva;
using Split = x86::TimeSplit;

namespace {

void testNested() {
    uint64_t now = 100;
    Split split([&] { return now; });
    now += 2; // the host's, before anything's entered
    {
        const Split::Scope guest(&split, Split::kGuest);
        now += 10;
        {
            const Split::Scope native(&split, Split::kNative);
            now += 3;
            CHECK(split.spent()[Split::kNative] == 3); // the part now, up to now
        }
        now += 5;
    }
    now += 1;
    const auto spent = split.spent();
    CHECK(spent[Split::kHost] == 3 && spent[Split::kGuest] == 15 && spent[Split::kNative] == 3);
    // With no split, nothing.
    const Split::Scope none(nullptr, Split::kIdle);
    now += 4;
    CHECK(split.spent()[Split::kIdle] == 0 && split.spent()[Split::kHost] == 7);
    CHECK(std::string(Split::name(Split::kDrawWait)) == "waiting for drawing");
}

// A thread that takes its turn while this one is in a part: what it
// spends is its own, and once it has left, the time goes to its outside
// (the host) until this thread moves again.
void testThreads() {
    uint64_t now = 0;
    Split split([&] { return now; });
    split.enter(Split::kGuest);
    now += 4;
    std::thread([&] {
        const Split::Scope sound(&split, Split::kSound);
        now += 6;
    }).join();
    now += 1;
    split.leave();
    const auto spent = split.spent();
    CHECK(spent[Split::kGuest] == 4 && spent[Split::kSound] == 6 && spent[Split::kHost] == 1);
}

// A thread given its turn back while another is in a part (Sleep's, as
// it waits) has its own part from then on.
void testResumed() {
    uint64_t now = 0;
    Split split([&] { return now; });
    split.enter(Split::kGuest);
    now += 2;
    std::thread([&] {
        split.enter(Split::kNative, 3); // a Sleep, which gives the turn to the first
        now += 1;
    }).join();
    split.resumed();
    now += 20; // the program's code, with no native called
    split.leave();
    const auto spent = split.spent();
    CHECK(spent[Split::kGuest] == 22 && spent[Split::kNative] == 1 && split.labelled()[3] == 1);
    // Resumed outside every part: the host's.
    split.resumed();
    now += 5;
    CHECK(split.spent()[Split::kHost] == 5);
}

// The processor's call() is the program's code, and a native function its
// own; one added untimed is the part it's called from.
void testProcessor() {
    // The program's instructions take a microsecond each.
    uint64_t now = 0;
    x86::Cpu cpu(16u << 20);
    Split split([&] { return now + cpu.executed() * 1000; });
    cpu.setStack(0x100000);
    cpu.split = &split;
    const uint32_t native = cpu.addNative("seven", [&](x86::Cpu &c) {
        now += 7;
        c.reg[x86::Cpu::EAX] = 1;
        return 0u;
    });
    // CALL the native, then RET, after time in the program's code.
    const uint32_t at = 0x2000;
    const uint8_t code[] = {0xe8, 0, 0, 0, 0, 0xc3};
    const uint32_t relative = native - (at + 5);
    for (uint32_t i = 0; i < sizeof code; ++i)
        cpu.memory()[at + i] = code[i];
    for (uint32_t i = 0; i < 4; ++i)
        cpu.memory()[at + 1 + i] = uint8_t(relative >> (8 * i));
    uint32_t result = 0;
    CHECK(!cpu.call(at, {}, result) && result == 1);
    now += 2;
    const auto spent = split.spent();
    CHECK(spent[Split::kNative] == 7 && spent[Split::kHost] == 2);
    CHECK(spent[Split::kGuest] == cpu.executed() * 1000 && cpu.executed() >= 2);
    const uint32_t untimed = cpu.addNative(
        "untimed",
        [&](x86::Cpu &c) {
            now += 30;
            c.reg[x86::Cpu::EAX] = 2;
            return 0u;
        },
        false);
    const uint32_t untimedRelative = untimed - (at + 5);
    for (uint32_t i = 0; i < 4; ++i)
        cpu.memory()[at + 1 + i] = uint8_t(untimedRelative >> (8 * i));
    const uint64_t executed = cpu.executed();
    CHECK(!cpu.call(at, {}, result) && result == 2);
    const auto after = split.spent();
    CHECK(after[Split::kNative] == 7 && after[Split::kHost] == 2);
    CHECK(after[Split::kGuest] == cpu.executed() * 1000 + 30 && cpu.executed() > executed);
}

// Stand-ins labelled: kNative's time is theirs too, a part inside one
// keeps its label, and one labelled inside another is its own.
void testLabels() {
    uint64_t now = 0;
    Split split([&] { return now; });
    {
        const Split::Scope first(&split, Split::kNative, 2);
        now += 5;
        {
            const Split::Scope com(&split, Split::kNative); // a COM method's, inside the native
            now += 1;
        }
        {
            const Split::Scope guest(&split, Split::kGuest); // a callback into the program
            now += 7;
            const Split::Scope second(&split, Split::kNative, 4);
            now += 3;
            CHECK(split.labelled()[4] == 3);
        }
        {
            const Split::Scope sound(&split, Split::kSound, 0);
            now += 2;
        }
    }
    {
        const Split::Scope unlabelled(&split, Split::kNative);
        now += 9;
    }
    const auto labelled = split.labelled();
    CHECK(labelled.size() == 5 && labelled[2] == 6 && labelled[4] == 3 && labelled[0] == 0);
    CHECK(split.spent()[Split::kNative] == 18 && split.spent()[Split::kGuest] == 7);
}

// The processor labels each native function by its number, from 1.
void testNativeLabels() {
    x86::Cpu cpu(16u << 20);
    uint64_t now = 0;
    Split split([&] { return now; });
    cpu.setStack(0x100000);
    cpu.split = &split;
    cpu.addNative("first", [](x86::Cpu &) { return 0u; });
    const uint32_t second = cpu.addNative("second", [&](x86::Cpu &) {
        now += 4;
        return 0u;
    });
    uint32_t result = 0;
    CHECK(!cpu.call(second, {}, result));
    CHECK(split.labelled().size() == 3 && split.labelled()[2] == 4 && split.labelled()[1] == 0);
    CHECK(cpu.nativeNameAt(1) && *cpu.nativeNameAt(1) == "second" && !cpu.nativeNameAt(2));
    CHECK(!cpu.call(second, {}, result) && cpu.nativeCalls() == 2);
}

const test::Suite kSuite("common.unit.time_split",
                         {
                             {"nested", [](const std::filesystem::path &) { testNested(); }},
                             {"threads", [](const std::filesystem::path &) { testThreads(); }},
                             {"resumed", [](const std::filesystem::path &) { testResumed(); }},
                             {"processor", [](const std::filesystem::path &) { testProcessor(); }},
                             {"labels", [](const std::filesystem::path &) { testLabels(); }},
                             {"native labels", [](const std::filesystem::path &) { testNativeLabels(); }},
                         });

} // namespace
