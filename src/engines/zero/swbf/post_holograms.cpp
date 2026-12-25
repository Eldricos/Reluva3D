// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/post_holograms.h"

#include "common/maths.h"
#include "engines/zero/battle/vectors.h"
#include "engines/zero/swbf/battle_map.h"
#include "engines/zero/swbf/spawn_screen.h"

#include <algorithm>
#include <cstdlib>
#include <numbers>

namespace reluva::zero::swbf {

namespace {

constexpr float kFadeOver = 0.25f; // of how far it's visible

void read(float &out, const std::string &value) {
    if (!value.empty())
        out = std::strtof(value.c_str(), nullptr);
}

} // namespace

PostHolograms::PostHolograms(const Catalog &catalog, Assets &assets, const Conquest &conquest,
                             const MissionSetup &setup, size_t file)
    : _assets(assets), _conquest(conquest), _setup(setup), _file(file) {
    for (const CommandPost &post : conquest.posts()) {
        Image image;
        read(image.delay, post.setup().value("HoloTurnOnTime"));
        const CatalogEntry *entry = catalog.find(tag("entc"), post.setup().value("HoloOdf"), file);
        LoadedChunk loaded;
        ObjectClass type;
        if (entry && !catalog.load(*entry, loaded) && !readClass(loaded.chunk(), type)) {
            read(image.height, valueOf(type.properties, "HoloHeight"));
            read(image.size, valueOf(type.properties, "HoloSize"));
            read(image.visible, valueOf(type.properties, "HoloVisibleDistance"));
            read(image.rate, valueOf(type.properties, "HoloRotateRate"));
            read(image.strength, valueOf(type.properties, "HoloImageIntensity"));
            read(image.fadeIn, valueOf(type.properties, "HoloFadeInTime"));
        }
        image.team = post.team();
        image.since = image.delay + image.fadeIn;
        _images.push_back(image);
    }
}

void PostHolograms::update(float seconds) {
    _seconds += seconds;
    for (size_t i = 0; i < _images.size(); ++i) {
        Image &image = _images[i];
        image.since += seconds;
        if (const int team = _conquest.posts()[i].team(); team != image.team) {
            image.team = team;
            image.since = 0;
        }
    }
}

void PostHolograms::draw(const gfx::Vec3 &eye, int team, const Light &light, Pass pass) {
    Light own;
    own.ambientTop = own.ambientBottom = {1, 1, 1};
    own.sun = {};
    own.fog = light.fog;
    own.fogNear = light.fogNear;
    own.fogFar = light.fogFar;
    for (size_t i = 0; i < _images.size(); ++i) {
        const Image &image = _images[i];
        const std::string icon = iconModelOf(_conquest.sideOf(image.team));
        const float shown = std::clamp((image.since - image.delay) / std::max(0.01f, image.fadeIn), 0.0f, 1.0f);
        if (image.team == 0 || _conquest.posts()[i].vehicle() >= 0 || icon.empty() || shown <= 0)
            continue;
        const gfx::Vec3 at = plus(originOf(_conquest.posts()[i].place()), {0, image.height, 0});
        const float left = (1 - length(minus(at, eye)) / image.visible) / kFadeOver;
        const DrawnModel *model = left > 0 ? _assets.model(icon, _file) : nullptr;
        if (!model)
            continue;
        const float angle = _seconds * image.rate * 2 * std::numbers::pi_v<float>;
        const float c = maths::cos(angle) * image.size * shown;
        const float s = maths::sin(angle) * image.size * shown;
        const gfx::Mat4 place = frameOf({c, 0, -s}, {0, image.size * shown, 0}, {s, 0, c}, at);
        const InterfaceColor color = colorOf(_setup, team, image.team);
        _assets.draw(*model, place, model->rest, own, pass,
                     {float(color[0]) / 255, float(color[1]) / 255, float(color[2]) / 255,
                      image.strength * std::min(1.0f, left)});
    }
}

} // namespace reluva::zero::swbf
