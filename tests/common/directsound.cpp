// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectSound as a program calls it (docs/common/x86/dsound.md), past what
// common.unit.windows's cases stream and place.
//
//   reluva-tests common.unit.directsound

#include "audio/environment.h"
#include "audio/mixer.h"
#include "emulation/x86/directx/dsound.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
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
        return result;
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

// A card that mixes two buffers itself: which get them, what it says is
// left, and its property sets' interfaces, which only its own 3D buffers
// have.
void testHardware() {
    Sounds p;
    const char *const kProperties[] = {"{48d09e80-7b0c-11d0-9294-444553540000}",
                                       "{31efac30-515c-11d0-a9aa-00aa0061be93}"};
    const uint32_t caps = p.memory(96);
    p.cpu.write32(caps, 96);
    auto freeOf = [&](uint32_t offset) {
        CHECK(p.call(p.device, "GetCaps", {caps}) == 0);
        CHECK(p.cpu.read32(caps + offset) == p.cpu.read32(caps + offset + 24)); // mixing's and 3D's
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
    CHECK(p.call(p.device, "CreateSoundBuffer", {desc, p.out, 0}) == 0 && freeOf(32) == 0);

    CHECK(p.call(first, "GetCaps", {caps}) == 0 && (p.cpu.read32(caps + 4) & 0xc) == 0x4);
    const uint32_t set = p.guid("{00000000-0000-0000-0000-000000000001}");
    for (const char *iid : kProperties)
        CHECK(p.call(p.query(first, iid), "QuerySupport", {set, 0, p.out}) == 0x80004001u); // E_NOTIMPL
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

const test::Suite kSuite("common.unit.directsound",
                         {plain("notifications", testNotifications), plain("streaming", testStreaming),
                          plain("write primary", testWritePrimary), plain("maximum distance", testMaximumDistance),
                          plain("hardware", testHardware), plain("environment", testEnvironment),
                          plain("classes", testClasses)});

} // namespace
