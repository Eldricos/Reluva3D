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
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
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

    /** In the first of `flags`: how it's drawn. */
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
    int signFrame = 0; // a switch's picture
    std::array<int, 3> flags{};
    Fixed light = 0; // added to the sector's
    /** From its left end to its right one: a direction 1 long, a distance, and an angle. */
    ///@{
    Fixed directionX = 0;
    Fixed directionZ = 0;
    Fixed span = 0;
    int angle = 0;
    ///@}
    Level::Vertex home; // where its left end was at first, for what turns it
    /** In the textures' pixels; the length stays what it was at first when the wall changes. */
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
    std::string name;
    Fixed light = 0; // up to 31 whole ones; machines may take it past either end
    std::array<int, 3> flags{};
    int layer = 0; // the map's
    Fixed floorHeight = 0;
    Fixed ceilingHeight = 0;
    Fixed secondHeight = 0; // how far under the floor water goes, or how far over it a walkway is, below 0
    Covering floor;         // moved by distances, not pixels
    Covering ceiling;       // the same
    std::vector<Level::Vertex> vertices;
    std::vector<SceneWall> walls;
    std::vector<int> objects; // in Scene::objects, by their spots

    /** Where what stands or flies in it is stopped: a pit is 100 deeper than it's drawn, an open sky 100 higher. */
    ///@{
    Fixed solidFloor() const;
    Fixed solidCeiling() const;
    ///@}
    /** Whether a place is in it as seen from above, or on a wall of it. */
    bool has(const Level::Vertex &place) const;
    /** Its walkway, the bottom of its water, or else its floor (0x5ab0a). */
    Fixed footing() const;

    struct Gap {
        Fixed floor;
        Fixed ceiling;
    };
    /** What's under and over a place at a height: a walkway is the one or the other (0x5b9dc). */
    Gap gapAt(Fixed y) const;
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
    /** The room an object with it takes, if it doesn't say: half as wide as the first picture, and as high. */
    ///@{
    Fixed radius = 0;
    Fixed height = 0;
    ///@}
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

    /** In `type`, as in the game: what others know it by. */
    ///@{
    static constexpr uint32_t kEnemy = 0x1;
    static constexpr uint32_t kShot = 0x8;
    static constexpr uint32_t kGoesByPath = 0x40;
    static constexpr uint32_t kItem = 0x80;
    static constexpr uint32_t kRemains = 0x200; // of an enemy
    static constexpr uint32_t kScenery = 0x100;
    static constexpr uint32_t kLasting = 0x4000;  // a body that generators don't take away
    static constexpr uint32_t kGenerator = 0x400; // where enemies come from, itself unseen
    static constexpr uint32_t kMine = 0x2800;
    static constexpr uint32_t kMineOnly = 0x2000; // the part of it that nothing else has
    static constexpr uint32_t kThrownMine = 0x10000;
    static constexpr uint32_t kFlier = 0x1000;
    static constexpr uint32_t kSmart = 0x800; // one that opens doors
    static constexpr uint32_t kPlayer = 0x80000000;
    ///@}

    Kind kind = Kind::kUnseen;
    int data = 0; // in the scene's list for its kind
    Vector3 place;
    int yaw = 0;
    int pitch = 0; // this and roll are a model's
    int roll = 0;
    int action = 0;
    int frame = 0;
    bool shines = false;   // drawn in full light
    bool isHidden = false; // under water, say
    Matrix3 turn;          // a model's
    int sector = -1;
    int spot = 0; // in the sector's list: the first one free when it came in, which another may have left
    uint32_t type = 0;
    bool carried = true; // moves along with what it's on; if not, it has a Drifter
    bool falls = false;  // of a Drifter
    bool lasts = false;  // an item or a shot that machines can't crush
    /** The room it takes: half its width, and up from its place, or down below 0. Without a radius it stops nobody. */
    ///@{
    Fixed radius = 0;
    Fixed height = 0;
    ///@}
    std::string logic; // the last its settings name, but for its item's
    std::string item;  // which one it is, by its logic's name
    int itemKind = -1; // the same by the game's own number, for one that a level didn't have
    bool isAnimated = false;
    bool isBoss = false; // the mission's machines are told of its death
    /** How fast it turns by itself, in angle units a second: its pitch, yaw and roll. */
    std::array<int, 3> spin{};
    bool isTarget = false; // the player's shots turn a little towards it
};

/** What an object looks like: its kind, and which of that kind's in the scene. */
/** The way an object goes, by the .vue files its settings name. */
struct ScenePath {
    struct Step {
        bool isStart = false; // of a file, which has no place
        Matrix3 turn{};
        Vector3 place{};
    };
    int object = -1;    // in Scene::objects
    int period = 9;     // ticks to a step
    bool waits = false; // at each file's start till it's told to go
    std::vector<Step> steps{};
};

/** Where enemies come from, by its object's settings (0x33af4); times are in seconds. */
struct SceneSource {
    std::string logic; // theirs
    uint32_t type = 0;
    SceneObject::Kind kind = SceneObject::Kind::kUnseen;
    int data = 0;
    bool isOn = true; // or not until a machine says so
    int delay = 0;
    std::optional<int> interval;
    int mostAlive = 4;
    Fixed nearest = 60 * kOne; // to the player
    Fixed farthest = 200 * kOne;
    int count = -1;             // in all; below 0 for no end of them
    std::optional<int> wanders; // how long they are awake at first; below 0 for ever
};

struct Look {
    SceneObject::Kind kind = SceneObject::Kind::kUnseen;
    int data = 0;
};

/**
 * A level as it is drawn: its shape, what stands in it, and the pictures
 * they need (docs/engines/jedi/games/darkforces/systems/drawing.md).
 */
struct Scene {
    /** Where a player starts, or starts again. */
    struct Start {
        Vector3 place;
        int yaw = 0;
        int sector = -1;
        int object = -1; // the player's own, in Scene::objects
    };

    std::vector<Bitmap> textures; // one that's missing has no parts
    std::vector<SceneSector> sectors;
    std::vector<SceneSprite> sprites;
    std::vector<SceneSprite> frames; // of .fme files
    std::vector<SceneModel> models;
    /** A place in it is free, and unseen, once its object is gone. That adding one moves no other counts. */
    std::deque<SceneObject> objects;
    /** What can come into it in play, by the file's name in capitals. */
    std::map<std::string, Look, std::less<>> looks;
    Palette palette;
    Colormap colormap;
    Fixed parallaxX = 0;
    Fixed parallaxY = 0;
    Start start;
    std::vector<ScenePath> paths;
    std::map<int, SceneSource> sources; // by their objects
    int firstSound = -1;                // the object after the first place of a sound; -1 for no such place
    /** What the game does in one mission each, by the level's name (0x29a10, 0x29a99). */
    ///@{
    bool takesGear = false; // the player's weapons and gear, till the pile of them is found
    int glow = 0;           // the light that the player always has about them
    ///@}
    std::vector<Start> safePlaces; // where a player who dies goes on from

    /** Works out what depends on a sector's heights, for its walls and those facing them (0x5a834, 0x5a888). */
    void setHeights(int sector, Fixed floor, Fixed ceiling);
    /** Moves the left end of a wall, which is the right end of the one before it (0x57480). */
    void moveWall(int sector, int wall, const Level::Vertex &to);
    /** Which sector a place is in, the smallest if they overlap (0x5a044); -1 for none. */
    int sectorAt(const Vector3 &place) const;
    /** The same as seen from above, whatever the height (0x5a35c). */
    int sectorAt(const Level::Vertex &place) const;
    /** Puts an object in a sector's list, taking it out of the one it's in; -1 for none. */
    void moveObject(int object, int sector);
    /** Puts one in the scene, in no sector yet. @return Its place in `objects`. */
    int addObject(SceneObject object);
    /** Takes one out for good. */
    void removeObject(int object);
    /** What a file's looks are; unseen if it's not among them. */
    Look lookOf(std::string_view file) const;
    /** Gives an object a look, and the room such a one takes. */
    void dress(SceneObject &object, const Look &look) const;
    /** Null for an object that's no sprite. */
    const SceneSprite *spriteOf(const SceneObject &object) const;

    /** Works out a wall's direction, span and angle from its ends (0x57d3c, 0x8a10a). */
    static void measureSpan(SceneWall &wall, const SceneSector &own, bool isMoved);

private:
    int smallestSector(const Level::Vertex &place, const std::function<bool(const SceneSector &)> &counts) const;

    std::vector<int> _freeObjects;

    void measureWall(SceneWall &wall, const SceneSector &own) const;
};

/**
 * Loads a level and what its .o places in it, by the name JEDI.LVL has for
 * it. What its .inf does is for Machinery.
 * @param difficulty 1 to 3, as an agent's.
 */
Error loadScene(const GameFiles &files, const std::string &level, int difficulty, Scene &out);

/** Loads a level as it's played, and what it does. */
Error loadMission(const GameFiles &files, const std::string &level, int difficulty, Scene &scene, LevelScript &script);

/** For loadScene: each made from the file as it was read. */
///@{
SceneSprite toSceneSprite(const Sprite &sprite);
SceneSprite toSceneSprite(const StillSprite &sprite);
/** @param textures The model's, in its order. */
SceneModel toSceneModel(const Model &model, std::vector<Bitmap> textures);
///@}

} // namespace reluva::jedi
