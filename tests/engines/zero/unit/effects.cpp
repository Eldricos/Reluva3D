// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: effects and their particles, the sounds of bodies on
// the ground, and poses between two animations.

#include "engines/zero/battle/vectors.h"
#include "engines/zero/formats/effects.h"
#include "engines/zero/formats/foley.h"
#include "engines/zero/render/particles.h"
#include "engines/zero/render/soldier_animator.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

ConfigItem scope(const char *name, std::vector<ConfigItem> items) {
    ConfigItem out;
    out.name = hashName(name);
    out.items = std::move(items);
    return out;
}

ConfigItem item(const char *name, std::initializer_list<float> values) {
    ConfigItem out = scope(name, {});
    for (const float value : values)
        out.values.push_back(std::bit_cast<uint32_t>(value));
    return out;
}

// A text that lasts as long as `words`.
ConfigItem worded(const char *name, const Data &words) {
    ConfigItem out = scope(name, {});
    out.values = {0};
    out.texts = as(tag("DATA"), words);
    return out;
}

ConfigItem named(const char *kind, const char *name, std::vector<std::pair<const char *, uint32_t>> values) {
    ConfigItem out = scope(kind, {});
    values.emplace_back("Name", hashName(name));
    for (const auto &[key, value] : values) {
        out.items.push_back(scope(key, {}));
        out.items.back().values = {value};
    }
    return out;
}

void near(float a, float b, float by = 0.01f) {
    CHECK(std::abs(a - b) <= by);
}

const Data kSmoke = text("smoke");
const Data kParticle = text("PARTICLE");
const Data kAdditive = text("ADDITIVE");

// Ten particles at once, going up a metre a second and growing, for 2
// seconds.
ConfigItem puff(float most) {
    ConfigItem spawner =
        scope("Spawner", {scope("Spread", {item("PositionY", {1, 1})}), item("PositionScale", {0, 0}),
                          item("VelocityScale", {1, 1}), item("Size", {0, 0.5f, 0.5f}), item("Red", {0, 255, 255}),
                          item("Green", {0, 0, 0}), item("Blue", {0, 0, 0}), item("Alpha", {0, 255, 255})});
    ConfigItem transformer =
        scope("Transformer", {item("LifeTime", {2}), scope("Size", {item("LifeTime", {2}), item("Scale", {3})}),
                              scope("Color", {item("LifeTime", {2}), item("Reach", {255, 0, 0, 0})})});
    ConfigItem geometry =
        scope("Geometry", {worded("BlendMode", kAdditive), worded("Type", kParticle), worded("Texture", kSmoke)});
    return scope("ParticleEmitter",
                 {item("MaxParticles", {most, most}), item("BurstDelay", {0.5f, 0.5f}), item("BurstCount", {10, 10}),
                  item("MaxLodDist", {100}), item("MinLodDist", {10}), spawner, transformer, geometry});
}

void testParticles() {
    const Effect effect = readEffect(scope("fx__", {puff(10)}));
    CHECK(effect.emitters.size() == 1);
    if (effect.emitters.size() != 1)
        return;
    const EffectEmitter &emitter = effect.emitters[0];
    CHECK(emitter.texture == "smoke" && emitter.blend == ParticleBlend::kAdditive);
    near(emitter.life, 2);
    CHECK(effect.length >= 2);

    Particles particles(1);
    particles.start(effect, 0, gfx::identity());
    constexpr float kStep = 0.05f;
    for (int i = 0; i < 20; ++i)
        particles.update(kStep, {});
    const std::vector<ParticleSeen> seen = particles.seen({});
    CHECK(seen.size() == 10);
    for (const ParticleSeen &one : seen) {
        near(one.place[1], 1, 0.11f);
        near(one.size, 1, 0.1f); // halfway from a half to three times that
        near(one.color[0], 1);
        near(one.color[3], 0.5f, 0.06f);
    }
    for (int i = 0; i < 40; ++i)
        particles.update(kStep, {});
    CHECK(particles.size() == 0);
}

void testEndless() {
    const Effect effect = readEffect(scope("fx__", {puff(-1)}));
    CHECK(effect.length == 0);
    Particles particles(1);
    const int id = particles.start(effect, 0, gfx::identity());
    for (int i = 0; i < 200; ++i)
        particles.update(0.05f, {});
    CHECK(particles.size() == 1 && particles.seen({}).size() >= 30);
    // Its particles go on when it's stopped, and it's over with them.
    particles.stop(id);
    particles.update(0.05f, {});
    CHECK(!particles.seen({}).empty());
    for (int i = 0; i < 60; ++i)
        particles.update(0.05f, {});
    CHECK(particles.size() == 0);

    // Too far away to be seen it gives off none.
    particles.start(effect, 0, gfx::identity());
    particles.update(0.05f, {0, 0, 500});
    CHECK(particles.seen({0, 0, 500}).empty());
}

void testOthers() {
    const Data ball = text("ball");
    const Effect shield =
        readEffect(scope("fx__", {scope("Shield", {worded("Texture", ball), item("Color", {255, 0, 0, 51}),
                                                   item("Radius", {1.25f}), item("TurnOnTime", {0.15f})})}));
    CHECK(shield.emitters.empty() && shield.shield && !shield.bolt);
    if (shield.shield) {
        CHECK(shield.shield->texture == "ball");
        near(shield.shield->color[3], 0.2f);
        near(shield.shield->radius, 1.25f);
    }
    const Effect bolt = readEffect(scope("fx__", {scope("LightningBolt", {item("Width", {0.35f})})}));
    CHECK(bolt.bolt && std::abs(bolt.bolt->width - 0.35f) < 0.01f);
}

void testStages() {
    const std::vector<EffectStage> stages{{1, StageKind::kReach, {4}}, {1, StageKind::kScale, {0.5f}}};
    near(staged(stages, {2}, 0.5f, 1)[0], 3);
    near(staged(stages, {2}, 1, 1)[0], 4);
    near(staged(stages, {2}, 2, 1)[0], 2);
    near(staged(stages, {2}, 9, 1)[0], 2);
    const std::array<float, 3> green = colorOfHue(1.0f / 3, 1, 1);
    near(green[0], 0);
    near(green[1], 1);
    near(green[2], 0);
}

void testFoley() {
    ConfigItem group = named("FoleyFXGroup", "metal_foley", {{"FoleyFX", hashName("metal_any")}});
    group.items.push_back(scope("FoleyFX", {}));
    group.items.back().values = {hashName("metal_droid")};
    Foley foley;
    foley.learn(scope("ffx_", {named("FoleyFXSoldier", "metal_any", {{"Jump", 11}, {"FootstepLeftWalk", 12}}),
                               named("FoleyFXSoldier", "metal_droid", {{"Class", hashName("droid")}, {"Jump", 21}}),
                               named("FoleyFXSoldier", "earth_droid", {{"Class", hashName("droid")}, {"Jump", 31}}),
                               named("FoleyFXGroup", Foley::kTerrain, {{"FoleyFX", hashName("earth_droid")}}), group}));
    CHECK(foley.size() == 3);
    CHECK(foley.sound("metal_foley", "droid", FoleyMove::kJump) == 21);
    CHECK(foley.sound("metal_foley", "droid", FoleyMove::kLeftWalk) == 0);
    CHECK(foley.sound("metal_foley", "clone", FoleyMove::kLeftWalk) == 12); // without a class of its own there
    CHECK(foley.sound("grass", "droid", FoleyMove::kJump) == 31);
    CHECK(foley.sound("grass", "clone", FoleyMove::kJump) == 0);
    CHECK(foley.sounds().size() == 4);
}

void testBlend() {
    std::vector<gfx::Mat4> pose{gfx::identity()};
    // A quarter round y, and up.
    const gfx::Mat4 other = frameOf({0, 0, -1}, {0, 1, 0}, {1, 0, 0}, {0, 2, 0});
    blendInto(pose, {other}, 0.5f);
    near(pose[0][13], 1);
    near(pose[0][0], std::sqrt(0.5f));
    near(pose[0][2], -std::sqrt(0.5f));
    near(length(axisOf(pose[0], 2)), 1);
    blendInto(pose, {other}, 1);
    near(pose[0][8], 1);
}

const test::Suite kSuite("zero.unit.effects", {
                                                  {"particles", [](const auto &) { testParticles(); }},
                                                  {"endless", [](const auto &) { testEndless(); }},
                                                  {"others", [](const auto &) { testOthers(); }},
                                                  {"stages", [](const auto &) { testStages(); }},
                                                  {"foley", [](const auto &) { testFoley(); }},
                                                  {"blend", [](const auto &) { testBlend(); }},
                                              });

} // namespace
