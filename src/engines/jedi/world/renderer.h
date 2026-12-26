// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/world/collision.h"
#include "engines/jedi/world/scene.h"
#include "engines/jedi/world/view.h"
#include "engines/jedi/world/wall_pieces.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::jedi {

struct PolygonCorner;
struct PolygonLook;

/** The camera in the eyes of a player at the start of a level. */
Camera cameraAtStart(const Scene &scene);

/**
 * Draws a level as the original does, at 320 by 200 in the level's palette:
 * a sector's walls, sky, floor and ceiling, then the sectors seen through
 * its openings, then what stands in it
 * (docs/engines/jedi/games/darkforces/systems/drawing.md).
 */
class SceneRenderer {
public:
    explicit SceneRenderer(const Scene &scene) : _scene(scene) {}

    /** Which part of the screen it draws on from here on. */
    void setFrame(const Frame &frame) { _frame = frame; }
    const Frame &frame() const { return _frame; }
    /** 1 keeps every column of a picture; 2 every other one, made as wide as two; and so on. */
    void setColumnStep(int step) { _columnStep = step; }
    /** How plainly models are coloured in, from 0, as they are, to 3, with neither textures nor shades by corner. */
    void setModelPlainness(int plainness) { _modelPlainness = plainness; }

    /** Draws on a screen of kScreenWidth by kScreenHeight, leaving what is outside its part. */
    void draw(const Camera &camera, Surface &screen);
    /** Draws a picture over the last one, by the light at a distance in it; colour 0 is see-through. */
    void drawInFront(const Picture &picture, int x, int y, Fixed distance);
    /** Widens the columns that are kept, which comes last. */
    void widenColumns();

    /** What was in the last picture: every wall, by sectors, and the first objects. */
    ///@{
    const std::vector<WallPlace> &drawnWalls() const { return _drawnWalls; }
    const std::vector<int> &drawnObjects() const { return _drawnObjects; }
    ///@}

private:
    using Row = std::array<int, kScreenWidth>;
    using Depths = std::array<Fixed, kScreenWidth>;

    /** A line's row at the left of a piece of wall, and how much it changes by column. */
    struct Line {
        Fixed y = 0;
        Fixed slope = 0;

        Fixed at(int column) const { return add(y, Fixed(uint32_t(slope) * uint32_t(column))); }
        Line moved(Fixed by) const { return {add(y, by), slope}; }
    };

    /** The same line's row at both ends of the whole piece. */
    struct Ends {
        Fixed left = 0;
        Fixed right = 0;
    };

    /** Where a piece of wall stops the ceiling and the floor, or what is seen through it. */
    struct Edge {
        int left = 0;
        int right = 0;
        Line top;
        Line bottom;
        /** The first and last rows each line touches. */
        ///@{
        int topLeast = 0;
        int topMost = 0;
        int bottomLeast = 0;
        int bottomMost = 0;
        ///@}
    };

    struct Doorway {
        WallPiece piece;
        Edge edge;
    };

    /** What a sector is drawn through: the whole screen, or an opening in another's wall. */
    struct Window {
        int sector = 0;
        int previous = -1; // the sector it's seen from
        int left = 0;
        int right = 0;
        Fixed depth = 0;
        /** The rows it touches, and those it has in every column. */
        ///@{
        int top = 0;
        int bottom = 0;
        int topMost = 0;
        int bottomLeast = 0;
        ///@}
        /** The last row a ceiling can be in, and the first of a floor. */
        ///@{
        int lastCeiling = 0;
        int firstFloor = 0;
        ///@}
        /** The columns a sprite can be in: also those of the openings beside this one. */
        ///@{
        int spriteLeft = 0;
        int spriteRight = 0;
        ///@}
        /** Its rows in each column, and those of the window before it. */
        ///@{
        const Row *tops = nullptr;
        const Row *bottoms = nullptr;
        const Row *outerTops = nullptr;
        const Row *outerBottoms = nullptr;
        ///@}
    };

    /** How dark a sector is, for what's in it. */
    struct Light {
        int own = 0;
        int least = 0;
    };

    /** What is kept for every window that others are seen through. */
    struct Layer {
        Row tops{};
        Row bottoms{};
        Depths depths{};
    };

    /** A sector as it is in this picture, however often it's seen. */
    struct Seen {
        bool fitted = false;
        bool drawn = false;
        std::vector<WallPiece> walls;
    };

    /** A column of a texture, and how it goes by rows from the bottom up. */
    struct Column {
        const uint8_t *pixels = nullptr;
        int height = 0;
        bool repeats = true; // when its height is a power of 2
        Fixed v = 0;
        Fixed step = 0;
        bool seeThrough = false; // colour 0 isn't drawn
    };

    /** A column of a wall: how far it is, and where on the texture. */
    struct Hit {
        Fixed z = 0;
        Fixed u = 0;
    };

    /** The part of a wall over, under or in place of an opening. */
    struct Part {
        const Covering &covering;
        Fixed height;
        Line top;
        Line bottom;
        bool hasSign;
    };

    enum class Flat { kCeiling, kFloor };

    /** Where a flat's texture is and how it's turned. */
    struct FlatPlane {
        const Bitmap::Part *texture = nullptr;
        Fixed height = 0; // under the camera
        Fixed x = 0;
        Fixed z = 0;
        bool seeThrough = false; // colour 0 isn't drawn
    };

    Window wholeWindow() const;
    void drawSector();
    void fitWalls(const SceneSector &sector, Seen &seen);
    void drawOpenings(const std::vector<Doorway> &doorways);
    void clipOpenings(const std::vector<Doorway> &doorways);
    Window windowThrough(const Doorway &doorway) const;
    void keepDepths();

    // renderer_walls.cpp
    ///@{
    Line lineAt(const WallPiece &piece, const Ends &rows) const;
    Ends rowsOf(const WallPiece &piece, Fixed height) const;
    Hit hit(const WallPiece &piece, int column) const;
    void drawWall(const WallPiece &piece, std::vector<Doorway> &doorways);
    void hideWall(const WallPiece &piece, bool below);
    void drawPart(const SceneWall &wall, const WallPiece &piece, const Part &part);
    void drawSign(const SceneWall &wall, int x, int top, int bottom, Fixed u, Fixed foot, Fixed step,
                  const uint8_t *shades);
    void drawFence(const Doorway &doorway);
    Edge edgeOf(const WallPiece &piece, const Line &top, const Line &bottom) const;
    void stopFlats(const Edge &edge);
    void openDoorway(const WallPiece &piece, const Line &top, const Line &bottom, std::vector<Doorway> &doorways);
    ///@}

    // renderer_flats.cpp
    ///@{
    void drawFlat(const SceneSector &sector, Flat flat);
    void drawFlatRow(Flat flat, int row, const FlatPlane &plane);
    void drawSpan(int row, int first, int last, const FlatPlane &plane, int turnedAt);
    bool trim(int row, int &first, int &last) const;
    void drawSky(const SceneSector &sector, Flat flat);
    ///@}

    // renderer_objects.cpp
    ///@{
    void drawObjects(const SceneSector &sector);
    bool isInView(const SceneObject &object, const Vector3 &place) const;
    std::vector<int> objectsInOrder(const SceneSector &sector) const;
    /** These two, and drawModel, say whether any of it was in the window. */
    ///@{
    bool drawSprite(const SceneObject &object, const SceneSprite &sprite, const Vector3 &place);
    bool drawFrame(const SceneObject &object, const SceneSprite &sprite, const SceneFrame &frame, const Vector3 &place);
    ///@}
    ///@}

    // renderer_models.cpp
    ///@{
    bool drawModel(const SceneObject &object, const SceneModel &model);
    void drawDots(const std::vector<Vector3> &vertices, uint8_t color);
    void drawPolygon(const std::vector<PolygonCorner> &corners, const PolygonLook &look);
    void drawPolygonColumn(int x, const PolygonLook &look, PolygonCorner &upper, PolygonCorner &lower);
    void drawPlane(const std::vector<PolygonCorner> &corners, const Bitmap::Part &texture, Fixed height);
    Fixed lampLight(const Vector3 &normal) const;
    Fixed cornerLight(const Vector3 &normal, Fixed z) const;
    const uint8_t *faceShades(const Vector3 &normal, Fixed z) const;
    ///@}

    /** Which colours to use at a distance (0x50ef8), or nullptr for the picture's own. */
    const uint8_t *shadesAt(Fixed z, int wallLight) const;
    const uint8_t *shadesOf(int level) const;
    /** How much the light of who's looking gives at a distance. */
    int beamAt(Fixed z) const;
    void drawColumn(int x, int top, int bottom, const Column &column, const uint8_t *shades);
    uint8_t *pixelAt(int x, int row) { return &_screen->pixels[size_t(row) * size_t(kScreenWidth) + size_t(x)]; }
    const SceneSector &sectorOf(int index) const { return _scene.sectors[size_t(index)]; }
    const Bitmap::Part *textureOf(int index, int part = 0) const;

    const Scene &_scene;
    Frame _frame;
    int _columnStep = 1;
    int _modelPlainness = 0;

    // Of the picture being drawn.
    Surface *_screen = nullptr;
    std::optional<View> _view;
    std::vector<Seen> _seen;
    std::vector<WallPlace> _drawnWalls;
    std::vector<int> _drawnObjects;
    /** How much of what the original has room for is used up. */
    ///@{
    size_t _fitted = 0;
    size_t _pieces = 0;
    size_t _edgesUsed = 0;
    size_t _doorwaysUsed = 0;
    ///@}
    std::vector<Layer> _layers;
    size_t _depth = 0; // of windows seen through windows
    std::array<Vector3, 3> _lamps{};

    // Of the sector being drawn.
    Window _window;
    Light _light;
    Depths *_depths = nullptr;
    std::vector<Edge> _edges;
    /** The last row of the ceiling and the first of the floor in each column, one beyond. */
    ///@{
    Row _ceilingEnds{};
    Row _floorStarts{};
    ///@}
    // What of an object is drawn in each column.
    const Row *_objectTops = nullptr;
    const Row *_objectBottoms = nullptr;
    /** The walls being seen through, by the place of their sector's first. */
    ///@{
    std::vector<bool> _open;
    std::vector<size_t> _firstWalls;
    ///@}
};

} // namespace reluva::jedi
