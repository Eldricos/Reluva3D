// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/battle/battle.h"
#include "engines/zero/formats/effects.h"
#include "engines/zero/render/assets.h"
#include "engines/zero/render/particles.h"
#include "engines/zero/render/plant_patch.h"
#include "engines/zero/render/soldier_animator.h"
#include "engines/zero/render/sprite_batch.h"
#include "engines/zero/render/vehicle_scene.h"

#include <map>
#include <memory>
#include <vector>

namespace reluva::zero {

/** Where and how a battle is seen from. */
struct BattleView {
    gfx::Vec3 eye{};
    Facing facing;
    int hidden = -1; ///< The fighter whose own eyes it's by; -1 for nobody's.
};

/**
 * What a battle looks like: its soldiers and what they hold, what they
 * shoot, and what comes of it
 * (docs/engines/zero/games/swbf/systems/battle-drawing.md).
 */
class BattleScene {
public:
    /** All given must outlive it. */
    BattleScene(gfx::Renderer3D &renderer, const Catalog &catalog, Assets &assets, size_t file);
    ~BattleScene();
    BattleScene(const BattleScene &) = delete;
    BattleScene &operator=(const BattleScene &) = delete;

    /**
     * Goes on after the battle has, with what happened in it.
     * @param self The fighter whose arms can be looked at; -1 for nobody's.
     */
    void update(float seconds, const Battle &battle, const std::vector<BattleEvent> &events, const gfx::Vec3 &eye,
                int self);
    /** Draws the battle, in the frame begun. */
    void draw(const Battle &battle, const BattleView &view, const Light &light, Pass pass);
    /**
     * Draws the arms and weapon of whose eyes it's by, or the inside of what
     * they ride, over all else: the renderer's view has to be the one for
     * them.
     */
    void drawArms(const Battle &battle, const BattleView &view, const Light &light);
    /** The lights nearest to a place: shots', flashes', explosions'. */
    std::vector<gfx::VertexLight> lamps(const gfx::Vec3 &eye) const;
    /** How hard explosions shake what's seen from a place now: the most turn of a camera, in tenths of a radian. */
    float shake(const gfx::Vec3 &eye) const;
    /** Starts an effect of the map's, if it has it. @param up What its y stands along. */
    void startEffect(const std::string &name, const gfx::Vec3 &place, const gfx::Vec3 &up) {
        startEffect(name, _file, place, up);
    }
    /** The same along the axes of a place. */
    void startEffect(const std::string &name, const gfx::Mat4 &place);
    /** Which of a fighter's feet has come down in the last update. */
    SoldierAnimator::Step stepOf(int fighter) const;
    /** Lets everything go. */
    void clear();

private:
    // Someone in the battle.
    struct Actor {
        const SoldierClass *type = nullptr;
        std::unique_ptr<DrawnModel> model;
        std::unique_ptr<SoldierAnimator> animator;
        int jet = 0;      // its effect's number; 0: none
        float shield = 0; // how much of it shows, 0 to 1
        gfx::Vec3 muzzle{};
        gfx::Vec3 ahead{0, 0, 1}; // the way the muzzle points
        gfx::Vec3 barrel{};       // where a gun they ride shot from, in its vehicle's space
    };
    // The arms seen from a fighter's own eyes, and what's in them.
    struct Arms {
        const SoldierClass *type = nullptr;
        std::unique_ptr<DrawnModel> model;
        const Animation *move = nullptr;
        float moveFrame = 0;
        float running = 0;
        float sinceShot = 1000;
        float air = 0;
        std::vector<gfx::Mat4> pose;
        gfx::Mat4 place{};
    };
    struct Flash {
        int fighter = -1;
        const WeaponClass *weapon = nullptr;
        float age = 0;
        float turn = 0;
        float ahead = 0;
        float wide = 0;
        float time = 0; // seconds it shows
    };
    // What shines for a while after an explosion or a shot.
    struct Glow {
        gfx::Vec3 place{};
        std::array<float, 4> color{};
        float radius = 0;
        float length = 0;
        float age = 0;
    };
    struct Shake {
        gfx::Vec3 place{};
        const ExplosionClass *type = nullptr;
        float age = 0;
    };
    struct Bolt {
        gfx::Vec3 from{};
        gfx::Vec3 to{};
        const EffectBolt *type = nullptr;
        size_t file = 0;
        float age = 0;
        uint32_t seed = 0;
    };
    // The effects that go along with a shot.
    struct Trails {
        std::vector<int> effects;
        bool seen = false;
        gfx::Vec3 from{}; // where it was shot, as seen
    };

    void take(const Battle &battle, const BattleEvent &event, int self);
    void updateRider(float seconds, const Battle &battle, const Fighter &fighter, Actor &actor);
    void updateShield(float seconds, Actor &actor, const Fighter &fighter);
    void updateActors(float seconds, const Battle &battle);
    void updateArms(float seconds, const Fighter &fighter);
    void updateShots(const Battle &battle);
    void follow(int &effect, bool on, const std::string &name, size_t file, const gfx::Mat4 &place);
    void startEffect(const std::string &name, size_t file, const gfx::Vec3 &place, const gfx::Vec3 &up);
    void drawShot(const Battle &battle, const Shot &shot, const BattleView &view, const Light &light, Pass pass);
    void drawWeapon(const Actor &actor, const Fighter &fighter, const Light &light, Pass pass);
    void drawShield(const Actor &actor, const Fighter &fighter, const Light &light);
    void addShadow(const Fighter &fighter);
    void addCable(const Battle &battle, const Shot &shot, const gfx::Vec3 &eye);
    void addBolt(const Shot &shot, const gfx::Vec3 &eye);
    void addFlashes(const Battle &battle, const BattleView &view, bool arms);
    void addBlade(const WeaponClass &weapon, const DrawnModel &hilt, const gfx::Mat4 &place, const gfx::Vec3 &eye);
    void addLightning(const Bolt &bolt, const gfx::Vec3 &eye);
    void addParticles(const BattleView &view, const Light &light);

    gfx::Renderer3D &_renderer;
    const Catalog &_catalog;
    Assets &_assets;
    size_t _file; // the map's, for what's everyone's
    AnimationBook _animations;
    EffectBook _effects;
    Particles _particles;
    SpriteBatch _sprites;
    ShieldDrawer _shields;
    VehicleScene _vehicles;
    std::mt19937 _random;
    std::map<int, Actor> _actors;
    Arms _arms;
    std::map<int, Trails> _trails;
    std::vector<Flash> _flashes;
    std::vector<Glow> _glows;
    std::vector<Shake> _shakes;
    std::vector<Bolt> _bolts;
    std::vector<gfx::VertexLight> _shining; // this update's
};

} // namespace reluva::zero
