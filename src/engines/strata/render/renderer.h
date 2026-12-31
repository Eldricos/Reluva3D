// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/world/level.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::strata {

/** A picture in palette indices, row by row: what the renderer draws into. */
struct Frame {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> px;

    /** Sizes it, every pixel `fill`. */
    void create(int width, int height, uint8_t fill = 0) {
        w = width;
        h = height;
        px.assign(size_t(width) * size_t(height), fill);
    }
    /** Row `y`'s first pixel. */
    uint8_t *row(int y) { return px.data() + size_t(y) * size_t(w); }
};

/** Where the view is from. */
struct Camera {
    Vec2 pos;
    float z = 41;       // the eye's height on the map
    float angle = 0;    // radians, 0 east, counter-clockwise
    float pitch = 0;    // how far the horizon is moved down the picture, in heights of the picture (-1 to 1)
    int sector = kNone; // where it probably is, to find it faster
};

/** A sector's floor and ceiling heights as they're drawn, which between ticks aren't quite its own. */
struct PlaneHeights {
    float floorZ = 0;
    float ceilZ = 0;
};

/** A picture standing upright in the world, always facing the view: a monster, an item. */
struct SpriteFrame {
    int w = 0;
    int h = 0;
    int originX = 0;         // the column standing on the thing's place
    int originY = 0;         // the row at the thing's feet, from the top
    std::vector<uint8_t> px; // column by column; kTransparent where there's nothing
    bool fullbright = false; // lighting leaves it as it is (fire, lamps)
};

/** A sprite placed in the world, to draw. */
struct SpriteInstance {
    Vec2 pos;
    float z = 0; // its feet's height
    const SpriteFrame *frame = nullptr;
    float scale = 1;          // map units a texel
    int sector = kNone;       // whose light it's in
    bool shadow = false;      // drawn as a ripple of darkness, barely seen
    bool flip = false;        // mirrored left to right
    bool bright = false;      // drawn at full brightness, whatever the light (a muzzle flash)
    bool translucent = false; // half see-through
    uint32_t id = 0;          // the caller's, given back by pick()
};

/** What a pixel of the last frame shows, for the editor to point at things. */
struct Pick {
    enum Kind { kNothing, kUpper, kMiddle, kLower, kFloor, kCeiling, kSprite };
    Kind kind = kNothing;
    int index = kNone;     // the wall's or sector's index, or the sprite's id
    bool backSide = false; // a wall seen from its back sector
    int sector = kNone;    // the sector it was seen from
    float depth = 0;       // its distance ahead of the view
};

/**
 * Strata's renderer: the map drawn into a Frame column by column, each
 * column's ray followed from sector to sector through their openings,
 * with lighting by the palette's colour maps (docs/engines/strata/systems/rendering.md).
 */
class Renderer {
public:
    Renderer(const Palette &palette, const TextureSet &textures) : _palette(palette), _textures(textures) {}

    /** The field of view across the picture, in degrees (60-120). */
    float fov = 90;
    /** Walls running east-west drawn a little lighter, north-south a little darker, for contrast. */
    bool fakeContrast = true;
    /** Whether pick() works: keeps what each pixel shows (the editor's 3D view). */
    bool picking = false;
    /** Light (of 255) added to every sector's, before it fades with distance: a muzzle flash's. */
    int extraLight = 0;
    /** How many map units it takes for light to fall by half; 0: no fading. */
    static constexpr float kFade = 1400;
    float fade = kFade;
    /** How far from the view a sector's fog hides what's in it wholly, in map units. */
    static constexpr float kFogReach = 1024;

    /**
     * Draws `level` from `camera` into `out` (its size is the picture's),
     * the sprites among it. `tick` (1/60 s) animates textures, scrolls floors, and the sky's
     * texture is the map's. The walls drawn are added to `seen` when given.
     * @param planes The heights to draw each sector's floor and ceiling at,
     *     by sector; the level's own when empty, or not one for each sector.
     * @param marks The holes and scorches on the walls, the later drawn over the earlier; any on a wall the level
     *     hasn't is left out.
     */
    void render(const Level &level, const Camera &camera, std::span<const SpriteInstance> sprites, uint32_t tick,
                Frame &out, std::vector<int> *seen = nullptr, std::span<const PlaneHeights> planes = {},
                std::span<const WallMark> marks = {});

    /** What pixel (x, y) of the last frame shows (when `picking` was on); that Frame must still be there. */
    Pick pick(int x, int y) const;
    /** The point on the map the centre of pixel (x, y) looks at, `depth` ahead. */
    Vec2 pointAt(int x, float depth) const;

    /** The palette index of a light level for a sector light (0-255) seen `depth` away. */
    int lightLevel(int light, float depth) const;

private:
    struct Masked {
        int x;
        float depth;
        int tex;
        int texColumn;
        float topZ; // the texture's top row's height
        float clipTop;
        float clipBottom;
        int top;
        int bottom;
        const uint8_t *shade; // its colour map
        uint32_t pickId;
        bool translucent;
        bool repeats; // its texture repeated up and down the opening, as a wall that breaks fills it
    };

    // What a strip of columns is drawn with, apart from every other strip's, as strips are drawn at once.
    struct Strip {
        Vec2 dir; // the column's ray: _forward plus some of _right
        std::vector<Masked> masked;
        std::vector<Masked> late;    // the strip's half see-through walls, drawn after its things
        std::vector<int> spriteRows; // the sprite being drawn's texel row, by screen row from its top
        // The plane span being drawn's rows, with the plane ahead, and each one's distance and light level.
        std::vector<int> planeRows;
        std::vector<float> planeDepths;
        std::vector<int> planeLevels;
    };

    void column(const Level &level, int x, Strip &strip);
    void drawWall(int x, int y0, int y1, const Texture &tex, int u, float topZ, float depth, const uint8_t *shade,
                  uint32_t pickId);
    // Darkens rows y0 to y1 of column x, just drawn as part `part` of wall `wall`, where its marks are: `along` is
    // the column's distance from the wall's start, `edgeZ` the height of the edge the part's marks move with.
    void drawMarks(int x, int y0, int y1, int wall, bool back, WallMark::Part part, float along, float edgeZ,
                   float depth);
    // `offset` and `scroll` as a Sector's floorOffset and floorScroll.
    void drawPlane(Strip &strip, int x, int y0, int y1, float planeZ, int tex, const Sector &sec, Vec2 offset,
                   Vec2 scroll, uint32_t pickId);
    // The strip's planeLevels between a and b, both set, from its planeDepths.
    void fillLevels(Strip &strip, const Sector &sec, size_t a, size_t b);
    // The colour map for a pixel `depth` away in `sec`, at light `level`.
    const uint8_t *shadeOf(const Sector &sec, int level, float depth) const;
    static int fogStep(float depth);
    // A plane row's light level, and its fog's step times kLightLevels: as one, the row's map from shadeOf()'s first.
    int planeKey(const Sector &sec, float depth) const;
    void drawSky(int x, int y0, int y1, uint32_t pickId);
    void drawMasked(const Masked &m);
    // Of columns c0 to c1.
    void drawSprite(const SpriteInstance &s, Strip &strip, int c0, int c1);
    float project(float z, float depth) const { return _horizon - (z - _cam.z) * _focal / depth; }
    // Pixel (x, y)'s place in _columns, _depth, _pick and _spriteDepth, which go column by column, as they're
    // drawn: by rows, as a Frame goes, each pixel of a column would fall in a cache line of its own.
    size_t cell(int x, int y) const { return size_t(x) * size_t(_out->h) + size_t(y); }

    const Palette &_palette;
    const TextureSet &_textures;

    Camera _cam;
    Vec2 _forward;
    Vec2 _right;
    float _focal = 1;
    float _horizon = 0;
    uint32_t _tick = 0;
    int _skyTex = kNone;
    uint8_t _skyTop = 0;
    Frame *_out = nullptr;
    const Level *_level = nullptr;
    std::vector<uint8_t> _columns; // the picture, column by column as cell() has it, until it's done
    std::vector<float> _depth;
    std::vector<uint32_t> _pick;
    // A sprite's pixels' depth, for pick(): kept apart from _depth, as sprites don't hide one another by it.
    std::vector<float> _spriteDepth;
    std::vector<int> _skyColumn;       // the sky texture's column for each screen column
    std::vector<PlaneHeights> _planes; // by sector, as this frame draws them, a water's surface for one of them
    // A sector's floor and ceiling textures as this frame draws them: its water's for the plane its surface is.
    struct Flats {
        int floorTex;
        int ceilTex;
        bool floorWater;
        bool ceilWater;
    };
    std::vector<Flats> _flats;
    std::vector<Strip> _strips;
    std::span<const WallMark> _marks; // this frame's
    std::vector<int> _markStart;      // by wall, where its marks start in _markOrder, and one past the last wall
    std::vector<int> _markOrder;      // the marks' indices, by wall, oldest first within each
    std::vector<uint8_t> _seenWalls;  // set by every strip: only through std::atomic_ref
    std::vector<int> *_seen = nullptr;
};

} // namespace reluva::strata
