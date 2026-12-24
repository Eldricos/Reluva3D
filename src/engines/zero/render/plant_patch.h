// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/worlds.h"
#include "graphics/gfx3d.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** Which way a view looks: unit vectors in the world. */
struct Facing {
    gfx::Vec3 right{1, 0, 0};
    gfx::Vec3 up{0, 1, 0};
    gfx::Vec3 back{0, 0, 1}; ///< Towards the viewer.
};

/**
 * A patch of grass or a clump of leaves: cards with a picture on, turned to
 * the viewer, which classes of kind "grasspatch" and "leafpatch" describe
 * (docs/engines/zero/games/swbf/systems/plants.md).
 */
class PlantPatch {
public:
    /**
     * Makes the cards of a class, the same each time, lighter towards
     * `toSun`; false if it's of neither kind.
     */
    bool grow(const ObjectClass &type, const gfx::Vec3 &toSun);

    /** Its picture's name. */
    const std::string &texture() const { return _texture; }
    /**
     * How far off it's still seen, where it's placed or hung on something:
     * grass as its class says, leaves as far as the near scene goes, to
     * `sceneEnd`.
     */
    float distance(float sceneEnd) const;
    /** Where it begins to fade, seen from `distance` at most. */
    float fadeNear(float distance) const;
    /** No card reaches further than this from its place. */
    float radius() const { return _radius; }
    /** How many cards it has. */
    size_t size() const { return _cards.size(); }

    /**
     * Its cards as seen facing that way, `seconds` after some start: four
     * vertices each, about its place, the furthest card first.
     */
    std::vector<gfx::Vertex> cards(const Facing &facing, float seconds) const;
    /** The indices that go with cards(). */
    std::vector<uint32_t> indices() const;

private:
    struct Card {
        gfx::Vec3 place{};
        float width = 1;
        float height = 1;
        float phase = 0; // of its swing, in radians
        float shade = 1;
        uint8_t frame = 0; // which part of the picture
        bool flat = false; // lying down, not standing
        float upright = 1; // how much it stands as the view does, not away from it
        gfx::Vec3 way{};   // for one lying down: across it
    };

    void growGrass(const ObjectClass &type);
    void growLeaves(const ObjectClass &type, const gfx::Vec3 &toSun);
    void standGrass(const Card &card, size_t number, const Facing &facing, const gfx::Vec3 &away, float swing,
                    gfx::Vec3 (&corners)[4]) const;
    void layGrass(const Card &card, const gfx::Vec3 &away, float swing, gfx::Vec3 (&corners)[4]) const;
    void hangLeaf(const Card &card, size_t number, const Facing &facing, float swing, gfx::Vec3 (&corners)[4]) const;

    std::string _texture;
    std::vector<Card> _cards;
    bool _leaves = false;
    float _distance = 100;
    float _radius = 1;
    float _alpha = 0.5f;
    float _stretch = 1;     // how much taller leaves are than made
    float _swingSpeed = 0;  // radians a second
    float _swingAmount = 0; // of a card's width
    float _flatLean = 0.5f; // how far what lies down is tilted to the viewer
    bool _flatSwings = false;
    int _parts = 4; // pictures in the texture
};

} // namespace reluva::zero
