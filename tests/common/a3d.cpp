// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Aureal A3D's sources in the world, as the listener hears them: pitch and
// Doppler shift, cones, orientations given as angles or as vectors, and
// what polygons keep from them or send back.
//
//   reluva-tests common.unit.a3d

#include "audio/mixer.h"
#include "emulation/x86/a3d.h"
#include "common/maths.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 22050;
constexpr uint32_t kSeconds = 4;
constexpr int kPeriod = 50; // the wave's, in frames
constexpr int16_t kLevel = 8000;

uint32_t bits(float value) {
    uint32_t out;
    std::memcpy(&out, &value, 4);
    return out;
}
float number(uint32_t value) {
    float out;
    std::memcpy(&out, &value, 4);
    return out;
}

// A listener at the origin, facing along -z, and a source with a square
// wave, 10 m to its front, that isn't fading with distance there.
struct Scene : test::ComProgram {
    static constexpr uint32_t kReflections = 0x2;
    static constexpr uint32_t kOcclusions = 0x40;
    static constexpr uint32_t kQuads = 4;
    static constexpr uint32_t kSubface = 0x80000000u;

    x86::A3d a3d{process};
    audio::Mixer mixer{kRate};
    uint32_t clock = 0;
    uint32_t out = memory(24);
    uint32_t api = 0;
    uint32_t listener = 0;
    uint32_t source = 0;
    uint32_t geometry = 0;
    uint32_t samples = 0; // the wave's, in the process's memory
    int sharpest = 0;     // the largest step between samples hear() last heard

    // With A3D 3's interfaces or A3D 2's, on a card that does what polygons
    // need or doesn't, heard on speakers or headphones.
    explicit Scene(bool version3 = true, bool polygons = true, bool headphones = false) {
        a3d.mixer = &mixer;
        a3d.geometry = polygons;
        a3d.headphones = headphones;
        process.milliseconds = [this] { return clock; };
        uint32_t r = 1;
        CHECK(!cpu.call(
                  process.provided("ole32.dll", "CoCreateInstance"),
                  {guid("{92fa2c24-253c-11d2-90fb-006008a1f441}"), 0, 1,
                   guid(version3 ? "{9ae07221-8ac4-11d3-b6aa-00600879f3ee}" : "{e4c40280-ccba-11d2-9dcf-00500411582f}"),
                   out},
                  r) &&
              r == 0);
        api = cpu.read32(out);
        CHECK(call(api, "QueryInterface", {guid("{c398e563-d90b-11d1-90fb-006008a1f441}"), out}) == 0);
        listener = cpu.read32(out);
        CHECK(
            call(api, "QueryInterface",
                 {guid(version3 ? "{4730c6c2-b797-11d3-a33d-00104b67d10e}" : "{c398e561-d90b-11d1-90fb-006008a1f441}"),
                  out}) == 0);
        geometry = cpu.read32(out);
        CHECK(call(api, "Init", {0, kReflections | kOcclusions, 0}) == 0);
        CHECK(call(api, "NewSource", {0, out}) == 0);
        source = cpu.read32(out);
        const uint32_t format = memory(18);
        cpu.write32(format, 1u << 16 | 1);
        cpu.write32(format + 4, kRate);
        cpu.write32(format + 8, 2 * kRate);
        cpu.write32(format + 12, 16u << 16 | 2);
        CHECK(call(source, version3 ? "SetAudioFormat" : "SetWaveFormat", {format}) == 0);
        const uint32_t bytes = 2 * kRate * kSeconds;
        CHECK(call(source, version3 ? "AllocateAudioData" : "AllocateWaveData", {bytes}) == 0);
        CHECK(call(source, "Lock", {0, bytes, out, out + 4, out + 8, out + 12, 0}) == 0);
        samples = cpu.read32(out);
        for (uint32_t i = 0; i < bytes / 2; ++i)
            cpu.write16(samples + 2 * i, uint16_t(i % kPeriod < kPeriod / 2 ? kLevel : -kLevel));
        set(source, "SetMinMaxDistance", {100, 5000, 0});
        set(source, "SetPosition3f", {0, 0, -10});
    }
    // A method whose arguments are floats.
    void set(uint32_t object, const std::string &name, const std::vector<float> &values) {
        std::vector<uint32_t> args;
        for (const float each : values)
            args.push_back(bits(each));
        CHECK(call(object, name, args) == 0);
    }
    // What's heard of it in half a second once it's under way: how many
    // times as fast as recorded, and how loud, of the wave's own level.
    std::pair<double, double> hear() {
        CHECK(call(source, "Rewind", {}) == 0 && call(source, "Play", {1}) == 0);
        int crossings = 0;
        int loudest = 0;
        int before = 0;
        sharpest = 0;
        for (int i = 0; i < 100; ++i) {
            clock += 10;
            CHECK(call(api, "Flush", {}) == 0);
            constexpr int kFrames = kRate / 100;
            std::array<int16_t, 2 * size_t(kFrames)> heard{};
            mixer.mix(heard.data(), kFrames);
            if (i < 50)
                continue;
            for (size_t f = 0; f < heard.size(); f += 2) {
                const int now = std::max(int(heard[f]), int(heard[f + 1])) > 0 ? 1 : -1;
                crossings += before && now != before;
                before = now;
                if (f)
                    sharpest = std::max(sharpest, std::abs(int(heard[f]) - int(heard[f - 2])));
                loudest = std::max({loudest, std::abs(int(heard[f])), std::abs(int(heard[f + 1]))});
            }
        }
        CHECK(call(source, "Stop", {}) == 0);
        return {double(crossings) / (kRate / 2 / (kPeriod / 2)), double(loudest) / kLevel};
    }
    // What's heard of a click at its start, played once, over a second: both ears' samples.
    std::vector<int16_t> click() {
        for (uint32_t i = 0; i < kRate * kSeconds; ++i)
            cpu.write16(samples + 2 * i, uint16_t(i < 20 ? kLevel : 0));
        CHECK(call(source, "Rewind", {}) == 0 && call(source, "Play", {0}) == 0);
        std::vector<int16_t> all;
        for (int i = 0; i < 100; ++i) {
            CHECK(call(api, "Flush", {}) == 0);
            clock += 10;
            constexpr int kFrames = kRate / 100;
            std::array<int16_t, 2 * size_t(kFrames)> heard{};
            mixer.mix(heard.data(), kFrames);
            all.insert(all.end(), heard.begin(), heard.end());
        }
        CHECK(call(source, "Stop", {}) == 0);
        return all;
    }
    uint32_t material(float reflected, float reflectedHigh, float passed, float passedHigh) {
        CHECK(call(geometry, "NewMaterial", {out}) == 0);
        const uint32_t made = cpu.read32(out);
        set(made, "SetReflectance", {reflected, reflectedHigh});
        set(made, "SetTransmittance", {passed, passedHigh});
        return made;
    }
    // A square across z, `half` to each side of its middle.
    void square(float x, float y, float z, float half, uint32_t type = kQuads) {
        CHECK(call(geometry, "Begin", {type}) == 0);
        set(geometry, "Vertex3f", {x - half, y - half, z});
        set(geometry, "Vertex3f", {x + half, y - half, z});
        set(geometry, "Vertex3f", {x + half, y + half, z});
        set(geometry, "Vertex3f", {x - half, y + half, z});
        CHECK(call(geometry, "End", {}) == 0);
    }
    float blocked() {
        CHECK(call(source, "GetOcclusionFactor", {out}) == 0);
        return number(cpu.read32(out));
    }
};

bool near(double value, double wanted, double within) {
    if (std::abs(value - wanted) <= within)
        return true;
    std::fprintf(stderr, "%f, not %f\n", value, wanted);
    return false;
}

void testPitch() {
    Scene s;
    CHECK(near(s.hear().first, 1, 0.02) && near(s.hear().second, 1, 0.02));
    s.set(s.source, "SetPitch", {1.5f});
    CHECK(near(s.hear().first, 1.5, 0.03));
    s.set(s.source, "SetPitch", {1});

    // Coming at a quarter of the speed of sound, going at it, and crossing.
    s.set(s.source, "SetVelocity3f", {0, 0, 85});
    CHECK(near(s.hear().first, 4 / 3.0, 0.03));
    s.set(s.source, "SetVelocity3f", {0, 0, -85});
    CHECK(near(s.hear().first, 0.8, 0.02));
    s.set(s.source, "SetVelocity3f", {85, 0, 0});
    CHECK(near(s.hear().first, 1, 0.02));
    // Heard without a gap though its shift changes all the while.
    CHECK(s.call(s.source, "Rewind", {}) == 0 && s.call(s.source, "Play", {1}) == 0);
    int silent = 0;
    for (int i = 0; i < 6000; ++i) {
        s.set(s.source, "SetVelocity3f", {0, 0, i % 2 ? 20.0f : 21.0f});
        s.clock += 10;
        CHECK(s.call(s.api, "Flush", {}) == 0);
        std::array<int16_t, 2 * size_t(kRate / 100)> heard{};
        s.mixer.mix(heard.data(), kRate / 100);
        silent += i > 50 && heard[0] == 0 && heard[heard.size() - 2] == 0;
    }
    CHECK(silent == 0);
    s.set(s.source, "SetVelocity3f", {0, 0, 0});
    // The listener's own movement counts, from the next flush.
    s.set(s.source, "SetVelocity3f", {0, 0, 0});
    s.set(s.listener, "SetVelocity3f", {0, 0, -85});
    CHECK(near(s.hear().first, 1.25, 0.03));

    // Its scales, one for all and one for the source, slow sound down; at 0 there's no shift.
    s.set(s.api, "SetDopplerScale", {4});
    s.set(s.source, "SetDopplerScale", {0.5f});
    CHECK(near(s.hear().first, 1.5, 0.03));
    CHECK(s.call(s.source, "GetDopplerScale", {s.out}) == 0 && number(s.cpu.read32(s.out)) == 0.5f);
    s.set(s.api, "SetDopplerScale", {0});
    CHECK(near(s.hear().first, 1, 0.02));
    // With four units to a metre, the same speed is a quarter of what it was.
    s.set(s.api, "SetDopplerScale", {2});
    s.set(s.api, "SetUnitsPerMeter", {4});
    CHECK(near(s.hear().first, 1 + 85 / 1360.0, 0.02));
    // One the program has native is as it was recorded.
    CHECK(s.call(s.source, "SetRenderMode", {1}) == 0 && near(s.hear().first, 1, 0.02));
}

void testCone() {
    Scene s;
    s.set(s.source, "SetCone", {30, 90, 0.2f});
    s.set(s.source, "SetOrientation6f", {0, 0, 1, 0, 1, 0});
    CHECK(near(s.hear().second, 1, 0.02)); // facing the listener
    s.set(s.source, "SetOrientation6f", {0, 0, -1, 0, 1, 0});
    CHECK(near(s.hear().second, 0.2, 0.02));
    // Halfway between its angles, so halfway between its gains.
    const float turn = maths::sin(std::numbers::pi_v<float> / 3);
    s.set(s.source, "SetOrientation6f", {turn, 0, 0.5f, 0, 1, 0});
    CHECK(near(s.hear().second, 0.6, 0.02));
    // The same by its heading: from -z round to the listener, and 60 degrees more.
    s.set(s.source, "SetOrientationAngles3f", {240, 0, 0});
    CHECK(near(s.hear().second, 0.6, 0.02));
    s.set(s.source, "SetCone", {30, 0, 0.2f}); // no outer angle: no cone
    CHECK(near(s.hear().second, 1, 0.02));
    CHECK(s.call(s.source, "GetCone", {s.out, s.out + 4, s.out + 8}) == 0 && number(s.cpu.read32(s.out)) == 30);
}

void testOrientation() {
    Scene s;
    const auto read = [&s](const std::string &name, int count) {
        CHECK(s.call(s.listener, name, {s.out}) == 0);
        std::vector<float> values;
        for (int i = 0; i < count; ++i)
            values.push_back(number(s.cpu.read32(s.out + 4 * uint32_t(i))));
        return values;
    };
    const auto same = [](const std::vector<float> &a, const std::vector<float> &b) {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                          [](float x, float y) { return std::abs(x - y) < 1e-3f; });
    };
    CHECK(same(read("GetOrientation6fv", 6), {0, 0, -1, 0, 1, 0}));
    s.set(s.listener, "SetOrientationAngles3f", {90, 0, 0}); // to its left
    CHECK(same(read("GetOrientation6fv", 6), {-1, 0, 0, 0, 1, 0}));
    s.set(s.listener, "SetOrientationAngles3f", {0, 90, 0}); // up
    CHECK(same(read("GetOrientation6fv", 6), {0, 1, 0, 0, 0, 1}));
    s.set(s.listener, "SetOrientationAngles3f", {40, -25, 70});
    CHECK(same(read("GetOrientationAngles3fv", 3), {40, -25, 70}));
    // By address, as by value.
    const uint32_t at = s.memory(12);
    s.cpu.write32(at + 4, bits(5));
    CHECK(s.call(s.listener, "SetPosition3fv", {at}) == 0 && same(read("GetPosition3fv", 3), {0, 5, 0}));
}

void testOcclusion() {
    for (const bool version3 : {true, false}) {
        Scene s(version3);
        const uint32_t g = s.geometry;
        // Until occlusion's enabled a wall does nothing.
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.square(0, 0, -5, 2);
        CHECK(near(s.hear().second, 1, 0.02));
        CHECK(s.call(g, "Enable", {Scene::kOcclusions}) == 0 && s.call(g, "IsEnabled", {Scene::kOcclusions}) == 1);
        CHECK(s.hear().second == 0); // as made, a material lets nothing through
        // Off the straight line, or behind the source, it's not in the way.
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.square(5, 0, -5, 2);
        s.square(0, 0, -15, 2);
        CHECK(near(s.hear().second, 1, 0.02));
        const int sharp = s.sharpest;

        // What two let through; without its high part, a sound's edges are gone.
        CHECK(s.call(g, "BindMaterial", {s.material(1, 1, 0.5f, 1)}) == 0);
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.square(0, 0, -5, 2);
        CHECK(near(s.hear().second, 0.5, 0.02) && near(s.sharpest, sharp / 2.0, 200));
        s.square(0, 0, -6, 2); // after Flush: not in the frame
        CHECK(near(s.hear().second, 0.5, 0.02));
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.square(0, 0, -5, 2);
        s.square(0, 0, -6, 2);
        CHECK(near(s.hear().second, 0.25, 0.02));
        CHECK(s.call(g, "BindMaterial", {s.material(1, 1, 1, 0.1f)}) == 0);
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.square(0, 0, -5, 2);
        CHECK(near(s.hear().second, 1, 0.05) && s.sharpest < 3 * sharp / 4);
        // The equaliser's the same, without a wall.
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.set(s.source, "SetEq", {0.1f});
        CHECK(near(s.hear().second, 1, 0.05) && s.sharpest < 3 * sharp / 4);
        s.set(s.source, "SetEq", {1});

        // Neither the source's mode nor the polygons' leaves it out.
        CHECK(s.call(g, "BindMaterial", {s.material(1, 1, 0.5f, 1)}) == 0);
        CHECK(s.call(g, "SetRenderMode", {Scene::kReflections}) == 0 && s.call(s.api, "Clear", {}) == 0);
        s.square(0, 0, -5, 2);
        CHECK(near(s.hear().second, 1, 0.02));
        CHECK(s.call(g, "SetRenderMode", {Scene::kReflections | Scene::kOcclusions}) == 0);
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.square(0, 0, -5, 2);
        CHECK(s.call(s.source, "SetRenderMode", {0x4}) == 0 && near(s.hear().second, 1, 0.02));
        CHECK(s.call(s.source, "SetRenderMode", {0xc}) == 0 && near(s.hear().second, 0.5, 0.02));

        // A door in the wall, half open, then all the way, then shut.
        CHECK(s.call(g, "BindMaterial", {s.material(1, 1, 0, 0)}) == 0);
        const uint32_t door = s.memory(4);
        s.cpu.write32(door, bits(0.5f));
        CHECK(s.call(s.api, "Clear", {}) == 0);
        s.square(0, 0, -5, 4);
        CHECK(s.call(g, "SetOpeningFactorfv", {door}) == 0);
        s.square(0, 0, -5, 1, Scene::kQuads | Scene::kSubface);
        CHECK(near(s.hear().second, 0.5, 0.02));
        CHECK(s.call(s.source, "Play", {1}) == 0 && s.call(s.api, "Flush", {}) == 0 && near(s.blocked(), 0.5, 0.01));
        s.cpu.write32(door, bits(1));
        CHECK(near(s.hear().second, 1, 0.02) && s.blocked() == 0);
        s.cpu.write32(door, 0);
        CHECK(s.hear().second == 0);
    }
}

void testLists() {
    Scene s;
    const uint32_t g = s.geometry;
    CHECK(s.call(g, "Enable", {Scene::kOcclusions}) == 0);
    // Recorded where the matrix put it then, whatever it is when it's called.
    CHECK(s.call(g, "NewList", {s.out}) == 0);
    const uint32_t list = s.cpu.read32(s.out);
    CHECK(s.call(list, "End", {}) == 0x80040049u); // before Begin
    CHECK(s.call(list, "Begin", {}) == 0);
    s.set(g, "Translate3f", {0, 0, -5});
    s.set(g, "Rotate3f", {90, 0, 0, 1});
    s.square(-1, 1, 0, 0.5f); // turned about z to (-1, -1)
    s.set(g, "Rotate3f", {90, 0, 1, 0});
    CHECK(s.call(list, "End", {}) == 0);
    CHECK(s.call(list, "Begin", {}) == 0x80040048u); // it can't be changed
    CHECK(s.call(s.api, "Clear", {}) == 0 && s.call(list, "Call", {}) == 1);
    CHECK(near(s.hear().second, 1, 0.02));
    // The matrix is as it was before; the source and the listener go behind the square.
    s.set(g, "Translate3f", {-1, -1, 0});
    CHECK(s.call(g, "BindSource", {s.source}) == 0 && s.call(g, "BindListener", {}) == 0);
    CHECK(s.call(s.api, "Clear", {}) == 0 && s.call(list, "Call", {}) == 1);
    CHECK(s.hear().second == 0);

    // The stack: 32 deep.
    int pushed = 0;
    while (s.call(g, "PushMatrix", {}) == 0)
        ++pushed;
    CHECK(pushed == 31);
    CHECK(s.call(g, "LoadIdentity", {}) == 0 && s.call(g, "PopMatrix", {}) == 0);
    const uint32_t matrix = s.memory(64);
    CHECK(s.call(g, "GetMatrix", {matrix}) == 0 && number(s.cpu.read32(matrix + 48)) == -1);
    while (--pushed)
        CHECK(s.call(g, "PopMatrix", {}) == 0);
    CHECK(s.call(g, "PopMatrix", {}) != 0);
}

void testReflections() {
    for (const bool version3 : {true, false}) {
        Scene s(version3);
        const uint32_t g = s.geometry;
        CHECK(s.call(g, "Enable", {Scene::kReflections}) == 0);
        const auto loudestFrom = [](const std::vector<int16_t> &heard, size_t from) {
            size_t at = 2 * from;
            for (size_t i = at; i < heard.size(); ++i)
                if (heard[i] > heard[at])
                    at = i;
            return at;
        };
        // A wall 34 m to the right, across x.
        const auto wall = [&s, g](bool tagged) {
            CHECK(s.call(s.api, "Clear", {}) == 0 && s.call(g, "LoadIdentity", {}) == 0);
            s.set(g, "Translate3f", {34, 0, 0});
            s.set(g, "Rotate3f", {90, 0, 1, 0});
            if (tagged)
                CHECK(s.call(g, "Tag", {7}) == 0);
            s.square(0, 0, 0, 50);
        };
        CHECK(s.call(g, "BindMaterial", {s.material(0.5f, 1, 0, 0)}) == 0);
        wall(true);
        const std::vector<int16_t> heard = s.click();
        const size_t direct = loudestFrom(heard, 0);
        const size_t echo = loudestFrom(heard, direct / 2 + 100);
        CHECK(near(heard[direct], kLevel, 100));
        // 68.7 m by the wall and 10 m straight, at 340 m/s; half as loud, and from the right.
        const double behind = (maths::hypot(68.0, 10.0) - 10) / 340 * kRate;
        CHECK(near(double(echo) / 2 - double(direct) / 2, behind, 25)); // the click's own length
        CHECK(near(heard[echo], kLevel / 2.0, 100) && echo % 2 == 1 && heard[echo] > 2 * heard[echo - 1]);
        // Its scales, and the longest it may be behind.
        s.set(g, "SetReflectionGainScale", {0.5f});
        s.set(s.api, "SetMaxReflectionDelayTime", {0.1f});
        const std::vector<int16_t> sooner = s.click();
        const size_t clipped = loudestFrom(sooner, direct / 2 + 100);
        CHECK(near(double(clipped) / 2 - double(direct) / 2, 0.1 * kRate, 25) &&
              near(sooner[clipped], kLevel / 4.0, 100));
        // One without a tag isn't reflected by.
        wall(false);
        const std::vector<int16_t> none = s.click();
        CHECK(none[loudestFrom(none, direct / 2 + 100)] == 0);
    }
}

void testFeatures() {
    // A card without them says so, and heeds nothing.
    Scene s(true, false);
    CHECK(s.call(s.api, "IsFeatureAvailable", {Scene::kOcclusions}) == 0);
    CHECK(s.call(s.geometry, "Enable", {Scene::kOcclusions}) == 0x8004003eu);
    CHECK(s.call(s.geometry, "IsEnabled", {Scene::kOcclusions}) == 0);
    CHECK(s.call(s.api, "Clear", {}) == 0);
    s.square(0, 0, -5, 2);
    CHECK(near(s.hear().second, 1, 0.02));

    Scene all;
    CHECK(all.call(all.api, "IsFeatureAvailable", {Scene::kOcclusions}) == 1);
    CHECK(all.call(all.api, "IsFeatureAvailable", {0x100}) == 0); // reverb
    CHECK(all.call(all.api, "Init", {0, Scene::kReflections, 0}) == 0);
    CHECK(all.call(all.api, "IsFeatureAvailable", {Scene::kOcclusions}) == 0);
    CHECK(all.call(all.geometry, "Enable", {Scene::kOcclusions}) == 0x8004003du); // not asked for
    // Placed from the listener, it goes where the listener goes.
    all.set(all.source, "SetMinMaxDistance", {1, 5000, 0});
    all.set(all.listener, "SetPosition3f", {0, 0, 90});
    CHECK(near(all.hear().second, 0.01, 0.005));
    CHECK(all.call(all.source, "SetTransformMode", {1}) == 0 && near(all.hear().second, 0.1, 0.01));
    // Distances none are set for are in metres.
    all.set(all.api, "SetUnitsPerMeter", {10});
    CHECK(all.call(all.api, "NewSource", {0, all.out}) == 0);
    CHECK(all.call(all.cpu.read32(all.out), "GetMinMaxDistance", {all.out + 4, all.out + 8, all.out + 12}) == 0);
    CHECK(number(all.cpu.read32(all.out + 4)) == 10 && number(all.cpu.read32(all.out + 8)) == 50000);
    // A native one is heard by its own left and right.
    CHECK(all.call(all.source, "SetRenderMode", {0x20}) == 0);
    all.cpu.write32(all.out, bits(0.5f));
    all.cpu.write32(all.out + 4, 0);
    CHECK(all.call(all.source, "SetPanValues", {2, all.out}) == 0 && near(all.hear().second, 0.5, 0.02));
}

// A click to the right: on speakers, at both sides at once, the left at a
// fifth; on headphones, the left ear hears it later, by the time round the
// head, and at the left no louder than at the right.
void testHeadphones() {
    for (const bool headphones : {false, true}) {
        Scene s(true, true, headphones);
        s.set(s.source, "SetPosition3f", {10, 0, 0});
        const std::vector<int16_t> heard = s.click();
        int first[2] = {-1, -1};
        int loudest[2] = {0, 0};
        for (size_t i = 0; i < heard.size(); ++i) {
            const int side = int(i % 2);
            const int level = std::abs(int(heard[i]));
            if (first[side] < 0 && level > kLevel / 20)
                first[side] = int(i / 2);
            loudest[side] = std::max(loudest[side], level);
        }
        CHECK(first[0] >= 0 && first[1] >= 0);
        if (headphones) {
            // About 14 samples at 22,050 Hz, less the ramp's start to a twentieth.
            CHECK(first[0] - first[1] >= 10 && first[0] - first[1] <= 16);
            CHECK(loudest[0] <= loudest[1] && loudest[0] > loudest[1] / 4);
        } else {
            // The mixer's pan in 127ths: a fifth to within a step of it.
            CHECK(first[0] == first[1] && std::abs(loudest[0] * 5 - loudest[1]) <= loudest[1] / 20);
        }
    }
}

const test::Suite kSuite("common.unit.a3d", {{"pitch and doppler", [](const std::filesystem::path &) { testPitch(); }},
                                             {"cones", [](const std::filesystem::path &) { testCone(); }},
                                             {"orientation", [](const std::filesystem::path &) { testOrientation(); }},
                                             {"occlusion", [](const std::filesystem::path &) { testOcclusion(); }},
                                             {"lists and matrices", [](const std::filesystem::path &) { testLists(); }},
                                             {"reflections", [](const std::filesystem::path &) { testReflections(); }},
                                             {"features", [](const std::filesystem::path &) { testFeatures(); }},
                                             {"headphones", [](const std::filesystem::path &) { testHeadphones(); }}});

} // namespace
