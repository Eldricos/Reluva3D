// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <limits>
#include "engines/newworlds/game/savestate.h"
#include "common/events.h"
#include "common/system.h"
#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/types.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/game_ui.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/ui/cursors.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/render/view3d.h"
#include "engines/newworlds/game/world.h"
#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/game/planet_data.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"

#include <filesystem>
#include <functional>
#include <array>
#include <map>
#include <random>
#include <set>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Data viewers used by the New Worlds engine until the game itself runs.
// Each draws into the engine's 640x480 RGBA32 screen and reports its state in
// the window title.

namespace reluva::newworlds {

// Browses every texture.
//   Left/Right: previous/next   PageUp/PageDown: jump 10   Home/End: first/last
//   F: filter (all, failed, colour-keyed, with alpha)
class TextureViewer {
public:
    TextureViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _textures.size(); }
    void activate(); // redraw and retitle after switching to this viewer
    void handleKey(uint32_t key);

private:
    struct TextureRef {
        EntryRef ref;
        bool ok = false;
        bool colourKeyed = false;
        bool alpha = false;
    };

    void classify();
    void applyFilter(int filter);
    void show(int index);
    void fill(int x0, int y0, int w, int h, uint8_t r, uint8_t g, uint8_t b);
    void drawCheckerboard();
    void drawTexture(const Texture &tex);

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    std::vector<TextureRef> _textures;
    std::vector<size_t> _visible; // indices into textures_ that pass the filter
    bool _classified = false;
    int _filter = 0;
    int _current = 0;
};

// Shows every model with its textures. A model's textures are the ones named
// after it (k_bop: k_bop_a, k_bop_b, k_bop_g), in name order; each face picks
// one with the last value of its last corner. See docs/formats/newworlds/geo.md.
//   T: textures on/off   G: alpha layers (as glow, ignored, as transparency)
//   Left/Right: previous/next   PageUp/PageDown: jump 10   Home/End: first/last
//   Mouse drag or W/A/S/D: rotate   wheel or +/-: zoom   R: reset the view
//   Space: spin   P: show one part at a time   U: texture-coordinate checks
//   C: colour by texture number instead of texturing   H: smooth or flat shading
//   M: the model's points (from its .mdl) on/off   N: select the next point
//   K: play the next animation that fits the model (.arf frames), then none
//   L: outlines (solid, solid + outlines, outlines only)
//   B: back faces (hidden, shown, only back faces)   F: filter (all, multi-part, failed)
class ModelViewer {
public:
    ModelViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _models.size(); }
    void activate();
    void handleEvent(const Event &ev);
    void update(uint64_t nowMs); // redraws when something changed

private:
    void classify();
    void applyFilter(int filter);
    void show(int index);
    void resetView();
    void render();
    void updateTitle();
    void drawLine(float x0, float y0, float x1, float y1, const uint8_t *colour = nullptr);
    void loadTextures(const std::string &modelName);
    void loadModelDescription(const std::string &modelName);

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    Rasterizer _raster;
    std::vector<EntryRef> _models;
    std::vector<uint32_t> _partCounts; // per model; 0 when it doesn't decode
    std::vector<size_t> _visible;
    std::vector<TextureFile> _textureFiles; // every full-size texture
    std::vector<Texture> _modelTextures;    // the current model's, in face order
    std::vector<std::string> _modelTextureNames;
    bool _classified = false;
    int _filter = 0;
    int _current = 0;

    GeoModel _model;
    std::string _status; // decode error, if any
    ModelDescriptions _modelDescriptions;
    MdlModel _mdl;
    bool _hasMdl = false;
    bool _markers = true;
    bool _turret = false;
    int _selectedPoint = -1; // -1: none
    std::vector<Animation> _animations;
    // -1: the stored pose; animations_.size(): the turret sweep
    int _animation = -1;
    int _animFrame = 0;
    uint64_t _animMs = 0;
    static constexpr uint64_t kFrameMs = 100;
    float _centre[3] = {0, 0, 0};
    float _size = 1; // distance from the centre to the farthest vertex

    float _yaw = 0;
    float _pitch = 0;
    float _zoom = 1;
    int _soloPart = -1; // -1: all parts
    bool _spin = false;
    bool _uvCheck = false;
    bool _colourByTail = false;
    bool _textured = true;
    bool _smooth = true;
    // faces_: 0 front only, 1 both sides, 2 back only
    int _outlines = 0;
    int _faces = 0;
    int _alphaMode = 0; // see kAlphaNames
    bool _dragging = false;
    int _dragX = 0;
    int _dragY = 0;
    bool _dirty = true;
    uint64_t _lastMs = 0;
};

// Shows the planet maps (.gmf), built from their ground tiles: a map is a
// grid of blocks, a block 2 x 2 tiles, and a tile one of the planet's ground
// models. See docs/formats/newworlds/gmf.md.
//   Left/Right: previous/next map   Mouse drag: rotate   wheel or +/-: zoom
//   W/A/S/D: move   Q/E: turn   R: reset the view   L: outlines
//   O: placed objects (trees, rocks) on/off   H: smooth or flat shading
//   T: textures on/off   G: colouring (the models' own textures; the map's
//   terrain codes in its colour table; textures tinted by resource deposit)
class MapViewer {
public:
    MapViewer(System &sys, Surface &screen, const Archives &archives);
    // level.dat's missions, to name each map's mission in the title.
    void setLevels(std::vector<Level> levels) { _levels = std::move(levels); }
    // The planet the shown map is on (planet_data.h): its light, fog colour
    // and sky. show() finds it from the levels; the missions page, which
    // knows its mission, sets it after showMap.
    // The blocks whose solid decor play has knocked down (World::knockedDown):
    // their slots 16-31 shown 16 lower.
    // The play views' distance fog and far plane (off elsewhere: the map
    // browser and the missions page look from much further out).
    // The game tick, for the fixed environment maps' turn (STNW.exe turns
    // their reflection about z by 4/65536 of a turn a tick, clockwise from
    // none; exe-tables.md#environment-maps) and the sun's (anticlockwise,
    // 0x52d4e3; due south at the game's counter 0, exe-tables.md#lighting).
    // The game's counter is never reset (0x844e32, in .bss: 0 as the program
    // starts, +4 a tick through every briefing and mission since), so
    // the tick passed is the run's (MissionViewer::sunTick) and the sun
    // due south at its 0 (a recording of a fresh launch, 2026-11-21 "Hub's
    // Lighting": due south as play starts, turning 0.44 degrees a second).
    // (The earlier recordings' suns, fitted before as due east and north,
    // were later in their runs.)
    void setEnvironmentTick(int tick, float sunStart = -1.5707963f) {
        const float turn = float(tick % 16384) * 4 * 6.2831853f / 65536;
        _envTurn = -turn;
        _sunTurn = turn + sunStart;
        _shimmerPhase = uint32_t(tick) * 3200u & 0xffffu; // (0x52d3e5: the cloaks' ripple, all units alike)
    }
    void setDistanceFog(bool on) {
        if (on != _distanceFog)
            _distanceFog = on, _dirty = true;
    }
    void setKnockedDown(const std::vector<std::pair<int, int>> &blocks) {
        if (blocks != _knockedDown) {
            _knockedDown = blocks;
            placeScenery();
            _dirty = _sceneChanged = true;
        }
    }
    const PlanetInfo *planet() const { return _planet; }
    // A texture set's level 0 (its first texture), with its smaller levels;
    // false if it isn't found.
    bool textureSetLevel(uint32_t set, Texture &tex, std::string *name = nullptr);
    void setPlanet(const PlanetInfo *planet);
    size_t count() const { return _maps.size(); }
    void activate();
    void handleEvent(const Event &ev);
    void update(uint64_t nowMs); // redraws when something changed

    // For the missions page, which shows its maps through this viewer:
    // shows the map with that name ("map/f1.gmf", in any archive, ignoring
    // case); false if there's none.
    bool showMap(std::string_view name);
    // The archive the shown map is in ("icewrld.cat").
    std::string mapArchive() const;
    // Called after each redraw, to draw over the map.
    void setOverlay(std::function<void()> overlay) { _overlay = std::move(overlay); }
    // Given the title this viewer would set, returns the one to set instead.
    void setTitleFilter(std::function<std::string(const std::string &)> filter) { _titleFilter = std::move(filter); }
    void redraw() { _dirty = true; }
    // Only what the overlay draws changed: the last scene again under it,
    // not drawn anew (the scene's own changes mark it themselves).
    void redrawOverlay() { _overlayDirty = true; }
    // While held, the scene is drawn only when the camera moves, and at
    // most every kHeldMs when what's on it changed: else the last one
    // stays under the overlay (the full-screen Tricorder dims it); let
    // go, it's drawn as it now is.
    void holdScene(bool hold) {
        if (hold != _sceneHeld)
            _sceneHeld = hold, _dirty = true;
    }
    // The window's title, set only when it changes; forgetTitle() after
    // something else (another page) has set it.
    void setTitle(const std::string &title);
    void forgetTitle() { _shownTitle.clear(); }
    // How the ground is coloured (0 textures, 1 terrain codes, 2 deposits).
    int colouring() const { return _colouring; }
    // Points the camera at a map position as the game gives them (eighths
    // of a block, row first; see docs/formats/newworlds/gmf.md), close and
    // low for a ground view or high above for an overview; a < 0 for the
    // whole map. turn() turns it about its target.
    void lookAt(int a, int b, bool ground);
    void turn(float radians) {
        _yaw += radians;
        _dirty = true;
    }
    // The camera at an eye looking at a target (world units), the target at
    // the screen's middle; rolled by `roll` radians about its view (its up
    // turned from the level one towards its right).
    void lookFrom(float tx, float ty, float tz, float ex, float ey, float ez, float roll = 0) {
        const float dx = ex - tx;
        const float dy = ey - ty;
        const float dz = ez - tz;
        const float h = std::hypot(dx, dy);
        _targetX = tx, _targetY = ty, _targetZ = tz;
        _yaw = std::atan2(dx, -dy);
        _pitch = std::atan2(dz, std::max(1.0f, h));
        _distance = std::max(1.0f, std::hypot(h, dz));
        _roll = roll;
        _dirty = true;
    }
    float heightAt(float x, float y) { return groundHeight(x, y); }
    // A model's bounds radius (0 if it isn't found).
    float modelRadius(const std::string &name);
    // How far a model reaches below its origin (0 if it doesn't or isn't found).
    float modelDepth(const std::string &name);
    // How far a model reaches above its origin (0 if it doesn't or isn't found).
    float modelTop(const std::string &name);
    const std::string &shadowName(const std::string &model);
    void resetCamera() { resetView(); }
    // The Tricorder's relief as the game draws it (exe.md#the-tricorder):
    // the map's five terrain-code layers as stacked sheets, each drawn
    // where the ground reaches it, seen by the Tricorder's own small
    // camera centred on the main camera's target. Each point's colour:
    // its block's class (0 surveyed ground, 1 unsurveyed, 2-7 ores 1-6)
    // gives a hue, saturation and brightness shift, for the player's
    // race, of the map's own colour for the terrain code there; each block
    // drawn from its class's tile: a hatch (a ring; solid for unsurveyed
    // blocks and the border), cut at its edges by which of the blocks
    // round each corner share its class (a block out of view counts as
    // sharing it).
    // Where it's drawn and its camera (tricorderRelief()).
    struct Relief {
        // on the screen
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        // the point it looks at (world units)
        float cx = 0;
        float cy = 0;
        // radians: the heading (0 north up), the tilt above the ground
        float yaw = 0;
        float pitch = 0;
        float distance = 1; // the camera's distance from that point
        float step = 0;     // the layers' spacing, in world units
        float half = 0;     // the sheet's half-width: a square round (sx, sy) (0: the whole map)
        // the sheet's middle (world units)
        float sx = 0;
        float sy = 0;
        float focal = 0; // the projection's focal length, in screen heights (0: the game's, 0.8 of the width)
        int grid = 0;    // the background's grid lines, this many pixels apart (0: plain black)
        const Texture *backdrop = nullptr; // else, tiled a texel a pixel behind it (a race's wallpaper)
        int texels = 8;                    // the sheets' bitmap's pixels a tile (8, 4, 2 at X4, X2, X1)
    };
    // The view (0 Starship, 1 Relief, 2 Relief orbit, 3 Relief fixed) at
    // a zoom (tiles across a sheet); orbit the Relief orbit view's angle
    // (radians, the game's: a quarter turn at first).
    // large: the full-screen Tricorder's (the game's larger scanner model).
    Relief tricorderRelief(int x, int y, int w, int h, int tiles, int view, float orbit, bool large = false) const;
    // What the next drawTricorderRelief stamps into its sheets' texels, as
    // STNW.exe writes objects and its cross into the sheet bitmaps
    // (0x5321e0, 0x532600): a building a 5 x 5 ring of its colour round a
    // black core in every sheet (so a see-through box), an armed unit a
    // 3 x 3 core of its colour ringed black in the top sheet, the cross a
    // 9 x 9 white plus outlined black in the top sheet. Used once.
    struct TricorderStamp {
        enum Kind { kBuilding, kUnit, kCross } kind = kBuilding;
        // world units
        float x = 0;
        float y = 0;
        Color colour;
        Color second;            // the pattern's other part (black; white on the blink)
        bool everySheet = false; // on every sheet (the buildings' classes), else the top one alone
    };
    void setTricorderStamps(std::vector<TricorderStamp> stamps) { tricorderStamps = std::move(stamps); }
    std::vector<TricorderStamp> tricorderStamps;
    void drawTricorderRelief(Surface &s, const Relief &relief, char race,
                             const std::function<int(int bx, int by)> &cellClass,
                             const std::function<bool(int bx, int by)> &inView);
    // A world point's pixel on the relief (standing on the ground there;
    // false if it's outside it), and the ground under a pixel (false if
    // there's no map there).
    bool reliefPoint(const Relief &relief, float wx, float wy, int &px, int &py) const;
    bool reliefToWorld(const Relief &relief, int px, int py, float &wx, float &wy) const;
    // The last scene drawn (the screen's pixels under the overlay; empty
    // before the first).
    const std::vector<uint8_t> &lastScene() const { return _scene; }
    // The class and view sources the Tricorder's colours use (the relief
    // view too, once set), and its scheme (0 the ring hatch, 1 the dot, 2
    // grid lines: a briefing step's).
    void setTricorder(char race, std::function<int(int bx, int by)> cellClass,
                      std::function<bool(int bx, int by)> inView) {
        _tricorderRace = race, _tricorderClass = std::move(cellClass), _tricorderInView = std::move(inView);
    }
    void setTricorderScheme(int scheme) {
        if (_tricorderScheme != scheme)
            _tricorderScheme = scheme, _dirty = true;
    }
    // A point's Tricorder colour, at (fx, fy) in tiles; false where there's
    // no ground (the background). layer: the terrain code of that layer
    // (0-4), else the highest there.
    bool tricorderColour(float fx, float fy, uint8_t *out, int layer = -1) const;
    // Moves the camera along the ground, by world units right and forward.
    void pan(float right, float forward);
    void cameraTarget(float &x, float &y) const { x = _targetX, y = _targetY; }
    float yaw() const { return _yaw; } // radians; the view's right along the ground is (cos, sin)
    void cameraPosition(int &a, int &b) const;
    float heading() const;
    void setColouring(int colouring) {
        _colouring = colouring;
        _dirty = true;
    }
    // The scene drawn now with another colouring (0 the ground as it is,
    // 1 the relief), from the camera as it is: its pixels, the screen's
    // size. The view is left as it was, to be drawn anew.
    std::vector<uint8_t> sceneWith(int colouring);
    // Buildings to stand on the shown map (the missions page's starting
    // colony): a model by name ("geo/fed/fch.geo", in any archive) at a map
    // position, turned anticlockwise by quarter turns. Cleared by showMap.
    struct Building {
        std::string model;
        int a = 0;
        int b = 0;
        int turn = 0;
        float progress = 1;  // under construction: 0 just begun, 1 built; below 0 not drawn (a site cancelled)
        std::string builder; // the construction bee working on it ("geo/fed/fconbee.geo"), or none
        int builders = 2;    // how many of them are at work (0-4)
        // Each construction section's share done (0-1; below 0: progress
        // for all four).
        std::array<float, 4> sections{-1, -1, -1, -1};
        // Its model's size: its type's scale (a turret's 1.2 to 1.5, an
        // artillery's 0.5 to 1.5; most buildings 1), as the game's model
        // component scales it (0x5d62a0).
        float scale = 1;
    };
    void setBuildings(const std::vector<Building> &buildings);
    // A building's construction moved on (by its index in setBuildings').
    // The recordings show an apron first, then the building rising out of
    // it (play-tutorials.md): here its model flat, then growing upwards.
    // builders: how many bees are at work on it now (-1: as they were).
    // sections: each construction section's share done (null: as progress).
    void setBuildingProgress(size_t i, float progress, int builders = -1,
                             const std::array<float, 4> *sections = nullptr);
    // A building's animated sheets' frame (a vertical dock's door, 0-7).
    void setBuildingFrame(size_t i, int frame) {
        if (i < _buildings.size() && _buildings[i].sheetFrame != frame) {
            _buildings[i].sheetFrame = frame;
            _dirty = _sceneChanged = true;
        }
    }
    // The buildings shown (not cancelled sites): their middles.
    std::vector<std::pair<float, float>> buildingSpots() const {
        std::vector<std::pair<float, float>> out;
        for (const auto &a : _buildingAreas)
            if (a[2] > 0)
                out.push_back({a[0], a[1]});
        return out;
    }
    // The hologram of a building being placed (play): its model, tinted
    // green where it can go and red where it can't; model empty for none.
    void setGhost(const std::string &model, int a, int b, bool valid);
    // The shown map's size in blocks, a block's resource deposit (0 for
    // none), and the ground's height at a map position (NaN off the map
    // or where no tile is).
    int blocksWide() const { return _map.width; }
    int blocksHigh() const { return _map.height; }
    int depositAt(int bx, int by) const;
    // The cell value's low 12 bits at a block (50-300; how much a deposit
    // holds, presumably; gmf.md).
    int depositAmount(int bx, int by) const;
    float groundAt(int a, int b);
    // A building model's size across x and y (0 if it isn't there).
    std::pair<float, float> modelSize(const std::string &name);

    // For play (the missions page): units to draw this frame, by model, at
    // world positions (x east, y north), standing on the ground; the
    // selected ones with the recordings' row of orange marks above them.
    struct UnitDraw {
        std::string model;
        // heading: radians anticlockwise from east
        float x = 0;
        float y = 0;
        float heading = 0;
        bool selected = false;
        // Its turret turned from straight ahead (anticlockwise) and its gun
        // raised, in radians, for a model with one.
        float turretYaw = 0;
        float gunPitch = 0;
        // A cloaking unit's shimmer (exe.md#cloaking): each corner of its
        // model is thrown up to this far (world units) each frame (a new
        // throw each game tick).
        float shimmer = 0;
        // How opaque it's drawn: a cloaked unit of the player's half, as a
        // recording of R8 shows the game's (its ground seen through it).
        float opacity = 1;
        int id = 0;         // its unit's, for its tilt eased over frames (0: none kept)
        int type = 0;       // its type (its bank's factor, MapViewer::updateTilts)
        float health = 1;   // hit points left, a share (its selection marks)
        char race = 'F';    // its side's race (its selection marks' emblem)
        int sheetFrame = 0; // its animated sheet's frame (a transport's door, Unit::door)
        float lift = 0;     // above the ground (a bee in flight)
        // Its nose up (radians) as given, for a model posed so rather than
        // by the ground (a construction bee leaving a site, its working
        // pose held up its climb: Economy::Bee::pitch); 0 none.
        float pitch = 0;
        bool airborne = false; // a non-ground mover (a flier): its nose along its way, MapViewer::updateTilts
        int layer = -1;        // the node layer it's on (Unit::layer): its ground's; -1 the top
        // Its model's size: its type's scale (CombatType::scale, STNW.exe's
        // model component, 0x5d62a0 → 0x516380): 1.5 a combat vehicle, 1
        // a bee.
        float scale = 1;
        bool operator==(const UnitDraw &) const = default;
    };
    // Redraws only if they changed.
    void setUnits(std::vector<UnitDraw> units) {
        if (units != _units)
            _units = std::move(units), _dirty = _sceneChanged = true;
    }
    // The ground's height at a world point (0 off the map); the map's size
    // in world units.
    float groundAtWorld(float x, float y) { return groundHeight(x, y); }
    float worldWidth() const { return float(_map.width) * kBlockUnits; }
    // The ground for units: each tile's movement class (its flags' bits
    // 16-17) and the ground's height (gmf.md); empty with no map shown.
    Terrain terrain();
    float worldHeight() const { return float(_map.height) * kBlockUnits; }
    // The world point under a screen pixel (false if the ray misses the
    // map), and a world point's pixel (false if behind the camera).
    bool screenToGround(int sx, int sy, float &x, float &y);
    bool worldToScreen(float x, float y, float z, int &sx, int &sy) const;
    // The same, to the pixel's centre in floats and the point's 1/depth (as
    // the depth buffer holds it); and the scene's 1/depth at a pixel.
    bool worldToScreen(float x, float y, float z, float &sx, float &sy, float &invZ) const;
    float sceneDepth(int x, int y) const { return _raster.depthAt(x, y); }

    // The game's camera (play-tutorials.md): the bird's-eye view, F2's sky
    // view, F1's first-person view; arrows move, numpad 4/6 turn, 8/2 zoom
    // towards the pointer, 7/1 raise and lower, 9/3 tilt. A key it doesn't
    // use returns false. mouseX/Y: where the pointer is, for the zoom.
    // The game's cameras (exe.md#cameras): F1 low over the ground, F2
    // isometric, F3 close-up isometric.
    enum class View { kBirdsEye, kClose, kFirstPerson };
    bool gameKey(uint32_t key, int mouseX, int mouseY);
    // A key let go (the held ones: arrows and numpad move, turn and zoom
    // while held, as the game polls them each tick, 0x55f690).
    void gameKeyUp(uint32_t key);
    // Where the pointer is (edge scrolling: on the screen's outermost row or
    // column it moves the camera as the arrows do, 0x517c90); off it, -1.
    void setPointer(int x, int y) { _pointerX = x, _pointerY = y; }
    // Ctrl + a button held: zoom in (left, 1), out (right, -1), or none (0).
    void setMouseZoom(int dir) { _mouseZoom = dir; }
    // In play: the F2 and F3 views hold the eye at their own height in the
    // world (28000, 15000), not over the ground they look at (0x5d53b0).
    void setPlayCamera(bool on) { _playCamera = on, _dirty = true; }
    void setView(View v);
    View view() const { return _view; }
    // The camera, for a savestate: its mode, where it looks from and Z's
    // mark (a lock or a followed object let go).
    void syncCamera(save::Serializer &s) {
        s(_view)(_markX)(_markY)(_marked)(_targetX)(_targetY)(_targetZ)(_yaw)(_pitch)(_distance)(_camZoom);
        if (s.loading())
            _locked = _following = false, _dirty = true;
    }
    // Ctrl+click: zoom in on the pointed spot, or out.
    void zoomAt(int sx, int sy, bool in);
    // Centres the view on a world point, keeping the view's height.
    void centreOn(float x, float y);
    // The game's jump to a point (0x54dba0; JUMP TO, and the hub as play
    // starts): in the Close view the eye goes 12000 back from the point
    // along the view's heading, at its height (eyeZ, or the eye's own if
    // NaN), so the middle of the screen falls 3000 beyond it on level
    // ground from 15000 up; in the others the view centres on it.
    void jumpTo(float x, float y, float eyeZ = std::numeric_limits<float>::quiet_NaN());
    // Double-click on a building: the camera closes in and orbits it (4/6
    // turn about it) until unlocked.
    void lockOn(float x, float y);
    void unlock() { _locked = false; }
    bool locked() const { return _locked; }
    // F1's camera following an object (exe.md#cameras): behind it, turning
    // with it, at 1000 (Up and Down: 800 to 2000); numpad 4/6 orbit it, 7/9
    // raise and 1/3 lower the camera. F1, F2, F3 or Q (or panning) end it.
    // follow() puts the camera on the object as it now is.
    void startFollowing();
    void stopFollowing() { _following = false; }
    bool following() const { return _following; }
    void follow(float x, float y, float heading, const std::string &model);
    static constexpr float kBlockUnits = 16384; // a block's size in model units
    size_t buildingsShown() const { return _buildings.size(); }

private:
    using Vec3 = GeoModel::Vec3;
    struct TileModel {
        std::string name;  // e.g. "geo/map/ice/ice_07.geo"
        std::string error; // when it doesn't decode
        GeoModel geo;
        std::vector<Vec3> faceNormals; // per face, unit length
        std::vector<Texture> textures; // in the order the faces number them
        std::vector<std::string> textureNames;
        std::vector<uint8_t>
            envSlots; // per texture slot: 1 where its model description adds an environment map under its texture, 2 where it is the map alone
        std::vector<Texture> ownEnv; // per texture slot: its own fixed map (kMdlFixedEnvironmentMap), else empty
        std::vector<int> slotLayers; // a ground tile's: per texture slot, its node layer (mdlSlotLayers; -1 none)
        std::vector<uint8_t>
            glowSlots; // per texture slot: 1 where its texture's alpha marks texels drawn unlit over it (MdlMaterial::glowSet)
        // its vertices' lowest and highest z
        float lowZ = 0;
        float highZ = 0;
        std::vector<std::vector<Texture>> sheetFrames; // per texture slot: an animated sheet's frames (empty: none)
        std::vector<uint8_t>
            flatLitSlots; // per texture slot: 1 lit evenly, ambient + half the diffuse (the decor's kind 0x15)
    };

    // A placed object, ready to draw.
    struct Placed {
        Vec3 position;
        float angle; // anticlockwise, in radians
        const TileModel *model;
        float progress = 1;
        std::string builder;
        int builders = 2;
        float scale = 1;        // decor: its size (decorScale)
        bool decor = false;     // decor (or its shadow): sprites beyond the near pass
        uint32_t billboard = 0; // decor: its far sprite's texture set (decorBillboard); 0 for its shadow
        bool onSlope = false;   // decor laid on the ground's slope (its normal), not turned by angle
        Vec3 normal{0, 0, 1};
        // A building's deconstructed model (its site), its sections' faces
        // in build order with their cycles, and each section's share done.
        const TileModel *site = nullptr;
        int sheetFrame = 0; // a building's animated sheet's frame (a vertical dock's door)
        std::array<std::vector<std::pair<uint32_t, int>>, 4> siteFaces{};
        std::array<float, 4> sections{-1, -1, -1, -1};
    };
    // A model's moving parts: its model description, animations and turret.
    struct Motion {
        MdlModel mdl;
        std::vector<Animation> animations;
        bool turret = false;
    };
    const Motion &motionOf(const std::string &model);

    void show(int index);
    void resetView();
    void render();
    void updateTitle();
    // An entry of the map's archive; ground tiles get textures by role, other
    // models those named after them.
    void loadModel(size_t entry, TileModel &m, bool ground);
    // The rest of loading a model, once read; buildings get their doors'
    // and aprons' textures too.
    void prepareModel(const std::vector<uint8_t> &data, TileModel &m, bool ground, bool building);
    bool groundMaterials(TileModel &m, const std::string &folder, const std::string &stem, size_t slots);
    bool bindTextureSets(const std::vector<MdlMaterial> &materials, size_t slots, TileModel &m);
    bool bindMaterials(const std::string &mdlName, size_t slots, TileModel &m);
    // A model by name, loaded once; buildings get their doors' and aprons'
    // textures.
    const TileModel &namedModel(const std::string &name, bool building = true);
    const TileModel &tileModel(uint32_t index);
    float groundHeight(float x, float y);
    // The highest ground there of the node layers in mask (STNW.exe's
    // masks: bit layer + 1, bit 0 for faces of none); the top where none is.
    float groundHeight(float x, float y, int mask);
    Vec3 groundNormal(float x, float y); // the upward normal there ((0, 0, 1) off the map)
    void placeScenery();
    bool _distanceFog = false;
    float _envTurn = 0;
    float _sunTurn = -1.5707963f;                  // (due south at the sun clock's 0, setEnvironmentTick)
    std::vector<std::pair<int, int>> _knockedDown; // blocks whose solid decor is down (World::knockDown)
    // The Tricorder's blocks for a frame (prepareTricorder): each block's
    // class and whether it's in view, from the sources, and the palette's
    // colours shifted for each class's band, for the race.
    void prepareTricorder();
    std::vector<int8_t> _tricorderClasses;
    std::vector<uint8_t> _tricorderViews;
    std::vector<std::array<uint8_t, 3>> _tricorderShifted; // band * palette size + code
    char _tricorderShiftedRace = 0;
    // The relief's layer code at a point (in tiles), 0 for none or off
    // the map; how many layers the ground has there.
    unsigned layerCode(float fx, float fy, int layer) const;
    int groundLayers(float fx, float fy) const;
    Surface _reliefSurface; // the relief drawn, before it's put on the screen
    Rasterizer _reliefRaster;
    int tileAt(int tx, int ty) const; // tile record at a tile position, or -1
    static unsigned terrainCode(const GmfMap::Tile &tile, int cx, int cy);

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    Rasterizer _raster;
    std::vector<EntryRef> _maps;
    std::vector<Level> _levels;
    std::vector<TextureFile> _textureFiles;
    bool _shown = false;
    int _current = 0;

    GmfMap _map;
    std::string _status;                // decode error, if any
    std::vector<size_t> _archiveModels; // entry indices of the map archive's .geo files, by model number
    std::map<uint32_t, TileModel> _tileModels;
    // The map's planet (planet_data.h), by its mission; null if unknown:
    // its light colours the ground and objects, its fog the sky.
    const PlanetInfo *_planet = nullptr;
    // The planet's sky (planet_data.h's sky 1-12): glblgame's dome and band
    // (sky 1 skymain and skyband, the others skym01 and skyb01), textured
    // by misc.cat's mdl/sky/skymNN and skybNN; drawn round the eye, unlit,
    // behind everything. Empty models when there's none.
    TileModel _skyMain;
    TileModel _skyBand;
    void loadEnvironmentMap();
    void loadSky();
    std::map<int, TileModel> _sceneryModels; // decor models, in the order first used
    std::map<std::string, int> _decorByName; // their keys by model name (-1: not in the archive)
    std::map<uint32_t, Texture> _billboards; // decor's far sprites, by texture set (empty: not found)
    const Texture *billboard(uint32_t set);
    std::vector<Placed> _placed;
    std::map<std::string, TileModel> _buildingModels; // by name, across maps
    std::vector<Placed> _buildings;
    std::vector<bool> _hidden; // placed_ objects under a building
    std::vector<UnitDraw> _units;
    ModelDescriptions _modelDescriptions;
    std::map<std::string, Motion> _motions;
    uint64_t _animClockMs = 0;
    std::optional<Placed> _ghost;
    bool _ghostValid = false;
    View _view = View::kBirdsEye;
    // Z's camera place
    float _markX = 0;
    float _markY = 0;
    bool _marked = false;
    bool _locked = false;
    bool _following = false;
    float _followDistance = 1000;
    float _followOrbit = 0;
    float _followRise = 0;
    std::vector<std::array<float, 4>> _buildingAreas; // middle x, y and half sizes, in model units
    void updateHidden();
    Texture _envMap[2]; // the planet's environment maps (glblgame lbp/txr/<terrain>_env.eb0, .eb1): up, down

    float _targetX = 0;
    float _targetY = 0;
    float _targetZ = 0;
    float _yaw = 0;
    float _pitch = 0;
    float _distance = 1;
    float _roll = 0; // (only a lagged briefing camera rolls: lookFrom)
    // The play camera as STNW.exe's (its tick 0x5d2270, mode 5): the zoom
    // a focal length's factor (0.75 to 8; the eye doesn't move), the held
    // keys and the rates they build up a tick (20 a second), the pointer.
    float _camZoom = 1;
    uint32_t _heldKeys = 0;
    float _moveRate = 0;
    float _strafeRate = 0;
    float _turnRate = 0;
    float _tiltRate = 0;
    float _riseRate = 0;
    float _zoomRate = 0;
    uint64_t _camTickMs = 0;
    int _pointerX = -1;
    int _pointerY = -1;
    int _mouseZoom = 0;
    // the zoom's aim and the look's spin towards it
    Vec _aimDir{0, 1, 0};
    Vec _aimOmega{0, 0, 0};
    Vec pointerRay() const;
    void turnTowards(Vec want);
    bool _playCamera = false;
    float _aboutFace = 0; // numpad 5's about-face still to turn (radians)
    bool _aimSet = false; // zooming in towards the point under the pointer
    void tickCamera();
    // The eye kept 800 over the ground under it and 800 ahead of it
    // (0x5d56f0), and R + 500 from each object (0x5d5580): the camera
    // moved bodily (its target with it) as far as it has to.
    void constrainCamera();
    std::map<std::string, std::string> _shadowNames;
    const Texture *selectionMark(char race, bool second);
    const Texture *namedTexture(const std::string &name);
    int _ghostPass = 0;  // drawing the placing ghost: 1 its depths alone, 2 its tint where they are
    int _sheetFrame = 0; // the frame of the model being drawn's animated sheets
    std::map<std::string, Texture> _selectionMarks;
    // The Tricorder relief's sheets' texels as last made, and what they
    // were made for.
    std::vector<std::vector<float>> _reliefSheets;
    std::array<int, 5> _reliefSheetKey{};
    std::vector<int8_t> _reliefSheetClasses;
    std::vector<uint8_t> _reliefSheetViews;
    int _reliefSheetScheme = -1;
    OrbitCamera mainCamera(int w, int h) const;
    // A ground vehicle's pitch to the ground's slope along its heading
    // (within 45 degrees; 0 for a flier or a bee).
    float unitPitch(const UnitDraw &u, const TileModel &m);
    // Each drawn unit's tilt as STNW.exe eases it (0x5f9de0): the pitch
    // towards its target a tick at a time, a rate built up to at most
    // sqrt(256 x the difference), by 128 a tick, 64 taken off it, snapping
    // within 64 (of 65536 a turn); a flier's roll leaning its up into its
    // turn (0x5faaf0: the sideways acceleration against a gravity of 30).
    struct Tilt {
        float pitch = 0;
        float rate = 0;
        float roll = 0;
        float rollRate = 0;
        float x = 0;
        float y = 0;
        float heading = 0;
        // its height, and its way a tick, at the last sample
        float z = 0;
        float vx = 0;
        float vy = 0;
        float vz = 0;
        uint64_t ms = 0;
        bool seen = false;
    };
    std::map<int, Tilt> _tilts;
    void updateTilts();
    static float bankFactor(int type);
    const Tilt *tiltOf(const UnitDraw &u) const {
        const auto it = u.id ? _tilts.find(u.id) : _tilts.end();
        return it == _tilts.end() ? nullptr : &it->second;
    }
    bool _textured = true;
    bool _outlines = false;
    bool _scenery = true;
    bool _smooth = true;
    int _colouring = 0; // see kColouringNames
    bool _dragging = false;
    int _dragX = 0;
    int _dragY = 0;
    bool _dirty = true;
    bool _overlayDirty = false;
    bool _sceneHeld = false;
    std::vector<uint8_t> _scene; // the last scene drawn (the screen's pixels before the overlay)
    // The camera it was drawn from (mode, target, yaw, pitch, distance)
    // and when; whether the units or buildings changed since.
    std::array<float, 8> _sceneCamera{};
    uint64_t _sceneMs = 0;
    bool _sceneChanged = false;
    std::string _shownTitle;
    unsigned _drawnTiles = 0;
    unsigned _drawnFaces = 0;
    unsigned _drawnObjects = 0;
    char _tricorderRace = 'F';
    int _tricorderScheme = 0;
    int _tricorderTexels = 8; // the Tricorder's bitmap's pixels a tile, while one's drawn
    std::function<int(int, int)> _tricorderClass;
    std::function<bool(int, int)> _tricorderInView;
    // the ground tile being drawn (for the relief's colours)
    float _reliefTileX = 0;
    float _reliefTileY = 0;
    uint32_t _shimmerPhase = 0; // the cloaks' ripple: 3200/65536 of a wave a game tick
    std::function<void()> _overlay;
    std::function<std::string(const std::string &)> _titleFilter;
};

// Plays the sounds (.wav) and shows their waveforms.
//   Left/Right: previous/next   PageUp/PageDown: jump 10   Home/End: first/last
//   Space or Enter: play/stop   A: play each sound on selecting it
class SoundViewer {
public:
    // gameDir: the game folder, whose loose .mp3 and .wav files (Media/) are
    // listed after the archives' sounds; empty for none. mixer: the engine's,
    // playing into the System's output; nullptr when there's no output.
    SoundViewer(System &sys, Surface &screen, const Archives &archives, audio::Mixer *mixer,
                const std::filesystem::path &gameDir = {});
    size_t count() const { return _sounds.size(); }
    void activate();
    void deactivate(); // stops playing when switching to another viewer
    void handleKey(uint32_t key);
    void update(uint64_t nowMs);

private:
    void show(int index);
    void play();
    void stop();
    bool playing() const;
    void draw();
    void updateTitle();
    const std::string &nameOf(size_t sound) const;
    std::string archiveOf(size_t sound) const; // its archive's file name

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    // A sound in an archive, or a loose file in the game folder.
    struct Item {
        EntryRef ref{0, 0};
        std::filesystem::path file; // empty for an archive's
        std::string name;           // the archive's name for it, or the path in the game folder
    };
    Error read(size_t sound, std::vector<uint8_t> &data) const;
    std::vector<Item> _sounds;
    // The archives store some sounds many times over (kliactor has kneg1.wav
    // 24 times, in 4 slots of each vehicle's set), sometimes under other
    // names: each sound's first copy, and the sounds listed (all, or only
    // the first of each set of copies).
    std::vector<size_t> _firstCopy;
    std::vector<size_t> _shownSounds;
    bool _showCopies = false;
    bool _shown = false;
    bool _autoPlay = false;
    bool _wasPlaying = false;
    int _current = 0;
    std::string _status;
    std::shared_ptr<const audio::Sound> _sound; // the one shown
    audio::Mixer *_mixer;                       // one sound at a time here
    audio::SoundHandle _playing = audio::kNoSound;
};

// Shows the string tables (.stb), word-wrapped, with their ids.
class StringViewer {
public:
    StringViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _tables.size(); }
    void activate();
    void handleKey(uint32_t key);

private:
    struct Span {
        std::string text;
        Color color;
    };
    struct Line {
        std::string id; // on a string's first line
        std::vector<Span> spans;
    };

    void show(int index);
    void layout(); // wraps the table into lines_ for the screen's width
    void draw();
    void updateTitle();
    int rows() const; // lines that fit on the screen
    // Text in the current font: Reluva's own, or one of the game's.
    int measure(std::string_view text) const;
    int lineHeight() const;
    int drawSpan(int x, int y, std::string_view text, Color color);

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    std::vector<EntryRef> _tables;
    std::vector<GameFont> _fonts;
    int _font = -1; // index in fonts_, -1 for the built-in font
    bool _shown = false;
    int _current = 0;
    int _top = 0;
    int _scale = 1;
    StringTable _table;
    std::string _status;
    std::vector<Line> _lines;
};

// Shows the game's fonts: each one's characters and some sample text.
class FontViewer {
public:
    FontViewer(System &sys, Surface &screen, const Archives &archives);
    size_t count() const { return _fonts.size(); }
    void activate();
    void handleKey(uint32_t key);

private:
    void draw();
    void updateTitle();

    System &_sys;
    Surface &_screen;
    std::vector<GameFont> _fonts;
    int _current = 0;
    int _scale = 2;
    bool _boxes = false; // outline each glyph's box
};

// Shows the missions level.dat lists: each one's map (through a MapViewer,
// so its keys move the view), its briefing pages from the side's string
// table, its voice clips (Media/FedVO, KlingVO, RomVO) and its planet's
// music. The maps hold no units, buildings or colonies (see
// docs/formats/newworlds/gmf.md); where the missions put them isn't known.
//   Left/Right: previous/next mission   Up/Down: briefing page
//   B: briefing on/off   J: side (joint missions)
//   Space: play/stop the voice clip   N/P: next/previous clip (and play it)
//   M: the planet's music on/off   and the map viewer's keys
//   Enter: play the briefing (its pages, views and clips in turn, as
//   recordings of play showed them), or skip to its next step
//   Backspace: stop the briefing
//   X: play the mission's script a step at a time, in the order the
//   recording showed its events (the messages and objectives as they
//   change); Z: stop it
//   I: the game's interface over the map (its panels in the side's style,
//   with the script's messages and objectives; not playable)
//   C: the colony on/off (its hub where the recordings put it, and the
//   buildings the script builds; see colony.h)   V: look at the colony
//   F3: play on the map (the game's camera and controls, the colony's
//   starting units to select and move; world.h): Escape asks whether to
//   leave (in play F1, F2 and F3 are the game's cameras, F3 its close-up)
//   G: the mission as the game runs it (loading, briefing, play, report)
// Its parts: mission_viewer.cpp the page, play's start and its savestates;
// mission_play.cpp play's world drawn (units, combat, buildings going up);
// mission_input.cpp play's controls; mission_hud.cpp play's panels;
// mission_briefing.cpp the briefing; mission_flow.cpp the run (G);
// mission_audio.cpp the voices, sounds and music.
class MissionViewer {
public:
    MissionViewer(System &sys, Surface &screen, const Archives &archives, std::vector<Level> levels,
                  audio::Mixer *mixer, const std::filesystem::path &gameDir);
    // The game folder's game.ini, which keeps the campaign's progress
    // (campaign.h): read now, and updated after each win. Without it,
    // nothing is saved and every level counts as reached.
    void setProgressFile(const std::filesystem::path &gameIni);
    // While a mission is played the screen is this size (game.ini's
    // GAMEXRES and GAMEYRES, campaign.h parseResolution); the page and the
    // briefings keep the size the screen had when the viewer was made.
    // 0: the page's size throughout.
    void setPlayResolution(int width, int height) { _playW = width, _playH = height; }
    size_t count() const { return _missions.size(); }
    void activate();
    void deactivate(); // stops the sound when switching to another viewer
    void handleEvent(const Event &ev);
    void update(uint64_t nowMs);
    // Playing: Tab and Escape are the game's, not the data viewer's.
    bool playing() const { return _playing; }
    // A run (G) under way, at any stage: the keys are the run's too.
    bool inRun() const { return _flow != Flow::kNone; }
    // The game's cursor for the pointer where it is: what a click there
    // would do (exe-tables.md#mouse-cursors).
    CursorKind cursorKind() const;
    // A run of the level as the side ('F', 'K', 'R'), from the front end's
    // Play: its briefing, play and report, the next levels chained, until
    // inRun() turns false. False, doing nothing, for a level not listed.
    bool startRun(std::string_view shortName, char side, bool cadet);
    // The music's volume, the front end's slider (0-127; 80 at start).
    void setMusicVolume(int level);
    // The side the page shows ('F', 'K', 'R'; 0 with no missions).
    char side() const;
    // Savestates (docs/savestates.md): a mission being played can be
    // saved (`why` says why not); loading one starts its mission and puts
    // the play and the page back as they were.
    bool canSave(std::string &why) const;
    std::string stateDescription() const;
    Error syncState(save::Serializer &s);
    // The mission being played from its start again (a load that failed
    // after it began putting the play back); false, doing nothing, if none
    // is.
    bool restartPlay();
    // A race's campaign just won (its last mission's report closed): the
    // side, once ('F', 'K', 'R'; 0 none), for its movie.
    char takeCampaignWon() {
        const char s = _campaignWon;
        _campaignWon = 0;
        return s;
    }
    // For the page's regression test (tests/test_newworlds_page.cpp): the
    // missions in the page's order, the one shown, play's pause and quit
    // box, and its random picks (the units' voices) seeded.
    const Level &mission(size_t i) const { return _missions[i]; }
    int shown() const { return _current; }
    bool paused() const { return _play.paused; }
    bool quitAsked() const { return _play.quitAsked; }
    void seed(uint32_t s) { _rng.seed(s); }
    // For the briefing shots (reluva-tool briefing-shots): whether a run's
    // briefing is showing, the step it's on, and its steps.
    bool inBriefing() const { return _flow == Flow::kBriefing; }
    bool runOver() const { return _flow == Flow::kNone || _flow == Flow::kPlaying || _flow == Flow::kStarting; }
    int briefingStep() const { return _step; }
    const std::vector<BriefingStep> &briefingSteps() const { return _script; }

private:
    // The screen at the play size while playing, else the page's.
    void fitScreen();
    int _playW = 0;
    int _playH = 0;
    int _pageW = 0;
    int _pageH = 0;
    char _campaignWon = 0;
    struct Page {
        std::string heading; // without the ~s; empty for the title page
        std::string text;
        uint32_t id = 0; // the string's (the first one's, for plain strings run together)
    };
    // A rectangle on the screen, drawn and clicked.
    struct Rect {
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    };

    // --- The page (mission_viewer.cpp) ---------------------------------------
    void show(int index);
    void loadSide(); // the briefing and clips for the mission's current side
    void drawBriefing();
    void drawNoMap();
    std::string title(const std::string &mapTitle) const;
    void updateTitle();
    void redraw();
    void stepScript();  // the next scripted event (X)
    void startColony(); // the hub alone, for the mission's side
    // Play: the game's controls over the map.
    void startPlay();
    void stopPlay();
    void resetPlayUi(); // play's panels closed and its picks dropped (both of the above)
    bool hubPosition(float &x, float &y) const;
    void deliver(const ScriptEvent &fired, const std::vector<MissionRun::Output> &out);
    void showColony(); // hands the colony's buildings to the map
    void stopScript();
    bool mapInView() const; // the map is drawn (not a briefing backdrop)
    // Text in the briefing's font: the game's fe8pt if there, else Reluva's.
    int measure(std::string_view text) const;
    int lineHeight() const;
    void drawText(int x, int y, std::string_view text, Color color);

    // --- Play's world drawn (mission_play.cpp) -------------------------------
    void showUnits();
    // Building in play (B): the menu's types for the side, the hologram
    // under the pointer, placing it, and its construction drawn.
    std::vector<const BuildingType *> buildMenu() const;
    std::vector<const BuildingType *> upgradesOffered() const; // for the buildings' upgrade pages
    std::vector<const VehicleType *> vehicleMenu() const;      // the yards' offer, in the game's order
    void choose(const BuildingType &t);
    void updateGhost();
    void placeBuilding();
    void showProgress();
    // A building's door shown at a frame: its door sound as it starts to
    // open or to shut (the door component's, 0x5d89b0 / 0x5d8a10).
    void doorSound(int unit, int frame);
    void combatStep(); // what combat did, to draw
    void drawCombat();
    bool visible(const Unit &u) const;
    void ensureBriefingSurvey();
    bool briefingSurveyed(int bx, int by) const;
    // The Tricorder's stamps for a world's objects (STNW.exe 0x5321e0): its
    // buildings and armed units that `shown` passes, and the cross.
    std::vector<MapViewer::TricorderStamp> tricorderStamps(const World &world,
                                                           const std::function<bool(const Unit &)> &shown, float crossX,
                                                           float crossY) const;
    // A building drawn from the world rather than the colony's list: the
    // other sides' (as the fog shows them), and the player's own that the
    // colony doesn't hold (R8's abandoned base, K7's escape pods).
    bool drawnFromWorld(const Unit &u) const;
    // What moves is drawn between ticks (mission_sim.h's tickShare): a
    // unit as far from where the last tick found it to where it is (its
    // place, heading and turret); a bee from where it was as the last
    // tick began (by id: x, y, heading, lift), noted as each tick begins
    // (MissionSim::advance's beforeTick).
    struct Pose {
        float x;
        float y;
        float heading;
        float turretYaw;
    };
    Pose drawnAt(const Unit &u) const;
    void noteBees();

    // --- Play's controls (mission_input.cpp) ---------------------------------
    bool playEvent(const Event &ev); // true if play used it
    bool pressButton(int x, int y, bool right = false, int clicks = 1);
    int panelAt(int x, int y) const; // the topmost panel there (its index in panels), or -1
    // The selection replaced by these units: no building picked, nothing
    // asked about one, the hub's details put away (as a click selects).
    void selectUnits(const std::vector<int> &ids);
    void selectAllOfKind(char k);
    void orderOn(int target);
    void openPlaybook(int target, float gx, float gy);
    void playbookOrder(char order);
    void rallySelected();
    void jumpTo(int slot);
    // Keeps play_.lastPushed up with the selection (see there).
    void noteSelection();
    // Battle group n selected and the camera to its first member (Shift+N,
    // a JUMP TO group slot; 0x55a190).
    void recallGroup(int n);
    void cycleCamera(bool buildings);
    void doubleClicked(int unit);
    void followInF1(int unit);
    void cameraTo(const Unit &u);

    // --- Play's panels (mission_hud.cpp) -------------------------------------
    void drawInterface();
    // The page arrows; each is a button only while there's a page that way
    // (0x5399e0, 0x539a10: else it shows idle and does nothing).
    void drawPageArrows(int panelX, int rowY, int page = 0, int pages = 1);
    // A panel's opacity button, clickable (its fading on or off).
    void addOpacityButton(const std::string &panel, int x, int y, int w, int opacityY);
    void drawPlay();
    void drawUnderHud();
    static constexpr int kBoxDrag = 5; // a drag this far (either way) is a box, not a click (0x55d7f1)
    void drawPlaybook();
    Rect playbookIcon(int i) const; // the playbook's i-th icon, in its column as last drawn
    std::string compassStrip() const;
    Rect fullTricorderRect(int &tiles) const;            // the full-screen Tricorder's map, and its zoom
    Color blipColour(const Unit &u, bool alerted) const; // a Tricorder blip's fill
    // A briefing's relief step: the full-screen Tricorder, as the game
    // shows it, round the step's target.
    void drawBriefingTricorder();
    // The ground the player's side has surveyed as its mission starts (its
    // starting objects' fog marks), for a briefing's Tricorder: by mission
    // and side, made the first time it's asked for.
    std::string _briefingSurveyOf;
    std::vector<uint8_t> _briefingSurvey; // per block, 1 surveyed
    int _briefingSurveyW = 0;
    // The Tricorder's relief a click is on: the full-screen one's, else
    // the small one's as last drawn (its w 0 if there's none); and a
    // relief at a place, its view's camera as it is now.
    MapViewer::Relief tricorderRelief() const;
    MapViewer::Relief tricorderRelief(const Rect &map, int tiles) const;
    void drawTricorderMap(const MapViewer::Relief &relief);
    std::string tricorderReadout(const MapViewer::Relief &relief) const;
    void drawSceneInset(const Rect &at);
    void drawSceneInset(const Rect &at, const std::vector<uint8_t> &scene);
    // A briefing step's scene dialog (BriefingStep::sceneSlot): the view
    // the step isn't showing, small, in its slot.
    void drawBriefingScene();
    std::vector<uint8_t> _briefingGround; // the playfield, for a relief step's scene dialog
    std::string tricorderReadoutAt(float wx, float wy,
                                   float reach) const; // the selection box, the full-screen Tricorder
    std::vector<int> allyRaces() const;
    // NEW WORLDS with one object picked: STNW.exe's pager (0x54f400). Each
    // page has its title; most have the object's header (portrait, health
    // bar, name, status, shield cover; EFFICIENCY too on a building's), then
    // sections, each an icon and a label block with its values 70 to the
    // right (0x5542e0).
    struct ObjectSection {
        std::string icon; // the theme's picture (pwricon ...), or
        int portrait = 0; // an object type's portrait
        // lines split by '\n'
        std::string labels;
        std::string values;
        int h = 39;          // its text's height (the next one max(h, 32) + 1 below)
        float bar = -1;      // a progress bar under the page's foot section (0-1), or none
        std::string action;  // a click on it (a site's cancel, an upgrade ordered)
        std::string picture; // or a portrait by name (an upgrade's building's)
        ObjectSection(std::string icon, int portrait, std::string labels, std::string values, int h = 39,
                      float bar = -1, std::string action = {})
            : icon(std::move(icon)), portrait(portrait), labels(std::move(labels)), values(std::move(values)), h(h),
              bar(bar), action(std::move(action)) {}
    };
    struct ObjectPage {
        std::string title;
        bool header = true;
        bool efficiency = false;
        std::vector<ObjectSection> sections;
    };
    std::vector<ObjectPage> objectPages(const Unit &u) const;
    // The header's name, status and shield cover.
    std::array<std::string, 3> objectHeader(const Unit &u) const;
    std::vector<std::string> staffCards() const;
    std::vector<std::string> trainingLines() const;
    const ColonyStructure *structureOf(int unit) const; // the colony's building's, or none
    std::vector<int> pendingBuilds() const;
    int menuLines(int lh) const;
    void drawMenu(int x, int ty, int w, const std::vector<const VehicleType *> &vehicles,
                  const std::vector<const BuildingType *> &buildings, size_t jobs);
    const char *buildMenuTitle() const;
    const char *pendingOrderName() const;

    // --- The briefing (mission_briefing.cpp) ---------------------------------
    // The briefing player: steps run one after another, each as long as its
    // clip (a few seconds when it has none, or its clip is missing).
    void startBriefing();
    void stopBriefing();
    void startStep(int step);
    void flyScene(int index, uint64_t nowMs);
    void drawBackdrop(BriefingView view);
    // The game's own art for the briefing's scenes, when the archives have
    // it (glblgui.cat, glblgame.cat): each side's emblem screen, and the
    // Tabula Rasa galaxy model with its textures.
    void loadBriefingArt();
    bool loadScreen(const std::string &prefix, Texture &out) const;
    bool drawEmblem(char side);
    bool drawGalaxy();
    // The briefing's light (STNW.exe: its views draw through the mission
    // planet's camera, 0x4e4ef0 -> 0x52c730, with the play's sun turning,
    // 0x52d260): the sun's direction, and a face's light per channel, its
    // normal as the model has it (pointing inward). False without a planet.
    bool briefingSun(std::array<float, 3> &sun) const;
    std::array<float, 3> briefingLit(float nx, float ny, float nz, float fallback) const;
    void loadStarSystem(); // the one the mission's table names
    bool drawStarSystem();
    // A model turning on the grid, with its textures (loaded once).
    bool drawModel(const std::string &name, char race, bool solid = false);

    // --- The run, G (mission_flow.cpp) ---------------------------------------
    void startFlow();
    void endFlow();
    // After the report's CONTINUE: the next mission on a win, the same one
    // again on a loss (levels.h nextLevel), else back to the page.
    void continueFlow();
    // After a win: the next level's number into game.ini (campaign.h).
    void recordWin();
    void drawFlow();
    std::string levelLabel() const;

    // --- Voices, sounds and music (mission_audio.cpp) ------------------------
    void speak(const std::string &what);
    void unitSpeaks(int unit, int group);
    void orderSpoken(bool moving);
    audio::SoundHandle playAt(const std::string &archive, const std::string &stem, float x, float y, float gain);
    void ambientTick(); // the planet's ambient sounds, as each tick begins
    void playClip(int index);
    void stopClip();
    void startMusic(); // the shown map's planet theme, looped
    void stopMusic();
    bool clipPlaying() const;
    // Reads and decodes one of the game folder's sound files.
    std::shared_ptr<const audio::Sound> loadSound(const std::string &stem);

    audio::SoundHandle _objectSoundHandle = audio::kNoSound; // the last double-clicked building's
    int _meteorsHeard = 0;        // the last meteor whose sound has played (its spark's serial)
    std::set<int> _meteorsLanded; // those whose impact has been heard (their sparks' serials)
    // The meteor's sprites (glblgame.cat): its head, its trail's puffs (4 x 8
    // frames) and its impact (4 x 8 frames); loaded the first time one shows.
    std::array<Texture, 4> _meteorSprites; // head, trail, explosion, flare_a
    std::array<Texture, 8> _lensSprites;   // the flares' ghosts (lns_*)
    bool _lensLoaded = false;
    std::map<char, Texture> _impactSprites;     // each race's impact sheet (fimpact, kimpact, ...)
    std::map<char, GeoModel> _impactCaps;       // and its cap model (geo/fed/fimpact.geo, ...)
    Texture _shockRing;                         // conc_rng.lbp: the shock ring's 4 x 4 sheet
    std::map<std::string, Texture> _fxTextures; // the weapons' beams, bolts, flares and smoke, by name
    const Texture &fxTexture(const std::string &name);
    std::map<std::string, GeoModel> _fxModels; // the muzzles' meshes, by name
    const GeoModel &fxModel(const std::string &name);
    bool _meteorSpritesLoaded = false;
    std::array<audio::SoundHandle, 4> _ambientHandles{audio::kNoSound, audio::kNoSound, audio::kNoSound,
                                                      audio::kNoSound};
    // The ambient sounds' draws: apart from rng_ (whose draws the tests
    // follow), and seeded the same at each mission's start, so a run
    // plays out alike every time (the page test hashes the sound).
    std::minstd_rand _ambientRng{kAmbientSeed};
    static constexpr uint32_t kAmbientSeed = 0x5eed;
    std::map<std::string, std::shared_ptr<const audio::Sound>> _archiveSounds; // decoded, by archive/stem
    std::map<int, audio::SoundHandle> _driveHandles;                           // each unit's start-up sound
    // Escape's box's buttons, as last drawn
    Rect _quitYes;
    Rect _quitNo;
    int _quitHeld = 0; // the box's button pressed and held: 1 YES, 2 NO
    bool _unfocused = false;
    static constexpr size_t kMultiPage = 15; // MULTISELECTION entries a page
    static constexpr int kMultiCellW = 46;
    static constexpr int kMultiCellH = 48;
    std::minstd_rand _rng{std::random_device{}()};
    std::map<std::string, uint64_t> _spokenAt;         // each clip, when it last played
    audio::SoundHandle _stingHandle = audio::kNoSound; // the colony's danger music
    struct BriefingModel {
        TexturedModel model;
        bool ok = false;
    };
    std::map<std::string, BriefingModel> _models;
    // Each race's briefing wallpaper (lbp/gui/<race>/wallpapr.lbp), by
    // side: tiled behind the model views.
    std::map<char, Texture> _wallpapers;
    const Texture &wallpaper(char side);
    std::vector<TextureFile> _textureFiles;

    System &_sys;
    Surface &_screen;
    const Archives &_archives;
    std::vector<Level> _missions;
    CampaignProgress _progress;          // game.ini's (campaign.h); unread without a progress file
    std::filesystem::path _progressFile; // the game folder's game.ini, kept as the game keeps it
    audio::Mixer *_mixer;
    int _musicVolume = 160; // the music's: the front end's slider (0-127) x 2
    MapViewer _map;
    std::vector<GameFont> _fonts;
    const GameFont *_font = nullptr;
    // The game folder's loose MP3s, by upper-case stem (F1005 -> its path).
    std::map<std::string, std::filesystem::path> _mediaFiles;

    bool _shown = false;
    bool _hasMap = false;
    bool _dirty = true;
    bool _briefing = true;
    bool _music = false;
    bool _wasPlaying = false;
    int _current = 0;
    int _side = 0;
    int _page = 0;
    int _clip = 0;
    std::string _mapName;
    std::string _mapNote;
    std::string _mapTitle;
    std::string _tableName;
    std::string _status;
    std::string _soundStatus;
    std::vector<Page> _pages;
    std::vector<std::string> _clips; // stems, in order
    StringTable _table;
    std::vector<BriefingStep> _script;
    std::map<char, Texture> _emblems; // 640 x 480, by side
    std::map<char, Texture> _losses;  // the mission lost screens, by side
    // A mission played through as the game runs it (G): a loading box, the
    // briefing, a loading box, play; once won or lost, the debriefing box,
    // then the won or lost screen with the MISSION REPORT and CONTINUE.
    enum class Flow { kNone, kLoading, kBriefing, kStarting, kPlaying, kDebriefing, kReport };
    Flow _flow = Flow::kNone;
    // The loading boxes stay only while the loading lasts, as the game's
    // do (the recordings' 3-10 s were the player's clicks): here a frame.
    static constexpr uint64_t kLoadingMs = 1;
    static constexpr uint64_t kStartingMs = 1;
    // The debriefing (STNW.exe's default, which every mission uses): the
    // race's emblem for 5 script seconds, then the background and the
    // mission report until CONTINUE.
    static constexpr uint64_t kDebriefLogoMs = 4000;
    static constexpr uint64_t kFlowUnstarted = ~uint64_t(0);
    uint64_t _flowStartMs = 0;
    bool _flowWon = false;
    Rect _continue; // the CONTINUE button
    // The briefing's buttons in a mission's run: MISSION starts play, NEXT
    // skips to the next scene (none on the last, which stays up).
    Rect _missionButton;
    Rect _nextButton;
    Rect drawButton(const std::string &label, int right, int top);
    void drawBriefingButtons();
    void drawBriefingPage();
    bool onLastStep() const { return _step + 1 >= int(_script.size()); }
    bool flowScreen() const {
        return _flow == Flow::kLoading || _flow == Flow::kStarting || _flow == Flow::kDebriefing ||
               _flow == Flow::kReport;
    }
    GeoModel _galaxy;
    std::vector<Texture> _galaxyTextures;  // in the order its faces number them
    std::vector<std::string> _systemNames; // geo/solsys/'s systems
    std::string _systemName;
    GeoModel _system;
    StarSystemLayout _systemLayout;
    std::vector<Texture> _systemTextures; // per texture number
    Rasterizer _raster;
    bool _running = false;
    bool _stepOnMap = false;
    uint64_t _stepStartMs = 0; // when the briefing's step began
    // A ground step's camera (STNW.exe's orbit camera, mode 1): circling the
    // object at its site, of radius orbitR_, from when the step began.
    bool _orbiting = false;
    bool _circling = false; // its camera in mode 8, 11 or 12 (circlingEye), not the orbit
    float _orbitX = 0;
    float _orbitY = 0;
    float _orbitZ = 0;
    float _orbitR = 0;
    float _orbitDirX = 1;
    float _orbitDirY = 0;
    float _orbitK = 2.5f; // the orbit's distance factor, d x 0.00125 (2000: 2.5, a ground view's)
    // Each briefing camera, kept the whole briefing by its object (0x5d01e0
    // takes up a camera already on the step's object, overwriting only its
    // mode and second object), ticked every world tick on screen or not
    // (0x5cfed0), as of when it was last set: its d, its mode 1 orbit's
    // angle (+0x164, 256 a tick in mode 1, 0x5d293e), and the circling
    // modes' (8, 11, 12) own u16 angle (+0x17c, 0x100 a tick, 0x5d4b89),
    // both from 0 when it's made (0x5d1e50, 0x5d1e68) and never reset; and
    // what only its constructor sets by the mode it's made in (0x5d1f06):
    // its across and up factors (+0x130, +0x138: 1.6 and 0.4, a mode 11's
    // 0.6), height (+0x15c: 0, mode 11's 500, mode 12's 4000) and mode
    // 11's countdown (+0x180: 50, else 0), which, counted down in mode 11
    // only (0x5d4b30), takes 0.0125 off each factor above 0.1 the tick it
    // reaches 0.
    struct BriefingCamera {
        float d = 1000;
        int mode = 3;        // the mode it's ticked in (a hub's load-time camera's 3)
        float turns = 0;     // +0x164 at setMs, in turns
        float spin = 0;      // +0x17c at setMs, in turns
        float countdown = 0; // +0x180 at setMs, in ticks
        float across = 1.6f;
        float up = 0.4f;
        float height = 0;
        uint64_t setMs = 0;
        // Made by a step in this mode (0x5d1f06).
        void made(int m);
        // Its ticks (fractions too) run as the camera manager runs them.
        void run(float ticks);
        // Its ticks since setMs run, to nowMs.
        void advance(uint64_t nowMs);
        // As of nowMs, unchanged.
        BriefingCamera at(uint64_t nowMs) const {
            BriefingCamera c = *this;
            c.advance(nowMs);
            return c;
        }
    };
    std::map<std::string, BriefingCamera> _cameraDistances; // by its object (id), else its name or place
    std::string _stepCamera;                                // the step's camera's key ("" none)
    // A step's camera taken up (made if new), its mode and distance code
    // set and ticked once at once (0x4d7fb2-0x4d80bd).
    BriefingCamera &takeCamera(const std::string &key, bool loadTime, const BriefingStep &s);
    bool hasLoadCamera(const Unit &u) const; // (a hub's, made as the world loads)
    // The step's camera, as last set (nullptr if none).
    const BriefingCamera *stepCamera() const;
    // The circling modes' eye about the object, in world axes (0x5d4b89):
    // k (across R cos t, across R sin t, (up R + height)(cos t + 3) / 4),
    // k = d x 0.00125, t its +0x17c.
    static void circlingEye(const BriefingCamera &cam, float r, float &x, float &y, float &z);
    uint64_t _orbitStartMs = 0;
    float _orbitPhase = 0; // the orbit's angle at orbitStartMs_, in turns
    // The step's camera eased (BriefingStep::lag 1): its eye where it is,
    // its speed, the last tick stepped; and mode 13's look-at point.
    bool _lagged = false;
    bool _shoulder = false;
    float _lagX = 0;
    float _lagY = 0;
    float _lagZ = 0;
    float _lagV = 0;
    uint64_t _lagMs = 0;
    float _lookX = 0;
    float _lookY = 0;
    float _lookZ = 0;
    float _wantX = 0;
    float _wantY = 0;
    float _wantZ = 0;
    void placeEye(float tx, float ty, float tz, float ex, float ey, float ez, uint64_t nowMs);
    void liftEye(float ax, float ay, float az, float &ex, float &ey, float &ez, float &vx, float &vy, float &vz);
    void turnView(float tx, float ty, float tz);
    float lagRoll() const;
    std::map<int, std::pair<int, int>>
        _sceneUnits;             // a followed ground scene's unit in the briefing world: its id, its next waypoint
    int _cameraUnit = 0;         // the briefing camera's object in the briefing's world (0 none)
    uint64_t _briefingSimMs = 0; // when the briefing's world last ran
    // camera mode 2's fixed eye (orbitCamera)
    bool _mode2 = false;
    bool _mode2Fresh = false;
    float _m2X = 0;
    float _m2Y = 0;
    float _m2Z = 0;
    // a lagged camera's view, eased (turnView)
    float _lagDirX = 0;
    float _lagDirY = 0;
    float _lagDirZ = 0;
    float _spinX = 0;
    float _spinY = 0;
    float _spinZ = 0;
    // and its up, eased (turnView)
    float _lagUpX = 0;
    float _lagUpY = 0;
    float _lagUpZ = 1;
    // (the up's spin, +0xdc)
    float _upSpinX = 0;
    float _upSpinY = 0;
    float _upSpinZ = 0;
    // its object where it was when the eye last moved
    float _lagObjX = 0;
    float _lagObjY = 0;
    float _lagObjZ = 0;
    bool _lagObjSet = false; // and its spin (0x514eb0's, 65536ths of a turn a tick)
    void orbitCamera(uint64_t nowMs);
    // The mission's script, being walked through: in play the
    // simulation's, on the missions page its own.
    MissionRun *_run = nullptr;
    std::unique_ptr<MissionRun> _pageRun;
    std::vector<ScriptEvent> _walk;
    size_t _walkPos = 0;
    std::vector<std::pair<std::string, std::string>> _log; // sender, text
    std::vector<int> _logFaces;                            // each message's face number (0: its section's)
    std::string _walkNote;
    GameUi _ui;
    char _uiSide = 0;
    std::unique_ptr<ColonyLayout> _colony;
    // In play: the mission being played (mission_sim.h), and its parts.
    std::unique_ptr<MissionSim> _sim;
    // The mission's world as it starts, never run: what a briefing's map
    // views show of the sides' buildings and vehicles (the game briefs
    // over the level's world as it's made). Made as a briefing starts.
    std::unique_ptr<MissionSim> _briefingWorld;
    std::vector<MapViewer::UnitDraw> briefingVehicles() const;
    // The colony's capacity carried from mission to mission in this
    // session, as the game's (exe.md#the-economy): the next mission played
    // starts from it (U, between missions, puts it back to 50); and the
    // one the mission being played started from (saved with it).
    CarriedCapacity _carried;
    CarriedCapacity _carryIn;
    World *_world = nullptr;
    // The sun's clock this run (sunTick).
    int sunTick(const World *world, int tick);
    static constexpr float kSunAtZero = -1.5707963f; // (due south at the clock's 0)
    uint32_t _sunTicks = 0;
    int _sunLastTick = 0;
    const World *_sunWorld = nullptr;
    Economy *_economy = nullptr;
    // The colony's buildings' world objects (-1 once destroyed) and
    // economy structures, the bees in the hub (by kind) and all of them.
    const std::vector<int> &colonyObjects() const;
    const std::vector<int> &structureIds() const;
    const std::map<std::string, int> &beesHoused() const;
    int housed() const { return _sim ? _sim->housed() : 0; }
    // The playbook (exe.md#orders): the orders a double click offers for
    // the selection and what was clicked, as a column of icons beside the
    // Tricorder. Each entry: its icon, its name, and the order (f follow
    // and attack, b assault, c capture, s/m/e scans, r attack en route,
    // l protect from location, v move without attacking, y back to the
    // rally point, a protect area).
    struct PlaybookEntry {
        const char *icon;
        const char *name;
        char order;
    };
    // Buttons drawn on the panels this frame: where, and what they do.
    struct PanelButton {
        Rect at;
        std::string action;
    };
    // The panels drawn this frame, in order (each over those before): where,
    // and its first button in buttons (those after it, up to the next
    // panel's, are its own). A click inside one is the interface's.
    struct PanelArea {
        Rect at;
        size_t firstButton;
    };
    // A shot's strike: on a unit (target), its race's impact dish, facing
    // back up the shot's way from (x0, y0); on the ground, a flash.
    struct Flash {
        float x0;
        float y0;
        float x1;
        float y1;
        WeaponKind weapon;
        uint64_t until;
        int target = 0;
        uint64_t start = 0;
    };
    // A gun firing: its race's muzzle flare at its muzzle over 16 ticks.
    struct MuzzleFlash {
        int unit;
        char side;
        uint64_t start;
    };
    // A puff of a shell's smoke trail.
    struct Puff {
        float x;
        float y;
        float z;
        uint64_t start;
    };
    // Something destroyed: its flash, the shock ring and the fireballs,
    // by its radius r, from its middle z.
    struct Blast {
        float x;
        float y;
        float size;
        uint64_t start;
        float z = 0;
        float r = 500;
        bool building = false;
        uint32_t seed = 1;
    };
    // What play's panels show and wait on, and what it draws between
    // ticks: nothing open, picked or asked as a mission starts (and once
    // it stops), so none of it outlives its play (resetPlayUi()).
    struct PlayUi {
        bool quitAsked = false; // Escape's box up
        bool paused = false;
        bool boxing = false;        // a left drag's box being drawn
        bool tricorderFull = false; // the full-screen Tricorder (Tab)
        std::vector<Flash> flashes;
        std::vector<MuzzleFlash> muzzles;
        std::vector<Puff> puffs;
        uint64_t lastPuffMs = 0;
        std::vector<Blast> blasts;
        char pendingOrder = 0;
        bool researchMenu = false;
        bool vehicleMenu = false; // the vehicle yards' list shown (V)
        bool buildMenu = false;
        bool ghostOk = false;
        std::string placing; // the type being placed, or empty
        // where its hologram stands
        int ghostA = -1;
        int ghostB = -1;
        int selectedBuilding = 0;    // a building selected (its unit id), its details in NEW WORLDS
        int razeAsked = 0;           // DEMOLISH pressed: the building asked about (yes / no)
        int cancelAsked = 0;         // a site or upgrade picked on the colony's details (yes / no)
        int orderAsked = 0;          // a vehicle order picked on the yards' list (a second click cancels it)
        int cancelFrom = 0;          // the building whose details it was picked on (the hub)
        bool colonyDetails = false;  // the hub's INFO: the colony's details instead of the hub's
        bool staffView = false;      // the STAFF panel: the officers' cards
        bool trainingView = false;   // its TRAINING list: the officers' courses
        int pickedOfficer = -1;      // a card picked: the next building or vehicle clicked takes them
        uint64_t officerClickMs = 0; // when a card was last clicked (a double click: the camera to them)
        std::vector<PlaybookEntry> playbook;
        int playbookTarget = 0; // what it was opened on (0: the ground)
        float playbookX = 0;
        float playbookY = 0;
        std::array<int, 2> playbookAt{}; // its column's top-left
        int multiPage = 0;
        // The one object's pages (and the hub's INFO pages, kept apart, as
        // the game's two pagers): the page shown; back to the first when
        // another object is picked.
        int objectPage = 0;
        int detailsPage = 0;
        int pagedObject = 0;
        bool pagingDetails = false;
        std::set<int> multiTicked;
        // What NEW WORLDS shows as the mission starts, until the player
        // picks something: the level's last selection set with a member
        // (selection_sets.h; nothing is selected in the world).
        std::vector<int> startSet;
        int commandPage = 0; // the COMMAND panel's page of objectives
        std::map<int, std::array<float, 5>> beesBefore;
        // The selection last pushed into the groups' history (0x559f70: every
        // selection of objects, not a deselection; as the play starts, the
        // level's starting set). Ctrl+N stores it as battle group N
        // (0x55a160), and JUMP TO's slot takes its first member's
        // portrait then, unchanged after (0 until the first store).
        std::vector<int> lastPushed;
        std::array<int, 5> groupPicture{};
        std::array<int, 5> jumpedTo{}; // JUMP TO: each class's object the camera went to last
        // Shift+B / Shift+V: where the camera went last
        int cycledBuilding = 0;
        int cycledVehicle = 0;
        int followed = 0;                          // the object F1's camera follows
        int alertedLast = 0;                       // Space: the alerted object the camera went to last
        int menuPage = 0;                          // the build or vehicle menu's page
        std::pair<int, uint64_t> menuFlash{-1, 0}; // the menu item last clicked, and when
        int commsShown = -1;                       // the message COMMUNICATIONS shows (-1: the latest)
        bool commsClosed = true;                   // put away (as it starts, and with X) until a message or COMMS
        // The panels' slides (STNW.exe moves a panel from its shut place to
        // its open one at 0.4 pixels a millisecond, 0x549170): NEW WORLDS
        // and the TRICORDER from the play's start, COMMUNICATIONS the first
        // time it shows (later it just appears, 0x529a10).
        uint64_t slideStartMs = 0;
        uint64_t commsSlideMs = 0;
        bool commsSlid = false;
        // The opacity buttons (0x548bf0, 0x534400): each panel's fading,
        // off as the play starts; on, the panel fades to alpha 64 while the
        // pointer is away from it (0.764 a millisecond) and back to 255
        // when it comes over it (1.91 a millisecond). By the panel's title.
        struct Fade {
            bool on = false;
            float alpha = 255;
            uint64_t lastMs = 0;
        };
        std::map<std::string, Fade> fades;
        bool commandShown = false; // the objectives panel (MISSION shows or hides it; the game shows none at the start)
        bool allyOpen = false;     // the ALLY page
        int allyPick = -1;         // its race clicked (a slot): the postures offered
        std::set<int> shownOthers; // the other sides' buildings in sight
        std::vector<std::pair<int, float>> otherBuildings; // the other sides' shown: unit id, progress shown
        // Each building's door as last shown (frame 0-7), whether its
        // opening sound has played since it was last shut, and whether its
        // last step shut it (doorSound).
        struct DoorShown {
            int frame = 0;
            bool opened = false;
            bool shutting = false;
            bool placed = false; // its emitter's place, where it was first seen
            float x = 0;
            float y = 0;
        };
        std::map<int, DoorShown> doors;
        std::map<int, int> unitVoices;    // each vehicle's voice, once it's spoken
        std::vector<int> spokenSelection; // the selection its first vehicle last answered
        std::vector<PanelButton> buttons;
        std::vector<PanelArea> panels;
    };
    PlayUi _play;
    uint64_t _blinkPhase = 0; // the Tricorder's blink, as last drawn (nowMs / 500)
    double _edgeClock = 0;
    float _edgeSpeed = 0;    // edge scrolling's speed, units a tick
    int _edgeTicks = 0;      // F1's edges raise and lower the camera every fourth tick
    bool _mouseSeen = false; // the pointer has moved (it starts at 0, 0)
    int _tricorderZoom = 1;  // 0 X4 (16 tiles across), 1 X2 (the start), 2 X1
    // The Tricorder's view: 0 Starship, 1 Relief (play's), 2 Relief orbit,
    // 3 Relief fixed (exe.md#the-tricorder). Only a briefing step sets
    // another in the game (with the zoom and scheme); play starts afresh in
    // Relief.
    int _tricorderView = 1;
    int _sideW = 120; // the right-hand panels' width, as last drawn
    // The other sides, and combat: each colony building's object in the
    // world (0 once destroyed), shots and blasts being drawn, and the
    // sites the scripts have heard seen or approached.
    AiSides *_ai = nullptr;
    // Scans, captures and officers; a field order waiting for its target
    // (s, m, e: a scan; c: a capture; 0 none).
    FieldWork *_fieldWork = nullptr;
    Research *_research = nullptr;     // the side's research, and its list shown (R)
    ScriptEffects *_effects = nullptr; // the script's effects in play
    Fog *_fog = nullptr;               // the fog of war
    int _playerSlot = 0;
    size_t _shownBuildings = 0;
    size_t _buildingsShown = 0; // all the map's, the colony's first
    Rect _tricorder;            // the TRICORDER panel's map, as last drawn
    bool _playing = false;
    int _mouseX = 0;
    int _mouseY = 0;
    int _boxX = 0;
    int _boxY = 0;
    uint64_t _lastTickMs = 0;
    ColonySite _colonySite;
    bool _colonyShown = true;
    bool _interface = false;
    int _step = 0;
    int _savedColouring = 0;
    // stepEndMs_: when a step without a playing clip ends
    uint64_t _nowMs = 0;
    uint64_t _stepEndMs = 0;
    uint64_t _lastTurnMs = 0;
    uint64_t _stepMinimumMs = 0; // a step with a clip lasts at least until then
    uint64_t _stepDoneMs = 0;
    float briefingBoxAlpha() const; // when the step's clip and time ran out (0 not yet): the next a second on
    // The briefing scene playing (-1 none): its unit's place, heading, next
    // waypoint, and when it last moved.
    int _scene = -1;
    int _sceneLeg = 0;
    float _sceneX = 0;
    float _sceneY = 0;
    float _sceneZ = 0;
    float _sceneHeading = 0;
    uint64_t _sceneMs = 0;
    uint64_t _sceneStartMs = 0;
    // The speech channels (exe.md#sounds): clipHandle_ the officers' (1),
    // which the briefings, the script's messages and announcements and the
    // vehicles' voices use too; buildingClipHandle_ the finished
    // buildings' (0).
    audio::SoundHandle _clipHandle = audio::kNoSound;
    audio::SoundHandle _buildingClipHandle = audio::kNoSound;
    audio::SoundHandle _musicHandle = audio::kNoSound;
    std::string _musicName;
};

} // namespace reluva::newworlds
