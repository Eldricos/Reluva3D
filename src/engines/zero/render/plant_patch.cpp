// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/plant_patch.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/random.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace reluva::zero {

namespace {

constexpr int kMostCards = 1000;

// The program's own random numbers, so that leaves come where they do in it:
// a number takes two steps, the first giving its low bits (0x447eae).
class PatchRandom {
public:
    using result_type = uint32_t;
    static constexpr uint32_t min() { return 0; }
    static constexpr uint32_t max() { return (1u << 23) - 1; }

    explicit PatchRandom(uint32_t seed) : _state(seed ^ 0xc71c2830u) {
        step();
        step();
    }
    uint32_t operator()() {
        const uint32_t low = step() >> 16;
        const uint32_t high = step() & 0xffff0000u;
        return (high | low) >> 9;
    }

private:
    uint32_t step() { return _state = _state * 0x19660du + 0x3c6ef35fu; }

    uint32_t _state;
};

// A setting's numbers; those it doesn't have stay as given.
template<size_t N>
std::array<float, N> numbers(const ObjectClass &type, const char *property, std::array<float, N> usual) {
    const std::string text = type.value(property);
    const char *at = text.c_str();
    for (float &v : usual) {
        char *end = nullptr;
        const float read = std::strtof(at, &end);
        if (end == at || !std::isfinite(read))
            break;
        v = read;
        at = end;
    }
    return usual;
}

float number(const ObjectClass &type, const char *property, float usual) {
    return numbers<1>(type, property, {usual})[0];
}

int whole(const ObjectClass &type, const char *property, int usual, int most) {
    return int(std::clamp(number(type, property, float(usual)), 0.0f, float(most)));
}

float dot(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

gfx::Vec3 cross(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

gfx::Vec3 sum(const gfx::Vec3 &a, const gfx::Vec3 &b, float times) {
    return {a[0] + b[0] * times, a[1] + b[1] * times, a[2] + b[2] * times};
}

gfx::Vec3 times(const gfx::Vec3 &a, float by) {
    return {a[0] * by, a[1] * by, a[2] * by};
}

gfx::Vec3 unit(const gfx::Vec3 &a) {
    const float length = std::sqrt(dot(a, a));
    return length > 0 ? times(a, 1 / length) : gfx::Vec3{0, 1, 0};
}

// Ten ways a card may be turned, by its number: some of `back` in `right`,
// more or less to either side.
float turnOf(size_t number) {
    const size_t n = number % 10;
    return float(n % 5) * (n % 2 ? -1.0f : 1.0f);
}

// The part of the picture on a card: left, top, right and bottom.
std::array<float, 4> pictureOf(int parts, uint8_t frame) {
    const float column = float(frame % 2);
    if (parts == 4) {
        const float row = float(frame / 2 % 2);
        // From the bottom left on (0x696b78).
        return {column / 2, (1 - row) / 2, (column + 1) / 2, (2 - row) / 2};
    }
    if (parts == 6) {
        // Four standing along the top; two lying below, upside down.
        if (frame < 4)
            return {float(frame) / 4, 0, float(frame + 1) / 4, 0.5f};
        return {column / 2, 1, (column + 1) / 2, 0.5f};
    }
    return {column, 0, 1 - column, 1}; // the whole of it, every other one mirrored
}

// A vine: a stem of leaves that climbs, then splits in two (0x446f00).
struct Vine {
    std::array<float, 2> spread; // along x and z
    float smallest;
    float largest;
    std::vector<std::pair<gfx::Vec3, float>> leaves{}; // places and sizes

    static constexpr float kStep = 0.6f; // between leaves, of their size
    static constexpr float kClimb = 0.2f;
    static constexpr int kShortest = 2; // leaves in a stem
    static constexpr int kLongest = 4;

    // Any number between -1 and 1, seldom near them.
    static float either(PatchRandom &generator) {
        const float a = random::unit(generator);
        const float b = random::unit(generator);
        return a - b;
    }

    float add(const gfx::Vec3 &at, int left, PatchRandom &generator) {
        const float size = random::between(generator, smallest, largest) * std::min(1.0f, float(left) / 4);
        leaves.emplace_back(at, size);
        return size;
    }

    // `left` leaves, this one included.
    void climb(gfx::Vec3 at, gfx::Vec3 way, int left, PatchRandom &generator) {
        if (left <= 0)
            return;
        float size = add(at, left--, generator);
        const float length = random::between(generator, float(kShortest), float(kLongest));
        for (int stem = int(length); stem > 0 && left > 0; --stem) {
            const float z = either(generator) * spread[1] / 2;
            const float x = either(generator) * spread[0] / 2;
            way = unit({way[0] + x, way[1] + kClimb, way[2] + z});
            at = sum(at, way, size * kStep);
            size = add(at, left--, generator);
        }
        if (left <= 0)
            return;
        constexpr float kTurns = 0.8f;
        int first = 0;
        for (int branch = 0; branch < 2; ++branch) {
            const float z = either(generator) * spread[1];
            const float x = either(generator) * spread[0];
            const gfx::Vec3 turned = unit(sum(times(way, 1 - kTurns), {x, 0, z}, kTurns));
            if (branch == 0)
                first = int((0.25f + random::unit(generator) / 2) * float(left));
            climb(sum(at, turned, size * kStep), turned, branch ? left - first : first, generator);
        }
    }
};

} // namespace

bool PlantPatch::grow(const ObjectClass &type, const gfx::Vec3 &toSun) {
    *this = {};
    const std::string kind = fs::toLower(type.base);
    _leaves = kind == "leafpatch";
    if (!_leaves && kind != "grasspatch")
        return false;
    _texture = type.value("Texture");
    if (_texture.empty())
        _texture = "grass";
    _alpha = std::clamp(number(type, "Alpha", 0.5f), 0.0f, 1.0f);
    _distance = number(type, "MaxDistance", 100);
    _parts = whole(type, "NumParts", 4, 100);
    if (_leaves)
        growLeaves(type, toSun);
    else
        growGrass(type);
    _radius = 0;
    for (const Card &card : _cards) {
        const gfx::Vec3 at{card.place[0], card.place[1] * _stretch, card.place[2]};
        const float size = std::max(card.width, card.height * _stretch);
        _radius = std::max(_radius, std::sqrt(dot(at, at)) + size * 2);
    }
    return true;
}

// (0x4438c0)
void PlantPatch::growGrass(const ObjectClass &type) {
    const int count = whole(type, "NumParticles", 50, kMostCards);
    const float smallest = number(type, "MinSize", 10);
    const float largest = number(type, "MaxSize", 15);
    const float raised = number(type, "YOffset", 0);
    const float darkest = number(type, "DarknessMin", 1);
    const float lightest = number(type, "DarknessMax", 1);
    const std::array<float, 2> box = numbers<2>(type, "BoxSize", {-1, -1});
    const float inner = number(type, "RadiusFadeMin", -1);
    const float outer = number(type, "RadiusFadeMax", -1);
    const std::array<float, 2> flatHeight = numbers<2>(type, "FlatHeight", {0.2f, 0.2f});
    const float flatSize = number(type, "FlatSizeMultiplier", 2);
    const float skinny = number(type, "SkinnyFactor", 0.3f);
    const int flatCount = whole(type, "FlatCount", 6, kMostCards);
    _flatLean = number(type, "FlatFaceFactor", 0.5f);
    _flatSwings = !type.value("FlatGrassSwing").empty();
    _swingSpeed = 0.8f;   // (0x6d6f60)
    _swingAmount = 0.08f; // (0x696dd8)

    PatchRandom generator{uint32_t(count)};
    for (int i = 0; i < count; ++i) {
        Card card;
        float middle = 1; // 1 near the middle, down to 0 at the rim
        if (box[0] > 0 || box[1] > 0) {
            card.place[2] = (random::unit(generator) - 0.5f) * box[1];
            card.place[0] = (random::unit(generator) - 0.5f) * box[0];
        } else if (outer > 0) {
            float away = outer;
            while (!(away < outer)) {
                card.place[2] = random::between(generator, -outer, outer);
                card.place[0] = random::between(generator, -outer, outer);
                away = std::sqrt(dot(card.place, card.place));
            }
            if (away > inner)
                middle = 1 - (away - inner) / (outer - inner);
        }
        const float size = random::between(generator, smallest, largest);
        card.shade = random::between(generator, darkest, lightest);
        card.phase = random::unit(generator) * 10;
        card.place[1] = raised;
        if (_parts != 3 && _parts <= 4) {
            card.frame = uint8_t(i % 4);
            card.width = size * 1.1f;
            card.height = size * 0.9f;
            // Sunk in the ground towards the rim, so that it ends in short grass.
            card.place[1] -= (1 - middle) * smallest / 2;
            _cards.push_back(card);
            continue;
        }
        if (_parts == 3) {
            card.frame = uint8_t(std::min(i % (flatCount + 2), 2));
            card.flat = card.frame == 2;
        } else {
            int frame = i % (flatCount + 4);
            while (frame > 5)
                frame -= 2;
            card.frame = uint8_t(frame);
            card.flat = frame > 3;
        }
        if (card.flat) {
            card.width = card.height = size * flatSize;
            const float above = random::unit(generator);
            card.place[1] += (flatHeight[0] + above * (1 - middle) * (flatHeight[1] - flatHeight[0])) * smallest;
            const float x = random::unit(generator) - 0.5f;
            const float z = random::unit(generator) - 0.5f;
            card.way = unit({x, 0, z});
            card.way[1] = (random::unit(generator) - 0.5f) * 0.3f;
            card.way = unit(card.way);
        } else {
            card.width = size * skinny;
            card.height = size;
            card.upright = random::between(generator, 0.8f, 1.0f);
        }
        _cards.push_back(card);
    }
}

// (0x447d30)
void PlantPatch::growLeaves(const ObjectClass &type, const gfx::Vec3 &toSun) {
    const int count = whole(type, "NumParticles", 50, kMostCards);
    const float smallest = number(type, "MinSize", 10);
    const float largest = number(type, "MaxSize", 15);
    const float darkest = number(type, "DarknessMin", 1);
    const float lightest = number(type, "DarknessMax", 1);
    const float radius = number(type, "Radius", 5);
    const float height = number(type, "Height", 5);
    const float cone = number(type, "ConeHeight", 0);
    const gfx::Vec3 offset = numbers<3>(type, "Offset", {0, 0, 0});
    const gfx::Vec3 box = numbers<3>(type, "BoxSize", {0, 0, 0});
    const bool inBox = !type.value("BoxSize").empty();
    const bool vine = !type.value("Vine").empty();
    if (_parts != 4)
        _parts = 1;
    _stretch = number(type, "HeightScale", 1);
    if (!(_stretch > 0))
        _stretch = 1;
    _swingSpeed = number(type, "WiggleSpeed", 1.2f);
    _swingAmount = number(type, "WiggleAmount", 0.11f);

    PatchRandom generator{uint32_t(std::strtoull(type.value("Seed").c_str(), nullptr, 10))};
    Vine stems{numbers<2>(type, "Vine", {1, 0}), smallest, largest};
    if (vine)
        stems.climb({0, 0, 0}, {0, 1, 0}, count, generator);
    size_t tried = 0;
    for (int i = 0; i < count; ++i) {
        Card card;
        if (vine) {
            card.place = stems.leaves[size_t(i)].first;
            card.width = stems.leaves[size_t(i)].second;
        } else if (inBox) {
            card.place[2] = (random::unit(generator) - 0.5f) * box[2];
            card.place[1] = (random::unit(generator) - 0.5f) * box[1];
            card.place[0] = (random::unit(generator) - 0.5f) * box[0];
        } else {
            // In the upper half of a ball, a quarter of it at a time.
            constexpr float kWider = 1.5f;
            do {
                const size_t quarter = tried++ % 4;
                const float z = random::unit(generator) * radius * kWider;
                const float y = random::unit(generator) * radius;
                const float x = random::unit(generator) * radius * kWider;
                card.place = {quarter < 2 ? -x : x, y, quarter == 1 || quarter == 2 ? -z : z};
            } while (dot(card.place, card.place) > radius * radius);
            if (radius > 0)
                card.place[1] *= height / radius / _stretch;
            if (cone > 0 && card.place[1] > height - cone) {
                const float narrower = (height - card.place[1]) / cone;
                card.place[0] *= narrower;
                card.place[2] *= narrower;
            }
        }
        if (!vine)
            card.width = random::between(generator, smallest, largest);
        card.height = card.width;
        const float shade = darkest + random::unit(generator) * (lightest - darkest) / 2;
        // Lighter on the sun's side.
        card.shade = shade + (lightest - darkest) / 2 * dot(unit(card.place), toSun);
        card.phase = random::unit(generator) * 100;
        card.frame = uint8_t(i % 4);
        card.place = {card.place[0] + offset[0], card.place[1] + offset[1] / _stretch, card.place[2] + offset[2]};
        _cards.push_back(card);
    }
}

float PlantPatch::distance(float sceneEnd) const {
    // (0x4468b9, 0x443888)
    return _leaves ? sceneEnd : _distance;
}

float PlantPatch::fadeNear(float distance) const {
    // (0x528090, 0x5266a0)
    return _leaves ? distance * 0.6f : std::max(0.0f, distance - 20);
}

// Corners go from the top left to the top right, then the bottom's.
void PlantPatch::standGrass(const Card &card, size_t number, const Facing &facing, const gfx::Vec3 &away, float swing,
                            gfx::Vec3 (&corners)[4]) const {
    const float turn = turnOf(number) * 0.05f;
    const gfx::Vec3 side = times(sum(times(facing.right, 1 - std::abs(turn)), facing.back, turn), card.width * 1.1f);
    // Upright, but for a part of the view's own tilt.
    const gfx::Vec3 straight = unit(sum({0, 1, 0}, facing.back, -0.7f * facing.back[1]));
    const gfx::Vec3 up = times(sum(times(away, 1 - card.upright), straight, card.upright), card.height);
    const gfx::Vec3 top = sum(card.place, up, 1);
    corners[0] = sum(top, side, swing * _swingAmount - 0.5f);
    corners[1] = sum(corners[0], side, 1);
    corners[2] = sum(card.place, side, -0.5f);
    corners[3] = sum(corners[2], side, 1);
}

void PlantPatch::layGrass(const Card &card, const gfx::Vec3 &away, float swing, gfx::Vec3 (&corners)[4]) const {
    const float lean = _flatLean + (_flatSwings ? swing * 0.02f : 0);
    const gfx::Vec3 up = sum({0, 1, 0}, away, -lean);
    gfx::Vec3 side = cross(card.way, up);
    side[1] += card.way[1];
    side = unit(side);
    const gfx::Vec3 along = times(unit(cross(side, up)), card.height / 2);
    side = times(side, card.width);
    corners[0] = sum(sum(card.place, along, 1), side, -0.5f);
    corners[1] = sum(corners[0], side, 1);
    corners[2] = sum(sum(card.place, along, -1), side, -0.5f);
    corners[3] = sum(corners[2], side, 1);
}

void PlantPatch::hangLeaf(const Card &card, size_t number, const Facing &facing, float swing,
                          gfx::Vec3 (&corners)[4]) const {
    const gfx::Vec3 side = times(unit(sum(facing.right, facing.back, turnOf(number) * 0.3f)), card.width);
    const gfx::Vec3 up = times(facing.up, card.height / 2);
    const gfx::Vec3 place = sum(card.place, facing.back, 0.1f);
    corners[0] = sum(sum(place, up, 1), side, swing * _swingAmount - 0.5f);
    corners[1] = sum(corners[0], side, 1);
    corners[2] = sum(sum(place, up, -1), side, -0.5f);
    corners[3] = sum(corners[2], side, 1);
}

std::vector<gfx::Vertex> PlantPatch::cards(const Facing &facing, float seconds) const {
    std::vector<std::pair<float, size_t>> order;
    for (size_t i = 0; i < _cards.size(); ++i)
        order.emplace_back(dot(_cards[i].place, facing.back), i);
    std::stable_sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });

    const gfx::Vec3 level{-facing.back[0], 0, -facing.back[2]};
    const gfx::Vec3 away = dot(level, level) > 0 ? unit(level) : gfx::Vec3{1, 0, 0};
    std::vector<gfx::Vertex> out;
    out.reserve(_cards.size() * 4);
    for (const auto &[depth, number] : order) {
        const Card &card = _cards[number];
        const float speed = _leaves ? _swingSpeed : _swingSpeed * (1 + float(number % 5) * 0.2f);
        const float swing = maths::sin(card.phase + speed * seconds);
        gfx::Vec3 corners[4];
        if (_leaves)
            hangLeaf(card, number, facing, swing, corners);
        else if (card.flat)
            layGrass(card, away, swing, corners);
        else
            standGrass(card, number, facing, away, swing, corners);

        std::array<float, 4> picture = pictureOf(_parts, card.frame);
        if (!_leaves && card.place[1] < 0) {
            // What's sunk in the ground is cut off, picture and all.
            const float hidden = std::min(1.0f, -card.place[1] / card.width);
            for (size_t i = 0; i < 2; ++i)
                corners[2 + i] = sum(times(corners[2 + i], 1 - hidden), corners[i], hidden);
            picture[3] += (picture[1] - picture[3]) * hidden;
        }
        for (size_t i = 0; i < 4; ++i) {
            gfx::Vertex v{};
            corners[i][1] *= _stretch;
            std::copy(corners[i].begin(), corners[i].end(), v.pos);
            v.normal[1] = 1;
            v.uv[0] = picture[i % 2 * 2];
            v.uv[1] = picture[i / 2 * 2 + 1];
            const float shade = std::clamp(card.shade, 0.0f, 1.0f);
            std::fill_n(v.color, 3, uint8_t(shade * 255));
            v.color[3] = uint8_t(_alpha * 255);
            out.push_back(v);
        }
    }
    return out;
}

std::vector<uint32_t> PlantPatch::indices() const {
    std::vector<uint32_t> out;
    for (uint32_t i = 0; i < uint32_t(_cards.size()) * 4; i += 4)
        out.insert(out.end(), {i, i + 2, i + 1, i + 1, i + 2, i + 3});
    return out;
}

} // namespace reluva::zero
