// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectSound as a program calls it (docs/common/x86/dsound.md), past what
// common.unit.windows's cases stream and place.
//
//   reluva-tests common.unit.directsound

#include "audio/environment.h"
#include "audio/mixer.h"
#include "common/maths.h"
#include "emulation/x86/directx/dsound.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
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

// A program streaming a tone into a looping buffer, each half written
// again as soon as it has played, on a card whose clock is slower or
// faster than the process's by one part in 441. For two minutes nothing
// is heard but the tone: no half is heard after it has been written over,
// nor does the output jump to catch up.
void testDriftingCard() {
    for (const int frames : {440, 442}) {
        Sounds p;
        constexpr uint32_t kHalf = 500; // frames, of a millisecond
        const uint32_t streamed = p.buffer(0, 4 * kHalf);
        const uint32_t pieces = p.memory(16);
        uint32_t written = 0;
        const auto writeHalf = [&] {
            const uint32_t at = written % (2 * kHalf) * 2;
            CHECK(p.call(streamed, "Lock", {at, 2 * kHalf, pieces, pieces + 4, pieces + 8, pieces + 12, 0}) == 0);
            for (uint32_t i = 0; i < kHalf; ++i, ++written) {
                const double turn = double(written % 200) / 200; // five a second
                const int16_t value = int16_t(8000 * maths::sin(turn * 2 * 3.14159265358979));
                p.cpu.write16(p.cpu.read32(pieces) + 2 * i, uint16_t(value));
            }
            CHECK(p.call(streamed, "Unlock", {p.cpu.read32(pieces), 2 * kHalf, 0, 0}) == 0);
        };
        writeHalf();
        writeHalf();
        CHECK(p.call(streamed, "Play", {0, 0, 1}) == 0);
        const uint32_t started = p.clock;
        const auto output = p.sound.output();
        std::vector<int16_t> out(size_t(frames) * 2);
        int last = 0;
        int most = 0;
        while (p.clock - started < 120'000) {
            output->read(out.data(), frames, 44100);
            for (size_t i = 0; i < out.size(); i += 2) {
                most = std::max(most, std::abs(out[i] - last));
                last = out[i];
            }
            p.clock += 10;
            if (written - (p.clock - started) <= kHalf)
                writeHalf();
        }
        CHECK(most > 0 && most < 10); // the tone's own steepest is 6
    }
}

// A card that now and then asks 80 ms late, then for all it missed at once:
// the sound goes on as if it had asked on time, as its clock hasn't drifted.
void testLateCard() {
    std::vector<int16_t> heard[2];
    for (const bool late : {false, true}) {
        Sounds p;
        constexpr uint32_t kFrames = 200;
        const uint32_t looped = p.buffer(0, 2 * kFrames);
        const uint32_t pieces = p.memory(16);
        CHECK(p.call(looped, "Lock", {0, 2 * kFrames, pieces, pieces + 4, pieces + 8, pieces + 12, 0}) == 0);
        for (uint32_t i = 0; i < kFrames; ++i)
            p.cpu.write16(p.cpu.read32(pieces) + 2 * i, uint16_t(i < kFrames / 2 ? i * 50 : (kFrames - i) * 50));
        CHECK(p.call(looped, "Unlock", {p.cpu.read32(pieces), 2 * kFrames, 0, 0}) == 0);
        CHECK(p.call(looped, "Play", {0, 0, 1}) == 0);
        const auto output = p.sound.output();
        std::vector<int16_t> &out = heard[late];
        out.resize(size_t(2 * 441 * 1000));
        int asked = 0;
        for (int block = 0; block < 1000; ++block, p.clock += 10) {
            if (late && block % 50 >= 41 && block % 50 < 49)
                continue;
            for (; asked <= block; ++asked)
                output->read(out.data() + size_t(asked) * 2 * 441, 441, 44100);
        }
    }
    CHECK(heard[0] == heard[1]);
}

// Between two of a slow buffer's samples the card plays what lies between.
void testBetweenSamples() {
    Sounds p;
    const uint32_t once = p.buffer(0, 2000);
    const uint32_t pieces = p.memory(16);
    CHECK(p.call(once, "Lock", {0, 2000, pieces, pieces + 4, pieces + 8, pieces + 12, 0}) == 0);
    for (uint32_t i = 0; i < 1000; ++i)
        p.cpu.write16(p.cpu.read32(pieces) + 2 * i, uint16_t(i * 10));
    CHECK(p.call(once, "Unlock", {p.cpu.read32(pieces), 2000, 0, 0}) == 0);
    CHECK(p.call(once, "Play", {0, 0, 0}) == 0);
    int16_t out[16];
    p.sound.output()->read(out, 8, 4000);
    CHECK(out[0] == 0 && out[2] == 2 && out[4] == 5 && out[6] == 7 && out[8] == 10 && out[14] == 17);
}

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

const test::Suite kSuite("common.unit.directsound",
                         {plain("notifications", testNotifications), plain("streaming", testStreaming),
                          plain("drifting card", testDriftingCard), plain("late card", testLateCard),
                          plain("between samples", testBetweenSamples), plain("write primary", testWritePrimary),
                          plain("maximum distance", testMaximumDistance), plain("hardware", testHardware),
                          plain("environment", testEnvironment), plain("eax", testEax), plain("stale", testStale),
                          plain("classes", testClasses), plain("a3d 1", testA3d1)});

} // namespace
