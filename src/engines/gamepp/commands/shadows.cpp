// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/shadows.h"

#include "engines/gamepp/commands/values.h"

namespace reluva::gamepp {

namespace {

constexpr uint32_t kRegister = 0x3b1;

}

ShadowCommands::ShadowCommands(ScriptMachine &machine, Scene &scene, Landscapes &landscapes)
    : _scene(scene), _landscapes(landscapes) {
    const auto resource = [&machine](uint32_t number) { return machine.templates().resource(number); };
    machine.setCommand(kRegister, 0x96, [this, resource](ScriptCall &c) {
        const ScriptResource *heights = resource(c.bits(0));
        _heights = heights ? heights->path() : std::string();
        _shadows.start(c.integer(3 * kPart));
    });
    machine.setCommand(kRegister, 0xa0, [this, resource](ScriptCall &c) {
        const ScriptResource *picture = resource(c.bits(kPart));
        _shadows.setPicture(c.bits(0), picture ? picture->file : std::string());
    });
    machine.setCommand(kRegister, 0xa5, [this](ScriptCall &c) {
        const Model::Vec3 least = vectorOf(c.at(5 * kPart));
        const Model::Vec3 most = vectorOf(c.at(6 * kPart));
        _shadows.add({.picture = c.bits(0),
                      .place = vectorOf(c.at(kPart)),
                      .colour = colourOf(c.bits(2 * kPart)),
                      .yaw = c.integer(3 * kPart),
                      .shown = c.bits(4 * kPart) != 0,
                      .least = {least[0], least[2]},
                      .most = {most[0], most[2]}});
    });
}

} // namespace reluva::gamepp
