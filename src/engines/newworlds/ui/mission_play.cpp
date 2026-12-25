// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/log.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "common/maths.h"
#include "engines/newworlds/ui/mission_surface.h"
#include "engines/newworlds/ui/mission.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/game/start_data.h"

#include <algorithm>
#include <span>
#include <cmath>
#include <iterator>

namespace reluva::newworlds {

namespace {

// The menus' order, as the training missions' pages show it; what they
// didn't show after.
int menuRank(std::string_view id) {
    static const char *const kOrder[] = {"storage-facility",
                                         "power-generator",
                                         "construction-yard",
                                         "vehicle-yard",
                                         "resource-processor",
                                         "mining-station",
                                         "advanced-mining-station",
                                         "transporter-pad",
                                         "landing-pad",
                                         "science-station",
                                         "sickbay",
                                         "security-center",
                                         "cargo-bee",
                                         "construction-bee",
                                         "worker-bee",
                                         "ground-scout",
                                         "armed-apc",
                                         "photon-artillery",
                                         "advanced-photon-artillery"};
    for (size_t i = 0; i < std::size(kOrder); ++i)
        if (id == kOrder[i])
            return int(i);
    return int(std::size(kOrder));
}

// A bee's height in flight (showUnits): a construction or cargo bee's
// the world z its way has it at (Economy::fly: out through the hub's dock,
// up to its lane, 9000-12500, the side's eight shared with its
// transports, and on), for the drawing to take the ground off; a worker
// bee's over the ground, 500 up, rising off and settling back down.
float beeHeight(const Economy::Bee &b) {
    if (!b.worker)
        return b.z;
    const float f = b.flight > 0 ? float(b.flown) / float(b.flight) : 0;
    return b.flight > 0 ? 500.0f * std::min(1.0f, 4 * std::min(f, 1 - f)) : 0;
}

// Whether showUnits draws a bee: out of the hub (not waiting in it for its
// turn through the dock), not at work on a site (the map draws those at
// its corners), not waiting docked inside its building.
bool beeShown(const Economy::Bee &b) {
    return !(b.home || b.hidden || b.working || (b.worker && b.flight == 0 && b.pods.empty()));
}

} // namespace

// What combat did since the last step, to draw: sparks where shots
// struck, blasts where something was destroyed, the colony's lost
// buildings flattened.
void Mission::combatStep() {
    if (!_sim)
        return;
    const auto events = _sim->takeEvents();
    bool rebuild = false;
    for (const WorldEvent &e : events) {
        // A vehicle setting off: its start-up sound from where it set out
        // (any side's; not over its own still playing).
        if (e.kind == WorldEvent::kMoved) {
            if (const auto [archive, stem] = driveSound(e.what.type);
                !archive.empty() && !(_mixer && _mixer->isPlaying(_driveHandles[e.from])))
                _driveHandles[e.from] = playAt(archive, stem, e.x0, e.y0, 1);
            continue;
        }
        // A strike: on a unit, its race's impact dish over 16 ticks (its
        // damage component, 0x5c4e60 -> 0x5c50c0); a shell on the ground,
        // a flash.
        if (e.kind == WorldEvent::kHit || e.kind == WorldEvent::kBurst)
            _play.flashes.push_back(
                {e.x0, e.y0, e.x1, e.y1, e.weapon, _nowMs + 800, e.kind == WorldEvent::kHit ? e.to : 0, _nowMs});
        // A gun firing: its race's muzzle flare (the muzzle object, its
        // flare at size 0.85 over 16 ticks).
        if (e.kind == WorldEvent::kShot)
            if (const Unit *u = _world->unit(e.from))
                _play.muzzles.push_back({u->id, u->side, _nowMs});
        if (e.kind != WorldEvent::kDestroyed)
            continue;
        {
            const float r = std::max(200.0f, _world->radiusOf(e.what));
            Blast b{e.x0, e.y0, e.what.building ? 5000.0f : 2500.0f, _nowMs};
            b.r = r, b.building = e.what.building;
            b.z = _view.groundAtWorld(e.x0, e.y0) + (e.what.building ? r * 0.5f : _world->liftOf(e.what));
            b.seed = uint32_t(e.what.id) * 2654435761u + uint32_t(_nowMs);
            _play.blasts.push_back(b);
        }
        rebuild = rebuild || e.what.building;
    }
    size_t others = 0;
    for (const Unit &u : _world->units())
        others += drawnFromWorld(u);
    if (rebuild || others != _shownBuildings)
        showColony();
    if (!events.empty())
        showUnits();
    _play.flashes.erase(
        std::remove_if(_play.flashes.begin(), _play.flashes.end(), [&](const Flash &f) { return f.until <= _nowMs; }),
        _play.flashes.end());
    _play.muzzles.erase(std::remove_if(_play.muzzles.begin(), _play.muzzles.end(),
                                       [&](const MuzzleFlash &m) { return m.start + 800 <= _nowMs; }),
                        _play.muzzles.end());

    // A shell's smoke trail: a puff where it is every tick (the smoke
    // family's sprites, 0x848098), each 3 frames a tick from a random one
    // of its first 8, not growing, not moving.
    if (_nowMs >= _play.lastPuffMs + 50) {
        _play.lastPuffMs = _nowMs;
        for (const Projectile &p : _world->projectiles())
            if (p.kind == WeaponKind::kArtillery)
                _play.puffs.push_back({p.x, p.y, p.z, _nowMs});
    }
    _play.puffs.erase(
        std::remove_if(_play.puffs.begin(), _play.puffs.end(), [&](const Puff &p) { return p.start + 600 <= _nowMs; }),
        _play.puffs.end());
    _play.blasts.erase(std::remove_if(_play.blasts.begin(), _play.blasts.end(),
                                      [&](const Blast &b) { return b.start + 6000 <= _nowMs; }),
                       _play.blasts.end());
    if (!_play.flashes.empty() || !_play.blasts.empty() || !_play.muzzles.empty() || !_play.puffs.empty() ||
        !events.empty() || !_world->projectiles().empty() || (_effects && !_effects->sparks().empty()) ||
        (_fieldWork && !_fieldWork->scanning().empty()))
        redraw(); // (they move, flicker or march on as time passes)
}

// Shots as beams (phasers orange, disruptors green) or a shell flying,
// blasts where something was destroyed, and a hit point bar over what's
// damaged or selected: only what the player sees (the fog hides the rest).
const Texture &Mission::fxTexture(const std::string &name) {
    auto [it, fresh] = _fxTextures.try_emplace(name);
    if (fresh)
        for (const auto &a : _archives)
            if (const CatEntry *e = a->find(name)) {
                std::vector<uint8_t> data;
                if (a->read(*e, data) || decodeTexture(data, it->second))
                    it->second = Texture{};
                break;
            }
    return it->second;
}

const GeoModel &Mission::fxModel(const std::string &name) {
    auto [it, fresh] = _fxModels.try_emplace(name);
    if (fresh)
        for (const auto &a : _archives)
            if (const CatEntry *e = a->find(name)) {
                std::vector<uint8_t> data;
                if (a->read(*e, data) || parseGeo(data, it->second))
                    it->second = GeoModel{};
                break;
            }
    return it->second;
}

void Mission::drawCombat() {
    if (!_world || _play.tricorderFull)
        return;
    auto toScreen = [&](float x, float y, float up, int &sx, int &sy) {
        return _view.worldToScreen(x, y, _view.groundAtWorld(x, y) + up, sx, sy);
    };
    auto seen = [&](float x, float y) { return !_fog || _fog->seenAt(x, y, _playerSlot); };
    // The script's effects: meteors, storm flashes, beams (a column of
    // light).
    // A meteor (docs/engines/newworlds/systems/mission-scripts.md#meteors): a white ball down its path, from
    // 40000 up along (300, 400, -500) x its speed a tick, with a trail of
    // fading dots every two ticks behind it; landed, its explosion over
    // 1.6 s, and on any unit it hit that unit's race impact cap (a 4x4
    // sheet, a frame a tick, 1.1x its radius, facing the hit).
    auto blend = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b, float a) {
        if (x < 0 || y < 0 || x >= _screen.w || y >= _screen.h || a <= 0)
            return;
        uint8_t *p = _screen.row(y) + x * 4;
        a = std::min(a, 1.0f);
        p[0] = uint8_t(p[0] + (r - p[0]) * a), p[1] = uint8_t(p[1] + (g - p[1]) * a),
        p[2] = uint8_t(p[2] + (b - p[2]) * a);
    };
    // A soft round light added to what's there: white at its middle,
    // its colour towards its edge, fading out.
    auto glow = [&](int cx, int cy, int r, uint8_t cr, uint8_t cg, uint8_t cb, float a) {
        r = std::min(r, 1 << 15);
        for (int dy = std::max(-r, -cy); dy <= std::min(r, _screen.h - 1 - cy); ++dy)
            for (int dx = std::max(-r, -cx); dx <= std::min(r, _screen.w - 1 - cx); ++dx) {
                const float d = std::sqrt(float(dx * dx + dy * dy)) / float(r);
                if (d >= 1)
                    continue;
                const float k = (1 - d) * (1 - d) * a;
                const float white = std::max(0.0f, 1 - d * 3);
                uint8_t *out = _screen.row(cy + dy) + (cx + dx) * 4;
                const float add[3] = {cr + (255 - cr) * white, cg + (255 - cg) * white, cb + (255 - cb) * white};
                for (int i = 0; i < 3; ++i)
                    out[i] = uint8_t(std::min(255.0f, float(out[i]) + add[i] * k));
            }
    };
    auto disc = [&](int cx, int cy, int r, uint8_t cr, uint8_t cg, uint8_t cb, float a) {
        r = std::min(r, 1 << 15);
        for (int dy = std::max(-r, -cy); dy <= std::min(r, _screen.h - 1 - cy); ++dy)
            for (int dx = std::max(-r, -cx); dx <= std::min(r, _screen.w - 1 - cx); ++dx)
                if (dx * dx + dy * dy <= r * r)
                    blend(cx + dx, cy + dy, cr, cg, cb, a);
    };
    const int dot = std::max(1, _screen.h / 240);
    // The release's sprites for it (docs/engines/newworlds/systems/mission-scripts.md#meteors): meteor.lbp the
    // head, metrail.lbp the trail's puffs fading over their 32 frames,
    // explode.lbp the impact's 32 (a flash, a fireball, debris, smoke);
    // each its colour weighted by its alpha, added to what's there.
    const bool wantSprites = (_effects && !_effects->sparks().empty()) || !_play.flashes.empty() ||
                             !_play.blasts.empty() || !_play.muzzles.empty() || !_world->projectiles().empty();
    if (!_meteorSpritesLoaded && wantSprites) {
        _meteorSpritesLoaded = true;
        static const char *const kNames[] = {"lbp/txr/meteor.lbp", "lbp/txr/metrail.lbp", "lbp/txr/explode.lbp",
                                             "lbp/txr/flare_a.lbp"};
        for (size_t i = 0; i < 4; ++i)
            for (const auto &a : _archives)
                if (const CatEntry *e = a->find(kNames[i])) {
                    std::vector<uint8_t> data;
                    if (!a->read(*e, data))
                        log::warnIfFailed(decodeTexture(data, _meteorSprites[i]), kNames[i]);
                    break;
                }
        for (const auto &a : _archives)
            if (const CatEntry *e = a->find("lbp/txr/conc_rng.lbp")) {
                std::vector<uint8_t> data;
                if (!a->read(*e, data))
                    log::warnIfFailed(decodeTexture(data, _shockRing), "lbp/txr/conc_rng.lbp");
                break;
            }
    }
    // A sprite's frame (of cols x rows) centred at (cx, cy), half pixels
    // across; false without the sprite.
    // (quarter: the frame is a quarter of the picture, its middle at the
    // frame's bottom-right corner, mirrored into the other three.)
    auto sprite = [&](const Texture &tex, int cols, int rows, int frame, int cx, int cy, int half, float fade,
                      bool added = true, bool quarter = false, int turn = 0) {
        if (tex.rgba.empty() || half < 1)
            return false;
        // (Only the rows and columns on the screen are walked: one by the
        // eye projects huge, its square millions of pixels off it.)
        half = std::min(half, 1 << 16);
        const int fw = tex.width / cols;
        const int fh = tex.height / rows;
        const int fx = (frame % cols) * fw;
        const int fy = (frame / cols % rows) * fh;
        const int y0 = std::max(-half, -cy);
        const int y1 = std::min(half, _screen.h - cy);
        const int x0 = std::max(-half, -cx);
        const int x1 = std::min(half, _screen.w - cx);
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const int px = cx + x;
                const int py = cy + y;
                // (One of the cell's 8 turns and mirrorings: bit 0 swaps the
                // axes, bit 1 mirrors x, bit 2 mirrors y.)
                int sx = x;
                int sy = y;
                if (turn & 1)
                    std::swap(sx, sy);
                if (turn & 2)
                    sx = -sx - 1;
                if (turn & 4)
                    sy = -sy - 1;
                const int tx = quarter ? fx + std::max(0, fw - 1 - std::abs(sx) * fw / half)
                                       : fx + std::clamp((sx + half) * fw / (2 * half), 0, fw - 1);
                const int ty = quarter ? fy + std::max(0, fh - 1 - std::abs(sy) * fh / half)
                                       : fy + std::clamp((sy + half) * fh / (2 * half), 0, fh - 1);
                const size_t k = size_t(ty) * size_t(tex.width) + size_t(tx);
                const float a = (tex.alpha.empty() ? float(tex.rgba[k * 4 + 3]) : float(tex.alpha[k])) / 255 * fade;
                if (a <= 0)
                    continue;
                uint8_t *out = _screen.row(py) + px * 4;
                for (int i = 0; i < 3; ++i)
                    out[i] =
                        uint8_t(std::min(255.0f, added ? float(out[i]) + float(tex.rgba[k * 4 + size_t(i)]) * a
                                                       : float(out[i]) * (1 - std::min(a, 1.0f)) +
                                                             float(tex.rgba[k * 4 + size_t(i)]) * std::min(a, 1.0f)));
            }
        return true;
    };
    // How many pixels a world length is at a point (along the screen's x).
    auto pixels = [&](float x, float y, float z, float length) {
        int ax = 0;
        int ay = 0;
        int bx = 0;
        int by = 0;
        if (!_view.worldToScreen(x, y, z, ax, ay) || !_view.worldToScreen(x + length, y, z, bx, by))
            return 0;
        int cx = 0;
        int cy = 0;
        if (!_view.worldToScreen(x, y + length, z, cx, cy))
            return int(maths::hypot(float(bx - ax), float(by - ay)));
        return int(
            std::max(maths::hypot(float(bx - ax), float(by - ay)), maths::hypot(float(cx - ax), float(cy - ay))));
    };
    // A flare (STNW.exe 0x52d0d0 -> 0x50bff0): drawn over the world, added,
    // half 10000 x its size / sqrt(its depth) pixels across, whatever the
    // focal; the depth from how big 1000 units are there.
    // Its 14 ghosts (0x50bff0, the flare's table): each a texture at t
    // along the line from the screen's middle to the flare (1 on it, 0 the
    // middle, past it below 0), half 100 x its size x the flare's size
    // pixels across whatever the depth, added at min(1, 2 x the flare's
    // strength x 33.94 / sqrt(depth)); the meteor's head's sizes 4 times
    // the standard set's. (The flare and its ghosts turn 15 degrees a
    // tick: not drawn so.)
    struct Ghost {
        int texture; // into lensSprites_: brn, glow, spec, blue, orng, dot, bgrn, yell
        float t;
        float size;
    };
    static constexpr Ghost kGhosts[14] = {
        {0, 1.28f, 0.25f},   {1, 1.15f, 1.0f},    {2, 1.0f, 0.5f},    {3, 0.5f, 0.1f},     {3, 0.45f, 0.375f},
        {3, 0.4f, 0.2f},     {4, 0.19f, 0.15f},   {5, -0.29f, 0.05f}, {4, -0.43f, 0.225f}, {4, -0.45f, 0.4f},
        {4, -0.48f, 0.125f}, {6, -0.64f, 0.225f}, {7, -1.0f, 0.5f},   {2, -1.5f, 1.0f}};
    if (!_lensLoaded && wantSprites) {
        _lensLoaded = true;
        static const char *const kLens[8] = {"lns_brn",  "lns_glow", "lns_spec", "lns_blue",
                                             "lns_orng", "lns_dot",  "lns_bgrn", "lns_yell"};
        for (size_t i = 0; i < 8; ++i)
            for (const auto &a : _archives)
                if (const CatEntry *e = a->find(std::string("lbp/txr/") + kLens[i] + ".lbp")) {
                    std::vector<uint8_t> data;
                    if (!a->read(*e, data))
                        log::warnIfFailed(decodeTexture(data, _lensSprites[i]), kLens[i]);
                    break;
                }
    }
    auto flare = [&](const Texture &tex, float x, float y, float z, float size, float intensity, float ghostScale,
                     bool fewGhosts = false) {
        int fx = 0;
        int fy = 0;
        const int thousand = pixels(x, y, z, 1000);
        if (thousand <= 0 || !_view.worldToScreen(x, y, z, fx, fy))
            return;
        const float depth = 0.8f * float(_screen.w) * 1000.0f / float(thousand);
        sprite(tex, 1, 1, 0, fx, fy, std::max(1, int(10000.0f * size / std::sqrt(std::max(1.0f, depth)))), intensity);
        const float ghostLight = std::min(1.0f, 2 * intensity * 33.94f / std::sqrt(std::max(1.0f, depth)));
        const float mx = float(_screen.w) / 2;
        const float my = float(_screen.h) / 2;
        // (A muzzle's flare has two: lns_glow at 1.15, size 1, and
        // lns_spec at 1.0, size 0.5.)
        static constexpr Ghost kMuzzleGhosts[2] = {{1, 1.15f, 1.0f}, {2, 1.0f, 0.5f}};
        for (const Ghost &g : fewGhosts ? std::span<const Ghost>(kMuzzleGhosts) : std::span<const Ghost>(kGhosts))
            sprite(_lensSprites[size_t(g.texture)], 1, 1, 0, int(mx + (float(fx) - mx) * g.t),
                   int(my + (float(fy) - my) * g.t), std::max(1, int(100 * g.size * ghostScale * size)), ghostLight);
    };
    // A unit's race impact (its damage component's model, 0x5c4e60 ->
    // 0x5c50c0: fimpact blue, kimpact orange, rimpact green, mimpact and
    // h_impact red, timpact magenta): a cap of a sphere 1.1 times its
    // radius facing the strike (back along (ax, ay, az)), its 4 x 4 sheet a
    // frame a tick (16 ticks), blended; drawn as the dish seen from the eye.
    auto dish = [&](const Unit &hit, int tick, float ax, float ay, float az) {
        auto [it, fresh] = _impactSprites.try_emplace(hit.side);
        if (fresh) {
            const char *name = hit.side == 'K'                      ? "lbp/txr/kln/kimpact.lbp"
                               : hit.side == 'R'                    ? "lbp/txr/rom/rimpact.lbp"
                               : hit.side == 'M'                    ? "lbp/txr/bad/mimpact.lbp"
                               : hit.side == 'T' || hit.side == 'E' ? "lbp/txr/bad/timpact.lbp"
                               : hit.side == 'H'                    ? "lbp/txr/bad/h_impact.lbp"
                                                                    : "lbp/txr/fed/fimpact.lbp";
            for (const auto &a : _archives)
                if (const CatEntry *e = a->find(name)) {
                    std::vector<uint8_t> data;
                    if (!a->read(*e, data))
                        log::warnIfFailed(decodeTexture(data, it->second), name);
                    break;
                }
        }
        // The race's cap model (geo/<race>/<x>impact.geo: a shallow
        // cap, rim 0.733 at z -0.122, apex 0.158, each quarter's
        // texture mirrored about its middle) on a sphere of 1.1 R
        // round the object's origin, its +z towards the strike
        // (0x5c50c0: the strike's way from the origin, the cap's
        // "shield_centre" joint on the origin, R the object's
        // bounds radius), its sheet's frame by the tick. Reluva had
        // drawn a flat disc on the screen.
        auto [cap, capFresh] = _impactCaps.try_emplace(hit.side);
        if (capFresh) {
            const char *name = hit.side == 'K'                      ? "geo/kln/kimpact.geo"
                               : hit.side == 'R'                    ? "geo/rom/rimpact.geo"
                               : hit.side == 'M'                    ? "geo/bad/mimpact.geo"
                               : hit.side == 'T' || hit.side == 'E' ? "geo/bad/timpact.geo"
                               : hit.side == 'H'                    ? "geo/bad/h_impact.geo"
                                                                    : "geo/fed/fimpact.geo";
            for (const auto &a : _archives)
                if (const CatEntry *e = a->find(name)) {
                    std::vector<uint8_t> data;
                    if (a->read(*e, data) || parseGeo(data, cap->second))
                        cap->second = GeoModel{};
                    break;
                }
        }
        const Texture &tex = it->second;
        const GeoModel &geo = cap->second;
        if (tex.rgba.empty() || geo.parts.empty())
            return;
        const float r = _world->radiusOf(hit);
        const float ox = hit.x;
        const float oy = hit.y;
        const float oz = _view.groundAtWorld(hit.x, hit.y) + _world->liftOf(hit);
        const float al = std::max(1e-3f, std::sqrt(ax * ax + ay * ay + az * az));
        const float dx = ax / al;
        const float dy = ay / al;
        const float dz = az / al;
        // Two axes square to the strike's way (x up, else y).
        float ux = 0;
        float uy = 0;
        float uz = 1;
        if (std::fabs(dz) > 0.99f)
            ux = 1, uz = 0;
        float e1x = uy * dz - uz * dy;
        float e1y = uz * dx - ux * dz;
        float e1z = ux * dy - uy * dx;
        const float e1l = std::max(1e-6f, std::sqrt(e1x * e1x + e1y * e1y + e1z * e1z));
        e1x /= e1l, e1y /= e1l, e1z /= e1l;
        const float e2x = dy * e1z - dz * e1y;
        const float e2y = dz * e1x - dx * e1z;
        const float e2z = dx * e1y - dy * e1x;
        // (The joint: the cap's sphere's middle, (0, 0, -0.94) of its
        // model, a fit of its vertices to a sphere of 1.1.)
        constexpr float kCentre = -0.94f;
        const auto &verts = geo.parts[0].vertices;
        std::vector<std::array<float, 3>> screen(verts.size());
        std::vector<char> seen(verts.size(), 0);
        for (size_t i = 0; i < verts.size(); ++i) {
            const auto &v = verts[i];
            const float cx = v.x * r;
            const float cy = v.y * r;
            const float cz = (v.z - kCentre) * r;
            float sx = 0;
            float sy = 0;
            float iz = 0;
            seen[i] = _view.worldToScreen(ox + e1x * cx + e2x * cy + dx * cz, oy + e1y * cx + e2y * cy + dy * cz,
                                          oz + e1z * cx + e2z * cy + dz * cz, sx, sy, iz);
            screen[i] = {sx, sy, iz};
        }
        const int fw = tex.width / 4;
        const int fh = tex.height / 4;
        const int fx = (tick % 4) * fw;
        const int fy = (tick / 4 % 4) * fh;
        for (const auto &face : geo.faces) {
            for (size_t k = 1; k + 1 < face.corners.size(); ++k) {
                const GeoModel::Corner *c[3] = {&face.corners[0], &face.corners[k], &face.corners[k + 1]};
                if (!seen[c[0]->vertex] || !seen[c[1]->vertex] || !seen[c[2]->vertex])
                    continue;
                const auto &p0 = screen[c[0]->vertex];
                const auto &p1 = screen[c[1]->vertex];
                const auto &p2 = screen[c[2]->vertex];
                const float det = (p1[0] - p0[0]) * (p2[1] - p0[1]) - (p2[0] - p0[0]) * (p1[1] - p0[1]);
                if (std::fabs(det) < 1e-3f)
                    continue; // (both sides drawn: the cap is seen from inside too)
                const int x0 = std::max(0, int(std::floor(std::min({p0[0], p1[0], p2[0]}))));
                const int x1 = std::min(_screen.w - 1, int(std::ceil(std::max({p0[0], p1[0], p2[0]}))));
                const int y0 = std::max(0, int(std::floor(std::min({p0[1], p1[1], p2[1]}))));
                const int y1 = std::min(_screen.h - 1, int(std::ceil(std::max({p0[1], p1[1], p2[1]}))));
                if ((x1 - x0) * (y1 - y0) > 4000000)
                    continue;
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x) {
                        const float px = float(x) + 0.5f;
                        const float py = float(y) + 0.5f;
                        const float b1 = ((px - p0[0]) * (p2[1] - p0[1]) - (p2[0] - p0[0]) * (py - p0[1])) / det;
                        const float b2 = ((p1[0] - p0[0]) * (py - p0[1]) - (px - p0[0]) * (p1[1] - p0[1])) / det;
                        const float b0 = 1 - b1 - b2;
                        if (b0 < 0 || b1 < 0 || b2 < 0)
                            continue;
                        // (Depth-tested against the scene, as the
                        // actors' pass draws it: nearer ground and
                        // objects hide it.)
                        const float iz = b0 * p0[2] + b1 * p1[2] + b2 * p2[2];
                        if (iz * 1.002f < _view.sceneDepth(x, y))
                            continue;
                        const float u = b0 * c[0]->u + b1 * c[1]->u + b2 * c[2]->u;
                        const float v = b0 * c[0]->v + b1 * c[1]->v + b2 * c[2]->v;
                        const int tx = fx + std::clamp(int(u * float(fw)), 0, fw - 1);
                        const int ty = fy + std::clamp(int(v * float(fh)), 0, fh - 1);
                        const size_t kk = size_t(ty) * size_t(tex.width) + size_t(tx);
                        const float alpha =
                            (tex.alpha.empty() ? float(tex.rgba[kk * 4 + 3]) : float(tex.alpha[kk])) / 255;
                        if (alpha <= 0)
                            continue;
                        // (Added, by its alpha: unlit, unfogged, the
                        // sheet's alpha its fade, 0x5133a0. The meteor
                        // recording: under the shell every channel
                        // rises, by about as much over dark ground as
                        // over light, the blue too over the light blue
                        // ground, as only adding does.)
                        uint8_t *out = _screen.row(y) + x * 4;
                        for (int i = 0; i < 3; ++i)
                            out[i] =
                                uint8_t(std::min(255.0f, float(out[i]) + float(tex.rgba[kk * 4 + size_t(i)]) * alpha));
                    }
            }
        }
    };
    // A ribbon (a beam's pieces, a bolt): the texture along the line from
    // a to b, w world units wide, facing the eye, its colour weighted by
    // its alpha added to what's there; tiled every tile units along (0:
    // stretched once, its right edge at b).
    auto ribbon = [&](const Texture &tex, float ax, float ay, float az, float bx, float by, float bz, float w,
                      float tile, float u0 = 0, float u1 = 1) {
        if (tex.rgba.empty())
            return;
        int sax = 0;
        int say = 0;
        int sbx = 0;
        int sby = 0;
        if (!_view.worldToScreen(ax, ay, az, sax, say) || !_view.worldToScreen(bx, by, bz, sbx, sby))
            return;
        const float ha = std::max(1.0f, float(pixels(ax, ay, az, w / 2)));
        const float hb = std::max(1.0f, float(pixels(bx, by, bz, w / 2)));
        const float dx = float(sbx - sax);
        const float dy = float(sby - say);
        const float len2 = dx * dx + dy * dy;
        if (len2 < 1)
            return;
        const float len = std::sqrt(len2);
        const float worldLen = maths::hypot(maths::hypot(bx - ax, by - ay), bz - az);
        const float pad = std::max(ha, hb) + 1;
        const int x0 = std::max(0, int(std::min(sax, sbx) - pad));
        const int x1 = std::min(_screen.w - 1, int(std::max(sax, sbx) + pad));
        const int y0 = std::max(0, int(std::min(say, sby) - pad));
        const int y1 = std::min(_screen.h - 1, int(std::max(say, sby) + pad));
        if ((x1 - x0) * (y1 - y0) > 4000000)
            return;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x - sax);
                const float py = float(y - say);
                const float t = (px * dx + py * dy) / len2;
                if (t < 0 || t > 1)
                    continue;
                const float half = ha + (hb - ha) * t;
                const float across = (px * dy - py * dx) / len / half;
                if (across < -1 || across > 1)
                    continue;
                // (Tiled: the pieces butt end to end, the texture's faded
                // ends only at the ribbon's own: its middle the strip's
                // bright middle.)
                float u = u0 + (u1 - u0) * t;
                if (tile > 0) {
                    const float along = t * worldLen;
                    const float end = std::min(tile / 2, worldLen / 2);
                    u = along < end ? along / tile : along > worldLen - end ? 1 - (worldLen - along) / tile : 0.5f;
                }
                const int tx = std::clamp(int(u * float(tex.width)), 0, tex.width - 1);
                const int ty = std::clamp(int((across + 1) / 2 * float(tex.height)), 0, tex.height - 1);
                const size_t k = size_t(ty) * size_t(tex.width) + size_t(tx);
                const float a = (tex.alpha.empty() ? float(tex.rgba[k * 4 + 3]) : float(tex.alpha[k])) / 255;
                if (a <= 0)
                    continue;
                uint8_t *out = _screen.row(y) + x * 4;
                for (int i = 0; i < 3; ++i)
                    out[i] = uint8_t(std::min(255.0f, float(out[i]) + float(tex.rgba[k * 4 + size_t(i)]) * a));
            }
    };
    // The shots in flight (docs/engines/newworlds/systems/combat.md#weapon-effects), each as far
    // between its last two ticks as the units are (drawnAt):
    // - a beam (the Federation's phaser.lbp, the Romulans' r_beam, the
    //   Taubats' t_beam, the Metar's m_beam): its ribbon of pieces 1053.5
    //   long and 277 wide, from its shooter's muzzle out to its head;
    // - a bolt (the Klingons' disruptor, kdisrupt x 4: 3270 long and 500
    //   thick, disrupt.lbp, its head forward; the Hubrin's h_bolt): flying;
    // - a shell: glblgame's flare_c with its lens ghosts, its smoke trail
    //   (smoke.lbp's puffs) behind it.
    const float share = _sim ? float(_sim->tickShare()) : 1;
    for (const Projectile &p : _world->projectiles()) {
        if (p.fromSlot != _playerSlot && !seen(p.x, p.y))
            continue;
        const Unit *shooter = _world->unit(p.from);
        const char race = shooter ? shooter->side : 'F';
        if (p.kind == WeaponKind::kArtillery) {
            const float x = p.px + (p.x - p.px) * share;
            const float y = p.py + (p.y - p.py) * share;
            const float z = p.pz + (p.z - p.pz) * share;
            const Texture &f = fxTexture("lbp/txr/flare_c.lbp");
            if (!f.rgba.empty())
                flare(f, x, y, z + 300, 0.85f, 1, 1); // (as big as the others: a recording's shells)
            continue;
        }
        float ox = p.x - p.dx * p.speed * float(p.age);
        float oy = p.y - p.dy * p.speed * float(p.age);
        float oz = _view.groundAtWorld(ox, oy) + 600;
        float run = std::max(float(p.age) - 1 + share, 0.0f) * p.speed;
        if (p.kind != WeaponKind::kSingle) {
            ox = p.ox, oy = p.oy;
            if (shooter) {
                const Pose at = drawnAt(*shooter);
                ox = at.x, oy = at.y;
                float mx = 0;
                float my = 0;
                float mz = 0;
                if (_world->muzzleAt(*shooter, -1, mx, my, mz))
                    ox = mx, oy = my, oz = mz;
                else
                    oz = _view.groundAtWorld(ox, oy) + _world->liftOf(*shooter);
            }
            run = std::min(run, p.range);
        }
        const float hx = ox + p.dx * run;
        const float hy = oy + p.dy * run;
        const float hz = p.z != 0 ? p.pz + (p.z - p.pz) * share : _view.groundAtWorld(hx, hy) + 600;
        if (p.kind == WeaponKind::kSingle) {
            // The bolt: 3270 long behind its head (not back past its muzzle).
            const float back = std::min(3270.0f, run);
            const Texture &t = fxTexture(race == 'H' ? "lbp/txr/bad/h_bolt.mp0" : "lbp/txr/kln/disrupt.lbp");
            ribbon(t, hx - p.dx * back, hy - p.dy * back, hz, hx, hy, hz, 500, 0);
        } else {
            const char *name = race == 'R'                  ? "lbp/txr/rom/r_beam.mp0"
                               : race == 'T' || race == 'E' ? "lbp/txr/bad/t_beam.mp0"
                               : race == 'M'                ? "lbp/txr/bad/m_beam.mp0"
                                                            : "lbp/txr/fed/phaser.lbp";
            // (A pulse is one piece of the beam, 1053.55 long, flying its
            // own length a tick, so a burst's pulses, fired a tick apart,
            // join into one beam (STNW.exe's chain, 0x5bf3d0): the first
            // carries the head, 529 more in front, the last the tail, 1572
            // more behind (Federation; the others' 633 and 972), a lone
            // one both. Metar's all 1.5 times. Drawn as one ribbon from the
            // leading pulse.)
            const float scale = race == 'M' ? 1.5f : 1.0f;
            const float piece = 1053.55f * scale;
            const bool fed = race != 'R' && race != 'T' && race != 'E' && race != 'M';
            bool ahead = false;
            float behind = 0; // the chain's length behind this pulse (only to find the lead)
            for (bool grew = true; grew;) {
                grew = false;
                for (const Projectile &q : _world->projectiles())
                    if (&q != &p && q.from == p.from && q.kind == p.kind && q.dx * p.dx + q.dy * p.dy > 0.99f) {
                        const float along = (q.x - p.x) * p.dx + (q.y - p.y) * p.dy;
                        ahead = ahead || (along > 0 && along < 1.5f * piece);
                        if (along < -behind && along > -behind - 1.5f * piece)
                            behind = -along, grew = true;
                    }
            }
            if (ahead)
                continue;
            // (As seen: the newest pulse of a burst hangs on its muzzle
            // flash, out of the world's objects, its piece not drawn there
            // (STNW.exe's fire 0x5c3d10 hangs it on the flash's shot mount,
            // 0x5c3f77; the last stays there till the flash's animation
            // ends, outlasting the flight); so the beam seen is the leading
            // pulse's head, 529 (Metar 1.5 x), and the pieces of the others
            // but the newest: 3.5 pieces for a burst of four, as two
            // recordings show it, the tail never seen.)
            (void)fed;
            const int pulses = int(std::lround(behind / piece)) + 1;
            if (pulses < 2)
                continue;
            // Each piece drawn with its model's strip of the texture
            // (ph_mid*.geo): a piece u 0.347-0.521 over its length, the
            // head 529 in front at u 0.420-0.985.
            const float headLen = 529.4f * scale;
            const float wide = race == 'M' ? 277 * 1.5f : 277;
            const Texture &tex = fxTexture(name);
            auto at = [&](float back, float &x, float &y, float &z) {
                x = hx - p.dx * back, y = hy - p.dy * back;
                z = oz + (hz - oz) * (run > 0 ? std::clamp((run - back) / run, 0.0f, 1.0f) : 0);
            };
            float x0;
            float y0;
            float z0;
            float x1;
            float y1;
            float z1;
            at(-headLen, x0, y0, z0), at(0, x1, y1, z1);
            ribbon(tex, x1, y1, z1, x0, y0, z0, wide, 0, 0.420f, 0.985f);
            for (int k = 0; k < pulses - 1 && float(k) * piece < run; ++k) {
                at(float(k) * piece, x0, y0, z0), at(std::min(float(k + 1) * piece, run), x1, y1, z1);
                ribbon(tex, x1, y1, z1, x0, y0, z0, wide, 0, 0.347f, 0.521f);
            }
        }
    }
    // A shell's smoke trail (STNW.exe's emitter 0x5da670, a puff 0x50b5c0
    // each tick at the shell's own point): smoke.lbp's 4 x 8 sheet, 800
    // across (its quad's 100 x scale 4), not moving or growing, fully
    // opaque but for the sheet's own alpha; its frame a random 0-7, three
    // more each tick, advanced once before it's first drawn, gone at 32.
    // (A close recording of F1's photon artillery shows one unbroken
    // white streak; Reluva had fitted 1400 across to it.)
    for (const Puff &puff : _play.puffs) {
        const int frame = int(puff.start / 50 % 8) + 3 + 3 * int((_nowMs - puff.start) / 50);
        int cx = 0;
        int cy = 0;
        if (frame >= 32 || !seen(puff.x, puff.y) || !_view.worldToScreen(puff.x, puff.y, puff.z, cx, cy))
            continue;
        // (In a random one of the cell's 8 turns and mirrorings, as the
        // emitter picks: 0x5da670, its definitions' UV quads.)
        const int turn = int((puff.start / 50 * 2654435761ull) >> 7 & 7);
        sprite(fxTexture("lbp/txr/smoke.lbp"), 4, 8, frame, cx, cy, std::max(1, pixels(puff.x, puff.y, puff.z, 400)),
               1.0f, false, false, turn);
    }
    // Muzzle flashes: the race's flare at the gun's muzzle (the Federation's
    // flare_b, the Klingons' and Hubrin's flare_a, the Romulans' rflare, the
    // Metar's flare_c, the Taubats' flare_f), size 0.85, its strength by
    // tick from the table, its two lens ghosts.
    for (const MuzzleFlash &m : _play.muzzles) {
        const int tick = int((_nowMs - m.start) / 50);
        const Unit *u = _world->unit(m.unit);
        if (tick >= 16 || !u || !seen(u->x, u->y))
            continue;
        float mx = u->x;
        float my = u->y;
        float mz = _view.groundAtWorld(u->x, u->y) + _world->liftOf(*u);
        _world->muzzleAt(*u, -1, mx, my, mz);
        const char *name = m.side == 'K' || m.side == 'H'   ? "lbp/txr/flare_a.lbp"
                           : m.side == 'R'                  ? "lbp/txr/rom/rflare.lbp"
                           : m.side == 'M'                  ? "lbp/txr/bad/flare_c.lbp"
                           : m.side == 'T' || m.side == 'E' ? "lbp/txr/bad/flare_f.lbp"
                                                            : "lbp/txr/flare_b.lbp";
        static constexpr float kMuzzleFade[16] = {0.85f,  0.833f, 0.817f, 0.799f, 0.783f, 0.765f, 0.750f, 0.731f,
                                                  0.717f, 0.680f, 0.650f, 0.578f, 0.517f, 0.383f, 0.250f, 0.128f};
        // Its muzzle mesh (the muzzle object's: fmuzzle, kmuzzle, rmuzzle,
        // tmuzzle, mmuzzle, h_muzzle, crossed planes along the gun), its
        // texture a 4 x 4 sheet a frame a tick (the flash fading over its
        // 16), added; along the turret, at the muzzle.
        {
            const char *geo = m.side == 'K'                    ? "geo/kln/kmuzzle.geo"
                              : m.side == 'R'                  ? "geo/rom/rmuzzle.geo"
                              : m.side == 'M'                  ? "geo/bad/mmuzzle.geo"
                              : m.side == 'T' || m.side == 'E' ? "geo/bad/tmuzzle.geo"
                              : m.side == 'H'                  ? "geo/bad/h_muzzle.geo"
                                                               : "geo/fed/fmuzzle.geo";
            const char *tex = m.side == 'K'                    ? "lbp/txr/kln/kmuzzle.lbp"
                              : m.side == 'R'                  ? "lbp/txr/rom/rb_muzzl.mp0"
                              : m.side == 'M'                  ? "lbp/txr/bad/mbmuzzle.mp0"
                              : m.side == 'T' || m.side == 'E' ? "lbp/txr/bad/t_muzzle.mp0"
                              : m.side == 'H'                  ? "lbp/txr/bad/h_muzzle.mp0"
                                                               : "lbp/txr/fed/fmuzzle.lbp";
            const GeoModel &g = fxModel(geo);
            const Texture &t = fxTexture(tex);
            const Pose at = drawnAt(*u);
            const float h = (u->building ? 0 : at.heading) + at.turretYaw + 1.5707963f;
            const float c = maths::cos(h);
            const float sn = maths::sin(h);
            const int fw = t.width / 4;
            const int fh = t.height / 4;
            const int fx = (tick % 4) * fw;
            const int fy = (tick / 4) * fh;
            for (const GeoModel::Face &f : g.faces) {
                if (t.rgba.empty() || f.part >= g.parts.size() || f.corners.size() < 3)
                    continue;
                struct P2 {
                    float x, y, u, v;
                };
                std::vector<P2> pts;
                for (const auto &k : f.corners) {
                    if (k.vertex >= g.parts[f.part].vertices.size())
                        break;
                    const auto &v = g.parts[f.part].vertices[k.vertex];
                    int sx = 0;
                    int sy = 0;
                    if (!_view.worldToScreen(mx + c * v.x - sn * v.y, my + sn * v.x + c * v.y, mz + v.z, sx, sy))
                        break;
                    pts.push_back({float(sx), float(sy), k.u, k.v});
                }
                if (pts.size() != f.corners.size())
                    continue;
                for (size_t i = 1; i + 1 < pts.size(); ++i) {
                    const P2 &p0 = pts[0];
                    const P2 &p1 = pts[i];
                    const P2 &p2 = pts[i + 1];
                    const float det = (p1.x - p0.x) * (p2.y - p0.y) - (p2.x - p0.x) * (p1.y - p0.y);
                    if (std::fabs(det) < 0.5f)
                        continue;
                    const int x0 = std::max(0, int(std::min({p0.x, p1.x, p2.x})));
                    const int x1 = std::min(_screen.w - 1, int(std::max({p0.x, p1.x, p2.x})) + 1);
                    const int y0 = std::max(0, int(std::min({p0.y, p1.y, p2.y})));
                    const int y1 = std::min(_screen.h - 1, int(std::max({p0.y, p1.y, p2.y})) + 1);
                    if ((x1 - x0) * (y1 - y0) > 1000000)
                        continue;
                    for (int y = y0; y <= y1; ++y)
                        for (int x = x0; x <= x1; ++x) {
                            const float px = float(x) + 0.5f;
                            const float py = float(y) + 0.5f;
                            const float b1 = ((px - p0.x) * (p2.y - p0.y) - (p2.x - p0.x) * (py - p0.y)) / det;
                            const float b2 = ((p1.x - p0.x) * (py - p0.y) - (px - p0.x) * (p1.y - p0.y)) / det;
                            if (b1 < 0 || b2 < 0 || b1 + b2 > 1)
                                continue;
                            const float uu = p0.u + (p1.u - p0.u) * b1 + (p2.u - p0.u) * b2;
                            const float vv = p0.v + (p1.v - p0.v) * b1 + (p2.v - p0.v) * b2;
                            const int tx = fx + std::clamp(int(uu * float(fw)), 0, fw - 1);
                            const int ty = fy + std::clamp(int(vv * float(fh)), 0, fh - 1);
                            const size_t k = size_t(ty) * size_t(t.width) + size_t(tx);
                            const float al = (t.alpha.empty() ? float(t.rgba[k * 4 + 3]) : float(t.alpha[k])) / 255;
                            if (al <= 0)
                                continue;
                            uint8_t *out = _screen.row(y) + x * 4;
                            for (int ch = 0; ch < 3; ++ch)
                                out[ch] =
                                    uint8_t(std::min(255.0f, float(out[ch]) + float(t.rgba[k * 4 + size_t(ch)]) * al));
                        }
                }
            }
        }
        flare(fxTexture(name), mx, my, mz, 0.85f, kMuzzleFade[tick], 1, true);
    }
    // The flare's strength a tick (0x66f7b0), 16 ticks.
    static constexpr float kFlareFade[16] = {0.85f,  0.833f, 0.817f, 0.799f, 0.783f, 0.765f, 0.750f, 0.731f,
                                             0.717f, 0.680f, 0.650f, 0.578f, 0.517f, 0.383f, 0.250f, 0.128f};
    // Strikes (docs/engines/newworlds/systems/combat.md#weapon-effects): on a unit its race's impact
    // dish, facing back up the shot; a shell on the ground a flash.
    for (const Flash &f : _play.flashes) {
        const int tick = int((_nowMs - f.start) / 50);
        if (tick >= 16 || !seen(f.x1, f.y1))
            continue;
        if (const Unit *hit = f.target > 0 ? _world->unit(f.target) : nullptr) {
            // (Facing where the shot met the sphere of its radius round its
            // origin, 0x5ca870: the shots fly at the origin, so the way back
            // to the shot's start, heights and all; a shell drops in from
            // above, its last leg taken as 45 degrees.)
            const float dx = f.x0 - f.x1;
            const float dy = f.y0 - f.y1;
            const float ox = _view.groundAtWorld(hit->x, hit->y) + _world->liftOf(*hit);
            const float fromZ = f.weapon == WeaponKind::kArtillery
                                    ? ox + maths::hypot(dx, dy)
                                    : _view.groundAtWorld(f.x0, f.y0) + _world->liftOf(*hit);
            if (maths::hypot(dx, dy) > 1)
                dish(*hit, tick, dx, dy, f.weapon == WeaponKind::kArtillery ? maths::hypot(dx, dy) : fromZ - ox);
            else
                dish(*hit, tick, -300, -400, 500);
        } else if (!_meteorSprites[3].rgba.empty()) {
            flare(_meteorSprites[3], f.x1, f.y1, _view.groundAtWorld(f.x1, f.y1) + 20, 0.85f, kFlareFade[tick], 1);
        }
    }
    // Destroyed (a vehicle 0x5fde00 -> 0x5db1b0, a building 0x5fdf10 ->
    // 0x5dbf50): flare_a's flash at size 0.85 over 16 ticks; the shock
    // ring (conc_rng: a flat ring on the ground, 0.443 to 0.734 of its
    // scale, 2 R at first and 0.75 R more a tick, its 4 x 4 sheet a frame
    // a tick, the flames rising from its white rim outwards in); and
    // fireballs (explode.lbp's 32 frames a frame a tick): a vehicle's a
    // cluster (0x5d9ff0), a first one 0.01 R big at its middle each tick
    // perhaps spawning another (0.5 / g^2 at generation g, up to 6), half
    // to 0.9 its size, 180 x its size out, never down; a building's two a
    // tick over its first 16 at random about it.
    for (const Blast &b : _play.blasts) {
        if (!seen(b.x, b.y))
            continue;
        const int tick = int((_nowMs - b.start) / 50);
        const float ground = _view.groundAtWorld(b.x, b.y);
        // The ring.
        if (tick < 16 && !_shockRing.rgba.empty()) {
            const float scale = 2 * b.r + 0.75f * b.r * float(tick);
            const float outer = 0.734f * scale;
            const float inner = 0.443f * scale;
            int ox = 0;
            int oy = 0;
            int e1x = 0;
            int e1y = 0;
            int e2x = 0;
            int e2y = 0;
            if (_view.worldToScreen(b.x, b.y, ground + 10, ox, oy) &&
                _view.worldToScreen(b.x + outer, b.y, ground + 10, e1x, e1y) &&
                _view.worldToScreen(b.x, b.y + outer, ground + 10, e2x, e2y)) {
                const float s1x = float(e1x - ox);
                const float s1y = float(e1y - oy);
                const float s2x = float(e2x - ox);
                const float s2y = float(e2y - oy);
                const float det = s1x * s2y - s2x * s1y;
                const int reach = int(std::ceil(maths::hypot(s1x, s1y) + maths::hypot(s2x, s2y)));
                const Texture &tex = _shockRing;
                const int fw = tex.width / 4;
                const int fh = tex.height / 4;
                const int fx = (tick % 4) * fw;
                const int fy = (tick / 4 % 4) * fh;
                const float in = inner / outer;
                if (std::fabs(det) > 1e-3f && reach > 0 && reach < 8192)
                    for (int y = std::max(-reach, -oy); y <= std::min(reach, _screen.h - 1 - oy); ++y)
                        for (int x = std::max(-reach, -ox); x <= std::min(reach, _screen.w - 1 - ox); ++x) {
                            const float a = (float(x) * s2y - float(y) * s2x) / det;
                            const float c = (s1x * float(y) - s1y * float(x)) / det;
                            const float rho = std::sqrt(a * a + c * c);
                            if (rho > 1 || rho < in)
                                continue;
                            // Round it in 12 segments of 30 degrees, each the
                            // frame across; from the inner edge (the frame's
                            // top) to the white rim (its bottom).
                            const float ang = maths::atan2(c, a) / 0.5235988f;
                            const float u = ang - std::floor(ang);
                            const float v = (rho - in) / (1 - in);
                            const int tx = fx + std::clamp(int(u * float(fw)), 0, fw - 1);
                            const int ty = fy + std::clamp(int(v * float(fh)), 0, fh - 1);
                            const size_t k = size_t(ty) * size_t(tex.width) + size_t(tx);
                            const float al =
                                (tex.alpha.empty() ? float(tex.rgba[k * 4 + 3]) : float(tex.alpha[k])) / 255;
                            if (al <= 0)
                                continue;
                            uint8_t *out = _screen.row(oy + y) + (ox + x) * 4;
                            for (int i = 0; i < 3; ++i)
                                out[i] =
                                    uint8_t(std::min(255.0f, float(out[i]) + float(tex.rgba[k * 4 + size_t(i)]) * al));
                        }
            }
        }
        // The fireballs.
        if (!_meteorSprites[2].rgba.empty()) {
            uint32_t seed = b.seed | 1u;
            auto rnd = [&] { return float((seed = seed * 1664525u + 1013904223u) >> 8) / float(1u << 24); };
            struct Ball {
                float x, y, z, s;
                int born;
            };
            std::vector<Ball> balls;
            if (b.building) {
                for (int t = 0; t < 16; ++t)
                    for (int n = 0; n < 2; ++n) {
                        const float ang = rnd() * 6.2831853f;
                        const float d = rnd() * b.r;
                        const float up = rnd() * b.r;
                        balls.push_back(
                            {b.x + d * maths::cos(ang), b.y + d * maths::sin(ang), ground + up, b.r * 0.002f * 100, t});
                    }
            } else {
                // A vehicle's (docs/engines/newworlds/systems/combat.md#weapon-effects; the emitter's
                // tick 0x5d9ff0, its mover 0x5dadb0), run from the start a
                // game tick at a time: each node's mover rises by
                // V - 7.5 a tick (V 7.5 + G/3 for a node of generation G,
                // 7.5 the first's), slowed by 1 / (1 + 0.001 |v|), held
                // on the ground's plane; a node makes its fireball at age 0
                // (its own copy of the node's mover, so it drifts on),
                // ends at 16 (the first leaving a second-generation node
                // there), and between perhaps spawns a child (0.5 / g^2, g
                // under 6; the first besides throwing burning debris at
                // ages 1-3): 60 s out along a random way not back towards
                // the middle, at 3 s that way, its size s (0.5 + 0.4 r).
                // The debris (0x5d9de0): 25 s out that way, rising, under
                // a fall of 7.5 a tick, a flare (0.34) on it and a smoke
                // puff left each tick, ending as it meets the ground.
                struct Mover {
                    float x, y, z, vx = 0, vy = 0, vz = 0, k = 0.001f, v = 7.5f;
                    // A tick; false if it met the ground (the debris' end).
                    bool step(float plane) {
                        vz += v - 7.5f;
                        const float sp = std::sqrt(vx * vx + vy * vy + vz * vz);
                        if (sp > 0 && k > 0) {
                            const float f = 1 / (1 + k * sp);
                            vx *= f, vy *= f, vz *= f;
                        }
                        x += vx, y += vy, z += vz;
                        if (z < plane) {
                            z = plane, vz = 0;
                            return false;
                        }
                        return true;
                    }
                };
                struct Node {
                    Mover m;
                    int g;
                    float s;
                    int age = 0;
                };
                struct Quad {
                    Mover m;
                    float s;
                    int frame = 0;
                };
                std::vector<Node> nodes;
                {
                    Mover m{b.x, b.y, b.z};
                    nodes.push_back({m, 1, 0.01f * b.r});
                }
                std::vector<Quad> quads;
                std::vector<Mover> debris;
                struct Smoke {
                    float x, y, z;
                    int frame;
                };
                std::vector<Smoke> smoke;
                for (int t = 0; t <= tick; ++t) {
                    std::vector<Node> born;
                    for (Node &n : nodes) {
                        n.m.step(ground);
                        if (n.age == 0)
                            quads.push_back({n.m, n.s});
                        else if (n.age == 16) {
                            if (n.g == 1) {
                                Mover m{n.m.x, n.m.y, n.m.z};
                                m.v = 7.5f + 2.0f / 3;
                                born.push_back({m, 2, n.s});
                            }
                        } else {
                            const float r = rnd();
                            const bool throwDebris = n.g == 1 && n.age <= 3;
                            if (throwDebris || (r < 0.5f / float(n.g * n.g) && n.g < 6)) {
                                float dx = rnd() - 0.5f;
                                float dy = rnd() - 0.5f;
                                float dz = rnd() - 0.5f;
                                const float dl = std::max(1e-4f, std::sqrt(dx * dx + dy * dy + dz * dz));
                                dx /= dl, dy /= dl, dz /= dl;
                                if (dx * (n.m.x - b.x) + dy * (n.m.y - b.y) + dz * (n.m.z - b.z) >= 0) {
                                    const float px = n.m.x + 60 * n.s * dx;
                                    const float py = n.m.y + 60 * n.s * dy;
                                    const float pz = n.m.z + 60 * n.s * dz;
                                    if (throwDebris) {
                                        Mover m{
                                            px, py, pz, 25 * n.s * dx, 25 * n.s * dy, 1.5f * std::fabs(25 * n.s * dz),
                                            0,  0};
                                        debris.push_back(m);
                                    } else {
                                        Mover m{px, py, pz, 3 * n.s * dx, 3 * n.s * dy, 3 * n.s * dz};
                                        m.v = 7.5f + float(n.g + 1) / 3;
                                        born.push_back({m, n.g + 1, n.s * (0.5f + 0.4f * rnd())});
                                    }
                                }
                            }
                        }
                        ++n.age;
                    }
                    nodes.erase(std::remove_if(nodes.begin(), nodes.end(), [](const Node &n) { return n.age > 16; }),
                                nodes.end());
                    nodes.insert(nodes.end(), born.begin(), born.end());
                    for (Mover &d : debris)
                        if (d.k >= 0) {
                            if (d.step(ground))
                                smoke.push_back({d.x, d.y, d.z, int(rnd() * 8)});
                            else
                                d.k = -1; // (landed: gone)
                        }
                    // The drawables after the emitters, the same tick: a new
                    // fireball moved once, on its frame 1, when first drawn.
                    for (Quad &q : quads)
                        if (q.frame < 32)
                            q.m.step(ground), ++q.frame;
                    for (Smoke &p : smoke)
                        p.frame += 3;
                }
                for (const Quad &q : quads)
                    if (q.frame < 32)
                        balls.push_back({q.m.x, q.m.y, q.m.z, q.s, tick - q.frame});
                for (const Smoke &p : smoke) {
                    int cx = 0;
                    int cy = 0;
                    if (p.frame < 32 && _view.worldToScreen(p.x, p.y, p.z, cx, cy))
                        sprite(fxTexture("lbp/txr/smoke.lbp"), 4, 8, p.frame, cx, cy,
                               std::max(1, pixels(p.x, p.y, p.z, 150)), 0.6f, false);
                }
                for (const Mover &d : debris)
                    if (d.k >= 0) {
                        const Texture &f = fxTexture("lbp/txr/flare_c.lbp");
                        if (!f.rgba.empty())
                            flare(f, d.x, d.y, d.z, 0.34f, 0.85f, 1);
                    }
            }
            for (const Ball &ball : balls) {
                const int age = tick - ball.born;
                if (age < 0 || age >= 32)
                    continue;
                int cx = 0;
                int cy = 0;
                if (!_view.worldToScreen(ball.x, ball.y, ball.z, cx, cy))
                    continue;
                const int half = std::max(1, pixels(ball.x, ball.y, ball.z, 100 * ball.s));
                sprite(_meteorSprites[2], 4, 8, age, cx, cy, half, 1);
            }
        }
        // The flash.
        if (tick < 16 && !_meteorSprites[3].rgba.empty())
            flare(_meteorSprites[3], b.x, b.y, b.z, 0.85f, kFlareFade[tick], 1);
    }
    // (Impacts heard of meteors gone are forgotten.)
    if (_effects && _meteorsLanded.size() > 64) {
        std::set<int> live;
        for (const ScriptEffects::Spark &sp : _effects->sparks())
            if (_meteorsLanded.count(sp.serial))
                live.insert(sp.serial);
        _meteorsLanded.swap(live);
    }
    if (_effects)
        for (const ScriptEffects::Spark &sp : _effects->sparks()) {
            int gx = 0;
            int gy = 0;
            int tx = 0;
            int ty = 0;
            if (sp.kind == 0) {
                // Its rumble as it sets off, its impact (kliactor's shield7, a
                // little quieter: -20 dB to the rumble's -18) as it lands;
                // both heard through the fog (docs/engines/newworlds/systems/mission-scripts.md#meteors).
                if (sp.serial > _meteorsHeard) {
                    _meteorsHeard = sp.serial;
                    playAt("fedactor.cat", "meteor4", sp.x, sp.y, 1);
                }
                if (sp.age >= sp.flight && _meteorsLanded.insert(sp.serial).second)
                    playAt("kliactor.cat", "shield7", sp.x, sp.y, 0.8f);
                // Its head hidden where the player doesn't see now; its
                // trail and impact drawn whatever the fog.
                const bool inView = seen(sp.x, sp.y);
                const float ground = _view.groundAtWorld(sp.x, sp.y);
                auto at = [&](double ticksLeft, int &sx, int &sy) {
                    const float k = float(ticksLeft) * sp.speed;
                    return _view.worldToScreen(sp.x - 300 * k, sp.y - 400 * k, ground + 500 * k, sx, sy);
                };
                const double left = (sp.flight - sp.age) * 20;
                auto worldAtTicks = [&](double ticksLeft) {
                    const float k = float(ticksLeft) * sp.speed;
                    return std::array<float, 3>{sp.x - 300 * k, sp.y - 400 * k, ground + 500 * k};
                };
                // Its trail (the emitter 0x5da670): a puff a tick where the
                // meteor was, left standing, metrail.lbp's frames 3 a tick
                // (gone at 32: 11 ticks), 800 across, blended (not added);
                // older first. Drawn on after it lands, till the last fades.
                {
                    const double since = sp.age * 20; // ticks since it set off
                    for (int a = 10; a >= 0; --a) {
                        const double spawned = since - a; // the tick that puff was left
                        if (spawned < 0 || spawned > sp.flight * 20)
                            continue;
                        const double ticksLeft = sp.flight * 20 - spawned;
                        if (!at(ticksLeft, tx, ty))
                            continue;
                        const auto p = worldAtTicks(ticksLeft);
                        if (!sprite(_meteorSprites[1], 4, 8, std::min(31, a * 3), tx, ty,
                                    std::max(1, pixels(p[0], p[1], p[2], 400)), 1, false))
                            disc(tx, ty, dot / 2, 255, 255, 255, 0.8f - 0.07f * float(a));
                    }
                }
                if (left > 0) {
                    // Its head: a flare, meteor.lbp at size 0.2125, added
                    // (0x5db650; its lens-flare ghosts not drawn).
                    if (inView && at(left, tx, ty)) {
                        const auto p = worldAtTicks(left);
                        if (_meteorSprites[0].rgba.empty())
                            disc(tx, ty, dot + 1, 255, 255, 255, 1);
                        else
                            flare(_meteorSprites[0], p[0], p[1], p[2], 0.2125f, 1, 4);
                    }
                    continue;
                }
                const float t = float(sp.age - sp.flight);
                const int tick = int(t * 20);
                const Unit *hit = sp.hit > 0 ? _world->unit(sp.hit) : nullptr;
                // Landed (STNW.exe's explosion objects, 0x5dbd00 on the
                // ground, 0x5dba00 on a unit): flare_a.lbp's yellow flare at
                // size 0.85, 20 up, its strength by tick from the table at
                // 0x66f7b0, gone after 16 ticks (0.8 s); on the ground, besides,
                // debris (0x5daac0): a particle a tick for 16 ticks, from 50 out
                // at a random angle, thrown out and 45 degrees up at 50 to 200
                // a tick, slowed by 1 / (1 + 0.001 speed) a tick, kept above the
                // ground, each explode.lbp's 32 frames a frame a tick, 800
                // across, added. On a unit, the flare alone.
                static constexpr float kFade[16] = {0.85f,  0.833f, 0.817f, 0.799f, 0.783f, 0.765f, 0.750f, 0.731f,
                                                    0.717f, 0.680f, 0.650f, 0.578f, 0.517f, 0.383f, 0.250f, 0.128f};
                const float fz = (hit ? ground + 1000 : ground + 20);
                // On a unit, besides, its race's impact (its damage
                // component's model, 0x5c4e60 -> 0x5c50c0: fimpact blue,
                // kimpact orange, rimpact green, mimpact and h_impact red,
                // timpact magenta): a cap of a sphere 1.1 times its radius
                // facing the strike, its 4 x 4 sheet a frame a tick (16
                // ticks), blended (dish, above).
                if (hit && tick < 16)
                    dish(*hit, tick, -300, -400, 500);
                if (tick < 16) {
                    if (!_meteorSprites[3].rgba.empty())
                        flare(_meteorSprites[3], sp.x, sp.y, fz, 0.85f, kFade[std::max(0, tick)], 1);
                    else if (toScreen(sp.x, sp.y, fz - ground, gx, gy))
                        glow(gx, gy, std::max(3, pixels(sp.x, sp.y, fz, 900)), 255, 255, 2, kFade[std::max(0, tick)]);
                }
                if (!hit && !_meteorSprites[2].rgba.empty()) {
                    uint32_t seed = uint32_t(sp.serial) * 2654435761u + 12345u;
                    auto rnd = [&] { return float((seed = seed * 1664525u + 1013904223u) >> 8) / float(1u << 24); };
                    for (int n = 0; n < 16 && n <= tick; ++n) {
                        const float angle = rnd() * 6.2831853f;
                        const float speed = 50 + rnd() * 150;
                        const int age = tick - n;
                        if (age >= 32)
                            continue;
                        float px = sp.x + 50 * maths::cos(angle);
                        float py = sp.y + 50 * maths::sin(angle);
                        float pz = ground + 20;
                        float vx = speed * 0.70710678f * maths::cos(angle);
                        float vy = speed * 0.70710678f * maths::sin(angle);
                        float vz = speed * 0.70710678f;
                        for (int k = 0; k < age; ++k) {
                            const float v = std::sqrt(vx * vx + vy * vy + vz * vz);
                            const float slow = 1 / (1 + 0.001f * v);
                            vx *= slow, vy *= slow, vz *= slow;
                            px += vx, py += vy, pz = std::max(_view.groundAtWorld(px, py), pz + vz);
                        }
                        if (_view.worldToScreen(px, py, pz, gx, gy))
                            sprite(_meteorSprites[2], 4, 8, age, gx, gy, std::max(2, pixels(px, py, pz, 400)), 1);
                    }
                } else if (!hit && t < 0.6f && _meteorSprites[2].rgba.empty() && toScreen(sp.x, sp.y, 0, gx, gy) &&
                           toScreen(sp.x + 700, sp.y, 0, tx, ty)) {
                    disc(gx, gy, std::max(2, int(maths::hypot(float(tx - gx), float(ty - gy)))), 255, 245, 200,
                         1 - t / 0.6f);
                }
                continue;
            }
            if (!toScreen(sp.x, sp.y, 0, gx, gy))
                continue;
            const float t = float(sp.age);
            if (sp.kind == 1 && t < 0.15f && toScreen(sp.x, sp.y, 8000, tx, ty)) {
                line(_screen, tx, ty, gx + 6, (ty + gy) / 2, 200, 220, 255);
                line(_screen, gx + 6, (ty + gy) / 2, gx, gy, 200, 220, 255);
            } else if (sp.kind == 2 && toScreen(sp.x, sp.y, 4000, tx, ty)) {
                for (int dx = -2; dx <= 2; ++dx)
                    if ((int(_nowMs / 40) + dx) % 2)
                        line(_screen, gx + dx, gy, tx + dx, ty, 180, 220, 255);
            }
        }
    // Scans as a dotted pale blue line; held buildings marked.
    if (_fieldWork) {
        for (const auto &[from, to] : _fieldWork->scanning()) {
            const Unit *a = _world->unit(from);
            const Unit *b = _world->unit(to);
            int ax = 0;
            int ay = 0;
            int bx = 0;
            int by = 0;
            if (!a || !b || !visible(*a) || !visible(*b))
                continue;
            const Pose pa = drawnAt(*a);
            const Pose pb = drawnAt(*b);
            if (!toScreen(pa.x, pa.y, 700, ax, ay) || !toScreen(pb.x, pb.y, 800, bx, by))
                continue;
            const int n = std::max({std::abs(bx - ax), std::abs(by - ay), 1});
            const int phase = int(_nowMs / 60 % 6);
            for (int i = 0; i <= n && n < 4000; ++i)
                if ((i + phase) % 6 < 3)
                    plot(_screen, ax + (bx - ax) * i / n, ay + (by - ay) * i / n, 140, 210, 255);
        }
        for (const Unit &u : _world->units())
            if (const int holder = _fieldWork->heldBy(u.id); holder >= 0 && visible(u)) {
                int sx = 0;
                int sy = 0;
                if (toScreen(u.x, u.y, 3500, sx, sy))
                    _ui.drawSmall(_screen, sx - _ui.smallWidth("CAPTURED") / 2, sy - 12, "CAPTURED",
                                  holder == _playerSlot ? Color{120, 255, 120} : Color{255, 90, 60});
            }
    }
    // (No health bars over units: the game draws none in the world, only
    // the selected ones' emblems (WorldView) and the panel's gauges,
    // 0x552094, 0x5527eb. Reluva had drawn a small bar over a damaged unit.)
}

// Whether the player sees a thing: its own always, another side's on a
// block its fog marks as seen (the game draws nothing else).
bool Mission::visible(const Unit &u) const {
    return u.slot == _playerSlot || ((!_fog || _fog->seenAt(u.x, u.y, _playerSlot)) && !u.cloaked);
}

bool Mission::drawnFromWorld(const Unit &u) const {
    if (!u.building || u.kind.model.empty() || !visible(u))
        return false;
    if (u.slot != _playerSlot)
        return true;
    const std::vector<int> &ours = colonyObjects();
    return std::find(ours.begin(), ours.end(), u.id) == ours.end();
}

// Turning the short way round; one that appeared or jumped this tick
// (further than it drives in one) is where it is.
Mission::Pose Mission::drawnAt(const Unit &u) const {
    const float share = _sim ? float(_sim->tickShare()) : 1;
    const float dx = u.x - u.lastX;
    const float dy = u.y - u.lastY;
    // (A transport aloft goes up to twice its 500 a tick, MissionSim::runTransports.)
    const float reach = u.alt > 0 || u.lastAlt > 0 ? 1200.0f : u.kind.speed / 20 * 1.01f + 1;
    if (share >= 1 || dx * dx + dy * dy > reach * reach)
        return {u.x, u.y, u.heading, u.turretYaw};
    auto turn = [share](float from, float to) { return from + std::remainder(to - from, 2 * 3.14159265f) * share; };
    return {u.lastX + dx * share, u.lastY + dy * share, turn(u.lastHeading, u.heading),
            turn(u.lastTurretYaw, u.turretYaw)};
}

// As each tick begins: the bees as the tick before left them become where
// they're drawn from (with several ticks in a frame, so from where the
// last began, as the units' last poses are).
void Mission::noteBees() {
    _play.beesBefore.clear();
    if (_economy)
        for (const Economy::Bee &b : _economy->bees())
            if (beeShown(b))
                _play.beesBefore[b.id] = {b.x, b.y, b.heading, beeHeight(b), b.pitch};
    // (The other colonies' bees by slot and id.)
    if (_sim)
        for (const auto &[slot, e] : _sim->ai().economies())
            for (const Economy::Bee &b : e->bees())
                if (beeShown(b))
                    _play.beesBefore[(slot + 1) << 20 | b.id] = {b.x, b.y, b.heading, beeHeight(b), b.pitch};
}

void Mission::showUnits() {
    _view.setKnockedDown(_world ? _world->knockedDown() : std::vector<std::pair<int, int>>{});
    _view.setEnvironmentTick(sunTick(_world, _world ? _world->tick() : 0), kSunAtZero);
    std::vector<UnitDraw> draw;
    if (_world)
        for (const Unit &u : _world->units())
            if (!u.building && !u.kind.model.empty() && visible(u)) {
                // A cloaking unit shimmers over its 63-tick fades, then is
                // drawn as it is (the side's own; others' are gone): its
                // own side's most at the middle of a fade, another side's
                // most as it nears cloaked (docs/engines/newworlds/systems/combat.md#cloaking).
                float shimmer = 0;
                // (Cloaked, the player's own half see-through, as a
                // recording of R8 shows; another side's gone. A fade eases
                // between.)
                const float cloakedOpacity = u.slot == _playerSlot ? 0.5f : 0.0f;
                float opacity = u.cloaked ? cloakedOpacity : 1.0f;
                if (u.fading > 0) {
                    const float towards = float(u.cloaking ? 63 - u.fading : u.fading) / 63;
                    shimmer = u.slot == _playerSlot ? 97 * maths::sin(3.14159265f * towards) : 98 * towards;
                    opacity = 1 - towards * (1 - cloakedOpacity);
                }
                const Pose at = drawnAt(u);
                UnitDraw d{u.kind.model, at.x, at.y, at.heading, u.selected, at.turretYaw, u.gunPitch, shimmer};
                d.layer = u.flies ? -1 : u.layer;
                // (Fliers and the unarmed transports: non-ground movers by
                // their class, 0x5f879f.)
                if (const CombatType *ct = combatType(u.type))
                    d.airborne = u.flies || (!u.building && !(ct->mask & 0x4541100) && raisedBody(u.type));
                d.opacity = opacity;
                d.id = u.id, d.type = u.type;
                d.health = u.maxHp > 0 ? u.hp / u.maxHp : 1;
                d.race = side();
                d.sheetFrame = u.door;
                if (const CombatType *ct = combatType(u.type); ct && ct->scale > 0)
                    d.scale = ct->scale;
                if ((!u.flies || u.alt > 0 || u.lastAlt > 0) && raisedBody(u.type) && _world) {
                    // (Its body raised: ai_data.h raisedBody; a transport
                    // aloft, its height over the ground eased between ticks.)
                    const float share = _sim ? float(_sim->tickShare()) : 1;
                    d.lift = _world->liftOf(u) - u.alt + u.lastAlt + (u.alt - u.lastAlt) * std::min(1.0f, share);
                }
                draw.push_back(d);
            }
    // The colony's bees out of the hub: flying (beeHeight), or docked at a mine or the processor; those at
    // work on a site the map draws at its corners. Each is drawn between
    // where the last two ticks found it (one just out, or gone further
    // than a bee flies in a tick or two, where it is); a pod aboard hangs
    // under its bee.
    // The other colonies' bees as well (exe: every colony builds and
    // mines with its own), each where the fog lets the player see.
    std::vector<std::tuple<int, char, const Economy *>> colonies;
    if (_economy)
        colonies.emplace_back(0, side(), _economy);
    if (_sim)
        for (const auto &[slot, e] : _sim->ai().economies())
            colonies.emplace_back((slot + 1) << 20, _sim->ai().raceOf(slot), e);
    for (const auto &[key, race, economy] : colonies) {
        const BeeModels &models = beeModels(race);
        const float share = _sim ? float(_sim->tickShare()) : 1;
        for (const Economy::Bee &b : economy->bees()) {
            if (!beeShown(b) || (key && _fog && !_fog->seenAt(b.x, b.y, _playerSlot)))
                continue;
            float x = b.x;
            float y = b.y;
            float heading = b.heading;
            float lift = beeHeight(b);
            float pitch = b.pitch;
            if (const auto it = _play.beesBefore.find(key | b.id);
                it != _play.beesBefore.end() && maths::hypot(x - it->second[0], y - it->second[1]) < 2500) {
                const auto [x0, y0, heading0, lift0, pitch0] = it->second;
                x = x0 + (x - x0) * share, y = y0 + (y - y0) * share;
                heading = heading0 + std::remainder(heading - heading0, 2 * 3.14159265f) * share;
                lift = lift0 + (lift - lift0) * share;
                pitch = pitch0 + (pitch - pitch0) * share;
            }
            // (A construction or cargo bee's height is the world's: its
            // lift over the ground where it's drawn.)
            if (!b.worker)
                lift = std::max(0.0f, lift - (_world ? _world->groundAt(x, y) : 0));
            const char *model = b.worker ? models.worker : b.cargo ? models.cargo : models.construction;
            UnitDraw d{model, x, y, heading};
            d.lift = lift;
            d.pitch = pitch; // (leaving a site: its working pose, eased level)
            draw.push_back(d);
            for (size_t k = 0; k < b.pods.size(); ++k) {
                // (A cargo bee's in its bays, the bay's LOCK point on the
                // pod's pickup point, turned as the bee faces:
                // Economy::podHang; a worker bee's under it.)
                int bay = int(k);
                for (const Economy::Pod &p : economy->pods())
                    if (p.id == b.pods[k])
                        bay = p.bay;
                const auto hang = b.cargo ? Economy::podHang(race, bay, heading) : std::array<float, 3>{0, 0, -400};
                UnitDraw c{models.pod, x + hang[0], y + hang[1], heading};
                c.lift = std::max(0.0f, lift + hang[2]);
                draw.push_back(c);
            }
        }
        // The cargo pods standing on the yards.
        for (const Economy::Pod &p : economy->pods())
            if (p.state == Economy::Pod::kParked && (!key || !_fog || _fog->seenAt(p.x, p.y, _playerSlot)))
                draw.push_back({models.pod, p.x, p.y, p.facing});
    }
    // The pods a mission starts with lying about (J4's), each its race's,
    // where the fog has seen them.
    if (_sim)
        for (const StartPod &p : startPods(_sim->mission())) {
            const float x = float(p.b) / 8 * kBlockUnits;
            const float y = float(p.a) / 8 * kBlockUnits;
            if (!_fog || _fog->seenAt(x, y, _playerSlot))
                draw.push_back({beeModels(p.side).pod, x, y, 0});
        }
    _view.setUnits(std::move(draw));
}

std::vector<const BuildingType *> Mission::buildMenu() const {
    std::vector<const BuildingType *> out;
    if (!_economy)
        return out;
    const char side = this->side();
    // What can be built now, as the game's menu offers it: buildings the
    // side has a model for. Upgrades and add-ons are never in it (the race
    // build lists, 0x4bcbe0-0x4bd8f0, hold buildings alone): they're on
    // their building's own page (upgradesOffered).
    for (const BuildingType &t : buildingTypes())
        if (t.upgradeOf.empty() && _economy->available(t) && !buildingModel(t.id, side).empty())
            out.push_back(&t);
    std::stable_sort(out.begin(), out.end(),
                     [](const BuildingType *a, const BuildingType *b) { return menuRank(a->id) < menuRank(b->id); });
    return out;
}

// The upgrades and add-ons the side may order now (each building's class
// list, 0x5fd080, shown by 0x5b8e60: its prerequisites counted).
std::vector<const BuildingType *> Mission::upgradesOffered() const {
    std::vector<const BuildingType *> out;
    if (!_economy)
        return out;
    for (const BuildingType &t : buildingTypes())
        if (!t.upgradeOf.empty() && _economy->available(t))
            out.push_back(&t);
    std::stable_sort(out.begin(), out.end(),
                     [](const BuildingType *a, const BuildingType *b) { return menuRank(a->id) < menuRank(b->id); });
    return out;
}

std::vector<const VehicleType *> Mission::vehicleMenu() const {
    std::vector<const VehicleType *> out = _economy ? _economy->vehicleMenu() : std::vector<const VehicleType *>{};
    std::stable_sort(out.begin(), out.end(), [](const VehicleType *a, const VehicleType *b) {
        const CombatType *ta = combatType(a->type);
        const CombatType *tb = combatType(b->type);
        return menuRank(ta ? ta->name : "") < menuRank(tb ? tb->name : "");
    });
    return out;
}

void Mission::choose(const BuildingType &t) {
    if (!_economy || !_economy->available(t))
        return;
    if (!t.upgradeOf.empty()) {
        // An upgrade or add-on goes on its building at once, its model
        // (where it has one) on the building: the building selected if it
        // can take it, else the first of its kind still without it (each
        // building has its own, docs/engines/newworlds/systems/construction.md#upgrades-and-add-ons). One the
        // stock can't pay is refused, with Engineering's report.
        const ColonyStructure *picked = structureOf(_play.selectedBuilding);
        if (const ColonyStructure *s = _economy->structure(_economy->hostFor(t, picked ? picked->id : 0))) {
            if (!_economy->affordable(t)) {
                _economy->order(t.id, s->x, s->y, 0, 0);
            } else if (_colony && _colony->add(t.id)) {
                const ColonyBuilding &c = _colony->buildings().back();
                _sim->placeUpgrade(t.id, c.model, c.a, c.b, s->x, s->y);
                showColony();
            } else if (_colony && buildingModel(t.id, side()).empty()) {
                // Shown on its own building's spot.
                const auto &ids = _sim->structureIds();
                for (size_t i = 0; i < ids.size() && i < _sim->colony().size(); ++i)
                    if (ids[i] == s->id) {
                        const ColonyBuilding &c = _sim->colony()[i];
                        _sim->placeUpgrade(t.id, "", c.a, c.b, s->x, s->y);
                        break;
                    }
            }
        }
        _play.buildMenu = false;
        return;
    }
    _play.placing = t.id;
    _play.buildMenu = false;
    _play.ghostA = _play.ghostB = -1;
    updateGhost();
}

// The hologram follows the pointer, on the tile grid, green where the
// building can go; gone while the pointer is over a panel (or the
// full-screen Tricorder is up), the map under it not to be built on.
void Mission::updateGhost() {
    if (_play.placing.empty() || !_colony)
        return;
    float x = 0;
    float y = 0;
    int a = -1;
    int b = -1;
    bool ok = false;
    if ((!_playing || (!_play.tricorderFull && panelAt(_mouseX, _mouseY) < 0)) &&
        _view.screenToGround(_mouseX, _mouseY, x, y)) {
        const int pa = int(y / kBlockUnits * 8);
        const int pb = int(x / kBlockUnits * 8);
        // In play, the game's own test (docs/engines/newworlds/systems/construction.md#building-placement).
        if (_sim ? !_sim->placementSpot(_play.placing, x, y, a, b, ok)
                 : !_colony->spotAt(_play.placing, pa, pb, a, b, ok))
            a = b = -1;
    }
    if (a == _play.ghostA && b == _play.ghostB && ok == _play.ghostOk)
        return;
    _play.ghostA = a, _play.ghostB = b, _play.ghostOk = ok;
    _view.setGhost(a < 0 ? std::string() : buildingModel(_play.placing, side()), a, b, ok);
}

void Mission::placeBuilding() {
    if (_play.placing.empty() || !_colony || !_economy || !_play.ghostOk || _play.ghostA < 0)
        return;
    if (!_sim ||
        _sim->placeBuilding(_play.placing, buildingModel(_play.placing, side()), _play.ghostA, _play.ghostB) < 0)
        return;
    _colony->put(_play.placing, _play.ghostA, _play.ghostB);
    _play.placing.clear();
    _view.setGhost({}, 0, 0, false);
    showColony();
}

// The door component's sound (0x5d86f0's last argument, +0x564: the
// handle its object's maker passes, by the maker's race, from the sound
// table 0x64f458): fedactor's fvdopn (0x0b000112, handle 0x857628),
// kliactor's khdopn (0x0c0000da, 0x857654), romactor's rvdopn
// (0x0d0000c5, 0x857658), the natives' forbuild mporopn (0x12000064,
// 0x857674). The buildings' makers pass them by race, and so do the
// unarmed transports' (their door, the kind-0x13 sheet: type 55's maker
// 0x5884df fvdopn, 88's 0x588735 khdopn, 89's 0x58898b rvdopn; the
// registrations 0x5a7079, 0x5a85d7, ..., class 0x80). It plays on the first
// opening step (0x5d89bd: not again till a shutting step finds the door
// shut) and on the first shutting step after one that wasn't (0x5d8a43).
// Its emitter (0x619550) is made with volume 127 (0x619c10) and its +4
// set to 0.4 (0x5d87f0): the distance scale of the positional volume,
// (65536 - distance / (+4 x +8)) x 127 / 65536 (0x6196d0 -> 0x6199f0;
// +8 is set as it plays, 127 / the mixer's +0x48 above 127, else 1,
// 0x619d73: taken as 1, as for Reluva's other positional sounds), so a
// door is heard to 26214 off: playAt's gain 0.4. The emitter's place is the
// object's when it was made (0x5d87fc copies its +0x2c; nothing moves it
// after), so a transport's door sounds from where it was made: here,
// where its door was first seen.
void Mission::doorSound(int unit, int frame) {
    PlayUi::DoorShown &d = _play.doors[unit];
    const int was = d.frame;
    d.frame = frame;
    const Unit *u = _world ? _world->unit(unit) : nullptr;
    if (u && !d.placed)
        d.placed = true, d.x = u->x, d.y = u->y;
    bool play = false;
    if (frame > was) {
        play = !d.opened;
        d.opened = true, d.shutting = false;
    } else if (frame < was) {
        play = !d.shutting;
        d.shutting = true;
    }
    if (frame == 0 && d.shutting)
        d.opened = false;
    if (!play || !u)
        return;
    // (A transport's by its type's maker; a building's by its side.)
    const char race = u->type == 55 ? 'F' : u->type == 88 ? 'K' : u->type == 89 ? 'R' : u->side;
    playAt(race == 'F'   ? "fedactor.cat"
           : race == 'K' ? "kliactor.cat"
           : race == 'R' ? "romactor.cat"
                         : "forbuild.cat",
           race == 'F'   ? "fvdopn"
           : race == 'K' ? "khdopn"
           : race == 'R' ? "rvdopn"
                         : "mporopn",
           d.x, d.y, 0.4f);
}

void Mission::showProgress() {
    // The other sides' sites; one finished loses its bee.
    const size_t own = _buildingsShown - _play.otherBuildings.size();
    bool finished = false;
    // The unarmed transports' doors (types 55, 88, 89), as their plans step
    // them (MissionSim::runTransports).
    if (_world)
        for (const Unit &u : _world->units())
            if (!u.building && (u.type == 55 || u.type == 88 || u.type == 89))
                doorSound(u.id, u.door);
    // (Their doors, as their colonies' bees and roll-outs work them.)
    if (_sim)
        for (size_t i = 0; i < _play.otherBuildings.size(); ++i) {
            const int frame = _sim->ai().doorOf(_play.otherBuildings[i].first);
            _view.setBuildingFrame(own + i, frame);
            doorSound(_play.otherBuildings[i].first, frame);
        }
    for (size_t i = 0; _world && i < _play.otherBuildings.size(); ++i) {
        const Unit *u = _world->unit(_play.otherBuildings[i].first);
        if (!u)
            continue;
        // An AI colony's site: its sections and the bees at work on it, as
        // the player's.
        const auto [economy, structure] =
            _sim ? _sim->ai().structureOf(u->id) : std::pair<const Economy *, int>{nullptr, 0};
        const ColonyStructure *c = economy ? economy->structure(structure) : nullptr;
        if (c && c->progress < 1) {
            const std::array<float, 4> shares = economy->sectionShares(*c);
            _view.setBuildingProgress(own + i, c->progress, economy->beesAt(c->id), &shares);
            _play.otherBuildings[i].second = u->built;
        } else if (u->built != _play.otherBuildings[i].second) {
            finished = finished || u->built >= 1;
            _play.otherBuildings[i].second = u->built;
            _view.setBuildingProgress(own + i, u->built);
        }
    }
    if (finished) {
        showColony();
        return;
    }
    if (!_economy)
        return;
    const auto &all = _economy->structures();
    for (size_t i = 0; i < structureIds().size(); ++i)
        for (const ColonyStructure &c : all)
            if (c.id == structureIds()[i]) {
                const std::array<float, 4> shares = _economy->sectionShares(c);
                _view.setBuildingProgress(i, c.progress, _economy->beesAt(c.id), &shares);
                _view.setBuildingFrame(i, c.door);
                if (i < colonyObjects().size())
                    doorSound(colonyObjects()[i], c.door);
                if (Unit *u = _world && i < colonyObjects().size() && colonyObjects()[i] > 0
                                  ? _world->unit(colonyObjects()[i])
                                  : nullptr) {
                    u->built = c.progress;
                    u->efficiency = _economy->efficiency(c);
                }
            }
}

} // namespace reluva::newworlds
