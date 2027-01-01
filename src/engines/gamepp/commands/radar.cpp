// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/radar.h"

#include "engines/gamepp/commands/values.h"

#include <bit>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kRegister = 0x3b1;

Radar::Rect rectOf(const uint32_t *words) {
    return {int32_t(words[0]), int32_t(words[1]), int32_t(words[2]), int32_t(words[3])};
}

} // namespace

RadarCommands::RadarCommands(ScriptMachine &machine, Scene &scene, Landscapes &landscapes, UnitRegister &units)
    : _machine(machine), _scene(scene), _landscapes(landscapes), _radar(units) {
    addSettings();
    addPlaces();
}

void RadarCommands::addSettings() {
    _machine.setCommand(kRegister, 0xc, [this](ScriptCall &c) {
        Radar::Settings s;
        s.chosen = colourOf(c.bits(0));
        s.frame = rectOf(c.at(kPart));
        s.whole = rectOf(c.at(2 * kPart));
        s.units = {c.number(3 * kPart), c.number(4 * kPart)};
        s.dotSize = c.number(7 * kPart);
        s.stage = c.integer(8 * kPart);
        _radar.start(s);
    });
    _machine.setCommand(kRegister, 0x96, [this](ScriptCall &c) {
        const ScriptResource *heights = resource(c.bits(0));
        _heights = heights ? heights->path() : std::string();
    });
    _machine.setCommand(kRegister, 0xaa, [this](ScriptCall &c) {
        const ScriptResource *picture = resource(c.bits(0));
        _radar.setPicture(picture ? picture->file : std::string());
    });
    _machine.setCommand(kRegister, 0xaf, [this](ScriptCall &c) { _radar.setRect(rectOf(c.at(0))); });
    _machine.setCommand(kRegister, 0xb4, [this](ScriptCall &c) { _radar.show(c.bits(0) != 0); });
    _machine.setCommand(kRegister, 0xbe, [this](ScriptCall &c) { _radar.showUnknown(c.bits(0) != 0); });
    _machine.setCommand(kRegister, 0xc8, [this](ScriptCall &c) { _radar.showCamera(c.bits(0) != 0); });
    _machine.setCommand(kRegister, 0xd2, [this](ScriptCall &c) {
        const ScriptResource *picture = resource(c.bits(kPart));
        _radar.setCamera(c.integer(0), picture ? picture->file : std::string());
    });
}

void RadarCommands::addPlaces() {
    _machine.setCommand(kRegister, 0x12, [this](ScriptCall &c) {
        uint32_t *flashes = c.at(5 * kPart);
        _radar.add({.place = vectorOf(c.at(0)),
                    .colour = colourOf(c.bits(kPart)),
                    .size = c.number(6 * kPart),
                    .shown = c.bits(3 * kPart) != 0 && c.bits(2 * kPart) == 0,
                    .chosen = c.bits(4 * kPart) != 0,
                    .flashes = *flashes != 0});
        *flashes = 0;
    });
    _machine.setCommand(kRegister, 0x1e, [this](ScriptCall &c) {
        _radar.process({.centre = vectorOf(c.at(0)), .depth = c.number(2 * kPart), .shown = c.bits(3 * kPart) != 0});
    });
    _machine.setCommand(kRegister, 0x1f, [this](ScriptCall &c) {
        _radar.process({.centre = vectorOf(c.at(0)),
                        .depth = c.number(2 * kPart),
                        .scale = c.number(3 * kPart),
                        .shown = c.bits(4 * kPart) != 0});
    });
    _machine.setCommand(kRegister, 0x23, [this](ScriptCall &c) {
        const auto point = _radar.pointOf(vectorOf(c.at(0)), vectorOf(c.at(2 * kPart)), c.number(3 * kPart));
        uint32_t *out = c.at(kPart);
        out[0] = uint32_t(point[0]);
        out[1] = uint32_t(point[1]);
    });
    _machine.setCommand(kRegister, 0x24, [this](ScriptCall &c) {
        const uint32_t *point = c.at(kPart);
        const Radar::Place to =
            _radar.placeOf({int32_t(point[0]), int32_t(point[1])}, vectorOf(c.at(2 * kPart)), c.number(3 * kPart));
        // Its height stays as it was.
        uint32_t *out = c.at(0);
        out[0] = std::bit_cast<uint32_t>(to[0]);
        out[2] = std::bit_cast<uint32_t>(to[2]);
    });
    _machine.setCommand(kRegister, 0x25, [this](ScriptCall &c) {
        const std::array<float, 4> part = _radar.look(vectorOf(c.at(0)), c.number(5 * kPart));
        for (size_t i = 0; i < part.size(); ++i)
            *c.at((i + 1) * kPart) = std::bit_cast<uint32_t>(part[i]);
    });
}

} // namespace reluva::gamepp
