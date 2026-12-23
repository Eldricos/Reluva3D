// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/ui/map_screen.h"
#include "engines/stawayteam/ui/blend.h"

#include "audio/decode.h"
#include "common/text.h"
#include "engines/stawayteam/formats/rds_script.h"
#include "engines/stawayteam/game/controls.h"
#include "engines/stawayteam/game/ground_fractal.h"
#include "engines/stawayteam/ui/button.h"
#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/main_menu.h"
#include "engines/stawayteam/ui/movies.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

namespace reluva::stawayteam {

namespace {

// The ground's cells, square (0x4ef471).
constexpr int kCell = kGroundCell;
// The scrolling's frames a second: the program takes a step each frame
// it draws (0x4f73e2), as fast as the machine draws; Reluva takes 30, the
// program's longest step (0x4f4b6f).
constexpr float kScrollFrames = 30.0f;
// The mouse this near the view's edge scrolls it (inferred).
constexpr int kEdge = 4;
// The middle mouse button in a binding's mouse buttons: the third, after the
// left and right (0x484f00).
constexpr int kMiddleButtonBit = 4;
// Where a US keyboard has 1, as a USB HID usage (Event::place); 2 to 6 follow.
constexpr int kPlaceOne = 0x1e;
// An officer's model's directions, 0 facing left and turning anticlockwise
// on the screen: 3 towards the viewer, 6 right, 9 away (seen in the
// frames).
constexpr int kDirections = 12;
// The selection's marker under the officer chosen, as the team selection
// puts it under a figure (TeamSelectionMemberSelectOffset Pos).
constexpr int kMarkerY = 19;
// An officer's sequences moving and standing, by how they move: walking,
// running, crouching (the body models' Walk, Run, Crouch, Idle,
// IdleCrouch).
const char *const kMoving[] = {"Walk", "Run", "Crouch"};
const char *const kStanding[] = {"Idle", "Idle", "IdleCrouch"};
// The info dialog stays this long after its voice-over (0x5c9eb9), or, a
// line without one, as long as the program's lines of plain text do
// (0x5c9e37; inferred for these), in seconds.
constexpr float kDialogAfter = 0.25f;
constexpr float kDialogWithoutVoice = 2.5f;
// The dialog's characters typed out a second (0x568d68).
constexpr float kDialogTypeSpeed = 90.0f;
// A walk's speed for a model without one: the retail bodies' sideways,
// 26 pixels in 10 frames at 14 a second.
constexpr float kDefaultWalk = 36.4f;
// How far the mouse goes, held, before it's dragging a box (inferred).
constexpr int kDrag = 4;
// Too near a waypoint to walk any further to it.
constexpr float kArrived = 1.0f;
// A way that would take a walker through a character costs this many
// times its length (0x438ecf): its outline swept along the way meeting
// theirs (0x438d90); for a model without an outline, within this of them
// (inferred).
constexpr float kThroughCharacter = 5.0f;
constexpr float kCharacterReach = 18.0f;
// Time stopped: its words' font (0x5be102).
const char *const kPauseFont = "Trek Title Red";

// Whether an action, or one in it, is of class `className`.
bool contains(const TextObject *action, const char *className) {
    if (!action)
        return false;
    if (action->className == className)
        return true;
    for (const TextField &f : action->fields)
        if (contains(f.object.get(), className))
            return true;
    return false;
}

// The items the inventory's keys choose: the program's table of the keys'
// commands and the items' definitions (0x6492e0); Security Systems has no
// row, so does nothing.
const std::vector<std::pair<const char *, const char *>> &itemKeys() {
    static const std::vector<std::pair<const char *, const char *>> kKeys = {
        {"Phaser", "Phaser"},
        {"Concussion Grenade", "Concussion Grenade"},
        {"Neural Disruptor", "Phase Neural Disrupter"},
        {"Hypospray", "Hypospray"},
        {"Sniper Rifle", "Sniper Rifle"},
        {"Vulcan Nerve Pinch", "Vulcan Neck Pinch"},
        {"Enhanced Mind Meld", "Psychic Rack"},
        {"EMP Grenade", "EM Pulse Grenade"},
        {"Cloaking Band", "Personal Visual Dampening Band"},
        {"Medical Tricorder", "Medical Tricorder"},
        {"Tricorder", "Tricorder"},
        {"Audio Decoy", "Audio Decoy"},
        {"Holographic Projector", "Holographic Projection"},
        {"Extractor", "Extractor"},
        {"Herbal Paralysis", "Botanical Paralysis"},
        {"Herbal Healing", "Botanical Healing"},
        {"Stasis Field Generator", "Portable Containmnet Field"},
        {"Teleportation Brig", "Telportation Brig"},
        {"Brig Controller", "Telportation Brig Controller"},
        {"Phaser Rifle", "Phaser Rifle Type III"},
        {"Proximity Mines", "Proximity Mine"},
        {"Remote Mines", "Remote Mine"},
        {"Engineering Tech Kit", "Terminal Repair"},
        {"Computer Systems", "Computer Systems"},
    };
    return kKeys;
}

int actionIndex(const char *name) {
    const auto &actions = gameActions();
    for (size_t i = 0; i < actions.size(); ++i)
        if (std::strcmp(actions[i].name, name) == 0)
            return int(i);
    return -1;
}

const uint8_t *texel(const image::Image &img, int x, int y) {
    // Textures repeat across the map from its corner: a pixel's place on
    // it masked to the texture's size, a power of 2 (0x54006e).
    const int tx = ((x % img.w) + img.w) % img.w;
    const int ty = ((y % img.h) + img.h) % img.h;
    return img.pixel(tx, ty);
}

// The outline `shape` moved from (ax, ay) to (bx, by), as the hull of it at
// both ends (0x53ba20).
std::vector<std::pair<float, float>> swept(const std::vector<std::pair<float, float>> &shape, float ax, float ay,
                                           float bx, float by) {
    std::vector<std::pair<float, float>> points;
    for (const auto &[x, y] : shape) {
        points.emplace_back(x + ax, y + ay);
        points.emplace_back(x + bx, y + by);
    }
    std::sort(points.begin(), points.end());
    const auto cross = [](const std::pair<float, float> &o, const std::pair<float, float> &a,
                          const std::pair<float, float> &b) {
        return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first);
    };
    std::vector<std::pair<float, float>> hull(points.size() * 2);
    size_t k = 0;
    for (size_t i = 0; i < points.size(); ++i) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], points[i]) <= 0.0f)
            --k;
        hull[k++] = points[i];
    }
    for (size_t i = points.size() - 1, t = k + 1; i > 0; --i) {
        while (k >= t && cross(hull[k - 2], hull[k - 1], points[i - 1]) <= 0.0f)
            --k;
        hull[k++] = points[i - 1];
    }
    hull.resize(k > 1 ? k - 1 : k);
    return hull;
}

// Whether two outlines meet: a corner of one inside the other, or their
// sides crossing.
bool meet(const std::vector<std::pair<float, float>> &a, const std::vector<std::pair<float, float>> &b) {
    for (const auto &[x, y] : a)
        if (inside(b, x, y))
            return true;
    for (const auto &[x, y] : b)
        if (inside(a, x, y))
            return true;
    const auto side = [](const std::pair<float, float> &p, const std::pair<float, float> &q,
                         const std::pair<float, float> &r) {
        return (q.first - p.first) * (r.second - p.second) - (q.second - p.second) * (r.first - p.first);
    };
    for (size_t i = 0; i < a.size(); ++i)
        for (size_t j = 0; j < b.size(); ++j) {
            const auto &p = a[i];
            const auto &q = a[(i + 1) % a.size()];
            const auto &r = b[j];
            const auto &s = b[(j + 1) % b.size()];
            if ((side(p, q, r) > 0.0f) != (side(p, q, s) > 0.0f) && (side(r, s, p) > 0.0f) != (side(r, s, q) > 0.0f))
                return true;
        }
    return false;
}

} // namespace

MapScreen::MapScreen(const Archive &data, const TextObject &rules, GameMap map, GameOptions &options, uint64_t now,
                     std::vector<TeamMember> team, WayPoints wayPoints, audio::Mixer *mixer, bool arriving)
    : _data(data), _rules(rules), _map(std::move(map)), _options(options), _last(now), _team(std::move(team)),
      _wayPoints(std::move(wayPoints)), _mixer(mixer), _progress(std::make_shared<MissionProgress>()) {
    // The view: Rules.txt's Screen Pos and Screen Size.
    const TextObject *custom = rules.object("Custom Rules");
    readPoint(custom, "Screen Pos", _viewX, _viewY);
    readPoint(custom, "Screen Size", _viewW, _viewH);
    if (_viewW <= 0 || _viewH <= 0) {
        _viewW = 640;
        _viewH = 480;
    }

    // The ground's textures, and what each value draws (0x538d20): its
    // place among the textures, value x count / 256, picks a texture; past
    // 1 - Blending into its band, the next one shows over it, more of it
    // further in.
    const GroundMap &g = _map.ground;
    for (const std::string &name : g.textures)
        _groundTextures.push_back(cachePicture(data, "Textures/" + name));
    const int count = int(g.textures.size());
    const float blending = g.blending > 0.0f ? g.blending : 1.0f;
    for (int v = 0; v < 256 && count > 0; ++v) {
        const float place = float(v) * float(count) / 256.0f;
        const int i = int(place);
        float fraction = place - float(i);
        if (i + 1 >= count)
            fraction = 0.0f;
        const float into = fraction > 1.0f - blending ? (fraction - (1.0f - blending)) / blending : 0.0f;
        Blend &b = _blends[size_t(v)];
        b.texture = i;
        b.weight = int(std::lround(into * 255.0f));
        b.next = b.weight > 0 ? i + 1 : -1;
    }

    // The polygons laid on the ground, by the cells they cover, in the
    // map's order; the models, back to front by where they stand.
    const int cellsX = std::max(0, g.width - 1);
    const int cellsY = std::max(0, g.height - 1);
    _cellPolygons.resize(size_t(cellsX) * size_t(cellsY));
    for (size_t i = 0; i < _map.parts.size(); ++i) {
        const MapPart &p = _map.parts[i];
        if (!p.polygon.empty()) {
            // The ground's own, drawn into its cells; the Trans colours are
            // drawn over it while they're active (below).
            // Not on the ground, whatever its kind, it's sorted with the
            // models (0x54ed6f).
            const bool trans = p.renderType.rfind("Trans ", 0) == 0;
            const bool warped = p.renderType == "Warped" && !p.warpEffect.empty();
            if (trans || warped) {
                (p.onGround ? (trans ? _overlays : _warped) : _raised).push_back(i);
                continue;
            }
            if (!p.visible || !p.active ||
                (p.renderType != "Textured" && p.renderType != "Black" && p.renderType != "Shadow"))
                continue;
            if (!p.onGround) {
                _raised.push_back(i);
                continue;
            }
            float x0 = p.polygon[0].first;
            float x1 = x0;
            float y0 = p.polygon[0].second;
            float y1 = y0;
            for (const auto &[x, y] : p.polygon) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
            for (int cy = std::max(0, int(y0) / kCell); cy <= std::min(cellsY - 1, int(y1) / kCell); ++cy)
                for (int cx = std::max(0, int(x0) / kCell); cx <= std::min(cellsX - 1, int(x1) / kCell); ++cx)
                    _cellPolygons[size_t(cy) * size_t(cellsX) + size_t(cx)].push_back(i);
        } else if (!p.model.empty()) {
            _standing.push_back(i);
        }
    }
    std::stable_sort(_standing.begin(), _standing.end(),
                     [&](size_t a, size_t b) { return _map.parts[a].y < _map.parts[b].y; });
    if (_map.viewCorner)
        moveCamera(_map.viewX + float(shownW()) / 2.0f, _map.viewY + float(shownH()) / 2.0f);
    else
        moveCamera(_map.viewX, _map.viewY);

    // The team at the map's spawn points (0x5bc2b0): each at the part named
    // "<their name> Spawn Point" if there's one (Sheila Thatcher's in
    // Mission 13), else the first of "<their field> 1" to 6 no one's taken
    // ("science 1" in Missions 10 and 13), else of Away Team Spawn Point 1
    // to 6 (0x5bc160); facing as it says, if it sets the facing (0x415c49:
    // its degrees as radians, the models' directions turning through 2 pi).
    std::vector<bool> taken(_map.parts.size(), false);
    const auto spawnNamed = [&](const std::string &name) {
        for (size_t k = 0; k < _map.parts.size(); ++k)
            if (!taken[k] && text::equalsIgnoreCase(_map.parts[k].name, name))
                return int(k);
        return -1;
    };
    for (size_t i = 0; i < _team.size(); ++i) {
        Officer o;
        o.member = i;
        o.x = _map.viewX;
        o.y = _map.viewY;
        o.spawn = spawnNamed(_team[i].name() + " Spawn Point");
        for (int n = 1; n <= 6 && o.spawn < 0 && !_team[i].field.empty(); ++n)
            o.spawn = spawnNamed(_team[i].field + " " + std::to_string(n));
        for (int n = 1; n <= 6 && o.spawn < 0; ++n)
            o.spawn = spawnNamed("Away Team Spawn Point " + std::to_string(n));
        if (o.spawn >= 0) {
            const MapPart &p = _map.parts[size_t(o.spawn)];
            taken[size_t(o.spawn)] = true;
            o.x = p.x;
            o.y = p.y;
            if (p.setsFacing)
                o.direction = int(std::lround(p.facing / 30.0f)) % kDirections;
        }
        o.present = !arriving;
        _officers.push_back(o);
    }
    // No one's chosen as a map begins: the item panel's empty till the
    // player chooses (Missions 01 and 03's footage).
    _hud = std::make_unique<GameHud>(data, rules, _team, _map.minimap, _map.width, _map.height);
    setupTriggers();
    setupEnemies();
    setupCombat();
    setupCameras();
    setupItems();
    _itemTypes = loadItemTypes(data);
    if (!arriving)
        runSpawnActions();

    // The mission's first map's camera scripts play as it starts. The
    // team's spawn points hide them (their CSpawnPointAI's
    // CMakeVisibleAction): one of the scripts beams them in. Without
    // scripts, the view starts on the team (inferred). Another map's own
    // never play: only the mission's start puts the shown map's in the
    // game's one slot for them (0x5c38b0, 0x5c39dd), so Mission 10's Space
    // Station, opened by the Planet Surface's script, doesn't play its
    // copy of that opening again.
    if (!arriving)
        _scripts = _map.cameraScripts;
    bool beams = false;
    for (const CameraScript &s : _scripts)
        beams = beams || contains(s.action, "CAddEffectToTeam");
    _teamShown = !beams || arriving;
    if (_scripts.empty() && !_officers.empty())
        moveCamera(_officers[0].x, _officers[0].y);
    _dialogBackground = screenPicture(data, "Dialog Window/Background");
    (void)_pauseIndicator.load(data, "Pause Indicator");
    (void)_pauseFont.load(data, kPauseFont);
    (void)_dialogFont.load(data, readText(custom, "Dialog Font"));
}

MapScreen::~MapScreen() = default;

void MapScreen::moveCamera(float x, float y) {
    // The view's corner kept from 0 to the map's size less one, rounded
    // down to 128, less the view's (0x4f1f2c).
    const int mapW = (_map.width - 1) & ~127;
    const int mapH = (_map.height - 1) & ~127;
    const float halfW = float(shownW()) / 2.0f;
    const float halfH = float(shownH()) / 2.0f;
    // On a map smaller than the view, the second holds.
    _cameraX = std::min(std::max(x - halfW, 0.0f), float(mapW - shownW())) + halfW;
    _cameraY = std::min(std::max(y - halfH, 0.0f), float(mapH - shownH())) + halfH;
}

const image::Image &MapScreen::texture(const std::string &name) {
    auto it = _textures.find(name);
    if (it == _textures.end())
        it = _textures.emplace(name, cachePicture(_data, "Textures/" + name)).first;
    return it->second;
}

void MapScreen::drawPolygon(const std::function<uint8_t *(int)> &rowOf, int w, int h, int cellX, int cellY,
                            const MapPart &part) {
    const image::Image *tex = part.renderType == "Textured" ? &texture(part.texture) : nullptr;
    if (part.renderType == "Textured" && (!tex || !tex->w))
        return;
    const auto &pts = part.polygon;
    // Each row's crossings of the polygon's sides, filled between pairs.
    for (int row = 0; row < h; ++row) {
        const float y = float(cellY + row) + 0.5f;
        std::vector<float> xs;
        for (size_t k = 0; k + 1 < pts.size(); ++k) {
            const auto [ax, ay] = pts[k];
            const auto [bx, by] = pts[k + 1];
            if ((ay <= y && by > y) || (by <= y && ay > y))
                xs.push_back(ax + (y - ay) * (bx - ax) / (by - ay));
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2) {
            const int from = std::max(0, int(std::ceil(xs[k] - 0.5f)) - cellX);
            const int to = std::min(w, int(std::ceil(xs[k + 1] - 0.5f)) - cellX);
            for (int col = from; col < to; ++col) {
                uint8_t *p = rowOf(row) + size_t(col) * 4;
                if (tex) {
                    const uint8_t *t = texel(*tex, cellX + col, cellY + row);
                    if (t[3] == 0)
                        continue;
                    const int a = t[3];
                    for (int c = 0; c < 3; ++c)
                        p[c] = uint8_t((t[c] * a + p[c] * (255 - a)) / 255);
                } else if (part.renderType == "Black") {
                    p[0] = p[1] = p[2] = 0;
                } else {
                    // A shadow halves what's under it (0x542378).
                    for (int c = 0; c < 3; ++c)
                        p[c] = uint8_t(p[c] / 2);
                }
            }
        }
    }
}

const image::Image *MapScreen::water(const std::string &name) {
    Water &w = _waters[name];
    if (!w.loaded) {
        w.loaded = true;
        std::vector<uint8_t> bytes;
        TextObject object;
        if (!_data.read("Water Warp Effects/" + name + ".txt", bytes) &&
            !readTextObject(std::string(bytes.begin(), bytes.end()), object))
            w.warp = readWaterWarp(object);
    }
    const image::Image &tex = texture(w.warp.texture);
    if (!tex.w)
        return nullptr;
    // Warped again only as the game's time moves on (0x5f5461).
    if (w.at != _waterTime) {
        warpWater(w.warp, tex, _waterTime, w.picture);
        w.at = _waterTime;
    }
    return &w.picture;
}

void MapScreen::drawWater(Surface &view, int left, int top, size_t part) {
    // Drawn as a textured polygon is, its texture the water warped
    // (0x54eb66; inferred for where the texture's laid, as the others').
    const MapPart &p = _map.parts[part];
    const image::Image *tex = water(p.warpEffect);
    if (!tex)
        return;
    for (int y = 0; y < view.h; ++y) {
        const float wy = float(top + y) + 0.5f;
        std::vector<float> xs;
        for (size_t k = 0; k + 1 < p.polygon.size(); ++k) {
            const auto [ax, ay] = p.polygon[k];
            const auto [bx, by] = p.polygon[k + 1];
            if ((ay <= wy && by > wy) || (by <= wy && ay > wy))
                xs.push_back(ax + (wy - ay) * (bx - ax) / (by - ay));
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2) {
            const int from = std::max(0, int(std::ceil(xs[k] - 0.5f)) - left);
            const int to = std::min(view.w, int(std::ceil(xs[k + 1] - 0.5f)) - left);
            for (int x = from; x < to; ++x) {
                const uint8_t *t = texel(*tex, left + x, top + y);
                std::memcpy(view.row(y) + x * 4, t, 3);
            }
        }
    }
}

void MapScreen::drawTrans(Surface &view, int left, int top, size_t part) {
    const MapPart &p = _map.parts[part];
    const std::string &type = p.renderType;
    std::vector<std::pair<float, float>> points;
    points.reserve(p.polygon.size());
    for (const auto &[x, y] : p.polygon)
        points.emplace_back(x - float(left), y - float(top));
    addToPolygon(view, points, type == "Trans Red" ? 0 : type == "Trans Green" ? 1 : 2);
}

void MapScreen::addToPolygon(Surface &view, const std::vector<std::pair<float, float>> &points, int channel) {
    // Adding 10 steps of 16-bit colour to its channel, red and blue of 31,
    // green of 63, at most full (0x53f985, 0x53fe85, 0x5429e4).
    const int add = channel == 1 ? 10 * 255 / 63 : 10 * 255 / 31;
    const size_t n = points.size();
    for (int y = 0; y < view.h; ++y) {
        const float wy = float(y) + 0.5f;
        std::vector<float> xs;
        for (size_t k = 0; k < n; ++k) {
            const auto [ax, ay] = points[k];
            const auto [bx, by] = points[(k + 1) % n];
            if ((ay <= wy && by > wy) || (by <= wy && ay > wy))
                xs.push_back(ax + (wy - ay) * (bx - ax) / (by - ay));
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2)
            for (int x = std::max(0, int(xs[k])); x < std::min(view.w, int(xs[k + 1])); ++x) {
                uint8_t &c = view.row(y)[x * 4 + channel];
                c = uint8_t(std::min(255, c + add));
            }
    }
}

const image::Image &MapScreen::groundCell(int cx, int cy) {
    const GroundMap &g = _map.ground;
    const int cellsX = std::max(0, g.width - 1);
    const int key = cy * 4096 + cx;
    auto it = _cells.find(key);
    if (it != _cells.end())
        return it->second;
    image::Image cell;
    cell.w = kCell;
    cell.h = kCell;
    cell.rgba.assign(size_t(kCell) * kCell * 4, 0);
    for (size_t i = 3; i < cell.rgba.size(); i += 4)
        cell.rgba[i] = 255;
    if (cx >= 0 && cy >= 0 && cx < cellsX && cy + 1 < g.height) {
        // Each pixel draws its value of the cell's fractal (0x5387a0). In
        // 8-bit colour a cell whose corners draw one texture unblended is
        // that texture (0x537d1d); the game's 16-bit has no such shortcut.
        const std::vector<uint8_t> values = groundFractal(g, cx, cy);
        for (int y = 0; y < kCell; ++y) {
            for (int x = 0; x < kCell; ++x) {
                const Blend &b = _blends[values[size_t(y) * (kCell + 1) + size_t(x)]];
                if (b.texture < 0 || size_t(b.texture) >= _groundTextures.size() || !_groundTextures[b.texture].w)
                    continue;
                const int wx = cx * kCell + x;
                const int wy = cy * kCell + y;
                const uint8_t *a = texel(_groundTextures[size_t(b.texture)], wx, wy);
                uint8_t *p = cell.pixel(x, y);
                if (b.next >= 0 && size_t(b.next) < _groundTextures.size() && _groundTextures[b.next].w) {
                    const uint8_t *n = texel(_groundTextures[size_t(b.next)], wx, wy);
                    for (int c = 0; c < 3; ++c)
                        p[c] = uint8_t((a[c] * (255 - b.weight) + n[c] * b.weight) / 255);
                } else {
                    std::memcpy(p, a, 3);
                }
            }
        }
        for (size_t i : _cellPolygons[size_t(cy) * size_t(cellsX) + size_t(cx)])
            drawPolygon([&](int row) { return cell.pixel(0, row); }, cell.w, cell.h, cx * kCell, cy * kCell,
                        _map.parts[i]);
    }
    return _cells.emplace(key, std::move(cell)).first->second;
}

void MapScreen::scroll(float seconds) {
    float dx = 0.0f;
    float dy = 0.0f;
    const bool inView = _mouseX >= _viewX && _mouseY >= _viewY && _mouseX < _viewX + _viewW + kEdge &&
                        _mouseY < _viewY + _viewH + kEdge;
    if (_left || (inView && _mouseX < _viewX + kEdge))
        dx -= 1.0f;
    if (_right || (inView && _mouseX >= _viewX + _viewW - kEdge))
        dx += 1.0f;
    if (_up || (inView && _mouseY < _viewY + kEdge))
        dy -= 1.0f;
    if (_down || (inView && _mouseY >= _viewY + _viewH - kEdge))
        dy += 1.0f;
    // Each frame, a way held adds the Scroll Acceleration to the velocity,
    // held to the Scroll Speed; none held, it slows by a factor from 0.95
    // at the least acceleration to 0.5 at the most, stopping under 0.05
    // (0x5c0de0, 0x5bc6a6), at kScrollFrames.
    const float speed = _options.scrollSpeed;
    const float accel = _options.scrollAccel;
    const float slowing = 0.5f + 0.45f * (1.0f - (accel - GameOptions::kScrollAccelMin) / 67.5f);
    const float frame = 1.0f / kScrollFrames;
    _scrollTime = std::min(_scrollTime + seconds, 0.5f);
    while (_scrollTime >= frame) {
        _scrollTime -= frame;
        if (dx != 0.0f || dy != 0.0f) {
            _scrollVX += dx * accel;
            _scrollVY += dy * accel;
            const float v = std::hypot(_scrollVX, _scrollVY);
            if (v > speed) {
                _scrollVX *= speed / v;
                _scrollVY *= speed / v;
            }
        } else {
            _scrollVX *= slowing;
            _scrollVY *= slowing;
            if (std::abs(_scrollVX) <= 0.05f)
                _scrollVX = 0.0f;
            if (std::abs(_scrollVY) <= 0.05f)
                _scrollVY = 0.0f;
        }
        if (_scrollVX != 0.0f || _scrollVY != 0.0f)
            moveCamera(_cameraX + _scrollVX * frame, _cameraY + _scrollVY * frame);
        stepZoom(frame);
    }
}

const Animation &MapScreen::animation(const std::string &modelName, const std::string &sequence) {
    const std::string key = modelName + "\n" + sequence;
    auto it = _models.find(key);
    if (it == _models.end()) {
        Animation a;
        (void)a.load(_data, modelName, sequence);
        it = _models.emplace(key, std::move(a)).first;
    }
    return it->second;
}

int MapScreen::officerAt(float x, float y) const {
    // About their figure: the frames reach from 19 above where they stand
    // to 23 under it (inferred from the walk's bounds).
    for (size_t i = 0; i < _officers.size(); ++i)
        if (_officers[i].alive() && _officers[i].present && std::abs(_officers[i].x - x) <= 12.0f &&
            y >= _officers[i].y - 20.0f && y <= _officers[i].y + 24.0f)
            return int(i);
    return -1;
}

void MapScreen::choose(int officer, bool add) {
    if (officer < 0 || size_t(officer) >= _officers.size())
        return;
    if (!add)
        for (Officer &o : _officers)
            o.chosen = false;
    _meldChosen = false;
    Officer &o = _officers[size_t(officer)];
    o.chosen = o.alive() && o.present && (add ? !o.chosen : true);
    _selected = -1;
    if (o.chosen)
        _selected = officer;
    else
        for (size_t i = 0; i < _officers.size() && _selected < 0; ++i)
            if (_officers[i].chosen)
                _selected = int(i);
}

void MapScreen::chooseSaying(int officer, bool add, int player) {
    choose(officer, add);
    // The player who chose them, and only them, hears one of their Select
    // lines, whether or not one's playing, as they're chosen by a click
    // on them or their slot (0x5bfba0, 0x5e1de7; 0x5b61b0, 0x481820);
    // chosen by a group they say nothing.
    if (officer >= 0 && size_t(officer) < _officers.size() && _officers[size_t(officer)].chosen &&
        player == _localPlayer)
        (void)sayOwnLine(size_t(officer), "Select", false);
}

int MapScreen::chooserOf(size_t officer) const {
    for (size_t p = 0; p < std::max<size_t>(_views.size(), 1); ++p) {
        const bool chosen = int(p) == _inPlace ? _officers[officer].chosen
                                               : officer < _views[p].chosen.size() && _views[p].chosen[officer];
        if (chosen)
            return int(p);
    }
    return -1;
}

void MapScreen::keepChosen(size_t officer, int player) {
    if (officer >= _officers.size() || player < 0)
        return;
    if (player == _inPlace) {
        _officers[officer].chosen = true;
        if (_selected < 0)
            _selected = int(officer);
        return;
    }
    if (size_t(player) >= _views.size())
        return;
    std::vector<bool> &chosen = _views[size_t(player)].chosen;
    if (chosen.size() <= officer)
        chosen.resize(officer + 1, false);
    chosen[officer] = true;
}

bool MapScreen::numberKey(int officer, int player) {
    // Not one fallen, nor one another player has chosen (0x5c67a1,
    // 0x5c67c1). The one chosen alone has the view brought to them; else
    // they're chosen alone, saying a Select line (0x5c67e5, 0x5c6866).
    if (officer < 0 || size_t(officer) >= _officers.size())
        return false;
    const Officer &o = _officers[size_t(officer)];
    const int chooser = chooserOf(size_t(officer));
    if (!o.alive() || !o.present || (chooser >= 0 && chooser != _inPlace))
        return false;
    const auto chosen = std::count_if(_officers.begin(), _officers.end(), [](const Officer &e) { return e.chosen; });
    if (o.chosen && chosen == 1 && !_meldChosen) {
        if (player == _localPlayer)
            moveCamera(o.x, o.y);
        return true;
    }
    chooseSaying(officer, false, player);
    return true;
}

void MapScreen::storeGroup(int group) {
    // The officers the player has chosen, in the team's order (0x5b7900).
    if (group < 0 || group >= kGroups)
        return;
    Group &g = _groups[size_t(_inPlace) * kGroups + size_t(group)];
    g.stored = true;
    g.officers.clear();
    for (size_t i = 0; i < _officers.size(); ++i)
        if (_officers[i].chosen)
            g.officers.push_back(int(i));
}

bool MapScreen::recallGroup(int group) {
    // Never kept, nothing; else the player's choice cleared and each of
    // the group added, those on another map, fallen or chosen by another
    // player left out, none saying anything (0x5b7a70, 0x5c68a0,
    // 0x5c67a1, 0x5c6853).
    if (group < 0 || group >= kGroups)
        return false;
    const Group &g = _groups[size_t(_inPlace) * kGroups + size_t(group)];
    if (!g.stored)
        return false;
    for (Officer &o : _officers)
        o.chosen = false;
    _meldChosen = false;
    _selected = -1;
    for (int i : g.officers)
        if (size_t(i) < _officers.size() && !_officers[size_t(i)].chosen && chooserOf(size_t(i)) < 0)
            choose(i, true);
    return true;
}

void MapScreen::chooseIn(float x0, float y0, float x1, float y1, BoxMode mode) {
    // The team the box touches (the grid's search of it, 0x5c087f): by their
    // drawn figure, body and head, overlapping it (0x56a2bd, 0x492640);
    // here the figure officerAt takes (inferred: the frame's own bounds
    // aren't used). Plainly, just them, or with none in
    // it those chosen as the drag began; with Shift, them as well as those;
    // with Ctrl, each of them flipped, those chosen then taken away
    // (0x5c07e7, 0x5c0962, 0x5c0a61).
    if (x1 < x0)
        std::swap(x0, x1);
    if (y1 < y0)
        std::swap(y0, y1);
    std::vector<size_t> in;
    for (size_t i = 0; i < _officers.size(); ++i) {
        const Officer &o = _officers[i];
        if (o.alive() && o.present && std::max(x0, o.x - 12.0f) < std::min(x1, o.x + 12.0f) &&
            std::max(y0, o.y - 20.0f) < std::min(y1, o.y + 24.0f))
            in.push_back(i);
    }
    if (mode == BoxMode::kReplace && in.empty())
        return;
    _meldChosen = false;
    if (mode == BoxMode::kReplace)
        for (Officer &o : _officers)
            o.chosen = false;
    for (size_t i : in)
        _officers[i].chosen = mode == BoxMode::kToggle ? !_officers[i].chosen : true;
    _selected = -1;
    for (size_t i = 0; i < _officers.size() && _selected < 0; ++i)
        if (_officers[i].chosen)
            _selected = int(i);
}

void MapScreen::chooseAll() {
    _meldChosen = false;
    for (size_t i = 0; i < _officers.size(); ++i) {
        _officers[i].chosen = _officers[i].alive() && _officers[i].present;
        if (_selected < 0 && _officers[i].chosen)
            _selected = int(i);
    }
}

void MapScreen::order(float x, float y, bool sprint) {
    // Every one chosen to the place itself: the game gives each the first
    // one's point (0x5bfcdb, 0x5b8050, 0x5b7e50), and a place with only a
    // character on it is walked onto (0x449481). Sprinting they run, the
    // move they had kept till they're there (0x5b6650, 0x4aa000, given
    // back on CProcessDoneMessage at 0x4a9fa0).
    for (Officer &o : _officers) {
        if (!o.chosen)
            continue;
        o.path = route(o, x, y);
        o.attacking = -1;
        if (sprint) {
            if (o.sprintFrom < 0)
                o.sprintFrom = o.move;
            o.move = 1;
            o.travelled = 0.0f;
        }
    }
}

void MapScreen::setMove(int move) {
    for (Officer &o : _officers)
        if (o.chosen) {
            o.move = std::clamp(move, 0, 2);
            o.sprintFrom = -1;
            o.travelled = 0.0f;
        }
}

void MapScreen::walk(Officer &o, float seconds) {
    if (o.path.empty() || o.down())
        return;
    const Animation &walking = animation(_team[o.member].bodyModel, kMoving[o.move]);
    // Running, their sequence plays at their Speed's part of 100 and a half
    // more, 1.5 without one (0x4aa063, 0x5e54b0).
    float play = 1.0f;
    if (o.move == 1) {
        play = 1.5f;
        for (const TeamMember::Attribute &a : _team[o.member].attributes)
            if (a.name == "Speed")
                play = float(a.value) / kAttributeWhole + 0.5f;
    }
    const float fps = walking.fps * play;
    float left = seconds;
    while (!o.path.empty() && left > 0.0f) {
        const float dx = o.path.front().first - o.x;
        const float dy = o.path.front().second - o.y;
        const float distance = std::hypot(dx, dy);
        if (distance < kArrived) {
            o.path.erase(o.path.begin());
            continue;
        }
        // Facing the way they go; as far as their walk's frames go in the
        // time, each frame's own movement (0x44a03f), straight along the
        // way.
        const float angle = std::atan2(dy, dx);
        o.direction = ((6 - int(std::lround(angle / (3.14159265f / 6.0f)))) % kDirections + kDirections) % kDirections;
        const int per = walking.perDirection();
        const float before = walking.frameAt(o.direction, o.travelled);
        float used = left;
        float step = walking.walk(o.direction, o.travelled, left, fps, distance, used);
        if (step < 0.0f) {
            step = std::min(distance, kDefaultWalk * play * left);
            used = step / (kDefaultWalk * play);
        }
        // Through anyone in the way: the move ignores one character meeting
        // another (0x497c60), and an officer's doesn't collide at all, its
        // Tries To Collide off (0x497c0f). The way their direction's frames
        // go (0x5512e0), turned again each update; the last step onto the
        // place itself (inferred).
        float wx = dx / distance;
        float wy = dy / distance;
        if (step < distance)
            walking.cycleWay(o.direction, wx, wy);
        o.x += wx * step;
        o.y += wy * step;
        // The footsteps its frames passed make their noise (the
        // sequence's Trigger, 0x518100).
        if (per > 0 && fps > 0.0f) {
            const int from = int(before);
            const int to = int(before + used * fps);
            for (int f = from + 1; f <= to; ++f)
                for (const Animation::Noise &n : walking.noises)
                    if (n.frame == f % per) {
                        makeNoise(o.x, o.y, footstepNoise(o, n), n.age);
                        // Its sound, where it has one (inferred: by the
                        // ground under it, CGroundTextureFrame's Surface
                        // Type, isn't there; no model has either).
                        if (_mixer && !n.sound.empty())
                            if (auto sound = gameSound(_data, n.sound))
                                _mixer->play(sound, audio::SoundType::kEffects);
                    }
        }
        left -= std::max(used, 1e-6f);
    }
    if (o.path.empty() && o.sprintFrom >= 0) {
        o.move = o.sprintFrom;
        o.sprintFrom = -1;
        o.travelled = 0.0f;
    }
}

void MapScreen::drawLine(Surface &view, float x0, float y0, float x1, float y1, const std::array<uint8_t, 3> &rgb,
                         float opacity) {
    const int steps = int(std::ceil(std::max(std::abs(x1 - x0), std::abs(y1 - y0))));
    for (int k = 0; k <= steps; ++k) {
        const float t = steps > 0 ? float(k) / float(steps) : 0.0f;
        const int x = int(std::lround(x0 + (x1 - x0) * t));
        const int y = int(std::lround(y0 + (y1 - y0) * t));
        if (x < 0 || y < 0 || x >= view.w || y >= view.h)
            continue;
        uint8_t *p = view.row(y) + x * 4;
        for (int c = 0; c < 3; ++c)
            p[c] = uint8_t(float(p[c]) + (float(rgb[size_t(c)]) - float(p[c])) * opacity);
    }
}

bool MapScreen::blockedAt(size_t part, float x, float y, size_t *struck) const {
    const std::vector<std::pair<float, float>> &shape = modelInfo(_map.parts[part].model).footprint;
    if (shape.size() < 3)
        return false;
    return shapeBlockedAt(shape, part, x, y, struck);
}

bool MapScreen::shapeBlockedAt(const std::vector<std::pair<float, float>> &shape, size_t ignore, float x, float y,
                               size_t *struck) const {
    // The part told is the nearest of those met (0x4ef720, 0x4effe0): by
    // its outline's distance from (x, y).
    float nearest = 1e30f;
    bool any = false;
    const auto met = [&](const Wall &w) {
        any = true;
        if (!struck)
            return true;
        float d = 1e30f;
        for (size_t i = 0; i < w.points.size(); ++i) {
            const auto [ax, ay] = w.points[i];
            const auto [bx, by] = w.points[(i + 1) % w.points.size()];
            const float ex = bx - ax;
            const float ey = by - ay;
            const float length = ex * ex + ey * ey;
            const float t = length > 0.0f ? std::clamp(((x - ax) * ex + (y - ay) * ey) / length, 0.0f, 1.0f) : 0.0f;
            d = std::min(d, std::hypot(x - (ax + ex * t), y - (ay + ey * t)));
        }
        if (inside(w.points, x, y))
            d = 0.0f;
        if (d < nearest) {
            nearest = d;
            *struck = w.part;
        }
        return false;
    };
    if (shape.size() < 3) {
        for (const Wall &w : _walls) {
            const PartState &state = _partStates[w.part];
            if (w.part != ignore && state.active && !state.deleted && state.collideable && inside(w.points, x, y) &&
                met(w))
                return true;
        }
        // A particle met is told nothing here: it has no AIs to answer.
        for (const auto &points : _particleWalls)
            if (inside(points, x, y))
                return true;
        return any;
    }
    std::vector<std::pair<float, float>> outline;
    float x0 = 1e9f;
    float y0 = 1e9f;
    float x1 = -1e9f;
    float y1 = -1e9f;
    for (const auto &[px, py] : shape) {
        outline.emplace_back(px + x, py + y);
        x0 = std::min(x0, px + x);
        y0 = std::min(y0, py + y);
        x1 = std::max(x1, px + x);
        y1 = std::max(y1, py + y);
    }
    for (const Wall &w : _walls) {
        const PartState &state = _partStates[w.part];
        if (w.part == ignore || !state.active || state.deleted || !state.collideable || w.x1 < x0 || w.x0 > x1 ||
            w.y1 < y0 || w.y0 > y1)
            continue;
        if (meet(outline, w.points) && met(w))
            return true;
    }
    for (const auto &points : _particleWalls)
        if (meet(outline, points))
            return true;
    return any;
}

bool MapScreen::spotFree(size_t officer, size_t part, size_t before) const {
    // Free if the officer's shape there meets nothing that collides, the
    // officers standing here among it (0x4375d0, 0x4f0f80).
    const std::vector<std::pair<float, float>> &shape = modelInfo(_team[_officers[officer].member].bodyModel).footprint;
    const auto outline = [&](float px, float py) {
        std::vector<std::pair<float, float>> out;
        for (const auto &[sx, sy] : shape)
            out.emplace_back(px + sx, py + sy);
        return out;
    };
    float px = 0.0f;
    float py = 0.0f;
    placeOf(part, px, py);
    if (shapeBlockedAt(shape, part, px, py))
        return false;
    if (shape.size() >= 3)
        for (size_t i = 0; i < std::min(before, _officers.size()); ++i)
            if (i != officer && _officers[i].present && meet(outline(px, py), outline(_officers[i].x, _officers[i].y)))
                return false;
    return true;
}

void MapScreen::arrivedAt(size_t officer, size_t part) {
    if (officer >= _officers.size() || part >= _map.parts.size())
        return;
    const MapPart &p = _map.parts[part];
    if (p.setsFacing)
        _officers[officer].direction = int(std::lround(p.facing / 30.0f)) % kDirections;
    for (const TextObject *ai : p.activities)
        if (ai->className == "CSpawnPointAI")
            runAction(ai->object("Spawn Action"), int(officer), int(part));
}

bool MapScreen::arrivalPlace(size_t officer, const std::string &location, float &x, float &y, size_t *at) const {
    const auto put = [&](size_t part) {
        placeOf(part, x, y);
        if (at)
            *at = part;
        return true;
    };
    const auto free = [&](size_t part) { return spotFree(officer, part); };
    const auto named = [&](const std::string &name) -> const std::vector<size_t> * {
        const auto it = _byName.find(text::toLower(name));
        return it == _byName.end() || it->second.empty() ? nullptr : &it->second;
    };
    // The first free of "<name> 1" to "<name> 5" (0x5bc160).
    const auto numbered = [&](const std::string &name) {
        for (int n = 1; n <= 5; ++n)
            if (const std::vector<size_t> *parts = named(name + " " + std::to_string(n)))
                if (free(parts->front()))
                    return put(parts->front());
        return false;
    };
    // The name whole, commas and all: "space1,space2,space3,space4" is no
    // part's, so falls to the spawn points (0x56a910).
    if (!location.empty()) {
        if (const std::vector<size_t> *parts = named(location))
            return put(parts->front());
        if (numbered(location))
            return true;
    }
    const std::string name = _team[_officers[officer].member].name();
    if (const std::vector<size_t> *parts = named(name + " Spawn Point"))
        return put(parts->front());
    return numbered(name) || numbered("Away Team Spawn Point");
}

std::vector<std::pair<float, float>> MapScreen::route(float x0, float y0, float x1, float y1, int officer, int enemy,
                                                      bool straight) const {
    // Planned as the move starts, round where the characters stand then,
    // and not again (0x4492c0): its path collide checker makes a line
    // through one cost five times as much, and one through anything else
    // in the way not taken (0x438d90); here the doors, the waypoints
    // already keeping off the rest (inferred).
    // It plans first with a plain checker, every line clear of what's fixed
    // costing 1 (0x6523b8, 0x435d20), then with its own. With no waypoint
    // near either end (0x52e8a4), or no way by either checker, the walker
    // stays where it is and the move fails (0x44960a, 0x4495ef). Here it
    // goes straight there instead: the test of the straight line before
    // the search (0x52d9d0), which may let it, isn't traced.
    if (_wayPoints.points.empty() || !_wayPoints.reaches(x0, y0) || !_wayPoints.reaches(x1, y1))
        return {{x1, y1}};
    // Each character standing, by its outline (its body's or its model's
    // Bounds Poly) where it stands.
    struct Other {
        float x;
        float y;
        std::vector<std::pair<float, float>> outline;
    };
    const auto outlineAt = [](const std::vector<std::pair<float, float>> &shape, float x, float y) {
        std::vector<std::pair<float, float>> out;
        for (const auto &[px, py] : shape)
            out.emplace_back(px + x, py + y);
        return out;
    };
    std::vector<Other> others;
    for (size_t i = 0; i < _officers.size(); ++i)
        if (int(i) != officer && _officers[i].present && _officers[i].alive())
            others.push_back(
                {_officers[i].x, _officers[i].y,
                 outlineAt(modelInfo(_team[_officers[i].member].bodyModel).footprint, _officers[i].x, _officers[i].y)});
    for (size_t i = 0; i < _enemies.size(); ++i)
        if (int(i) != enemy && _enemies[i].alive() && shown(_enemies[i].part))
            others.push_back(
                {_enemies[i].x, _enemies[i].y,
                 outlineAt(modelInfo(_map.parts[_enemies[i].part].model).footprint, _enemies[i].x, _enemies[i].y)});
    const std::vector<std::pair<float, float>> &shape =
        officer >= 0 ? modelInfo(_team[_officers[size_t(officer)].member].bodyModel).footprint
        : enemy >= 0 ? modelInfo(_map.parts[_enemies[size_t(enemy)].part].model).footprint
                     : modelInfo("").footprint;
    // The closed doors in the way: a line through one isn't taken, but
    // through one not locked that answers to this kind of walker, its
    // Triggered By Players or Enemies (0x48e070: asked as the way's
    // planned, it lets them by, and is opened as they come).
    std::vector<const std::vector<std::pair<float, float>> *> doors;
    for (const Wall &w : _walls) {
        const auto door = _doors.find(w.part);
        const PartState &state = _partStates[w.part];
        if (door == _doors.end() || !state.active || state.deleted || !state.collideable)
            continue;
        const Door &d = door->second;
        if (!d.locked && ((officer >= 0 && d.byPlayers) || (enemy >= 0 && d.byEnemies)))
            continue;
        doors.push_back(&w.points);
    }
    const auto through = [](const std::vector<std::pair<float, float>> &outline, float ax, float ay, float bx,
                            float by) {
        if (inside(outline, ax, ay) || inside(outline, bx, by))
            return true;
        const auto side = [](float px, float py, float qx, float qy, float rx, float ry) {
            return (qx - px) * (ry - py) - (qy - py) * (rx - px);
        };
        for (size_t k = 0; k < outline.size(); ++k) {
            const auto [cx, cy] = outline[k];
            const auto [dx, dy] = outline[(k + 1) % outline.size()];
            if ((side(ax, ay, bx, by, cx, cy) > 0.0f) != (side(ax, ay, bx, by, dx, dy) > 0.0f) &&
                (side(cx, cy, dx, dy, ax, ay) > 0.0f) != (side(cx, cy, dx, dy, bx, by) > 0.0f))
                return true;
        }
        return false;
    };
    const auto factor = [&](float ax, float ay, float bx, float by) {
        for (const auto *outline : doors)
            if (through(*outline, ax, ay, bx, by))
                return 0.0f;
        // The walker's outline swept along the line meeting a character's.
        const std::vector<std::pair<float, float>> sweep =
            shape.size() >= 3 ? swept(shape, ax, ay, bx, by) : std::vector<std::pair<float, float>>{};
        const float dx = bx - ax;
        const float dy = (by - ay) / ParticleSystem::kYToX;
        const float length = dx * dx + dy * dy;
        for (const Other &o : others) {
            if (sweep.size() >= 3 && o.outline.size() >= 3) {
                if (meet(sweep, o.outline))
                    return kThroughCharacter;
                continue;
            }
            // Without outlines: how near it comes to the line, on the
            // ground unforeshortened.
            const float cx = o.x;
            const float cy = o.y;
            const float px = cx - ax;
            const float py = (cy - ay) / ParticleSystem::kYToX;
            const float t = length > 0.0f ? std::clamp((px * dx + py * dy) / length, 0.0f, 1.0f) : 0.0f;
            if (std::hypot(px - t * dx, py - t * dy) < kCharacterReach)
                return kThroughCharacter;
        }
        return 1.0f;
    };
    std::vector<std::pair<float, float>> way = _wayPoints.path(x0, y0, x1, y1, factor);
    if (way.empty() && straight)
        return {{x1, y1}};
    return way;
}

void MapScreen::showDialog(const std::string &script, const std::string &line, const std::string &speaker,
                           const std::string &voicer) {
    _dialogText.clear();
    _dialogTyped = 0.0f;
    std::vector<uint8_t> bytes;
    if (!_data.read("Levels/" + script + ".RDS", bytes)) {
        const RdsScript rds = readRdsScript(std::string(bytes.begin(), bytes.end()));
        if (const std::string *text = rds.find(line))
            _dialogText = *text;
    }
    _dialogSpeaker = speaker;
    _dialogIcon = cachePicture(_data, "Character/Character Icons/" + speaker);
    if (_mixer && _dialogVoice != audio::kNoSound)
        _mixer->stop(_dialogVoice);
    _dialogVoice = audio::kNoSound;
    // Shown while its voice-over plays, or for as long as it would
    // (0x4362f1), and a moment after; its time stands still while the
    // voice plays or the game's paused (0x435f54).
    const auto voice = voiceOver(_data, line, voicer);
    _dialogLine = line;
    _dialogVoicer = voicer;
    _dialogLeft = kDialogAfter;
    if (voice && voice->rate > 0 && voice->channels > 0) {
        const float length = float(voice->samples.size()) / float(voice->rate * voice->channels);
        if (_options.playVoiceovers && _mixer && !_following)
            _dialogVoice = _mixer->play(voice, audio::SoundType::kSpeech);
        else
            _dialogLeft += length;
    } else {
        _dialogLeft = kDialogWithoutVoice;
    }
    spoke(line, true, voicer);
}

void MapScreen::spoke(const std::string &name, bool dialog, const std::string &voicer) {
    ++_spoken;
    _speeches.push_back({name, dialog, voicer});
    if (_speeches.size() > kSpeechKept)
        _speeches.erase(_speeches.begin());
}

void MapScreen::speak(const Speech &speech) {
    if (!_mixer || !_options.playVoiceovers)
        return;
    if (!speech.dialog && !speech.voicer.empty()) {
        std::vector<uint8_t> bytes;
        auto sound = std::make_shared<audio::Sound>();
        if (!_data.read(speech.name, bytes) && !audio::decodeSound(bytes, *sound))
            _mixer->play(sound, audio::SoundType::kSpeech);
        return;
    }
    if (!speech.dialog) {
        if (auto sound = gameSound(_data, speech.name))
            _mixer->play(sound, audio::SoundType::kEffects);
        return;
    }
    if (_dialogVoice != audio::kNoSound)
        _mixer->stop(_dialogVoice);
    _dialogVoice = audio::kNoSound;
    _dialogLine = speech.name;
    _dialogVoicer = speech.voicer;
    if (auto voice = voiceOver(_data, speech.name, speech.voicer))
        _dialogVoice = _mixer->play(voice, audio::SoundType::kSpeech);
}

std::vector<std::string> MapScreen::ownLines(size_t officer, const std::string &set) const {
    const std::string folder =
        normalizeArchiveName("Character/Sounds/" + _team[_officers[officer].member].name() + "/" + set + "/");
    std::vector<std::string> lines;
    for (const std::string &file : _data.list()) {
        const std::string key = normalizeArchiveName(file);
        if (key.starts_with(folder) && key.find('/', folder.size()) == std::string::npos)
            lines.push_back(file);
    }
    return lines;
}

audio::SoundHandle MapScreen::playOwnLine(const std::string &file) {
    std::vector<uint8_t> bytes;
    auto sound = std::make_shared<audio::Sound>();
    if (!_mixer || !_options.playVoiceovers || _data.read(file, bytes) || audio::decodeSound(bytes, *sound))
        return audio::kNoSound;
    return _mixer->play(sound, audio::SoundType::kSpeech);
}

std::string MapScreen::pickOwnLine(size_t officer, const std::string &set) {
    // Picked from the list of what's in the folder (0x56e640, 0x56e670),
    // by a generator of the program's own (0x54c120); here the map's.
    const std::vector<std::string> lines = ownLines(officer, set);
    if (lines.empty())
        return {};
    _random = _random * 1103515245u + 12345u;
    return lines[size_t(_random >> 16) % lines.size()];
}

audio::SoundHandle MapScreen::sayOwnLine(size_t officer, const std::string &set, bool relayed) {
    const std::string file = pickOwnLine(officer, set);
    if (file.empty())
        return audio::kNoSound;
    if (relayed)
        spoke(file, false, _team[_officers[officer].member].name());
    return playOwnLine(file);
}

void MapScreen::tellChooser(size_t officer, const std::string &file, const std::string &written) {
    // Only the first player who has the officer chosen hears it, nobody if
    // none has (0x5b8d30, 0x57c5d0, 0x57ce00).
    const int chooser = chooserOf(officer);
    if (chooser < 0 || _following || file.empty())
        return;
    const TeamMember &member = _team[_officers[officer].member];
    if (chooser != _localPlayer) {
        spoke(file, false, member.name());
        return;
    }
    if (_options.playVoiceovers) {
        (void)playOwnLine(file);
        return;
    }
    // Without voice-overs, the line of that name in the script named
    // after them, with their head, as long as the recording would play
    // (0x4814d2, 0x481072); none of the game's scripts has one.
    std::vector<uint8_t> bytes;
    if (_data.read("Levels/" + member.name() + ".RDS", bytes) ||
        !readRdsScript(std::string(bytes.begin(), bytes.end())).find(written))
        return;
    showDialog(member.name(), written, member.headIcon);
    auto sound = std::make_shared<audio::Sound>();
    if (!_data.read(file, bytes) && !audio::decodeSound(bytes, *sound) && sound->rate > 0 && sound->channels > 0)
        _dialogLeft = kDialogAfter + float(sound->samples.size()) / float(sound->rate * sound->channels);
}

void MapScreen::resumeVoice(float at) {
    // Reluva's own, as the original's saves name no voice-over playing
    // (CStarTrekSaveData's Info String, Info Icon and Info Time only,
    // 0x5b3c96); the joined copy's voices are the host's.
    if (at < 0.0f || _following)
        return;
    const auto voice = voiceOver(_data, _dialogLine, _dialogVoicer);
    if (!voice || voice->rate <= 0 || voice->channels <= 0)
        return;
    const float length = float(voice->samples.size()) / float(voice->rate * voice->channels);
    if (at >= length)
        return;
    if (_options.playVoiceovers && _mixer) {
        _dialogVoice = _mixer->play(voice, audio::SoundType::kSpeech);
        _mixer->seek(_dialogVoice, double(at) * voice->rate);
    } else {
        _dialogLeft += length - at;
    }
}

void MapScreen::playDelayed(float seconds) {
    for (size_t i = 0; i < _delayed.size();) {
        _delayed[i].left -= seconds;
        if (_delayed[i].left <= 0.0f) {
            const Delayed d = _delayed[i];
            _delayed.erase(_delayed.begin() + ptrdiff_t(i));
            runAction(d.action, d.instigator, d.trigger);
        } else {
            ++i;
        }
    }
}

void MapScreen::playScripts(float seconds) {
    if (_scripts.empty())
        return;
    const CameraScript &s = _scripts.front();
    if (!_scriptBegun && !s.map.empty()) {
        // A step naming a map shows it, and pans there (0x477575,
        // 0x4775c6): the script goes on on that map.
        _scriptMove = std::exchange(_scripts, {});
        return;
    }
    if (!_scriptBegun) {
        // From where the view is to the part named (0x477560).
        _scriptBegun = true;
        _scriptWaiting = false;
        _panTime = 0.0f;
        _panStartX = _cameraX;
        _panStartY = _cameraY;
        _panDirX = 0.0f;
        _panDirY = 0.0f;
        _panDistance = 0.0f;
        // By name as triggers find theirs, case aside: Mission 02's opening
        // pans to "home", its part named "Home" (0x410dd0, 0x5dfea0).
        const std::vector<size_t> where = partsNamed(s.where);
        if (!where.empty()) {
            const auto [px, py] = partMiddle(where.front());
            _panDirX = px - _cameraX;
            _panDirY = py - _cameraY;
            _panDistance = std::hypot(_panDirX, _panDirY);
            if (_panDistance > 0.0f) {
                _panDirX /= _panDistance;
                _panDirY /= _panDistance;
            }
        }
    }
    if (!_scriptWaiting) {
        // Eased in and out over Time To Pan; there at once without Pan To
        // Position (0x4776f7).
        _panTime = std::min(_panTime + seconds, s.timeToPan);
        const float t = s.timeToPan > 0.0f && s.panToPosition ? _panTime / s.timeToPan : 1.0f;
        const float eased = (1.0f - std::cos(t * 3.14159265f)) / 2.0f;
        moveCamera(_panStartX + _panDirX * _panDistance * eased, _panStartY + _panDirY * _panDistance * eased);
        if (_panTime >= s.timeToPan) {
            _scriptWaiting = true;
            _waitLeft = s.timeToWait;
            const TextObject *action = s.action;
            runAction(action, s.instigator, s.trigger); // may add scripts: `s` isn't used after
        }
        return;
    }
    _waitLeft -= seconds;
    if (_waitLeft <= 0.0f) {
        _scripts.erase(_scripts.begin());
        _scriptBegun = false;
    }
}

std::vector<CameraScript> MapScreen::takeScriptMove(std::string &map) {
    map = _scriptMove.empty() ? std::string() : _scriptMove.front().map;
    return std::exchange(_scriptMove, {});
}

void MapScreen::playScriptsFirst(std::vector<CameraScript> steps) {
    if (steps.empty())
        return;
    steps.front().map.clear();
    // An officer is the same one on every map; a part or an enemy is the
    // other map's, and isn't here.
    for (CameraScript &step : steps) {
        step.trigger = -1;
        if (step.instigator < 0)
            step.instigator = kNobody;
    }
    _scripts.insert(_scripts.begin(), steps.begin(), steps.end());
    _scriptBegun = false;
}

bool MapScreen::skipScript() {
    // A screenplay in the slot is done with, every line of it: the info
    // line cleared and its Finished Action run (0x5bff89, 0x446a50).
    if (_screenPlay.play) {
        _dialogText.clear();
        if (_mixer && _dialogVoice != audio::kNoSound)
            _mixer->stop(_dialogVoice);
        _dialogVoice = audio::kNoSound;
        endScreenPlay();
        return true;
    }
    // The camera script playing goes to its last step: the view to its
    // place at once and its Destination Action run, those before it passed
    // over, and the script's done (0x5bff89, 0x478280, 0x4782d0). A script
    // that action adds plays as ever.
    const auto last = std::find_if(_scripts.begin(), _scripts.end(), [](const CameraScript &s) { return s.last; });
    if (last == _scripts.end())
        return false;
    CameraScript step = *last;
    // Already playing, it isn't begun again, and its action, once run, isn't
    // run again (0x478280). Those passed over run nothing: one that would
    // have beamed the team in leaves them hidden, only the transporter's
    // effect showing them (0x5797b0, 0x583984).
    const bool playing = last == _scripts.begin() && _scriptBegun;
    const bool acted = playing && _scriptWaiting;
    _scripts.erase(_scripts.begin(), last + 1);
    _scriptBegun = false;
    _scriptWaiting = false;
    // Each player's info line cleared (0x5c9d80, nothing sent to show).
    _dialogText.clear();
    if (acted)
        return true;
    // One naming another map plays there, at once (0x477560, begun as the
    // skip starts it).
    if (!step.map.empty() && !playing) {
        step.timeToPan = 0.0f;
        step.panToPosition = false;
        step.timeToWait = 0.0f;
        _scriptMove = {step};
        return true;
    }
    const std::vector<size_t> where = partsNamed(step.where);
    if (!where.empty()) {
        const auto [px, py] = partMiddle(where.front());
        moveCamera(px, py);
    }
    runAction(step.action, step.instigator, step.trigger);
    return true;
}

void MapScreen::update(uint64_t now) {
    const float seconds = float(now - std::min(now, _last)) / 1000.0f;
    _last = now;
    _itemTitle = std::max(0.0f, _itemTitle - seconds);
    // The water moves by the game's own clock, whatever's held or paused
    // (0x5f545e, moved on each frame step at 0x4d54b9).
    _waterTime += seconds;
    // Its First Load Action as it first goes on, after its team's spawn
    // points have run theirs: Mission 06's Bridge spawns the team, sends
    // three to the transporter deck, then leaves Marcus Refelian alone on
    // the team (inferred: where the program runs it wasn't found).
    if (!_firstLoaded) {
        _firstLoaded = true;
        if (_map.object)
            runAction(_map.object->object("First Load Action"));
    }
    // Every window over the map holds the game still, its time too: each
    // is counted on the program's holds as it's made and let go as it
    // closes (0x5b9de1, 0x5b9f0e; 0x5b597f).
    if (held())
        return;
    // The dialog's typed out while the map takes input, time stopped or
    // not (0x5b59a8); and it goes once its time's out, held only under a
    // window (0x435f54).
    _dialogTyped += seconds * kDialogTypeSpeed;
    if (!_dialogText.empty()) {
        const bool speaking = _mixer && _dialogVoice != audio::kNoSound && _mixer->isPlaying(_dialogVoice);
        if (!speaking) {
            _dialogLeft -= seconds;
            if (_dialogLeft <= 0.0f)
                _dialogText.clear();
        }
    }
    // A screenplay goes on with time stopped: its own hold stops it
    // (0x5bff0c).
    playScreenPlay(seconds);
    // Time stopped, the view can still be moved (inferred). A camera
    // script with Pause Game holds the game as the pause button does
    // (0x47822b, 0x5beeb0) and lets it go as it ends (0x4780ee, 0x5bef00),
    // playing on meanwhile: Mission 16's clock stands through Brexen's
    // speech in the footage.
    if (timeStopped()) {
        scroll(seconds);
        if (scriptHoldsGame())
            playScripts(seconds);
        return;
    }
    if (_active)
        _progress->time += seconds;
    // The view scrolls by the keys and the mouse while the camera's scripts
    // play too: nothing in the game's update stops it but an in-game movie
    // (0x5bff1a, 0x5c0139); a script panning sets the view after it each
    // frame (0x47779c), so only its wait leaves it to the player.
    scroll(seconds);
    playDelayed(seconds);
    playScripts(seconds);
    _warpLeft = std::max(0.0f, _warpLeft - seconds);
    // A script whose manager has Pause Actors tells every character on the
    // maps to stop as it starts (a CPauseActorMessage, 0x478246, 0x5ca760)
    // and to go on as it ends (0x4780f5): they neither walk nor act nor
    // shoot meanwhile; one made an enemy since wasn't told (Mission 02's
    // Jurai shoots in the brig's movie). One with Pause Game stops time
    // instead, above.
    const bool held = !_scripts.empty() && _scripts.front().holdsActors;
    for (Officer &o : _officers)
        if (o.held <= 0.0f && !held)
            walk(o, seconds);
    // The triggers see where everyone has got to.
    updateNoises(seconds);
    updateEnemies(seconds, held);
    updateMeld(seconds);
    updateEmitters(seconds);
    if (!held) {
        updateCombat(seconds);
        updateCameras(seconds);
    }
    updateItems(seconds);
    updateCharges(seconds);
    updateDeployed(seconds);
    updateTriggers(seconds);
}

void MapScreen::drawOfficer(Surface &view, const Officer &o, int left, int top, uint64_t now) {
    if (!_teamShown || !o.present)
        return;
    const TeamMember &m = _team[o.member];
    int fought = 0;
    const std::string fighting =
        combatSequence(o.shooting, o.dead, {o.stunned, o.stunTotal, o.stunLength}, fought, m.bodyModel, o.discharge);
    const bool walking = !o.path.empty() && fighting.empty();
    const std::string sequence = !fighting.empty() ? fighting : walking ? kMoving[o.move] : kStanding[o.move];
    const Animation &body = animation(m.bodyModel, sequence);
    const Animation &shadow = animation(m.bodyModel, sequence + " Shadow");
    const Animation &head = animation(m.headModel, sequence);
    // Walking, the frame is how far into the cycle they are; standing, by
    // the time (inferred). The head is drawn over the body, frame for frame
    // (its model's Overlay Model).
    int frame = !fighting.empty() ? fought : int(double(now) * double(body.fps) / 1000.0) % 100000;
    if (walking) {
        if (body.cycleDistance(o.direction) > 0.0f)
            frame = int(body.frameAt(o.direction, o.travelled));
    }
    const int x = int(std::lround(o.x)) - left;
    const int y = int(std::lround(o.y)) - top;
    // Beaming, as the parts do; once it's done they're left as it ended.
    const float warped = _warpTime > 0.0f ? 1.0f - _warpLeft / _warpTime : 1.0f;
    const float shown =
        _warpTime > 0.0f ? stawayteam::warpShown(_warpTime - _warpLeft, _warpTime, _warpFadeIn, _warpIn) : 1.0f;
    const int opacity = int(std::lround(255.0f * shown * o.opacity));
    // Under the warp's noise, as the parts beamed (0x563f80); stunned,
    // under the Stun Effect's.
    const std::string effect =
        _warpLeft > 0.0f ? _warpEffect
                         : stunNoise(_team[o.member].bodyModel, o.stunEffect, o.stunTotal, o.stunned, o.stunLength);
    const float amount = warpAmount(_warpTime - _warpLeft, _warpTime, _warpFadeIn);
    blitBy(view, shadow.frame(frame, o.direction), x, y, 1.0f, opacity);
    blitBy(view, underWarp(body.frame(frame, o.direction), effect, amount), x, y, 1.0f, opacity);
    blitBy(view, underWarp(head.frame(frame, o.direction), effect, amount), x, y, 1.0f, opacity);
    if (_warpLeft > 0.0f) {
        const Animation &sparkle = animation("Transporter Overlay", "");
        blitBy(view, sparkle.frame(int(warped * float(sparkle.perDirection())), 0), x, y);
    }
}

MapScreen::Choice MapScreen::handleEvent(const Event &ev, audio::Mixer *mixer, uint64_t now) {
    if (_endGame) {
        switch (_endGame->handleEvent(ev, mixer)) {
        case EndGameWindow::Choice::kContinue:
            return Choice::kContinue;
        case EndGameWindow::Choice::kRestart:
            return Choice::kRestart;
        case EndGameWindow::Choice::kEndGame:
            return Choice::kExit;
        case EndGameWindow::Choice::kLoadGame:
            return Choice::kLoadGame;
        default:
            return Choice::kNone;
        }
    }
    if (_objectivesWindow) {
        // The objectives button closes it again, and its key with it
        // (0x476ab4).
        const int i = actionIndex("Display Objectives");
        const bool again = ev.type == EventType::kKeyDown && i >= 0 && !_options.controls.launcherOwned(size_t(i)) &&
                           scanCode(ev) != 0 && _options.controls.binding(size_t(i)).key == scanCode(ev);
        if (again || _objectivesWindow->handleEvent(ev, mixer))
            _objectivesWindow.reset();
        return Choice::kNone;
    }
    if (_escape) {
        switch (_escape->handleEvent(ev, mixer)) {
        case EscapeWindow::Choice::kResume:
            _escape.reset();
            return Choice::kNone;
        case EscapeWindow::Choice::kConfigure:
            return Choice::kConfigure;
        case EscapeWindow::Choice::kSaveGame:
            return Choice::kSaveGame;
        case EscapeWindow::Choice::kLoadGame:
            return Choice::kLoadGame;
        case EscapeWindow::Choice::kRestart:
            return Choice::kBeginAgain;
        case EscapeWindow::Choice::kEndGame:
            return Choice::kExit;
        default:
            return Choice::kNone;
        }
    }
    if (ev.type == EventType::kMouseMove) {
        _mouseX = ev.mouseX;
        _mouseY = ev.mouseY;
    }
    const GameHud::Result hud = _hud->handleEvent(ev, now);
    if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
        _overInterface = hud.used;
        _slotHovered = hud.slot;
    }
    const bool reversed = _options.controls.scheme == 1;
    const auto isMove = [&](MouseButton b) { return b == (reversed ? MouseButton::kRight : MouseButton::kLeft); };
    const auto isAction = [&](MouseButton b) { return b == (reversed ? MouseButton::kLeft : MouseButton::kRight); };
    if (hud.slot >= 0 && ev.type == EventType::kMouseDown && isAction(ev.button)) {
        // The Action Button on an officer's slot acts as on them on the
        // map, with someone chosen: the chosen item used on them, a
        // hypospray healing them (0x5e1f80, 0x5c6640; Mission 15 at 1325).
        const Officer &on = _officers[size_t(hud.slot)];
        if (on.present && _selected >= 0 && _teamShown && _scripts.empty() && !_screenPlay.play)
            issue(Command::actionClick(on.x, on.y));
    } else if (hud.select >= 0 && _scripts.empty() && !_screenPlay.play) {
        // The slots take no clicks while a camera script or screenplay
        // plays (0x5c3820, 0x5e23c8).
        const Officer &on = _officers[size_t(hud.select)];
        const bool shift = (ev.mods & keymod::kShift) != 0;
        const auto chosen =
            std::count_if(_officers.begin(), _officers.end(), [](const Officer &o) { return o.chosen; });
        if (!on.present) {
            // One on another of the mission's maps: chosen, and the view
            // set to their map at their place; with Shift, nothing
            // (0x5c6790, 0x5c6410, 0x5bdfa0).
            if (!shift)
                _switchTo = hud.select;
        } else if (on.chosen && chosen == 1 && !(ev.mods & keymod::kCtrl)) {
            // The one chosen alone: the view moved to them (0x5c6806).
            moveCamera(on.x, on.y);
        } else {
            // Else they're chosen, with Shift added or taken away.
            issue(Command::choose(hud.select, shift));
        }
    }
    if (hud.moveCamera)
        moveCamera(hud.cameraX, hud.cameraY);
    if (hud.cycleMove)
        issue(Command::cycleMove());
    if (hud.selectAll)
        issue(Command::chooseAll());
    if (hud.item >= 0 || hud.noItem) {
        issue(Command::chooseItem(_selected, hud.noItem ? -1 : hud.item));
        _itemTitle = kItemTitleTime;
    }
    if (hud.step != 0)
        issue(Command::stepItem(_selected, hud.step));
    if (hud.toggleSound)
        issue(Command::plain(Command::Kind::kListen));
    if (hud.pause)
        issue(Command::plain(Command::Kind::kPause));
    if (hud.toggleStun)
        issue(Command::plain(Command::Kind::kToggleStun));
    if (hud.toggleCharge)
        issue(Command::plain(Command::Kind::kToggleCharge));
    if (hud.toggleOverload)
        issue(Command::plain(Command::Kind::kToggleOverload));
    if (hud.detonate)
        issue(Command::plain(Command::Kind::kDetonate));
    if (hud.breakMeld)
        issue(Command::plain(Command::Kind::kBreakMeld));
    if (hud.centreMeld && _melded >= 0)
        moveCamera(_enemies[size_t(_melded)].x, _enemies[size_t(_melded)].y);
    if (hud.cancelOrders)
        issue(Command::plain(Command::Kind::kCancelOrders));
    if (hud.vision)
        issue(Command::plain(Command::Kind::kPressVision));
    if (hud.options) {
        _escape = std::make_unique<EscapeWindow>(_data, _rules, 640, 480, _views.size() > 1);
        return Choice::kNone;
    }
    if (hud.objectives)
        _objectivesWindow = std::make_unique<ObjectivesWindow>(_data, _rules, 640, 480);
    // On the map, the mouse's buttons by its scheme (the options' Control
    // Scheme, 0x5bec60): normally the left the Move Button and the right
    // the Action Button, the other way round reversed; the middle, the
    // game's third, does nothing on the map itself, its clicks only
    // cleared (0x5bff32, 0x5c0d9e), but runs what's bound to it, as a key
    // (below). The Move Button chooses a character
    // clicked (Shift: adds or takes them away), or with the vision button
    // choosing, shows an enemy's sight, else sends those chosen there,
    // running with Ctrl (0x5bfba0); dragged, it chooses those in its box
    // (0x5c06dc). The Action Button uses the chosen item on what's clicked
    // or where, or a part's Use, and chooses no one (0x5cb2b0, 0x43d280).
    const auto toMapX = [&](int sx) { return mapX(sx); };
    const auto toMapY = [&](int sy) { return mapY(sy); };
    const bool inView =
        ev.mouseX >= _viewX && ev.mouseY >= _viewY && ev.mouseX < _viewX + _viewW && ev.mouseY < _viewY + _viewH;
    // The clicks are taken while the camera's scripts play, as the scroll
    // is (0x5bfe00); not before the team's beamed in, there to click.
    const bool playing = _teamShown;
    const bool numbersTaken = playing && _scripts.empty() && !_screenPlay.play;
    // The typed characters 1 to 6, the keypad's too, an officer by their
    // place on the bar (0x5c88d3); ! @ # $ % ^, Shift and 1 to 6 on a US
    // layout, the group called back (0x5c891e). One typed with Ctrl held
    // is left alone: the key has kept the group (0x5c8899).
    if (ev.type == EventType::kTextInput && numbersTaken && ev.text[0] != '\0' && ev.text[1] == '\0') {
        constexpr std::string_view kRecall = "!@#$%^";
        const char c = ev.text[0];
        if (c >= '1' && c <= '6' && !_ctrlHeld) {
            const std::vector<int> bar = barOrder();
            const size_t n = size_t(c - '1');
            const int officer = n < bar.size() ? bar[n] : -1;
            if (officer >= 0 && !_officers[size_t(officer)].present)
                _switchTo = officer;
            else
                issue(Command::numberKey(officer));
        } else if (const size_t group = kRecall.find(c); group != std::string_view::npos) {
            issue(Command::recallGroup(int(group)));
        }
    }
    if (!hud.used && playing && inView && ev.type == EventType::kMouseMove && !_pressed)
        hoverAt(toMapX(ev.mouseX), toMapY(ev.mouseY));
    if (!hud.used && playing && inView && ev.type == EventType::kMouseDown &&
        (isMove(ev.button) || isAction(ev.button))) {
        _pressed = true;
        _pressedMove = isMove(ev.button);
        _dragging = false;
        _pressX = ev.mouseX;
        _pressY = ev.mouseY;
    }
    // The wheel by the bindings: Inventory Next down, Prev up.
    if (!hud.used && playing && ev.type == EventType::kMouseWheel && ev.wheelY != 0 && _selected >= 0) {
        const int bit = ev.wheelY < 0 ? 8 : 16;
        const int next = actionIndex("Inventory Next");
        const int prev = actionIndex("Inventory Prev");
        const auto wheel = [&](int i) {
            return i >= 0 && !_options.controls.launcherOwned(size_t(i)) &&
                   (_options.controls.binding(size_t(i)).mouse & bit) != 0;
        };
        if (wheel(next))
            issue(Command::stepItem(_selected, 1));
        else if (wheel(prev))
            issue(Command::stepItem(_selected, -1));
    }
    if (_pressed && ev.type == EventType::kMouseMove &&
        (std::abs(ev.mouseX - _pressX) > kDrag || std::abs(ev.mouseY - _pressY) > kDrag))
        _dragging = true;
    if (_pressed && ev.type == EventType::kMouseUp && (_pressedMove ? isMove(ev.button) : isAction(ev.button))) {
        _pressed = false;
        const bool add = (ev.mods & keymod::kShift) != 0;
        const float px = toMapX(_pressX);
        const float py = toMapY(_pressY);
        if (_dragging && _pressedMove) {
            const BoxMode mode = (ev.mods & keymod::kCtrl) != 0 ? BoxMode::kToggle
                                 : add                          ? BoxMode::kAdd
                                                                : BoxMode::kReplace;
            issue(Command::chooseBox(px, py, toMapX(ev.mouseX), toMapY(ev.mouseY), int(mode)));
        } else if (_pressedMove) {
            issue(Command::moveClick(px, py, add, (ev.mods & keymod::kCtrl) != 0));
        } else {
            issue(Command::actionClick(px, py));
        }
        _dragging = false;
    }
    const bool joystick = ev.type == EventType::kJoyButtonDown || ev.type == EventType::kJoyButtonUp;
    const bool middle = (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) &&
                        ev.button == MouseButton::kMiddle && !hud.used;
    if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp || joystick || middle) {
        const bool down =
            ev.type == EventType::kKeyDown || ev.type == EventType::kJoyButtonDown || ev.type == EventType::kMouseDown;
        // Esc as the escape button (inferred).
        if (down && !joystick && !middle && ev.key == key::kEscape) {
            _escape = std::make_unique<EscapeWindow>(_data, _rules, 640, 480, _views.size() > 1);
            return Choice::kNone;
        }
        // Ctrl and S, its character 19, the keyboard's settings, even while
        // a camera script plays (0x5c8980).
        if (down && !joystick && !middle && ev.key == 's' && (ev.mods & keymod::kCtrl) && !(ev.mods & keymod::kAlt))
            return Choice::kKeyboard;
        if (!joystick && !middle)
            _ctrlHeld = (ev.mods & keymod::kCtrl) != 0;
        // Ctrl and the key in the top row's place for 1 to 6, whatever the
        // layout types there: the program has a digit for the Windows key
        // only with Ctrl held (0x5fa4e5), the chosen kept as that group
        // (0x5c8899). Not while a camera script plays (0x5c8862).
        const int digit = int(ev.place) - kPlaceOne;
        if (down && !joystick && !middle && (ev.mods & keymod::kCtrl) && !(ev.mods & keymod::kAlt) && digit >= 0 &&
            digit < 6 && numbersTaken)
            issue(Command::storeGroup(digit));
        // The keys bound to each action (the keyboard's settings), or the
        // joystick's button bound to it, "Joystick Button" counted from 1
        // (0x484f00), or the mouse's third, "Mouse Button 3" (bit 4); not
        // those the launcher has.
        const int code = joystick || middle ? 0 : scanCode(ev);
        for (size_t i = 0; i < gameActions().size(); ++i) {
            if (_options.controls.launcherOwned(i))
                continue;
            const Binding &b = _options.controls.binding(i);
            const bool bound = middle     ? (b.mouse & kMiddleButtonBit) != 0
                               : joystick ? (unsigned(b.joystick) & (1u << unsigned(ev.joyButton & 31))) != 0
                                          : code != 0 && b.key == code;
            if (bound && act(i, down, ev.mods))
                return Choice::kNone;
        }
    }
    return Choice::kNone;
}

void MapScreen::letGo() {
    _left = _right = _up = _down = false;
    holdZoom(1, false);
    holdZoom(-1, false);
    _pressed = _dragging = false;
    _ctrlHeld = false;
}

void MapScreen::handleAction(size_t action, bool down, uint16_t mods) {
    // A let go is always taken, to end what's held: a scroll, a zoom.
    if (!down) {
        (void)act(action, false, mods);
        return;
    }
    if (_endGame || _escape)
        return;
    if (_objectivesWindow) {
        if (gameActions()[action].name == std::string_view("Display Objectives"))
            _objectivesWindow.reset();
        return;
    }
    (void)act(action, true, mods);
}

bool MapScreen::act(size_t action, bool down, uint16_t mods) {
    const std::string_view name = gameActions()[action].name;
    const bool playing = _teamShown;
    if (name == "Scroll Map Left")
        _left = down;
    if (name == "Scroll Map Right")
        _right = down;
    if (name == "Scroll Map Up")
        _up = down;
    if (name == "Scroll Map Down")
        _down = down;
    // Zoom In and Out while held, Reset as pressed (0x5bf25c).
    if (name == "Zoom In")
        holdZoom(1, down);
    if (name == "Zoom Out")
        holdZoom(-1, down);
    if (!down)
        return false;
    if (name == "Zoom Reset")
        holdZoom(0, true);
    if (name == "Walk")
        issue(Command::setMove(0));
    if (name == "Run")
        issue(Command::setMove(1));
    if (name == "Crouch")
        issue(Command::setMove(2));
    if (name == "Select Entire Team" && playing)
        issue(Command::chooseAll());
    // Pause stops time or starts it again; Cancel Orders presses its
    // button (0x476c75); Toggle Vision Cones presses the vision button,
    // from choosing to off (0x476c01); Cycle Vision Cones goes on to the
    // next enemy, back to the one before with either Shift held
    // (0x5bf303).
    if (name == "Pause")
        issue(Command::plain(Command::Kind::kPause));
    if (name == "Cancel Orders")
        issue(Command::plain(Command::Kind::kCancelOrders));
    if (name == "Toggle Vision Cones")
        issue(Command::plain(Command::Kind::kVisionKey));
    if (name == "Cycle Vision Cones")
        issue(Command::cycleVision((mods & keymod::kShift) != 0));
    // Display Objectives presses the objectives button (0x476c90).
    if (name == "Display Objectives" && playing) {
        _objectivesWindow = std::make_unique<ObjectivesWindow>(_data, _rules, 640, 480);
        return true;
    }
    // Skip In-game Movie goes to the host as a message (0x5bf1ac).
    if (name == "Skip In-game Movie")
        issue(Command::plain(Command::Kind::kSkip));
    // Toggle Sound Cones presses the sound button (0x476c3f).
    if (name == "Toggle Sound Cones")
        issue(Command::plain(Command::Kind::kListen));
    // Inventory Next and Prev go along the chosen officer's items; an
    // item's own key chooses it (Command::kItemKey).
    if (_selected >= 0 && (name == "Inventory Next" || name == "Inventory Prev"))
        issue(Command::stepItem(_selected, name == "Inventory Next" ? 1 : -1));
    // Toggle Minimap presses the info bar's open button (0x4dee47).
    if (name == "Toggle Minimap")
        _hud->toggleInfoBar();
    for (const auto &[key, item] : itemKeys())
        if (name == key)
            issue(Command::itemKey(item));
    if (name == "Cycle Movement")
        issue(Command::cycleMove());
    return false;
}

void MapScreen::issue(const Command &command) {
    Command c = command;
    c.player = _localPlayer;
    if (_commandSink)
        _commandSink(c);
    else
        apply(c);
}

void MapScreen::setPlayers(int count, int local) {
    putInPlace(_localPlayer);
    _views.resize(size_t(std::max(1, count)));
    _groups.resize(_views.size() * kGroups);
    _localPlayer = std::clamp(local, 0, int(_views.size()) - 1);
    putInPlace(_localPlayer);
}

void MapScreen::putInPlace(int player) {
    if (_views.empty())
        _views.resize(1);
    if (player < 0 || size_t(player) >= _views.size())
        return;
    keepView();
    takeView(player);
}

void MapScreen::keepView() {
    if (_views.empty())
        _views.resize(1);
    PlayerView &out = _views[size_t(_inPlace)];
    out.chosen.assign(_officers.size(), false);
    for (size_t i = 0; i < _officers.size(); ++i)
        out.chosen[i] = _officers[i].chosen;
    out.selected = _selected;
    out.meldChosen = _meldChosen;
    out.vision = _vision;
    out.visionEnemy = _visionEnemy;
    out.listening = _listening;
}

void MapScreen::takeView(int player) {
    const PlayerView &in = _views[size_t(player)];
    // One who's fallen or gone meanwhile is no longer chosen, as they'd
    // have been taken off the choice had it been in place.
    for (size_t i = 0; i < _officers.size(); ++i)
        _officers[i].chosen = i < in.chosen.size() && in.chosen[i] && _officers[i].alive() && _officers[i].present;
    _selected = in.selected >= 0 && size_t(in.selected) < _officers.size() && _officers[size_t(in.selected)].chosen
                    ? in.selected
                    : -1;
    for (size_t i = 0; i < _officers.size() && _selected < 0; ++i)
        if (_officers[i].chosen)
            _selected = int(i);
    _meldChosen = in.meldChosen;
    _vision = in.vision;
    _visionEnemy = in.visionEnemy;
    _listening = in.listening;
    _inPlace = player;
}

bool MapScreen::apply(const Command &c) {
    // A command runs for whoever made it: the host runs each player's
    // with them as the current player (0x4fa9d0), their own chosen
    // officers and vision theirs.
    const int was = _inPlace;
    if (c.player != _inPlace && c.player >= 0 && size_t(c.player) < std::max<size_t>(_views.size(), 1))
        putInPlace(c.player);
    const bool done = applyHere(c);
    if (_inPlace != was)
        putInPlace(was);
    return done;
}

bool MapScreen::applyAgain(const Command &c) {
    audio::Mixer *mixer = std::exchange(_mixer, nullptr);
    const bool done = apply(c);
    _mixer = mixer;
    return done;
}

bool MapScreen::applyHere(const Command &c) {
    using Kind = Command::Kind;
    switch (c.kind) {
    case Kind::kMoveClick:
        // The Move Button: the melded enemy clicked chooses them; else an
        // officer, chosen (Shift adding or taking away); else with the
        // vision button choosing, an enemy's sight shown; else those
        // chosen sent there, running with Ctrl (0x5bfba0).
        if (_melded >= 0 && enemyAt(c.x, c.y) == _melded && !_meldChosen)
            chooseMelded();
        else if (const int officer = officerAt(c.x, c.y); officer >= 0)
            chooseSaying(officer, c.a != 0, c.player);
        else if (const int seen = enemyAt(c.x, c.y); _vision == 1 && seen >= 0) {
            _visionEnemy = seen;
            _vision = 2;
        } else if (const int camera = cameraAt(c.x, c.y); _vision == 1 && camera >= 0) {
            // A camera's sight too: the program's watches any character's
            // (CSkeletonBaseAI's, 0x5b6d3c).
            _visionEnemy = kWatchedCamera - camera;
            _vision = 2;
        } else if (_meldChosen)
            orderMelded(c.x, c.y);
        else
            order(c.x, c.y, c.b != 0);
        return true;
    case Kind::kActionClick:
        // The Action Button: the chosen item used there, else the part's
        // process, else the enemy there attacked (0x5cb2b0, 0x43d280).
        if (useItem(c.x, c.y) || startProcess(c.x, c.y))
            return true;
        if (const int enemy = enemyAt(c.x, c.y); enemy >= 0) {
            attack(enemy);
            return true;
        }
        return false;
    case Kind::kChoose:
        chooseSaying(c.a, c.b != 0, c.player);
        return true;
    case Kind::kChooseAll:
        chooseAll();
        return true;
    case Kind::kChooseBox:
        chooseIn(c.x, c.y, c.x2, c.y2, BoxMode(c.a));
        return true;
    case Kind::kChooseMelded:
        chooseMelded();
        return true;
    case Kind::kOrder:
        order(c.x, c.y, c.a != 0);
        return true;
    case Kind::kOrderMelded:
        orderMelded(c.x, c.y);
        return true;
    case Kind::kAttack:
        attack(c.a);
        return true;
    case Kind::kUseItem:
        return useItem(c.x, c.y);
    case Kind::kSetMove:
        setMove(c.a);
        return true;
    case Kind::kCycleMove:
        // The move button goes round its states, crouching, walking,
        // running (0x51a600, 0x4764e5).
        if (_selected < 0)
            return false;
        setMove((_officers[size_t(_selected)].move + 1) % 3);
        return true;
    case Kind::kChooseItem:
        chooseItem(c.a, c.b);
        return true;
    case Kind::kStepItem:
        stepItem(c.a, c.b);
        return true;
    case Kind::kItemKey: {
        // An item's own key chooses its row's item, or the one overriding
        // it that's been discovered, along the Overridden By (0x5bf2a6,
        // 0x5b7c90), for the officers chosen who have it.
        const std::string held = heldAs(_items, c.text, _progress->discovered);
        if (held.empty())
            return false;
        for (size_t i = 0; i < _officers.size(); ++i)
            if (_officers[i].chosen)
                for (size_t k = 0; k < _officers[i].items.size(); ++k)
                    if (_officers[i].items[k].name == held) {
                        chooseItem(int(i), int(k));
                        break;
                    }
        return true;
    }
    case Kind::kToggleStun:
        toggleStun();
        return true;
    case Kind::kToggleCharge:
        toggleCharge();
        return true;
    case Kind::kToggleOverload:
        toggleOverload();
        return true;
    case Kind::kDetonate:
        detonate();
        return true;
    case Kind::kBreakMeld:
        breakMeld();
        return true;
    case Kind::kCancelOrders:
        cancelOrders();
        return true;
    case Kind::kPressVision:
        pressVision();
        return true;
    case Kind::kVisionKey:
        // Toggle Vision Cones presses the vision button, from choosing to
        // off (0x476c01).
        if (_vision == 1)
            _vision = 2;
        pressVision();
        return true;
    case Kind::kCycleVision:
        cycleVision(c.a != 0);
        return true;
    case Kind::kPause:
        _paused = !_paused;
        return true;
    case Kind::kListen:
        _listening = !_listening;
        return true;
    case Kind::kSkip:
        return skipScript();
    case Kind::kNumberKey:
        return numberKey(c.a, c.player);
    case Kind::kStoreGroup:
        storeGroup(c.a);
        return true;
    case Kind::kRecallGroup:
        return recallGroup(c.a);
    }
    return false;
}

void MapScreen::drawDialog(Surface &screen) {
    if (_dialogText.empty())
        return;
    // At Rules.txt's Dialog Pos: the speaker's icon, and the words wrapped
    // to Dialog Text Width (0x435db6).
    const TextObject *custom = _rules.object("Custom Rules");
    int x = 0;
    int y = 0;
    int ix = 0;
    int iy = 0;
    int tx = 0;
    int ty = 0;
    readPoint(custom, "Dialog Pos", x, y);
    readPoint(custom, "Dialog Icon Pos", ix, iy);
    readPoint(custom, "Dialog Text Pos", tx, ty);
    const int width = custom ? int(custom->integer("Dialog Text Width").value_or(0)) : 0;
    blit16(screen, _dialogBackground, x, y);
    blit16(screen, _dialogIcon, x + ix, y + iy);
    if (_dialogFont.loaded())
        _dialogFont.drawWrapped(screen, x + tx, y + ty, width, _dialogText.substr(0, dialogTyped()),
                                Font::Align::kLeft);
}

void MapScreen::draw(Surface &screen, uint64_t now) {
    update(now);
    _warpedPictures.clear();
    clearScreen(screen);
    // Drawn into a picture of what the view shows, put on the screen at
    // the zoom's scale.
    const int viewW = shownW();
    const int viewH = shownH();
    const int left = int(std::lround(_cameraX)) - viewW / 2;
    const int top = int(std::lround(_cameraY)) - viewH / 2;
    Surface view;
    view.create(viewW, viewH, PixelFormat::kRGBA32);
    for (int cy = std::max(0, top / kCell); cy <= (top + viewH) / kCell; ++cy)
        for (int cx = std::max(0, left / kCell); cx <= (left + viewW) / kCell; ++cx)
            blit16(view, groundCell(cx, cy), cx * kCell - left, cy * kCell - top);
    // The water and the guides laid on the ground, the Trans polygons,
    // while they're active.
    for (size_t i : _warped)
        if (shown(i))
            drawWater(view, left, top, i);
    for (size_t i : _overlays)
        if (shown(i))
            drawTrans(view, left, top, i);
    // The selection's marker on the ground under each officer chosen.
    if (_teamShown)
        for (const Officer &o : _officers)
            if (o.chosen)
                blitBy(view, animation("Interface/Selection", "Idle").at(now), int(std::lround(o.x)) - left,
                       int(std::lround(o.y)) + kMarkerY - top);
    // The mines put down, on the ground under everyone: their Deploy
    // Sequence once as they're put down, then Idle (0x48eb9d), not their
    // model's Default Sequence; set off, its Activate once, its last frame
    // held till it goes (the proximity mine's Enter Action plays it, and
    // its last frame destroys it; the remote mine goes at once).
    for (const Mine &m : _mines) {
        const ModelInfo &info = modelInfo(m.model);
        const auto once = [&](const std::string &sequence, float seconds) -> const Animation::Picture * {
            const Animation &a = animation(m.model, sequence);
            const int frames = a.perDirection();
            if (sequence.empty() || frames <= 0 || a.fps <= 0.0f)
                return nullptr;
            return a.frame(std::min(int(seconds * a.fps), frames - 1), 0);
        };
        const Animation::Picture *p = nullptr;
        if (m.setOff)
            p = once("Activate", info.fuseAfterTrigger - m.fuse);
        else if (const Animation &d = animation(m.model, m.item->deploySequence);
                 !m.item->deploySequence.empty() && d.fps > 0.0f && m.placed * d.fps < float(d.perDirection()))
            p = once(m.item->deploySequence, m.placed);
        if (!p)
            p = animation(m.model, "Idle").at(now);
        blitBy(view, p, int(std::lround(m.x)) - left, int(std::lround(m.y)) - top);
    }
    // The models and the officers among them, back to front: each picture,
    // or each strip of it its sequence's cuts make, by where it stands, its
    // model's Sorting Y and the strip's offset, eight times over, and the
    // layer drawn (0x4915d2); ties below.
    struct Look {
        const Animation *body = nullptr;
        std::string sequence;
        int frame = 0;
        int direction = 0;
        int x = 0; // on the view, where it stands
        int y = 0;
        int lift = 0; // its Rendering Height
        int shown = 255;
        int chained = 0; // which of its sequence's chain this is, the sequence itself 0
    };
    struct Piece {
        float key;
        bool ground = false; // a sequence on the ground's, drawn under all the rest (0x49172a)
        int part;            // or -1 for an officer, -2 for a particle, -3 for a standing polygon
        size_t officer;      // the officer's, or the standing polygon's part
        int clipLeft;
        int clipRight;
        Look look;
        const Animation::Picture *particle = nullptr; // a particle's, at the look's x and y
    };
    std::vector<Piece> order;
    for (size_t i : _standing) {
        const MapPart &p = _map.parts[i];
        if (!shown(i))
            continue;
        if (p.x < float(left - 600) || p.x > float(left + viewW + 600) || p.y < float(top - 600) ||
            p.y > float(top + viewH + 600 + p.renderingHeight))
            continue;
        // Facing its way; an enemy where its AI has taken it, walking or
        // standing.
        const auto enemy = _enemyOfPart.find(i);
        const Enemy *e = enemy != _enemyOfPart.end() ? &_enemies[enemy->second] : nullptr;
        Look look;
        look.sequence = p.sequence.empty() ? "Idle" : p.sequence;
        if (e && (look.sequence == "Idle" || look.sequence == "Walk"))
            look.sequence = e->walking ? (e->running ? "Run" : "Walk") : "Idle";
        int fought = 0;
        const std::string fighting =
            e ? combatSequence(e->shooting, e->dead, {e->stunned, e->stunTotal, e->stunLength}, fought, p.model) : "";
        if (!fighting.empty())
            look.sequence = fighting;
        if (e && !e->onceSequence.empty())
            look.sequence = e->onceSequence;
        const Animation &body = animation(p.model, look.sequence);
        look.body = &body;
        look.direction = body.direction(e ? e->angle : p.angle);
        look.frame = !fighting.empty() ? fought : int(double(now) * double(body.fps) / 1000.0) % 100000;
        if (const auto stop = _stoppedAt.find(i); stop != _stoppedAt.end() && fighting.empty())
            look.frame = std::min(look.frame, stop->second);
        // Something put down plays its sequence from its first frame, once
        // through if it's to stop.
        for (const Deployed &d : _deployed)
            if (d.part == i) {
                look.frame = int(d.time * body.fps);
                if (d.once)
                    look.frame = std::min(look.frame, std::max(0, body.perDirection() - 1));
            }
        if (e && !e->onceSequence.empty())
            look.frame = std::min(int(e->onceTime * body.fps), std::max(0, body.perDirection() - 1));
        if (e && e->walking && fighting.empty()) {
            if (body.cycleDistance(look.direction) > 0.0f)
                look.frame = int(body.frameAt(look.direction, e->travelled));
        }
        const float standY = e ? e->y : p.y;
        look.x = int(std::lround(e ? e->x : p.x)) - left;
        look.y = int(std::lround(standY)) - top;
        look.lift = p.renderingHeight;
        // Beamed in or away, it fades (inferred).
        look.shown = int(std::lround(255.0f * warpShown(i) * deathShown(i)));
        const float sortY = standY + float(modelInfo(p.model).sortingY);
        // The sequence, then those its chain goes on to (its shadow, or the
        // Turbo Lift's other three pieces and theirs), each the next one
        // further on in its key, so drawn after those before it where
        // they'd tie (0x491776, 0x4915d2). An animated sequence's chain
        // keeps frame for frame with it; a still one's goes by its own
        // clock (inferred). One coming back round is drawn once round (none
        // of the game's do).
        std::string name = look.sequence;
        std::vector<std::string> seen;
        for (int chained = 0; !name.empty() && std::find(seen.begin(), seen.end(), name) == seen.end(); ++chained) {
            seen.push_back(name);
            const Animation &a = chained == 0 ? body : animation(p.model, name);
            Look piece = look;
            piece.body = &a;
            piece.sequence = name;
            piece.chained = chained;
            if (chained > 0 && body.perDirection() <= 1)
                piece.frame = int(double(now) * double(a.fps) / 1000.0) % 100000;
            name = a.next;
            const Animation::Picture *picture = a.frame(piece.frame, piece.direction);
            if (!picture || a.cuts.empty()) {
                order.push_back({(sortY + float(a.sortingY)) * 8.0f + float(chained), a.onGround, int(i), 0, INT_MIN,
                                 INT_MAX, piece});
                continue;
            }
            // Its strips: from the frame's left to the first cut, between
            // the cuts, and from the last to its right (0x5518d0).
            const int frameLeft = -picture->originX;
            const int frameRight = picture->image.w - picture->originX;
            for (size_t k = 0; k <= a.cuts.size(); ++k) {
                const int from = k > 0 ? std::max(frameLeft, a.cuts[k - 1].x) : frameLeft;
                const int to = k < a.cuts.size() ? std::min(frameRight, a.cuts[k].x) : frameRight;
                if (from >= to)
                    continue;
                const int offset = k > 0 ? a.cuts[k - 1].sortingY : a.sortingY;
                order.push_back({(sortY + float(offset)) * 8.0f + float(chained), a.onGround, int(i), 0, piece.x + from,
                                 piece.x + to, piece});
            }
        }
    }
    // A standing polygon by its bounds' foot and its YSort, across by its
    // bounds' left (0x54e9a3); the bounds' rounded as the polygon's place
    // is (0x53c91f).
    for (size_t i : _raised) {
        if (!shown(i))
            continue;
        const MapPart &p = _map.parts[i];
        float x0 = p.polygon[0].first;
        float x1 = x0;
        float y0 = p.polygon[0].second;
        float y1 = y0;
        for (const auto &[x, y] : p.polygon) {
            x0 = std::min(x0, x);
            x1 = std::max(x1, x);
            y0 = std::min(y0, y);
            y1 = std::max(y1, y);
        }
        if (x1 < float(left) || x0 > float(left + viewW) || y1 < float(top) || y0 > float(top + viewH))
            continue;
        Look at;
        at.x = int(std::lround(x0)) - left;
        order.push_back({float((std::lround(y1) + p.ySort) * 8), false, -3, i, INT_MIN, INT_MAX, at});
    }
    for (size_t i = 0; i < _officers.size(); ++i) {
        const float sortY = _officers[i].y + float(modelInfo(_team[_officers[i].member].bodyModel).sortingY);
        order.push_back({sortY * 8.0f, false, -1, i, INT_MIN, INT_MAX, Look{}});
    }
    for (const ParticleDrawn &d : particlesDrawn()) {
        Look at;
        at.x = d.x - left;
        at.y = d.y - top;
        order.push_back({d.key, false, -2, 0, INT_MIN, INT_MAX, at, d.picture});
    }
    // Equal keys by where they're drawn across, the left first (0x4a80e0,
    // the x at 0x4915b5); equal both, as they come (inferred: the program's
    // qsort leaves those in no set order).
    const auto across = [&](const Piece &p) {
        return p.part == -1 ? int(std::lround(_officers[p.officer].x)) - left : p.look.x;
    };
    std::stable_sort(order.begin(), order.end(), [&](const Piece &a, const Piece &b) {
        if (a.ground != b.ground)
            return a.ground;
        return a.key != b.key ? a.key < b.key : across(a) < across(b);
    });
    // The ground's polygons share the first list with the sequences on
    // the ground, keyed as a standing one is (0x54e9a3, 0x54ed6f): one
    // after such a picture covers it. Mission 14's mine scanners, carpets
    // under the paving, are hidden so. The polygons are drawn into the
    // ground beforehand, so those that come after are drawn again over
    // what the picture changed.
    struct Cover {
        int x = 0; // on the view
        int y = 0;
        int w = 0;
        int h = 0;
        std::vector<uint8_t> before;
        std::vector<size_t> polygons; // in their order
    };
    std::optional<Cover> cover;
    const auto coverOf = [&](const Piece &piece) -> std::optional<Cover> {
        const Look &look = piece.look;
        const Animation::Picture *picture = look.body ? look.body->frame(look.frame, look.direction) : nullptr;
        const int cellsX = std::max(0, _map.ground.width - 1);
        if (!picture || cellsX == 0)
            return std::nullopt;
        int x = look.x;
        int y = look.y;
        if (look.body->shadow) {
            x -= int(std::lround(float(look.lift) * kShadowSlantX));
            y -= int(std::lround(float(look.lift) * 0.5f));
        }
        const int x0 = std::max({0, x - picture->originX, piece.clipLeft});
        const int x1 = std::min({viewW, x - picture->originX + picture->image.w, piece.clipRight});
        const int y0 = std::max(0, y - picture->originY);
        const int y1 = std::min(viewH, y - picture->originY + picture->image.h);
        if (x0 >= x1 || y0 >= y1)
            return std::nullopt;
        struct Later {
            float key;
            int across;
            size_t part;
        };
        std::vector<Later> later;
        const int cellsY = int(_cellPolygons.size()) / cellsX;
        for (int cy = std::max(0, (top + y0) / kCell); cy <= std::min(cellsY - 1, (top + y1) / kCell); ++cy)
            for (int cx = std::max(0, (left + x0) / kCell); cx <= std::min(cellsX - 1, (left + x1) / kCell); ++cx)
                for (size_t i : _cellPolygons[size_t(cy) * size_t(cellsX) + size_t(cx)]) {
                    if (std::any_of(later.begin(), later.end(), [&](const Later &l) { return l.part == i; }))
                        continue;
                    const MapPart &p = _map.parts[i];
                    float px0 = p.polygon[0].first;
                    float py1 = p.polygon[0].second;
                    for (const auto &[px, py] : p.polygon) {
                        px0 = std::min(px0, px);
                        py1 = std::max(py1, py);
                    }
                    const float key = float((std::lround(py1) + p.ySort) * 8);
                    const int across = int(std::lround(px0)) - left;
                    if (key > piece.key || (key == piece.key && across > look.x))
                        later.push_back({key, across, i});
                }
        if (later.empty())
            return std::nullopt;
        std::stable_sort(later.begin(), later.end(), [](const Later &a, const Later &b) {
            return a.key != b.key ? a.key < b.key : a.across < b.across;
        });
        Cover c{x0, y0, x1 - x0, y1 - y0, {}, {}};
        for (const Later &l : later)
            c.polygons.push_back(l.part);
        c.before.resize(size_t(c.w) * size_t(c.h) * 4);
        for (int row = 0; row < c.h; ++row)
            std::memcpy(&c.before[size_t(row) * size_t(c.w) * 4], view.row(c.y + row) + c.x * 4, size_t(c.w) * 4);
        return c;
    };
    const auto covered = [&] {
        if (!cover)
            return;
        const Cover &c = *cover;
        Surface over;
        over.create(c.w, c.h, PixelFormat::kRGBA32);
        for (int row = 0; row < c.h; ++row)
            std::memcpy(over.row(row), view.row(c.y + row) + c.x * 4, size_t(c.w) * 4);
        for (size_t i : c.polygons)
            drawPolygon([&](int row) { return over.row(row); }, c.w, c.h, left + c.x, top + c.y, _map.parts[i]);
        for (int row = 0; row < c.h; ++row) {
            uint8_t *to = view.row(c.y + row) + c.x * 4;
            const uint8_t *was = &c.before[size_t(row) * size_t(c.w) * 4];
            for (int col = 0; col < c.w * 4; col += 4)
                if (std::memcmp(to + col, was + col, 4) != 0)
                    std::memcpy(to + col, over.row(row) + col, 4);
        }
        cover.reset();
    };
    _drawn.clear();
    for (const Piece &piece : order) {
        covered();
        if (piece.ground && piece.part >= 0)
            cover = coverOf(piece);
        if (piece.part == -2) {
            blitBy(view, piece.particle, piece.look.x, piece.look.y);
            continue;
        }
        if (piece.part == -3) {
            const MapPart &raised = _map.parts[piece.officer];
            if (raised.renderType == "Warped")
                drawWater(view, left, top, piece.officer);
            else if (raised.renderType.rfind("Trans ", 0) == 0)
                drawTrans(view, left, top, piece.officer);
            else
                drawPolygon([&](int row) { return view.row(row); }, viewW, viewH, left, top, raised);
            continue;
        }
        if (piece.part < 0) {
            drawOfficer(view, _officers[piece.officer], left, top, now);
            continue;
        }
        const MapPart &p = _map.parts[size_t(piece.part)];
        const Look &look = piece.look;
        // Its head over it, frame for frame (inferred: as the officers');
        // each lifted by its Rendering Height, but for a sequence on the
        // ground, and a shadow's cast down and left (0x491444).
        const auto place = [&](const Animation &a, int &x, int &y) {
            x = look.x;
            y = look.y;
            if (a.shadow) {
                x -= int(std::lround(float(look.lift) * kShadowSlantX));
                y -= int(std::lround(float(look.lift) * 0.5f));
            } else if (!a.onGround) {
                y -= look.lift;
            }
        };
        int x = 0;
        int y = 0;
        if (look.body->shadow) {
            place(*look.body, x, y);
            blitBy(view, look.body->frame(look.frame, look.direction), x, y, 1.0f, look.shown, piece.clipLeft,
                   piece.clipRight);
            continue;
        }
        // Kept to pick by: each picture drawn, a strip within its clip.
        const auto drawn = [&](const Animation::Picture *picture, int at, int up) {
            blitBy(view, picture, at, up, 1.0f, look.shown, piece.clipLeft, piece.clipRight);
            if (picture)
                _drawn.push_back({size_t(piece.part), picture, at + left, up + top,
                                  piece.clipLeft == INT_MIN ? INT_MIN : piece.clipLeft + left,
                                  piece.clipRight == INT_MAX ? INT_MAX : piece.clipRight + left});
        };
        // Beamed in or away, its pictures under the warp's noise (0x563f80).
        std::string effect;
        float amount = 0.0f;
        for (const Warp &w : _warping)
            if (w.part == size_t(piece.part)) {
                effect = w.effect;
                amount = warpAmount(w.time - w.left, w.time, w.fadeIn);
            }
        if (const auto it = _enemyOfPart.find(size_t(piece.part)); effect.empty() && it != _enemyOfPart.end()) {
            const Enemy &e = _enemies[it->second];
            effect = stunNoise(p.model, e.stunEffect, e.stunTotal, e.stunned, e.stunLength);
        }
        place(*look.body, x, y);
        drawn(underWarp(look.body->frame(look.frame, look.direction), effect, amount), x, y);
        if (!p.overlay.empty() && look.chained == 0) {
            const Animation &head = animation(p.overlay, look.sequence);
            place(head, x, y);
            drawn(underWarp(head.frame(look.frame, look.direction), effect, amount), x, y);
        }
    }
    covered();
    drawVision(view, left, top);
    drawNoises(view, left, top);
    // The grenades thrown, flying or lying.
    for (const Thrown &t : _thrown) {
        const Animation &a = animation(t.model, "Idle");
        blitBy(view, a.at(now), int(std::lround(t.x)) - left, int(std::lround(t.y - t.z)) - top);
    }
    // The beams: their middle line, and one either side in their edges'
    // colour (CEntityAnimatedLine, 0x499470), plain.
    for (const Beam &b : _beams) {
        constexpr float kPlain = 1.0f;
        const float len = std::hypot(b.x1 - b.x0, b.y1 - b.y0);
        const float px = len > 0.0f ? -(b.y1 - b.y0) / len : 0.0f;
        const float py = len > 0.0f ? (b.x1 - b.x0) / len : 0.0f;
        for (const int side : {-1, 1})
            drawLine(view, b.x0 + px * float(side) - float(left), b.y0 + py * float(side) - float(top),
                     b.x1 + px * float(side) - float(left), b.y1 + py * float(side) - float(top), b.outside, kPlain);
        drawLine(view, b.x0 - float(left), b.y0 - float(top), b.x1 - float(left), b.y1 - float(top), b.middle, kPlain);
        // Its flashes on its ends, 2 down, round their frames (0x5361e0,
        // 0x535fd2).
        const auto flash = [&](const std::string &model, float x, float y) {
            const Animation &a = animation(model, "Idle");
            const int frames = a.perDirection();
            if (model.empty() || frames <= 0)
                return;
            const int frame = int(b.time * std::max(a.fps, 0.0f)) % frames;
            blitBy(view, a.frame(frame, 0), int(std::lround(x)) - left, int(std::lround(y + 2.0f)) - top);
        };
        flash(b.shotFlash, b.x0, b.y0);
        if (b.hit)
            flash(b.hitFlash, b.x1, b.y1);
    }
    // The parts beamed in or away, their Warp Overlay Effect over them: its frames
    // a direction's worth after another, for Num Rotations directions; the
    // direction the figure faces, when its own has as many, else the first;
    // its frames played over the warp's time, raised by its Overlay YOffset
    // (0x584100, 0x563940).
    for (const Warp &w : _warping) {
        if (w.overlay.empty() || w.time <= 0.0f)
            continue;
        const Animation &a = animation(w.overlay, "");
        const int each = a.perDirection() / w.rotations;
        if (each <= 0)
            continue;
        const MapPart &p = _map.parts[w.part];
        const auto enemy = _enemyOfPart.find(w.part);
        const float angle = enemy != _enemyOfPart.end() ? _enemies[enemy->second].angle : p.angle;
        const Animation &body = animation(p.model, "Idle");
        const int direction = body.rotations == w.rotations ? body.direction(angle) : 0;
        const float done = std::clamp(1.0f - w.left / w.time, 0.0f, 1.0f);
        const int frame = direction * each + std::min(each - 1, int(done * float(each)));
        float x = 0.0f;
        float y = 0.0f;
        placeOf(w.part, x, y);
        blitBy(view, a.frame(frame, 0), int(std::lround(x)) - left, int(std::lround(y)) + w.overlayY - top);
    }
    // The shots' flashes, over everyone.
    for (const Flash &f : _flashes) {
        const Animation &a = animation(f.model, f.sequence);
        const bool on = f.follow >= 0 && size_t(f.follow) < _enemies.size();
        const float fx = on ? _enemies[size_t(f.follow)].x : f.x;
        const float fy = on ? _enemies[size_t(f.follow)].y : f.y;
        blitBy(view, a.frame(int(f.time * a.fps), 0), int(std::lround(fx)) - left, int(std::lround(fy)) - top);
    }
    if (viewW == _viewW && viewH == _viewH) {
        for (int y = 0; y < _viewH && _viewY + y < screen.h; ++y)
            std::memcpy(screen.row(_viewY + y) + _viewX * 4, view.row(y),
                        size_t(std::min(_viewW, screen.w - _viewX)) * 4);
    } else {
        for (int y = 0; y < _viewH && _viewY + y < screen.h; ++y) {
            const uint8_t *from = view.row(std::min(viewH - 1, int(float(y) / _zoom)));
            uint8_t *to = screen.row(_viewY + y) + _viewX * 4;
            for (int x = 0; x < std::min(_viewW, screen.w - _viewX); ++x)
                std::memcpy(to + x * 4, from + std::min(viewW - 1, int(float(x) / _zoom)) * 4, 4);
        }
    }
    // Time stopped, shown on the view, under the interface (inferred); a
    // hold shows it as the pause button does (0x5beeb0, 0x5ca750).
    if (timeStopped() || held())
        drawPause(screen, now);
    _hud->setMove(_selected >= 0 ? _officers[size_t(_selected)].move : 0);
    std::vector<bool> chosen;
    for (const Officer &o : _officers)
        chosen.push_back(o.chosen);
    _hud->setChosen(chosen);
    std::vector<float> health;
    for (const Officer &o : _officers)
        health.push_back(o.maxHealth > 0.0f ? o.health / o.maxHealth : 1.0f);
    _hud->setHealth(health);
    _hud->setBar(barOrder());
    // The officer the pointer's over in the view, their head lit on the bar.
    const bool inView =
        _mouseX >= _viewX && _mouseY >= _viewY && _mouseX < _viewX + _viewW && _mouseY < _viewY + _viewH;
    _hud->setHovered(inView && !_hud->mouseOver() ? officerAt(mapX(_mouseX), mapY(_mouseY)) : -1);
    _hud->setMissionTime(missionTime());
    _hud->setListening(_listening);
    _hud->setPaused(timeStopped() || held());
    if (_selected >= 0) {
        const Officer &chosen = _officers[size_t(_selected)];
        const bool stun = chosen.item >= 0 && chosen.items[size_t(chosen.item)].stun;
        _hud->setItemPanel(stun, chosen.scanText, size_t(std::max(0.0f, chosen.scanTyped)));
        _hud->setEnhancement(enhancement(_selected));
        _hud->setOverload(chosen.item >= 0 ? chosen.items[size_t(chosen.item)].overload : -1.0f);
        if (chosen.item >= 0)
            _hud->setCharge(chosen.items[size_t(chosen.item)].energy, chosen.items[size_t(chosen.item)].on);
    }
    _hud->setVision(_vision);
    if (_meldChosen) {
        // The enemy taken over has the Psychic Rack's Controller Item, and
        // its panel (0x5d5233): the charge, and BREAK CONTROL.
        const Officer &o = _officers[size_t(_melder)];
        std::string controller;
        for (const Officer::Held &h : o.items)
            if (const auto def = _items.find(h.name); def != _items.end() && def->second.psyche && h.on) {
                controller = def->second.controllerItem;
                _hud->setCharge(h.energy, true);
            }
        std::vector<GameHud::Place> places(_itemTypes.size());
        const auto def = _items.find(controller);
        const auto type =
            def == _items.end() ? _itemTypes.end() : std::find(_itemTypes.begin(), _itemTypes.end(), def->second.type);
        if (type != _itemTypes.end())
            places[size_t(type - _itemTypes.begin())] = {0, 1, {0}};
        _hud->setItemPanel(false, {}, 0);
        _hud->setOverload(-1.0f);
        _hud->setInventory({{controller, -1}}, std::move(places), 0);
    } else if (_selected >= 0) {
        const Officer &o = _officers[size_t(_selected)];
        std::vector<GameHud::Held> held;
        for (const Officer::Held &h : o.items)
            held.push_back({h.name, h.count});
        // Each place shows the item of its own it's come to.
        std::vector<GameHud::Place> places;
        const std::vector<std::vector<int>> slots = itemPlaces(o);
        for (size_t p = 0; p < slots.size(); ++p) {
            const int at = p < o.shown.size() ? o.shown[p] : 0;
            places.push_back({slots[p].empty() ? -1 : slots[p][size_t(std::clamp(at, 0, int(slots[p].size()) - 1))],
                              int(slots[p].size()), slots[p]});
        }
        _hud->setInventory(std::move(held), std::move(places), o.item);
    } else {
        _hud->setInventory({}, {}, -1);
    }
    _hud->setMarks(minimapMarks());
    _hud->setItemTitle(_itemTitle > 0.0f);
    _hud->draw(screen, now, _selected, _cameraX, _cameraY, viewW, viewH);
    // The box being dragged, outlined (inferred).
    if (_dragging) {
        const int x0 = std::min(_pressX, _mouseX);
        const int x1 = std::max(_pressX, _mouseX);
        const int y0 = std::max(_viewY, std::min(_pressY, _mouseY));
        const int y1 = std::min(_viewY + _viewH - 1, std::max(_pressY, _mouseY));
        const auto dot = [&](int x, int y) {
            if (x >= _viewX && x < _viewX + _viewW && y >= 0 && y < screen.h) {
                uint8_t *p = screen.row(y) + x * 4;
                p[0] = 0;
                p[1] = 255;
                p[2] = 0;
            }
        };
        for (int x = x0; x <= x1; ++x) {
            dot(x, y0);
            dot(x, y1);
        }
        for (int y = y0; y <= y1; ++y) {
            dot(x0, y);
            dot(x1, y);
        }
    }
    drawDialog(screen);
    // The mission ended on another of its maps: its end shown here too.
    if (_progress->over && !_endGame) {
        _objectivesWindow.reset();
        _endGame = std::make_unique<EndGameWindow>(_data, _rules, _progress->completed, _progress->overText, 640, 480,
                                                   _views.size() > 1, _following);
    }
    if (_objectivesWindow)
        _objectivesWindow->draw(screen, objectiveLines());
    if (_escape)
        _escape->draw(screen, now);
    if (_endGame)
        _endGame->draw(screen, objectiveLines());
}

} // namespace reluva::stawayteam
