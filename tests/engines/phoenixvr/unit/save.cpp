// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: saved games, a file written by hand read back,
// and one written and read again.

#include "engines/phoenixvr/formats/save.h"

#include "tests/support/test.h"

#include <bit>
#include <cstring>

using namespace reluva;
using namespace reluva::phoenixvr;

namespace {

// A saved game's bytes, as the game lays them out.
struct Bytes {
    std::vector<uint8_t> data;

    void u8(uint8_t v) { data.push_back(v); }
    void u16(uint16_t v) {
        u8(uint8_t(v));
        u8(uint8_t(v >> 8));
    }
    void u32(uint32_t v) {
        u16(uint16_t(v));
        u16(uint16_t(v >> 16));
    }
    void f32(float v) { u32(std::bit_cast<uint32_t>(v)); }
    void str(const std::string &s) {
        u32(uint32_t(s.size()));
        data.insert(data.end(), s.begin(), s.end());
    }
    void zeros(size_t n) { data.insert(data.end(), n, 0); }
};

Bytes byHand() {
    Bytes b;
    for (char c : std::string("SH02"))
        b.u8(uint8_t(c));
    b.u8(0);
    b.u8(0xcc); // three bytes the game leaves as they were
    b.u8(0xcc);
    b.u8(0xcc);
    b.f32(1.5f);
    b.str("User0");
    b.str("Slot3");
    for (uint32_t v : {12u, 15u, 2026u, 9u, 5u})
        b.u32(v);
    b.u32(2); // level 3
    b.u32(2);
    b.str("LOADMODE");
    b.f32(0);
    b.str("A");
    b.f32(-1);
    b.str("warpcc.vr");
    b.f32(1.25f); // the view
    b.f32(1.5f);
    b.f32(1.0f);
    b.f32(0.5f); // the volumes, the filter
    b.f32(0.75f);
    b.u32(1);
    b.u32(4); // the pointers, the sprite carried
    b.u32(10);
    b.str("I_KEY");
    b.u32(50);
    b.u32(60);
    b.u32(2);
    b.u32(1); // a sound
    b.str("C:\\TMOTM\\level3\\wind.wav");
    b.f32(1);
    b.u32(0);
    b.u32(0); // no music
    b.u8(1);  // the gauge
    b.str("BOMB");
    for (uint32_t v : {1000u, 100u, 11u, 0u, 0u, 0u})
        b.u32(v);
    b.zeros(16);
    b.str("BOMB_VAR");
    b.zeros(5); // the torches
    b.f32(1200);
    b.u32(0);
    b.u32(0);
    b.str("");
    b.str("I_TORCH");
    b.u32(2); // the messages' times
    b.u32(uint32_t(-1));
    b.u32(3);
    b.u32(1); // an item shown
    b.u32(1);
    b.u8(1);
    for (uint32_t v : {1u, 13u, 2u, 1u, 1u, 1u, 0u})
        b.u32(v);
    b.str("I_BANDAGE");
    b.zeros(32);
    b.u32(1); // a parcel not
    b.u32(3);
    b.u8(0);
    for (uint32_t v : {9u, 20u, uint32_t(-1), 0u, 1u, 1u, 0u})
        b.u32(v);
    b.str("I_PACKAGE");
    b.zeros(32);
    b.u32(1);
    b.str("I_RIBBON");
    b.u32(21);
    b.u32(1); // a note
    for (uint16_t v : {2026, 12, 2, 15, 9, 4, 30, 0})
        b.u16(v);
    b.u32(7);
    b.u32(1); // a puzzle
    b.str("PUZZLE_DIVAN_STATUS");
    b.u32(1);
    b.u32(1);
    b.str("puzzle_divan_open");
    b.u32(1);
    b.u32(0);
    return b;
}

void testRead() {
    const Bytes b = byHand();
    SaveSlot slot;
    CHECK(readSaveSlot(b.data, slot) && slot.file == "Slot3" && slot.year == 2026 && slot.minute == 5);
    SaveGame s;
    const Error err = readSave(b.data, s);
    CHECK(!err);
    if (err)
        return;
    CHECK(s.level == 2 && s.variables.size() == 2 && s.variables[1].name == "A" && s.variables[1].value == -1.0f);
    CHECK(s.warp == "warpcc.vr" && s.yaw == 1.25f && s.zoom == 1.0f && s.soundVolume == 0.75f && s.filter == 1);
    CHECK(s.onTest == 4 && s.onIdle == 10 && s.carried == "I_KEY" && s.carriedY == 60 && s.carriedFrame == 2);
    CHECK(s.sounds.size() == 1 && s.sounds[0].path == "C:\\TMOTM\\level3\\wind.wav" && s.music.empty());
    CHECK(s.gauge.shown && s.gauge.progress == "BOMB" && s.gauge.event == 1000 && s.gauge.frames == 11 &&
          s.gauge.warp == "BOMB_VAR");
    CHECK(s.torches.limit == 1200.0f && s.torches.secondItem == "I_TORCH");
    CHECK(s.timesLeft.size() == 2 && s.timesLeft[0] == -1 && s.timesLeft[1] == 3);
    CHECK(s.shown.size() == 1 && s.shown[0].keep && s.shown[0].name == "I_BANDAGE" && s.shown[0].row == 1);
    CHECK(s.hidden.size() == 1 && s.hidden[0].tag == 3 && s.hidden[0].column == -1 && s.hidden[0].parts.size() == 1 &&
          s.hidden[0].parts[0].number == 21);
    CHECK(s.notebook.size() == 1 && s.notebook[0].time[3] == 15 && s.notebook[0].message == 7);
    CHECK(s.puzzles.size() == 1 && s.puzzles[0].steps.size() == 1 &&
          (s.puzzles[0].expected == std::vector<uint32_t>{0}));

    // Written again it's the same, but for the three bytes left as they were.
    std::vector<uint8_t> again = writeSave(s);
    std::vector<uint8_t> want = b.data;
    std::memset(want.data() + 5, 0, 3);
    CHECK(again == want);
}

void testNotOne() {
    Bytes b = byHand();
    std::vector<uint8_t> cut(b.data.begin(), b.data.end() - 3);
    SaveGame s;
    CHECK(readSave(cut, s));
    b.data[10] = 0; // another version
    SaveSlot slot;
    CHECK(!readSaveSlot(b.data, slot) && readSave(b.data, s));
    b = byHand();
    b.data[3] = '1';
    CHECK(!readSaveSlot(b.data, slot));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.save",
                                        {
                                            {"read", [](const std::filesystem::path &) { testRead(); }},
                                            {"not one", [](const std::filesystem::path &) { testNotOne(); }},
                                        });
