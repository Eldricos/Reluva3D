// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/particles.h"

#include "engines/gamepp/commands/values.h"
#include "engines/gamepp/formats/script_libraries.h"

#include <utility>

namespace reluva::gamepp {

namespace {

Emitter::Spread<Model::Vec3> vectorsOf(ScriptCall &c, size_t at) {
    return {vectorOf(c.at(at)), vectorOf(c.at(at + kPart))};
}
Emitter::Spread<float> numbersOf(ScriptCall &c, size_t at) {
    return {c.number(at), c.number(at + kPart)};
}
Emitter::Spread<int32_t> anglesOf(ScriptCall &c, size_t at) {
    return {c.integer(at), c.integer(at + kPart)};
}

} // namespace

ParticleCommands::ParticleCommands(ScriptMachine &machine, Scene &scene)
    : _machine(machine), _scene(scene), _held(machine) {
    addEmitters();
    addStages();
    addWeather();
}

Emitter &ParticleCommands::emitter(uint32_t *variable) {
    const auto found = _emitters.find(*variable);
    if (found != _emitters.end())
        return found->second;
    *variable = _next++;
    return _emitters[*variable];
}

Weather &ParticleCommands::weather(uint32_t *variable) {
    if (!_weathers.contains(*variable))
        *variable = _next++;
    return _weathers[*variable];
}

void ParticleCommands::addEmitters() {
    const auto set = [this](uint32_t which, auto does) {
        _machine.setOperator(kEmitter, which, [this, does](ScriptCall &c) -> const uint32_t * {
            does(c, emitter(c.at(0)));
            return c.at(0);
        });
    };
    // The rate is for a second (0x580d73).
    set(0x10a, [](ScriptCall &c, Emitter &e) { e.start(c.number(kGiven) / float(ScriptMachine::kFramesASecond)); });
    set(0x114, [this](ScriptCall &, Emitter &e) { e.update(_chance); });
    set(0x11e, [](ScriptCall &, Emitter &) {}); // the program's does nothing (0x58c5e0)
    // To be ready for a saved game, and back: here a saved game has them as they are.
    for (const uint32_t which : {0x10fu, 0x110u})
        set(which, [](ScriptCall &, Emitter &) {});
    const auto command = [this](uint32_t which, auto does) {
        _machine.setCommand(kEmitter, which, [this, does](ScriptCall &c) { does(c, emitter(c.at(0))); });
    };
    command(0xa, [this](ScriptCall &c, Emitter &e) {
        constexpr float kWhole = 1000; // of a picture's width or height
        const ScriptResource *picture = _machine.templates().drawnBy(c.bits(kPart));
        const uint32_t *part = c.at(2 * kPart);
        std::array<float, 4> of{};
        for (size_t i = 0; i < of.size(); ++i)
            of[i] = float(int32_t(part[i])) / kWhole;
        if (picture)
            e.addPicture(picture->file, of);
    });
    command(0x14, [](ScriptCall &c, Emitter &e) { e.setStage(c.integer(kPart)); });
    command(0x19, [](ScriptCall &c, Emitter &e) { e.show(c.bits(kPart) != 0); });
    for (const auto &[which, smooth] : {std::pair(0x64u, true), std::pair(0x69u, false)})
        command(which, [this, smooth = smooth](ScriptCall &c, Emitter &e) {
            e.emit(_chance, c.integer(kPart), vectorOf(c.at(2 * kPart)), smooth);
        });
    command(0x6e, [this](ScriptCall &c, Emitter &e) {
        e.emitAlong(_chance, c.integer(kPart), vectorOf(c.at(2 * kPart)), vectorOf(c.at(3 * kPart)));
    });
}

void ParticleCommands::addStages() {
    _machine.setCommand(kEmitter, 0x32, [this](ScriptCall &c) {
        if (Emitter::Stage *s = emitter(c.at(0)).newStage(c.integer(kPart))) {
            s->next = c.integer(2 * kPart);
            s->life = c.integer(3 * kPart);
            s->lives = c.integer(4 * kPart);
            s->becomes = c.integer(5 * kPart);
        }
    });
    const auto stage = [this](uint32_t which, auto does) {
        _machine.setCommand(kEmitter, which, [this, does](ScriptCall &c) {
            if (Emitter::Stage *s = emitter(c.at(0)).stage(c.integer(kPart)))
                does(c, *s);
        });
    };
    stage(0x3c, [](ScriptCall &c, Emitter::Stage &s) {
        s.velocity = vectorsOf(c, 2 * kPart);
        s.acceleration = vectorsOf(c, 4 * kPart);
        s.moreAcceleration = vectorOf(c.at(6 * kPart));
        s.keepsVelocity = c.bits(7 * kPart) != 0;
    });
    stage(0x41, [](ScriptCall &c, Emitter::Stage &s) { s.fastest = vectorOf(c.at(2 * kPart)); });
    stage(0x46, [](ScriptCall &c, Emitter::Stage &s) {
        s.size = numbersOf(c, 2 * kPart);
        s.growth = numbersOf(c, 4 * kPart);
        s.keepsSize = c.bits(6 * kPart) != 0;
        s.keepsGrowth = c.bits(7 * kPart) != 0;
    });
    stage(0x4b, [](ScriptCall &c, Emitter::Stage &s) { s.moreGrowth = c.number(2 * kPart); });
    stage(0x4c, [](ScriptCall &c, Emitter::Stage &s) { s.fastestGrowth = c.number(2 * kPart); });
    stage(0x50, [](ScriptCall &c, Emitter::Stage &s) {
        s.angle = anglesOf(c, 2 * kPart);
        s.spin = anglesOf(c, 4 * kPart);
        s.keepsAngle = c.bits(6 * kPart) != 0;
        s.keepsSpin = c.bits(7 * kPart) != 0;
    });
    stage(0x55, [](ScriptCall &c, Emitter::Stage &s) {
        s.trail = c.integer(2 * kPart);
        s.trails = c.integer(3 * kPart);
    });
    stage(0x5a, [](ScriptCall &c, Emitter::Stage &s) {
        s.colours = {c.bits(2 * kPart), c.bits(3 * kPart)};
        s.pictures = {c.integer(4 * kPart), c.integer(5 * kPart)};
    });
}

void ParticleCommands::addWeather() {
    const auto set = [this](uint32_t which, auto does) {
        _machine.setOperator(kWeather, which, [this, does](ScriptCall &c) -> const uint32_t * {
            does(weather(c.at(0)));
            return c.at(0);
        });
    };
    set(0x10a, [](Weather &w) { w = {}; });
    set(0x110, [](Weather &) {}); // makes again what shows it, after a saved game is read
    set(0x114, [](Weather &w) { w.update(); });
    const auto command = [this](uint32_t which, auto does) {
        _machine.setCommand(kWeather, which, [this, does](ScriptCall &c) { does(c, weather(c.at(0))); });
    };
    command(0xa, [this](ScriptCall &c, Weather &w) {
        if (const ScriptResource *picture = _machine.templates().drawnBy(c.bits(kPart)))
            w.setPicture(picture->file);
    });
    command(0x14, [](ScriptCall &c, Weather &w) { w.setStage(c.integer(kPart)); });
    command(0x19, [](ScriptCall &c, Weather &w) { w.show(c.bits(kPart) != 0); });
    // Its other value, and Activate's, are kept and not used.
    command(0x1e, [](ScriptCall &c, Weather &w) { w.start(c.number(kPart)); });
    command(0x28, [this](ScriptCall &c, Weather &w) { w.setCount(_machine.ownGenerator(), c.integer(kPart)); });
    command(0x32, [](ScriptCall &c, Weather &w) { w.setVelocity(vectorOf(c.at(kPart)), c.integer(2 * kPart)); });
    command(0x3c, [](ScriptCall &c, Weather &w) { w.setSize(c.number(kPart)); });
    command(0x46, [](ScriptCall &c, Weather &w) { w.setColour(colourOf(c.bits(kPart))); });
    command(0x50, [](ScriptCall &, Weather &) {});
}

void ParticleCommands::clearUnused() {
    const auto clear = [this](uint32_t type, auto &all) {
        if (all.empty())
            return;
        std::set<uint32_t> kept;
        _held.collect(type, kept);
        std::erase_if(all, [&kept](const auto &e) { return !kept.contains(e.first); });
    };
    clear(kEmitter, _emitters);
    clear(kWeather, _weathers);
}

void ParticleCommands::draw() {
    for (const auto &[number, e] : _emitters)
        e.draw(_scene, _machine.part());
    for (const auto &[number, w] : _weathers)
        w.draw(_scene, _machine.part());
}

size_t ParticleCommands::count() const {
    size_t n = 0;
    for (const auto &[number, e] : _emitters)
        n += e.count();
    return n;
}

} // namespace reluva::gamepp
