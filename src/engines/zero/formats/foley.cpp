// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/foley.h"

namespace reluva::zero {

namespace {

constexpr std::array<const char *, kFoleyMoves> kMoves{"FootstepLeftWalk",
                                                       "FootstepRightWalk",
                                                       "FootstepLeftRun",
                                                       "FootstepRightRun",
                                                       "FootstepLeftStop",
                                                       "FootstepRightStop",
                                                       "Jump",
                                                       "Land",
                                                       "Roll",
                                                       "Prone",
                                                       "Squat",
                                                       "Stand",
                                                       "BodyFall"};

uint32_t valueOf(const ConfigItem &item, std::string_view name) {
    const ConfigItem *found = item.find(name);
    return found && !found->values.empty() ? found->values[0] : 0;
}

} // namespace

void Foley::learn(const ConfigItem &settings) {
    for (const ConfigItem &item : settings.items) {
        const uint32_t name = valueOf(item, "Name");
        if (item.name == hashName("FoleyFXSoldier")) {
            Body body;
            body.type = valueOf(item, "Class");
            for (size_t i = 0; i < kFoleyMoves; ++i)
                body.sounds[i] = valueOf(item, kMoves[i]);
            _bodies[name] = body;
        } else if (item.name == hashName("FoleyFXGroup")) {
            for (const ConfigItem &body : item.items)
                if (body.name == hashName("FoleyFX") && !body.values.empty())
                    _groups[name].push_back(body.values[0]);
        }
    }
}

uint32_t Foley::sound(const std::string &ground, const std::string &body, FoleyMove move) const {
    auto group = _groups.find(hashName(ground));
    if (group == _groups.end())
        group = _groups.find(hashName(kTerrain));
    if (group == _groups.end())
        return 0;
    // One without a class is for those with none of their own (0x5744c0).
    const Body *found = nullptr;
    for (const uint32_t name : group->second) {
        const auto it = _bodies.find(name);
        if (it == _bodies.end())
            continue;
        if (it->second.type == hashName(body))
            return it->second.sounds[size_t(move)];
        if (it->second.type == 0)
            found = &it->second;
    }
    return found ? found->sounds[size_t(move)] : 0;
}

std::set<uint32_t> Foley::sounds() const {
    std::set<uint32_t> out;
    for (const auto &[name, body] : _bodies)
        for (const uint32_t sound : body.sounds)
            if (sound != 0)
                out.insert(sound);
    return out;
}

} // namespace reluva::zero
