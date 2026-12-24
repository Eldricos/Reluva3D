// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/sky.h"

#include "common/maths.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr float kDegrees = 3.14159265f / 180;

// Settings whose names aren't known, by their hashes.
constexpr uint32_t kFarFogNear = 0xcc60f1a1;
constexpr uint32_t kFarFogFar = 0x7e28d534;
constexpr uint32_t kFarDetailScale = 0x6021b96f;
constexpr uint32_t kNearFogColor = 0x91e9c28b;

const ConfigItem *findHash(const ConfigItem &in, uint32_t name) {
    const auto it =
        std::find_if(in.items.begin(), in.items.end(), [&](const ConfigItem &item) { return item.name == name; });
    return it == in.items.end() ? nullptr : &*it;
}

void takeColor(const ConfigItem *item, gfx::Vec3 &out) {
    if (item && item->values.size() >= 3)
        for (size_t i = 0; i < 3; ++i)
            out[i] = std::clamp(item->number(i) / 255, 0.0f, 1.0f);
}

void takeNumber(const ConfigItem *item, float &out) {
    if (item && !item->values.empty())
        out = item->number(0);
}

// By the program's parser of SkyInfo (0x51db40). It has no FogColor or
// FogRange, which the files give all the same.
void readInfo(const ConfigItem &info, Sky &out) {
    // One colour for both, unless each has its own (0x61a740).
    takeColor(info.find("AmbientColor"), out.ambientTop);
    out.ambientBottom = out.ambientTop;
    takeColor(info.find("TopDirectionalAmbientColor"), out.ambientTop);
    takeColor(info.find("BottomDirectionalAmbientColor"), out.ambientBottom);
    takeColor(findHash(info, kNearFogColor), out.nearFog);
    // Each a least and a most, between which a setting of the player's
    // chooses: here always the most.
    if (const ConfigItem *range = info.find("NearSceneRange"); range && range->values.size() >= 4) {
        out.nearFade = range->number(1);
        out.nearEnd = range->number(3);
    }
    if (const ConfigItem *range = info.find("FarSceneRange"); range && !range->values.empty())
        out.farEnd = range->values.size() > 1 ? range->number(1) : range->number(0) * 1.5f;
}

// By the program's parser of DomeInfo (0x51cd90).
void readDome(const ConfigItem &dome, Sky &out) {
    if (const ConfigItem *enable = dome.find("TerrainEnable"))
        out.ground = enable->number(0) != 0;
    for (const ConfigItem &item : dome.items) {
        if (item.name != hashName("DomeModel"))
            continue;
        SkyDome one;
        if (const ConfigItem *geometry = item.find("Geometry"))
            one.geometry = geometry->text(0);
        takeNumber(item.find("Offset"), one.offset);
        takeNumber(item.find("MovementScale"), one.movement);
        if (!one.geometry.empty())
            out.domes.push_back(std::move(one));
    }
    const ConfigItem *low = dome.find("LowResTerrain");
    if (!low)
        return;
    if (const ConfigItem *texture = low->find("Texture"))
        out.farTexture = texture->text(0);
    if (const ConfigItem *detail = low->find("DetailTexture"))
        out.farDetail = detail->text(0);
    takeNumber(findHash(*low, kFarDetailScale), out.farDetailScale);
    takeNumber(findHash(*low, kFarFogNear), out.fogNear);
    takeNumber(findHash(*low, kFarFogFar), out.fogFar);
    if (const ConfigItem *color = low->find("FogColor")) {
        takeColor(color, out.fog);
        // An alpha is how thick the fog is at its far end: it's moved out,
        // so it's all fog further on.
        constexpr float kFull = 255;
        if (const float alpha = color->number(3); color->values.size() >= 4 && alpha >= 1 && alpha < kFull)
            out.fogFar = out.fogNear + (out.fogFar - out.fogNear) * kFull / alpha;
    }
}

} // namespace

Sky readSky(const ConfigItem &config) {
    Sky out;
    if (const ConfigItem *info = config.find("SkyInfo"))
        readInfo(*info, out);
    if (const ConfigItem *sun = config.find("SunInfo")) {
        takeColor(sun->find("Color"), out.sun);
        // The way its light goes, (-sin b cos a, -sin a, cos b cos a) for
        // the angles a and b (0x61b4c0), turned round.
        if (const ConfigItem *angle = sun->find("Angle")) {
            const float down = angle->number(0) * kDegrees;
            const float about = angle->number(1) * kDegrees;
            const float along = maths::cos(down);
            out.toSun = {along * maths::sin(about), maths::sin(down), -along * maths::cos(about)};
        }
    }
    if (const ConfigItem *dome = config.find("DomeInfo"))
        readDome(*dome, out);
    return out;
}

} // namespace reluva::zero
