// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/render/ground_textures.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/render/view3d.h"
#include "engines/newworlds/pages/viewers.h"

#include <algorithm>
#include <unordered_map>
#include <cstdlib>
#include <thread>
#include <cctype>
#include <cmath>
#include <limits>

namespace reluva::newworlds {

namespace {

// The texel a texture coordinate falls in, wrapping (the textures repeat):
// floor(t * size) mod size, without the library floor and, for the usual
// power-of-two sizes, without a division.
// A texture's colour at (u, v) filtered between its four nearest texels,
// wrapping, as the game's Direct3D renderer draws its textures (a recording
// shows them smooth). Colour-keyed texels add nothing: `cover` is the share
// of the four that aren't keyed, and the colour is theirs alone. `layer` is
// the alpha layer filtered the same (1 without one).
inline void sampleBilinear(const Texture &t, float u, float v, float out[3], float &cover, float &layer) {
    auto wrapIndex = [](int i, int size) {
        if ((size & (size - 1)) == 0)
            return i & (size - 1);
        i %= size;
        return i < 0 ? i + size : i;
    };
    float fx = u * float(t.width) - 0.5f;
    float fy = v * float(t.height) - 0.5f;
    if (!(std::fabs(fx) < 1e8f) || !(std::fabs(fy) < 1e8f))
        fx = fy = 0;
    int x0 = int(fx);
    int y0 = int(fy);
    x0 -= fx < float(x0), y0 -= fy < float(y0);
    const float ax = fx - float(x0);
    const float ay = fy - float(y0);
    const int xs[2] = {wrapIndex(x0, t.width), wrapIndex(x0 + 1, t.width)};
    const int ys[2] = {wrapIndex(y0, t.height), wrapIndex(y0 + 1, t.height)};
    const float wx[2] = {1 - ax, ax};
    const float wy[2] = {1 - ay, ay};
    const bool hasLayer = !t.alpha.empty();
    if (!t.colourKeyed && !hasLayer) { // (the usual texture: the four as they are)
        const uint8_t *p00 = &t.rgba[(size_t(ys[0]) * size_t(t.width) + size_t(xs[0])) * 4];
        const uint8_t *p10 = &t.rgba[(size_t(ys[0]) * size_t(t.width) + size_t(xs[1])) * 4];
        const uint8_t *p01 = &t.rgba[(size_t(ys[1]) * size_t(t.width) + size_t(xs[0])) * 4];
        const uint8_t *p11 = &t.rgba[(size_t(ys[1]) * size_t(t.width) + size_t(xs[1])) * 4];
        const float w00 = wx[0] * wy[0];
        const float w10 = wx[1] * wy[0];
        const float w01 = wx[0] * wy[1];
        const float w11 = wx[1] * wy[1];
        for (int i = 0; i < 3; ++i)
            out[i] = w00 * float(p00[i]) + w10 * float(p10[i]) + w01 * float(p01[i]) + w11 * float(p11[i]);
        cover = 1, layer = 1;
        return;
    }
    float sum = 0;
    float c0 = 0;
    float c1 = 0;
    float c2 = 0;
    float l = 0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const size_t k = size_t(ys[j]) * size_t(t.width) + size_t(xs[i]);
            const uint8_t *p = &t.rgba[k * 4];
            if (p[3] == 0)
                continue;
            const float w = wx[i] * wy[j];
            sum += w, c0 += w * float(p[0]), c1 += w * float(p[1]), c2 += w * float(p[2]);
            if (hasLayer)
                l += w * float(t.alpha[k]);
        }
    cover = sum;
    if (sum > 0) {
        const float inv = 1 / sum;
        out[0] = c0 * inv, out[1] = c1 * inv, out[2] = c2 * inv;
        layer = hasLayer ? l * inv / 255 : 1.0f;
    } else {
        out[0] = out[1] = out[2] = 0;
        layer = 0;
    }
}

// The level of a texture to draw a face with: as Direct3D picks a mipmap,
// by how many texels fall to a pixel (texelsPerPixel, an area ratio), the
// nearest level.
inline const Texture &mipFor(const Texture &t, float texelsPerPixel) {
    if (t.mips.empty() || !(texelsPerPixel > 2.0f))
        return t;
    const int level = int(std::floor(0.5f * std::log2(texelsPerPixel) + 0.5f));
    return level <= 0 ? t : t.mips[size_t(std::min<int>(level, int(t.mips.size()))) - 1];
}

inline int wrapTexel(float t, int size) {
    const float f = t * float(size);
    if (!(std::fabs(f) < 1e9f))
        return 0;
    int i = int(f);
    i -= f < float(i);
    if ((size & (size - 1)) == 0)
        return i & (size - 1);
    i %= size;
    return i < 0 ? i + size : i;
}

constexpr float kTileSize = 8192; // ground models span -4096..4096 in x and y
constexpr float kBlockSize = 2 * kTileSize;
static_assert(kBlockSize == MapViewer::kBlockUnits);
constexpr float kPi = 3.14159265f;
constexpr float kMaxPitch = 89.0f * kPi / 180.0f;
constexpr float kKeyTurn = 10.0f * kPi / 180.0f;
// (A unit is drawn at its type's scale, UnitDraw::scale; a bee at 1.)
constexpr float kBeeScale = 1;

constexpr uint64_t kFrameMs = 100; // animation frames: 10 a second (arf.md#open-questions)
// The game's own frames are its 50 ms ticks: a cloaking unit's shimmer is
// thrown anew each, the selection's marks blink every 10
// (exe.md#cloaking, exe.md#the-tricorder).
constexpr uint64_t kShimmerMs = 50;
constexpr uint64_t kBlinkMs = 500;
constexpr uint64_t kHeldMs = 250; // a held scene's changes drawn at most this often
// Where a block's four tiles go, in its record's order: round the square
// (block 0 of kurt64 numbers its tiles 0, 1, 3, 2). Not confirmed.
constexpr int kSlotX[4] = {0, 1, 1, 0};
constexpr int kSlotY[4] = {0, 0, 1, 1};
// How the ground is coloured: with the models' own textures, with the colour
// of each cell's terrain code (from the tile's layers), or textured and tinted
// where the grid marks a resource deposit.
constexpr int kColourings = 3;
constexpr const char *kColouringNames[kColourings] = {"models' own textures", "terrain codes", "resource deposits"};
// Tints for the six deposit kinds (1-6: dilithium, talgonite, silicon,
// kelbonite, magnesite, dolamide, as STNW.exe's Tricorder names them,
// 0x530313); the colours are Reluva's own.
constexpr uint8_t kDepositColours[6][3] = {{255, 60, 60},  {255, 230, 40}, {60, 230, 60},
                                           {40, 230, 255}, {255, 60, 255}, {255, 255, 255}};

} // namespace

MapViewer::MapViewer(System &sys, Surface &screen, const Archives &archives)
    : _sys(sys), _screen(screen), _archives(archives), _modelDescriptions(archives) {
    // The scene's large faces drawn on the machine's cores (up to 8).
    _raster.setThreads(int(std::min(8u, std::max(1u, std::thread::hardware_concurrency()))));
    _reliefRaster.setThreads(int(std::min(8u, std::max(1u, std::thread::hardware_concurrency()))));
    for (size_t a = 0; a < _archives.size(); ++a) {
        const auto &entries = _archives[a]->entries();
        for (size_t i = 0; i < entries.size(); ++i)
            if (entries[i].tag == cattag::kGmf)
                _maps.push_back({a, i});
    }
    _textureFiles = listTextureFiles(_archives);
}

void MapViewer::activate() {
    if (!_shown) {
        _shown = true;
        show(0);
        return;
    }
    _dirty = true;
    forgetTitle();
    updateTitle();
}

void MapViewer::show(int index) {
    _knockedDown.clear();
    _current = index;
    _status.clear();
    {
        const EntryRef &r = _maps[size_t(index)];
        const Level *level = levelForMap(_levels, _archives[r.archive]->entries()[r.entry].name);
        _planet = level ? missionPlanet(level->shortName) : nullptr;
    }
    loadSky();
    _tileModels.clear();
    _archiveModels.clear();
    const EntryRef &ref = _maps[size_t(index)];
    CatArchive &cat = *_archives[ref.archive];
    // A tile's model number counts the .geo files of the map's archive, in
    // the order tileModelOrder gives.
    std::vector<size_t> geoEntries;
    std::vector<std::string> geoNames;
    for (size_t i = 0; i < cat.entries().size(); ++i)
        if (cat.entries()[i].tag == cattag::kGeometry) {
            geoEntries.push_back(i);
            geoNames.push_back(cat.entries()[i].name);
        }
    for (size_t k : tileModelOrder(geoNames))
        _archiveModels.push_back(k == kNoModel ? kNoModel : geoEntries[k]);
    std::vector<uint8_t> data;
    if (Error err = cat.read(cat.entries()[ref.entry], data))
        _status = err.message;
    else if (Error err2 = parseGmf(data, _map))
        _status = err2.message;
    if (!_status.empty())
        _map = GmfMap{};
    placeScenery();
    _buildings.clear();
    _buildingAreas.clear();
    _hidden.clear();
    _units.clear();
    _ghost.reset();
    _locked = _following = false;
    _view = View::kBirdsEye;
    _tricorderShifted.clear(); // (the map's own palette)
    _scene.clear();
    resetView();
    updateTitle();
}

bool MapViewer::showMap(std::string_view name) {
    const std::string wanted = CatArchive::normalizeName(name);
    for (size_t i = 0; i < _maps.size(); ++i)
        if (CatArchive::normalizeName(_archives[_maps[i].archive]->entries()[_maps[i].entry].name) == wanted) {
            _shown = true;
            show(int(i));
            return true;
        }
    return false;
}

void MapViewer::lookAt(int a, int b, bool ground) {
    resetView();
    if (a >= 0 && b >= 0) {
        // Row first: the second number is the column, along x.
        _targetX = float(b) / 8 * kBlockSize;
        _targetY = float(a) / 8 * kBlockSize;
        _targetZ = groundHeight(_targetX, _targetY); // the place, not the ground under a hill
        _distance = (ground ? 3.0f : 16.0f) * kBlockSize;
    }
    _pitch = (ground ? 22.0f : 60.0f) * kPi / 180.0f;
    _dirty = true;
}

namespace {

// An RGB colour turned in HSV: hue added (degrees), saturation and value
// scaled.
std::array<uint8_t, 3> shiftHsv(const uint8_t *rgb, float hue, float sat, float val) {
    const float r = rgb[0] / 255.0f;
    const float g = rgb[1] / 255.0f;
    const float b = rgb[2] / 255.0f;
    const float mx = std::max({r, g, b});
    const float mn = std::min({r, g, b});
    const float d = mx - mn;
    float h = 0;
    if (d > 0)
        h = mx == r ? 60 * std::fmod((g - b) / d, 6.0f) : mx == g ? 60 * ((b - r) / d + 2) : 60 * ((r - g) / d + 4);
    float s = mx > 0 ? d / mx : 0;
    float v = mx;
    h = std::fmod(h + hue + 720, 360.0f), s = std::clamp(s * sat, 0.0f, 1.0f), v = std::clamp(v * val, 0.0f, 1.0f);
    const float c = v * s;
    const float x = c * (1 - std::fabs(std::fmod(h / 60, 2.0f) - 1));
    const float m = v - c;
    float rr = 0;
    float gg = 0;
    float bb = 0;
    switch (int(h / 60) % 6) {
    case 0:
        rr = c, gg = x;
        break;
    case 1:
        rr = x, gg = c;
        break;
    case 2:
        gg = c, bb = x;
        break;
    case 3:
        gg = x, bb = c;
        break;
    case 4:
        rr = x, bb = c;
        break;
    default:
        rr = c, bb = x;
        break;
    }
    return {uint8_t((rr + m) * 255 + 0.5f), uint8_t((gg + m) * 255 + 0.5f), uint8_t((bb + m) * 255 + 0.5f)};
}

} // namespace

// The Tricorder's edge windows (exe.md#the-tricorder): for a block's
// quarter q (0 top left, 1 top right, 2 bottom right, 3 bottom left) and
// which of the four blocks round its outer corner share its class (bit 1
// up left, 2 up right, 4 down right, 8 down left), the window of its
// class tile drawn, as (row, column): each a pair of bits, the window's
// top half by the row (1 its right half set, 2 its left), its bottom half
// by the column.
constexpr uint8_t kEdgeWindow[16][4][2] = {
    {{0, 0}, {0, 0}, {0, 0}, {0, 0}}, {{0, 0}, {0, 0}, {2, 0}, {0, 0}}, {{0, 0}, {0, 0}, {0, 0}, {1, 0}},
    {{0, 0}, {0, 0}, {3, 0}, {3, 0}}, {{0, 1}, {0, 0}, {0, 0}, {0, 0}}, {{0, 1}, {0, 0}, {2, 0}, {0, 0}},
    {{1, 1}, {0, 0}, {0, 0}, {1, 1}}, {{1, 1}, {0, 0}, {3, 0}, {3, 1}}, {{0, 0}, {0, 2}, {0, 0}, {0, 0}},
    {{0, 0}, {2, 2}, {2, 2}, {0, 0}}, {{0, 0}, {0, 2}, {0, 0}, {1, 0}}, {{0, 0}, {2, 2}, {3, 2}, {3, 0}},
    {{0, 3}, {0, 3}, {0, 0}, {0, 0}}, {{0, 3}, {2, 3}, {2, 2}, {0, 0}}, {{1, 3}, {0, 3}, {0, 0}, {1, 1}},
    {{3, 3}, {3, 3}, {3, 3}, {3, 3}}};
// The blocks round each quarter's outer corner, for bits 1, 2, 4, 8:
// (right, up) from the quarter's own block.
constexpr int8_t kCorner[4][4][2] = {{{-1, 1}, {0, 1}, {0, 0}, {-1, 0}},
                                     {{0, 1}, {1, 1}, {1, 0}, {0, 0}},
                                     {{0, 0}, {1, 0}, {1, -1}, {0, -1}},
                                     {{-1, 0}, {0, 0}, {0, -1}, {-1, -1}}};

namespace {

// The race's shifts for each class's band (hue, saturation, value):
// ground, unsurveyed, the six ores, the border, the grey band, the grid
// scheme's fill (exe.md#the-tricorder); and its background.
struct Shift {
    float hue;
    float sat;
    float val;
};
constexpr size_t kTricorderBands = 11;
Shift bandShift(int r, int c) {
    static constexpr Shift kRaced[3][3] = {{{0, 1, 0.8f}, {0, 1.2f, 0.53f}, {0, 1, 0.4f}},
                                           {{180, 0.7f, 0.8f}, {180, 0.8f, 0.63f}, {180, 0.6f, 0.31f}},
                                           {{300, 1, 0.9f}, {300, 1.2f, 0.63f}, {300, 1.2f, 0.31f}}};
    static constexpr Shift kOreBands[6] = {{270, 1, 1.5f},  {30, 1, 1.33f}, {210, 1, 1.5f},
                                           {330, 1, 1.33f}, {90, 1, 1.33f}, {150, 1, 1.33f}};
    static constexpr Shift kGrid[3] = {{0, 0.75f, 0.8f}, {180, 0.6f, 0.9f}, {300, 1, 0.9f}};
    return c == 10  ? kGrid[r]
           : c == 8 ? kRaced[r][2]
           : c == 9 ? Shift{0, 0, 1}
           : c >= 2 ? kOreBands[c - 2]
                    : kRaced[r][c];
}

} // namespace

unsigned MapViewer::layerCode(float fx, float fy, int layer) const {
    const int bx = int(std::floor(fx)) / 2;
    const int by = int(std::floor(fy)) / 2;
    const int t = fx < 0 || fy < 0 || bx >= _map.width || by >= _map.height ? -1 : tileAt(int(fx), int(fy));
    if (t < 0 || size_t(t) >= _map.tiles.size())
        return 0;
    const GmfMap::Tile &tile = _map.tiles[size_t(t)];
    const int cx = std::clamp(int((fx - std::floor(fx)) * 8), 0, 7);
    const int cy = std::clamp(int((fy - std::floor(fy)) * 8), 0, 7);
    return layer < 0 ? terrainCode(tile, cx, cy) : tile.layers[size_t(layer * 64 + cy * 8 + cx)];
}

int MapViewer::groundLayers(float fx, float fy) const {
    int n = 0;
    while (n < GmfMap::kLayers && layerCode(fx, fy, n))
        ++n;
    return n;
}

bool MapViewer::tricorderColour(float fx, float fy, uint8_t *out, int layer) const {
    // (In the zoom's bitmap's own pixels: 8, 4 or 2 a tile, 0x531560; each
    // of its pixels the pattern's at its corner, so at X2 the grid
    // scheme's lines are one pixel of four, as recordings show them.)
    if (_tricorderTexels < 8) {
        const float t = float(_tricorderTexels);
        fx = std::floor(fx) + std::floor((fx - std::floor(fx)) * t) / t;
        fy = std::floor(fy) + std::floor((fy - std::floor(fy)) * t) / t;
    }
    const int r = _tricorderRace == 'K' ? 1 : _tricorderRace == 'R' ? 2 : 0;
    static constexpr uint8_t kBackground[3][3] = {{0x00, 0x41, 0xa1}, {0x71, 0x39, 0x21}, {0x21, 0x81, 0x21}};
    const int bx = int(std::floor(fx)) / 2;
    const int by = int(std::floor(fy)) / 2;
    const unsigned code = layerCode(fx, fy, layer);
    if (!code || code >= _map.palette.size()) {
        out[0] = kBackground[r][0], out[1] = kBackground[r][1], out[2] = kBackground[r][2];
        return false;
    }
    // (The blocks' classes and views as prepareTricorder() last read them.)
    const size_t blocks = size_t(_map.width) * size_t(_map.height);
    auto classAt = [&](int x, int y) {
        return _tricorderClasses.size() == blocks ? int(_tricorderClasses[size_t(y) * size_t(_map.width) + size_t(x)])
                                                  : 0;
    };
    auto inView = [&](int x, int y) {
        return _tricorderViews.size() != blocks || _tricorderViews[size_t(y) * size_t(_map.width) + size_t(x)] != 0;
    };
    const int scheme = _tricorderScheme;
    const int fill = scheme == 2 ? 10 : 0;
    // The quarter of its block (its tile), and the pixel in it (8 x 8, from
    // its top left).
    const bool right = (int(std::floor(fx)) & 1) != 0;
    const bool top = (int(std::floor(fy)) & 1) != 0;
    const int q = top ? (right ? 1 : 0) : (right ? 2 : 3);
    const int u = std::clamp(int((fx - std::floor(fx)) * 8), 0, 7);
    const int v = std::clamp(7 - int((fy - std::floor(fy)) * 8), 0, 7);
    // The map's border: the dark class (the dot scheme: unsurveyed, a block
    // deep), its tile solid; else the block's own, cut by its corner's window.
    const int edge = scheme == 1 ? 1 : 5;
    const bool border = bx < edge || by < edge || bx >= _map.width - edge || by >= _map.height - edge;
    int c = border ? (scheme == 1 ? 1 : 8) : classAt(bx, by);
    bool shape = true;
    if (!border) {
        int mask = 0;
        for (int bit = 0; bit < 4; ++bit) {
            const int nx = bx + kCorner[q][bit][0];
            const int ny = by + kCorner[q][bit][1];
            const bool off = nx < 0 || ny < 0 || nx >= _map.width || ny >= _map.height;
            const int nc = off ? -1 : classAt(nx, ny);
            const bool same = off || (nc != 0 && nc == c) || (scheme != 1 && !inView(nx, ny));
            mask |= same ? 1 << bit : 0;
        }
        const uint8_t wr = kEdgeWindow[mask][q][0];
        const uint8_t wc = kEdgeWindow[mask][q][1];
        shape = (((v < 4 ? wr : wc) >> (u < 4 ? 1 : 0)) & 1) != 0;
    }
    // The hatch: the ring (unsurveyed and the border solid), the dot, or
    // grid lines; set, the class's band, else the fill's.
    bool hatch = true;
    if (c != 1 && !(scheme == 0 && c == 8)) {
        if (scheme == 0)
            hatch = v < 2 || v == 7 || u < 2 || u == 7;
        else if (scheme == 1)
            hatch = v >= 2 && v <= 6 && u >= 2 && u <= 6;
        else
            hatch = v != 0 && u != 0;
    }
    if (!shape || !hatch)
        c = fill;
    // (Each band's colours shifted once, by prepareTricorder().)
    if (_tricorderShifted.size() == kTricorderBands * _map.palette.size() && _tricorderShiftedRace == _tricorderRace) {
        const auto &shifted = _tricorderShifted[size_t(c) * _map.palette.size() + code];
        out[0] = shifted[0], out[1] = shifted[1], out[2] = shifted[2];
        return true;
    }
    const Shift sh = bandShift(r, c);
    const auto shifted = shiftHsv(_map.palette[code].data(), sh.hue, sh.sat, sh.val);
    out[0] = shifted[0], out[1] = shifted[1], out[2] = shifted[2];
    return true;
}

void MapViewer::prepareTricorder() {
    const size_t blocks = size_t(std::max(_map.width, 0)) * size_t(std::max(_map.height, 0));
    _tricorderClasses.assign(_tricorderClass ? blocks : 0, 0);
    _tricorderViews.assign(_tricorderInView ? blocks : 0, 1);
    for (int by = 0; by < _map.height; ++by)
        for (int bx = 0; bx < _map.width; ++bx) {
            const size_t i = size_t(by) * size_t(_map.width) + size_t(bx);
            if (_tricorderClass)
                _tricorderClasses[i] = int8_t(std::clamp(_tricorderClass(bx, by), 0, 7));
            if (_tricorderInView)
                _tricorderViews[i] = _tricorderInView(bx, by) ? 1 : 0;
        }
    if (_tricorderShifted.size() == kTricorderBands * _map.palette.size() && _tricorderShiftedRace == _tricorderRace)
        return;
    const int r = _tricorderRace == 'K' ? 1 : _tricorderRace == 'R' ? 2 : 0;
    _tricorderShifted.resize(kTricorderBands * _map.palette.size());
    for (int c = 0; c < int(kTricorderBands); ++c)
        for (size_t code = 0; code < _map.palette.size(); ++code) {
            const Shift sh = bandShift(r, c);
            _tricorderShifted[size_t(c) * _map.palette.size() + code] =
                shiftHsv(_map.palette[code].data(), sh.hue, sh.sat, sh.val);
        }
    _tricorderShiftedRace = _tricorderRace;
}

// The Tricorder's camera, as STNW.exe's scanner scene has it
// (exe-tables.md#the-tricorder): its relief is five flat sheets
// (glblgame geo/map/scanner.geo, scanner2.geo full screen) W across,
// 2.48756 apart, looked at by a camera of its own (0x5d4a05-0x5d4b92):
// - Starship: straight down from h x s;
// - Relief: back 1.6 r s and up (0.4 r + h) s (about 75 degrees down),
//   turned with the main camera's heading;
// - Relief orbit: out 1.6 r s at its angle (the eye at Rz(angle) of +x,
//   the angle from a quarter turn), its height s V (3 + cos angle) for
//   V = (0.4 r + h) / 4; Relief fixed the same at a quarter turn.
// (r the sheets' bounds radius; h, s per size and view.) Here in world
// units, the zoom's tiles spanning a sheet; the sheets lie as the map
// does (0x531a50). Starship has world -x at the top, Relief fixed
// world -y (its eye on +y).
namespace {
struct ScannerSize {
    // W, r, h, Starship's s, the Reliefs' s
    float width;
    float radius;
    float height;
    float starship;
    float relief;
};
constexpr ScannerSize kScanner[2] = {{200, 141.509f, 800, 0.425f, 0.21875f}, {409.6f, 289.674f, 1600, 0.625f, 0.35f}};
constexpr float kSheetStep = 2.48756f;
OrbitCamera reliefCamera(const MapViewer::Relief &r) {
    OrbitCamera cam(Vec{r.cx, r.cy, 2 * r.step}, r.yaw, r.pitch, r.distance, r.w, r.h);
    if (r.focal > 0)
        cam.focal = float(r.h) * r.focal;
    return cam;
}
} // namespace

MapViewer::Relief MapViewer::tricorderRelief(int x, int y, int w, int h, int tiles, int view, float orbit,
                                             bool large) const {
    Relief r;
    r.x = x, r.y = y, r.w = std::max(w, 1), r.h = std::max(h, 1);
    // The sheets round the ground under the main camera's eye (STNW.exe
    // 0x531f40: the camera's +0x2c, its eye; the Tricorder takes nothing
    // else from it but its heading, 0x52f930), not round what it looks at.
    const float reach = _distance * std::cos(_pitch);
    r.cx = _targetX + std::sin(_yaw) * reach, r.cy = _targetY - std::cos(_yaw) * reach;
    // (A zoom's sheet shows one tile fewer than its bitmap holds, centred
    // on the eye: the material's window runs (N - 1) / N of it from the
    // eye's place in its tile, 0x531f40, 0x514cc0; the spare tile lets it
    // slide.)
    const float across = float(tiles > 0 ? tiles - 1 : std::max(_map.width, _map.height) * 2) * kTileSize;
    const ScannerSize &sc = kScanner[large ? 1 : 0];
    const float k = across / sc.width; // world units a scanner unit
    r.step = kSheetStep * k;
    // The sheets are a square of the zoom's tiles round the point, not the
    // whole map (a recording of the game: the full-screen Relief X2 shows
    // a 64-tile sheet with its edges, black beyond).
    r.half = tiles > 0 ? across / 2 : 0;
    // (Its bitmap: 128 pixels a side, 256 full screen, holding the zoom's
    // tiles, 0x531560.)
    r.texels = tiles > 0 ? std::clamp((large ? 256 : 128) / tiles, 1, 8) : 8;
    r.sx = r.cx, r.sy = r.cy;
    // (OrbitCamera's eye at yaw y is off along (sin y, -cos y): the exe's
    // orbit angle a puts it along (cos a, sin a), so y = a + a quarter.)
    // The focal: 0.8 of the view's width, as the exe sets it (0x616480
    // from 0x4f1d50: the small box's map widget, 138 x 128, descriptors
    // 0x6687a0, 0x668910, 0x668a80; full screen the screen). Recordings
    // agree: full screen, the sheet's outline's two vanishing points give
    // 0.94-1.01 of it (three frames of an F1 recording, the sheet turned).
    // The exe's camera distances agree too (below).
    r.focal = 0.8f * float(r.w) / float(r.h);
    const float angle = view == 3 ? kPi / 2 : orbit;
    // (Starship: world +x at the top, -y to the right, as a recording of
    // J1's briefing shows: its sheets clipped by the map's edges.)
    // (Relief orbit: half a turn round from the exe's reading, as the
    // Starship view is; recordings of J6's Federation and Romulan
    // briefings, their colonies round the cross through two turns, agree
    // within the recordings' second, the turn's rate the exe's.)
    r.yaw = view == 0 ? -kPi / 2 : view == 1 ? _yaw : angle + kPi / 2 + kPi;
    // The camera's offsets are in world units and the sheets are drawn at
    // 1.5 times their model (the scanner object's model component, 0x5c8c70
    // -> 0x5d82f0 with 1.5; its bounds radius scaled alike): in the
    // model's units, as here, the radius terms stand and the height is 1.5 times
    // less. (So the full-screen Relief, 162.2 back and 413.9 up, is the
    // one recordings had been fitted to, 145.5 and 422.6, within a few
    // pixels; and Starship's factor fitted to J1's, 0.711, is the 1/1.5.)
    const float sheetH = sc.height / 1.5f;
    if (view == 0) {
        r.pitch = 89.9f * kPi / 180; // (straight down)
        r.distance = sheetH * sc.starship * k;
    } else {
        // (R is the scanner object's model component's radius, set as it's
        // made and not changed by TAB's variant switch (0x5d6080, 0x509040):
        // the large sheets' for both boxes, as recordings of the small box
        // show it, its cross at (69, 62) of 138 x 128 as the camera puts
        // it, centred, focal 0.8 x 138.)
        const float radius = kScanner[1].radius;
        const float out = 1.6f * radius * sc.relief;
        const float up = view == 1 ? (0.4f * radius + sheetH) * sc.relief
                                   : sc.relief * (0.4f * radius + sheetH) / 4 * (3 + std::cos(angle));
        r.pitch = std::atan2(up, out);
        r.distance = std::hypot(up, out) * k;
    }
    return r;
}

void MapViewer::drawTricorderRelief(Surface &s, const Relief &r, char race,
                                    const std::function<int(int bx, int by)> &cellClass,
                                    const std::function<bool(int bx, int by)> &inView) {
    if (_map.width <= 0 || _map.height <= 0 || r.w <= 0 || r.h <= 0)
        return;
    setTricorder(race, cellClass, inView);
    prepareTricorder();
    _tricorderTexels = r.texels;
    struct TexelsBack {
        int &t;
        ~TexelsBack() { t = 8; }
    } texelsBack{_tricorderTexels};
    if (_reliefSurface.w != r.w || _reliefSurface.h != r.h)
        _reliefSurface.create(r.w, r.h, PixelFormat::kRGBA32);
    // (The sheets first, front to back, into a clear surface, their cover
    // kept in its alpha; the backdrop under them after.)
    std::fill(_reliefSurface.pixels.begin(), _reliefSurface.pixels.end(), uint8_t(0));
    const OrbitCamera cam = reliefCamera(r);
    _reliefRaster.begin(_reliefSurface);
    float x0 = 0;
    float y0 = 0;
    float x1 = float(_map.width * 2) * kTileSize;
    float y1 = float(_map.height * 2) * kTileSize;
    if (r.half > 0) {
        x0 = std::max(x0, r.sx - r.half), y0 = std::max(y0, r.sy - r.half);
        x1 = std::min(x1, r.sx + r.half), y1 = std::min(y1, r.sy + r.half);
    }
    std::vector<ViewVertex> poly;
    std::vector<ScreenVertex> projected;
    // The stamps' texels (in the zoom's bitmap's own texels, as the sheets
    // sample them): every sheet's, and the top sheet's alone.
    std::unordered_map<int64_t, Color> everySheet;
    std::unordered_map<int64_t, Color> topSheet;
    {
        const float t = float(_tricorderTexels);
        auto put = [&](std::unordered_map<int64_t, Color> &to, int ix, int iy, Color c) {
            to[(int64_t(iy) << 32) | uint32_t(ix)] = c;
        };
        const Color black{0, 0, 0};
        const Color white{255, 255, 255};
        for (const TricorderStamp &st : tricorderStamps) {
            const int cx = int(std::floor(st.x / kTileSize * t));
            const int cy = int(std::floor(st.y / kTileSize * t));
            if (st.kind == TricorderStamp::kCross) {
                for (int dy = -4; dy <= 4; ++dy)
                    for (int dx = -4; dx <= 4; ++dx) {
                        const bool arm = (dx == 0 && std::abs(dy) <= 3) || (dy == 0 && std::abs(dx) <= 3);
                        const bool edge =
                            (std::abs(dx) <= 1 && std::abs(dy) <= 4) || (std::abs(dy) <= 1 && std::abs(dx) <= 4);
                        if (arm || edge)
                            put(topSheet, cx + dx, cy + dy, arm ? white : black);
                    }
                continue;
            }
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx) {
                    const bool ring = std::max(std::abs(dx), std::abs(dy)) == 2;
                    const bool own = st.kind == TricorderStamp::kBuilding ? ring : !ring;
                    put(st.everySheet ? everySheet : topSheet, cx + dx, cy + dy, own ? st.colour : st.second);
                }
        }
        tricorderStamps.clear();
    }
    // Each sheet as the game has it (0x531560, 0x5321e0): a bitmap of the
    // zoom's texels over the tiles round the eye, its objects stamped in,
    // drawn as a textured square the card filters (bilinear), its empty
    // texels see-through; Reluva had worked out every screen pixel's
    // colour from the map itself, sheet by sheet (about 200 ms a frame
    // full screen, so the briefing's relief turned in steps), each texel
    // a hard-edged block. Drawn from the bottom up, each over those below.
    const int texels = _tricorderTexels;
    const int tx0 = int(std::floor(x0 / kTileSize));
    const int ty0 = int(std::floor(y0 / kTileSize));
    const int tilesX = int(std::ceil(x1 / kTileSize)) - tx0;
    const int tilesY = int(std::ceil(y1 / kTileSize)) - ty0;
    const int bw = std::max(tilesX, 0) * texels;
    const int bh = std::max(tilesY, 0) * texels;
    // (The sheets' own texels kept while the window, the zoom and the
    // blocks' classes stay: they change a tile at a time.)
    const std::array<int, 5> key{tx0, ty0, bw, bh, texels};
    if (key != _reliefSheetKey || _tricorderClasses != _reliefSheetClasses || _tricorderViews != _reliefSheetViews ||
        _tricorderScheme * 256 + _tricorderRace != _reliefSheetScheme ||
        _reliefSheets.size() != size_t(GmfMap::kLayers)) {
        _reliefSheetKey = key, _reliefSheetClasses = _tricorderClasses, _reliefSheetViews = _tricorderViews;
        _reliefSheetScheme = _tricorderScheme * 256 + _tricorderRace;
        _reliefSheets.assign(size_t(GmfMap::kLayers), std::vector<float>(size_t(bw) * size_t(bh) * 4, 0.0f));
        for (int layer = 0; layer < GmfMap::kLayers; ++layer)
            for (int j = 0; j < bh; ++j)
                for (int i = 0; i < bw; ++i) {
                    const float fu = float(tx0) + (float(i) + 0.5f) / float(texels);
                    const float fv = float(ty0) + (float(j) + 0.5f) / float(texels);
                    float *t = &_reliefSheets[size_t(layer)][(size_t(j) * size_t(bw) + size_t(i)) * 4];
                    uint8_t c[4];
                    if (tricorderColour(fu, fv, c, layer))
                        t[0] = c[0], t[1] = c[1], t[2] = c[2], t[3] = 1;
                }
    }
    std::vector<float> sheet; // (premultiplied, alpha 0-1)
    for (int layer = GmfMap::kLayers - 1; layer >= 0; --layer) {
        const float z = float(layer) * r.step;
        if (x1 <= x0 || y1 <= y0 || bw <= 0 || bh <= 0)
            break;
        // Its objects stamped in (the cross on the top sheet).
        sheet = _reliefSheets[size_t(layer)];
        for (const auto *m : {layer == GmfMap::kLayers - 1 ? &topSheet : nullptr, &everySheet})
            if (m)
                for (const auto &[k, c] : *m) {
                    const int i = int(uint32_t(k)) - tx0 * texels;
                    const int j = int(k >> 32) - ty0 * texels;
                    if (i >= 0 && j >= 0 && i < bw && j < bh) {
                        float *t = &sheet[(size_t(j) * size_t(bw) + size_t(i)) * 4];
                        t[0] = c.r, t[1] = c.g, t[2] = c.b, t[3] = 1;
                    }
                }
        poly.clear();
        for (const auto &[x, y] : {std::pair{x0, y0}, std::pair{x1, y0}, std::pair{x1, y1}, std::pair{x0, y1}})
            poly.push_back(cam.toView(Vec{x, y, z}, x / kTileSize, y / kTileSize));
        clipNearInPlace(poly, cam.nearZ);
        if (poly.size() < 3)
            continue;
        projected.clear();
        for (const auto &p : poly)
            projected.push_back(cam.project(p));
        auto shade = [&](float u, float v, uint8_t *out) {
            const float px = (u - float(tx0)) * float(texels) - 0.5f;
            const float py = (v - float(ty0)) * float(texels) - 0.5f;
            const int ix = int(std::floor(px));
            const int iy = int(std::floor(py));
            const float ax = px - float(ix);
            const float ay = py - float(iy);
            float acc[4] = {0, 0, 0, 0};
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    const int sx = std::clamp(ix + dx, 0, bw - 1);
                    const int sy = std::clamp(iy + dy, 0, bh - 1);
                    const float wgt = (dx ? ax : 1 - ax) * (dy ? ay : 1 - ay);
                    const float *t = &sheet[(size_t(sy) * size_t(bw) + size_t(sx)) * 4];
                    for (int k = 0; k < 4; ++k)
                        acc[k] += wgt * t[k];
                }
            if (acc[3] <= 0.004f)
                return false;
            // Under what the sheets above already cover of the pixel.
            const float left = 1 - float(out[3]) / 255.0f;
            for (int k = 0; k < 3; ++k)
                out[k] = uint8_t(std::min(255.0f, float(out[k]) + left * acc[k] + 0.5f));
            const float cover = 1 - left * (1 - acc[3]);
            out[3] = uint8_t(std::min(255.0f, cover * 255.0f + 0.5f));
            return cover >= 0.996f; // (covered: the sheets below skip it)
        };
        for (size_t i = 1; i + 1 < projected.size(); ++i)
            _reliefRaster.drawTriangle(projected[0], projected[i], projected[i + 1], shade);
    }
    // Black where no sheet is, the full-screen one with a dark-blue grid
    // (a recording of the game: lines every 20 pixels of its 640 x 480,
    // about 10, 30, 60); a backdrop given, it instead (a briefing's, the
    // race's wallpaper). Under the sheets, as far as they leave it.
    {
        const bool tiled = r.backdrop && !r.backdrop->rgba.empty() && r.backdrop->width > 0 && r.backdrop->height > 0;
        for (int y = 0; y < r.h; ++y) {
            uint8_t *row = _reliefSurface.row(y);
            const uint8_t *src =
                tiled ? &r.backdrop->rgba[size_t((r.y + y) % r.backdrop->height) * size_t(r.backdrop->width) * 4]
                      : nullptr;
            for (int x = 0; x < r.w; ++x, row += 4) {
                uint8_t b[3];
                if (src) {
                    const uint8_t *p = src + size_t((r.x + x) % r.backdrop->width) * 4;
                    b[0] = p[0], b[1] = p[1], b[2] = p[2];
                } else {
                    const bool line = r.grid > 0 && ((r.x + x) % r.grid == 0 || (r.y + y) % r.grid == 0);
                    b[0] = line ? 10 : 0, b[1] = line ? 30 : 0, b[2] = line ? 60 : 0;
                }
                const int left = 255 - row[3];
                for (int k = 0; k < 3; ++k)
                    row[k] = uint8_t(std::min(255, row[k] + (b[k] * left + 127) / 255));
                row[3] = 255;
            }
        }
    }
    for (int y = 0; y < r.h; ++y) {
        if (r.y + y < 0 || r.y + y >= s.h)
            continue;
        const int from = std::max(0, -r.x);
        const int to = std::min(r.w, s.w - r.x);
        if (to > from)
            std::copy_n(_reliefSurface.row(y) + from * 4, size_t(to - from) * 4, s.row(r.y + y) + (r.x + from) * 4);
    }
}

bool MapViewer::reliefPoint(const Relief &r, float wx, float wy, int &px, int &py) const {
    const OrbitCamera cam = reliefCamera(r);
    const int layers = groundLayers(wx / kTileSize, wy / kTileSize);
    if (r.half > 0 && (std::fabs(wx - r.sx) > r.half || std::fabs(wy - r.sy) > r.half))
        return false; // (off the sheet)
    const ViewVertex v = cam.toView(Vec{wx, wy, float(std::max(layers - 1, 0)) * r.step});
    if (v.z < cam.nearZ)
        return false;
    const ScreenVertex p = cam.project(v);
    px = r.x + int(std::floor(p.x)), py = r.y + int(std::floor(p.y));
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}

bool MapViewer::reliefToWorld(const Relief &r, int px, int py, float &wx, float &wy) const {
    const OrbitCamera cam = reliefCamera(r);
    // The ray through the pixel's centre, down through the sheets: the
    // first with ground where it meets it, else the lowest.
    const float dx = (float(px - r.x) + 0.5f - cam.halfW) / cam.focal;
    const float dy = (cam.halfH - (float(py - r.y) + 0.5f)) / cam.focal;
    const Vec dir = cam.right * dx + cam.up * dy + cam.forward;
    if (dir.z >= 0)
        return false;
    for (int layer = GmfMap::kLayers - 1; layer >= 0; --layer) {
        const float t = (float(layer) * r.step - cam.eye.z) / dir.z;
        wx = cam.eye.x + dir.x * t, wy = cam.eye.y + dir.y * t;
        if (layer == 0 || layerCode(wx / kTileSize, wy / kTileSize, layer))
            break;
    }
    if (r.half > 0 && (std::fabs(wx - r.sx) > r.half || std::fabs(wy - r.sy) > r.half))
        return false; // (off the sheet)
    return wx >= 0 && wy >= 0 && wx < float(_map.width * 2) * kTileSize && wy < float(_map.height * 2) * kTileSize;
}

void MapViewer::pan(float right, float forward) {
    const float fx = -std::sin(_yaw);
    const float fy = std::cos(_yaw);
    _locked = _following = false;
    centreOn(_targetX + fx * forward + fy * right, _targetY + fy * forward - fx * right);
}

void MapViewer::cameraPosition(int &a, int &b) const {
    a = std::clamp(int(_targetY / kBlockSize * 8), 0, std::max(0, _map.height * 8 - 1));
    b = std::clamp(int(_targetX / kBlockSize * 8), 0, std::max(0, _map.width * 8 - 1));
}

float MapViewer::heading() const {
    float d = std::fmod(_yaw * 180.0f / kPi, 360.0f);
    return d < 0 ? d + 360.0f : d;
}

std::string MapViewer::mapArchive() const {
    return _maps.empty() ? std::string() : fs::toUtf8(_archives[_maps[size_t(_current)].archive]->path().filename());
}

void MapViewer::resetView() {
    _targetX = float(_map.width) * kBlockSize / 2;
    _targetY = float(_map.height) * kBlockSize / 2;
    _targetZ = 0;
    _yaw = 0, _roll = 0;
    _pitch = 50.0f * kPi / 180.0f;
    _distance = std::max(1.0f, float(std::max(_map.width, _map.height)) * kBlockSize * 0.9f);
    _dirty = true;
}

// A tile's ground model, decoded once per map, with its textures. Which
// textures the game gives ground tiles isn't known (see
// docs/formats/newworlds/gmf.md); chooseGroundTextures picks them by role.
const MapViewer::TileModel &MapViewer::tileModel(uint32_t index) {
    auto found = _tileModels.find(index);
    if (found != _tileModels.end())
        return found->second;
    TileModel &m = _tileModels[index];
    if (index >= _archiveModels.size() || _archiveModels[index] == kNoModel)
        m.error = "no model numbered " + std::to_string(index);
    else
        loadModel(_archiveModels[index], m, true);
    return m;
}

void MapViewer::loadModel(size_t entryIndex, TileModel &m, bool ground) {
    CatArchive &cat = *_archives[_maps[size_t(_current)].archive];
    const auto &entry = cat.entries()[entryIndex];
    m.name = entry.name;
    std::vector<uint8_t> data;
    if (Error err = cat.read(entry, data)) {
        m.error = err.message;
        return;
    }
    prepareModel(data, m, ground, false);
}

void MapViewer::prepareModel(const std::vector<uint8_t> &geoData, TileModel &m, bool ground, bool building) {
    std::vector<uint8_t> data;
    if (Error err = parseGeo(geoData, m.geo)) {
        m.error = err.message;
        return;
    }
    bool first = true;
    for (const auto &part : m.geo.parts)
        for (const auto &v : part.vertices) {
            m.lowZ = first ? v.z : std::min(m.lowZ, v.z), m.highZ = first ? v.z : std::max(m.highZ, v.z);
            first = false;
        }
    for (const auto &face : m.geo.faces) {
        const auto &verts = m.geo.parts[face.part].vertices;
        Vec n{0, 0, 0}; // Newell's method
        for (size_t i = 0; i < face.corners.size(); ++i) {
            const auto &a = verts[face.corners[i].vertex];
            const auto &b = verts[face.corners[(i + 1) % face.corners.size()].vertex];
            n.x += (a.y - b.y) * (a.z + b.z);
            n.y += (a.z - b.z) * (a.x + b.x);
            n.z += (a.x - b.x) * (a.y + b.y);
        }
        n = normalize(n);
        m.faceNormals.push_back({n.x, n.y, n.z});
    }

    size_t needed = 0;
    for (const auto &face : m.geo.faces)
        needed = std::max<size_t>(needed, face.corners.back().extra[4] + 1);
    std::string folder;
    std::string stem;
    std::string ext;
    splitName(m.name, folder, stem, ext);
    std::vector<const TextureFile *> slots;
    if (ground && groundMaterials(m, folder, stem, needed))
        return;
    if (ground) {
        // Ground tiles without a material list Reluva can read: by the role
        // of each slot's faces (ground_textures.h).
        std::vector<std::string> planet;
        for (const TextureFile &t : _textureFiles)
            if (t.folder == folder)
                planet.push_back(t.stem);
        for (const std::string &want : chooseGroundTextures(stem, m.geo, planet)) {
            const TextureFile *found = nullptr;
            for (const TextureFile &t : _textureFiles)
                if (t.folder == folder && t.stem == want)
                    found = &t;
            slots.push_back(found);
        }
    } else {
        slots = findModelTextures(m.name, _textureFiles, needed);
        if (building) {
            addDoorTextures(m.geo, m.name, _textureFiles, slots);
            addPadTextures(m.geo, m.name, _textureFiles, slots);
        }
    }
    // A unit's or building's model description names each slot's texture set, and
    // which slots add the environment map (mdl.h); the textures by name are
    // for models whose list Reluva can't read.
    if (!ground) {
        const std::vector<MdlMaterial> materials = _modelDescriptions.materials(m.name, needed);
        if (materials.size() >= needed && bindTextureSets(materials, needed, m))
            return;
    }
    for (const TextureFile *t : slots) {
        Texture tex;
        if (t) {
            CatArchive &tcat = *_archives[t->ref.archive];
            if (tcat.read(tcat.entries()[t->ref.entry], data) || decodeTexture(data, tex))
                tex = Texture{};
        }
        m.textures.push_back(std::move(tex));
        m.textureNames.push_back(t ? t->stem : "?");
    }
}

// A ground tile's textures as the game binds them: its model description in
// misc.cat (mdl/<planet>/<name>.mdl, the .geo's name without the
// underscore: ice_01 ice01, vol_01 volc01) lists each texture slot's
// texture set (mdl.h mdlMaterials), and each set's level 0 is the texture.
// False if the model description, its list or a texture isn't found.
bool MapViewer::groundMaterials(TileModel &m, const std::string &folder, const std::string &stem, size_t slots) {
    if (slots == 0)
        return false;
    return bindMaterials(groundMdlName(folder, stem), slots, m);
}

void MapViewer::setPlanet(const PlanetInfo *planet) {
    _planet = planet;
    loadSky();
    loadEnvironmentMap();
    _dirty = true;
}

// The planet's environment map. The model descriptions all name glblgame's
// ice_env pair; STNW.exe swaps in the planet's own pair by its terrain
// (the switch at 0x4e4d40: ice, des, vlc, alp, red, aln for terrains 1-6).
// .eb0 is the upper half of the world seen in a reflection, .eb1 the lower
// (exe-tables.md#environment-maps).
void MapViewer::loadEnvironmentMap() {
    _envMap[0] = _envMap[1] = Texture{};
    static constexpr const char *kNames[] = {"ice", "des", "vlc", "alp", "red", "aln"};
    if (!_planet || _planet->terrain < 1 || _planet->terrain > 6)
        return;
    for (const auto &a : _archives) {
        if (a->number() != 23)
            continue;
        for (int half = 0; half < 2; ++half) {
            const CatEntry *entry =
                a->find(std::string("lbp/txr/") + kNames[_planet->terrain - 1] + "_env.eb" + char('0' + half));
            std::vector<uint8_t> data;
            if (!entry || a->read(*entry, data) || decodeTexture(data, _envMap[half]))
                _envMap[half] = Texture{};
        }
    }
}

void MapViewer::loadSky() {
    _skyMain = TileModel{}, _skyBand = TileModel{};
    if (!_planet || _planet->sky < 1 || _planet->sky > 12)
        return;
    CatArchive *global = nullptr;
    for (const auto &a : _archives)
        if (a->number() == 23)
            global = a.get();
    if (!global)
        return;
    char number[8];
    std::snprintf(number, sizeof number, "%02d", _planet->sky - 1);
    const bool first = _planet->sky == 1;
    const std::pair<TileModel *, std::pair<const char *, std::string>> parts[] = {
        {&_skyMain,
         {first ? "geo/map/skymain.geo" : "geo/map/skym01.geo", std::string("mdl/sky/skym") + number + ".mdl"}},
        {&_skyBand,
         {first ? "geo/map/skyband.geo" : "geo/map/skyb01.geo", std::string("mdl/sky/skyb") + number + ".mdl"}}};
    for (const auto &[model, names] : parts) {
        const CatEntry *entry = global->find(names.first);
        std::vector<uint8_t> data;
        model->name = names.first;
        if (!entry || global->read(*entry, data) || parseGeo(data, model->geo)) {
            *model = TileModel{};
            continue;
        }
        size_t slots = 0;
        for (const auto &face : model->geo.faces)
            slots = std::max<size_t>(slots, face.corners.back().extra[4] + 1);
        model->faceNormals.assign(model->geo.faces.size(), Vec3{0, 0, 1});
        if (!bindMaterials(names.second, slots, *model))
            *model = TileModel{};
    }
}

// A model's textures from its model description's material list (mdl.h): each
// slot's texture set's level 0, or a one-texel texture of a colour slot's
// colour. False if the model description, its list or a texture isn't found.
bool MapViewer::bindMaterials(const std::string &mdlName, size_t slots, TileModel &m) {
    auto archive = [&](uint32_t number) -> CatArchive * {
        for (const auto &a : _archives)
            if (a->number() == int(number))
                return a.get();
        return nullptr;
    };
    CatArchive *misc = archive(0);
    const CatEntry *entry = misc ? misc->find(mdlName) : nullptr;
    std::vector<uint8_t> data;
    if (!entry || misc->read(*entry, data))
        return false;
    const std::vector<MdlMaterial> materials = mdlMaterials(data, slots);
    m.slotLayers = mdlSlotLayers(data, slots);
    return materials.size() >= slots && bindTextureSets(materials, slots, m);
}

// A texture set's level 0 (its first texture child), with its smaller
// levels (the children after it, each half the last) in tex.mips; false if
// it isn't found.
bool MapViewer::textureSetLevel(uint32_t id, Texture &tex, std::string *name) {
    for (const auto &a : _archives) {
        if (a->number() != int(id >> 24))
            continue;
        const CatEntry *set = a->findById(id);
        if (!set)
            continue;
        const int index = int(set - a->entries().data());
        bool first = true;
        for (const CatEntry &e : a->entries()) {
            if (e.parent != index || e.tag != cattag::kTexture)
                continue;
            std::vector<uint8_t> data;
            if (first) {
                if (name)
                    *name = e.name;
                if (a->read(e, data) || decodeTexture(data, tex))
                    return false;
                tex.mips.clear();
                first = false;
                continue;
            }
            const Texture &last = tex.mips.empty() ? tex : tex.mips.back();
            Texture level;
            if (a->read(e, data) || decodeTexture(data, level) || level.width != std::max(1, last.width / 2) ||
                level.height != std::max(1, last.height / 2))
                break;
            tex.mips.push_back(std::move(level));
        }
        return !first;
    }
    return false;
}

const Texture *MapViewer::billboard(uint32_t set) {
    auto [it, added] = _billboards.try_emplace(set);
    if (added && !textureSetLevel(set, it->second))
        it->second = Texture{};
    return it->second.rgba.empty() ? nullptr : &it->second;
}

// The textures of a material list's first `slots` materials: each texture
// set's level 0, or a one-texel texture of a colour. False if a set isn't
// found.
bool MapViewer::bindTextureSets(const std::vector<MdlMaterial> &materials, size_t slots, TileModel &m) {
    auto levelZero = [&](uint32_t id, Texture &tex, std::string &name) { return textureSetLevel(id, tex, &name); };
    std::vector<Texture> textures;
    std::vector<Texture> ownEnv(slots);
    std::vector<std::vector<Texture>> sheetFrames;
    std::vector<std::string> names;
    std::vector<uint8_t> envSlots;
    std::vector<uint8_t> glowSlots;
    for (size_t k = 0; k < slots; ++k)
        envSlots.push_back(!materials[k].env ? 0
                           : materials[k].kind == kMdlEnvironmentMap || materials[k].kind == kMdlFixedEnvironmentMap
                               ? 2
                               : 1);
    for (size_t k = 0; k < slots; ++k) {
        const MdlMaterial &mat = materials[k];
        Texture tex;
        if (mat.isColour()) {
            tex.width = tex.height = 1;
            for (size_t i = 0; i < 3; ++i)
                tex.rgba.push_back(uint8_t(std::clamp(mat.colour[i] * 255.0f + 0.5f, 0.0f, 255.0f)));
            tex.rgba.push_back(255);
            textures.push_back(std::move(tex));
            names.push_back("colour");
            glowSlots.push_back(0);
            continue;
        }
        std::string levelName;
        if (!levelZero(mat.textureSet, tex, levelName))
            return false;
        if (mat.envSet) {
            if (!levelZero(mat.envSet, ownEnv[k], levelName))
                return false;
        }
        // An animated sheet (a door opening): its frames, row by row
        // (0x513670: frame n at column n mod columns, row n / columns), the
        // object's own counter choosing (a transport's door, Unit::door);
        // the first shown by default.
        if ((mat.columns > 1 || mat.rows > 1) && tex.width >= int(mat.columns) && tex.height >= int(mat.rows)) {
            const int fw = tex.width / int(mat.columns);
            const int fh = tex.height / int(mat.rows);
            std::vector<Texture> frames;
            for (int n = 0; n < int(mat.columns * mat.rows); ++n) {
                const int cx = (n % int(mat.columns)) * fw;
                const int cy = (n / int(mat.columns)) * fh;
                Texture frame = tex;
                frame.width = fw, frame.height = fh;
                frame.rgba.clear(), frame.alpha.clear(), frame.mips.clear();
                for (int y = 0; y < fh; ++y) {
                    const size_t row = size_t(cy + y) * size_t(tex.width) + size_t(cx);
                    frame.rgba.insert(frame.rgba.end(), tex.rgba.begin() + long(row * 4),
                                      tex.rgba.begin() + long((row + size_t(fw)) * 4));
                    if (!tex.alpha.empty())
                        frame.alpha.insert(frame.alpha.end(), tex.alpha.begin() + long(row),
                                           tex.alpha.begin() + long(row + size_t(fw)));
                }
                frames.push_back(std::move(frame));
            }
            tex = frames[0];
            sheetFrames.resize(slots);
            sheetFrames[k] = std::move(frames);
        }
        // (An environment-mapped slot keeps it: the map shows through
        // where it is clear, envShade.)
        // (A glowing slot's alpha is its unlit layer's, makeShade.)
        const bool glows = mat.glowSet != 0 && mat.glowSet == mat.textureSet && !tex.alpha.empty() && !envSlots[k];
        glowSlots.push_back(glows);
        // A plain slot alone keeps its alpha: the game blends it by that and
        // drops its clear texels (mdl.h). A layered one's first layer is
        // opaque.
        if (mat.kind == kMdlOpaqueTexture && !envSlots[k] && !glows && mat.layered) {
            tex.alpha.clear();
            for (Texture &level : tex.mips)
                level.alpha.clear();
        }
        std::string tfolder;
        std::string tstem;
        std::string text;
        splitName(levelName, tfolder, tstem, text);
        textures.push_back(std::move(tex));
        names.push_back(tstem);
    }
    m.textures = std::move(textures);
    m.textureNames = std::move(names);
    m.envSlots = std::move(envSlots);
    m.ownEnv = std::move(ownEnv);
    m.glowSlots = std::move(glowSlots);
    m.sheetFrames = std::move(sheetFrames);
    // The decor's kind (0x15: trees, bushes): no lighting by its faces
    // (its class's light step is empty) but every vertex the scene's
    // sprite light, the planet's ambient and half its diffuse (0x512dc0
    // taking 0x65e594, set at 0x501ad5).
    m.flatLitSlots.assign(slots, 0);
    for (size_t k = 0; k < slots; ++k)
        m.flatLitSlots[k] = materials[k].kind == 0x15;
    return true;
}

// The ground's height at a point: the highest face of the tile there.
float MapViewer::groundHeight(float x, float y) {
    const int tx = int(std::floor(x / kTileSize));
    const int ty = int(std::floor(y / kTileSize));
    const int t = tileAt(tx, ty);
    if (t < 0)
        return 0;
    const GmfMap::Tile &tile = _map.tiles[size_t(t)];
    const TileModel &m = tileModel(tile.model);
    if (!m.error.empty())
        return 0;
    // Into the model's own frame: undo the tile's turn.
    float lx = x - (float(tx) + 0.5f) * kTileSize;
    float ly = y - (float(ty) + 0.5f) * kTileSize;
    for (int k = 0; k < tile.rotation; ++k) {
        const float t0 = lx;
        lx = ly;
        ly = -t0;
    }
    return geoGroundHeight(m.geo, lx, ly);
}

float MapViewer::groundHeight(float x, float y, int mask) {
    const int tx = int(std::floor(x / kTileSize));
    const int ty = int(std::floor(y / kTileSize));
    const int t = tileAt(tx, ty);
    if (t < 0)
        return 0;
    const GmfMap::Tile &tile = _map.tiles[size_t(t)];
    const TileModel &m = tileModel(tile.model);
    if (!m.error.empty())
        return 0;
    float lx = x - (float(tx) + 0.5f) * kTileSize;
    float ly = y - (float(ty) + 0.5f) * kTileSize;
    for (int k = 0; k < tile.rotation; ++k) {
        const float t0 = lx;
        lx = ly;
        ly = -t0;
    }
    float z = 0;
    return geoLayerHeight(m.geo, m.slotLayers, mask, lx, ly, z) ? z : geoGroundHeight(m.geo, lx, ly);
}

MapViewer::Vec3 MapViewer::groundNormal(float x, float y) {
    const int tx = int(std::floor(x / kTileSize));
    const int ty = int(std::floor(y / kTileSize));
    const int t = tileAt(tx, ty);
    if (t < 0)
        return {0, 0, 1};
    const GmfMap::Tile &tile = _map.tiles[size_t(t)];
    const TileModel &m = tileModel(tile.model);
    if (!m.error.empty())
        return {0, 0, 1};
    float lx = x - (float(tx) + 0.5f) * kTileSize;
    float ly = y - (float(ty) + 0.5f) * kTileSize;
    for (int k = 0; k < tile.rotation; ++k) {
        const float t0 = lx;
        lx = ly;
        ly = -t0;
    }
    // Back out of the model's frame: the tile's turn.
    Vec3 n = geoGroundNormal(m.geo, lx, ly);
    for (int k = 0; k < tile.rotation; ++k) {
        const float t0 = n.x;
        n.x = -n.y;
        n.y = t0;
    }
    return n;
}

// The map's placed objects, each at the centre of its square on the block's
// 16 x 16 grid (its movement node's middle), on the ground. (Bits 8-11 of
// its entry pick a matrix the game leaves as identity: no effect.)
void MapViewer::placeScenery() {
    _placed.clear();
    _sceneryModels.clear();
    CatArchive &cat = *_archives[_maps[size_t(_current)].archive];
    // The terrain: the planet's, else the archive's (icewrld ... alnwrld).
    int terrain = _planet ? _planet->terrain : 0;
    if (!terrain) {
        static constexpr std::pair<const char *, int> kArchives[] = {{"icewrld", 1}, {"deswrld", 2}, {"vlcwrld", 3},
                                                                     {"alpwrld", 4}, {"redwrld", 5}, {"alnwrld", 6}};
        const std::string file = fs::toUtf8(cat.path().filename());
        for (const auto &[prefix, t] : kArchives)
            if (file.rfind(prefix, 0) == 0)
                terrain = t;
    }
    // Each slot's model, as the decor tables give it, loaded once by name.
    auto model = [&](const std::string &name) -> const TileModel * {
        if (name.empty())
            return nullptr;
        auto [it, added] = _decorByName.try_emplace(name, -1);
        if (added)
            for (size_t entry : _archiveModels) {
                if (entry == kNoModel)
                    continue;
                const std::string &full = cat.entries()[entry].name;
                std::string folder;
                std::string stem;
                std::string ext;
                splitName(full, folder, stem, ext);
                if (stem != name || full.find("/lod/") != std::string::npos)
                    continue;
                it->second = int(_sceneryModels.size());
                loadModel(entry, _sceneryModels[it->second], false);
                break;
            }
        if (it->second < 0)
            return nullptr;
        const TileModel &m = _sceneryModels[it->second];
        return m.error.empty() ? &m : nullptr;
    };
    _decorByName.clear();
    _billboards.clear();
    const float square = kBlockSize / 16;
    for (const auto &o : _map.scenery) {
        const bool down = o.slot >= 16 && std::find(_knockedDown.begin(), _knockedDown.end(),
                                                    std::pair<int, int>{o.bx, o.by}) != _knockedDown.end();
        const int slot = down ? o.slot - 16 : o.slot;
        const TileModel *m = model(decorModel(terrain, slot));
        if (!m)
            continue;
        const float x = (float(o.bx * 16 + o.x) + 0.5f) * square;
        const float y = (float(o.by * 16 + o.y) + 0.5f) * square;
        // At its size, as STNW.exe's decor draw (0x4fae90) sets it: slots
        // 0-15 (bushes, rocks, specimens; and what is knocked down) laid on
        // the ground's slope at its node, 5 units out along the normal;
        // 16-31 (the solid decor) upright and unturned. Its shadow first,
        // under it, always on the slope. Its height is its own node
        // layer's (word bits 17-18: masks 2, 4, 8, and 1 for none;
        // 0x4f60a0), its slope the top surface's.
        const int layer = (o.type >> 1) & 3;
        const float z = groundHeight(x, y, layer == 3 ? 1 : 1 << (layer + 1));
        const float scale = decorScale(o.size);
        const Vec3 n = groundNormal(x, y);
        Placed p{{x, y, z}, 0, nullptr, 1, {}};
        p.scale = scale, p.decor = true, p.normal = n;
        const Vec3 lifted{x + 5 * n.x, y + 5 * n.y, z + 5 * n.z};
        if (const TileModel *shadow = model(decorShadow(terrain, slot))) {
            p.model = shadow, p.onSlope = true, p.position = lifted;
            _placed.push_back(p);
        }
        p.model = m, p.billboard = decorBillboard(terrain, slot);
        p.onSlope = slot < 16;
        p.position = p.onSlope ? lifted : Vec3{x, y, z};
        _placed.push_back(p);
    }
}

// No trees or rocks under a building.
void MapViewer::updateHidden() {
    _hidden.assign(_placed.size(), false);
    for (size_t i = 0; i < _placed.size(); ++i) {
        const Vec3 &p = _placed[i].position;
        for (const auto &[x, y, hw, hh] : _buildingAreas)
            if (std::fabs(p.x - x) < hw && std::fabs(p.y - y) < hh)
                _hidden[i] = true;
    }
}

const MapViewer::TileModel &MapViewer::namedModel(const std::string &name, bool building) {
    auto [it, added] = _buildingModels.try_emplace(name);
    TileModel &m = it->second;
    if (!added)
        return m;
    m.name = name;
    m.error = "not in the archives";
    for (const auto &a : _archives)
        if (const CatEntry *e = a->find(name)) {
            std::vector<uint8_t> data;
            m.error.clear();
            if (Error err = a->read(*e, data))
                m.error = err.message;
            else
                prepareModel(data, m, false, building);
            break;
        }
    return m;
}

// A unit model's shadow outline: the first _s model the archive stores
// after it, among its own variants (its low-detail _l, a second stage's
// _b): mostly <stem>_s, but fapc2's is fapc_s, workbee's fwb_s, fconbee's
// conbee_s, the Metar mj_a's mj_s. (Reluva had looked for <stem>_s alone,
// and sixteen types, the Federation's armed APC among them, went without.)
const std::string &MapViewer::shadowName(const std::string &model) {
    auto [it, added] = _shadowNames.try_emplace(model);
    if (!added)
        return it->second;
    it->second = model.size() > 4 ? model.substr(0, model.size() - 4) + "_s.geo" : model;
    for (const auto &a : _archives)
        if (const CatEntry *e = a->find(model)) {
            const auto &all = a->entries();
            auto variant = [](const std::string &n) {
                return n.size() > 6 && n.compare(n.size() - 4, 4, ".geo") == 0 && n[n.size() - 6] == '_' &&
                       std::string_view("lbsp").find(n[n.size() - 5]) != std::string_view::npos;
            };
            for (size_t i = size_t(e - all.data()) + 1;
                 i < all.size() && i <= size_t(e - all.data()) + 4 && variant(all[i].name); ++i)
                if (all[i].name[all[i].name.size() - 5] == 's') {
                    it->second = all[i].name;
                    break;
                }
            break;
        }
    return it->second;
}

// A model's extent across x and y, and the middle of it.
static void modelBounds(const GeoModel &geo, float &w, float &h, float &cx, float &cy) {
    float x0 = 0;
    float x1 = 0;
    float y0 = 0;
    float y1 = 0;
    bool any = false;
    for (const auto &part : geo.parts)
        for (const auto &v : part.vertices) {
            if (!any)
                x0 = x1 = v.x, y0 = y1 = v.y, any = true;
            x0 = std::min(x0, v.x), x1 = std::max(x1, v.x), y0 = std::min(y0, v.y), y1 = std::max(y1, v.y);
        }
    w = x1 - x0, h = y1 - y0, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
}

float MapViewer::modelRadius(const std::string &name) {
    const TileModel &m = namedModel(name);
    return m.error.empty() ? m.geo.radius : 0.0f;
}

float MapViewer::modelDepth(const std::string &name) {
    const TileModel &m = namedModel(name);
    return m.error.empty() ? std::max(0.0f, -m.geo.zMin) : 0.0f;
}

float MapViewer::modelTop(const std::string &name) {
    const TileModel &m = namedModel(name);
    return m.error.empty() ? std::max(0.0f, m.geo.zMax) : 0.0f;
}

std::pair<float, float> MapViewer::modelSize(const std::string &name) {
    const TileModel &m = namedModel(name);
    float w = 0;
    float h = 0;
    float cx = 0;
    float cy = 0;
    if (m.error.empty())
        modelBounds(m.geo, w, h, cx, cy);
    return {w, h};
}

void MapViewer::setBuildings(const std::vector<Building> &buildings) {
    _buildings.clear();
    _buildingAreas.clear();
    for (const Building &b : buildings) {
        const TileModel &m = namedModel(b.model);
        if (!m.error.empty())
            continue;
        float w = 0;
        float h = 0;
        float cx = 0;
        float cy = 0;
        modelBounds(m.geo, w, h, cx, cy);
        // Row first, as lookAt; the model's own origin there, standing on
        // the ground (an upgrade's the same spot). A recording of F1's
        // vehicle yard placed (2026-11-16: fvpy_a, its origin 1318 and 748
        // from its middle) shows the game so: the placement ghost, in the
        // model's own facing, and the building, half a turn round, both
        // turned about the pointer's spot, so the yard rose half its width
        // aside from its ghost. Reluva had centred every model's bounds on
        // the spot.
        // (A half turn more than its model's axes: the game stands every
        // building so, as the recordings of R8 show its hub and the rest,
        // seen from the side the models' own -y faces.)
        const float angle = float(b.turn + 2) * kPi / 2;
        const float cs = std::cos(angle);
        const float sn = std::sin(angle);
        const float x = float(b.b) / 8 * kBlockSize;
        const float y = float(b.a) / 8 * kBlockSize;
        // (Raised by as much as its model reaches below its origin, its
        // bottom on the ground: STNW.exe's model component sets an object's
        // z to at least the ground's plus that, 0x5d64e0, 0x5d66cb. The
        // Klingon hub's reaches 1531 down; Reluva had sunk it so far.)
        const float ground = groundHeight(float(b.b) / 8 * kBlockSize, float(b.a) / 8 * kBlockSize) +
                             std::max(0.0f, -m.geo.zMin) * b.scale;
        _buildings.push_back({{x, y, ground}, angle, &m, b.progress, b.builder, b.builders});
        _buildings.back().scale = b.scale;
        // Its site: the deconstructed model, <stem>_d (<stem>d after a
        // letter stage, fcy_bd; prostor's prost_d, landpad's landpd_d).
        {
            std::string stem = b.model.substr(0, b.model.size() - 4);
            const size_t slash = stem.rfind('/') + 1;
            const std::string base = stem.substr(slash);
            const bool lettered = base.size() > 2 && base[base.size() - 2] == '_' &&
                                  std::isalpha(static_cast<unsigned char>(base.back()));
            stem = stem.substr(0, slash) + (base == "prostor"   ? "prost_d"
                                            : base == "landpad" ? "landpd_d"
                                            : lettered          ? base + "d"
                                                                : base + "_d");
            if (b.model.size() > 4 && b.model.compare(b.model.size() - 4, 4, ".geo") == 0)
                if (const TileModel &site = namedModel(stem + ".geo");
                    site.error.empty() && site.geo.sections.size() == 4) {
                    _buildings.back().site = &site;
                    _buildings.back().siteFaces = constructionFaces(site.geo);
                }
        }
        _buildings.back().sections = b.sections;
        const bool across = b.turn % 2 != 0;
        const bool gone = b.progress < 0;
        // (Its area round what's seen of it: the model's middle, turned.)
        _buildingAreas.push_back({x + (cx * cs - cy * sn) * b.scale, y + (cx * sn + cy * cs) * b.scale,
                                  gone ? 0 : (across ? h : w) / 2 + 512, gone ? 0 : (across ? w : h) / 2 + 512});
    }
    updateHidden();
    _dirty = _sceneChanged = true;
}

const MapViewer::Motion &MapViewer::motionOf(const std::string &model) {
    auto [it, added] = _motions.try_emplace(model);
    if (added && _modelDescriptions.find(model, it->second.mdl)) {
        it->second.animations = _modelDescriptions.animations(model, it->second.mdl);
        it->second.turret = hasTurret(it->second.mdl);
    }
    return it->second;
}

void MapViewer::setBuildingProgress(size_t i, float progress, int builders, const std::array<float, 4> *sections) {
    if (i < _buildings.size() && _buildings[i].progress != progress) {
        _buildings[i].progress = progress;
        _dirty = _sceneChanged = true;
    }
    if (i < _buildings.size() && sections && _buildings[i].sections != *sections) {
        _buildings[i].sections = *sections;
        _dirty = _sceneChanged = true;
    }
    if (i < _buildings.size() && builders >= 0 && _buildings[i].builders != builders) {
        _buildings[i].builders = builders;
        _dirty = _sceneChanged = true;
    }
}

void MapViewer::setGhost(const std::string &model, int a, int b, bool valid) {
    const TileModel *m = model.empty() ? nullptr : &namedModel(model);
    if (!m || !m->error.empty()) {
        if (_ghost)
            _dirty = true;
        _ghost.reset();
        return;
    }
    // (Its model's origin at the spot, in the model's own facing: the
    // building put up there stands half a turn round about it.)
    const float x = float(b) / 8 * kBlockSize;
    const float y = float(a) / 8 * kBlockSize;
    // (Standing on its base, as the building does: lifted by its model's
    // depth below its origin, 0x54159e, the field the building's lift
    // reads, 0x5d64c7. Reluva had sunk it, its pad and lower floor under
    // the ground.)
    _ghost = Placed{{x, y, groundHeight(x, y) + std::max(0.0f, -m->geo.zMin)}, 0, m, 1, {}};
    _ghostValid = valid;
    _dirty = true;
}

float MapViewer::groundAt(int a, int b) {
    const float x = float(b) / 8 * kBlockSize;
    const float y = float(a) / 8 * kBlockSize;
    if (tileAt(int(std::floor(x / kTileSize)), int(std::floor(y / kTileSize))) < 0)
        return std::numeric_limits<float>::quiet_NaN();
    return groundHeight(x, y);
}

int MapViewer::depositAt(int bx, int by) const {
    if (bx < 0 || by < 0 || bx >= _map.width || by >= _map.height)
        return 0;
    return _map.cells[size_t(by) * size_t(_map.width) + size_t(bx)].deposit();
}

int MapViewer::depositAmount(int bx, int by) const {
    if (bx < 0 || by < 0 || bx >= _map.width || by >= _map.height)
        return 0;
    return _map.cells[size_t(by) * size_t(_map.width) + size_t(bx)].value & 0xfff;
}

int MapViewer::tileAt(int tx, int ty) const {
    return newworlds::tileAt(_map, tx, ty);
}

// The game's views: how far and how steeply the camera looks at its
// target. STNW.exe's camera modes (0x84f024; set at 0x5d3bb8, each with a
// height and a view direction): 1 28000 and 2 15000 looking 45 degrees
// down, 3 40000 and 4 15000 straight down, 5 16000 and 6 8000 lower; a
// mission starts in mode 2 (0x4de9d0 asks for it, 0x84f030).
// (Whether the height is the eye's above the target or its distance from
// it isn't settled: Reluva takes it as the height.)
namespace {
struct ViewShape {
    float distance;
    float pitch;
};
// The game's isometric cameras (exe.md#cameras): F2 28000 units up and
// F3 15000, both looking 45 degrees down (so that far from their target
// times the square root of two).
constexpr ViewShape kBirdsEye{28000.0f * 1.41421356f, 45.0f * kPi / 180.0f};
constexpr ViewShape kClose{15000.0f * 1.41421356f, 45.0f * kPi / 180.0f};
// F1 (exe.md#cameras): 2000 units up, looking level; it tilts only a
// little (the game's 512 of 65536 a turn each way).
constexpr ViewShape kFirstPerson{2000.0f, 0.0f};
constexpr float kEyeHeight = 2000;
constexpr float kEyeTilt = 512.0f / 65536 * 2 * kPi;
} // namespace

Terrain MapViewer::terrain() {
    return terrainOf(
        _map, [this](float x, float y) { return groundHeight(x, y); },
        [this](float x, float y, int layer) {
            return layer >= 0 ? groundHeight(x, y, 1 << (layer + 1)) : groundHeight(x, y);
        });
}

void MapViewer::setView(View v) {
    _view = v;
    const ViewShape &s = v == View::kClose ? kClose : v == View::kFirstPerson ? kFirstPerson : kBirdsEye;
    _distance = s.distance;
    _camZoom = 1; // (each view's preset: zoom 1000, 0x5d53b0)
    _pitch = s.pitch;
    _targetZ = groundHeight(_targetX, _targetY) + (v == View::kFirstPerson ? kEyeHeight : 0);
    _dirty = true;
}

void MapViewer::centreOn(float x, float y) {
    // The game holds its camera within 440000 of the map's middle each way
    // (exe.md#cameras), whatever the player has seen.
    constexpr float kReach = 440000;
    const float cx = worldWidth() / 2;
    const float cy = worldHeight() / 2;
    _targetX = std::clamp(std::clamp(x, cx - kReach, cx + kReach), 0.0f, worldWidth());
    _targetY = std::clamp(std::clamp(y, cy - kReach, cy + kReach), 0.0f, worldHeight());
    _targetZ = groundHeight(_targetX, _targetY) + (_view == View::kFirstPerson ? kEyeHeight : 0);
    _dirty = true;
}

void MapViewer::jumpTo(float x, float y, float eyeZ) {
    constexpr float kBack = 12000; // (mode 2's, 0x54dc80)
    if (_view != View::kClose) {
        centreOn(x, y);
        return;
    }
    if (std::isnan(eyeZ))
        eyeZ = _targetZ + _distance * std::sin(_pitch);
    const float fx = -std::sin(_yaw);
    const float fy = std::cos(_yaw);
    const float slope = std::tan(_pitch);
    const float ex = x - kBack * fx;
    const float ey = y - kBack * fy;
    // Where the middle of the screen meets the ground (twice round: the
    // ground's height there moves it).
    float g = groundHeight(x, y);
    for (int i = 0; i < 2; ++i) {
        const float run = std::max(1.0f, eyeZ - g) / slope;
        g = groundHeight(ex + fx * run, ey + fy * run);
    }
    const float run = std::max(1.0f, eyeZ - g) / slope;
    centreOn(ex + fx * run, ey + fy * run);
    _distance = std::max(1.0f, eyeZ - _targetZ) / std::sin(_pitch);
    _dirty = true;
}

void MapViewer::lockOn(float x, float y) {
    centreOn(x, y);
    _distance = std::min(_distance, 1.5f * kBlockSize);
    _locked = true;
    _dirty = true;
}

void MapViewer::startFollowing() {
    _following = true;
    _locked = false;
    _followDistance = 1000, _followOrbit = 0, _followRise = 0;
}

// Behind the object along its heading, turned by the orbit, as the
// game's: from the model's size, 5 radii out (times distance/800) and 0.8
// up, looking a little down at it.
void MapViewer::follow(float x, float y, float heading, const std::string &model) {
    if (!_following)
        return;
    const TileModel &m = namedModel(model, false);
    const float radius = m.error.empty() && m.geo.radius > 0 ? m.geo.radius * 1.5f : 600.0f;
    const float z = groundHeight(x, y) + 0.8f * radius;
    const float yaw = heading - kPi / 2 + _followOrbit;
    const float pitch = std::clamp(0.16f + _followRise, 0.02f, kMaxPitch);
    const float distance = 5 * radius * _followDistance / 800;
    if (x == _targetX && y == _targetY && z == _targetZ && yaw == _yaw && pitch == _pitch && distance == _distance)
        return; // (redrawn only when the camera moved)
    _targetX = x, _targetY = y, _targetZ = z;
    _yaw = yaw, _pitch = pitch, _distance = distance, _roll = 0;
    _dirty = true;
}

void MapViewer::zoomAt(int sx, int sy, bool in) {
    float x = 0;
    float y = 0;
    if (in && screenToGround(sx, sy, x, y))
        centreOn(x, y);
    _distance = std::clamp(_distance * (in ? 0.6f : 1.6f), kTileSize * 0.3f, 40.0f * kBlockSize);
    _dirty = true;
}

namespace {
// The held keys' bits (arrows; numpad 4, 6, 8, 2, 7, 1, 9, 3; PgUp and PgDn
// as 9 and 3).
uint32_t heldBit(uint32_t k) {
    switch (k) {
    case key::kUp:
        return 1;
    case key::kDown:
        return 2;
    case key::kLeft:
        return 4;
    case key::kRight:
        return 8;
    case key::kKp0 + 4:
        return 16;
    case key::kKp0 + 6:
        return 32;
    case key::kKp0 + 8:
        return 64;
    case key::kKp0 + 2:
        return 128;
    case key::kKp0 + 7:
        return 256;
    case key::kKp0 + 1:
        return 512;
    case key::kKp0 + 9:
    case key::kPageUp:
        return 1024;
    case key::kKp0 + 3:
    case key::kPageDown:
        return 2048;
    default:
        return 0;
    }
}
} // namespace

void MapViewer::gameKeyUp(uint32_t k) {
    _heldKeys &= ~heldBit(k);
}

// The main camera's ray through the pointer (the middle without one).
Vec MapViewer::pointerRay() const {
    const OrbitCamera cam = mainCamera(std::max(1, _screen.w), std::max(1, _screen.h));
    const float px = _pointerX >= 0 ? float(_pointerX) : cam.halfW;
    const float py = _pointerY >= 0 ? float(_pointerY) : cam.halfH;
    return normalize(cam.forward * cam.focal + cam.right * (px - cam.halfW) + cam.up * (cam.halfH - py));
}

// The look turned a tick towards a direction, the eye kept (STNW.exe's
// 0x514eb0 at 128 and 2: within 64 of 65536 a turn snapped; else the
// spin aimed at sqrt(2 x 128 x the angle) about their cross, changed by at
// most 256 a tick, and the look turned by the spin less 64), no roll.
void MapViewer::turnTowards(Vec want) {
    constexpr float kUnit = 2 * kPi / 65536;
    const OrbitCamera cam = mainCamera(std::max(1, _screen.w), std::max(1, _screen.h));
    Vec look = cam.forward;
    want = normalize(want);
    const float angle = std::acos(std::clamp(dot(look, want), -1.0f, 1.0f)) / kUnit;
    Vec axis = cross(look, want);
    if (angle <= 64) {
        look = want, _aimOmega = axis;
    } else {
        const float len = std::sqrt(dot(axis, axis));
        if (len > 1e-6f)
            axis = axis * (1 / len);
        else if (dot(_aimOmega, _aimOmega) > 1e-12f)
            axis = normalize(_aimOmega);
        else
            return;
        Vec delta = axis * std::sqrt(256 * angle) - _aimOmega;
        const float dl = std::sqrt(dot(delta, delta));
        if (dl > 256)
            delta = delta * (256 / dl);
        _aimOmega = _aimOmega + delta;
        const float spin = std::floor(std::sqrt(dot(_aimOmega, _aimOmega)));
        const float step = (spin >= 64 ? spin - 64 : spin) * kUnit;
        const Vec k = normalize(_aimOmega);
        // (Rodrigues: the look turned by step about k.)
        look = look * std::cos(step) + cross(k, look) * std::sin(step) + k * (dot(k, look) * (1 - std::cos(step)));
        look = normalize(look);
    }
    const Vec eye = cam.eye;
    _pitch = std::clamp(std::asin(std::clamp(-look.z, -1.0f, 1.0f)), -kMaxPitch, kMaxPitch);
    _yaw = std::atan2(-look.x, look.y), _roll = 0;
    const Vec toCamera{std::cos(_pitch) * std::sin(_yaw), -std::cos(_pitch) * std::cos(_yaw), std::sin(_pitch)};
    const Vec target = eye - toCamera * _distance;
    _targetX = target.x, _targetY = target.y, _targetZ = target.z;
    _locked = false, _dirty = true;
}

OrbitCamera MapViewer::mainCamera(int w, int h) const {
    OrbitCamera cam(Vec{_targetX, _targetY, _targetZ}, _yaw, _pitch, _distance, w, h, _roll);
    cam.focal *= _camZoom; // (the zoom: 0x5d5b36, camera +0x14c / 1000)
    return cam;
}

// A tick of the play camera (STNW.exe 0x5d2270, mode 5, a drawn frame each;
// here 20 a second): each held key builds its rate up a step a tick, to a
// cap, and a let-go one stops it (a turn eases off a step a tick).
void MapViewer::tickCamera() {
    const bool fp = _view == View::kFirstPerson;
    // Edge scrolling (0x517c90): the pointer on the outermost row or column
    // as the arrows; in F1's view the side edges turn and the top and
    // bottom raise and lower the eye.
    uint32_t held = _heldKeys;
    if (_pointerX >= 0 && _pointerY >= 0 && _screen.w > 0) {
        const bool l = _pointerX <= 0;
        const bool r = _pointerX >= _screen.w - 1;
        const bool t = _pointerY <= 0;
        const bool b = _pointerY >= _screen.h - 1;
        held |= fp ? (l ? 16u : 0u) | (r ? 32u : 0u) | (t ? 256u : 0u) | (b ? 512u : 0u)
                   : (l ? 4u : 0u) | (r ? 8u : 0u) | (t ? 1u : 0u) | (b ? 2u : 0u);
    }
    auto ramp = [](float &rate, int dir, float step, float cap) {
        rate = dir == 0 ? 0 : std::clamp(rate + float(dir) * step, -cap, cap);
    };
    auto dir = [&](uint32_t plus, uint32_t minus) { return ((held & plus) ? 1 : 0) - ((held & minus) ? 1 : 0); };
    // Moving: 80 a tick more, up to 6400 (+0x144, +0x148).
    ramp(_moveRate, dir(1, 2), 80, 6400);
    ramp(_strafeRate, dir(8, 4), 80, 6400);
    // Turning: 64 of 65536 a turn more, up to 512 (+0x16c); let go, it
    // eases off by 64 a tick.
    if (const int d = dir(32, 16))
        _turnRate = std::clamp(_turnRate + float(d) * 64, -512.0f, 512.0f);
    else
        _turnRate = _turnRate > 0 ? std::max(0.0f, _turnRate - 64) : std::min(0.0f, _turnRate + 64);
    // Zoom (0x5d46f6): asked for by numpad 8/2 or Ctrl + the left/right
    // button held (0x55da90). The first ask aims (0x517c50: the pointer's
    // ray kept) and does nothing more that tick; after, zooming in 40 more
    // a tick up to 320 (+0x150) turns the look towards the aim
    // (turnTowards) and puts the pointer in the middle, zooming out 40
    // less down to -320 doesn't turn, and unasked (or at the cap) the rate
    // eases 40 a tick towards 0, the aim let go at 0. The zoom 750 to 8000.
    {
        const bool in = (held & 64) || _mouseZoom > 0;
        const bool out = (held & 128) || _mouseZoom < 0;
        if (!_aimSet) {
            if (in || out) {
                _aimDir = pointerRay();
                _aimOmega = Vec{0, 0, 0};
                _aimSet = true;
            }
        } else if (out && _zoomRate > -320) {
            _zoomRate -= 40;
        } else if (in && _zoomRate < 320) {
            _zoomRate += 40;
            turnTowards(_aimDir);
            // (The game also puts the pointer in the screen's middle,
            // 0x517d50 -> 0x517d00: SetCursorPos at half the display's
            // size, each turning tick. System has no way to move the
            // pointer, so here it stays where the player left it.)
        } else if (_zoomRate != 0) {
            _zoomRate += _zoomRate > 0 ? -40.0f : 40.0f;
        } else {
            _aimSet = false;
        }
    }
    // F1's only: tilt (64 to 512, +0x170) and the eye's height (16 to 128,
    // +0x160).
    ramp(_tiltRate, fp ? dir(1024, 2048) : 0, 64, 512);
    ramp(_riseRate, fp ? dir(256, 512) : 0, 16, 128);
    bool moved = false;
    if (_aboutFace > 0) {
        const float step = std::min(_aboutFace, 512.0f / 65536 * 2 * kPi);
        _yaw += step, _aboutFace -= step, moved = true;
    }
    if (_moveRate != 0 || _strafeRate != 0) {
        const float fx = -std::sin(_yaw);
        const float fy = std::cos(_yaw);
        _locked = false;
        centreOn(_targetX + fx * _moveRate + fy * _strafeRate, _targetY + fy * _moveRate - fx * _strafeRate);
        moved = true;
    }
    if (_turnRate != 0)
        _yaw += _turnRate / 65536 * 2 * kPi, moved = true;
    if (_zoomRate != 0) {
        const float z = std::clamp(_camZoom * 1000 + _zoomRate, 750.0f, 8000.0f);
        if (z == 750.0f || z == 8000.0f)
            _zoomRate = 0;
        _camZoom = z / 1000, moved = true;
    }
    if (_tiltRate != 0)
        _pitch = std::clamp(_pitch - _tiltRate / 65536 * 2 * kPi, -kMaxPitch, kMaxPitch), moved = true;
    if (_riseRate != 0)
        _targetZ += _riseRate, moved = true;
    if (moved) {
        _dirty = true;
        constrainCamera();
    }
}

void MapViewer::constrainCamera() {
    if (_map.width <= 0)
        return;
    // In play, F2 and F3 hold the eye at their own height in the world.
    if (_playCamera && !_following && !_locked && _view != View::kFirstPerson && std::sin(_pitch) > 0.1f) {
        const float height = _view == View::kClose ? 15000.0f : 28000.0f;
        _distance = std::max(1.0f, height - _targetZ) / std::sin(_pitch);
    }
    OrbitCamera cam = mainCamera(std::max(1, _screen.w), std::max(1, _screen.h));
    Vec eye = cam.eye;
    // Out of the objects first (0x5d5580): within R + 500 of one's origin,
    // pushed out along the line from it to exactly that.
    auto pushOut = [&](float ox, float oy, float oz, float r) {
        const Vec d = eye - Vec{ox, oy, oz};
        const float len = std::sqrt(dot(d, d));
        const float keep = r + 500;
        if (len >= keep || std::fabs(eye.x - ox) > 10000 || std::fabs(eye.y - oy) > 10000)
            return;
        eye = len > 1 ? Vec{ox, oy, oz} + d * (keep / len) : Vec{ox, oy, oz + keep};
    };
    for (const UnitDraw &u : _units)
        if (const TileModel &m = namedModel(u.model, false); m.error.empty())
            pushOut(u.x, u.y, groundHeight(u.x, u.y) + u.lift, m.geo.radius * u.scale);
    for (const Placed &b : _buildings)
        if (b.model)
            pushOut(b.position.x, b.position.y, b.position.z, b.model->geo.radius * b.scale);
    // Then over the ground (0x5d56f0): 800 over it under the eye and the
    // point 800 ahead along the view kept 800 over the ground under it
    // (0x625850).
    const Vec ahead = eye + cam.forward * 800.0f;
    const float floor =
        std::max(groundHeight(eye.x, eye.y), groundHeight(ahead.x, ahead.y) - cam.forward.z * 800.0f) + 800;
    if (eye.z < floor)
        eye.z = floor;
    const Vec shift = eye - cam.eye;
    if (dot(shift, shift) > 0.01f) {
        _targetX += shift.x, _targetY += shift.y, _targetZ += shift.z;
        _dirty = true;
    }
}

float MapViewer::unitPitch(const UnitDraw &u, const TileModel &m) {
    if (u.pitch != 0)
        return u.pitch;
    if (u.layer < 0 || u.lift > 0)
        return 0;
    const float reach = std::max(256.0f, m.geo.radius * u.scale * 0.5f);
    const float hx = std::cos(u.heading) * reach;
    const float hy = std::sin(u.heading) * reach;
    const int mask = 1 << (u.layer + 1);
    const float rise = groundHeight(u.x + hx, u.y + hy, mask) - groundHeight(u.x - hx, u.y - hy, mask);
    return std::clamp(std::atan2(rise, 2 * reach), -kPi / 4, kPi / 4);
}

// A type's bank factor (its mover's +0x4c, the 8th argument its factory
// gives the mover, 0x5f8770): 3 the Federation work bee and the cargo
// bees, 2 the construction bees and the Metar nak, 10 the Klingon and
// Romulan work bees, 1 the rest (fliers, starships, ground vehicles).
float MapViewer::bankFactor(int type) {
    switch (type) {
    case 12:
    case 13:
    case 61:
    case 90:
    case 136:
    case 145:
    case 152:
        return 3;
    case 14:
    case 46:
    case 91:
    case 101:
    case 206:
        return 2;
    case 11:
    case 92:
    case 202:
        return 10;
    default:
        return 1;
    }
}

void MapViewer::updateTilts() {
    constexpr float kUnit = 2 * kPi / 65536; // a 65536th of a turn
    std::map<int, Tilt> next;
    for (const UnitDraw &u : _units) {
        if (!u.id)
            continue;
        const TileModel &m = namedModel(u.model, false);
        if (!m.error.empty())
            continue;
        Tilt t = _tilts.count(u.id) ? _tilts[u.id] : Tilt{};
        float target = unitPitch(u, m);
        if (u.airborne)
            target = t.seen ? t.pitch : 0;
        if (!t.seen) {
            t.pitch = target, t.x = u.x, t.y = u.y, t.heading = u.heading, t.ms = _animClockMs, t.seen = true;
            t.z = groundHeight(u.x, u.y) + u.lift;
            next[u.id] = t;
            continue;
        }
        const int ticks = int(std::min<uint64_t>(40, (_animClockMs - std::min(_animClockMs, t.ms)) / 50));
        // A non-ground mover (a flier, a bee; off the node layers): its nose
        // along its way in three dimensions, turned up to 128 of 65536 a
        // tick, no 45-degree limit (STNW.exe 0x5f9de0, its non-ground
        // case); standing, it keeps its pitch.
        const bool airborne = u.airborne;
        if (airborne && ticks > 0) {
            const float z = groundHeight(u.x, u.y) + u.lift;
            const float run = std::hypot(u.x - t.x, u.y - t.y);
            const float climb = z - t.z;
            target = run + std::fabs(climb) > 1 ? std::atan2(climb, run) : t.pitch;
            const float most = 128 * kUnit * float(ticks);
            t.pitch += std::clamp(target - t.pitch, -most, most);
        }
        if (ticks > 0) {
            for (int k = 0; k < ticks && !airborne; ++k) {
                const float diff = (target - t.pitch) / kUnit;
                if (std::fabs(diff) <= 64) {
                    t.pitch = target, t.rate = 0;
                    continue;
                }
                const float want = (diff > 0 ? 1.0f : -1.0f) * std::sqrt(256 * std::fabs(diff));
                t.rate += std::clamp(want - t.rate, -128.0f, 128.0f);
                const float step = std::max(0.0f, std::fabs(t.rate) - 64) * (t.rate > 0 ? 1.0f : -1.0f);
                t.pitch += (std::fabs(step) > std::fabs(diff) ? diff : step) * kUnit;
            }
            // Banked (0x5faaf0, every mover, ground or flier): its up eased
            // towards the up it feels, its acceleration a tick (its way's
            // change from the tick before: (p - p1) - (p1 - p2)) x the
            // type's factor (the mover's +0x4c) plus a gravity of 30 a tick
            // straight up, less its share along its way, as the pitch is
            // eased (0x514eb0: up to 128 a tick more, towards sqrt(256 x
            // the difference), 64 off it, within 64 snapped); no limit. So
            // the bank about its way is the angle of that up from the
            // way's own up (square to the way, in the vertical plane through
            // it) towards its left: atan2(F.left, F.up'), F = k a + (0, 0,
            // 30); its inner side down. Here a from the frames' samples, the
            // way pitched as the unit is drawn.
            {
                const float z = groundHeight(u.x, u.y) + u.lift;
                const float vx = (u.x - t.x) / float(ticks);
                const float vy = (u.y - t.y) / float(ticks);
                const float vz = (z - t.z) / float(ticks);
                const float ax = (vx - t.vx) / float(ticks);
                const float ay = (vy - t.vy) / float(ticks);
                const float az = (vz - t.vz) / float(ticks);
                const float k = bankFactor(u.type);
                const float ch = std::cos(u.heading);
                const float sh = std::sin(u.heading);
                const float cp = std::cos(t.pitch);
                const float sp = std::sin(t.pitch);
                // (Left: up x the way, level; the way's up: the way x left.)
                const float leftX = -sh;
                const float leftY = ch;
                const float upX = -sp * ch;
                const float upY = -sp * sh;
                const float upZ = cp;
                const float fx = k * ax;
                const float fy = k * ay;
                const float fz = k * az + 30.0f;
                const float target = -std::atan2(fx * leftX + fy * leftY, fx * upX + fy * upY + fz * upZ);
                t.z = z, t.vx = vx, t.vy = vy, t.vz = vz;
                for (int n = 0; n < ticks; ++n) {
                    const float diff = (target - t.roll) / kUnit;
                    if (std::fabs(diff) <= 64) {
                        t.roll = target, t.rollRate = 0;
                        continue;
                    }
                    const float want = (diff > 0 ? 1.0f : -1.0f) * std::sqrt(256 * std::fabs(diff));
                    t.rollRate += std::clamp(want - t.rollRate, -128.0f, 128.0f);
                    const float step = std::max(0.0f, std::fabs(t.rollRate) - 64) * (t.rollRate > 0 ? 1.0f : -1.0f);
                    t.roll += (std::fabs(step) > std::fabs(diff) ? diff : step) * kUnit;
                }
            }
            t.x = u.x, t.y = u.y, t.heading = u.heading, t.ms = _animClockMs;
        }
        next[u.id] = t;
    }
    _tilts = std::move(next);
}

bool MapViewer::gameKey(uint32_t k, int mouseX, int mouseY) {
    (void)mouseX, (void)mouseY;
    // Following an object: the arrows bring the camera nearer or further,
    // the numpad orbits, raises and lowers it; nothing else moves it.
    if (_following) {
        switch (k) {
        case key::kUp:
            _followDistance = std::max(800.0f, _followDistance - 80);
            return true;
        case key::kDown:
            _followDistance = std::min(2000.0f, _followDistance + 80);
            return true;
        case key::kLeft:
        case key::kRight:
        case key::kKp0 + 8:
        case key::kKp0 + 2:
            return true;
        case key::kKp0 + 4:
            _followOrbit -= kKeyTurn;
            return true;
        case key::kKp0 + 6:
            _followOrbit += kKeyTurn;
            return true;
        case key::kKp0 + 7:
        case key::kKp0 + 9:
            _followRise = std::min(_followRise + kKeyTurn / 4, kMaxPitch);
            return true;
        case key::kKp0 + 1:
        case key::kKp0 + 3:
            _followRise = std::max(_followRise - kKeyTurn / 4, -0.14f);
            return true;
        case key::kF1:
        case key::kF1 + 1:
        case key::kF1 + 2:
        case 'q':
            _following = false;
            break;
        default:
            break;
        }
    }
    // The held keys (polled each tick, as the game's, tickCamera): the
    // arrows move, numpad 4/6 turn and 8/2 zoom; in F1's view 7/1 raise
    // and lower the eye and 9/3 (PgUp/PgDn) tilt it.
    if (const uint32_t bit = heldBit(k)) {
        _heldKeys |= bit;
        _locked = false;
        return true;
    }
    if (k == key::kKp0 + 5) {
        // A smooth about-face (+0x19d): half a turn at the turn's top rate.
        _aboutFace = kPi;
        return true;
    }
    switch (k) {
    // F1, F2, F3 the game's cameras; Q the next of them; Z keeps the
    // camera's place, X goes back to it.
    case key::kF1:
        setView(View::kFirstPerson);
        break;
    case key::kF1 + 1:
        setView(View::kBirdsEye);
        break;
    case key::kF1 + 2:
        setView(View::kClose);
        break;
    case 'q':
        setView(_view == View::kFirstPerson ? View::kBirdsEye
                : _view == View::kBirdsEye  ? View::kClose
                                            : View::kFirstPerson);
        break;
    case 'z':
        _markX = _targetX, _markY = _targetY, _marked = true;
        break;
    case 'x':
        if (!_marked)
            return false;
        _locked = false;
        centreOn(_markX, _markY);
        break;
    default:
        return false;
    }
    _dirty = true;
    return true;
}

bool MapViewer::worldToScreen(float x, float y, float z, int &sx, int &sy) const {
    const OrbitCamera cam = mainCamera(_screen.w, _screen.h);
    const ViewVertex v = cam.toView(Vec{x, y, z});
    if (v.z < cam.nearZ)
        return false;
    const ScreenVertex s = cam.project(v);
    sx = int(s.x), sy = int(s.y);
    return true;
}

bool MapViewer::worldToScreen(float x, float y, float z, float &sx, float &sy, float &invZ) const {
    const OrbitCamera cam = mainCamera(_screen.w, _screen.h);
    const ViewVertex v = cam.toView(Vec{x, y, z});
    if (v.z < cam.nearZ)
        return false;
    const ScreenVertex s = cam.project(v);
    sx = s.x, sy = s.y, invZ = s.invZ;
    return true;
}

bool MapViewer::screenToGround(int sx, int sy, float &x, float &y) {
    if (_map.width <= 0)
        return false;
    const OrbitCamera cam = mainCamera(_screen.w, _screen.h);
    const Vec dir = normalize(cam.forward + cam.right * ((float(sx) - cam.halfW) / cam.focal) +
                              cam.up * ((cam.halfH - float(sy)) / cam.focal));
    // March along the ray until it's below the ground, then narrow it down.
    const float stepLen = kTileSize * 0.25f;
    const float far = _distance * 6 + worldWidth() + worldHeight();
    auto below = [&](float t) {
        const Vec p = cam.eye + dir * t;
        return p.z <= groundHeight(p.x, p.y);
    };
    float t0 = 0;
    for (float t = stepLen; t < far; t += stepLen) {
        const Vec p = cam.eye + dir * t;
        if (p.x < -kBlockSize || p.y < -kBlockSize || p.x > worldWidth() + kBlockSize ||
            p.y > worldHeight() + kBlockSize) {
            if (dir.z >= 0)
                return false;
            t0 = t;
            continue;
        }
        if (below(t)) {
            float lo = t0;
            float hi = t;
            for (int i = 0; i < 12; ++i) {
                const float mid = (lo + hi) / 2;
                (below(mid) ? hi : lo) = mid;
            }
            const Vec hit = cam.eye + dir * hi;
            x = hit.x, y = hit.y;
            return true;
        }
        t0 = t;
    }
    return false;
}

void MapViewer::handleEvent(const Event &ev) {
    switch (ev.type) {
    case EventType::kMouseDown:
        if (ev.button == MouseButton::kLeft) {
            _dragging = true;
            _dragX = ev.mouseX;
            _dragY = ev.mouseY;
        }
        return;
    case EventType::kMouseUp:
        if (ev.button == MouseButton::kLeft)
            _dragging = false;
        return;
    case EventType::kMouseMove:
        if (_dragging) {
            _yaw += float(ev.mouseX - _dragX) * 0.01f;
            _pitch = std::clamp(_pitch + float(ev.mouseY - _dragY) * 0.01f, 0.05f, kMaxPitch);
            _dragX = ev.mouseX;
            _dragY = ev.mouseY;
            _dirty = true;
        }
        return;
    case EventType::kMouseWheel:
        _distance = std::clamp(_distance * std::pow(0.85f, float(ev.wheelY)), kTileSize * 0.5f, 1e8f);
        _dirty = true;
        return;
    case EventType::kKeyDown:
        break;
    default:
        return;
    }

    const int n = int(_maps.size());
    // Moving: a tenth of the view distance, relative to the way the camera faces.
    const float step = _distance * 0.1f;
    const float fx = -std::sin(_yaw);
    const float fy = std::cos(_yaw); // forward along the ground
    switch (ev.key) {
    case 'w':
        _targetX += fx * step, _targetY += fy * step;
        break;
    case 's':
        _targetX -= fx * step, _targetY -= fy * step;
        break;
    case 'a':
        _targetX -= fy * step, _targetY += fx * step;
        break;
    case 'd':
        _targetX += fy * step, _targetY -= fx * step;
        break;
    case 'q':
        _yaw -= kKeyTurn;
        break;
    case 'e':
        _yaw += kKeyTurn;
        break;
    case '=':
    case '+':
        _distance = std::max(_distance * 0.8f, kTileSize * 0.5f);
        break;
    case '-':
        _distance = std::min(_distance * 1.25f, 1e8f);
        break;
    case 'r':
        resetView();
        break;
    case 't':
        _textured = !_textured;
        break;
    case 'g':
        _colouring = (_colouring + 1) % kColourings;
        break;
    case 'l':
        _outlines = !_outlines;
        break;
    case 'o':
        _scenery = !_scenery;
        break;
    case 'h':
        _smooth = !_smooth;
        break;
    case key::kRight:
        show((_current + 1) % n);
        return;
    case key::kLeft:
        show((_current + n - 1) % n);
        return;
    default:
        return;
    }
    _dirty = true;
}

void MapViewer::update(uint64_t nowMs) {
    // The play camera's ticks, 20 a second (it moves while keys are held).
    if (_camTickMs == 0 || nowMs < _camTickMs || nowMs - _camTickMs > 1000)
        _camTickMs = nowMs;
    while (nowMs - _camTickMs >= 50) {
        _camTickMs += 50;
        if (_heldKeys || _mouseZoom || _aimSet || _pointerX >= 0 || _moveRate || _strafeRate || _turnRate ||
            _zoomRate || _tiltRate || _riseRate || _aboutFace > 0)
            tickCamera();
    }
    // Construction bees at work: their animation moves on.
    if (nowMs / kFrameMs != _animClockMs / kFrameMs &&
        std::any_of(_buildings.begin(), _buildings.end(),
                    [](const Placed &o) { return o.progress < 1 && !o.builder.empty(); }))
        _dirty = true;
    // The selection's marks blink; a cloaking unit ripples.
    if (nowMs / kBlinkMs != _animClockMs / kBlinkMs &&
        std::any_of(_units.begin(), _units.end(), [](const UnitDraw &u) { return u.selected; }))
        _dirty = true;
    if (nowMs / kShimmerMs != _animClockMs / kShimmerMs &&
        std::any_of(_units.begin(), _units.end(), [](const UnitDraw &u) { return u.shimmer > 0; }))
        _dirty = true;
    _animClockMs = nowMs;
    const bool kept = _scene.size() == _screen.pixels.size();
    const std::array camera{float(_view), _targetX, _targetY, _targetZ, _yaw, _pitch, _distance, _roll};
    const bool stale = !kept || camera != _sceneCamera || (_sceneChanged && nowMs - _sceneMs >= kHeldMs);
    if (_sceneHeld ? stale : _dirty) {
        render();
        _scene = _screen.pixels;
        _sceneCamera = camera, _sceneMs = nowMs, _sceneChanged = false;
        if (_overlay)
            _overlay();
        updateTitle();
    } else if (_dirty || _overlayDirty) {
        // The scene as last drawn, the overlay anew over it.
        std::copy(_scene.begin(), _scene.end(), _screen.pixels.begin());
        if (_overlay)
            _overlay();
    }
    _dirty = _overlayDirty = false;
}

void MapViewer::setTitle(const std::string &title) {
    if (title == _shownTitle)
        return;
    _shownTitle = title;
    _sys.setWindowTitle(title);
}

void MapViewer::updateTitle() {
    if (_maps.empty())
        return;
    const EntryRef &ref = _maps[size_t(_current)];
    std::string title = "New Worlds Maps " + std::to_string(_current + 1) + "/" + std::to_string(_maps.size()) + ": " +
                        _archives[ref.archive]->entries()[ref.entry].name;
    if (const Level *level = levelForMap(_levels, _archives[ref.archive]->entries()[ref.entry].name))
        title += " [" + level->shortName + " \"" + level->title + "\", " + std::to_string(level->maxPlayers) +
                 (level->maxPlayers == 1 ? " player" : " players") + (level->commentedOut ? ", not listed" : "") + "]";
    title += " (" + fs::toUtf8(_archives[ref.archive]->path().filename());
    if (!_status.empty()) {
        title += "; " + _status + ")";
        setTitle(_titleFilter ? _titleFilter(title) : title);
        return;
    }
    title += "; " + std::to_string(_map.width) + " x " + std::to_string(_map.height) + " blocks, " +
             std::to_string(_map.tiles.size()) + " tiles, " + std::to_string(_map.blocks.size()) + " blocks; drew " +
             std::to_string(_drawnTiles) + " tiles, " + std::to_string(_drawnObjects) + " objects, " +
             std::to_string(_drawnFaces) + " faces)";
    if (!_scenery)
        title += " [no objects]";
    if (!_smooth)
        title += " [flat shading]";
    if (!_textured)
        title += " [untextured]";
    else
        title += std::string(" [") + kColouringNames[_colouring] + "]";
    setTitle(_titleFilter ? _titleFilter(title) : title);
}

// The terrain code of a tile's cell (column cx from the west, row cy from the
// south, in map orientation): the topmost layer's that isn't 0, or 0.
unsigned MapViewer::terrainCode(const GmfMap::Tile &tile, int cx, int cy) {
    for (int layer = GmfMap::kLayers - 1; layer >= 0; --layer)
        if (const unsigned code = tile.layers[size_t(layer * 64 + cy * 8 + cx)])
            return code;
    return 0;
}

std::vector<uint8_t> MapViewer::sceneWith(int colouring) {
    const int was = _colouring;
    _colouring = colouring;
    render();
    std::vector<uint8_t> pixels = _screen.pixels;
    _colouring = was;
    _dirty = true;
    return pixels;
}

namespace {
constexpr float kFogStart = 40960;
constexpr float kFogEnd = 90112;
} // namespace

void MapViewer::render() {
    _raster.clearFog();
    const int w = _screen.w;
    const int h = _screen.h;
    // Behind everything: in play black, the game's clear (0x567190; the
    // sky dome and band drawn over it); elsewhere Reluva's gradient
    // towards the planet's fog colour (dark blue without a planet).
    const std::array<float, 3> fog = _planet ? _planet->fog : std::array<float, 3>{0.2f, 0.22f, 0.27f};
    const bool black = _distanceFog && _planet;
    for (int y = 0; y < h; ++y) {
        uint8_t *row = _screen.row(y);
        const float k = black ? 0.0f : 0.35f + 0.65f * float(y) / float(h);
        for (int x = 0; x < w; ++x, row += 4) {
            for (int i = 0; i < 3; ++i)
                row[i] = uint8_t(std::clamp(fog[size_t(i)] * k * 255.0f, 0.0f, 255.0f));
            row[3] = 255;
        }
    }
    _drawnTiles = _drawnFaces = _drawnObjects = 0;
    if (!_status.empty())
        return;

    constrainCamera();
    updateTilts();
    const OrbitCamera cam = mainCamera(w, h);
    if (_colouring == 1 && _tricorderClass)
        prepareTricorder();                                // (the relief's colours)
    const Vec light = normalize(Vec{-0.4f, 0.5f, -0.75f}); // towards the light, in view space
    const float tileRadius = kTileSize * 0.75f;
    _raster.begin(_screen);
    // The frame's triangles kept and drawn together, each worker on its own
    // rows (Rasterizer::setDeferred), until the outlines and marks below.
    _raster.setDeferred(true);
    std::vector<ViewVertex> poly;
    std::vector<Vec> reflections; // a face's corners' reflected views, for its environment map
    std::vector<ScreenVertex> projected;
    std::vector<std::vector<ScreenVertex>> outlines;
    // How much a surface facing direction (x, y, z) faces the light, both
    // sides alike (0-1); a face's litNow makes it a channel's light: the planet's
    // ambient plus its diffuse light that much (STNW.exe's planet records),
    // or Reluva's grey without a planet.
    // How much a surface faces the light (0-1). On a planet, as STNW.exe
    // lights it (per vertex, 0x513c40): its outward normal (the models'
    // own point inward, hence the minus) against the sun, 45 degrees up
    // and circling (sunTurn_), one-sided. Without a planet, Reluva's
    // light over the camera's shoulder, both sides alike.
    const Vec sun{0.70710678f * std::cos(_sunTurn), 0.70710678f * std::sin(_sunTurn), 0.70710678f};
    auto lightLevel = [&](float x, float y, float z) {
        if (!_planet)
            return std::fabs(dot(cam.directionToView(Vec{x, y, z}), light));
        return std::max(0.0f, -dot(normalize(Vec{x, y, z}), sun));
    };
    const PlanetInfo *const planet = _planet;
    bool unlit = false;                             // the sky: its colours as they are
    const std::array<float, 3> *ownLight = nullptr; // a flat light of its own, every face alike (the placing hologram)
    // Draw a model turned by an angle with cosine c and sine s (anticlockwise)
    // about origin, or, given the ground's normal, laid on the slope as the
    // game lays decor (exe-tables.md#decor-sprites-and-sizes: its x along
    // -s, y along -f, z along the normal, for s = (0, 1, 0) x n and
    // f = n x s); ground is the tile it is, for terrain codes, or null.
    // The units' shadows (STNW.exe 0x5d7520 -> 0x504510, 0x5004d0,
    // 0x5008e0): each one's shadow model (its model description's, the `_s` outline
    // beside its .geo), posed as the unit is drawn, dropped straight down:
    // its up-facing faces' outlines on the ground's plane. Where they fall,
    // the ground's faces are drawn again lit by the ambient light alone
    // (no sun), a little nearer: the shadow is the ground in shade, whatever
    // the sun's way. A see-through unit's shadow fades with it.
    struct ShadowPiece {
        std::vector<std::array<float, 2>> pts; // anticlockwise
        // its bounds; the sun's share left (0: none)
        float x0;
        float y0;
        float x1;
        float y1;
        float keep;
    };
    std::vector<ShadowPiece> shadowPieces;
    float shadowX0 = 1e30f;
    float shadowY0 = 1e30f;
    float shadowX1 = -1e30f;
    float shadowY1 = -1e30f;
    if (_planet && _textured)
        for (const UnitDraw &u : _units) {
            if (u.opacity <= 0 || u.model.size() < 5)
                continue;
            const TileModel &body = namedModel(u.model, false);
            const TileModel &sh = namedModel(shadowName(u.model), false);
            if (!body.error.empty() || !sh.error.empty() || sh.geo.parts.empty())
                continue;
            const float a = u.heading + kPi / 2;
            const float c = std::cos(a);
            const float sn = std::sin(a);
            const Tilt *tilt = tiltOf(u);
            const float pitchUp = tilt ? tilt->pitch : unitPitch(u, body);
            Vec bx{c, sn, 0};
            Vec by{-sn, c, 0};
            Vec bz{0, 0, 1};
            if (pitchUp != 0) {
                const Vec forward = by * (-std::cos(pitchUp)) + Vec{0, 0, 1} * std::sin(pitchUp);
                by = forward * -1.0f, bz = cross(bx, by);
            }
            for (const auto &face : sh.geo.faces) {
                if (face.corners.size() < 3 || face.part >= sh.geo.parts.size())
                    continue;
                const auto &verts = sh.geo.parts[face.part].vertices;
                ShadowPiece piece{{}, 1e30f, 1e30f, -1e30f, -1e30f, 1 - u.opacity};
                for (const auto &corner : face.corners) {
                    if (corner.vertex >= verts.size())
                        break;
                    const auto &v = verts[corner.vertex];
                    const Vec off = (bx * v.x + by * v.y + bz * v.z) * u.scale;
                    piece.pts.push_back({u.x + off.x, u.y + off.y});
                }
                if (piece.pts.size() != face.corners.size())
                    continue;
                // (Every face of the sheet, whichever way it's wound: the
                // exe's outline is the posed sheet's boundary, 0x504510;
                // its faces lie on both sides, so the union is the same.
                // Each is turned anticlockwise for the clip below. Reluva
                // had kept one winding, and some vehicles' sheets, the
                // long ones', had no shadow.)
                float area = 0;
                for (size_t i = 0; i < piece.pts.size(); ++i) {
                    const auto &p0 = piece.pts[i];
                    const auto &p1 = piece.pts[(i + 1) % piece.pts.size()];
                    area += p0[0] * p1[1] - p1[0] * p0[1];
                }
                if (std::abs(area) <= 1)
                    continue;
                if (area < 0)
                    std::reverse(piece.pts.begin(), piece.pts.end());
                for (const auto &q : piece.pts) {
                    piece.x0 = std::min(piece.x0, q[0]), piece.x1 = std::max(piece.x1, q[0]);
                    piece.y0 = std::min(piece.y0, q[1]), piece.y1 = std::max(piece.y1, q[1]);
                }
                shadowX0 = std::min(shadowX0, piece.x0), shadowX1 = std::max(shadowX1, piece.x1);
                shadowY0 = std::min(shadowY0, piece.y0), shadowY1 = std::max(shadowY1, piece.y1);
                shadowPieces.push_back(std::move(piece));
            }
        }
    // A ground face's part in each shadow it meets, drawn again unlit by
    // the sun, a hair nearer (the game's shadow bias: 1.015 x 1/w, 0x66ab24).
    struct ShadowCorner {
        ViewVertex v;
        float wx;
        float wy;
    };
    std::vector<ShadowCorner> shadowIn;
    std::vector<ShadowCorner> shadowOut;
    auto drawShadows = [&](const std::vector<ViewVertex> &face, auto &faceShade) {
        if (shadowPieces.empty() || face.size() < 3)
            return;
        float fx0 = 1e30f;
        float fy0 = 1e30f;
        float fx1 = -1e30f;
        float fy1 = -1e30f;
        std::vector<ShadowCorner> corners;
        corners.reserve(face.size());
        for (const ViewVertex &v : face) {
            const Vec at = cam.eye + cam.right * v.x + cam.up * v.y + cam.forward * v.z;
            corners.push_back({v, at.x, at.y});
            fx0 = std::min(fx0, at.x), fx1 = std::max(fx1, at.x), fy0 = std::min(fy0, at.y), fy1 = std::max(fy1, at.y);
        }
        if (fx1 < shadowX0 || fx0 > shadowX1 || fy1 < shadowY0 || fy0 > shadowY1)
            return;
        for (const ShadowPiece &piece : shadowPieces) {
            if (fx1 < piece.x0 || fx0 > piece.x1 || fy1 < piece.y0 || fy0 > piece.y1)
                continue;
            shadowIn = corners;
            for (size_t e = 0; e < piece.pts.size() && shadowIn.size() >= 3; ++e) {
                const auto &p0 = piece.pts[e];
                const auto &p1 = piece.pts[(e + 1) % piece.pts.size()];
                const float ex = p1[0] - p0[0];
                const float ey = p1[1] - p0[1];
                auto side = [&](const ShadowCorner &q) { return ex * (q.wy - p0[1]) - ey * (q.wx - p0[0]); };
                shadowOut.clear();
                for (size_t i = 0; i < shadowIn.size(); ++i) {
                    const ShadowCorner &qa = shadowIn[i];
                    const ShadowCorner &qb = shadowIn[(i + 1) % shadowIn.size()];
                    const float da = side(qa);
                    const float db = side(qb);
                    if (da >= 0)
                        shadowOut.push_back(qa);
                    if ((da >= 0) != (db >= 0)) {
                        const float t = da / (da - db);
                        const ViewVertex &a = qa.v;
                        const ViewVertex &b = qb.v;
                        shadowOut.push_back(
                            {{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
                              a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t, a.s + (b.s - a.s) * t,
                              a.eu + (b.eu - a.eu) * t, a.ev + (b.ev - a.ev) * t, a.t + (b.t - a.t) * t},
                             qa.wx + (qb.wx - qa.wx) * t,
                             qa.wy + (qb.wy - qa.wy) * t});
                    }
                }
                std::swap(shadowIn, shadowOut);
            }
            if (shadowIn.size() < 3)
                continue;
            std::vector<ScreenVertex> part;
            part.reserve(shadowIn.size());
            for (ShadowCorner &q : shadowIn) {
                q.v.s *= piece.keep; // (the sun's light gone: its ambient alone)
                part.push_back(cam.project(q.v));
                part.back().invZ *= 1.015f;
            }
            for (size_t i = 1; i + 1 < part.size(); ++i)
                _raster.drawTriangle(part[0], part[i], part[i + 1], faceShade);
        }
    };
    auto drawModel = [&](const TileModel &m, const Vec &origin, float c, float s, const GmfMap::Tile *ground,
                         const uint8_t *tint = nullptr, float scale = 1, float rise = 1, const Pose *pose = nullptr,
                         float opacity = 1, float shimmer = 0, const Vec *slope = nullptr,
                         const std::vector<uint8_t> *faceModes = nullptr,
                         const std::vector<uint16_t> *cellsDone = nullptr, float pitchUp = 0, float roll = 0) {
        Vec bx{c, s, 0};
        Vec by{-s, c, 0};
        Vec bz{0, 0, 1};
        if (slope) {
            const Vec side = normalize(cross(Vec{0, 1, 0}, *slope));
            const Vec ahead = cross(*slope, side);
            bx = side * -1.0f, by = ahead * -1.0f, bz = *slope;
        } else if (pitchUp != 0) {
            // Nose up by pitchUp about the side axis (a unit's models face
            // along -y): its forward, -by, raised; up square to it.
            const Vec forward = by * (-std::cos(pitchUp)) + Vec{0, 0, 1} * std::sin(pitchUp);
            by = forward * -1.0f, bz = cross(bx, by);
        }
        if (roll != 0) {
            // Banked about its forward axis (-by): its side and up turned.
            const float cr = std::cos(roll);
            const float sr = std::sin(roll);
            const Vec side = bx;
            const Vec up = bz;
            bx = side * cr + up * sr, bz = up * cr - side * sr;
        }
        auto turned = [&](float x, float y, float z) { return bx * x + by * y + bz * z; };
        for (size_t fi = 0; fi < m.geo.faces.size(); ++fi) {
            // A site's face (faceModes): 0 not begun, 1 begun (dark), 2 built.
            const uint8_t faceMode = faceModes && fi < faceModes->size() ? (*faceModes)[fi] : 2;
            if (faceMode == 0)
                continue;
            bool dark = faceMode == 1;
            const auto &face = m.geo.faces[fi];
            const auto &verts = m.geo.parts[face.part].vertices;
            const auto &normalLists = m.geo.parts[face.part].normalLists;
            // A moving part (a turret, an animated arm) where its pose puts it.
            const PartPose *pp =
                pose && face.part < pose->size() && (*pose)[face.part].moved ? &(*pose)[face.part] : nullptr;
            const Vec3 fn = pp ? pp->turn(m.faceNormals[fi]) : m.faceNormals[fi];
            poly.clear();
            const uint32_t slot = face.corners.back().extra[4];
            const Texture *const fixedEnv =
                slot < m.ownEnv.size() && !m.ownEnv[slot].rgba.empty() ? &m.ownEnv[slot] : nullptr;
            const bool env = _textured && !tint && !dark && opacity >= 1 && slot < m.envSlots.size() &&
                             m.envSlots[slot] && (fixedEnv || (!_envMap[0].rgba.empty() && !_envMap[1].rgba.empty()));
            reflections.clear();
            // A face lying on the model's base (a building's pad, flat on the
            // ground it stands on): drawn where the ground is, it wins the
            // tie as under the game's less-or-equal depth test (Direct3D's
            // default; the exe never sets another), where Reluva's strict
            // test speckled it (F1's yards' hazard pads).
            bool atBase = !ground && !unlit && !pp;
            for (const auto &corner : face.corners)
                atBase = atBase && verts[corner.vertex].z <= m.geo.zMin + 1;
            for (const auto &corner : face.corners) {
                Vec3 v = pp ? pp->apply(verts[corner.vertex]) : verts[corner.vertex];
                const Vec tv = turned(v.x, v.y, v.z);
                float x = tv.x * scale;
                float y = tv.y * scale;
                float z = tv.z * scale * rise;
                // A cloaking unit's ripple (0x5045bc -> 0x515bb0): each axis
                // of a corner's world position moved by the shimmer's amount
                // times the sine of 50 x that coordinate plus a phase all
                // share, 3200/65536 of a turn on a tick: a smooth wave about
                // 1311 units long, a cycle in about a second.
                if (shimmer > 0) {
                    auto wave = [&](float coord) {
                        const uint32_t k = uint32_t(int32_t(coord * 50)) + _shimmerPhase;
                        return shimmer * std::sin(float(k & 0xffffu) * 6.2831853f / 65536);
                    };
                    const float wx = origin.x + x;
                    const float wy = origin.y + y;
                    const float wz = origin.z + z;
                    x += wave(wx), y += wave(wy), z += wave(wz);
                }
                // For terrain codes, (u, v) is the position across the
                // tile, in map orientation.
                const bool planar = ground && _colouring == 1;
                poly.push_back(cam.toView(Vec{origin.x + x, origin.y + y, origin.z + z},
                                          planar ? (x + kTileSize / 2) / kTileSize : corner.u,
                                          planar ? (y + kTileSize / 2) / kTileSize : corner.v));
                // Smooth shading: the corner's own normal (its first extra
                // value numbers the part's second normal list), else the face's.
                const bool own = _smooth && normalLists.size() > 1 && corner.extra[0] < normalLists[1].size();
                const GeoModel::Vec3 n =
                    own ? (pp ? pp->turn(normalLists[1][corner.extra[0]]) : normalLists[1][corner.extra[0]]) : fn;
                const Vec tn = turned(n.x, n.y, n.z);
                poly.back().s = slot < m.flatLitSlots.size() && m.flatLitSlots[slot] && _planet
                                    ? 0.5f
                                    : lightLevel(tn.x, tn.y, tn.z);
                if (env) { // the view reflected in the surface (exe-tables.md#environment-maps)
                    const Vec nw = normalize(tn);
                    const Vec e = Vec{origin.x + x, origin.y + y, origin.z + z} - cam.eye;
                    if (fixedEnv) {
                        // A fixed map (the alpine water's): the view
                        // reflected in a level surface whatever the face,
                        // in the tile's own axes (STNW.exe's 0x5143f0: the
                        // normal (0, 0, -1) before the tile's turn, so the
                        // map turns with the tile), then turned about z a
                        // little each tick (envTurn_, 0x8446b0).
                        // (STNW.exe also blends it towards a dark teal,
                        // (2, 32, 26), near the camera on a face its fog
                        // doesn't take, 0x513810, but a recording of the
                        // game shows none: its water near the camera is
                        // the map's own colour.)
                        const Vec el{dot(bx, e), dot(by, e), dot(bz, e)};
                        const float cz = std::cos(_envTurn);
                        const float sz = std::sin(_envTurn);
                        reflections.push_back({cz * el.x - sz * el.y, sz * el.x + cz * el.y, -el.z});
                    } else {
                        reflections.push_back(e - nw * (2 * dot(nw, e)));
                    }
                }
            }
            // The planet's pair: the upper half's map where most of the
            // face's reflections look up, else the lower's, looked at
            // from below; a fixed map has the one. Each reflection lands
            // on the map's circle by its fisheye projection.
            const Texture *envTex = fixedEnv;
            const bool envOnly = env && m.envSlots[slot] == 2; // the map alone, no texture over it
            if (env) {
                float up = 0;
                float down = 0;
                for (const Vec &r : reflections)
                    (r.z >= 0 ? up : down) += r.z * r.z;
                const float sign = fixedEnv || up >= down ? 1.0f : -1.0f;
                if (!fixedEnv)
                    envTex = &_envMap[sign > 0 ? 0 : 1];
                for (size_t k = 0; k < reflections.size(); ++k) {
                    const Vec r = reflections[k] * sign;
                    const float d = std::sqrt(dot(r, r)) + r.z;
                    const float f = d > 1e-6f ? 0.25f / d : 1e9f;
                    if ((r.x * r.x + r.y * r.y) * f * f < 0.25f)
                        poly[k].eu = 0.5f - f * r.x, poly[k].ev = 0.5f - f * r.y;
                    else
                        poly[k].eu = r.x > 0 ? 0.0f : 1.0f, poly[k].ev = r.y > 0 ? 0.0f : 1.0f;
                }
            }
            clipNearInPlace(poly, cam.nearZ);
            if (poly.size() < 3)
                continue;
            projected.clear();
            for (const auto &p : poly) {
                projected.push_back(cam.project(p));
                // The sky behind everything: its depths all scaled alike
                // (textures and light, interpolated over depth, unchanged),
                // so it can be drawn after the ground, only where nothing
                // stands (the depth test turns the rest away before shading).
                if (unlit)
                    projected.back().invZ *= 1e-6f;
                // A site's faces a hair nearer: its floor and ramps lie on
                // the ground itself (the site stands on its model's base),
                // and would lose to it.
                else if (faceModes)
                    projected.back().invZ *= 1.002f;
                else if (atBase)
                    projected.back().invZ *= 1.0005f;
                // (The placing ghost's tinted pass a hair nearer than its
                // depth pass, so it draws where that left its nearest faces.)
                if (_ghostPass == 2)
                    projected.back().invZ *= 1.0002f;
            }
            float area = 0; // positive when clockwise on the screen: a front face
            for (size_t i = 0; i < projected.size(); ++i) {
                const auto &a = projected[i];
                const auto &b = projected[(i + 1) % projected.size()];
                area += a.x * b.y - b.x * a.y;
            }
            // (The sky is seen from inside, and a site from both sides: its
            // first piece, the base, is the model's underside, facing down,
            // and the recordings show it laid as a dark slab on the ground.)
            if (area <= 0 && !((unlit || faceModes) && area < 0))
                continue;
            if (area < 0)
                std::reverse(projected.begin(), projected.end());
            // A site's face seen from behind (through the parts not yet put
            // up): the game's interior material instead of its own
            // (0x506f30 / 0x5076e0 / 0x507a20 test the eye against the face's
            // plane, 0x50cbf0, and switch a back face to the global material
            // 0x848b90, 0x507c6f: glblgame's lbp/txr/interior.lbp, a plain
            // lit dark-grey panel texture), lit from its other side.
            const Texture *const inside =
                faceModes && area < 0 && !unlit && _textured ? namedTexture("lbp/txr/interior.lbp") : nullptr;
            if (inside) {
                const Vec tn = turned(-fn.x, -fn.y, -fn.z);
                const float l = lightLevel(tn.x, tn.y, tn.z);
                for (auto &p : projected)
                    p.s = l;
            }
            ++_drawnFaces;
            const uint32_t textureIndex = face.corners.back().extra[4];
            const Texture *tex =
                _textured && !dark && textureIndex < m.textures.size() && !m.textures[textureIndex].rgba.empty()
                    ? &m.textures[textureIndex]
                    : nullptr;
            if (tex && _sheetFrame > 0 && textureIndex < m.sheetFrames.size() && !m.sheetFrames[textureIndex].empty())
                tex = &m.sheetFrames[textureIndex][size_t(_sheetFrame) % m.sheetFrames[textureIndex].size()];
            if (tex && !tex->mips.empty()) {
                // The face's texels to a pixel: its area in the texture
                // over its area on the screen (both doubled).
                float uvArea = 0;
                for (size_t i = 0; i < projected.size(); ++i) {
                    const auto &a = projected[i];
                    const auto &b = projected[(i + 1) % projected.size()];
                    uvArea += a.u * b.v - b.u * a.v;
                }
                tex = &mipFor(*tex, std::fabs(uvArea) * float(tex->width) * float(tex->height) / std::fabs(area));
            }
            const bool codes = _textured && ground && _colouring == 1;
            // (The shades hold copies of what they read that changes
            // during the frame: the rasteriser may keep them till its
            // flush, drawing on other threads.)
            const bool unlitNow = unlit;
            const std::array<float, 3> *const ownLightNow = ownLight;
            auto litNow = [planet, unlitNow, ownLightNow](float facing, int i) {
                if (unlitNow)
                    return 1.0f;
                if (ownLightNow) // (ambient alone, the diffuse zeroed: every face the same, 0x5416c0)
                    return (*ownLightNow)[size_t(i)];
                return planet ? std::min(1.0f, planet->ambient[size_t(i)] + planet->diffuse[size_t(i)] * facing)
                              : 0.45f + 0.55f * facing;
            };
            const float rtx = _reliefTileX;
            const float rty = _reliefTileY;
            const int pass = _ghostPass;
            auto makeShade = [this, codes, ground, tint, opacity, litNow, rtx, rty,
                              pass](const Texture *faceTex, bool faceDark, bool faceGlows) {
                return [this, codes, ground, tint, opacity, litNow, rtx, rty, pass, tex = faceTex, dark = faceDark,
                        glows = faceGlows](float u, float v, float intensity, uint8_t *out) {
                    auto lit = litNow;
                    float glow = 0; // the unlit layer's alpha here (MdlMaterial::glowSet)
                    // (A site's face begun: a dark grey, as a recording of the
                    // game shows it, about half a finished face's brightness.)
                    static const uint8_t kPlain[3] = {170, 180, 195};
                    static const uint8_t kSiteDark[3] = {70, 73, 70};
                    const uint8_t *col = dark ? kSiteDark : kPlain;
                    uint8_t tricorder[3];
                    uint8_t filtered[3];
                    if (codes && _tricorderClass) {
                        // The relief as the game draws it: the Tricorder's class
                        // tiles on the ground.
                        if (tricorderColour(rtx + u, rty + v, tricorder))
                            col = tricorder;
                    } else if (codes) {
                        const unsigned code =
                            terrainCode(*ground, std::clamp(int(u * 8), 0, 7), std::clamp(int(v * 8), 0, 7));
                        if (code && code < _map.palette.size())
                            col = _map.palette[code].data();
                    } else if (const Texture *tt = tex) {
                        float rgbF[3];
                        float cover;
                        float layer;
                        sampleBilinear(*tt, u, v, rgbF, cover, layer);
                        for (int i = 0; i < 3; ++i)
                            filtered[i] = uint8_t(rgbF[i] + 0.5f);
                        col = filtered;
                        // On the planets the alpha layer is transparency: the
                        // trees' and bushes' outlines. Ground tiles are opaque
                        // (the water's alpha is its environment map's,
                        // envShade; hole_02's rim and ground are two materials
                        // of its own model).
                        const bool opaqueGround = ground != nullptr;
                        // (A keyed texture's outline where half the texels
                        // around are keyed.)
                        // (Its alpha held to the game's 4 bits: the alpha test
                        // drops what's below 16.)
                        const float a =
                            cover < 0.5f || (!tt->alpha.empty() && !opaqueGround && !glows && layer * 255 < 16) ? 0.0f
                            : tt->alpha.empty() || opaqueGround || glows                                        ? 1.0f
                                                                                                                : layer;
                        // (A glowing slot: its texture again at full light over
                        // the lit one, blended by its alpha, held to the game's
                        // 4 bits (ARGB4444; the clear texels its alpha test
                        // drops).)
                        if (glows)
                            glow = layer * 255 < 16 ? 0.0f : layer;
                        if (a == 0)
                            return false;
                        if (pass == 1) // (the ghost's depth pass: its nearest faces, nothing drawn)
                            return true;
                        if (a < 1) { // blend; only mostly opaque texels hide what's drawn later
                            for (int i = 0; i < 3; ++i)
                                out[i] = uint8_t(std::min(255.0f, _raster.fogged(float(col[i]) * lit(intensity, i), i) *
                                                                          a * opacity +
                                                                      float(out[i]) * (1 - a * opacity)));
                            return a * opacity >= 0.5f;
                        }
                    }
                    if (pass == 1)
                        return true;
                    // A see-through model (a cloaked unit) over what's behind it.
                    for (int i = 0; i < 3; ++i) {
                        const float base = tint ? (float(col[i]) + float(tint[i])) / 2 : float(col[i]);
                        float l = lit(intensity, i);
                        if (glow > 0)
                            l = std::min(1.0f, l) * (1 - glow) + glow;
                        const float own = _raster.fogged(base * l, i);
                        out[i] = uint8_t(
                            std::min(255.0f, opacity >= 1 ? own : own * opacity + float(out[i]) * (1 - opacity)));
                    }
                    out[3] = 255;
                    return opacity >= 1;
                };
            };
            const bool glows = !inside && tex && textureIndex < m.glowSlots.size() && m.glowSlots[textureIndex];
            const auto shade = makeShade(inside ? inside : tex, dark, glows);
            // An environment-mapped slot: the map shows through the texture
            // where its alpha layer is clear (a canopy's glass), lit as it is.
            auto envShade = [envTex, envOnly, tex, litNow](float u, float v, float intensity, float eu, float ev,
                                                           float /*tint*/, uint8_t *out) {
                auto lit = litNow;
                auto texel = [](const Texture &t, float tu, float tv) {
                    return size_t(wrapTexel(tv, t.height)) * size_t(t.width) + size_t(wrapTexel(tu, t.width));
                };
                // The map filtered (a recording of the game shows its
                // alpine water's cloud map smooth, not in texels), wrapping.
                float e[3];
                {
                    const Texture &em = *envTex;
                    const float fx = eu * float(em.width) - 0.5f;
                    const float fy = ev * float(em.height) - 0.5f;
                    const float x0 = std::floor(fx);
                    const float y0 = std::floor(fy);
                    const float ax = fx - x0;
                    const float ay = fy - y0;
                    auto at = [&](float px, float py, int i) {
                        int tx = int(px) % em.width;
                        int ty = int(py) % em.height;
                        tx += tx < 0 ? em.width : 0;
                        ty += ty < 0 ? em.height : 0;
                        return float(em.rgba[(size_t(ty) * size_t(em.width) + size_t(tx)) * 4 + size_t(i)]);
                    };
                    for (int i = 0; i < 3; ++i)
                        e[i] = (at(x0, y0, i) * (1 - ax) + at(x0 + 1, y0, i) * ax) * (1 - ay) +
                               (at(x0, y0 + 1, i) * (1 - ax) + at(x0 + 1, y0 + 1, i) * ax) * ay;
                }
                static const uint8_t kPlain[3] = {170, 180, 195};
                const uint8_t *col = kPlain;
                float a = 1;
                if (envOnly)
                    a = 0;
                else if (tex) {
                    const size_t k = texel(*tex, u, v);
                    col = &tex->rgba[k * 4];
                    a = tex->alpha.empty() ? 1.0f : float(tex->alpha[k]) / 255;
                }
                for (int i = 0; i < 3; ++i)
                    out[i] = uint8_t(std::min(255.0f, float(col[i]) * lit(intensity, i) * a + e[i] * (1 - a) + 0.5f));
                out[3] = 255;
                return true;
            };
            // (A site's face being built isn't drawn whole: only its cells
            // done, below. STNW.exe's face list draw, 0x506f30-0x50764c,
            // has no shell, colour or fade for it: through the rest the
            // ground, or the floor, shows.)
            for (size_t i = 1; !dark && i + 1 < projected.size(); ++i) {
                if (env && !inside)
                    _raster.drawTriangle(projected[0], projected[i], projected[i + 1], envShade);
                else
                    _raster.drawTriangle(projected[0], projected[i], projected[i + 1], shade);
            }
            if (ground && !env && !dark)
                drawShadows(poly, shade);
            if (_outlines)
                outlines.push_back(projected);
            // A site's face being built: its cells done so far textured over
            // its dark (a recording of the game: row by row, 800 by 1200 in
            // its plane; exe-tables.md#construction), a hair nearer.
            if (dark && cellsDone && fi < cellsDone->size() && (*cellsDone)[fi] > 0 && _textured &&
                textureIndex < m.textures.size() && !m.textures[textureIndex].rgba.empty()) {
                const FaceGrid grid = faceGrid(m.geo, uint32_t(fi));
                struct Corner {
                    double px, py;
                    float x, y, z, u, v;
                };
                std::vector<Corner> face0;
                for (const auto &corner : face.corners) {
                    const Vec3 vv = verts[corner.vertex];
                    face0.push_back({vv.x * grid.across[0] + vv.y * grid.across[1] + vv.z * grid.across[2],
                                     vv.x * grid.up[0] + vv.y * grid.up[1] + vv.z * grid.up[2], vv.x, vv.y, vv.z,
                                     corner.u, corner.v});
                }
                auto clip = [](const std::vector<Corner> &in, bool alongUp, double at, bool keepAbove) {
                    std::vector<Corner> out;
                    for (size_t i = 0; i < in.size(); ++i) {
                        const Corner &a = in[i];
                        const Corner &b = in[(i + 1) % in.size()];
                        double da = (alongUp ? a.py : a.px) - at;
                        double db = (alongUp ? b.py : b.px) - at;
                        if (!keepAbove)
                            da = -da, db = -db;
                        if (da >= 0)
                            out.push_back(a);
                        if ((da >= 0) != (db >= 0)) {
                            const double t = da / (da - db);
                            const float ft = float(t);
                            out.push_back({a.px + (b.px - a.px) * t, a.py + (b.py - a.py) * t, a.x + (b.x - a.x) * ft,
                                           a.y + (b.y - a.y) * ft, a.z + (b.z - a.z) * ft, a.u + (b.u - a.u) * ft,
                                           a.v + (b.v - a.v) * ft});
                        }
                    }
                    return out;
                };
                const auto cellShade =
                    makeShade(inside ? inside : &m.textures[textureIndex], false,
                              !inside && textureIndex < m.glowSlots.size() && m.glowSlots[textureIndex]);
                const Vec tn = inside ? turned(-fn.x, -fn.y, -fn.z) : turned(fn.x, fn.y, fn.z);
                const float faceLight = lightLevel(tn.x, tn.y, tn.z);
                const size_t done = std::min<size_t>((*cellsDone)[fi], grid.cells.size());
                for (size_t k = 0; k < done; ++k) {
                    const auto &cell = grid.cells[k];
                    auto part = clip(face0, false, cell[0], true);
                    part = clip(part, false, cell[1], false);
                    part = clip(part, true, cell[2], true);
                    part = clip(part, true, cell[3], false);
                    if (part.size() < 3)
                        continue;
                    poly.clear();
                    for (const Corner &q : part) {
                        const Vec tv = turned(q.x, q.y, q.z);
                        poly.push_back(cam.toView(
                            Vec{origin.x + tv.x * scale, origin.y + tv.y * scale, origin.z + tv.z * scale * rise}, q.u,
                            q.v));
                        poly.back().s = faceLight;
                    }
                    clipNearInPlace(poly, cam.nearZ);
                    if (poly.size() < 3)
                        continue;
                    projected.clear();
                    for (const auto &q : poly) {
                        projected.push_back(cam.project(q));
                        projected.back().invZ *= 1.004f;
                    }
                    float a2 = 0;
                    for (size_t i = 0; i < projected.size(); ++i) {
                        const auto &a = projected[i];
                        const auto &b = projected[(i + 1) % projected.size()];
                        a2 += a.x * b.y - b.x * a.y;
                    }
                    if (a2 < 0)
                        std::reverse(projected.begin(), projected.end());
                    for (size_t i = 1; i + 1 < projected.size(); ++i)
                        _raster.drawTriangle(projected[0], projected[i], projected[i + 1], cellShade);
                }
            }
        }
    };

    // The sky round the eye, behind everything (its depths scaled down),
    // drawn after the ground: most of the screen is ground, and sky drawn
    // first was all painted over (a render near twice as long).
    auto drawSky = [&] {
        if (!_textured || _skyMain.geo.faces.empty())
            return;
        unlit = true;
        const bool outlined = _outlines;
        _outlines = false;
        // (Round the eye across, at a fixed height up: STNW.exe's sky
        // matrix, 0x4fa790, takes the eye's x and y and z 42500.)
        const Vec skyAt{cam.eye.x, cam.eye.y, 42500.0f};
        drawModel(_skyMain, skyAt, 1, 0, nullptr);
        _outlines = outlined;
        unlit = false;
        // The band (0x513210): untextured, each face its slot's colour, its
        // alpha a corner's v (0 at a ring's edge to 1 at its other), blended
        // over the dome without writing depth, so its two rings fade into
        // the sky. Its quads only: each is stored again as two triangles,
        // which drawn too (opaque, as Reluva had them) left a lattice of
        // their edges over the grey ring.
        for (const auto &face : _skyBand.geo.faces) {
            if (face.corners.size() != 4 || face.part >= _skyBand.geo.parts.size())
                continue;
            const uint32_t slot = face.corners.back().extra[4];
            if (slot >= _skyBand.textures.size() || _skyBand.textures[slot].rgba.empty())
                continue;
            const uint8_t *rgb = _skyBand.textures[slot].rgba.data();
            const auto &verts = _skyBand.geo.parts[face.part].vertices;
            poly.clear();
            for (const auto &corner : face.corners) {
                const Vec3 &v = verts[corner.vertex];
                poly.push_back(cam.toView(Vec{skyAt.x + v.x, skyAt.y + v.y, skyAt.z + v.z}, corner.v, 0));
            }
            clipNearInPlace(poly, cam.nearZ);
            if (poly.size() < 3)
                continue;
            projected.clear();
            for (const auto &p : poly) {
                projected.push_back(cam.project(p));
                // (Over the dome always, behind all else: the game draws
                // the sky with no depth test, 0x52d970; here its depths a
                // little nearer than the dome's, else the two fight.)
                projected.back().invZ *= 1e-5f;
            }
            const uint8_t r = rgb[0];
            const uint8_t g = rgb[1];
            const uint8_t bl = rgb[2];
            auto blend = [r, g, bl](float u, float, uint8_t *out) {
                const float al = std::clamp(u, 0.0f, 1.0f);
                out[0] = uint8_t(float(out[0]) + (float(r) - float(out[0])) * al);
                out[1] = uint8_t(float(out[1]) + (float(g) - float(out[1])) * al);
                out[2] = uint8_t(float(out[2]) + (float(bl) - float(out[2])) * al);
                return false;
            };
            for (size_t i = 1; i + 1 < projected.size(); ++i)
                _raster.drawTriangle(projected[0], projected[i], projected[i + 1], blend);
        }
    };
    // In play, the game camera's fog and far plane (exe-tables.md#fog): from
    // 40960 units out to all the planet's fog colour, and nothing drawn, at
    // 90112.
    const bool fogged = _distanceFog && planet;
    auto setFog = [&] {
        if (!fogged)
            return;
        uint8_t rgb[3];
        for (int i = 0; i < 3; ++i)
            rgb[i] = uint8_t(std::lround(std::clamp(planet->fog[size_t(i)], 0.0f, 1.0f) * 255));
        _raster.setFog(kFogStart, kFogEnd, rgb);
    };
    setFog();

    for (int by = 0; by < _map.height; ++by)
        for (int bx = 0; bx < _map.width; ++bx) {
            const auto &block = _map.blocks[_map.cells[size_t(by) * size_t(_map.width) + size_t(bx)].block];
            for (int slot = 0; slot < 4; ++slot) {
                const GmfMap::Tile &tile = _map.tiles[block[size_t(slot)]];
                const Vec origin{(float(bx * 2 + kSlotX[slot]) + 0.5f) * kTileSize,
                                 (float(by * 2 + kSlotY[slot]) + 0.5f) * kTileSize, 0};
                const TileModel &m = tileModel(tile.model);
                if (!m.error.empty())
                    continue;
                // Skip tiles behind the camera or well off the screen, by a
                // ball round the tile as it stands (its heights' middle: the
                // ground can stand thousands up, and a ball at 0 under a
                // ridge just below the eye fell off the screen's bottom).
                const float halfZ = (m.highZ - m.lowZ) / 2;
                const float radius = std::sqrt(tileRadius * tileRadius + halfZ * halfZ);
                const ViewVertex c = cam.toView({origin.x, origin.y, (m.lowZ + m.highZ) / 2});
                if (c.z < -radius || (fogged && c.z > kFogEnd + 2 * kTileSize))
                    continue;
                if (c.z > radius) {
                    const float margin = radius * cam.focal / (c.z - radius);
                    const ScreenVertex s = cam.project(c);
                    if (s.x < -margin || s.x > float(w) + margin || s.y < -margin || s.y > float(h) + margin)
                        continue;
                }
                ++_drawnTiles;
                static constexpr float kCos[4] = {1, 0, -1, 0};
                static constexpr float kSin[4] = {0, 1, 0, -1};
                const int deposit = _map.cells[size_t(by) * size_t(_map.width) + size_t(bx)].deposit();
                const uint8_t *tint = _textured && _colouring == 2 && deposit >= 1 && deposit <= 6
                                          ? kDepositColours[deposit - 1]
                                          : nullptr;
                _reliefTileX = float(bx * 2 + kSlotX[slot]), _reliefTileY = float(by * 2 + kSlotY[slot]);
                drawModel(m, origin, kCos[tile.rotation], kSin[tile.rotation], &tile, tint);
            }
        }
    // (The sky unfogged: the far plane would turn it all away.)
    _raster.clearFog();
    drawSky();
    setFog();
    // Placed objects big enough on the screen to see.
    if (_scenery)
        for (size_t i = 0; i < _placed.size(); ++i) {
            if (i < _hidden.size() && _hidden[i])
                continue;
            const Placed &o = _placed[i];
            const Vec up{o.normal.x, o.normal.y, o.normal.z};
            const Vec at{o.position.x, o.position.y, o.position.z};
            const ViewVertex c = cam.toView(at);
            if (c.z < cam.nearZ)
                continue;
            const float r = std::max(o.model->geo.radius, 256.0f) * cam.focal / c.z;
            const ScreenVertex sv = cam.project(c);
            if (r < 1.5f || sv.x < -r || sv.x > float(w) + r || sv.y < -r || sv.y > float(h) + r)
                continue;
            // In play, decor as the game's two passes draw it: its model
            // nearer than the fog's start (cut there), beyond it a sprite
            // facing the camera, unlit and fogged: its far texture, half
            // its radius each way round half its radius up.
            if (fogged && o.decor) {
                const float rr = o.model->geo.radius * o.scale;
                const ViewVertex mid = cam.toView(Vec{at.x, at.y, at.z + rr / 2});
                if (o.billboard && mid.z + rr >= kFogStart && mid.z >= kFogStart && mid.z <= kFogEnd)
                    if (const Texture *sprite = billboard(o.billboard)) {
                        const ScreenVertex sm = cam.project(mid);
                        const float half = rr / 2 * cam.focal / mid.z;
                        if (half >= 0.5f) {
                            ++_drawnObjects;
                            // (Lit as the game's sprites are, 0x501ad5: ambient
                            // and half the diffuse light.)
                            std::array<float, 3> spriteLight{1, 1, 1};
                            if (_planet)
                                for (int ch = 0; ch < 3; ++ch)
                                    spriteLight[size_t(ch)] = std::min(1.0f, _planet->ambient[size_t(ch)] +
                                                                                 0.5f * _planet->diffuse[size_t(ch)]);
                            auto texel = [this, sprite, spriteLight](float u, float v, uint8_t *out) {
                                const int tx = std::clamp(int(u * float(sprite->width)), 0, sprite->width - 1);
                                const int ty = std::clamp(int(v * float(sprite->height)), 0, sprite->height - 1);
                                // (Its alpha layer is its shape.)
                                const size_t k = size_t(ty) * size_t(sprite->width) + size_t(tx);
                                const uint8_t *t = &sprite->rgba[k * 4];
                                const float a = t[3] == 0               ? 0.0f
                                                : sprite->alpha.empty() ? 1.0f
                                                                        : float(sprite->alpha[k]) / 255;
                                if (a <= 0)
                                    return false;
                                for (int ch = 0; ch < 3; ++ch)
                                    out[ch] = uint8_t(_raster.fogged(float(t[ch]) * spriteLight[size_t(ch)], ch) * a +
                                                      float(out[ch]) * (1 - a) + 0.5f);
                                out[3] = 255;
                                return a >= 0.5f;
                            };
                            const float iz = 1 / mid.z;
                            const ScreenVertex q0{sm.x - half, sm.y - half, iz, 0, 0};
                            const ScreenVertex q1{sm.x + half, sm.y - half, iz, 1, 0};
                            const ScreenVertex q2{sm.x + half, sm.y + half, iz, 1, 1};
                            const ScreenVertex q3{sm.x - half, sm.y + half, iz, 0, 1};
                            _raster.drawTriangle(q0, q1, q2, texel);
                            _raster.drawTriangle(q0, q2, q3, texel);
                        }
                    }
                if (mid.z - rr > kFogStart)
                    continue;
                _raster.setDepthLimit(kFogStart);
                ++_drawnObjects;
                drawModel(*o.model, at, 1, 0, nullptr, nullptr, o.scale, 1, nullptr, 1, 0, o.onSlope ? &up : nullptr);
                _raster.setDepthLimit(0);
                continue;
            }
            ++_drawnObjects;
            drawModel(*o.model, at, std::cos(o.angle), std::sin(o.angle), nullptr, nullptr, o.scale, 1, nullptr, 1, 0,
                      o.onSlope ? &up : nullptr);
        }
    // The buildings, whatever their size on the screen.
    // Under construction, as a recording of the game shows it: its
    // deconstructed model, each section's faces appearing in build order,
    // dark as the bees begin one, its cells textured one by one
    // (exe-tables.md#construction), its cells textured one by one as they
    // are done. Nothing before the bees begin. Without that
    // model: the building pressed flat, then rising.
    constexpr float kApron = 0.15f;
    std::vector<uint8_t> faceModes;
    std::vector<uint16_t> cellsDone;
    for (const Placed &o : _buildings) {
        const Vec at{o.position.x, o.position.y, o.position.z};
        if (o.progress < 0 || cam.toView(at).z < cam.nearZ)
            continue;
        ++_drawnObjects;
        if (o.progress < 1 && o.site) {
            faceModes.assign(o.site->geo.faces.size(), 0);
            cellsDone.assign(o.site->geo.faces.size(), 0);
            for (size_t k = 0; k < 4; ++k) {
                int total = 2;
                for (const auto &f : o.siteFaces[k])
                    total += f.second;
                const float share = o.sections[k] >= 0 ? o.sections[k] : o.progress;
                const float done = share * float(total);
                float start = 1; // (the bee's first task)
                for (const auto &[fi, cost] : o.siteFaces[k]) {
                    if (fi < faceModes.size()) {
                        faceModes[fi] = done < start ? 0 : done < start + float(cost) ? 1 : 2;
                        // (Its cells placed so far, the face's first with it.)
                        if (faceModes[fi] == 1)
                            cellsDone[fi] = uint16_t(std::clamp(int(std::floor(done - start)) + 1, 0, cost - 1));
                    }
                    start += float(cost);
                }
            }
            drawModel(*o.site, at, std::cos(o.angle), std::sin(o.angle), nullptr, nullptr, o.scale, 1, nullptr, 1, 0,
                      nullptr, &faceModes, &cellsDone);
            continue;
        }
        const float rise = o.progress >= 1 ? 1 : std::max(0.02f, (o.progress - kApron) / (1 - kApron));
        _sheetFrame = o.sheetFrame;
        drawModel(*o.model, at, std::cos(o.angle), std::sin(o.angle), nullptr, nullptr, o.scale, rise);
        _sheetFrame = 0;
    }
    // While it goes up, its bees at work on it (STNW.exe's piece task,
    // 0x6036e0 / 0x6038e0): one a section in progress, up to four (the
    // first sections with work left, as Economy::buildTick works them),
    // its grabber's tip (the model's polygon_grab, 369 along its -y) on the
    // middle of the cell it's building and its body standing out from the
    // face along the face's normal: upright over a floor, level against a
    // wall. Each piece is 11 ticks, the arm's manipulate run once, frame by
    // tick out to its fourth frame and back, then held.
    for (size_t i = 0; i < _buildings.size() && i < _buildingAreas.size(); ++i) {
        const Placed &o = _buildings[i];
        if (o.progress >= 1 || o.builder.empty())
            continue;
        const TileModel &bee = namedModel(o.builder, false);
        const Motion &motion = motionOf(o.builder);
        if (!bee.error.empty())
            continue;
        if (o.site) {
            const GeoModel &g = o.site->geo;
            const float c = std::cos(o.angle);
            const float sn = std::sin(o.angle);
            // The model's middle, for which side of a wall is outside.
            float cx = 0;
            float cy = 0;
            float cz = 0;
            size_t nv = 0;
            for (const auto &part : g.parts)
                for (const auto &v : part.vertices)
                    cx += v.x, cy += v.y, cz += v.z, ++nv;
            if (nv)
                cx /= float(nv), cy /= float(nv), cz /= float(nv);
            int placed = 0;
            for (size_t k = 0; k < 4 && placed < std::min(o.builders, 4); ++k) {
                int total = 2;
                for (const auto &f : o.siteFaces[k])
                    total += f.second;
                const float share = o.sections[k] >= 0 ? o.sections[k] : o.progress;
                if (share >= 1 || o.siteFaces[k].empty())
                    continue;
                ++placed;
                const float done = share * float(total);
                // The cell it's on and the one before it (the section's
                // cells in build order, faces in turn): each piece a hop
                // from the last cell to this one over its first 10 of 11
                // ticks (0x6036e0), eased; its arm's manipulate run once
                // out to its fourth frame and back as it goes.
                std::vector<std::pair<uint32_t, int>> cells; // (face, cell), up to this one
                {
                    float start = 1;
                    for (const auto &[fi, cost] : o.siteFaces[k]) {
                        // (The face's own last cycle, past its cells, at its
                        // last cell: Reluva had found no cell there, so the
                        // bee vanished for a piece and popped up at the next
                        // face, unhopped.)
                        for (int cl = 0; cl < cost; ++cl)
                            if (start + float(cl) <= done || cells.empty())
                                cells.push_back({fi, std::min(cl, std::max(0, cost - 2))});
                        start += float(cost);
                        if (start > done)
                            break;
                    }
                }
                const float piece = done - std::floor(done);
                auto outward = [&](std::array<float, 3> at, std::array<float, 3> n) {
                    // Outward: up over a floor or roof, away from the
                    // middle against a wall.
                    if (std::abs(n[2]) > 0.7f ? n[2] < 0 : (at[0] - cx) * n[0] + (at[1] - cy) * n[1] < 0)
                        n = {-n[0], -n[1], -n[2]};
                    return n;
                };
                std::array<float, 3> at{};
                std::array<float, 3> n{};
                if (cells.empty() || !siteCell(g, cells.back().first, size_t(cells.back().second), at, n))
                    continue;
                n = outward(at, n);
                const float reach = 369.4f * kBeeScale;
                // Its body (the grab tip on the cell, the body back from it
                // along the face's normal) in the world.
                auto body = [&](const std::array<float, 3> &p, const std::array<float, 3> &q) {
                    const float px = c * p[0] - sn * p[1];
                    const float py = sn * p[0] + c * p[1];
                    const float qx = c * q[0] - sn * q[1];
                    const float qy = sn * q[0] + c * q[1];
                    return Vec{o.position.x + px * o.scale + qx * reach, o.position.y + py * o.scale + qy * reach,
                               o.position.z + p[2] * o.scale + q[2] * reach};
                };
                Vec pos = body(at, n);
                if (cells.size() >= 2) {
                    std::array<float, 3> at0{};
                    std::array<float, 3> n0{};
                    if (siteCell(g, cells[cells.size() - 2].first, size_t(cells[cells.size() - 2].second), at0, n0)) {
                        n0 = outward(at0, n0);
                        // The hop (the piece task 0x6036e0, its mover 0x5f9790
                        // / 0x5fa170): the body in a straight line, eased as
                        // a curve from rest to rest (10 t^3 - 15 t^4 + 6 t^5),
                        // its tick k showing k / 10, the first already a
                        // tenth on; its turn (0x5fa4d0 / 0x5fa400) a
                        // smoothstep a tick behind, stopping at 0.9 of its
                        // time (0.972 of the way). (The hop is max(10,
                        // distance / 1000) ticks, the bees' speed set to 1000
                        // at start-up, 0x5c1228: 10 within any building.)
                        const float t = piece * 11.0f;
                        const float m = std::clamp((t + 1) / 10, 0.0f, 1.0f);
                        const float e = m * m * m * (10 - 15 * m + 6 * m * m);
                        const float tw = std::clamp(t / 10, 0.0f, 0.9f);
                        const float et = tw * tw * (3 - 2 * tw);
                        const Vec p0 = body(at0, n0);
                        pos = Vec{p0.x + (pos.x - p0.x) * e, p0.y + (pos.y - p0.y) * e, p0.z + (pos.z - p0.z) * e};
                        for (int q = 0; q < 3; ++q)
                            n[size_t(q)] = n0[size_t(q)] + (n[size_t(q)] - n0[size_t(q)]) * et;
                        const float nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                        if (nl > 1e-3f)
                            n = {n[0] / nl, n[1] / nl, n[2] / nl};
                    }
                }
                const float wnx = c * n[0] - sn * n[1];
                const float wny = sn * n[0] + c * n[1];
                const float wnz = n[2];
                if (cam.toView(pos).z < cam.nearZ)
                    continue;
                // Its -y along the face, inward (-n): headed by n's level
                // part, nosed down by its height.
                const float level = std::hypot(wnx, wny);
                // (On a level face, nose down, its top along the cell's own
                // up, the face's normal x its first edge (0x504d90, 0x516d80),
                // turned with the building; Reluva had taken the building's
                // angle.)
                float a = o.angle;
                if (level > 1e-3f)
                    a = std::atan2(-wnx, wny);
                else if (!cells.empty()) {
                    const FaceGrid fg = faceGrid(g, cells.back().first);
                    const float ux = c * float(fg.up[0]) - sn * float(fg.up[1]);
                    const float uy = sn * float(fg.up[0]) + c * float(fg.up[1]);
                    if (std::hypot(ux, uy) > 1e-3f)
                        a = std::atan2(ux, -uy);
                }
                const float pitchUp = std::asin(std::clamp(-wnz, -1.0f, 1.0f));
                Pose pose;
                if (!motion.animations.empty()) {
                    const auto &frames = motion.animations[0].frames;
                    // (Its arm steps forward only, a frame a tick from the
                    // piece's first, out to its third and on round, resting
                    // at 0 once it wraps: 0x5bf080 / 0x5bf0b0 -> 0x509160.)
                    const int t = std::clamp(int(piece * 11.0f), 0, 10);
                    const size_t f = size_t(t + 1) < frames.size() ? size_t(t + 1) : 0;
                    pose = framePose(bee.geo, motion.mdl, frames[std::min(f, frames.size() - 1)]);
                }
                ++_drawnObjects;
                drawModel(bee, pos, std::cos(a), std::sin(a), nullptr, nullptr, kBeeScale, 1, &pose, 1, 0, nullptr,
                          nullptr, nullptr, pitchUp);
            }
            continue;
        }
        const auto &[bx, by, hw, hh] = _buildingAreas[i];
        for (int k = 0; k < std::min(o.builders, 4); ++k) {
            const float sx = k & 1 ? 1.0f : -1.0f;
            const float sy = (k == 0 || k == 3) ? 1.0f : -1.0f;
            const float x = bx + sx * (hw - 512) * 0.8f;
            const float y = by + sy * (hh - 512) * 0.8f;
            const Vec at{x, y, groundHeight(x, y)};
            if (cam.toView(at).z < cam.nearZ)
                continue;
            Pose pose;
            if (!motion.animations.empty()) {
                const auto &frames = motion.animations[0].frames;
                const size_t f = size_t(_animClockMs / kFrameMs) + size_t(k) * frames.size() / 4;
                pose = framePose(bee.geo, motion.mdl, frames[f % frames.size()]);
            }
            // Facing the middle (the models face along −y; see the units).
            const float a = std::atan2(by - y, bx - x) + kPi / 2;
            ++_drawnObjects;
            drawModel(bee, at, std::cos(a), std::sin(a), nullptr, nullptr, kBeeScale, 1, &pose);
        }
    }
    if (_ghost) {
        // The building being placed, as STNW.exe draws it (0x5416c0): its
        // constructed model a third opaque, lit by an ambient light alone
        // (the diffuse zeroed), pure green where it can go and pure red
        // where it can't.
        static const std::array<float, 3> kGreen{0, 1, 0};
        static const std::array<float, 3> kRed{1, 0, 0};
        const Vec at{_ghost->position.x, _ghost->position.y, _ghost->position.z};
        ownLight = _ghostValid ? &kGreen : &kRed;
        // Its nearest faces alone, tinted over the scene: first their depths,
        // then the tint where they are (the recordings show a clean shell;
        // blended face by face in the file's order its inner and far faces
        // had shown through or covered the near ones).
        if (cam.toView(at).z >= cam.nearZ)
            for (int pass : {1, 2}) {
                _ghostPass = pass;
                drawModel(
                    *_ghost->model, at, 1, 0, nullptr, nullptr, 1, 1, nullptr,
                    1.0f /
                        3); // (in its model's own facing: the building put up there stands half a turn round, as a recording of F1's vehicle yard shows)
            }
        _ghostPass = 0;
        ownLight = nullptr;
    }
    // The units, facing their heading (the models face along −y, so a
    // quarter turn more: the guns of every turret rest pointing that way,
    // the bird of prey's nose gun is there, and in the tutorial a ground
    // scout drives tall end first), drawn at their types' scales (STNW.exe's
    // model component scales the world transform by it, 0x5d7aa4; Reluva
    // had drawn every unit 4 times its model, fitted to a tutorial frame, so
    // R8's Romulan vehicles stood far too large beside their buildings).
    for (const UnitDraw &u : _units) {
        const TileModel &m = namedModel(u.model, false);
        if (!m.error.empty())
            continue;
        // (On its own node layer's ground: under a bridge, the riverbed.)
        const float ground = u.layer >= 0 ? groundHeight(u.x, u.y, 1 << (u.layer + 1)) : groundHeight(u.x, u.y);
        // (At least as high as its model reaches below its origin, its
        // bottom on the ground: the game's model component keeps that
        // depth x the scale, 0x5d64e0, and an object stands that far up,
        // 0x5d66cb, its movement reading it back, 0x5d6060.)
        const Vec at{u.x, u.y, ground + std::max(u.lift, std::max(0.0f, -m.geo.zMin) * u.scale)};
        if (cam.toView(at).z < cam.nearZ)
            continue;
        ++_drawnObjects;
        const float a = u.heading + kPi / 2;
        Pose pose;
        if (u.turretYaw != 0 || u.gunPitch != 0)
            if (const Motion &motion = motionOf(u.model); motion.turret)
                pose = turretPose(m.geo, motion.mdl, u.turretYaw, u.gunPitch);
        if (u.opacity <= 0)
            continue;
        // A ground vehicle pitched to the ground's slope along its heading
        // (STNW.exe's ground units: the angle between up and their way,
        // within 45 degrees, 0x5f9de0; here from the ground a model's half
        // length either side, on its own layer). Not a flier or a bee.
        const Tilt *tilt = tiltOf(u);
        const float pitchUp = tilt ? tilt->pitch : unitPitch(u, m);
        const float roll = tilt ? tilt->roll : 0;
        _sheetFrame = u.sheetFrame;
        drawModel(m, at, std::cos(a), std::sin(a), nullptr, nullptr, u.scale, 1, &pose, u.opacity, u.shimmer, nullptr,
                  nullptr, nullptr, pitchUp, roll);
        _sheetFrame = 0;
    }
    _raster.setDeferred(false);
    for (const auto &o : outlines)
        for (size_t i = 0; i < o.size(); ++i) {
            const auto &a = o[i];
            const auto &b = o[(i + 1) % o.size()];
            const int steps = int(std::ceil(std::max(std::fabs(b.x - a.x), std::fabs(b.y - a.y))));
            if (steps > 4 * (w + h))
                continue;
            for (int k = 0; k <= steps; ++k) {
                const float t = steps ? float(k) / float(steps) : 0;
                const int x = int(a.x + (b.x - a.x) * t);
                const int y = int(a.y + (b.y - a.y) * t);
                if (x >= 0 && y >= 0 && x < w && y < h) {
                    uint8_t *px = _screen.row(y) + x * 4;
                    px[0] = 240, px[1] = 240, px[2] = 200;
                }
            }
        }
    // Selected units: over each, its side's emblem once for any health
    // and once more past each fifth, up to five (STNW.exe 0x5d7110 ->
    // 0x5de0f0, the thresholds strict): each a 256 x 256 sprite facing the
    // camera (its quad 32 x 32 at 8 times, 0x521850, 0x500b10), 164 below to
    // 92 above a point 20 over the model's top plus a tenth of its height
    // (0x5d736b), the row 192 apart along the world's x from the middle out
    // (0, -1, +1, -2, +2); the race's two pictures swapping every 10
    // paints (fed_s / fed_ss, 0x52d401 -> 0x5de0e0). Reluva had drawn
    // small dashes in a zigzag. Depth-tested and fogged as models are
    // (drawn with the object in the actors' pass, 0x52dab9; the material's
    // per-vertex fog, 0x5127f8): the fog as the scene's.
    setFog();
    const bool second = (_animClockMs / kBlinkMs) % 2 == 1;
    for (const UnitDraw &u : _units) {
        if (!u.selected || u.health <= 0)
            continue;
        const Texture *sprite = selectionMark(u.race, second);
        const TileModel &m = namedModel(u.model, false);
        if (!sprite || !m.error.empty())
            continue;
        const float ground = u.layer >= 0 ? groundHeight(u.x, u.y, 1 << (u.layer + 1)) : groundHeight(u.x, u.y);
        const float top = m.geo.zMax * u.scale;
        const float bottom = m.geo.zMin * u.scale;
        const float z = ground + u.lift + std::max(0.0f, -bottom) + top + 0.1f * (top - bottom) + 20;
        const int marks = 1 + int(u.health > 0.2f) + int(u.health > 0.4f) + int(u.health > 0.6f) + int(u.health > 0.8f);
        static constexpr float kAlong[5] = {0, -192, 192, -384, 384};
        for (int k = 0; k < marks; ++k) {
            const ViewVertex c = cam.toView(Vec{u.x + kAlong[k], u.y, z});
            if (c.z < cam.nearZ)
                continue;
            // (View space: x across, y up; the quad 128 each side, from 164
            // below the anchor to 92 above: its corners y -34 to -2 times 8
            // with the list's offset (0, -180, 0), 0x5219f0, taken down.
            // The recordings, F1's phaser tanks and K1's photon artillery
            // side on, show them just above the vehicle, as so; read the
            // other way, 196 to 452 up, they stood three times too high.)
            auto corner = [&](float dx, float dy, float tu, float tv) {
                return cam.project(ViewVertex{c.x + dx, c.y + dy, c.z, tu, tv});
            };
            ScreenVertex q0 = corner(-128, 92, 0, 0);
            ScreenVertex q1 = corner(128, 92, 1, 0);
            ScreenVertex q2 = corner(128, -164, 1, 1);
            ScreenVertex q3 = corner(-128, -164, 0, 1);
            auto texel = [sprite](float tu, float tv, uint8_t *out) {
                const int tx = std::clamp(int(tu * float(sprite->width)), 0, sprite->width - 1);
                const int ty = std::clamp(int(tv * float(sprite->height)), 0, sprite->height - 1);
                const size_t i = size_t(ty) * size_t(sprite->width) + size_t(tx);
                const uint8_t *t = &sprite->rgba[i * 4];
                const float al = t[3] == 0 ? 0.0f : sprite->alpha.empty() ? 1.0f : float(sprite->alpha[i]) / 255;
                if (al <= 0)
                    return false;
                for (int ch = 0; ch < 3; ++ch)
                    out[ch] = uint8_t(float(t[ch]) * al + float(out[ch]) * (1 - al) + 0.5f);
                return al >= 0.5f;
            };
            _raster.drawTriangle(q0, q1, q2, texel);
            _raster.drawTriangle(q0, q2, q3, texel);
        }
    }
}

// A picture from the archives by name (cached; nullptr if it's missing).
const Texture *MapViewer::namedTexture(const std::string &name) {
    auto [it, added] = _selectionMarks.try_emplace(name);
    if (added)
        for (const auto &a : _archives)
            if (const CatEntry *e = a->find(name)) {
                std::vector<uint8_t> data;
                if (a->read(*e, data) || decodeTexture(data, it->second))
                    it->second = Texture{};
                break;
            }
    return it->second.rgba.empty() ? nullptr : &it->second;
}

// A side's selection mark (its misc archive's lbp/txr picture, the second
// of the pair every other half second): the Federation's fed_s and fed_ss,
// the Klingons' kln_s and kln_ss, the Romulans' rom_hs and rom_hss.
const Texture *MapViewer::selectionMark(char race, bool second) {
    const std::string name = race == 'K'   ? (second ? "lbp/txr/kln/kln_ss.lbp" : "lbp/txr/kln/kln_s.lbp")
                             : race == 'R' ? (second ? "lbp/txr/rom/rom_hss.lbp" : "lbp/txr/rom/rom_hs.lbp")
                                           : (second ? "lbp/txr/fed/fed_ss.lbp" : "lbp/txr/fed/fed_s.lbp");
    auto [it, added] = _selectionMarks.try_emplace(name);
    if (added)
        for (const auto &a : _archives)
            if (const CatEntry *e = a->find(name)) {
                std::vector<uint8_t> data;
                if (a->read(*e, data) || decodeTexture(data, it->second))
                    it->second = Texture{};
                break;
            }
    return it->second.rgba.empty() ? nullptr : &it->second;
}

} // namespace reluva::newworlds
