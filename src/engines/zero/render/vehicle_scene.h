// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battle.h"
#include "engines/zero/formats/effects.h"
#include "engines/zero/render/assets.h"
#include "engines/zero/render/particles.h"
#include "engines/zero/render/shield_drawer.h"

#include <map>
#include <memory>
#include <random>
#include <vector>

namespace reluva::zero {

/**
 * What a battle's vehicles, guns and droids look like, their effects, and
 * the pieces they break into
 * (docs/engines/zero/games/swbf/systems/battle-drawing.md).
 */
class VehicleScene {
public:
    /** All given must outlive it. @param file The map's, for what's everyone's. */
    VehicleScene(Assets &assets, EffectBook &effects, Particles &particles, ShieldDrawer &shields, size_t file)
        : _assets(assets), _effects(effects), _particles(particles), _shields(shields), _file(file), _random(2) {}
    ~VehicleScene() { clear(); }
    VehicleScene(const VehicleScene &) = delete;
    VehicleScene &operator=(const VehicleScene &) = delete;

    void update(float seconds, const Battle &battle);
    /** Takes note of what happened to one. */
    void take(const Battle &battle, const BattleEvent &event);
    /** Draws them all but `hidden`, which is seen from inside. */
    void draw(const Battle &battle, int hidden, const gfx::Vec3 &eye, const Light &light, Pass pass);
    /**
     * Draws what a seat's rider sees of it, over all else.
     * @param eye Where the eye is, its x to the right, looking back along its z.
     */
    void drawInside(const Vehicle &vehicle, const Seat &seat, const gfx::Mat4 &eye, const Light &light);
    void clear();

private:
    // One in the battle.
    struct Craft {
        std::unique_ptr<DrawnModel> own; // for those that bend
        const DrawnModel *model = nullptr;
        const DrawnModel *wreck = nullptr;
        std::vector<int> thrusts; // their effects' numbers; 0 where there's none now
        std::vector<int> damage;
        int wake = 0;
        int splash = 0;
        const Effect *domeEffect = nullptr;
        float dome = 0;                   // how much of it shows, 0 to 1
        const DrawnModel *sign = nullptr; // where it can be mended
    };
    struct Chunk {
        const DrawnModel *model = nullptr;
        gfx::Vec3 place{}; // of its middle
        gfx::Vec3 velocity{};
        gfx::Vec3 omega{}; // radians a second about each axis
        gfx::Mat4 turn{};
        int trail = 0;
        float age = 0;
        bool resting = false;
    };

    // The inside, as it was drawn last.
    struct Inside {
        const Vehicle *of = nullptr;
        const SeatClass *seat = nullptr;
        gfx::Mat4 turn{};
        gfx::Vec3 root{}; // where the vehicle's root was as they got in, in its model
        float since = 0;  // seconds
    };

    Craft &craftOf(const Vehicle &vehicle);
    void updateEffects(const Battle &battle, const Vehicle &vehicle, Craft &craft);
    void updateChunks(float seconds, const Battle &battle);
    void follow(int &effect, bool on, const std::string &name, size_t file, const gfx::Mat4 &place);
    void breakUp(const Vehicle &vehicle);
    void release(Craft &craft);
    void drawDome(const Vehicle &vehicle, const Craft &craft, const gfx::Vec3 &eye, const Light &light);

    Assets &_assets;
    EffectBook &_effects;
    Particles &_particles;
    ShieldDrawer &_shields;
    size_t _file;
    std::mt19937 _random;
    std::map<int, Craft> _crafts;
    std::vector<Chunk> _chunks;
    Inside _inside;
};

} // namespace reluva::zero
