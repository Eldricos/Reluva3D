// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/air.h"
#include "engines/zero/formats/terrain.h"
#include "engines/zero/render/assets.h"
#include "engines/zero/render/plant_patch.h"
#include "engines/zero/render/sprite_batch.h"

#include <random>
#include <string>
#include <vector>

namespace reluva::zero {

/** A thunderstorm as it goes on: when it flashes, how brightly and from where. */
class Storm {
public:
    explicit Storm(const StormLook &look) : _look(look) {}

    /** Goes on by `seconds`. */
    void update(float seconds, std::mt19937 &random);
    /** How bright it is now, 0 to 1. */
    float light() const { return _light; }
    /** Where its light comes from; a unit vector. */
    const gfx::Vec3 &towards() const { return _towards; }
    /** Changes the light of a scene as it does now. */
    void shine(Light &light) const;
    /** How light the sky is now; 1 is as it's drawn without a storm. */
    float sky() const { return _look.skyLight + (1 - _look.skyLight) * _light; }
    /** Whether it has begun to flash in the last update: 1 for the first of a lightning, 2 for one after. */
    int struck() const { return _struck; }
    const StormLook &look() const { return _look; }

private:
    StormLook _look;
    float _time = 1; // since the last flash
    float _wait = 8; // until the next (0x57be60)
    float _brightness = 0;
    float _light = 0;
    int _left = 0;
    int _struck = 0;
    gfx::Vec3 _towards{0, 1, 0};
};

/**
 * What's in a map's air: rain, snow, drifting fog, dust, rays of light,
 * thunderstorms, birds, and places that rumble
 * (docs/engines/zero/games/swbf/systems/air.md).
 */
class MapAir {
public:
    /** Both must outlive it. */
    MapAir(gfx::Renderer3D &renderer, Assets &assets) : _renderer(renderer), _assets(assets), _sprites(renderer) {}
    ~MapAir() { clear(); }
    MapAir(const MapAir &) = delete;
    MapAir &operator=(const MapAir &) = delete;

    /** What a map has, in the file its textures are found from. */
    void load(const AirLook &look, const World &world, const Terrain &terrain, const gfx::Vec3 &toSun, size_t file);
    /** Something placed, if it's of the air: a `dusteffect`, `godray` or `rumbleeffect`; after load(). */
    void place(const WorldObject &object, const ObjectClass &type);
    /** Has flocks of birds pass, no lower than a height. @param texture Empty: none. */
    void setBirds(const std::string &texture, float size, float lowest);
    void clear();

    /** Goes on by `seconds`. */
    void update(float seconds, const gfx::Vec3 &eye, const Facing &facing);
    /** Changes the map's light to what it is now. */
    void shine(Light &light) const;
    /** How light the sky is now. */
    float sky() const { return _storm ? _storm->sky() : 1; }
    /** Draws what's far, before what's in the battle. */
    void drawFar(const gfx::Vec3 &eye, const Facing &facing, const Light &light);
    /** Draws what falls, after all else. */
    void drawRain(const gfx::Vec3 &eye, const Facing &facing, const Light &light);
    /** The sounds to play for the last update. */
    std::vector<std::string> sounds() const;
    /** How hard the ground shakes what's seen now, as BattleScene::shake() has it. */
    float shake() const;
    const AirLook &look() const { return _look; }
    /** Whether a place is where no rain falls. */
    bool isSheltered(const gfx::Vec3 &place) const;

private:
    struct Drop {
        gfx::Vec3 place{}; // in its cube, 0 to 1
        gfx::Vec3 stray{}; // its speed for the others'
        float alpha = 1;
        float turn = 0;
        float turning = 0;
    };
    struct Mote {
        gfx::Vec3 place{};
        gfx::Vec3 speed{};
        float size = 1;
        float life = 1;
        float age = 0;
    };
    struct Dust {
        DustLook look;
        gfx::Mat4 place{};
        gfx::TextureId texture = 0;
        std::vector<Mote> motes;
    };
    struct Beam {
        float life = 1;
        float age = 0;
        float width = 1;
        float alpha = 1;
        std::array<float, 2> aside{}; // from the middle of its ray
    };
    struct Ray {
        gfx::Vec3 from{};
        float length = 0;
        size_t kind = 0; // in _kinds
        std::vector<Beam> beams;
        float shown = 0; // 0 to 1: it comes and goes in a second
    };
    struct Cloud {
        gfx::Vec3 place{}; // in its square, 0 to 1
        float turn = 0;
        float way = 1;
    };
    struct Bolt {
        std::vector<gfx::Vec3> points;
        float age = 0;
    };
    struct Flock {
        gfx::Vec3 place{};
        gfx::Vec3 speed{};
        float age = 0;
    };

    struct Rumble {
        RumbleLook look;
        float next = 0;  // seconds until it shakes
        float shake = 0; // how hard it does
        float length = 0;
        float age = 0;
    };

    void renewMote(const DustLook &look, Mote &mote);
    void renewBeam(const GodrayPlace &kind, Beam &beam);
    void updateRain(float seconds);
    void updateBirds(float seconds, const gfx::Vec3 &eye, const Facing &facing);
    void strike(const gfx::Vec3 &eye, const Facing &facing);
    void addClouds(const gfx::Vec3 &eye, const Facing &facing);
    void addDust(const Dust &dust, const gfx::Vec3 &eye, const Facing &facing);
    void addRays(const gfx::Vec3 &eye, const Facing &facing);
    void addRay(const Ray &ray, float alpha, const gfx::Vec3 &eye);
    void addBirds(const Flock &flock);
    std::vector<gfx::Vertex> dropsOf(const Facing &facing) const;

    gfx::Renderer3D &_renderer;
    Assets &_assets;
    SpriteBatch _sprites;
    std::mt19937 _random{1};
    AirLook _look;
    size_t _file = 0;
    float _seconds = 0;
    GroundGrid _ground;
    gfx::Vec3 _rayWay{0, -1, 0};
    std::vector<WorldRegion> _shelters;

    std::vector<Drop> _drops;
    gfx::MeshId _rain = 0; // a cube of it
    gfx::Vec3 _wind{};
    gfx::Vec3 _windFrom{};
    gfx::Vec3 _windTo{};
    float _windTime = 1;

    std::vector<Cloud> _clouds;
    std::vector<Dust> _dust;
    std::vector<GodrayPlace> _kinds;
    std::vector<Ray> _rays;
    float _sinceRays = 0; // seconds since they were drawn last
    std::optional<Storm> _storm;
    std::optional<Bolt> _bolt;
    std::vector<Rumble> _rumbles;

    std::string _birds; // their texture
    float _birdSize = 1;
    float _birdsLowest = 0;
    float _nextFlock = 0;
    std::optional<Flock> _flock;
};

} // namespace reluva::zero
