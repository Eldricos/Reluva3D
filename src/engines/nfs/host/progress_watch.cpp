// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Where each game's retail program tells of the player's progress
// (docs/engines/nfs/games/nfs3/systems/achievements.md,
// docs/engines/nfs/games/nfs2se/systems/achievements.md).

#include "engines/nfs/host/game_host.h"

#include "common/fs.h"

#include <algorithm>
#include <map>

namespace reluva::nfs {

using x86::Cpu;

namespace {

constexpr uint32_t kCallSize = 5; // CALL rel32

// An instruction of the program's that Reluva puts a call of its own at.
struct Place {
    uint32_t at = 0;
    std::vector<uint8_t> bytes; // what it is in the release known
};

Place callAt(uint32_t at, uint32_t target) {
    Place place{at, {0xe8}};
    for (int shift = 0; shift < 32; shift += 8)
        place.bytes.push_back(uint8_t((target - (at + kCallSize)) >> shift));
    return place;
}

// `CMP byte [address], value`, 7 bytes.
Place compareAt(uint32_t at, uint32_t address, uint8_t value) {
    return {
        at,
        {0x80, 0x3d, uint8_t(address), uint8_t(address >> 8), uint8_t(address >> 16), uint8_t(address >> 24), value}};
}

struct CupPlace {
    Place place;
    Cup cup;
    int cars;
};

struct ProgramPlaces {
    Place step;     // a race's step
    Place raceOver; // told of once it's done
    std::vector<CupPlace> cups;
    // The sound a code makes as it's taken, and its calls, one for each code.
    uint32_t codeSound;
    std::vector<uint32_t> codeTaken;
};

const std::map<std::string, ProgramPlaces> &programs() {
    static const std::map<std::string, ProgramPlaces> kPrograms = {
        {"nfs3.exe",
         {// In the loop's branch for playing, not for a replay.
          callAt(0x4c53e1, 0x4c48d0),
          // What a race won the player, as its results are made ready.
          callAt(0x44efe7, 0x44e1a0),
          // In there: the tournament's points the most, and the last knockout race survived.
          {{{0x44e2fb, {0x8a, 0x35, 0xa8, 0xd2, 0x6f, 0x00}}, Cup::kTournament, 0}, // mov dh, [0x6fd2a8]
           {callAt(0x44e235, 0x442b60), Cup::kKnockout, 0}},
          // Taken at 0x4524e0; first the digits'.
          0x4181d0,
          {0x4525e8, 0x452665, 0x45269a, 0x4526d2, 0x45270a, 0x452742, 0x45276d, 0x45279a, 0x4527c6, 0x4527e4, 0x452802,
           0x452820, 0x45283e, 0x45285c}}},
        {"nfs2sen.exe",
         {callAt(0x45d342, 0x45d5f0),
          // The loop of a race.
          callAt(0x44f1c0, 0x45cee0),
          // As the last screen of each is left: the last round won, and the tournament's first three.
          {{{0x4164ee, {0x80, 0x0d, 0x9c, 0xde, 0x4d, 0x00, 0x01}}, Cup::kKnockout, 0}, // or byte [0x4dde9c], 1
           {compareAt(0x417910, 0x4dde9d, 3), Cup::kTournament, 3},
           {compareAt(0x417aa6, 0x4dde9d, 2), Cup::kTournament, 2},
           {compareAt(0x417ad1, 0x4dde9d, 1), Cup::kTournament, 1}},
          // Taken at 0x404df4.
          0x42f530,
          {0x404e6e, 0x404f37, 0x404f92, 0x404fd2, 0x405010, 0x40504f, 0x40508c, 0x4050b5, 0x4050ea, 0x40511c, 0x40514a,
           0x405175, 0x4051b4, 0x4051f1, 0x405238, 0x405278}}},
        {"nfs2sea.exe",
         {callAt(0x470571, 0x470970),
          callAt(0x461a06, 0x470070),
          {{{0x4162d6, {0x80, 0x0d, 0x8c, 0x0b, 0x51, 0x00, 0x01}}, Cup::kKnockout, 0}, // or byte [0x510b8c], 1
           {compareAt(0x4176b9, 0x510b8d, 3), Cup::kTournament, 3},
           {compareAt(0x417899, 0x510b8d, 2), Cup::kTournament, 2},
           {compareAt(0x4178c4, 0x510b8d, 1), Cup::kTournament, 1}},
          // Taken at 0x404e34.
          0x440900,
          {0x404eae, 0x404f77, 0x404fd2, 0x405012, 0x405050, 0x40508f, 0x4050cb, 0x4050f9, 0x405129, 0x40515b, 0x405184,
           0x4051b6, 0x4051e1, 0x405220, 0x40525d, 0x4052a4, 0x4052e4}}},
    };
    return kPrograms;
}

} // namespace

Error GameHost::watchProgress(ProgressWatch watch) {
    const auto as = [this](const Place &place) {
        uint32_t at = place.at;
        return std::all_of(place.bytes.begin(), place.bytes.end(), [&](uint8_t b) { return _cpu->read8(at++) == b; });
    };
    const auto found = programs().find(fs::toLower(_options.program));
    const ProgramPlaces *known = found == programs().end() ? nullptr : &found->second;
    if (!known || !as(known->step) || !as(known->raceOver) ||
        !std::all_of(known->cups.begin(), known->cups.end(), [&](const CupPlace &cup) { return as(cup.place); }) ||
        !std::all_of(known->codeTaken.begin(), known->codeTaken.end(),
                     [&](uint32_t at) { return as(callAt(at, known->codeSound)); }))
        return Error::fail("This release's " + _options.program + " isn't one whose progress Reluva can follow");

    // Each place calls a piece of code of its own: what was there, and a
    // native that touches no register.
    constexpr uint32_t kPieceSize = 16;
    const auto redirect = [&](const Place &place, const char *name, std::function<void()> told, bool before) {
        const uint32_t piece = _process->memory().alloc(kPieceSize);
        const uint32_t native = _cpu->addNative(name, [told = std::move(told)](Cpu &) {
            if (told)
                told();
            return 0u;
        });
        uint32_t to = piece;
        const auto call = [&](uint32_t target) {
            _cpu->write8(to, 0xe8);
            _cpu->write32(to + 1, target - (to + kCallSize));
            to += kCallSize;
        };
        if (before)
            call(native);
        if (place.bytes[0] == 0xe8) {
            call(place.at + kCallSize + _cpu->read32(place.at + 1));
        } else {
            for (const uint8_t b : place.bytes)
                _cpu->write8(to++, b);
            for (uint32_t i = kCallSize; i < place.bytes.size(); ++i)
                _cpu->write8(place.at + i, 0x90); // nop, past the call
        }
        if (!before)
            call(native);
        _cpu->write8(to, 0xc3); // ret
        _cpu->write8(place.at, 0xe8);
        _cpu->write32(place.at + 1, piece - (place.at + kCallSize));
    };
    redirect(known->step, "progress: step", std::move(watch.step), false);
    redirect(known->raceOver, "progress: race over", std::move(watch.raceOver), false);
    for (const CupPlace &won : known->cups)
        redirect(
            won.place, "progress: cup won",
            [told = watch.cupWon, cup = won.cup, cars = won.cars] {
                if (told)
                    told(cup, cars);
            },
            true);
    for (const uint32_t at : known->codeTaken)
        redirect(callAt(at, known->codeSound), "progress: code", watch.code, false);
    return Error::success();
}

} // namespace reluva::nfs
