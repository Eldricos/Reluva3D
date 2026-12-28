// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/maths.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/game/planet_data.h"
#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/world.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/view3d.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::newworlds {

/** A block's size in model units (a block is 2 x 2 ground tiles). */
constexpr float kBlockUnits = 16384;

/**
 * The Tricorder's relief as the game draws it (docs/engines/newworlds/systems/tricorder.md#the-tricorder):
 * the map's five terrain-code layers as stacked sheets, each drawn
 * where the ground reaches it, seen by the Tricorder's own small
 * camera centred on the main camera's target. Each point's colour:
 * its block's class (0 surveyed ground, 1 unsurveyed, 2-7 ores 1-6)
 * gives a hue, saturation and brightness shift, for the player's
 * race, of the map's own colour for the terrain code there; each block
 * drawn from its class's tile: a hatch (a ring; solid for unsurveyed
 * blocks and the border), cut at its edges by which of the blocks
 * round each corner share its class (a block out of view counts as
 * sharing it).
 *
 * Where it's drawn and its camera (WorldView::tricorderRelief()).
 */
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

/**
 * What the next drawTricorderRelief stamps into its sheets' texels, as
 * STNW.exe writes objects and its cross into the sheet bitmaps
 * (0x5321e0, 0x532600): a building a 5 x 5 ring of its colour round a
 * black core in every sheet (so a see-through box), an armed unit a
 * 3 x 3 core of its colour ringed black in the top sheet, the cross a
 * 9 x 9 white plus outlined black in the top sheet. Used once.
 */
struct TricorderStamp {
    enum Kind { kBuilding, kUnit, kCross } kind = kBuilding;
    // world units
    float x = 0;
    float y = 0;
    Color colour;
    Color second;            // the pattern's other part (black; white on the blink)
    bool everySheet = false; // on every sheet (the buildings' classes), else the top one alone
};

/**
 * A unit to draw this frame (play's): by model, at a world position (x
 * east, y north), standing on the ground; a selected one with the
 * recordings' row of orange marks above it.
 */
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
    // A cloaking unit's shimmer (docs/engines/newworlds/systems/combat.md#cloaking): each corner of its
    // model is thrown up to this far (world units) each frame (a new
    // throw each game tick).
    float shimmer = 0;
    // How opaque it's drawn: a cloaked unit of the player's half, as a
    // recording of R8 shows the game's (its ground seen through it).
    float opacity = 1;
    int id = 0;         // its unit's, for its tilt eased over frames (0: none kept)
    int type = 0;       // its type (its bank's factor, WorldView::updateTilts)
    float health = 1;   // hit points left, a share (its selection marks)
    char race = 'F';    // its side's race (its selection marks' emblem)
    int sheetFrame = 0; // its animated sheet's frame (a transport's door, Unit::door)
    float lift = 0;     // above the ground (a bee in flight)
    // Its nose up (radians) as given, for a model posed so rather than
    // by the ground (a construction bee leaving a site, its working
    // pose held up its climb: Economy::Bee::pitch); 0 none.
    float pitch = 0;
    bool airborne = false; // a non-ground mover (a flier): its nose along its way, WorldView::updateTilts
    int layer = -1;        // the node layer it's on (Unit::layer): its ground's; -1 the top
    // Its model's size: its type's scale (CombatType::scale, STNW.exe's
    // model component, 0x5d62a0 → 0x516380): 1.5 a combat vehicle, 1
    // a bee.
    float scale = 1;
    bool operator==(const UnitDraw &) const = default;
};

/**
 * A planet map (.gmf) drawn in 3-D, as play shows it: its ground tiles (a
 * map is a grid of blocks, a block 2 x 2 tiles, a tile one of the planet's
 * ground models; docs/engines/newworlds/formats/gmf.md), its scenery, the
 * buildings and units handed to it, its sky, and the Tricorder's relief;
 * with the game's cameras (render/world_camera.cpp). Draws into the
 * screen it's given.
 */
class WorldView {
public:
    WorldView(System &sys, Surface &screen, const Archives &archives);
    // level.dat's missions: a map's mission gives its planet (show).
    void setLevels(std::vector<Level> levels) { _levels = std::move(levels); }
    // The planet the shown map is on (planet_data.h): its light, fog colour
    // and sky. show() finds it from the levels; a mission, which knows
    // its own, sets it after showMap.
    // The blocks whose solid decor play has knocked down (World::knockedDown):
    // their slots 16-31 shown 16 lower.
    // The play views' distance fog and far plane (off elsewhere: the data
    // viewer's map pages look from much further out).
    // The game tick, for the fixed environment maps' turn (STNW.exe turns
    // their reflection about z by 4/65536 of a turn a tick, clockwise from
    // none; docs/engines/newworlds/systems/rendering.md#environment-maps) and the sun's (anticlockwise,
    // 0x52d4e3; due south at the game's counter 0, docs/engines/newworlds/systems/rendering.md#lighting).
    // The game's counter is never reset (0x844e32, in .bss: 0 as the program
    // starts, +4 a tick through every briefing and mission since), so
    // the tick passed is the run's (Mission::sunTick) and the sun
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
    // Moves the camera on and redraws when something changed.
    void update(uint64_t nowMs);
    // How many scenes update() has drawn: a new one since a caller last
    // looked means what's shown changed.
    unsigned drawCount() const { return _drawCount; }

    // The archives' maps (in archive and entry order), and shows one: by
    // its index there, or by name ("map/f1.gmf", in any archive, ignoring
    // case; false if there's none).
    size_t mapCount() const { return _maps.size(); }
    const EntryRef &mapEntry(size_t i) const { return _maps[i]; }
    int shownMap() const { return _current; }
    void show(int index);
    bool showMap(std::string_view name);
    // The shown map, and why it didn't decode (empty if it did).
    const GmfMap &map() const { return _map; }
    const std::string &status() const { return _status; }
    const std::vector<Level> &levels() const { return _levels; }
    // The archive the shown map is in ("icewrld.cat").
    std::string mapArchive() const;
    // Called after each redraw, to draw over the map.
    void setOverlay(std::function<void()> overlay) { _overlay = std::move(overlay); }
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
    // How the ground is coloured (0 textures, 1 terrain codes, 2 deposits).
    int colouring() const { return _colouring; }
    // How it's drawn: textured or flat colours, outlined, with its placed
    // objects (trees, rocks), smooth or flat shaded.
    ///@{
    bool textured() const { return _textured; }
    bool outlines() const { return _outlines; }
    bool scenery() const { return _scenery; }
    bool smooth() const { return _smooth; }
    void setTextured(bool on) { _textured = on, _dirty = true; }
    void setOutlines(bool on) { _outlines = on, _dirty = true; }
    void setScenery(bool on) { _scenery = on, _dirty = true; }
    void setSmooth(bool on) { _smooth = on, _dirty = true; }
    ///@}
    // What the last scene drew.
    ///@{
    unsigned drawnTiles() const { return _drawnTiles; }
    unsigned drawnObjects() const { return _drawnObjects; }
    unsigned drawnFaces() const { return _drawnFaces; }
    ///@}
    // Points the camera at a map position as the game gives them (eighths
    // of a block, row first; see docs/engines/newworlds/formats/gmf.md), close and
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
        const float h = maths::hypot(dx, dy);
        _targetX = tx, _targetY = ty, _targetZ = tz;
        _yaw = maths::atan2(dx, -dy);
        _pitch = maths::atan2(dz, std::max(1.0f, h));
        _distance = std::max(1.0f, maths::hypot(h, dz));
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
    // The view (0 Starship, 1 Relief, 2 Relief orbit, 3 Relief fixed) at
    // a zoom (tiles across a sheet); orbit the Relief orbit view's angle
    // (radians, the game's: a quarter turn at first).
    // large: the full-screen Tricorder's (the game's larger scanner model).
    Relief tricorderRelief(int x, int y, int w, int h, int tiles, int view, float orbit, bool large = false) const;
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
    // Buildings to stand on the shown map (a mission's colony): a model by name ("geo/fed/fch.geo", in any archive) at a map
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
    // it (docs/engines/newworlds/research/play-tutorials.md): here its model flat, then growing upwards.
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
    // holds, presumably; docs/engines/newworlds/formats/gmf.md).
    int depositAmount(int bx, int by) const;
    float groundAt(int a, int b);
    // A building model's size across x and y (0 if it isn't there).
    std::pair<float, float> modelSize(const std::string &name);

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
    // 16-17) and the ground's height (docs/engines/newworlds/formats/gmf.md); empty with no map shown.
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

    // The game's camera (docs/engines/newworlds/research/play-tutorials.md): the bird's-eye view, F2's sky
    // view, F1's first-person view; arrows move, numpad 4/6 turn, 8/2 zoom
    // towards the pointer, 7/1 raise and lower, 9/3 tilt. A key it doesn't
    // use returns false. mouseX/Y: where the pointer is, for the zoom.
    // The game's cameras (docs/engines/newworlds/systems/camera.md#cameras): F1 low over the ground, F2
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
    // The mouse wheel: the camera this many clicks closer (fewer: further).
    void wheelZoom(int clicks);
    // A free camera, the map pages': its target on the ground (world
    // units), its heading and tilt (radians) and its distance from it.
    float distance() const { return _distance; }
    float pitch() const { return _pitch; }
    void setFreeCamera(float tx, float ty, float yaw, float pitch, float distance) {
        _targetX = tx, _targetY = ty, _yaw = yaw, _pitch = pitch, _distance = distance;
        _dirty = true;
    }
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
    // F1's camera following an object (docs/engines/newworlds/systems/camera.md#cameras): behind it, turning
    // with it, at 1000 (Up and Down: 800 to 2000); numpad 4/6 orbit it, 7/9
    // raise and 1/3 lower the camera. F1, F2, F3 or Q (or panning) end it.
    // follow() puts the camera on the object as it now is.
    void startFollowing();
    void stopFollowing() { _following = false; }
    bool following() const { return _following; }
    void follow(float x, float y, float heading, const std::string &model);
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

    void resetView();
    void render();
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
    int _current = 0;
    unsigned _drawCount = 0;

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
    int _colouring = 0; // colouring()
    bool _dirty = true;
    bool _overlayDirty = false;
    bool _sceneHeld = false;
    std::vector<uint8_t> _scene; // the last scene drawn (the screen's pixels before the overlay)
    // The camera it was drawn from (mode, target, yaw, pitch, distance)
    // and when; whether the units or buildings changed since.
    std::array<float, 8> _sceneCamera{};
    uint64_t _sceneMs = 0;
    bool _sceneChanged = false;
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
};

} // namespace reluva::newworlds
