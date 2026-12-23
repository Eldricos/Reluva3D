// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Aureal A3D's sources in the world, as the listener hears them: pitch and
// Doppler shift, cones, and orientations given as angles or as vectors.
//
//   reluva-tests common.unit.a3d

#include "audio/mixer.h"
#include "emulation/x86/a3d.h"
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
    x86::A3d a3d{process};
    audio::Mixer mixer{kRate};
    uint32_t clock = 0;
    uint32_t out = memory(24);
    uint32_t api = 0;
    uint32_t listener = 0;
    uint32_t source = 0;

    Scene() {
        a3d.mixer = &mixer;
        process.milliseconds = [this] { return clock; };
        uint32_t r = 1;
        CHECK(!cpu.call(process.provided("ole32.dll", "CoCreateInstance"),
                        {guid("{92fa2c24-253c-11d2-90fb-006008a1f441}"), 0, 1,
                         guid("{9ae07221-8ac4-11d3-b6aa-00600879f3ee}"), out},
                        r) &&
              r == 0);
        api = cpu.read32(out);
        CHECK(call(api, "QueryInterface", {guid("{c398e563-d90b-11d1-90fb-006008a1f441}"), out}) == 0);
        listener = cpu.read32(out);
        CHECK(call(api, "NewSource", {0, out}) == 0);
        source = cpu.read32(out);
        const uint32_t format = memory(18);
        cpu.write32(format, 1u << 16 | 1);
        cpu.write32(format + 4, kRate);
        cpu.write32(format + 8, 2 * kRate);
        cpu.write32(format + 12, 16u << 16 | 2);
        CHECK(call(source, "SetWaveFormat", {format}) == 0);
        const uint32_t bytes = 2 * kRate * kSeconds;
        CHECK(call(source, "AllocateWaveData", {bytes}) == 0);
        CHECK(call(source, "Lock", {0, bytes, out, out + 4, out + 8, out + 12, 0}) == 0);
        for (uint32_t i = 0; i < bytes / 2; ++i)
            cpu.write16(cpu.read32(out) + 2 * i, uint16_t(i % kPeriod < kPeriod / 2 ? kLevel : -kLevel));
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
                loudest = std::max({loudest, std::abs(int(heard[f])), std::abs(int(heard[f + 1]))});
            }
        }
        CHECK(call(source, "Stop", {}) == 0);
        return {double(crossings) / (kRate / 2 / (kPeriod / 2)), double(loudest) / kLevel};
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
    const float turn = std::sin(float(M_PI) / 3);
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

const test::Suite kSuite("common.unit.a3d",
                         {{"pitch and doppler", [](const std::filesystem::path &) { testPitch(); }},
                          {"cones", [](const std::filesystem::path &) { testCone(); }},
                          {"orientation", [](const std::filesystem::path &) { testOrientation(); }}});

} // namespace
