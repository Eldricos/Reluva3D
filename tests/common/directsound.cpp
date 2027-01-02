// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectSound as a program calls it (docs/common/x86/dsound.md), past what
// common.unit.windows's cases stream and place.
//
//   reluva-tests common.unit.directsound

#include "audio/environment.h"
#include "audio/mixer.h"
#include "audio/resample.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/sound_card.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr uint32_t kPrimary = 0x1;
constexpr uint32_t kCtrl3d = 0x10;
constexpr uint32_t kPositionNotify = 0x100;
constexpr uint32_t kMuteAtMaxDistance = 0x20000;
constexpr uint32_t kOffsetStop = 0xffffffffu;
constexpr uint32_t kTimedOut = 0x102;

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// A program with a DirectSound object, its clock the test's.
struct Sounds : test::ComProgram {
    uint32_t clock = 1000;
    x86::DirectSound sound{process};
    uint32_t out = memory(8);
    uint32_t format = memory(18);
    uint32_t device = 0;

    Sounds() {
        process.milliseconds = [this] { return clock; };
        CHECK(function("DSOUND.dll", "DirectSoundCreate", {0, out, 0}) == 0);
        device = cpu.read32(out);
        setFormat(1);
    }
    uint32_t function(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    // 1000 frames a second of 16 bits: a frame a millisecond.
    void setFormat(uint16_t channels) {
        cpu.write16(format, 1);
        cpu.write16(format + 2, channels);
        cpu.write32(format + 4, 1000);
        cpu.write32(format + 8, 2000u * channels);
        cpu.write16(format + 12, uint16_t(2 * channels));
        cpu.write16(format + 14, 16);
    }
    uint32_t buffer(uint32_t flags, uint32_t bytes) {
        const uint32_t desc = memory(20);
        cpu.write32(desc, 20);
        cpu.write32(desc + 4, flags);
        cpu.write32(desc + 8, bytes);
        cpu.write32(desc + 16, flags & kPrimary ? 0 : format);
        CHECK(call(device, "CreateSoundBuffer", {desc, out, 0}) == 0);
        return cpu.read32(out);
    }
    uint32_t query(uint32_t pointer, const char *iid) {
        CHECK(call(pointer, "QueryInterface", {guid(iid), out}) == 0);
        return cpu.read32(out);
    }
    // Every sample of a buffer made `value`.
    uint32_t fill(uint32_t pointer, uint32_t bytes, int16_t value) {
        const uint32_t pieces = memory(16);
        const uint32_t result = call(pointer, "Lock", {0, bytes, pieces, pieces + 4, pieces + 8, pieces + 12, 0});
        for (uint32_t i = 0; result == 0 && i < cpu.read32(pieces + 4); i += 2)
            cpu.write16(cpu.read32(pieces) + i, uint16_t(value));
        return result ? result : call(pointer, "Unlock", {cpu.read32(pieces), cpu.read32(pieces + 4), 0, 0});
    }
    // The loudest sample of the card's next hundredth of a second.
    int heard() {
        std::vector<int16_t> frames(2 * 441);
        sound.output()->read(frames.data(), 441, 44100);
        return *std::max_element(frames.begin(), frames.end());
    }
    uint32_t event(bool manualReset = false) {
        return function("KERNEL32.dll", "CreateEventA", {0, manualReset, 0, 0});
    }
    bool isSet(uint32_t handle) { return function("KERNEL32.dll", "WaitForSingleObject", {handle, 0}) != kTimedOut; }
    uint32_t notifyAt(uint32_t pointer, const std::vector<std::pair<uint32_t, uint32_t>> &places) {
        const uint32_t list = memory(uint32_t(8 * places.size()) + 8);
        for (uint32_t i = 0; i < places.size(); ++i) {
            cpu.write32(list + 8 * i, places[i].first);
            cpu.write32(list + 8 * i + 4, places[i].second);
        }
        const uint32_t notify = query(pointer, "{b0210783-89cd-11d0-af08-00a0c925cd16}");
        return call(notify, "SetNotificationPositions", {uint32_t(places.size()), list});
    }
};

// Events set as play passes their offsets, each time round, and when the
// buffer stops, by itself or stopped.
void testNotifications() {
    Sounds p;
    const uint32_t looped = p.buffer(kPositionNotify, 200); // a tenth of a second
    const uint32_t start = p.event();
    const uint32_t middle = p.event();
    const uint32_t stopped = p.event();
    CHECK(p.notifyAt(looped, {{0, start}, {200, middle}}) == 0x80070057u); // past the end
    CHECK(p.notifyAt(looped, {{0, start}, {99, middle}, {kOffsetStop, stopped}}) == 0);
    CHECK(p.call(looped, "Play", {0, 0, 1}) == 0);
    CHECK(!p.isSet(start) && !p.isSet(middle));
    p.clock += 49;
    CHECK(!p.isSet(middle));
    p.clock += 1;
    CHECK(p.isSet(middle) && !p.isSet(middle) && !p.isSet(start));
    p.clock += 50;
    CHECK(p.isSet(start) && !p.isSet(middle));
    p.clock += 100; // all the way round
    CHECK(p.isSet(start) && p.isSet(middle) && !p.isSet(stopped));
    // Moved past an offset, play doesn't pass it.
    CHECK(p.call(looped, "SetCurrentPosition", {120}) == 0);
    p.clock += 20;
    CHECK(!p.isSet(middle) && !p.isSet(start));
    CHECK(p.call(looped, "Stop", {}) == 0);
    CHECK(p.isSet(stopped) && !p.isSet(start));
    CHECK(p.call(looped, "Stop", {}) == 0);
    CHECK(!p.isSet(stopped)); // already stopped

    // Played once: its end, found by the mixer's thread before the program.
    const uint32_t once = p.buffer(kPositionNotify, 200);
    CHECK(p.notifyAt(once, {{0, start}, {198, middle}, {kOffsetStop, stopped}}) == 0);
    CHECK(p.call(once, "Play", {0, 0, 0}) == 0);
    p.clock += 150;
    p.heard();
    CHECK(p.isSet(middle) && p.isSet(stopped) && !p.isSet(start));

    // Without the capability there's no interface to ask by.
    CHECK(p.call(p.buffer(0, 200), "QueryInterface", {p.guid("{b0210783-89cd-11d0-af08-00a0c925cd16}"), p.out}) ==
          0x80004002u);
}

// A program that streams by its notifications, waiting for each on a thread
// of its own: every frame is written before it's played, and none twice.
void testStreaming() {
    Sounds p;
    p.process.useHostThreads();
    p.process.idleTick = [&] { ++p.clock; };
    int wakes = 0;
    std::vector<uint32_t> positions;
    p.process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &) {
        const uint32_t stream = p.buffer(kPositionNotify, 400);
        const uint32_t half = p.event();
        const uint32_t end = p.event();
        const uint32_t both = p.memory(8);
        p.cpu.write32(both, half);
        p.cpu.write32(both + 4, end);
        CHECK(p.notifyAt(stream, {{0, end}, {200, half}}) == 0);
        CHECK(p.call(stream, "Play", {0, 0, 1}) == 0);
        const uint32_t began = p.clock;
        for (; wakes < 10; ++wakes) {
            const uint32_t which = p.function("KERNEL32.dll", "WaitForMultipleObjects", {2, both, 0, 5000});
            CHECK(which == uint32_t(wakes % 2));
            const uint32_t late = p.clock - began - 100u * uint32_t(wakes + 1);
            CHECK(late <= 2);
        }
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = p.process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    CHECK(!p.process.run(exe, exitCode) && wakes == 10);
}

// The primary buffer written by the program: heard in place of the others,
// which are lost until it gives it up.
void testWritePrimary() {
    Sounds p;
    p.setFormat(2);
    const uint32_t primary = p.buffer(kPrimary, 0);
    const uint32_t other = p.buffer(0, 400);
    CHECK(p.call(p.device, "SetCooperativeLevel", {0, 2}) == 0);
    CHECK(p.call(primary, "SetFormat", {p.format}) == 0);
    CHECK(p.fill(primary, 16, 1) == 0x88780046u); // DSERR_PRIOLEVELNEEDED
    CHECK(p.fill(other, 400, 500) == 0);
    CHECK(p.call(other, "Play", {0, 0, 1}) == 0);
    CHECK(p.heard() == 500);

    CHECK(p.call(p.device, "SetCooperativeLevel", {0, 4}) == 0);
    const uint32_t caps = p.memory(20);
    p.cpu.write32(caps, 20);
    CHECK(p.call(primary, "GetCaps", {caps}) == 0);
    const uint32_t size = p.cpu.read32(caps + 8);
    CHECK(size > 0);
    CHECK(p.fill(primary, size, 700) == 0);
    CHECK(p.heard() == 0); // until it plays
    CHECK(p.call(primary, "Play", {0, 0, 1}) == 0);
    CHECK(p.heard() == 700);
    CHECK(p.call(primary, "SetFormat", {p.format}) == 0x88780032u); // DSERR_INVALIDCALL: stop it first
    CHECK(p.call(other, "Play", {0, 0, 1}) == 0x88780096u);         // DSERR_BUFFERLOST
    CHECK(p.call(other, "GetStatus", {p.out}) == 0 && (p.cpu.read32(p.out) & 2));

    CHECK(p.call(p.device, "SetCooperativeLevel", {0, 2}) == 0);
    CHECK(p.call(other, "Restore", {}) == 0 && p.call(other, "Play", {0, 0, 1}) == 0);
    CHECK(p.heard() == 500);
}

// A sound past its maximum distance: as loud as there, or not heard at all
// if its buffer was made so.
void testMaximumDistance() {
    for (const uint32_t mute : {0u, kMuteAtMaxDistance}) {
        Sounds p;
        const uint32_t placed = p.buffer(kCtrl3d | mute, 400);
        CHECK(p.fill(placed, 400, 8000) == 0);
        const uint32_t where = p.query(placed, "{279afa86-4981-11ce-a521-0020af0be560}");
        CHECK(p.call(where, "SetMaxDistance", {bits(4), 0}) == 0);
        CHECK(p.call(where, "SetPosition", {0, 0, bits(8), 0}) == 0);
        CHECK(p.call(placed, "Play", {0, 0, 1}) == 0);
        CHECK(p.heard() == (mute ? 0 : 2000));
        CHECK(p.call(where, "SetPosition", {0, 0, bits(2), 0}) == 0);
        CHECK(p.heard() == 4000);
    }
}

// A steady sound to the right: on speakers, the left 20 dB down; on
// headphones, as loud at both ears once through, the head's shadow taking
// only what changes, and the left ear later.
void testHeadphones() {
    for (const bool headphones : {false, true}) {
        Sounds p;
        p.sound.useHeadphones(headphones);
        const uint32_t placed = p.buffer(kCtrl3d, 400);
        CHECK(p.fill(placed, 400, 8000) == 0);
        const uint32_t where = p.query(placed, "{279afa86-4981-11ce-a521-0020af0be560}");
        CHECK(p.call(where, "SetPosition", {bits(1), 0, 0, 0}) == 0);
        CHECK(p.call(placed, "Play", {0, 0, 1}) == 0);
        std::vector<int16_t> frames(2 * 441);
        p.sound.output()->read(frames.data(), 441, 44100);
        const int16_t left = frames[2 * 440];
        const int16_t right = frames[2 * 440 + 1];
        // On headphones, within a step of rounding through the head's filters.
        CHECK(std::abs(right - 8000) <= (headphones ? 1 : 0));
        CHECK(std::abs(left - (headphones ? 8000 : 800)) <= (headphones ? 1 : 0));
        if (headphones)
            CHECK(frames[0] == 0 && frames[1] > 0); // the left ear's yet to hear it
    }
}

// A card that mixes two buffers itself, 3D or not: which get them, what
// it says is left, and its property sets' interfaces, which only its own
// 3D buffers have.
void testHardware() {
    Sounds p;
    const char *const kProperties[] = {"{48d09e80-7b0c-11d0-9294-444553540000}",
                                       "{31efac30-515c-11d0-a9aa-00aa0061be93}"};
    const uint32_t caps = p.memory(96);
    p.cpu.write32(caps, 96);
    // Mixing's, and 3D's 24 bytes on, the same while each is 3D.
    auto freeOf = [&](uint32_t offset) {
        CHECK(p.call(p.device, "GetCaps", {caps}) == 0);
        CHECK(p.cpu.read32(caps + offset) == p.cpu.read32(caps + offset + 24));
        return p.cpu.read32(caps + offset);
    };
    const uint32_t before = p.buffer(kCtrl3d, 400);
    CHECK(p.call(before, "QueryInterface", {p.guid(kProperties[0]), p.out}) == 0x80004002u);
    CHECK(freeOf(20) == 0 && freeOf(32) == 0);

    p.sound.offerHardware(2);
    const uint32_t first = p.buffer(kCtrl3d, 400);
    CHECK(freeOf(20) == 2 && freeOf(32) == 1);
    p.buffer(kCtrl3d | 0x8, 400); // DSBCAPS_LOCSOFTWARE
    CHECK(freeOf(32) == 1);
    CHECK(p.call(p.device, "DuplicateSoundBuffer", {first, p.out}) == 0);
    const uint32_t second = p.cpu.read32(p.out);
    CHECK(freeOf(32) == 0);
    const uint32_t desc = p.memory(20);
    p.cpu.write32(desc, 20);
    p.cpu.write32(desc + 4, 0x4); // DSBCAPS_LOCHARDWARE
    p.cpu.write32(desc + 8, 400);
    p.cpu.write32(desc + 16, p.format);
    CHECK(p.call(p.device, "CreateSoundBuffer", {desc, p.out, 0}) == 0x8878000au); // DSERR_ALLOCATED
    CHECK(p.call(second, "Release", {}) == 0 && freeOf(32) == 1);
    // A buffer without 3D takes a mixing one and leaves the 3D one.
    CHECK(p.call(p.device, "CreateSoundBuffer", {desc, p.out, 0}) == 0);
    CHECK(p.call(p.device, "GetCaps", {caps}) == 0 && p.cpu.read32(caps + 32) == 0 && p.cpu.read32(caps + 56) == 1);

    CHECK(p.call(first, "GetCaps", {caps}) == 0 && (p.cpu.read32(caps + 4) & 0xc) == 0x4);
    const uint32_t set = p.guid("{00000000-0000-0000-0000-000000000001}");
    for (const char *iid : kProperties)
        CHECK(p.call(p.query(first, iid), "QuerySupport", {set, 0, p.out}) == 0x80004001u); // E_NOTIMPL
}

// The cards a player can choose: what GetCaps gives of each, its 3D
// buffers fewer than those it mixes, and EAX only where it has it.
void testCards() {
    const char *const kEaxSource = "{0306a6a7-b224-11d2-99e5-0000e8d8c722}";
    const char *const kProperties = "{31efac30-515c-11d0-a9aa-00aa0061be93}";
    CHECK(x86::findSoundCard("generic") == nullptr && x86::findSoundCard("Live") == nullptr);
    for (const x86::SoundCard &card : x86::soundCards()) {
        Sounds p;
        p.sound.useCard(&card);
        const uint32_t caps = p.memory(96);
        p.cpu.write32(caps, 96);
        CHECK(p.call(p.device, "GetCaps", {caps}) == 0);
        CHECK(p.cpu.read32(caps + 8) == card.lowestRate && p.cpu.read32(caps + 12) == card.highestRate);
        CHECK(p.cpu.read32(caps + 20) == card.mixingBuffers && p.cpu.read32(caps + 44) == card.buffers3d);
        CHECK(card.buffers3d <= card.mixingBuffers);
        const uint32_t placed = p.buffer(kCtrl3d, 400);
        if (!card.mixingBuffers) {
            // All in software: no property sets to ask.
            CHECK(p.call(placed, "QueryInterface", {p.guid(kProperties), p.out}) == 0x80004002u);
            continue;
        }
        CHECK(p.call(p.device, "GetCaps", {caps}) == 0 && p.cpu.read32(caps + 56) == card.buffers3d - 1);
        const uint32_t set = p.query(placed, kProperties);
        const uint32_t answer = p.call(set, "QuerySupport", {p.guid(kEaxSource), 1, p.out});
        CHECK(card.eax ? answer == 0 : answer == 0x80004001u);
    }
    // The most 3D ones, then a plain one still mixed by the card.
    Sounds p;
    x86::SoundCard small = x86::soundCards()[1];
    small.mixingBuffers = 2;
    small.buffers3d = 1;
    p.sound.useCard(&small);
    const uint32_t caps = p.memory(96);
    p.cpu.write32(caps, 96);
    const uint32_t placed = p.buffer(kCtrl3d, 400);
    const uint32_t desc = p.memory(20);
    p.cpu.write32(desc, 20);
    p.cpu.write32(desc + 4, kCtrl3d | 0x4); // DSBCAPS_LOCHARDWARE
    p.cpu.write32(desc + 8, 400);
    p.cpu.write32(desc + 16, p.format);
    CHECK(p.call(p.device, "CreateSoundBuffer", {desc, p.out, 0}) == 0x8878000au); // DSERR_ALLOCATED
    p.cpu.write32(desc + 4, 0x4);
    CHECK(p.call(p.device, "CreateSoundBuffer", {desc, p.out, 0}) == 0);
    CHECK(p.call(p.device, "GetCaps", {caps}) == 0 && p.cpu.read32(caps + 32) == 0 && p.cpu.read32(caps + 56) == 0);
    CHECK(p.call(placed, "Release", {}) == 0);
    CHECK(p.call(p.device, "GetCaps", {caps}) == 0 && p.cpu.read32(caps + 32) == 1 && p.cpu.read32(caps + 56) == 1);
    // None: the generic card, as without the call.
    Sounds generic;
    generic.sound.useCard(nullptr);
    const uint32_t genericCaps = generic.memory(96);
    generic.cpu.write32(genericCaps, 96);
    CHECK(generic.call(generic.device, "GetCaps", {genericCaps}) == 0 &&
          generic.cpu.read32(genericCaps + 12) == 100000 && generic.cpu.read32(genericCaps + 20) == 0);
    // Aureal's card makes A3D's class, as a card offered A3D does.
    Sounds aureal;
    aureal.sound.useCard(x86::findSoundCard("vortex2"));
    CHECK(aureal.function("ole32.dll", "CoCreateInstance",
                          {aureal.guid("{d8f1eee0-f634-11cf-8700-00a0245d918b}"), 0, 1,
                           aureal.guid("{279afa83-4981-11ce-a521-0020af0be560}"), aureal.out}) == 0);
}

// A 3D buffer in a hangar: heard on after it stops, dying away, until the
// listener is nowhere in particular again.
void testEnvironment() {
    Sounds p;
    const uint32_t placed = p.buffer(kCtrl3d, 400);
    CHECK(p.fill(placed, 200, 8000) == 0);
    auto echo = [&] {
        CHECK(p.call(placed, "SetCurrentPosition", {0}) == 0 && p.call(placed, "Play", {0, 0, 1}) == 0);
        for (int i = 0; i < 10; ++i) {
            p.clock += 10;
            p.heard();
        }
        CHECK(p.call(placed, "Stop", {}) == 0);
        return p.heard();
    };
    CHECK(echo() == 0);
    p.sound.setEnvironment(&audio::namedEnvironment(10));
    const int loud = echo();
    CHECK(loud > 100 && loud < 8000);
    int quiet = 0;
    for (int i = 0; i < 600; ++i)
        quiet = p.heard();
    // Far off it's lost; with its 3D turned off, where it is doesn't matter.
    const uint32_t where = p.query(placed, "{279afa86-4981-11ce-a521-0020af0be560}");
    CHECK(p.call(where, "SetPosition", {0, 0, bits(5000), 0}) == 0);
    const int far = echo();
    CHECK(p.call(where, "SetMode", {2, 0}) == 0);
    CHECK(far < loud / 4 && echo() > loud / 2);
    CHECK(quiet > 0 && quiet < loud / 2);
    p.sound.setEnvironment(nullptr);
    CHECK(p.heard() == 0);
}

// Made by its class; and a machine with nothing to record from, asked each
// way a program can.
void testClasses() {
    Sounds p;
    auto make = [&](const char *clsid, const char *iid) {
        return p.function("ole32.dll", "CoCreateInstance", {p.guid(clsid), 0, 1, p.guid(iid), p.out});
    };
    CHECK(make("{47d4d946-62e8-11cf-93bc-444553540000}", "{279afa83-4981-11ce-a521-0020af0be560}") == 0);
    const uint32_t made = p.cpu.read32(p.out);
    CHECK(p.call(made, "Initialize", {0}) == 0);
    p.device = made;
    CHECK(p.call(p.buffer(0, 400), "Play", {0, 0, 1}) == 0 && p.sound.buffersPlaying() == 1);

    CHECK(p.function("DSOUND.dll", "DirectSoundCaptureCreate", {0, p.out, 0}) == 0x88780078u); // DSERR_NODRIVER
    CHECK(p.cpu.read32(p.out) == 0);
    int listed = 0;
    std::string description;
    p.process.provideStdcall("TEST.dll", "Listed", 4, [&](x86::Cpu &c) {
        ++listed;
        for (uint32_t at = c.arg(1); c.read16(at); at += 2)
            description += char(c.read16(at));
        return 1u;
    });
    const uint32_t callback = p.process.provided("TEST.dll", "Listed");
    CHECK(p.function("DSOUND.dll", "DirectSoundCaptureEnumerateA", {callback, 0}) == 0 && listed == 0);
    CHECK(p.function("DSOUND.dll", "DirectSoundEnumerateW", {callback, 0}) == 0 && listed == 1);
    CHECK(description == "Primary Sound Driver");
    CHECK(make("{b0210780-89cd-11d0-af08-00a0c925cd16}", "{b0210781-89cd-11d0-af08-00a0c925cd16}") == 0);
    CHECK(p.call(p.cpu.read32(p.out), "Initialize", {0}) == 0x88780078u);
}

test::Case plain(const char *name, void (*fn)()) {
    return {name, [fn](const std::filesystem::path &) { fn(); }};
}

// EAX 2.0 as a program sets it: through a hardware buffer's property sets,
// by the numbers of Creative's eax.h.
void testEax() {
    Sounds p;
    p.sound.offerHardware(4);
    const uint32_t first = p.buffer(kCtrl3d, 400);
    const uint32_t second = p.buffer(kCtrl3d, 400);
    CHECK(p.fill(first, 200, 8000) == 0);
    const uint32_t eax = p.query(first, "{31efac30-515c-11d0-a9aa-00aa0061be93}");
    const uint32_t other = p.query(second, "{31efac30-515c-11d0-a9aa-00aa0061be93}");
    const uint32_t listener = p.guid("{0306a6a8-b224-11d2-99e5-0000e8d8c722}");
    const uint32_t source = p.guid("{0306a6a7-b224-11d2-99e5-0000e8d8c722}");
    const uint32_t value = p.memory(64);
    auto set = [&](uint32_t which, uint32_t property, uint32_t v) {
        p.cpu.write32(value, v);
        return p.call(eax, "Set", {which, property, 0, 0, value, 4});
    };
    auto get = [&](uint32_t from, uint32_t which, uint32_t property) {
        CHECK(p.call(from, "Get", {which, property, 0, 0, value, 4, p.out}) == 0 && p.cpu.read32(p.out) == 4);
        return p.cpu.read32(value);
    };
    // What is left of a tenth of a second of sound, or the sound itself.
    auto play = [&](bool direct = false) {
        CHECK(p.call(first, "SetCurrentPosition", {0}) == 0 && p.call(first, "Play", {0, 0, 1}) == 0);
        int loudest = 0;
        for (int i = 0; i < 10; ++i) {
            p.clock += 10;
            loudest = p.heard();
        }
        CHECK(p.call(first, "Stop", {}) == 0);
        const int echo = p.heard();
        for (int i = 0; i < 3000; ++i)
            p.heard();
        return direct ? loudest : echo;
    };

    // Both sets, to be read and set; and one the card hasn't.
    for (const uint32_t which : {listener, source}) {
        CHECK(p.call(eax, "QuerySupport", {which, 1, p.out}) == 0 && p.cpu.read32(p.out) == 3);
        CHECK(p.call(eax, "QuerySupport", {which, 16, p.out}) == 0x80004001u); // E_NOTIMPL
    }
    CHECK(play() == 0); // nothing's set yet
    CHECK(get(eax, listener, 2) == uint32_t(-1000) && play() == 0);

    // The environment sets all the others, for every buffer.
    CHECK(set(listener, 11, 10) == 0); // EAX_ENVIRONMENT_HANGAR
    CHECK(get(other, listener, 5) == bits(10.05f) && get(other, listener, 15) == 0x3f);
    const int hangar = play();
    CHECK(hangar > 100);
    CHECK(set(listener, 2, uint32_t(-10000)) == 0 && play() == 0);
    CHECK(set(listener, 2, 500) == 0 && get(eax, listener, 2) == 0); // the nearest in range
    CHECK(p.call(eax, "Set", {listener, 2, 0, 0, value, 2}) == 0x80070057u);

    // Its size changes what its flags say.
    CHECK(set(listener, 11, 6) == 0 && set(listener, 15, 0x3e) == 0 && set(listener, 12, bits(43.2f)) == 0);
    CHECK(get(eax, listener, 5) == bits(4.32f) && get(eax, listener, 9) == uint32_t(-289 - 1806));
    CHECK(get(eax, listener, 10) == bits(0.06f) && get(eax, listener, 11) == 6);

    // All at once, as they are: the auditorium of Creative's guide.
    const std::vector<uint32_t> all = {
        uint32_t(-789), uint32_t(-476), 0,           bits(4.32f), bits(0.59f), 0, bits(0.02f), 8, bits(0.03f), 6,
        bits(21.6f),    bits(1),        bits(-5.0f), 0x2f};
    for (uint32_t i = 0; i < all.size(); ++i)
        p.cpu.write32(value + 4 * i, all[i]);
    CHECK(p.call(eax, "Set", {listener, 1, 0, 0, value, 52}) == 0x80070057u);
    CHECK(p.call(eax, "Set", {listener, 1, 0, 0, value, 56}) == 0);
    for (uint32_t i = 0; i < all.size(); ++i)
        CHECK(get(eax, listener, 2 + i) == all[i]);

    // A wall between: what's heard and what's reflected, this buffer's only.
    CHECK(set(listener, 11, 10) == 0);
    const int direct = play(true);
    CHECK(set(source, 10, bits(1)) == 0 && set(source, 9, uint32_t(-2000)) == 0);
    CHECK(play(true) < direct / 5 && play() < hangar / 5);
    CHECK(get(other, source, 9) == 0);
    CHECK(set(source, 9, 0) == 0);

    // Deferred: until one that isn't, or either way of committing.
    const uint32_t deferred = 0x80000000u;
    CHECK(set(source, 4 | deferred, uint32_t(-10000)) == 0 && get(eax, source, 4) == 0 && play() > 100);
    CHECK(p.call(eax, "Set", {source, 0, 0, 0, 0, 0}) == 0 && play() == 0);
    CHECK(set(source, 4 | deferred, 0) == 0 && set(source, 2, 0) == 0 && play() > 100);
    CHECK(set(listener, 2 | deferred, uint32_t(-10000)) == 0 && play() > 100);
    const uint32_t desc = p.memory(20);
    p.cpu.write32(desc, 20);
    p.cpu.write32(desc + 4, kPrimary | kCtrl3d);
    CHECK(p.call(p.device, "CreateSoundBuffer", {desc, p.out, 0}) == 0);
    const uint32_t primary = p.cpu.read32(p.out);
    CHECK(p.call(p.query(primary, "{279afa84-4981-11ce-a521-0020af0be560}"), "CommitDeferredSettings", {}) == 0);
    CHECK(play() == 0);

    // DirectX 5's interface, which gives no sizes.
    const uint32_t old = p.query(first, "{48d09e80-7b0c-11d0-9294-444553540000}");
    p.cpu.write32(value, 7);
    CHECK(p.call(old, "QuerySupport", {listener, 0, 0}) == 0);
    CHECK(p.call(old, "SetProperty", {listener, 11, 0, value}) == 0);
    CHECK(p.call(old, "GetProperty", {listener, 5, 0, value}) == 0 && p.cpu.read32(value) == bits(3.92f));
}

// A program that stops writing its stream: what it held is played again, or
// is silent when that's asked for; a sound written once isn't a stream.
void testStale() {
    for (const bool silence : {false, true}) {
        Sounds p;
        if (silence)
            p.sound.silenceStale();
        const uint32_t stream = p.buffer(0, 400);
        const uint32_t once = p.buffer(0, 2000);
        CHECK(p.fill(stream, 400, 8000) == 0 && p.fill(stream, 400, 8000) == 0);
        CHECK(p.call(stream, "Play", {0, 0, 1}) == 0);
        auto tenth = [&] {
            int loudest = 0;
            for (int i = 0; i < 20; ++i) {
                loudest = p.heard();
                p.clock += 10;
            }
            return loudest;
        };
        CHECK(tenth() == 8000);
        CHECK(tenth() == (silence ? 0 : 8000));
        CHECK(p.fill(stream, 400, 8000) == 0 && p.heard() == 8000);
        CHECK(p.call(stream, "Stop", {}) == 0);
        const x86::DirectSound::Freshness f = p.sound.freshness();
        CHECK(silence ? f.staleAudible > 0 && f.staleAudibleMs.size() == f.staleAudible && f.stale < f.blocks
                      : f.blocks == 0);
        CHECK(p.fill(once, 2000, 4000) == 0 && p.call(once, "Play", {0, 0, 1}) == 0);
        for (int i = 0; i < 6; ++i)
            CHECK(tenth() == 4000);
    }
}

// A3D 1's class makes a DirectSound object with A3D's interfaces, whose 3D
// buffers fall off with distance as A3D 3's sources do (common.unit.a3d).
void testA3d1() {
    Sounds s;
    const char *const kClass = "{d8f1eee0-f634-11cf-8700-00a0245d918b}";
    const auto create = [&s, kClass] {
        return s.function("ole32.dll", "CoCreateInstance",
                          {s.guid(kClass), 0, 1, s.guid("{279afa83-4981-11ce-a521-0020af0be560}"), s.out});
    };
    CHECK(create() != 0); // a card without it
    s.sound.offerA3d();
    const std::string kIa3d2 = "{fb80d1e0-98d3-11d1-90fb-006008a1f441}";
    CHECK(s.call(s.device, "QueryInterface", {s.guid(kIa3d2), s.out}) != 0); // DirectSound's own has none
    CHECK(create() == 0);
    s.device = s.cpu.read32(s.out);
    CHECK(s.call(s.device, "QueryInterface", {s.guid(kIa3d2), s.out}) == 0);
    const uint32_t a3d = s.cpu.read32(s.out);
    CHECK(s.call(a3d, "RegisterVersion", {12}) == 0 && s.call(a3d, "RegisterVersion", {11}) != 0);
    CHECK(s.call(s.device, "Initialize", {0}) == 0);
    const uint32_t caps = s.memory(40);
    s.cpu.write32(caps, 40);
    CHECK(s.call(a3d, "GetSoftwareCaps", {caps}) == 0 && s.cpu.read32(caps + 4) == 30);
    CHECK(s.call(a3d, "GetHFAbsorbFactor", {s.out}) == 0 && s.cpu.read32(s.out) == bits(1));
    CHECK(s.call(a3d, "SetHFAbsorbFactor", {bits(-1)}) != 0 && s.call(a3d, "SetHFAbsorbFactor", {0}) == 0);
    CHECK(s.call(a3d, "SetResourceManagerMode", {4}) != 0 && s.call(a3d, "SetResourceManagerMode", {2}) == 0);
    CHECK(s.call(a3d, "GetResourceManagerMode", {s.out}) == 0 && s.cpu.read32(s.out) == 2);

    const uint32_t placed = s.buffer(kCtrl3d, 400);
    CHECK(s.fill(placed, 400, 8000) == 0);
    const uint32_t where = s.query(placed, "{279afa86-4981-11ce-a521-0020af0be560}");
    CHECK(s.call(where, "SetPosition", {0, 0, bits(10), 0}) == 0 && s.call(placed, "Play", {0, 0, 1}) == 0);
    CHECK(s.heard() == 800);
}

// DirectSound 8's machine: its card made by DirectSoundCreate8, and buffers
// of any format it takes, a thousand frames a second.
struct Sounds8 : Sounds {
    static constexpr const char *kCard = "{2b81caeb-2038-45a2-8543-e2d9d9d5b7bc}";
    static constexpr const char *kPlayback = "{def00000-9c6d-47ed-aaf1-4dda8f2b5c03}";
    static constexpr const char *kCapture = "{def00001-9c6d-47ed-aaf1-4dda8f2b5c03}";
    static constexpr const char *kVoicePlayback = "{def00002-9c6d-47ed-aaf1-4dda8f2b5c03}";
    static constexpr const char *kVoiceCapture = "{def00003-9c6d-47ed-aaf1-4dda8f2b5c03}";
    static constexpr const char *kOther = "{0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0}";
    static constexpr const char *kPcm = "{00000001-0000-0010-8000-00aa00389b71}";
    static constexpr const char *kFloat = "{00000003-0000-0010-8000-00aa00389b71}";

    explicit Sounds8(bool version8 = true) {
        if (!version8)
            return;
        sound.provideVersion8();
        CHECK(function("DSOUND.dll", "DirectSoundCreate8", {0, out, 0}) == 0);
        device = cpu.read32(out);
    }
    // A WAVEFORMATEX, or with a subtype a WAVEFORMATEXTENSIBLE.
    uint32_t wave(uint16_t tag, uint16_t channels, uint16_t bits, const char *subtype = nullptr, uint32_t mask = 0,
                  uint16_t valid = 0) {
        const uint32_t f = memory(40);
        const uint16_t align = uint16_t(channels * bits / 8);
        cpu.write16(f, subtype ? 0xfffe : tag);
        cpu.write16(f + 2, channels);
        cpu.write32(f + 4, 1000);
        cpu.write32(f + 8, 1000u * align);
        cpu.write16(f + 12, align);
        cpu.write16(f + 14, bits);
        if (subtype) {
            cpu.write16(f + 16, 22);
            cpu.write16(f + 18, valid ? valid : bits);
            cpu.write32(f + 20, mask);
            x86::ComHost::writeGuid(cpu, f + 24, subtype);
        }
        return f;
    }
    // Makes a buffer of a tenth of a second: its result, the buffer in `made`.
    uint32_t make(uint32_t wave, uint32_t flags = 0, uint32_t on = 0) {
        const uint32_t desc = memory(20);
        cpu.write32(desc, 20);
        cpu.write32(desc + 4, flags);
        cpu.write32(desc + 8, 100u * cpu.read16(wave + 12));
        cpu.write32(desc + 16, wave);
        cpu.write32(out, 0);
        const uint32_t r = call(on ? on : device, "CreateSoundBuffer", {desc, out, 0});
        made = cpu.read32(out);
        return r;
    }
    // Each frame of a buffer made `frame`'s bytes, and played looping.
    void play(uint32_t buffer, const std::vector<uint8_t> &frame) {
        const uint32_t pieces = memory(16);
        CHECK(call(buffer, "Lock", {0, 0, pieces, pieces + 4, pieces + 8, pieces + 12, 2}) == 0);
        const uint32_t bytes = cpu.read32(pieces + 4);
        for (uint32_t i = 0; i < bytes; ++i)
            cpu.write8(cpu.read32(pieces) + i, frame[i % frame.size()]);
        CHECK(call(buffer, "Unlock", {cpu.read32(pieces), bytes, 0, 0}) == 0);
        CHECK(call(buffer, "Play", {0, 0, 1}) == 0);
    }
    // What the card's two speakers give of the next frame.
    std::pair<int, int> speakers() {
        int16_t frame[2];
        sound.output()->read(frame, 1, 44100);
        return {frame[0], frame[1]};
    }
    uint32_t made = 0;
};

std::vector<uint8_t> littleEndian(const std::vector<uint32_t> &samples, uint32_t width) {
    std::vector<uint8_t> bytes;
    for (const uint32_t v : samples)
        for (uint32_t i = 0; i < width; ++i)
            bytes.push_back(uint8_t(v >> (8 * i)));
    return bytes;
}

// GetDeviceID, the cards listed, and which of their GUIDs make a card.
void testDeviceIds() {
    Sounds8 p;
    const char *dll = "DSOUND.dll";
    const uint32_t to = p.memory(16);
    auto id = [&](const char *from) {
        p.cpu.write32(to, 0);
        const uint32_t r = p.function(dll, "GetDeviceID", {p.guid(from), to});
        return r ? std::to_string(r) : x86::ComHost::guid(p.cpu, to);
    };
    const std::string card = Sounds8::kCard;
    CHECK(id(Sounds8::kPlayback) == card && id(Sounds8::kVoicePlayback) == card && id(Sounds8::kCard) == card);
    CHECK(id(Sounds8::kCapture) == std::to_string(0x88780078u)); // DSERR_NODRIVER: nothing to record with
    CHECK(id(Sounds8::kVoiceCapture) == std::to_string(0x88780078u));
    CHECK(id(Sounds8::kOther) == std::to_string(0x80070057u)); // DSERR_INVALIDPARAM
    CHECK(p.function(dll, "GetDeviceID", {0, to}) == 0x80070057u);
    CHECK(p.function(dll, "#9", {p.guid(Sounds8::kPlayback), 0}) == 0x80070057u);

    // The primary driver without a GUID, then the card by its own, while
    // the callback goes on.
    std::vector<std::string> listed;
    uint32_t goOn = 1;
    p.process.provideStdcall("TEST.dll", "Listed", 4, [&](x86::Cpu &c) {
        listed.push_back((c.arg(0) ? x86::ComHost::guid(c, c.arg(0)) : "none") + " " + c.string(c.arg(1)) + " " +
                         c.string(c.arg(2)));
        return goOn;
    });
    const uint32_t callback = p.process.provided("TEST.dll", "Listed");
    CHECK(p.function(dll, "DirectSoundEnumerateA", {callback, 0}) == 0);
    CHECK(listed.size() == 2 && listed[0] == "none Primary Sound Driver " && listed[1] == card + " Reluva Sound ");
    goOn = 0;
    CHECK(p.function(dll, "#2", {callback, 0}) == 0 && listed.size() == 3);
    CHECK(p.function(dll, "DirectSoundEnumerateW", {0, 0}) == 0x80070057u);

    for (const char *g : {Sounds8::kPlayback, Sounds8::kVoicePlayback, Sounds8::kCard}) {
        CHECK(p.function(dll, "DirectSoundCreate8", {p.guid(g), p.out, 0}) == 0 && p.cpu.read32(p.out));
        CHECK(p.function(dll, "DirectSoundCreate", {p.guid(g), p.out, 0}) == 0 && p.cpu.read32(p.out));
    }
    for (const char *g : {Sounds8::kCapture, Sounds8::kOther}) {
        CHECK(p.function(dll, "DirectSoundCreate8", {p.guid(g), p.out, 0}) == 0x88780078u && !p.cpu.read32(p.out));
        CHECK(p.function(dll, "#1", {p.guid(g), p.out, 0}) == 0x88780078u && !p.cpu.read32(p.out));
    }
    // CoCreateInstance's, initialized for a card that isn't there, then for this one.
    CHECK(p.function("ole32.dll", "CoCreateInstance",
                     {p.guid("{3901cc3f-84b5-4fa4-ba35-aa8172b8a09b}"), 0, 1,
                      p.guid("{c50a7e93-f395-4834-9ef6-7fa99de50966}"), p.out}) == 0);
    const uint32_t later = p.cpu.read32(p.out);
    CHECK(p.call(later, "Initialize", {p.guid(Sounds8::kOther)}) == 0x88780078u);
    CHECK(p.call(later, "Compact", {}) == 0x887800aau); // DSERR_UNINITIALIZED still
    CHECK(p.call(later, "Initialize", {p.guid(Sounds8::kCard)}) == 0);

    // Without DirectSound 8, as before: any GUID is the card, and nothing finds IDs.
    Sounds8 old(false);
    CHECK(old.function(dll, "DirectSoundCreate", {old.guid(Sounds8::kOther), old.out, 0}) == 0);
    CHECK(!old.process.provided(dll, "GetDeviceID") && !old.process.provided(dll, "#9"));
}

// The speakers a program sets are the system's, as the documentation's
// values allow; without DirectSound 8 they stay stereo.
void testSpeakers() {
    Sounds8 p;
    const uint32_t config = p.memory(4);
    auto speakers = [&](uint32_t device) {
        CHECK(p.call(device, "GetSpeakerConfig", {config}) == 0);
        return p.cpu.read32(config);
    };
    CHECK(speakers(p.device) == 4); // DSSPEAKER_STEREO
    const uint32_t wide = 4 | 20 << 16;
    CHECK(p.call(p.device, "SetSpeakerConfig", {wide}) == 0 && speakers(p.device) == wide);
    CHECK(p.call(p.device, "SetSpeakerConfig", {6}) == 0 && speakers(p.device) == 6); // 5.1
    for (const uint32_t refused : {10u, 6u | 20u << 16, 4u | 7u << 16, 0x104u, 4u | 1u << 24})
        CHECK(p.call(p.device, "SetSpeakerConfig", {refused}) == 0x80070057u);
    CHECK(p.call(p.device, "GetSpeakerConfig", {0}) == 0x80070057u);
    CHECK(p.function("DSOUND.dll", "DirectSoundCreate8", {0, p.out, 0}) == 0 && speakers(p.cpu.read32(p.out)) == 6);
    for (const uint32_t each : {0u, 1u, 2u, 3u, 5u, 7u, 8u, 9u, 4u | 5u << 16, 4u | 10u << 16, 4u | 180u << 16})
        CHECK(p.call(p.device, "SetSpeakerConfig", {each}) == 0 && speakers(p.device) == each);

    Sounds8 old(false);
    CHECK(old.call(old.device, "SetSpeakerConfig", {10}) == 0);
    CHECK(old.call(old.device, "GetSpeakerConfig", {config}) == 0 && old.cpu.read32(config) == 4);
}

// Buffers of 24 and 32 bits, floating point and six channels: what they
// give back of their format, and how they're heard on two speakers.
void testFormats8() {
    Sounds8 p;
    const uint32_t bytes = p.memory(40);
    auto format = [&](uint32_t buffer, uint32_t room) {
        p.cpu.write32(p.out, 0);
        CHECK(p.call(buffer, "GetFormat", {0, 0, p.out}) == 0);
        const uint32_t size = p.cpu.read32(p.out);
        std::memset(p.cpu.memory().data() + bytes, 0, 40);
        const uint32_t r = p.call(buffer, "GetFormat", {bytes, room, p.out});
        return r ? r : size;
    };
    const uint32_t mono24 = p.wave(1, 1, 24, Sounds8::kPcm, 0x4);
    CHECK(p.make(mono24) == 0);
    const uint32_t b24 = p.made;
    CHECK(format(b24, 18) == 0x80070057u && format(b24, 40) == 40);
    CHECK(std::memcmp(p.cpu.memory().data() + bytes, p.cpu.memory().data() + mono24, 40) == 0);
    p.play(b24, littleEndian({0x123456}, 3));
    // 0x123456 is 0x1234.56 of 16 bits; one channel is heard in both
    // speakers, whatever its mask.
    CHECK(p.speakers() == std::make_pair(4660, 4660));
    CHECK(p.call(b24, "Stop", {}) == 0);

    CHECK(p.make(p.wave(1, 1, 24, Sounds8::kPcm, 0, 20)) == 0);
    p.play(p.made, littleEndian({0x123450}, 3)); // 20 bits, at the top of their 24
    CHECK(p.speakers() == std::make_pair(4660, 4660));
    CHECK(p.call(p.made, "Stop", {}) == 0);

    CHECK(p.make(p.wave(1, 2, 32, Sounds8::kPcm)) == 0);
    p.play(p.made, littleEndian({0x12345678, 0xedcba988}, 4));
    CHECK(p.speakers() == std::make_pair(4660, -4660));
    CHECK(p.call(p.made, "Stop", {}) == 0);

    // Floating point, as WAVEFORMATEX gives it, and loud past its range.
    const uint32_t plainFloat = p.wave(3, 2, 32);
    CHECK(p.make(plainFloat) == 0);
    const uint32_t floats = p.made;
    CHECK(format(floats, 18) == 18 && p.cpu.read16(bytes) == 3 && p.cpu.read16(bytes + 16) == 0);
    p.play(floats, littleEndian({bits(0.25f), bits(-0.5f)}, 4));
    CHECK(p.speakers() == std::make_pair(8192, -16384));
    CHECK(p.call(floats, "Stop", {}) == 0);
    CHECK(p.make(p.wave(3, 1, 32, Sounds8::kFloat)) == 0);
    p.play(p.made, littleEndian({bits(2.0f)}, 4));
    CHECK(p.speakers() == std::make_pair(32767, 32767));
    CHECK(p.call(p.made, "Stop", {}) == 0);

    // 5.1, by its mask and by none: front left and right as they are, the
    // centre and the back at -3 dB, the low frequencies left out.
    const std::vector<uint8_t> six = littleEndian({1000, 2000, 3000, 4000, 5000, 6000}, 2);
    for (const uint32_t mask : {0x3fu, 0u}) {
        CHECK(p.make(p.wave(1, 6, 16, Sounds8::kPcm, mask)) == 0);
        p.play(p.made, six);
        CHECK(p.speakers() == std::make_pair(6656, 8363));
        CHECK(p.call(p.made, "Stop", {}) == 0);
    }
    // Two of three channels given speakers: the third isn't heard.
    CHECK(p.make(p.wave(1, 3, 16, Sounds8::kPcm, 0x3)) == 0);
    p.play(p.made, littleEndian({1000, 2000, 30000}, 2));
    CHECK(p.speakers() == std::make_pair(1000, 2000));
    CHECK(p.call(p.made, "Stop", {}) == 0);

    // Refused: what WAVEFORMATEX can't say, more than 8 channels, more
    // precision than the container, 16-bit floating point, another subtype,
    // and 3D in more than one channel.
    const uint32_t kBadFormat = 0x88780064u;
    CHECK(p.make(p.wave(1, 1, 24)) == kBadFormat && !p.made);
    CHECK(p.make(p.wave(1, 6, 16)) == kBadFormat);
    CHECK(p.make(p.wave(3, 6, 32)) == kBadFormat);
    CHECK(p.make(p.wave(1, 9, 16, Sounds8::kPcm)) == kBadFormat);
    CHECK(p.make(p.wave(1, 1, 24, Sounds8::kPcm, 0, 32)) == kBadFormat);
    CHECK(p.make(p.wave(1, 1, 16, Sounds8::kFloat)) == kBadFormat);
    CHECK(p.make(p.wave(1, 1, 16, "{00000006-0000-0010-8000-00aa00389b71}")) == kBadFormat);
    CHECK(p.make(p.wave(1, 6, 16, Sounds8::kPcm), kCtrl3d) == 0x80070057u);
    CHECK(p.make(p.wave(1, 1, 24, Sounds8::kPcm), kCtrl3d) == 0);

    // The primary buffer's format, in six channels.
    CHECK(p.make(p.wave(1, 2, 16), kPrimary) == 0);
    const uint32_t primary = p.made;
    CHECK(p.call(primary, "SetFormat", {p.wave(1, 6, 24, Sounds8::kPcm, 0x3f)}) == 0 && format(primary, 40) == 40);
    CHECK(p.call(primary, "SetFormat", {p.wave(1, 6, 24)}) == kBadFormat);

    // Without DirectSound 8, and with the older interface beside it, as before.
    Sounds8 old(false);
    for (const uint32_t refused :
         {old.wave(1, 1, 24, Sounds8::kPcm), old.wave(3, 2, 32), old.wave(1, 2, 16, Sounds8::kPcm)})
        CHECK(old.make(refused) == kBadFormat);
    CHECK(p.function("DSOUND.dll", "DirectSoundCreate", {0, p.out, 0}) == 0);
    CHECK(p.make(p.wave(3, 2, 32), 0, p.cpu.read32(p.out)) == kBadFormat);
}

// The blocks of a stream not written again, in 24 bits: quiet is quiet,
// as the samples are, not as 16 bits would read their bytes.
void testStale24() {
    for (const uint32_t value : {0x003f00u, 0x200000u}) {
        Sounds8 p;
        p.sound.silenceStale();
        CHECK(p.make(p.wave(1, 1, 24, Sounds8::kPcm)) == 0);
        const uint32_t pieces = p.memory(16);
        for (int twice = 0; twice < 2; ++twice) {
            CHECK(p.call(p.made, "Lock", {0, 0, pieces, pieces + 4, pieces + 8, pieces + 12, 2}) == 0);
            for (uint32_t i = 0; i < 300; ++i)
                p.cpu.write8(p.cpu.read32(pieces) + i, uint8_t(value >> (8 * (i % 3))));
            CHECK(p.call(p.made, "Unlock", {p.cpu.read32(pieces), 300, 0, 0}) == 0);
        }
        CHECK(p.call(p.made, "Play", {0, 0, 1}) == 0);
        for (int i = 0; i < 30; ++i) {
            p.heard();
            p.clock += 10;
        }
        const x86::DirectSound::Freshness f = p.sound.freshness();
        CHECK(f.stale > 0 && (value < 0x10000 ? f.staleAudible == 0 : f.staleAudible > 0));
    }
}

// Between a buffer's samples, as the player chose: the nearest unless
// they did, a line or a curve when they do.
void testResampling() {
    for (const std::optional<audio::Resampling> kind :
         {std::optional<audio::Resampling>(), std::optional(audio::Resampling::kNearest),
          std::optional(audio::Resampling::kLinear), std::optional(audio::Resampling::kCubic)}) {
        Sounds p;
        const uint32_t looped = p.buffer(0, 200); // 100 frames: 0, 1000, 0, 1000...
        const uint32_t pieces = p.memory(16);
        CHECK(p.call(looped, "Lock", {0, 200, pieces, pieces + 4, pieces + 8, pieces + 12, 0}) == 0);
        for (uint32_t i = 0; i < 100; ++i)
            p.cpu.write16(p.cpu.read32(pieces) + 2 * i, uint16_t(i % 2 ? 1000 : 0));
        CHECK(p.call(looped, "Unlock", {p.cpu.read32(pieces), 200, 0, 0}) == 0);
        CHECK(p.call(looped, "Play", {0, 0, 1}) == 0);
        // Twice the buffer's rate: each second output frame halfway between two.
        const std::shared_ptr<audio::OutputStream> output = p.sound.output();
        output->resample(kind);
        int16_t frames[16];
        output->read(frames, 8, 2000);
        const bool nearest = !kind || *kind == audio::Resampling::kNearest;
        for (int i = 0; i < 8; ++i) {
            const int expected = i % 2 ? (nearest ? (i % 4 == 1 ? 0 : 1000) : 500) : (i % 4 ? 1000 : 0);
            CHECK(frames[2 * i] == expected && frames[2 * i + 1] == expected);
        }
    }
}

const test::Suite kSuite("common.unit.directsound",
                         {plain("notifications", testNotifications), plain("streaming", testStreaming),
                          plain("write primary", testWritePrimary), plain("maximum distance", testMaximumDistance),
                          plain("hardware", testHardware), plain("cards", testCards),
                          plain("environment", testEnvironment), plain("eax", testEax), plain("stale", testStale),
                          plain("classes", testClasses), plain("a3d 1", testA3d1), plain("device ids", testDeviceIds),
                          plain("speakers", testSpeakers), plain("formats 8", testFormats8),
                          plain("stale 24 bits", testStale24), plain("resampling", testResampling),
                          plain("headphones", testHeadphones)});

} // namespace
