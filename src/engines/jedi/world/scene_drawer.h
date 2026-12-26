// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/world/polygons.h"
#include "engines/jedi/world/renderer.h"
#include "engines/jedi/world/scene.h"
#include "engines/jedi/world/view.h"
#include "engines/jedi/world/wall_pieces.h"

#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <vector>

namespace reluva::jedi {

/** SceneRenderer's work, in the original's numbers or in Fine ones. */
template<typename Number>
class SceneDrawer {
public:
    /** Both have to outlive it. */
    SceneDrawer(const Scene &scene, const DrawingSettings &settings) : _scene(scene), _settings(settings) {}

    /** Draws on a screen of the frame's size, leaving what is outside its part. */
    void draw(const Camera &camera, Surface &screen);
    /**
     * Draws a picture over the last one, by the light at a distance in it; colour 0 is see-through.
     * @param x,y Where, in the original's pixels.
     */
    void drawInFront(const Picture &picture, Fixed x, Fixed y, Fixed distance);
    /** Widens the columns that are kept, which comes last. */
    void widenColumns();

    const std::vector<WallPlace> &drawnWalls() const { return _drawnWalls; }
    const std::vector<int> &drawnObjects() const { return _drawnObjects; }

private:
    /** By columns of the screen. */
    ///@{
    using Row = std::vector<int>;
    using Depths = std::vector<Number>;
    ///@}
    using Vector = VectorOf<Number>;
    using Matrix = MatrixOf<Number>;
    using WallPiece = WallPieceOf<Number>;
    using PolygonCorner = PolygonCornerOf<Number>;

    /** A line's row at the left of a piece of wall, and how much it changes by column. */
    struct Line {
        Number y = 0;
        Number slope = 0;

        Number at(int column) const {
            if constexpr (std::is_same_v<Number, Fixed>)
                return add(y, Fixed(uint32_t(slope) * uint32_t(column)));
            else
                return y + slope * column;
        }
        Line moved(Number by) const { return {add(y, by), slope}; }
    };

    /** The same line's row at both ends of the whole piece. */
    struct Ends {
        Number left = 0;
        Number right = 0;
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
        Number depth = 0;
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
        Row tops;
        Row bottoms;
        Depths depths;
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
        Number z = 0;
        Number u = 0;
    };

    /** The part of a wall over, under or in place of an opening. */
    struct Part {
        const Covering &covering;
        Number height;
        Line top;
        Line bottom;
        bool hasSign;
    };

    enum class Flat { kCeiling, kFloor };

    /** Where a flat's texture is and how it's turned. */
    struct FlatPlane {
        const Bitmap::Part *texture = nullptr;
        Number height = 0; // under the camera
        Number x = 0;
        Number z = 0;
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
    Ends rowsOf(const WallPiece &piece, Number height) const;
    Hit hit(const WallPiece &piece, int column) const;
    void drawWall(const WallPiece &piece, std::vector<Doorway> &doorways);
    void hideWall(const WallPiece &piece, bool below);
    void drawPart(const SceneWall &wall, const WallPiece &piece, const Part &part);
    void drawSign(const SceneWall &wall, int x, int top, int bottom, Number u, Number foot, Number step,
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
    /** With the original's small errors, which begin at the column `turnedAt`, or without. */
    ///@{
    void drawExactSpan(int row, int first, int last, const FlatPlane &plane, int turnedAt);
    void drawFineSpan(int row, int first, int last, const FlatPlane &plane);
    ///@}
    bool trim(int row, int &first, int &last) const;
    void drawSky(const SceneSector &sector, Flat flat);
    ///@}

    // renderer_objects.cpp
    ///@{
    void drawObjects(const SceneSector &sector);
    bool isInView(const SceneObject &object, const Vector &place) const;
    std::vector<int> objectsInOrder(const SceneSector &sector) const;
    /** These two, and drawModel, say whether any of it was in the window. */
    ///@{
    bool drawSprite(const SceneObject &object, const SceneSprite &sprite, const Vector &place);
    bool drawFrame(const SceneObject &object, const SceneSprite &sprite, const SceneFrame &frame, const Vector &place);
    ///@}
    ///@}

    // renderer_models.cpp
    ///@{
    bool drawModel(const SceneObject &object, const SceneModel &model);
    void drawDots(const std::vector<Vector> &vertices, uint8_t color);
    void drawPolygon(const std::vector<PolygonCorner> &corners, const PolygonLook &look);
    void drawPolygonColumn(int x, const PolygonLook &look, PolygonCorner &upper, PolygonCorner &lower);
    void drawPlane(const std::vector<PolygonCorner> &corners, const Bitmap::Part &texture, Number height);
    Fixed lampLight(const Vector &normal) const;
    Fixed cornerLight(const Vector &normal, Fixed z) const;
    const uint8_t *faceShades(const Vector &normal, Fixed z) const;
    ///@}

    /** Which colours to use at a distance (0x50ef8), or nullptr for the picture's own. */
    const uint8_t *shadesAt(Fixed z, int wallLight) const;
    const uint8_t *shadesOf(int level) const;
    /** How much the light of who's looking gives at a distance. */
    int beamAt(Fixed z) const;
    void drawColumn(int x, int top, int bottom, const Column &column, const uint8_t *shades);
    uint8_t *pixelAt(int x, int row) { return &_screen->pixels[size_t(row) * size_t(_screen->pitch) + size_t(x)]; }
    const SceneSector &sectorOf(int index) const { return _scene.sectors[size_t(index)]; }
    const Bitmap::Part *textureOf(int index, int part = 0) const;

    const Scene &_scene;
    const DrawingSettings &_settings;
    Frame _frame;

    // Of the picture being drawn.
    Surface *_screen = nullptr;
    std::optional<ViewOf<Number>> _view;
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
    std::array<Vector, 3> _lamps{};

    // Of the sector being drawn.
    Window _window;
    Light _light;
    Depths *_depths = nullptr;
    std::vector<Edge> _edges;
    /** The last row of the ceiling and the first of the floor in each column, one beyond. */
    ///@{
    Row _ceilingEnds;
    Row _floorStarts;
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

template<>
void SceneDrawer<Fixed>::drawExactSpan(int row, int first, int last, const FlatPlane &plane, int turnedAt);
template<>
void SceneDrawer<Fine>::drawFineSpan(int row, int first, int last, const FlatPlane &plane);

} // namespace reluva::jedi
