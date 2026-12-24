// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/progress_watch.h"

#include "common/fs.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <array>
#include <map>
#include <utility>

namespace reluva::yahtzee {

using x86::Cpu;

namespace {

constexpr uint32_t kCallSize = 5; // CALL rel32

// A call in the program that Reluva has one of its own made after.
struct Place {
    uint32_t at = 0;
    uint32_t target = 0; // what it calls in the edition known
};

struct ProgramPlaces {
    Place begun;  // a mode's table is made ready, ESI the match
    Place rolled; // the cup is tipped
    Place scored; // the card is drawn again: after a score, one taken back, and a match loaded
    Place undone;
    Place loaded;
};

const std::map<std::string, ProgramPlaces> &programs() {
    static const std::map<std::string, ProgramPlaces> kPrograms = {
        {"yahtzee.exe",
         {{0x410976, 0x40a160},
          {0x411176, 0x423bf0},
          {0x414e4e, 0x414890},
          {0x4177e0, 0x414890},
          {0x416ca2, 0x414890}}},
        {"fyahtzee.exe",
         {{0x410c86, 0x40a160},
          {0x411486, 0x423bc0},
          {0x41512e, 0x414b70},
          {0x417ac0, 0x414b70},
          {0x416f82, 0x414b70}}},
        {"dyahtzee.exe",
         {{0x407026, 0x411db0},
          {0x407826, 0x423bc0},
          {0x40b58e, 0x40afd0},
          {0x40df20, 0x40afd0},
          {0x40d3e2, 0x40afd0}}},
    };
    return kPrograms;
}

} // namespace

Error watchProgress(Cpu &cpu, x86::Win32Process &process, const std::string &executable, Progress &progress,
                    const std::function<void()> &judge) {
    const auto as = [&cpu](const Place &place) {
        return cpu.read8(place.at) == 0xe8 && cpu.read32(place.at + 1) == place.target - (place.at + kCallSize);
    };
    const auto known = programs().find(fs::toLower(executable));
    const std::array<Place, 5> places =
        known == programs().end() ? std::array<Place, 5>{}
                                  : std::array{known->second.begun, known->second.rolled, known->second.scored,
                                               known->second.undone, known->second.loaded};
    if (known == programs().end() || !std::all_of(places.begin(), places.end(), as))
        return Error::fail("This " + executable + " isn't one whose progress Reluva can follow");

    // Each calls a piece of code of its own: what was called there, and a native that touches no register.
    const auto tellAfter = [&](const Place &place, const char *name, std::function<void(Cpu &)> told) {
        constexpr uint32_t kPieceSize = 16;
        const uint32_t piece = process.memory().alloc(kPieceSize);
        const uint32_t native = cpu.addNative(name, [told = std::move(told)](Cpu &thread) {
            told(thread);
            return 0u;
        });
        uint32_t to = piece;
        for (const uint32_t target : {place.target, native}) {
            cpu.write8(to, 0xe8);
            cpu.write32(to + 1, target - (to + kCallSize));
            to += kCallSize;
        }
        cpu.write8(to, 0xc3); // ret
        cpu.write32(place.at + 1, piece - (place.at + kCallSize));
    };
    tellAfter(known->second.begun, "progress: begun",
              [&progress](Cpu &thread) { progress.begun(thread.reg[Cpu::ESI]); });
    tellAfter(known->second.rolled, "progress: rolled", [judge](Cpu &) { judge(); });
    tellAfter(known->second.scored, "progress: scored", [&progress, judge](Cpu &) {
        progress.scored();
        judge();
    });
    tellAfter(known->second.undone, "progress: undone", [&progress, judge](Cpu &) {
        progress.undone();
        judge();
    });
    tellAfter(known->second.loaded, "progress: loaded", [&progress, judge](Cpu &) {
        progress.loaded();
        judge();
    });
    return Error::success();
}

} // namespace reluva::yahtzee
