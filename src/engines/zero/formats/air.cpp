// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/air.h"

#include <algorithm>
#include <numbers>
#include <sstream>

namespace reluva::zero {

namespace {

constexpr float kDegree = std::numbers::pi_v<float> / 180;

void take(const ConfigItem &from, const char *name, float &to) {
    if (const ConfigItem *item = from.find(name))
        to = item->number(0);
}

void take(const ConfigItem &from, const char *name, int &to) {
    if (const ConfigItem *item = from.find(name))
        to = int(std::clamp(item->number(0), 0.0f, 10000.0f));
}

void take(const ConfigItem &from, const char *name, std::string &to) {
    if (const ConfigItem *item = from.find(name))
        to = item->text(0);
}

// With one number only, both are that.
void take(const ConfigItem &from, const char *name, std::array<float, 2> &to) {
    if (const ConfigItem *item = from.find(name))
        to = {item->number(0), item->number(item->values.size() > 1 ? 1 : 0)};
}

void takeColor(const ConfigItem &from, gfx::Vec3 &to) {
    if (const ConfigItem *item = from.find("Color"))
        for (size_t i = 0; i < 3; ++i)
            to[i] = item->number(i) / 255;
}

RainLook readRain(const ConfigItem &from) {
    RainLook out;
    if (const ConfigItem *type = from.find("Type"))
        out.streaks = type->text(0) == "Streaks";
    take(from, "Texture", out.texture);
    take(from, "Range", out.range);
    take(from, "ParticleSize", out.size);
    take(from, "Velocity", out.speed);
    take(from, "VelocityRange", out.speedRange);
    float range = 0;
    take(from, "ParticleDensity", out.count);
    take(from, "ParticleDensityRange", range);
    out.count += int(std::clamp(range, 0.0f, 1000.0f));
    std::array<float, 2> alpha{out.alphaMin, out.alphaMax};
    take(from, "AlphaMinMax", alpha);
    out.alphaMin = alpha[0];
    out.alphaMax = alpha[1];
    if (const ConfigItem *length = from.find("StreakLength"))
        out.streak = length->number(0) / 30; // (0x57fa54)
    take(from, "Rotation", out.turning);
    take(from, "RotationRange", out.turningRange);
    takeColor(from, out.color);
    take(from, "GroundEffect", out.splash);
    take(from, "GroundEffectsPerSec", out.splashes);
    take(from, "GroundEffectSpread", out.splashSpread);
    return out;
}

FogClouds readClouds(const ConfigItem &from) {
    FogClouds out;
    take(from, "Texture", out.texture);
    std::array<float, 2> range{out.near, out.far};
    take(from, "Range", range);
    out.near = range[0];
    out.far = range[1];
    if (const ConfigItem *color = from.find("Color"))
        for (size_t i = 0; i < 4; ++i)
            out.color[i] = i < color->values.size() ? color->number(i) / 255 : 1;
    take(from, "Velocity", out.speed);
    take(from, "Rotation", out.turning);
    take(from, "Height", out.height);
    take(from, "ParticleSize", out.size);
    take(from, "ParticleDensity", out.count);
    return out;
}

GodrayLook readRays(const ConfigItem &from) {
    constexpr int kMostBeams = 8; // (0x5788f5)
    GodrayLook out;
    take(from, "Texture", out.texture);
    take(from, "MaxGodraysOnScreen", out.most);
    // One map says MaxViewDistance twice, less the second time, and never
    // where they begin to fade; the program keeps the last.
    if (const ConfigItem *first = from.find("MaxViewDistance"))
        for (const ConfigItem &item : from.items)
            if (item.name == first->name)
                out.far = item.number(0);
    take(from, "FadeViewDistance", out.fade);
    take(from, "MaxLength", out.longest);
    take(from, "OffsetAngle", out.angle);
    out.angle *= kDegree;
    take(from, "MinRaysPerGodray", out.beamsMin);
    take(from, "MaxRaysPerGodray", out.beamsMax);
    out.beamsMax = std::clamp(out.beamsMax, 1, kMostBeams);
    out.beamsMin = std::clamp(out.beamsMin, 1, out.beamsMax);
    take(from, "RadiusForMaxRays", out.widest);
    if (const ConfigItem *scale = from.find("TextureScale"))
        out.textureLong = scale->number(1);
    return out;
}

StormLook readStorm(const ConfigItem &from) {
    StormLook out;
    takeColor(from, out.color);
    take(from, "SunlightFadeFactor", out.sunLeft);
    take(from, "SkyDomeDarkenFactor", out.skyLight);
    take(from, "BrightnessMin", out.brightnessMin);
    take(from, "FadeTime", out.fadeTime);
    take(from, "TimeBetweenFlashesMinMax", out.pause);
    take(from, "TimeBetweenSubFlashesMinMax", out.flicker);
    take(from, "NumSubFlashesMinMax", out.flashes);
    if (from.find("HorizonAngleMinMax")) {
        take(from, "HorizonAngleMinMax", out.angle);
        for (float &angle : out.angle)
            angle *= kDegree;
    }
    take(from, "SoundCrack", out.crack);
    take(from, "SoundSubCrack", out.next);
    return out;
}

// The settings of something placed: its own, else its class's.
class Placed {
public:
    Placed(const WorldObject &object, const ObjectClass &type) : _all(type.properties) {
        _all.insert(_all.end(), object.properties.begin(), object.properties.end());
    }

    void take(const char *name, float &to) const {
        float number = 0;
        if (std::istringstream in(valueOf(_all, name)); in >> number)
            to = number;
    }
    void take(const char *name, int &to) const {
        float number = float(to);
        take(name, number);
        to = int(std::clamp(number, 0.0f, 1000.0f));
    }
    void take(const char *name, std::string &to) const {
        if (const std::string found = valueOf(_all, name); !found.empty())
            to = found;
    }
    void take(const char *name, gfx::Vec3 &to) const {
        std::istringstream in(valueOf(_all, name));
        float number = 0;
        for (float &part : to)
            if (in >> number)
                part = number;
    }
    void take(const char *low, const char *high, std::array<float, 2> &to) const {
        take(low, to[0]);
        take(high, to[1]);
    }

private:
    Properties _all; // the last of a name counts
};

} // namespace

AirLook readAir(const ConfigItem &effects) {
    AirLook out;
    out.skyBolt = readEffect(effects).bolt;
    for (const ConfigItem &effect : effects.items) {
        const ConfigItem *enable = effect.find("Enable");
        if (!enable || enable->number(0) == 0)
            continue;
        const std::string kind = effect.text(0);
        if (kind == "Precipitation")
            out.rain = readRain(effect);
        else if (kind == "FogCloud")
            out.clouds = readClouds(effect);
        else if (kind == "Godray")
            out.godrays = readRays(effect);
        else if (kind == "Lightning")
            out.storm = readStorm(effect);
        else if (kind == "Wind") {
            take(effect, "Velocity", out.wind.speed);
            take(effect, "VelocityRange", out.wind.range);
            take(effect, "VelocityChangeRate", out.wind.rate);
        }
    }
    return out;
}

DustLook readDust(const WorldObject &object, const ObjectClass &type) {
    DustLook out;
    const Placed from(object, type);
    from.take("Texture", out.texture);
    from.take("NumParticles", out.count);
    from.take("MinPos", out.placeMin);
    from.take("MaxPos", out.placeMax);
    from.take("MinVel", out.speedMin);
    from.take("MaxVel", out.speedMax);
    from.take("MinSize", "MaxSize", out.size);
    from.take("MinLifeTime", "MaxLifeTime", out.life);
    from.take("Alpha", out.alpha);
    from.take("HeightScale", out.heightScale);
    from.take("MinDistance", out.near);
    from.take("MaxDistance", out.far);
    from.take("RadiusFadeMin", out.edge);
    from.take("RadiusFadeMax", out.edgeEnd);
    return out;
}

GodrayPlace readGodray(const WorldObject &object, const ObjectClass &type) {
    GodrayPlace out;
    const Placed from(object, type);
    from.take("Radius", out.radius);
    from.take("MinLifeTime", "MaxLifeTime", out.life);
    from.take("MinAlpha", "MaxAlpha", out.alpha);
    gfx::Vec3 color{255, 255, 255};
    from.take("Color", color);
    for (size_t i = 0; i < 3; ++i)
        out.color[i] = color[i] / 255;
    from.take("NumRays", out.count);
    from.take("SpreadRadius", out.spread);
    return out;
}

RumbleLook readRumble(const WorldObject &object, const ObjectClass &type) {
    RumbleLook out;
    const Placed from(object, type);
    from.take("MinInterval", "MaxInterval", out.pause);
    from.take("MinShakeAmt", "MaxShakeAmt", out.shake);
    from.take("MinShakeLen", "MaxShakeLen", out.length);
    from.take("SoundName", out.sound);
    return out;
}

} // namespace reluva::zero
