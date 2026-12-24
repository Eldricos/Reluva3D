// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/water.h"

#include <algorithm>

namespace reluva::zero {

WaterLook readWaterLook(const ConfigItem &effects) {
    WaterLook look;
    const auto both = [](const ConfigItem &from, const char *name, std::array<float, 2> &to) {
        if (const ConfigItem *item = from.find(name))
            to = {item->number(0), item->number(1)};
    };
    for (const ConfigItem &effect : effects.items) {
        if (effect.text(0) != "Water")
            continue;
        if (const ConfigItem *texture = effect.find("MainTexture"))
            look.texture = texture->text(0);
        both(effect, "Tile", look.tiles);
        both(effect, "Velocity", look.speed);
        // Without a fourth number it's solid (0x635309).
        if (const ConfigItem *color = effect.find("RefractionColor"))
            for (size_t i = 0; i < 4; ++i)
                look.color[i] = i < color->values.size() ? std::clamp(color->number(i) / 255, 0.0f, 1.0f) : 1;
        if (const ConfigItem *masks = effect.find("SpecularMaskTextures")) {
            constexpr float kMostGlints = 100;
            look.glints = masks->text(0);
            look.glintCount = int(std::clamp(masks->number(1), 0.0f, kMostGlints));
            look.glintsPerSecond = masks->number(2);
        }
        both(effect, "SpecularMaskTile", look.glintTiles);
        both(effect, "SpecularMaskScrollSpeed", look.glintSpeed);
    }
    return look;
}

} // namespace reluva::zero
