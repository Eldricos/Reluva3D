// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Rogue Squadron 3D's force feedback: the file its effects are in, and the
// library that makes them, called as the program does.
//
//   reluva-tests factor5.unit.forces

#include "common/bytes.h"
#include "emulation/x86/com.h"
#include "engines/factor5/formats/force_effects.h"
#include "engines/factor5/host/game_process.h"

#include "tests/engines/factor5/fixtures.h"
#include "tests/support/test.h"

#include <cmath>
#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::factor5;

namespace {

namespace stdfs = std::filesystem;
using Settings = std::vector<std::pair<std::string, std::string>>;

void put(std::vector<uint8_t> &out, const std::string &s) {
    out.insert(out.end(), s.begin(), s.end());
    out.push_back(0);
}
void put(std::vector<uint8_t> &out, const Settings &settings) {
    for (const auto &[name, value] : settings) {
        put(out, name);
        put(out, value);
    }
}
// `part` with its size, itself included, before it.
void putSized(std::vector<uint8_t> &out, const std::vector<uint8_t> &part) {
    out.resize(out.size() + 4);
    writeLE32(&out[out.size() - 4], uint32_t(part.size() + 4));
    out.insert(out.end(), part.begin(), part.end());
}
std::vector<uint8_t> effect(const std::string &name, const std::string &type, const Settings &links,
                            const Settings &settings) {
    std::vector<uint8_t> out;
    put(out, name);
    put(out, type);
    put(out, std::string());
    std::vector<uint8_t> linked;
    put(linked, links);
    putSized(out, linked);
    put(out, settings);
    return out;
}

// Effects of the tests' own, of every kind the game's file has.
std::vector<uint8_t> project() {
    const std::vector<std::vector<uint8_t>> effects = {
        effect("Shake", "Periodic", {{"ID", "{A}"}},
               {{"Waveform", "1"},
                {"Magnitude", "4000"},
                {"Period", "50000"},
                {"Duration", "900000"},
                {"AttackDuration", "0"},
                {"FadeDuration", "0"}}),
        effect("Shove", "Vector Force", {{"ID", "{B}"}},
               {{"Magnitude", "3000"}, {"Direction", "9000"}, {"InfiniteDuration", "1"}, {"AttackDuration", "0"}}),
        effect("Both", "Compound", {{"ContainedObjects", "{B};{A}"}, {"ID", "{C}"}}, {}),
        effect("Rise", "Ramp", {{"ID", "{D}"}},
               {{"Magnitude", "9000"}, {"MagnitudeChange", "4000"}, {"Duration", "800000"}, {"AttackLevel", "2000"}}),
        effect("Hold", "Spring", {{"ID", "{E}"}}, {{"Axes", "2"}, {"PosCoefficient", "7000"}, {"DeadBand2", "50"}}),
        effect("Lost", "Compound", {{"ContainedObjects", "{A};{Z}"}, {"ID", "{F}"}}, {}),
        effect("Odd", "Noise", {{"ID", "{G}"}}, {}),
        effect("Nested", "Compound", {{"ContainedObjects", "{C}"}, {"ID", "{H}"}}, {}),
    };
    std::vector<uint8_t> out = {'i', 'f', 'p', 'r', uint8_t(effects.size()), 0, 0, 0};
    for (const auto &e : effects)
        putSized(out, e);
    return out;
}

void testFile(const stdfs::path &) {
    const std::vector<uint8_t> data = project();
    ForceProject read;
    CHECK(!parseForceProject(data, read) && read.effects.size() == 8);
    CHECK(read.effects[0].name == "Shake" && read.effects[0].type == "Periodic");
    CHECK(read.effects[0].number("Period") == 50000 && read.effects[0].number("Phase", 7) == 7);
    CHECK(read.effects[0].number("ID", 7) == 0); // not a number
    const auto names = [&](const char *name) {
        std::string all;
        for (const ForceDesign *part : read.parts(name))
            all += part->name + " ";
        return all;
    };
    CHECK(names("Shake") == "Shake " && names("Both") == "Shove Shake ");
    CHECK(names("Lost").empty() && names("Nested").empty() && names("None").empty());

    for (size_t size = 0; size < data.size(); ++size)
        CHECK(parseForceProject(std::span(data).first(size), read));
    std::vector<uint8_t> wrong = data;
    writeLE32(&wrong[8], 0xffffffffu); // the first effect's size
    CHECK(parseForceProject(wrong, read));
    wrong = data;
    wrong.push_back(0);
    CHECK(parseForceProject(wrong, read));
}

/** The program's side: its calls to the library, DirectInput and COM. */
struct Program {
    GameProcess game;
    x86::Cpu &cpu = game.cpu();
    uint32_t out = memory(64);
    uint32_t device = 0; // an IDirectInputDevice2, acquired

    explicit Program(const stdfs::path &tmp, bool forces) : game(tmp / "install", {}, tmp / "save", {}, forces) {
        call("DINPUT.dll", "DirectInputCreateA", {0, 0x500, out, 0});
        const uint32_t input = cpu.read32(out);
        method(input, 3, {guid("{52e1a000-c9f3-11cf-bfc7-444553540000}"), out, 0});
        const uint32_t first = cpu.read32(out);
        method(first, 0, {guid("{5944e682-c92e-11cf-bfc7-444553540000}"), out});
        device = cpu.read32(out);
        const uint32_t objects = memory(32);
        const uint32_t format = memory(24);
        x86::ComHost::writeGuid(cpu, out, "{a36d02e0-c9f3-11cf-bfc7-444553540000}");
        x86::ComHost::writeGuid(cpu, out + 16, "{a36d02e1-c9f3-11cf-bfc7-444553540000}");
        words(objects, {out, 0, 0x00ffff03, 0, out + 16, 4, 0x00ffff03, 0});
        words(format, {24, 16, 1, 8, 2, objects});
        CHECK(method(device, 11, {format}) == 0 && method(device, 13, {0, 9}) == 0 && method(device, 7, {}) == 0);
    }
    uint32_t memory(uint32_t size) { return game.process().memory().alloc(size); }
    void words(uint32_t at, const std::vector<uint32_t> &values) {
        for (const uint32_t v : values) {
            cpu.write32(at, v);
            at += 4;
        }
    }
    uint32_t guid(const char *id) {
        const uint32_t at = memory(16);
        x86::ComHost::writeGuid(cpu, at, id);
        return at;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = memory(uint32_t(s.size() + 1));
        cpu.writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t result = 0;
        CHECK(!cpu.call(game.process().provided(dll, name), args, result));
        return result;
    }
    uint32_t method(uint32_t object, uint32_t index, std::vector<uint32_t> args) {
        args.insert(args.begin(), object);
        uint32_t result = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(object) + 4 * index), args, result));
        return result;
    }
    uint32_t load() { return call("IFORCE2.dll", "_IFLoadProjectFile@8", {text("bundle.003"), device}); }
    // The effects of that name, and in `out` how many.
    uint32_t create(uint32_t loaded, const char *name) {
        return call("IFORCE2.dll", "_IFCreateEffects@12", {loaded, text(name), out});
    }
    GamepadForce start(uint32_t list) {
        for (; const uint32_t made = cpu.read32(list); list += 4)
            CHECK(method(made, 7, {1, 0}) == 0);
        return game.force(false);
    }
};

void testLibrary(const stdfs::path &tmp) {
    testing::writeFiles(tmp / "install", {{"BUNDLE.003", project()}});
    Program p(tmp, true);
    const uint32_t loaded = p.load();
    CHECK(loaded != 0);
    CHECK(p.create(loaded, "Lost") == 0 && p.create(loaded, "Odd") == 0 && p.create(loaded, "None") == 0);
    CHECK(p.create(loaded + 4, "Shake") == 0 && p.cpu.read32(p.out) == 0);

    const uint32_t both = p.create(loaded, "Both");
    CHECK(both != 0 && p.cpu.read32(p.out) == 2);
    const GamepadForce force = p.start(both);
    CHECK(std::fabs(force.vibration - 0.4f) < 1e-3f && force.vibrationPeriodMs == 50 && force.vibrationSquare);
    CHECK(std::fabs(std::fabs(force.constant) - 0.3f) < 1e-3f);
    CHECK(p.game.force(true).vibration < 1e-3f); // along Y, which a wheel hasn't
    CHECK(p.call("IFORCE2.dll", "_IFReleaseEffects@8", {loaded, both}) == 1 && p.game.force(false).vibration == 0);
    CHECK(p.call("IFORCE2.dll", "_IFReleaseEffects@8", {loaded, both}) == 0); // it's gone

    // A ramp's envelope, and its start and end: at its magnitude half way.
    const uint32_t rise = p.create(loaded, "Rise");
    CHECK(rise != 0);
    if (!rise)
        return;
    const uint32_t got = p.memory(52);
    const uint32_t room = p.memory(64);
    p.cpu.write32(room, 20);
    p.words(got, {52, 0x22, 0, 0, 0, 0, 0, 2, room + 20, room + 28, room, 48, room + 36});
    CHECK(p.method(p.cpu.read32(rise), 5, {got, 0x1ff}) == 0);
    CHECK(p.cpu.read32(got + 8) == 800000 && p.cpu.read32(got + 20) == 0xffffffffu);
    CHECK(p.cpu.read32(room + 4) == 2000 && p.cpu.read32(room + 8) == 100000 && p.cpu.read32(room + 12) == 0);
    CHECK(p.cpu.read32(room + 36) == 7000 && p.cpu.read32(room + 40) == 10000); // held to the most there is

    const uint32_t hold = p.create(loaded, "Hold");
    CHECK(hold != 0 && std::fabs(p.start(hold).spring - 0.85f) < 1e-3f);
    CHECK(p.call("IFORCE2.dll", "_IFReleaseProject@4", {loaded}) == 1 && p.game.force(false).spring == 0);
    CHECK(p.call("IFORCE2.dll", "_IFReleaseProject@4", {loaded}) == 0 && p.create(loaded, "Shake") == 0);
}

// With force feedback off in the launcher, or with no file or a damaged
// one, there are no effects.
void testNoForces(const stdfs::path &tmp) {
    testing::writeFiles(tmp / "install", {{"BUNDLE.003", project()}});
    {
        Program p(tmp, false);
        CHECK(p.create(p.load(), "Shake") == 0);
        CHECK(p.game.force(false) == GamepadForce{});
    }
    std::vector<uint8_t> damaged = project();
    damaged.pop_back();
    testing::writeFiles(tmp / "install", {{"BUNDLE.003", damaged}});
    Program p(tmp, true);
    CHECK(p.load() == 0);
    stdfs::remove(tmp / "install" / "BUNDLE.003");
    CHECK(p.load() == 0);
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.forces", {
                                                                   {"file", testFile},
                                                                   {"library", testLibrary},
                                                                   {"no forces", testNoForces},
                                                               });
