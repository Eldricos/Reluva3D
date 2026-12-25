// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/effects.h"

#include "common/fs.h"
#include "engines/zero/formats/ucfb.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero {

namespace {

constexpr float kFullColor = 255;
constexpr size_t kMostStages = 32;
constexpr int kMostNested = 8;

void read(const ConfigItem &from, const char *name, EffectRange &to) {
    if (const ConfigItem *item = from.find(name))
        to = {item->number(0), item->number(item->values.size() > 1 ? 1 : 0)};
}

// One that names which of several it's for first; the files only ever have
// the first.
void readNumbered(const ConfigItem &from, const char *name, float scale, EffectRange &to) {
    if (const ConfigItem *item = from.find(name))
        to = {item->number(1) * scale, item->number(item->values.size() > 2 ? 2 : 1) * scale};
}

void readAxes(const ConfigItem &from, std::array<EffectRange, 3> &to) {
    read(from, "PositionX", to[0]);
    read(from, "PositionY", to[1]);
    read(from, "PositionZ", to[2]);
}

void readSpawner(const ConfigItem &from, EffectEmitter &out) {
    if (const ConfigItem *spread = from.find("Spread"))
        readAxes(*spread, out.spread);
    if (const ConfigItem *circle = from.find("Circle")) {
        readAxes(*circle, out.spread);
        out.even = true;
    }
    if (const ConfigItem *offset = from.find("Offset"))
        readAxes(*offset, out.offset);
    read(from, "PositionScale", out.placeScale);
    read(from, "VelocityScale", out.speed);
    read(from, "InheritVelocityFactor", out.inherit);
    readNumbered(from, "Size", 1, out.size);
    out.hues = from.find("Hue") != nullptr;
    const std::array<const char *, 3> names = out.hues ? std::array<const char *, 3>{"Hue", "Saturation", "Value"}
                                                       : std::array<const char *, 3>{"Red", "Green", "Blue"};
    out.first.fill({1, 1});
    for (size_t i = 0; i < 3; ++i)
        readNumbered(from, names[i], 1 / kFullColor, out.first[i]);
    readNumbered(from, "Alpha", 1 / kFullColor, out.first[3]);
    readNumbered(from, "StartRotation", 1, out.turn);
    readNumbered(from, "RotationVelocity", 1, out.turning);
    if (const ConfigItem *fade = from.find("FadeInTime"))
        out.fadeIn = fade->number(0);
}

// The stages, each in the one before it.
std::vector<EffectStage> readStages(const ConfigItem *from, float scale) {
    std::vector<EffectStage> out;
    for (; from && out.size() < kMostStages; from = from->find("Next")) {
        EffectStage stage;
        if (const ConfigItem *life = from->find("LifeTime"))
            stage.length = life->number(0);
        const auto take = [&](const char *name, StageKind kind, float times) {
            const ConfigItem *item = from->find(name);
            if (!item)
                return;
            stage.kind = kind;
            for (size_t i = 0; i < stage.value.size(); ++i)
                stage.value[i] = item->number(i) * times;
        };
        take("Accelerate", StageKind::kAdd, stage.length); // each second
        take("Move", StageKind::kAdd, scale);
        take("Reach", StageKind::kReach, scale);
        take("Scale", StageKind::kScale, 1);
        out.push_back(stage);
    }
    return out;
}

void readTransformer(const ConfigItem &from, EffectEmitter &out) {
    if (const ConfigItem *life = from.find("LifeTime"))
        out.life = life->number(0);
    out.speeds = readStages(from.find("Position"), 1);
    out.sizes = readStages(from.find("Size"), 1);
    out.colors = readStages(from.find("Color"), 1 / kFullColor);
}

ParticleShape shapeOf(const std::string &name) {
    // Other names are particles as well (0x506045).
    static constexpr std::array<std::pair<const char *, ParticleShape>, 6> kShapes{{
        {"streak", ParticleShape::kStreak},
        {"emitter", ParticleShape::kEmitter},
        {"animated", ParticleShape::kAnimated},
        {"geometry", ParticleShape::kModel},
        {"billboard", ParticleShape::kFlat},
        {"spark", ParticleShape::kSpark},
    }};
    for (const auto &[known, shape] : kShapes)
        if (fs::toLower(name) == known)
            return shape;
    return ParticleShape::kSprite;
}

void readEmitters(const ConfigItem &from, int depth, std::vector<EffectEmitter> &out);

void readGeometry(const ConfigItem &from, int depth, EffectEmitter &out) {
    if (const ConfigItem *type = from.find("Type"))
        out.shape = shapeOf(type->text(0));
    if (const ConfigItem *blend = from.find("BlendMode")) {
        const std::string name = fs::toLower(blend->text(0));
        out.blend = name == "additive" ? ParticleBlend::kAdditive
                    : name == "blur"   ? ParticleBlend::kBlur
                                       : ParticleBlend::kNormal;
    }
    if (const ConfigItem *texture = from.find("Texture"))
        out.texture = texture->text(0);
    if (const ConfigItem *model = from.find("Model"))
        out.model = model->text(0);
    if (const ConfigItem *length = from.find("SparkLength"))
        out.sparkLength = length->number(0);
    // By its hash: what it's called isn't known.
    constexpr uint32_t kFrameTime = 0x413495b0;
    for (const ConfigItem &item : from.items)
        if (item.name == kFrameTime)
            out.frameTime = item.number(0);
    readEmitters(from, depth + 1, out.carried);
}

// An emitter's settings have the next one among them, and so on.
void readEmitters(const ConfigItem &from, int depth, std::vector<EffectEmitter> &out) {
    constexpr size_t kMostEmitters = 64;
    if (depth > kMostNested)
        return;
    for (const ConfigItem &item : from.items) {
        if (item.name != hashName("ParticleEmitter"))
            continue;
        for (const ConfigItem *one = &item; one && out.size() < kMostEmitters; one = one->find("ParticleEmitter")) {
            EffectEmitter emitter;
            read(*one, "MaxParticles", emitter.most);
            read(*one, "StartDelay", emitter.startDelay);
            read(*one, "BurstDelay", emitter.burstDelay);
            read(*one, "BurstCount", emitter.burstCount);
            read(*one, "Size", emitter.scale);
            // Without a wait and without an end it would never stop (0x505de1).
            if (emitter.most.low < 0 && emitter.burstDelay.high <= 0)
                emitter.burstDelay = {0.1f, 0.2f};
            if (const ConfigItem *item2 = one->find("MaxLodDist"))
                emitter.farthest = item2->number(0);
            emitter.follows = one->find("NoRegisterStep") != nullptr;
            if (const ConfigItem *spawner = one->find("Spawner"))
                readSpawner(*spawner, emitter);
            if (const ConfigItem *transformer = one->find("Transformer"))
                readTransformer(*transformer, emitter);
            if (const ConfigItem *geometry = one->find("Geometry"))
                readGeometry(*geometry, depth, emitter);
            const bool hues = one->find("Hue") != nullptr;
            for (size_t i = 0; i < 4; ++i) {
                static constexpr std::array<std::array<const char *, 4>, 2> kNames{
                    {{"Red", "Green", "Blue", "Alpha"}, {"Hue", "Saturation", "Value", "Alpha"}}};
                EffectRange part{kFullColor, kFullColor};
                read(*one, kNames[hues][i], part);
                emitter.color[i] = (part.low + part.high) / 2 / kFullColor;
            }
            out.push_back(std::move(emitter));
        }
    }
}

// Until the last of its particles is gone; below 0 without an end.
float lengthOf(const EffectEmitter &emitter) {
    if (emitter.most.low < 0)
        return -1;
    const float bursts = std::ceil(emitter.most.high / std::max(1.0f, emitter.burstCount.low));
    float after = 0;
    for (const EffectEmitter &carried : emitter.carried)
        after = std::max(after, carried.life); // it gives off none once its own is over
    return emitter.startDelay.high + bursts * emitter.burstDelay.high + emitter.life + after;
}

float numberIn(const ConfigItem &from, const char *name, float otherwise) {
    const ConfigItem *item = from.find(name);
    return item ? item->number(0) : otherwise;
}

std::string textIn(const ConfigItem &from, const char *name) {
    const ConfigItem *item = from.find(name);
    return item ? item->text(0) : std::string();
}

std::array<float, 4> colorIn(const ConfigItem &from) {
    std::array<float, 4> out{1, 1, 1, 1};
    if (const ConfigItem *item = from.find("Color"))
        for (size_t i = 0; i < std::min(out.size(), item->values.size()); ++i)
            out[i] = item->number(i) / kFullColor;
    return out;
}

} // namespace

Effect readEffect(const ConfigItem &settings) {
    Effect out;
    if (const ConfigItem *shield = settings.find("Shield")) {
        out.shield = {textIn(*shield, "Texture"),         colorIn(*shield),
                      numberIn(*shield, "Radius", 1),     numberIn(*shield, "Height", 1),
                      numberIn(*shield, "TurnOnTime", 0), numberIn(*shield, "TurnOffTime", 0),
                      numberIn(*shield, "ScrollRate", 0)};
    }
    if (const ConfigItem *bolt = settings.find("LightningBolt"))
        out.bolt = {textIn(*bolt, "Texture"), colorIn(*bolt), numberIn(*bolt, "Width", 0.5f),
                    numberIn(*bolt, "FadeTime", 0.5f)};
    readEmitters(settings, 0, out.emitters);
    for (const EffectEmitter &emitter : out.emitters) {
        const float length = lengthOf(emitter);
        if (length < 0) {
            out.length = 0;
            break;
        }
        out.length = std::max(out.length, length);
    }
    return out;
}

const Effect *EffectBook::find(const std::string &name, size_t file) {
    const CatalogEntry *entry = name.empty() ? nullptr : _catalog.findHashed(tag("fx__"), hashName(name), file);
    if (!entry)
        return nullptr;
    const auto [it, added] = _effects.try_emplace(entry);
    if (added) {
        LoadedChunk loaded;
        ConfigItem settings;
        if (!_catalog.load(*entry, loaded) && !readConfig(loaded.chunk(), settings))
            it->second = std::make_unique<Effect>(readEffect(settings));
    }
    return it->second.get();
}

std::array<float, 4> staged(const std::vector<EffectStage> &stages, std::array<float, 4> value, float age, int parts) {
    for (const EffectStage &stage : stages) {
        const float done = stage.length > 0 ? std::min(1.0f, age / stage.length) : 1;
        for (size_t i = 0; i < size_t(parts); ++i) {
            if (stage.kind == StageKind::kAdd)
                value[i] += stage.value[i] * done;
            else if (stage.kind == StageKind::kReach)
                value[i] += (stage.value[i] - value[i]) * done;
            else if (stage.kind == StageKind::kScale)
                value[i] *= 1 + (stage.value[0] - 1) * done;
        }
        age -= stage.length;
        if (age <= 0)
            break;
    }
    return value;
}

// Each stage at the mean of its first speed and its last (0x503fc7).
std::array<float, 3> stagedWay(const std::vector<EffectStage> &stages, std::array<float, 3> speed, float age) {
    std::array<float, 3> way{};
    for (const EffectStage &stage : stages) {
        const float time = std::min(age, stage.length);
        const float done = stage.length > 0 ? time / stage.length : 1;
        for (size_t i = 0; i < 3; ++i) {
            const float before = speed[i];
            if (stage.kind == StageKind::kAdd)
                speed[i] += stage.value[i] * done;
            else if (stage.kind == StageKind::kReach)
                speed[i] += (stage.value[i] - speed[i]) * done;
            else if (stage.kind == StageKind::kScale)
                speed[i] *= 1 + (stage.value[0] - 1) * done;
            way[i] += (before + speed[i]) / 2 * time;
        }
        age -= stage.length;
        if (age <= 0)
            return way;
    }
    for (size_t i = 0; i < 3; ++i)
        way[i] += speed[i] * age;
    return way;
}

std::array<float, 3> colorOfHue(float hue, float saturation, float value) {
    const float place = (hue - std::floor(hue)) * 6;
    const float part = place - std::floor(place);
    const float low = value * (1 - saturation);
    const float falling = value * (1 - saturation * part);
    const float rising = value * (1 - saturation * (1 - part));
    switch (int(place)) {
    case 0:
        return {value, rising, low};
    case 1:
        return {falling, value, low};
    case 2:
        return {low, value, rising};
    case 3:
        return {low, falling, value};
    case 4:
        return {rising, low, value};
    default:
        return {value, low, falling};
    }
}

} // namespace reluva::zero
