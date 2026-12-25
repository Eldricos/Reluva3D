// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/formats/level.h"
#include "engines/jedi/formats/model.h"
#include "engines/jedi/formats/objects.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/formats/sprite.h"
#include "engines/jedi/world/fixed_math.h"
#include "graphics/palette.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

class GameFiles;

/** A texture on a wall, a floor or a ceiling, and how many of its pixels it's moved by. */
struct Covering {
    int texture = -1; // in Scene::textures; -1 for none
    Fixed x = 0;
    Fixed y = 0;
};

/** One side of a wall, facing its own sector. */
struct SceneWall {
    /** What a wall that opens on another sector still has: the parts over and under the opening. */
    ///@{
    static constexpr int kHasTop = 1;
    static constexpr int kHasBottom = 2;
    ///@}

    /** In `flags`. */
    ///@{
    static constexpr int kFence = 1;      // the middle texture is drawn in the opening
    static constexpr int kBrightSign = 2; // the sign is in full light
    static constexpr int kFlipped = 4;    // its textures are left to right
    ///@}

    /** Its ends, in SceneSector::vertices, from the left as seen from its sector. */
    ///@{
    int left = 0;
    int right = 0;
    ///@}
    int next = -1;   // the sector it opens on; -1 for a solid wall
    int mirror = -1; // that sector's wall on the same line
    Covering middle;
    Covering top;
    Covering bottom;
    Covering sign;
    int flags = 0;
    int light = 0; // added to the sector's
    /** In the textures' pixels. */
    ///@{
    Fixed length = 0;
    Fixed middleHeight = 0;
    Fixed topHeight = 0;
    Fixed bottomHeight = 0;
    ///@}
    int parts = 0;
};

/** A room; heights grow downwards. */
struct SceneSector {
    int light = 0; // 0 to 31
    int flags = 0;
    Fixed floorHeight = 0;
    Fixed ceilingHeight = 0;
    Covering floor;   // moved by distances, not pixels
    Covering ceiling; // the same
    std::vector<Level::Vertex> vertices;
    std::vector<SceneWall> walls;
    std::vector<int> objects; // in Scene::objects, in the order they came in
};

/** A sprite's picture and its place about the object's foot, in the level's distances. */
struct SceneFrame {
    Fixed x = 0; // left of the object
    Fixed y = 0; // under it
    Fixed w = 0;
    Fixed h = 0;
    bool flipped = false;
    int cell = 0; // in SceneSprite::cells
};

/** A sprite of either kind; a still one has one action of one frame. */
struct SceneSprite {
    struct Action {
        int rate = 0; // frames a second
        /** Its frames, in SceneSprite::frames, for each side it's seen from. */
        std::array<std::vector<int>, Sprite::kViews> views;
    };
    std::vector<Action> actions;
    std::vector<SceneFrame> frames;
    std::vector<Picture> cells;
};

/** A model's parts in one, its texture places in pixels. */
struct SceneModel {
    struct Polygon {
        int corners = 0; // 3 or 4
        std::array<int, 4> vertices{};
        std::array<Fixed, 4> u{};
        std::array<Fixed, 4> v{};
        int texture = -1; // in SceneModel::textures
        int color = 0;
        Shading shading = Shading::kFlat;
        Vector3 normal; // a place 1 out from its second corner, on the side it's seen from
    };
    std::vector<Vector3> vertices;
    std::vector<Vector3> normals; // a place 1 out from each vertex, when lit by its corners
    std::vector<Polygon> polygons;
    std::vector<Bitmap> textures;
    bool dots = false; // only its vertices are drawn
    Fixed radius = 0;  // of its farthest vertex
    /** Drawn before all else in its sector, as a bridge or a grating is: one with "_" in its file's name. */
    bool isGround = false;
};

struct SceneObject {
    enum class Kind { kUnseen, kSprite, kFrame, kModel };

    Kind kind = Kind::kUnseen;
    int data = 0; // in the scene's list for its kind
    Vector3 place;
    int yaw = 0;
    int action = 0;
    int frame = 0;
    bool shines = false; // drawn in full light
    Matrix3 turn;        // a model's
    int sector = -1;
};

/**
 * A level as it is drawn: its shape, what stands in it, and the pictures
 * they need (docs/engines/jedi/games/darkforces/systems/drawing.md).
 */
struct Scene {
    /** Where a player starts. */
    struct Start {
        Vector3 place;
        int yaw = 0;
        int sector = -1;
    };

    std::vector<Bitmap> textures; // one that's missing has no parts
    std::vector<SceneSector> sectors;
    std::vector<SceneSprite> sprites;
    std::vector<SceneSprite> frames; // of .fme files
    std::vector<SceneModel> models;
    std::vector<SceneObject> objects;
    Palette palette;
    Colormap colormap;
    Fixed parallaxX = 0;
    Fixed parallaxY = 0;
    Start start;

    /** Works out what depends on a sector's heights, for its walls and those facing them (0x5a834, 0x5a888). */
    void setHeights(int sector, Fixed floor, Fixed ceiling);
    /** Which sector a place is in, the smallest if they overlap (0x5a044); -1 for none. */
    int sectorAt(const Vector3 &place) const;
    /** Puts an object in a sector's list, taking it out of the one it's in; -1 for none. */
    void moveObject(int object, int sector);

private:
    void measureWall(SceneWall &wall, const SceneSector &own) const;
};

/**
 * Loads a level and what its .o places in it, by the name JEDI.LVL has for
 * it. What its .inf and the objects' logics do isn't done.
 * @param difficulty 1 to 3, as an agent's.
 */
Error loadScene(const GameFiles &files, const std::string &level, int difficulty, Scene &out);

/** For loadScene: each made from the file as it was read. */
///@{
SceneSprite toSceneSprite(const Sprite &sprite);
SceneSprite toSceneSprite(const StillSprite &sprite);
/** @param textures The model's, in its order. */
SceneModel toSceneModel(const Model &model, std::vector<Bitmap> textures);
///@}

} // namespace reluva::jedi
