// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectInput's force feedback in the x86 emulator: its effects, and what
// those playing add up to.
//
//   reluva-tests common.unit.force_effects

#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/force_effects.h"

#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using x86::DiEffect;
using x86::sumForces;

namespace {

// DirectInput effects as a program would set them, in a little memory of
// their own: DIEFFECT read, and what playing effects add up to.
void testForceEffects() {
    std::map<uint32_t, uint32_t> memory;
    auto read32 = [&](uint32_t a) { return memory.count(a) ? memory[a] : 0u; };
    // A DIEFFECT at 0x100 (56 bytes): object offsets, cartesian, half a
    // second, gain 8000, on X alone, coming from -X; its DICONSTANTFORCE at
    // 0x200 and an envelope at 0x300.
    auto effect = [&](uint32_t flags, uint32_t axes, uint32_t typeBytes) {
        memory[0x100] = 56;
        memory[0x104] = flags;
        memory[0x108] = 500000;
        memory[0x110] = 8000;
        memory[0x11c] = axes;
        memory[0x120] = 0x180; // rgdwAxes
        memory[0x124] = 0x190; // rglDirection
        memory[0x128] = 0;
        memory[0x12c] = typeBytes;
        memory[0x130] = 0x200;
        memory[0x134] = 0;
    };
    effect(0x2 | 0x10, 1, 4);
    memory[0x180] = 0;            // X, by offset
    memory[0x190] = uint32_t(-1); // from -X
    memory[0x200] = 5000;         // magnitude
    DiEffect push;
    CHECK(DiEffect::kindOf(0x13541c20, push.kind) && push.kind == DiEffect::kConstant);
    CHECK(!DiEffect::kindOf(0x6f1d2b60, push.kind));
    push.set(read32, 0x100, 0x3ff);
    CHECK(push.durationUs == 500000 && push.gain == 8000 && push.xAxis == 0 && push.magnitude == 5000);
    CHECK(push.alongX() == -1.0f);
    // Not playing: nothing. Playing, with the device at half gain:
    // 5000/10000 x 0.8 x 0.5, from -X.
    CHECK(sumForces({&push}, 10000, 1000).constant == 0);
    push.playing = true;
    push.startedMs = 1000;
    GamepadForce f = sumForces({&push}, 5000, 1200);
    CHECK(std::fabs(f.constant + 0.2f) < 1e-4f);
    // Done after its half second (one iteration); for ever with infinite.
    CHECK(sumForces({&push}, 10000, 1500).constant == 0);
    push.iterations = DiEffect::kInfinite;
    CHECK(sumForces({&push}, 10000, 9000).constant != 0);
    push.iterations = 1;

    // An envelope: attack from 0 over 0.1 s, so halfway through it half.
    memory[0x128] = 0x300;
    memory[0x300] = 20;
    memory[0x304] = 0;
    memory[0x308] = 100000;
    push.set(read32, 0x100, 0x80); // DIEP_ENVELOPE alone
    CHECK(push.envelope && push.attackUs == 100000);
    f = sumForces({&push}, 10000, 1050);
    CHECK(std::fabs(f.constant + 0.2f) < 1e-3f); // -(5000/2)/10000 x 0.8

    // Two axes, polar, from the east (90 degrees): all of it along +X.
    effect(0x2 | 0x20, 2, 4);
    memory[0x180] = 0;
    memory[0x184] = 4;
    memory[0x190] = 9000;
    DiEffect polar;
    polar.set(read32, 0x100, 0x3ff);
    CHECK(polar.axisCount == 2 && std::fabs(polar.alongX() - 1.0f) < 1e-4f);
    // On Y alone: none of it along X.
    effect(0x2 | 0x10, 1, 4);
    memory[0x180] = 4;
    DiEffect onY;
    onY.set(read32, 0x100, 0x3ff);
    CHECK(onY.xAxis == -1 && onY.alongX() == 0);

    // A sine (DIPERIODIC: magnitude, offset, phase, period in us) and a
    // spring (DICONDITION), as a game makes them for an engine and a
    // wheel's centring.
    effect(0x2 | 0x10, 1, 16);
    memory[0x180] = 0;
    memory[0x190] = 1;
    memory[0x200] = 3000;
    memory[0x204] = 0;
    memory[0x20c] = 83000;
    DiEffect sine;
    sine.kind = DiEffect::kSine;
    sine.set(read32, 0x100, 0x3ff);
    sine.playing = true;
    sine.durationUs = DiEffect::kInfinite;
    effect(0x2 | 0x10, 1, 24);
    memory[0x200] = 1000; // offset
    memory[0x204] = 7000; // + coefficient
    memory[0x208] = 7000; // - coefficient
    memory[0x20c] = 9500; // + saturation
    memory[0x210] = 9500;
    DiEffect spring;
    spring.kind = DiEffect::kSpring;
    spring.set(read32, 0x100, 0x3ff);
    spring.playing = true;
    spring.durationUs = DiEffect::kInfinite;
    f = sumForces({&sine, &spring}, 10000, 5000);
    CHECK(std::fabs(f.vibration - 0.24f) < 1e-4f && f.vibrationPeriodMs == 83 && !f.vibrationSquare);
    CHECK(std::fabs(f.spring - 0.56f) < 1e-4f && std::fabs(f.springCentre - 0.1f) < 1e-4f &&
          std::fabs(f.springSaturation - 0.95f) < 1e-4f);
    CHECK(f.constant == 0 && f.damper == 0);
    // SetParameters with only the type-specific part keeps the rest.
    memory[0x204] = 2000;
    memory[0x208] = 2000;
    memory[0x108] = 1;
    spring.set(read32, 0x100, 0x100);
    CHECK(spring.durationUs == DiEffect::kInfinite && spring.positiveCoefficient == 2000);
}

// A push along Y alone: nothing to a wheel, all of it to a rumble.
void testAnyDirection() {
    DiEffect vibration;
    vibration.kind = DiEffect::kSine;
    vibration.playing = true;
    vibration.iterations = 1;
    vibration.durationUs = 100000;
    vibration.gain = 10000;
    vibration.axisCount = 2;
    vibration.xAxis = 0;
    vibration.coordinates = 0x20;
    vibration.magnitude = 5000;
    vibration.periodUs = 40000;
    DiEffect push = vibration;
    push.kind = DiEffect::kConstant;
    push.magnitude = 3000;
    DiEffect across = push;
    across.direction[0] = 27000; // from the west: along -X
    across.magnitude = 4000;
    const GamepadForce wheel = sumForces({&vibration, &push}, 10000, 0);
    CHECK(wheel.vibration < 1e-4f && std::fabs(wheel.constant) < 1e-4f);
    const GamepadForce pad = sumForces({&vibration, &push, &across}, 10000, 0, true);
    CHECK(std::fabs(pad.vibration - 0.5f) < 1e-4f && std::fabs(pad.constant + 0.5f) < 1e-4f);
}

// DirectInput as a program finds a controller with forces, its device
// ready to be acquired: absolute X and Y at 0 and 4 of its data.
struct Stick {
    test::ComProgram p;
    x86::DirectInput directInput{p.process};
    GamepadState pad;
    uint32_t out = p.memory(16);
    uint32_t device = 0;

    Stick() {
        pad.name = "Test pad";
        pad.forceFeedback = true;
        directInput.setGamepad(0, &pad);
        uint32_t r = 1;
        const uint32_t iid = p.guid("{9a4cb684-236d-11d3-8e9d-00c04f6844ae}"); // IDirectInput7A
        CHECK(!p.cpu.call(p.process.provided("DINPUT.dll", "DirectInputCreateEx"), {0, 0x700, iid, out, 0}, r) &&
              r == 0);
        const uint32_t first = p.guid("{52e1a000-c9f3-11cf-bfc7-444553540000}");
        CHECK(p.call(p.cpu.read32(out), "CreateDevice", {first, out, 0}) == 0);
        device = p.cpu.read32(out);
        const uint32_t x = p.guid("{a36d02e0-c9f3-11cf-bfc7-444553540000}");
        const uint32_t y = p.guid("{a36d02e1-c9f3-11cf-bfc7-444553540000}");
        const uint32_t objects = words({x, 0, 0x00ffff03, 0, y, 4, 0x00ffff03, 0});
        CHECK(p.call(device, "SetDataFormat", {words({24, 16, 1, 8, 2, objects})}) == 0);
    }
    uint32_t words(const std::vector<uint32_t> &values) {
        const uint32_t at = p.memory(uint32_t(4 * values.size()));
        for (size_t i = 0; i < values.size(); ++i)
            p.cpu.write32(at + 4 * uint32_t(i), values[i]);
        return at;
    }
    // A 25 Hz sine of half strength for a second, along Y (polar, from the north).
    uint32_t sine() {
        return words({52, 0x22, 1000000, 0, 10000, 0xffffffffu, 0, 2, words({0, 4}), words({0, 0}), 0, 16,
                      words({5000, 0, 0, 40000})});
    }
    uint32_t create(const char *guid, uint32_t effect) {
        const uint32_t r = p.call(device, "CreateEffect", {p.guid(guid), effect, out, 0});
        return r ? 0 : p.cpu.read32(out);
    }
};

const char *const kSine = "{13541c23-8e33-11d0-9ad0-00a0c9a06e35}";

// What tells a program that a controller has forces.
void testForceDevice() {
    Stick s;
    test::ComProgram &p = s.p;
    const uint32_t caps = s.words({44, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    CHECK(p.call(s.device, "GetCapabilities", {caps}) == 0 && (p.cpu.read32(caps + 4) & 0x100));
    std::vector<uint32_t> types;
    const uint32_t note = p.cpu.addNative("test!Note", [&](x86::Cpu &c) {
        types.push_back(c.read32(c.arg(0) + (c.read32(c.arg(0)) == 316 ? 24 : 20)));
        c.reg[x86::Cpu::EAX] = 1;
        return 8u;
    });
    CHECK(p.call(s.device, "EnumObjects", {note, 0, 0x01000003}) == 0);
    CHECK((types == std::vector<uint32_t>{0x01000002, 0x01000102}));
    types.clear();
    CHECK(p.call(s.device, "EnumEffects", {note, 0, 0}) == 0 && types.size() == 11);
    types.clear();
    CHECK(p.call(s.device, "EnumEffects", {note, 0, 3}) == 0 && types.size() == 5);
    const uint32_t info = p.memory(292);
    p.cpu.write32(info, 292);
    CHECK(p.call(s.device, "GetEffectInfo", {info, p.guid(kSine)}) == 0 && p.cpu.string(info + 32) == "Sine");
    CHECK(s.create("{13541c2b-8e33-11d0-9ad0-00a0c9a06e35}", 0) == 0); // a custom force
}

// An effect from its making to its end.
void testEffectObject() {
    Stick s;
    test::ComProgram &p = s.p;
    const uint32_t effect = s.create(kSine, s.sine());
    CHECK(effect != 0);
    if (!effect)
        return;
    const auto rumble = [&] { return s.directInput.gamepadForce(0, true).vibration; };
    const auto state = [&] {
        CHECK(p.call(s.device, "GetForceFeedbackState", {s.out}) == 0);
        return p.cpu.read32(s.out);
    };
    CHECK(p.call(effect, "Start", {1, 0}) == 0x80040205u); // not acquired
    CHECK(p.call(s.device, "SetCooperativeLevel", {0, 9}) == 0 && p.call(s.device, "Acquire", {}) == 0);
    CHECK(rumble() == 0 && state() == 0x52);
    CHECK(p.call(effect, "Start", {1, 0}) == 0 && state() == 0x50);
    CHECK(std::fabs(rumble() - 0.5f) < 1e-3f && s.directInput.gamepadForce(0, false).vibration < 1e-3f);
    CHECK(s.directInput.gamepadForce(1, true).vibration == 0);
    CHECK(p.call(effect, "GetEffectStatus", {s.out}) == 0 && p.cpu.read32(s.out) == 1);

    // Asked for with no room for its own parameters, then with it.
    const uint32_t axes = p.memory(8);
    const uint32_t direction = p.memory(8);
    const uint32_t specific = p.memory(16);
    const uint32_t envelope = s.words({20, 0, 0, 0, 0});
    const uint32_t got = s.words({52, 0x21, 0, 0, 0, 0, 0, 2, axes, direction, envelope, 0, 0});
    CHECK(p.call(effect, "GetParameters", {got, 0x1ff}) == 0x80040202u && p.cpu.read32(got + 44) == 16);
    p.cpu.write32(got + 40, envelope);
    p.cpu.write32(got + 48, specific);
    CHECK(p.call(effect, "GetParameters", {got, 0x1ff}) == 0);
    CHECK(p.cpu.read32(got + 8) == 1000000 && p.cpu.read32(got + 40) == 0); // it has no envelope
    CHECK(p.cpu.read32(axes) == 2 && p.cpu.read32(axes + 4) == 0x102 && p.cpu.read32(direction) == 0);
    CHECK(p.cpu.read32(specific) == 5000 && p.cpu.read32(specific + 12) == 40000);
    p.cpu.write32(got + 4, 0x12); // the same direction, cartesian, the axes by offset
    CHECK(p.call(effect, "GetParameters", {got, 0x60}) == 0 && p.cpu.read32(axes + 4) == 4);
    CHECK(p.cpu.read32(direction) == 0 && int32_t(p.cpu.read32(direction + 4)) == -10000);

    // Changed while it plays, and the device's own strength.
    p.cpu.write32(got + 16, 5000);
    CHECK(p.call(effect, "SetParameters", {got, 0x4}) == 0 && std::fabs(rumble() - 0.25f) < 1e-3f);
    const uint32_t gain = s.words({20, 16, 0, 0, 5000});
    CHECK(p.call(s.device, "SetProperty", {7, gain}) == 0 && std::fabs(rumble() - 0.125f) < 1e-3f);
    CHECK(p.call(s.device, "SendForceFeedbackCommand", {4}) == 0 && rumble() == 0);
    CHECK(p.call(s.device, "SendForceFeedbackCommand", {8}) == 0 && rumble() > 0);
    CHECK(p.call(effect, "Stop", {}) == 0 && rumble() == 0);

    // Letting go of the device stops it; so does the effect's end.
    CHECK(p.call(effect, "Start", {1, 0}) == 0 && rumble() > 0);
    CHECK(p.call(s.device, "Unacquire", {}) == 0 && rumble() == 0 && state() == 0x52);
    CHECK(p.call(effect, "SetParameters", {got, 0x4}) == 3); // DI_DOWNLOADSKIPPED
    CHECK(p.call(s.device, "Acquire", {}) == 0 && rumble() == 0);
    CHECK(p.call(effect, "Start", {1, 0}) == 0 && rumble() > 0);
    CHECK(p.call(effect, "Release", {}) == 0 && rumble() == 0 && state() == 0x53);
}

// Effects that say something wrong aren't made.
void testWrongEffects() {
    Stick s;
    const auto refused = [&](uint32_t field, uint32_t value) {
        const uint32_t effect = s.sine();
        s.p.cpu.write32(effect + field, value);
        return s.p.call(s.device, "CreateEffect", {s.p.guid(kSine), effect, s.out, 0}) == 0x80070057u;
    };
    CHECK(refused(0, 48) && refused(28, 0) && refused(28, 3) && refused(44, 12));
    CHECK(refused(32, 0xfffffff0u) && refused(36, 0xfffffff0u) && refused(48, 0xfffffff0u));
    CHECK(refused(32, s.words({0, 0})) && refused(32, s.words({0, 8}))); // X twice; no such axis
    CHECK(refused(4, 0x20) && refused(4, 0x02) && refused(40, s.words({16, 0, 0, 0, 0})));
    const uint32_t effect = s.create(kSine, 0);
    CHECK(effect != 0 && s.p.call(s.device, "SetCooperativeLevel", {0, 9}) == 0);
    CHECK(s.p.call(s.device, "Acquire", {}) == 0);
    CHECK(effect && s.p.call(effect, "Start", {1, 0}) == 0x80040206u); // nothing to play yet
}

const test::Suite kSuite("common.unit.force_effects",
                         {{"effects", [](const std::filesystem::path &) { testForceEffects(); }},
                          {"any direction", [](const std::filesystem::path &) { testAnyDirection(); }},
                          {"device", [](const std::filesystem::path &) { testForceDevice(); }},
                          {"effect object", [](const std::filesystem::path &) { testEffectObject(); }},
                          {"wrong effects", [](const std::filesystem::path &) { testWrongEffects(); }}});

} // namespace
