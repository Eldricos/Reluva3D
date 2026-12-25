// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/map_air.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reluva::zero {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kCube = 5;          // metres; one of rain is like the next (0x57f690)
constexpr float kCloudSquare = 256; // metres (0x57eb50)

float between(std::mt19937 &random, const std::array<float, 2> &range) {
    return random::between(random, range[0], range[1]);
}

gfx::Vec3 between(std::mt19937 &random, const gfx::Vec3 &low, const gfx::Vec3 &high) {
    gfx::Vec3 out{};
    for (size_t i = 0; i < 3; ++i)
        out[i] = random::between(random, low[i], high[i]);
    return out;
}

float wrapped(float value) {
    return value - std::floor(value);
}

float depthOf(const gfx::Vec3 &place, const gfx::Vec3 &eye, const Facing &facing) {
    return -dot(minus(place, eye), facing.back);
}

// A square that faces the eye, turned by an angle.
void setTurned(Sprite &sprite, const gfx::Vec3 &middle, const Facing &facing, float turn, float half) {
    const float c = maths::cos(turn) * half;
    const float s = maths::sin(turn) * half;
    sprite.setCorners(middle, plus(times(facing.right, c), times(facing.up, s)),
                      minus(times(facing.up, c), times(facing.right, s)));
}

} // namespace

void Storm::update(float seconds, std::mt19937 &random) {
    _struck = 0;
    _time += seconds;
    if (_time > _wait) {
        _time = 0;
        _struck = 2;
        if (_left <= 0) {
            _struck = 1;
            const float up = between(random, _look.angle);
            const float round = random::between(random, 0.0f, 2 * kPi);
            _towards = {maths::cos(up) * maths::cos(round), maths::sin(up), maths::cos(up) * maths::sin(round)};
            _left = int(between(random, _look.flashes));
        }
        --_left;
        _brightness = random::between(random, _look.brightnessMin, 1.0f);
        _wait = between(random, _left > 0 ? _look.flicker : _look.pause);
    }
    // It flickers the more the weaker it is (0x57c40f).
    const float strength = _time < _look.fadeTime ? (1 - _time / _look.fadeTime) * _brightness : 0;
    const float flicker = random::unit(random) - 0.5f;
    _light = std::clamp((flicker * (1 - strength) + 1) * strength, 0.0f, 1.0f);
}

void Storm::shine(Light &light) const {
    if (_light <= 0)
        return;
    // What's taken from the sun is spread over all: a third of it as bright
    // from every side.
    const gfx::Vec3 spread = times(light.sun, (1 - _look.sunLeft) / 3);
    const float share = std::min(_light * 2, 1.0f);
    light.ambientTop = along(light.ambientTop, spread, share);
    light.ambientBottom = along(light.ambientBottom, spread, share);
    for (size_t i = 0; i < 3; ++i)
        light.sun[i] += (_look.color[i] * _light - light.sun[i]) * share;
    light.toSun = unit(along(times(light.toSun, 1 - share), _towards, share));
}

void MapAir::load(const AirLook &look, const World &world, const Terrain &terrain, const gfx::Vec3 &toSun,
                  size_t file) {
    clear();
    _look = look;
    _file = file;
    _ground = GroundGrid(terrain);
    for (const WorldRegion &region : world.regions)
        if (fs::toLower(region.name).starts_with("rainshadow"))
            _shelters.push_back(region);
    if (look.storm)
        _storm.emplace(*look.storm);
    if (look.rain) {
        const RainLook &rain = *look.rain;
        std::vector<uint32_t> indices;
        for (int i = 0; i < rain.count; ++i) {
            Drop drop;
            drop.place = between(_random, {0, 0, 0}, {1, 1, 1});
            drop.stray = between(_random, {-1, -1, -1}, {1, 1, 1});
            drop.alpha = random::between(_random, rain.alphaMin, rain.alphaMax);
            drop.turn = random::unit(_random);
            drop.turning = rain.turning + random::between(_random, -0.5f, 0.5f) * rain.turningRange;
            _drops.push_back(drop);
            for (const uint32_t corner : {0, 2, 1, 1, 2, 3})
                indices.push_back(uint32_t(i) * 4 + corner);
        }
        if (Error err = _renderer.createMesh(std::vector<gfx::Vertex>(_drops.size() * 4), indices, _rain))
            _assets.report("rain: " + err.message);
    }
    if (look.clouds)
        for (int i = 0; i < look.clouds->count; ++i) {
            Cloud cloud;
            cloud.place = between(_random, {0, 0, 0}, {1, 0, 1});
            cloud.turn = random::unit(_random);
            cloud.way = random::below(_random, 2) ? 1.0f : -1.0f;
            _clouds.push_back(cloud);
        }
    // Turned about what's level and across the sun's way.
    if (look.godrays) {
        const gfx::Vec3 way = times(toSun, -1);
        const gfx::Vec3 side = unit(cross(way, {0, 1, 0}), {1, 0, 0});
        const float angle = look.godrays->angle;
        _rayWay = unit(along(times(way, maths::cos(angle)), cross(side, way), maths::sin(angle)), {0, -1, 0});
    }
}

void MapAir::place(const WorldObject &object, const ObjectClass &type) {
    const std::string base = fs::toLower(type.base);
    if (base == "dusteffect") {
        Dust dust;
        dust.look = readDust(object, type);
        dust.place = object.place;
        dust.texture = _assets.texture(dust.look.texture, _file);
        for (int i = 0; i < dust.look.count; ++i) {
            Mote &mote = dust.motes.emplace_back();
            renewMote(dust.look, mote);
            mote.age = random::between(_random, 0.0f, mote.life);
        }
        _dust.push_back(std::move(dust));
    }
    if (base == "rumbleeffect") {
        Rumble rumble;
        rumble.look = readRumble(object, type);
        rumble.next = between(_random, rumble.look.pause);
        _rumbles.push_back(rumble);
    }
    if (base != "godray" || !_look.godrays)
        return;
    const GodrayPlace kind = readGodray(object, type);
    const GodrayLook &look = *_look.godrays;
    constexpr float kStep = 1;
    for (int i = 0; i < kind.count; ++i) {
        Ray ray;
        const float spread = kind.spread;
        ray.from =
            plus(originOf(object.place), between(_random, {-spread, -spread, -spread}, {spread, spread, spread}));
        ray.kind = _kinds.size();
        const auto above = [&](float far) {
            const gfx::Vec3 at = along(ray.from, _rayWay, far);
            return at[1] > _ground.height(at[0], at[2]);
        };
        while (ray.length < look.longest && above(ray.length))
            ray.length += kStep;
        const float width = std::min(kind.radius / look.widest, 1.0f);
        const int most = look.beamsMin + int(float(look.beamsMax - look.beamsMin) * width);
        ray.beams.resize(size_t(random::between(_random, look.beamsMin, most)));
        for (Beam &beam : ray.beams) {
            renewBeam(kind, beam);
            beam.age = random::between(_random, 0.0f, beam.life);
        }
        if (ray.length > 0)
            _rays.push_back(std::move(ray));
    }
    _kinds.push_back(kind);
}

void MapAir::setBirds(const std::string &texture, float size, float lowest) {
    _birds = texture;
    _birdSize = size;
    _birdsLowest = lowest;
}

void MapAir::clear() {
    if (_rain)
        _renderer.destroyMesh(_rain);
    _rain = 0;
    _look = {};
    _ground = {};
    _shelters.clear();
    _drops.clear();
    _wind = _windFrom = _windTo = {};
    _windTime = 1;
    _clouds.clear();
    _dust.clear();
    _kinds.clear();
    _rays.clear();
    _storm.reset();
    _bolt.reset();
    _rumbles.clear();
    _birds.clear();
    _flock.reset();
    _nextFlock = 0;
}

void MapAir::renewMote(const DustLook &look, Mote &mote) {
    mote.place = between(_random, look.placeMin, look.placeMax);
    mote.speed = between(_random, look.speedMin, look.speedMax);
    mote.size = between(_random, look.size);
    mote.life = std::max(between(_random, look.life), 0.1f);
    mote.age = 0;
}

void MapAir::renewBeam(const GodrayPlace &kind, Beam &beam) {
    constexpr float kThinnest = 0.1f;
    beam.life = std::max(between(_random, kind.life), 0.1f);
    beam.width = random::between(_random, kThinnest, std::max(kind.radius / 2, kThinnest));
    beam.alpha = between(_random, kind.alpha);
    const float in = random::unit(_random);
    const float away = (1 - in * in) * std::max(kind.radius - beam.width, 0.0f);
    const float round = random::between(_random, 0.0f, 2 * kPi);
    beam.aside = {maths::cos(round) * away, maths::sin(round) * away};
    beam.age = 0;
}

void MapAir::updateRain(float seconds) {
    const WindLook &wind = _look.wind;
    _windTime += seconds * wind.rate;
    if (_windTime >= 1) {
        _windTime = 0;
        _windFrom = _windTo;
        const float round = random::between(_random, 0.0f, 2 * kPi);
        const float strength = random::unit(_random) * wind.range;
        _windTo = {wind.speed[0] + maths::cos(round) * strength, 0, wind.speed[1] + maths::sin(round) * strength};
    }
    _wind = along(_windFrom, minus(_windTo, _windFrom), _windTime);
    if (!_look.rain)
        return;
    // Each strays another way little by little (0x57fb3c).
    constexpr float kChanges = 0.4f; // a second
    const float share = std::min(seconds * kChanges, 1.0f);
    const RainLook &rain = *_look.rain;
    for (Drop &drop : _drops) {
        const gfx::Vec3 to = between(_random, {-1, -1, -1}, {1, 1, 1});
        drop.stray = along(drop.stray, minus(to, drop.stray), share);
        const gfx::Vec3 speed = plus(plus(_wind, {0, -rain.speed, 0}), times(drop.stray, rain.speedRange));
        for (size_t i = 0; i < 3; ++i)
            drop.place[i] = wrapped(drop.place[i] + speed[i] * seconds / kCube);
        drop.turn = wrapped(drop.turn + drop.turning * seconds);
    }
}

// The way it takes: broken every so often, further from the straight one
// towards its middle.
void MapAir::strike(const gfx::Vec3 &eye, const Facing &facing) {
    constexpr float kAway = 250;
    constexpr float kHigh = 200; // (0x57ce2a)
    constexpr float kAside = 10;
    constexpr int kPieces = 16;
    constexpr float kStray = 10;
    const float side = random::between(_random, -0.5f, 0.5f);
    const gfx::Vec3 ahead =
        unit({-facing.back[0] + facing.right[0] * side, 0, -facing.back[2] + facing.right[2] * side}, {0, 0, 1});
    gfx::Vec3 foot = along(eye, ahead, kAway);
    foot[1] = std::min(_ground.height(foot[0], foot[2]), eye[1]);
    const gfx::Vec3 top = plus(foot, between(_random, {-kAside, kHigh, -kAside}, {kAside, kHigh, kAside}));
    Bolt bolt;
    for (int i = 0; i <= kPieces; ++i) {
        const float at = float(i) / kPieces;
        const float stray = kStray * maths::sin(at * kPi);
        bolt.points.push_back(
            plus(along(top, minus(foot, top), at), between(_random, {-stray, -stray, -stray}, {stray, stray, stray})));
    }
    _bolt = std::move(bolt);
}

void MapAir::updateBirds(float seconds, const gfx::Vec3 &eye, const Facing &facing) {
    if (_birds.empty())
        return;
    constexpr float kBetween = 25; // seconds (0x4376d0)
    constexpr float kFlight = 10;  // seconds
    _nextFlock += seconds;
    if (_flock) {
        _flock->age += seconds;
        _flock->place = along(_flock->place, _flock->speed, seconds);
        if (_flock->age > kFlight)
            _flock.reset();
    }
    if (_nextFlock < kBetween)
        return;
    _nextFlock = 0;
    // Across what's seen, from one side or the other.
    const float side = random::below(_random, 2) ? 1.0f : -1.0f;
    const gfx::Vec3 ahead = unit({-facing.back[0], 0, -facing.back[2]}, {0, 0, 1});
    const float far = (random::unit(_random) + 1.5f) * 20;
    const float speed = random::between(_random, 10.0f, 15.0f);
    Flock flock;
    flock.place = along(along(eye, ahead, far), facing.right, -side * 1.1f * far);
    flock.place[1] = std::max(eye[1], _birdsLowest) + random::between(_random, 10.0f, 15.0f);
    flock.speed = times(facing.right, side * speed);
    _flock = flock;
}

void MapAir::update(float seconds, const gfx::Vec3 &eye, const Facing &facing) {
    _seconds += seconds;
    updateRain(seconds);
    updateBirds(seconds, eye, facing);
    if (_storm) {
        _storm->update(seconds, _random);
        if (_storm->struck() == 1 && _look.skyBolt)
            strike(eye, facing);
    }
    if (_bolt && (_bolt->age += seconds) > _look.skyBolt->fadeTime)
        _bolt.reset();
    for (Rumble &rumble : _rumbles) {
        rumble.age += seconds;
        rumble.next -= seconds;
        if (rumble.next > 0)
            continue;
        rumble.next = between(_random, rumble.look.pause);
        rumble.shake = between(_random, rumble.look.shake);
        rumble.length = between(_random, rumble.look.length);
        rumble.age = 0;
    }
    for (Dust &dust : _dust) {
        if (length(minus(originOf(dust.place), eye)) > dust.look.far * 2)
            continue;
        for (Mote &mote : dust.motes) {
            mote.age += seconds;
            mote.place = along(mote.place, mote.speed, seconds);
            const float away = maths::hypot(mote.place[0], mote.place[2]);
            if (mote.age >= mote.life || (dust.look.edgeEnd > 0 && away > dust.look.edgeEnd))
                renewMote(dust.look, mote);
        }
    }
    _sinceRays += seconds;
    for (Ray &ray : _rays)
        for (Beam &beam : ray.beams)
            if ((beam.age += seconds) >= beam.life)
                renewBeam(_kinds[ray.kind], beam);
}

void MapAir::shine(Light &light) const {
    if (_storm)
        _storm->shine(light);
}

std::vector<std::string> MapAir::sounds() const {
    std::vector<std::string> out;
    if (_storm && _storm->struck())
        out.push_back(_storm->struck() == 1 ? _storm->look().crack : _storm->look().next);
    for (const Rumble &rumble : _rumbles)
        if (rumble.age <= 0 && rumble.shake > 0)
            out.push_back(rumble.look.sound);
    return out;
}

float MapAir::shake() const {
    float most = 0;
    for (const Rumble &rumble : _rumbles)
        if (rumble.age < rumble.length)
            most = std::max(most, rumble.shake * (1 - rumble.age / rumble.length));
    return most;
}

bool MapAir::isSheltered(const gfx::Vec3 &place) const {
    return std::any_of(_shelters.begin(), _shelters.end(),
                       [&](const WorldRegion &region) { return region.contains(place); });
}

void MapAir::addClouds(const gfx::Vec3 &eye, const Facing &facing) {
    const FogClouds &look = *_look.clouds;
    const float middle = (look.near * look.near + look.far * look.far) / 2;
    const float half = (look.far * look.far - look.near * look.near) / 2;
    Sprite sprite;
    sprite.texture = _assets.texture(look.texture, _file);
    for (const Cloud &cloud : _clouds) {
        const auto nearest = [&](size_t axis, float speed) {
            const float place = cloud.place[axis] * kCloudSquare + speed * _seconds;
            return place + std::round((eye[axis] - place) / kCloudSquare) * kCloudSquare;
        };
        gfx::Vec3 at{nearest(0, look.speed[0]), 0, nearest(2, look.speed[1])};
        at[1] = _ground.height(at[0], at[2]) + look.height;
        // Thickest halfway, and gone at both ends (0x592b86).
        const gfx::Vec3 way = minus(at, eye);
        const float off = (dot(way, way) - middle) / half;
        if (off * off >= 1 || depthOf(at, eye, facing) < -look.size)
            continue;
        std::array<float, 4> color = look.color;
        color[3] *= 1 - off * off;
        sprite.setColor(color);
        setTurned(sprite, at, facing, (cloud.turn * 2 + cloud.way * look.turning * _seconds) * kPi, look.size / 2);
        _sprites.add(sprite);
    }
}

void MapAir::addDust(const Dust &dust, const gfx::Vec3 &eye, const Facing &facing) {
    constexpr float kNearFade = 100;
    constexpr float kFarFade = 200; // (0x4390d0)
    const DustLook &look = dust.look;
    const float depth = depthOf(originOf(dust.place), eye, facing);
    const float widest = std::max(std::abs(look.placeMin[0]), look.placeMax[0]) + look.size[1];
    if (depth < -widest || depth > look.far)
        return;
    float share = std::min((look.far - depth) / kFarFade, 1.0f);
    if (look.near > 0)
        share = std::min(share, std::max((depth - look.near) / kNearFade, 0.0f));
    if (share <= 0)
        return;
    Sprite sprite;
    sprite.texture = dust.texture;
    for (const Mote &mote : dust.motes) {
        float alpha = std::min(mote.age, look.alpha);
        if (const float left = mote.life - mote.age; left < 1)
            alpha *= std::max(left, 0.0f);
        if (look.edgeEnd > 0) {
            const float away = maths::hypot(mote.place[0], mote.place[2]);
            const float wide = std::max(look.edgeEnd - look.edge, 0.01f);
            alpha *= std::clamp((look.edgeEnd - away) / wide, 0.0f, 1.0f);
        }
        sprite.setColor({1, 1, 1, alpha * share});
        const gfx::Vec3 at =
            gfx::transformPoint(dust.place, {mote.place[0], mote.place[1] * look.heightScale, mote.place[2]});
        const float half = mote.size / 2;
        sprite.setCorners(at, times(facing.right, half), times(facing.up, half * look.heightScale));
        _sprites.add(sprite);
    }
}

void MapAir::addRay(const Ray &ray, float alpha, const gfx::Vec3 &eye) {
    constexpr float kGrows = 0.4f; // of its life; and as long to go
    const GodrayLook &look = *_look.godrays;
    const GodrayPlace &kind = _kinds[ray.kind];
    const gfx::Vec3 across = unit(cross(_rayWay, minus(ray.from, eye)), {1, 0, 0});
    const gfx::Vec3 deep = cross(_rayWay, across);
    const float end = std::min(ray.length / 3, kind.radius / 2);
    Sprite sprite;
    sprite.texture = _assets.texture(look.texture, _file);
    sprite.blend = SpriteBlend::kAdditive;
    for (const Beam &beam : ray.beams) {
        const float at = beam.age / beam.life;
        const float grown = std::clamp(std::min(at, 1 - at) / kGrows, 0.0f, 1.0f);
        const std::array<float, 4> full{kind.color[0], kind.color[1], kind.color[2], beam.alpha * grown * alpha};
        const std::array<float, 4> none{kind.color[0], kind.color[1], kind.color[2], 0};
        const float half = beam.width * (0.5f + grown / 2) / 2;
        const gfx::Vec3 from = along(along(ray.from, across, beam.aside[0]), deep, beam.aside[1]);
        const auto add = [&](float start, float stop, const std::array<float, 4> &first,
                             const std::array<float, 4> &last) {
            const gfx::Vec3 top = along(from, _rayWay, start);
            const gfx::Vec3 bottom = along(from, _rayWay, stop);
            const gfx::Vec3 side = times(across, half);
            sprite.corners = {minus(top, side), plus(top, side), minus(bottom, side), plus(bottom, side)};
            const float v0 = start * look.textureLong / look.longest;
            const float v1 = stop * look.textureLong / look.longest;
            sprite.uv = {{{0, v0}, {1, v0}, {0, v1}, {1, v1}}};
            sprite.colors = {first, last};
            _sprites.add(sprite);
        };
        add(0, end, none, full);
        add(end, ray.length - end, full, full);
        add(ray.length - end, ray.length, full, none);
    }
}

// As many as may be of those that are seen: the nearest, but those within 20
// metres of another only if there's room left (0x577667).
void MapAir::addRays(const gfx::Vec3 &eye, const Facing &facing) {
    const GodrayLook &look = *_look.godrays;
    constexpr float kCrowded = 20;
    std::vector<std::pair<float, Ray *>> seen;
    for (Ray &ray : _rays) {
        // By its end that's further ahead (0x576ea0).
        const gfx::Vec3 end = dot(_rayWay, facing.back) < 0 ? along(ray.from, _rayWay, ray.length) : ray.from;
        const float away = length(minus(end, eye));
        if (away < look.far && depthOf(end, eye, facing) > 0)
            seen.emplace_back(away, &ray);
    }
    std::stable_sort(seen.begin(), seen.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    std::vector<const Ray *> chosen;
    for (const bool crowded : {false, true})
        for (const auto &[away, ray] : seen) {
            if (chosen.size() >= size_t(std::max(look.most, 0)))
                break;
            const bool beside = std::any_of(chosen.begin(), chosen.end(), [&, ray = ray](const Ray *other) {
                return length(minus(other->from, ray->from)) < kCrowded;
            });
            if (beside == crowded && std::find(chosen.begin(), chosen.end(), ray) == chosen.end())
                chosen.push_back(ray);
        }
    const float step = std::exchange(_sinceRays, 0.0f);
    // Little of it is seen along its way (0x578224).
    const float with = std::abs(dot(_rayWay, facing.back));
    const float across = 1 - with * with * with * with;
    const gfx::Vec3 deep = unit(along(times(facing.back, -1), _rayWay, dot(_rayWay, facing.back)), {});
    const auto square = [](float value) { return value * value; };
    for (const auto &[away, ray] : seen) {
        const bool wanted = std::find(chosen.begin(), chosen.end(), ray) != chosen.end();
        ray->shown = std::clamp(ray->shown + (wanted ? step : -step), 0.0f, 1.0f);
        if (ray->shown <= 0)
            continue;
        float alpha = across * ray->shown;
        if (away > look.fade && look.far > look.fade)
            alpha *= (square(look.far) - square(away)) / (square(look.far) - square(look.fade));
        // It goes out as one walks into it (0x5781ff).
        alpha *= std::clamp(dot(minus(ray->from, eye), deep) / std::max(_kinds[ray->kind].radius, 0.01f), 0.0f, 1.0f);
        addRay(*ray, alpha, eye);
    }
}

// Seven of them in a V, each flapping in its own time.
void MapAir::addBirds(const Flock &flock) {
    constexpr int kBirds = 7;
    constexpr float kApart = 1.5f;
    constexpr float kFlaps = 8; // radians a second
    const gfx::Vec3 ahead = unit(flock.speed, {0, 0, 1});
    const gfx::Vec3 side = unit(cross({0, 1, 0}, ahead), {1, 0, 0});
    const float half = _birdSize / 2;
    Sprite wing;
    wing.texture = _assets.texture(_birds, _file);
    for (int i = 0; i < kBirds; ++i) {
        const auto row = float((i + 1) / 2);
        const float hand = i % 2 ? 1.0f : -1.0f;
        const gfx::Vec3 at = along(along(flock.place, ahead, -row * kApart), side, hand * row * kApart * 0.75f);
        const float flap = maths::sin((flock.age + float(i) * 0.37f) * kFlaps) * 0.7f;
        for (const float way : {1.0f, -1.0f}) {
            const gfx::Vec3 tip =
                along(along(at, side, way * maths::cos(flap) * _birdSize), {0, 1, 0}, maths::sin(flap) * _birdSize);
            wing.corners = {along(at, ahead, half), along(tip, ahead, half), along(at, ahead, -half),
                            along(tip, ahead, -half)};
            _sprites.add(wing);
        }
    }
}

void MapAir::drawFar(const gfx::Vec3 &eye, const Facing &facing, const Light &light) {
    if (_look.clouds)
        addClouds(eye, facing);
    for (const Dust &dust : _dust)
        addDust(dust, eye, facing);
    if (_look.godrays)
        addRays(eye, facing);
    if (_flock)
        addBirds(*_flock);
    if (_bolt) {
        const EffectBolt &type = *_look.skyBolt;
        Sprite sprite;
        sprite.texture = _assets.texture(type.texture, _file);
        sprite.blend = SpriteBlend::kAdditive;
        std::array<float, 4> color = type.color;
        color[3] *= 1 - _bolt->age / type.fadeTime;
        sprite.setColor(color);
        // The picture goes on from piece to piece, as long as it's wide.
        float down = 0;
        for (size_t i = 1; i < _bolt->points.size(); ++i) {
            const float next = down + length(minus(_bolt->points[i], _bolt->points[i - 1])) / type.width;
            sprite.setLine(_bolt->points[i - 1], _bolt->points[i], type.width, eye);
            sprite.uv = {{{0, down}, {1, down}, {0, next}, {1, next}}};
            down = next;
            _sprites.add(sprite);
        }
    }
    if (Error err = _sprites.draw(eye, light))
        _assets.report("air: " + err.message);
}

// A cube of rain, about its own middle.
std::vector<gfx::Vertex> MapAir::dropsOf(const Facing &facing) const {
    constexpr float kWide = 0.003f; // of a streak
    const RainLook &rain = *_look.rain;
    std::vector<gfx::Vertex> out;
    out.reserve(_drops.size() * 4);
    for (const Drop &drop : _drops) {
        const gfx::Vec3 at = times(minus(drop.place, {0.5f, 0.5f, 0.5f}), kCube);
        Sprite sprite;
        sprite.setColor({rain.color[0], rain.color[1], rain.color[2], drop.alpha});
        if (rain.streaks) {
            const gfx::Vec3 speed = plus(plus(_wind, {0, -rain.speed, 0}), times(drop.stray, rain.speedRange));
            const gfx::Vec3 side = times(unit(cross(speed, facing.back), facing.right), kWide / 2);
            const gfx::Vec3 end = along(at, speed, -rain.streak);
            sprite.corners = {minus(at, side), plus(at, side), minus(end, side), plus(end, side)};
        } else {
            setTurned(sprite, at, facing, drop.turn * 2 * kPi, rain.size * std::numbers::sqrt2_v<float>);
        }
        for (size_t i = 0; i < 4; ++i)
            out.push_back(sprite.corner(i));
    }
    return out;
}

void MapAir::drawRain(const gfx::Vec3 &eye, const Facing &facing, const Light &light) {
    if (!_look.rain || !_rain)
        return;
    const RainLook &rain = *_look.rain;
    if (Error err = _renderer.setMeshVertices(_rain, dropsOf(facing))) {
        _assets.report("rain: " + err.message);
        return;
    }
    gfx::Shading shading = light.shading();
    shading.vertexColors = gfx::Shading::VertexColors::kTint;
    shading.ambientTop = shading.ambientBottom = {1, 1, 1};
    shading.sun = {};
    gfx::DrawCall call;
    call.mesh = _rain;
    call.indexCount = uint32_t(_drops.size() * 6);
    call.texture = rain.streaks ? 0 : _assets.texture(rain.texture, _file);
    call.shading = &shading;
    call.state.src = gfx::Blend::kSrcAlpha;
    call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
    call.state.depthWrite = false;
    call.state.cull = gfx::Cull::kNone;
    const float corner = kCube * std::numbers::sqrt3_v<float> / 2;
    const int around = int(std::ceil(rain.range / kCube));
    const auto middle = [&](size_t axis, int step) {
        return (std::floor(eye[axis] / kCube) + float(step) + 0.5f) * kCube;
    };
    for (int x = -around; x <= around; ++x)
        for (int y = -around; y <= around; ++y)
            for (int z = -around; z <= around; ++z) {
                const gfx::Vec3 at{middle(0, x), middle(1, y), middle(2, z)};
                const float depth = depthOf(at, eye, facing);
                if (depth < -corner || depth > rain.range ||
                    std::abs(dot(minus(at, eye), facing.right)) > depth + corner * 2 || isSheltered(at))
                    continue;
                call.model = translated(at);
                _renderer.draw(call);
            }
}

} // namespace reluva::zero
