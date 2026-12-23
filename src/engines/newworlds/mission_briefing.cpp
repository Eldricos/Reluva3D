// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/mdl.h"
#include "engines/newworlds/briefing_data.h"
#include "engines/newworlds/mission_ui.h"
#include "engines/newworlds/mission_surface.h"
#include "engines/newworlds/model_render.h"
#include "engines/newworlds/star_system.h"
#include "engines/newworlds/start_data.h"
#include "engines/newworlds/view3d.h"
#include "engines/newworlds/viewers.h"
#include "engines/newworlds/ai_sides.h"
#include "engines/newworlds/selection_sets.h"

#include "graphics/font.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace reluva::newworlds {

void MissionViewer::startBriefing() {
    if (script_.empty())
        return;
    savedColouring_ = map_.colouring();
    // The level's world as it starts, for the map views to show (its
    // sides' buildings and vehicles, where play will start them).
    if (hasMap_ && !playing_) {
        ColonyMap ground{[this](int bx, int by) { return map_.depositAt(bx, by); },
                         [this](int bx, int by) { return map_.depositAmount(bx, by); }};
        briefingWorld_ = std::make_unique<MissionSim>(missions_[size_t(current_)].shortName, side(), map_.terrain(), ground,
                                                      map_.blocksWide(), map_.blocksHigh(),
                                                      colony_ ? colony_->buildings() : std::vector<ColonyBuilding>{},
                                                      carried_);
        showColony();
        // The briefing's ground units the steps follow, in its world from
        // the start on their rounds (F1's geology scout, the level's
        // "~Geology Scout", its order Briefing_Geology_scan_Patrol: a
        // computer-only object in the game's world, surveying as it goes).
        sceneUnits_.clear();
        const int me = briefingWorld_->playerSlot();
        for (int i = 0; const BriefingScene* sc = briefingScene(i); ++i) {
            const CombatType* ct = combatType(sc->type);
            if (!ct || ct->building || ct->race != side() || sc->height > 0 || sc->type == 6 || sc->type == 93 || sc->type == 94 ||
                sc->type == 38 || !std::any_of(script_.begin(), script_.end(), [&](const BriefingStep& st) { return st.scene == i; }))
                continue;
            const int id = spawnObject(briefingWorld_->world(), me, side(), *ct, float(sc->b) / 8 * MapViewer::kBlockUnits,
                                       float(sc->a) / 8 * MapViewer::kBlockUnits, "");
            if (id > 0)
                sceneUnits_[i] = {id, 0};
        }
    }
    briefingSimMs_ = 0;
    running_ = true;
    briefing_ = true;
    scene_ = -1; // its scenes start afresh
    cameraDistances_.clear(); // (and its cameras)
    stepCamera_.clear();
    startStep(0);
}

// The starting world's vehicles, each side's where play starts them (the
// cloaked ones of other sides unseen).
std::vector<MapViewer::UnitDraw> MissionViewer::briefingVehicles() const {
    std::vector<MapViewer::UnitDraw> out;
    if (!briefingWorld_)
        return out;
    const int me = briefingWorld_->playerSlot();
    for (const Unit& u : briefingWorld_->world().units()) {
        if (u.building || u.kind.model.empty() || u.flies || (u.cloaked && u.slot != me))
            continue;
        MapViewer::UnitDraw d{u.kind.model, u.x, u.y, u.heading};
        d.layer = u.layer;
        if (const CombatType* ct = combatType(u.type); ct && ct->scale > 0)
            d.scale = ct->scale;
        out.push_back(d);
    }
    return out;
}

// STNW.exe's orbit camera (mode 1, 0x5d28d9): the eye R along the
// object's facing and 7.5 R out at angle t, R (1.25 cos t + 1.5) above
// its origin, looking at it; t a turn every 256 ticks (0x100 of 65536 a
// tick at 20 a second: 12.8 s), starting on the +x side (2.75 R up, about 20 degrees down) and
// dipping to 0.25 R on the far side. R: its model's bounds radius x its
// scale; the distance 2000 of the camera's 1000 (k 2.5) for ground views.
// The camera's eye put where it's wanted: outright (lag 0 or 2), or (a
// lag-1 step's: F1009, F1014) eased there a tick at a time (0x5d4ce2):
// while it's at least its speed v away, v rises by at most 10 a tick
// towards sqrt(20 d) + the object's speed (0 here) and the eye moves v
// towards its place; nearer, it's set there (v kept).
// The camera tick's last step, in every mode (0x5d56f0), after the view's
// set: the eye lifted to 800 over the ground under it and under the point
// 800 ahead along its view (0x625850); only if it was lifted, the view
// turned back if its object (A) is now more than half the field (3640 of
// 65536) off it, and then by just the excess.
void MissionViewer::liftEye(float ax, float ay, float az, float& ex, float& ey, float& ez, float& vx, float& vy, float& vz) {
    const float floor = std::max(map_.heightAt(ex, ey), map_.heightAt(ex + vx * 800, ey + vy * 800) - vz * 800);
    // (Turned back only when it was lifted, 0x5d56f0's +0x196.)
    if (ez >= floor + 800)
        return;
    ez = floor + 800;
    float wx = ax - ex, wy = ay - ey, wz = az - ez;
    const float wl = std::sqrt(wx * wx + wy * wy + wz * wz);
    if (wl < 1)
        return;
    wx /= wl, wy /= wl, wz /= wl;
    constexpr float kUnit = 6.2831853f / 65536, kHalfField = 3640 * kUnit;
    const float a = std::acos(std::clamp(vx * wx + vy * wy + vz * wz, -1.0f, 1.0f));
    if (a <= kHalfField)
        return;
    // (Turned by the excess, in their plane.)
    const float step = a - kHalfField, sa = std::sin(a);
    const float f0 = std::sin(a - step) / sa, f1 = std::sin(step) / sa;
    vx = vx * f0 + wx * f1, vy = vy * f0 + wy * f1, vz = vz * f0 + wz * f1;
    const float l = std::sqrt(vx * vx + vy * vy + vz * vz);
    vx /= l, vy /= l, vz /= l;
}

namespace {
// One vector of a lag-1 camera eased a tick towards where it's wanted
// (0x514eb0, its arguments 128 and 2): turned about the axis from it to
// the target (the other vector of the camera, `other`, if the two are
// parallel, 0x514f77), set on the target once within 64 of a turn's
// 65536 (its spin then a unit along the axis, 0x515098); else its spin, a
// vector along the turn's axis, moved towards sqrt(2 x 128 x the angle
// left) along that axis by at most 128 x 2 a tick, and the vector turned
// about the spin's own axis by its length less 64 (all of it under 64): it
// carries its momentum and may overshoot, put right the next tick. Both
// unit vectors.
void easeTurn(float& vx, float& vy, float& vz, float tx, float ty, float tz, float& sx, float& sy, float& sz, float ox, float oy,
              float oz) {
    constexpr float kUnit = 6.2831853f / 65536;
    const float angle = std::acos(std::clamp(vx * tx + vy * ty + vz * tz, -1.0f, 1.0f)) / kUnit;
    float kx = vy * tz - vz * ty, ky = vz * tx - vx * tz, kz = vx * ty - vy * tx;
    float kl = std::sqrt(kx * kx + ky * ky + kz * kz);
    if (kl <= 1e-6f)
        kx = ox, ky = oy, kz = oz, kl = std::sqrt(kx * kx + ky * ky + kz * kz);
    if (kl <= 1e-6f)
        return; // (no axis at all: left as it is, 0x5150ee)
    kx /= kl, ky /= kl, kz /= kl;
    if (angle <= 64) {
        vx = tx, vy = ty, vz = tz;
        sx = kx, sy = ky, sz = kz;
        return;
    }
    const float want = std::sqrt(256.0f * angle);
    float cx = kx * want - sx, cy = ky * want - sy, cz = kz * want - sz;
    if (const float cl = std::sqrt(cx * cx + cy * cy + cz * cz); cl > 256)
        cx *= 256 / cl, cy *= 256 / cl, cz *= 256 / cl;
    sx += cx, sy += cy, sz += cz;
    const float w = std::sqrt(sx * sx + sy * sy + sz * sz);
    if (w < 1e-6f)
        return;
    const float turn = (w >= 64 ? w - 64 : w) * kUnit;
    const float ux = sx / w, uy = sy / w, uz = sz / w;
    // (Rodrigues: the vector turned about the spin's axis.)
    const float c = std::cos(turn), sn = std::sin(turn), dot = ux * vx + uy * vy + uz * vz;
    const float rx = vx * c + (uy * vz - uz * vy) * sn + ux * dot * (1 - c);
    const float ry = vy * c + (uz * vx - ux * vz) * sn + uy * dot * (1 - c);
    const float rz = vz * c + (ux * vy - uy * vx) * sn + uz * dot * (1 - c);
    const float rl = std::sqrt(rx * rx + ry * ry + rz * rz);
    vx = rx / rl, vy = ry / rl, vz = rz / rl;
}
} // namespace

// A lag-1 camera's view and then its up eased a tick (0x5d4ff6-0x5d507c):
// the view towards its object (easeTurn, its spin +0xb8, the up its
// fallback axis), the up towards the up it wants (its own spin +0xdc, the
// view as it was its fallback): world up in modes 0, 3, 4 and 13, the
// object's own up in 1, 2 and 7-12 (the byte table 0x5d539c; +0x80,
// copied at 0x5d2464), world up for every object a lag-1 step has (F1009's
// hub, F1014's hangar, standing level). Then the new view kept and the up
// made square to it (0x4ece10: less its part along the view) and both
// normalized. The up thus tilts with a sideways swing of the view and eases
// back level after it: a little roll.
void MissionViewer::turnView(float tx, float ty, float tz) {
    float wx = tx - lagX_, wy = ty - lagY_, wz = tz - lagZ_;
    const float wl = std::sqrt(wx * wx + wy * wy + wz * wz);
    if (wl < 1e-3f)
        return;
    wx /= wl, wy /= wl, wz /= wl;
    if (lagDirX_ == 0 && lagDirY_ == 0 && lagDirZ_ == 0) {
        lagDirX_ = wx, lagDirY_ = wy, lagDirZ_ = wz;
        spinX_ = spinY_ = 0, spinZ_ = 1;
        lagUpX_ = lagUpY_ = 0, lagUpZ_ = 1, upSpinX_ = upSpinY_ = upSpinZ_ = 0;
        return;
    }
    float vx = lagDirX_, vy = lagDirY_, vz = lagDirZ_;
    easeTurn(vx, vy, vz, wx, wy, wz, spinX_, spinY_, spinZ_, lagUpX_, lagUpY_, lagUpZ_);
    float ux = lagUpX_, uy = lagUpY_, uz = lagUpZ_;
    easeTurn(ux, uy, uz, 0, 0, 1, upSpinX_, upSpinY_, upSpinZ_, lagDirX_, lagDirY_, lagDirZ_);
    lagDirX_ = vx, lagDirY_ = vy, lagDirZ_ = vz;
    const float along = ux * vx + uy * vy + uz * vz;
    ux -= along * vx, uy -= along * vy, uz -= along * vz;
    if (const float ul = std::sqrt(ux * ux + uy * uy + uz * uz); ul > 1e-6f)
        lagUpX_ = ux / ul, lagUpY_ = uy / ul, lagUpZ_ = uz / ul;
}

// The roll of a lag-1 camera's up about its view, from the level up (as
// the map's camera takes it: OrbitCamera's), towards its right.
float MissionViewer::lagRoll() const {
    const float fx = lagDirX_, fy = lagDirY_, fz = lagDirZ_;
    float rx = fy, ry = -fx; // (forward x world up)
    const float rl = std::hypot(rx, ry);
    if (rl < 1e-4f)
        return 0;
    rx /= rl, ry /= rl;
    const float upx = ry * fz, upy = -rx * fz, upz = rx * fy - ry * fx; // (right x forward)
    const float along = lagUpX_ * fx + lagUpY_ * fy + lagUpZ_ * fz;
    const float ux = lagUpX_ - along * fx, uy = lagUpY_ - along * fy, uz = lagUpZ_ - along * fz;
    return std::atan2(ux * rx + uy * ry, ux * upx + uy * upy + uz * upz);
}

void MissionViewer::placeEye(float tx, float ty, float tz, float ex, float ey, float ez, uint64_t nowMs) {
    if (!lagged_) {
        // (Its view straight at its look-at point, then lifted.)
        const float dx = tx - ex, dy = ty - ey, dz = tz - ez, l = std::sqrt(dx * dx + dy * dy + dz * dz);
        float vx = l > 1 ? dx / l : 1, vy = l > 1 ? dy / l : 0, vz = l > 1 ? dz / l : 0;
        liftEye(orbitX_, orbitY_, orbitZ_, ex, ey, ez, vx, vy, vz);
        map_.lookFrom(ex + vx * std::max(l, 1.0f), ey + vy * std::max(l, 1.0f), ez + vz * std::max(l, 1.0f), ex, ey, ez);
        return;
    }
    // (The object's speed a tick, from where it was when the eye last
    // moved: 0x5d4ce2 adds it to the eye's wanted speed.)
    const int ticks = nowMs >= lagMs_ ? int((nowMs - lagMs_) / 50) : 0;
    float objSpeed = 0;
    if (ticks > 0 && lagObjSet_)
        objSpeed = std::sqrt((orbitX_ - lagObjX_) * (orbitX_ - lagObjX_) + (orbitY_ - lagObjY_) * (orbitY_ - lagObjY_) +
                             (orbitZ_ - lagObjZ_) * (orbitZ_ - lagObjZ_)) / float(ticks);
    if (ticks > 0)
        lagObjX_ = orbitX_, lagObjY_ = orbitY_, lagObjZ_ = orbitZ_, lagObjSet_ = true;
    while (lagMs_ + 50 <= nowMs) {
        lagMs_ += 50;
        const float dx = ex - lagX_, dy = ey - lagY_, dz = ez - lagZ_, d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d >= lagV_ && d > 0) {
            lagV_ += std::min(10.0f, std::sqrt(20 * d) + objSpeed - lagV_);
            lagX_ += dx / d * lagV_, lagY_ += dy / d * lagV_, lagZ_ += dz / d * lagV_;
        } else {
            lagX_ = ex, lagY_ = ey, lagZ_ = ez;
        }
        turnView(tx, ty, tz); // (every tick, the eye there or not)
        liftEye(orbitX_, orbitY_, orbitZ_, lagX_, lagY_, lagZ_, lagDirX_, lagDirY_, lagDirZ_);
    }
    if (lagDirZ_ == 0 && lagDirX_ == 0 && lagDirY_ == 0)
        turnView(tx, ty, tz);
    const float dist = std::max(1.0f, std::sqrt((tx - lagX_) * (tx - lagX_) + (ty - lagY_) * (ty - lagY_) + (tz - lagZ_) * (tz - lagZ_)));
    map_.lookFrom(lagX_ + lagDirX_ * dist, lagY_ + lagDirY_ * dist, lagZ_ + lagDirZ_ * dist, lagX_, lagY_, lagZ_, lagRoll());
}

void MissionViewer::orbitCamera(uint64_t nowMs) {
    if (shoulder_) {
        placeEye(lookX_, lookY_, lookZ_, wantX_, wantY_, wantZ_, nowMs);
        return;
    }
    // Mode 2 (0x5d2a60): a fixed eye the object passes. A new camera's eye
    // starts 3 R ahead of it along its facing (0x5d028d adds it), 0.8 R up (0x5d01e0); it stays
    // until the object is more than 12000 from it (0x625848), then jumps
    // 10750 ahead along the object's way, 1.5 R to its side and 1.5 R up;
    // always looking at the object, world up its up. (Reluva had orbited.)
    if (mode2_) {
        const float r = orbitR_;
        if (mode2Fresh_) {
            m2X_ = orbitX_ + 3 * r * orbitDirX_, m2Y_ = orbitY_ + 3 * r * orbitDirY_, m2Z_ = orbitZ_ + 0.8f * r;
            mode2Fresh_ = false;
        }
        const float dx = m2X_ - orbitX_, dy = m2Y_ - orbitY_, dz = m2Z_ - orbitZ_;
        if (dx * dx + dy * dy + dz * dz > 12000.0f * 12000.0f)
            m2X_ = orbitX_ + 10750 * orbitDirX_ - 1.5f * r * orbitDirY_, m2Y_ = orbitY_ + 10750 * orbitDirY_ + 1.5f * r * orbitDirX_,
            m2Z_ = orbitZ_ + 1.5f * r;
        placeEye(orbitX_, orbitY_, orbitZ_, m2X_, m2Y_, m2Z_, nowMs);
        return;
    }
    // Modes 8, 11 and 12 (0x5d4b89): circling the object by the camera's
    // own angle, looking at its origin (J3R's scan building and raid
    // building, J1's Taubat colony, R9's hub: mode 1's orbit in Reluva
    // before).
    if (circling_)
        if (const BriefingCamera* cam = stepCamera()) {
            float x = 0, y = 0, z = 0;
            circlingEye(cam->at(nowMs), orbitR_, x, y, z);
            placeEye(orbitX_, orbitY_, orbitZ_, orbitX_ + x, orbitY_ + y, orbitZ_ + z, nowMs);
            return;
        }
    // (0x5d28d9: R along the facing, 3 k R out at the angle, R (0.5 k
    // (cos t + 0.8) + 0.5) up, k = d x 0.00125.)
    const float t = (float(nowMs - orbitStartMs_) / 12800.0f + orbitPhase_) * 6.2831853f;
    const float r = orbitR_, k = orbitK_;
    const float ex = orbitX_ + r * orbitDirX_ + 3 * k * r * std::cos(t);
    const float ey = orbitY_ + r * orbitDirY_ + 3 * k * r * std::sin(t);
    const float ez = orbitZ_ + r * (0.5f * k * (std::cos(t) + 0.8f) + 0.5f);
    placeEye(orbitX_, orbitY_, orbitZ_, ex, ey, ez, nowMs);
}

// The player's objects of these types get a camera as the world loads
// (0x5a6602-0x5a67ee: the hubs and their kin; mode 3, d 1000).
bool MissionViewer::hasLoadCamera(const Unit& u) const {
    static constexpr int kHubCamTypes[] = {23, 28, 43, 102, 109, 110, 265, 268, 271};
    return briefingWorld_ && u.slot == briefingWorld_->playerSlot() &&
           std::find(std::begin(kHubCamTypes), std::end(kHubCamTypes), u.type) != std::end(kHubCamTypes);
}

void MissionViewer::BriefingCamera::made(int m) {
    // (0x5d1e50-0x5d1ee8, then by its mode 0x5d1f06: 11's countdown and
    // factors, 11's and 12's height; 8 and the rest none.)
    mode = m, turns = 0, spin = 0, countdown = 0;
    across = 1.6f, up = 0.4f, height = 0;
    if (m == 11)
        countdown = 50, across = up = 0.6f, height = 500;
    else if (m == 12)
        height = 4000;
}

void MissionViewer::BriefingCamera::run(float ticks) {
    if (ticks <= 0)
        return;
    if (mode == 1)
        turns += ticks / 256; // (0x5d293e)
    if (mode == 11) {
        // (0x5d4b30: counted down each tick, the factors cut the tick it
        // reaches 0, each only while above 0.1.)
        if (countdown > 0 && countdown <= ticks) {
            if (across > 0.1f)
                across -= 0.0125f;
            if (up > 0.1f)
                up -= 0.0125f;
        }
        countdown -= ticks;
    }
    if (mode == 8 || mode == 11 || mode == 12)
        spin += ticks / 256; // (0x5d4b89: 0x100 of 65536 a tick)
    turns -= std::floor(turns), spin -= std::floor(spin);
}

void MissionViewer::BriefingCamera::advance(uint64_t nowMs) {
    if (nowMs > setMs)
        run(float(nowMs - setMs) / 50.0f);
    setMs = std::max(setMs, nowMs);
}

MissionViewer::BriefingCamera& MissionViewer::takeCamera(const std::string& key, bool loadTime, const BriefingStep& s) {
    auto [it, fresh] = cameraDistances_.try_emplace(key);
    BriefingCamera& cam = it->second;
    if (fresh) {
        // (A hub's camera, made as the world loaded in mode 3, its
        // constructor's defaults, its angles still 0: mode 3 turns
        // neither. Else made now in the step's mode.)
        if (!loadTime)
            cam.made(s.cameraMode);
        cam.setMs = nowMs_;
    }
    cam.advance(nowMs_);
    // The step's mode over the camera's (0x5d01e0), its distance code
    // (0x5d2230: 1 2000, 2 800, else kept; every step's code keeps it,
    // 0x4d8059), a ground view forcing 2000 (0x4d808f); then ticked once
    // at once (0x4d80bd).
    cam.mode = s.cameraMode;
    if (s.distance == 1 || s.distance == 2)
        cam.d = s.distance == 1 ? 2000.0f : 800.0f;
    if (s.view == BriefingView::Ground)
        cam.d = 2000;
    cam.run(1);
    return cam;
}

const MissionViewer::BriefingCamera* MissionViewer::stepCamera() const {
    if (stepCamera_.empty())
        return nullptr;
    const auto it = cameraDistances_.find(stepCamera_);
    return it == cameraDistances_.end() ? nullptr : &it->second;
}

void MissionViewer::circlingEye(const BriefingCamera& cam, float r, float& x, float& y, float& z) {
    // (0x5d4b92: R the object's camera radius, 0x5d6080; the offset
    // turned by +0x17c about world z, 0x5167d0, and scaled by d x
    // 0.00125, 0x516380, the cosine the same angle's.)
    const float k = cam.d * 0.00125f, t = cam.spin * 6.2831853f;
    x = k * cam.across * r * std::cos(t);
    y = k * cam.across * r * std::sin(t);
    z = k * (cam.up * r + cam.height) * (std::cos(t) + 3.0f) / 4.0f;
}

void MissionViewer::stopBriefing() {
    if (!running_)
        return;
    running_ = false;
    // In a mission's run, play follows (after its loading box).
    if (flow_ == Flow::Briefing) {
        flow_ = Flow::Starting;
        flowStartMs_ = nowMs_;
    }
    stopClip();
    if (!playing_)
        map_.setUnits({}); // (a scene's unit gone with it)
    orbiting_ = circling_ = false;
    stepCamera_.clear();
    lagged_ = shoulder_ = mode2_ = false;
    if (!playing_)
        map_.setDistanceFog(false);
    if (briefingWorld_) {
        briefingWorld_.reset();
        showColony();
    }
    scene_ = -1;
    map_.setColouring(savedColouring_);
    map_.resetCamera();
    redraw();
    updateTitle();
}

// A briefing scene's unit (briefing_data.h): the mission's briefing script
// flies it from its start along its waypoints, at its height, 100 a tick
// (the shuttles' flight speed). Its model by type: the races' shuttles
// (the Federation's 6, the Romulans' 93, the Klingons' 94 and 38: matched
// by race and speed), else the type's own.
void MissionViewer::flyScene(int index, uint64_t nowMs) {
    const BriefingScene* sc = briefingScene(index);
    if (!sc)
        return;
    auto at = [](int a, int b) { return std::pair{float(b) / 8 * MapViewer::kBlockUnits, float(a) / 8 * MapViewer::kBlockUnits}; };
    const bool craft = sc->type == 6 || sc->type == 93 || sc->type == 94 || sc->type == 38;
    if (scene_ != index) {
        scene_ = index, sceneLeg_ = 0, sceneMs_ = nowMs, sceneStartMs_ = nowMs;
        orbitStartMs_ = nowMs, orbitPhase_ = 0; // (a new object: the orbit starts afresh)
        std::tie(sceneX_, sceneY_) = at(sc->a, sc->b);
        sceneZ_ = std::max(map_.heightAt(sceneX_, sceneY_), sc->height + 1000);
    }
    if (craft) {
        // STNW.exe's move director (0x5b6bb0, 0x5b6e80): a move order to
        // each waypoint in turn (its z the ground there plus the scene's
        // height), each leg T = max(10, its 3-D length / 100) ticks long
        // (0x5f7dd0), flown as a quintic in time (0x5f9790, each tick
        // 0x5fa170) from the shuttle's position, velocity and acceleration
        // to the waypoint, arriving with no acceleration at the next leg's
        // mean velocity (0x5f7e10), at rest at the last; then 100 ticks
        // down to the ground. It starts at rest at its construct's place,
        // at 1000 over the waypoints' height in the world (DEFAULT_SHUTTLE_
        // HEIGHT + 1000; the F1 recording has it low over its plateau, as
        // that height and not over the ground would put it). Its nose along its velocity
        // (0x5f9de0), kept while it is still.
        struct P {
            double x, y, z;
        };
        std::vector<P> pts{{sceneX_, sceneY_, sceneZ_}};
        {
            const auto [x0, y0] = at(sc->a, sc->b);
            pts[0] = {x0, y0, std::max(double(map_.heightAt(x0, y0)), double(sc->height) + 1000)};
        }
        for (int i = 0; i < sc->ways; ++i) {
            const auto [wx, wy] = at(sc->way[i][0], sc->way[i][1]);
            pts.push_back({wx, wy, map_.heightAt(wx, wy) + sc->height});
        }
        pts.push_back({pts.back().x, pts.back().y, double(map_.heightAt(float(pts.back().x), float(pts.back().y)))});
        const size_t legs = pts.size() - 1;
        std::vector<double> T(legs);
        for (size_t i = 0; i < legs; ++i)
            T[i] = i + 1 == legs ? 100.0
                                 : std::max(10.0, std::round(std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].y - pts[i].y,
                                                                        pts[i + 1].z - pts[i].z) / 100.0));
        double t = double(nowMs - sceneStartMs_) / 50.0; // ticks
        P v0{0, 0, 0}, a0{0, 0, 0}, pos = pts.back(), vel{0, 0, 0};
        for (size_t i = 0; i < legs; ++i) {
            const P &p0 = pts[i], &p1 = pts[i + 1];
            P v1{0, 0, 0};
            if (i + 2 < legs) // (the last waypoint's leg ends at rest, as the landing does)
                v1 = {(pts[i + 2].x - p1.x) / T[i + 1], (pts[i + 2].y - p1.y) / T[i + 1], (pts[i + 2].z - p1.z) / T[i + 1]};
            const double L = T[i];
            auto axis = [&](double q0, double w0, double b0, double q1, double w1, double tt, double& q, double& w) {
                const double c3 = (20 * (q1 - q0) - (8 * w1 + 12 * w0) * L - 3 * b0 * L * L) / (2 * L * L * L);
                const double c4 = (30 * (q0 - q1) + (14 * w1 + 16 * w0) * L + 3 * b0 * L * L) / (2 * L * L * L * L);
                const double c5 = (12 * (q1 - q0) - 6 * (w1 + w0) * L - b0 * L * L) / (2 * L * L * L * L * L);
                q = q0 + tt * (w0 + tt * (b0 / 2 + tt * (c3 + tt * (c4 + tt * c5))));
                w = w0 + tt * (b0 + tt * (3 * c3 + tt * (4 * c4 + tt * 5 * c5)));
            };
            if (t < L) {
                axis(p0.x, v0.x, a0.x, p1.x, v1.x, t, pos.x, vel.x);
                axis(p0.y, v0.y, a0.y, p1.y, v1.y, t, pos.y, vel.y);
                axis(p0.z, v0.z, a0.z, p1.z, v1.z, t, pos.z, vel.z);
                break;
            }
            t -= L, v0 = v1, a0 = {0, 0, 0};
        }
        sceneX_ = float(pos.x), sceneY_ = float(pos.y), sceneZ_ = float(pos.z);
        if (std::hypot(vel.x, vel.y) > 0.01)
            sceneHeading_ = float(std::atan2(vel.y, vel.x));
    }
    // A ground unit in the briefing's world: where it is there.
    const auto worldUnit = sceneUnits_.find(index);
    const Unit* wu = worldUnit != sceneUnits_.end() && briefingWorld_ ? briefingWorld_->world().unit(worldUnit->second.first) : nullptr;
    if (wu) {
        sceneX_ = wu->x, sceneY_ = wu->y, sceneHeading_ = wu->heading;
        sceneMs_ = nowMs;
    }
    // A ground unit at its own pace, round its patrol's points (F1's
    // geology scout).
    const ObjectType* ot = craft || wu ? nullptr : objectType(sc->type);
    double left = double(nowMs - sceneMs_) / 1000 * (ot && ot->pace > 0 ? kPaceSpeed * ot->pace : 2000); // units to go
    sceneMs_ = nowMs;
    float heading = 0;
    while (!craft && !wu && left > 0 && sc->ways > 0) {
        if (!craft)
            sceneLeg_ %= sc->ways;
        const auto [wx, wy] = at(sc->way[sceneLeg_][0], sc->way[sceneLeg_][1]);
        const float dx = wx - sceneX_, dy = wy - sceneY_, d = std::hypot(dx, dy);
        if (d > 1)
            heading = std::atan2(dy, dx);
        if (d <= left) {
            sceneX_ = wx, sceneY_ = wy, left -= d, ++sceneLeg_;
        } else {
            sceneX_ += dx / d * float(left), sceneY_ += dy / d * float(left), left = 0;
        }
    }
    if (!craft && heading != 0)
        sceneHeading_ = heading;
    std::string model = sc->type == 6 ? "geo/fed/shuttle.geo"
                        : sc->type == 93 ? "geo/rom/rs.geo"
                        : sc->type == 94 || sc->type == 38 ? "geo/kln/kcs.geo"
                                                           : "";
    if (model.empty())
        if (const CombatType* t = combatType(sc->type))
            model = t->model;
    MapViewer::UnitDraw d{model, sceneX_, sceneY_, sceneHeading_};
    d.lift = craft ? std::max(0.0f, sceneZ_ - map_.heightAt(sceneX_, sceneY_)) : sc->height;
    std::vector<MapViewer::UnitDraw> units = briefingVehicles();
    if (!wu)
        units.push_back(d); // (else drawn as the world's)
    map_.setUnits(std::move(units));
    // The step's camera (STNW.exe's step start, 0x4d7930: its object the
    // scene's unit): a shuttle's steps the orbit, mode 1 (orbitCamera),
    // round the shuttle as it flies, its direction its flight's, no lag
    // (the steps' flag 2), the orbit carried on while the next step names
    // the same shuttle; a ground unit's (F1's geology scout, F3's) mode
    // 13, over its shoulder towards its goal (0x5d27ec): the eye 3 R back
    // from the unit, raised by twice its height, along the line from its
    // goal, looking at the goal.
    // (R the model's radius x its scale, no floor: 0x5d6080.)
    const float modelR = map_.modelRadius(model), r = modelR > 0 ? modelR : 200.0f;
    const float ground = map_.heightAt(sceneX_, sceneY_);
    const BriefingStep* st = step_ >= 0 && size_t(step_) < script_.size() ? &script_[size_t(step_)] : nullptr;
    // Mode 13 from the scene's unit (F1012's geology scout towards the
    // Taubat mine, J4R010's and R2007's shuttles): towards the step's
    // second set's first member, where the starting world has it.
    float gx = 0, gy = 0, gLift = 0;
    bool toward = false;
    if (st && st->cameraMode == 13 && !st->towardSet.empty() && briefingWorld_) {
        const std::string label = selectionSetLabel(st->towardSet);
        for (int slot = 0; slot < 7 && !toward; ++slot)
            for (const Unit& u : briefingWorld_->world().units())
                if (u.slot == slot && u.label == label) {
                    gx = u.x, gy = u.y, gLift = u.building ? 0.0f : briefingWorld_->world().liftOf(u), toward = true;
                    break;
                }
    }
    if (!toward && !craft) {
        // (Else a ground unit looks the way its patrol ends.)
        std::tie(gx, gy) = sc->ways > 0 ? at(sc->way[sc->ways - 1][0], sc->way[sc->ways - 1][1])
                                        : std::pair{sceneX_ + std::cos(sceneHeading_), sceneY_ + std::sin(sceneHeading_)};
        toward = true;
    }
    if (!toward) {
        orbitX_ = sceneX_, orbitY_ = sceneY_, orbitZ_ = ground + d.lift, orbitR_ = r;
        orbitDirX_ = std::cos(sceneHeading_), orbitDirY_ = std::sin(sceneHeading_);
        // (A ground view's d, 2000; a relief's camera's 1000.)
        orbitK_ = st && st->view != BriefingView::Ground ? 1.25f : 2.5f;
        orbitCamera(nowMs);
    } else {
        // (0x5d27ec: A the unit raised by twice its model's top, the eye
        // 3 R beyond it along the line from the other's base, looking at
        // the other's origin, 0x5d28ce; then lifted, 0x5d56f0.)
        const float az = ground + d.lift + 2 * map_.modelTop(model), gz = map_.heightAt(gx, gy);
        const float dx = sceneX_ - gx, dy = sceneY_ - gy, dz = az - gz;
        const float len = std::max(1.0f, std::sqrt(dx * dx + dy * dy + dz * dz));
        float ex = sceneX_ + 3 * r * dx / len, ey = sceneY_ + 3 * r * dy / len, ez = az + 3 * r * dz / len;
        const float lz = gz + gLift;
        const float vl = std::max(1.0f, std::sqrt((gx - ex) * (gx - ex) + (gy - ey) * (gy - ey) + (lz - ez) * (lz - ez)));
        float vx = (gx - ex) / vl, vy = (gy - ey) / vl, vz = (lz - ez) / vl;
        liftEye(sceneX_, sceneY_, ground + d.lift, ex, ey, ez, vx, vy, vz);
        map_.lookFrom(ex + vx * vl, ey + vy * vl, ez + vz * vl, ex, ey, ez);
    }
    dirty_ = true;
}

void MissionViewer::startStep(int step) {
    if (step >= int(script_.size())) {
        if (flow_ == Flow::Briefing)
            return; // the last scene stays up until MISSION
        stopClip();
        stopBriefing();
        return;
    }
    stopClip();
    // After a held step the script sets the briefing's shuttle off from its
    // start (briefing.h): its flight starts afresh with this step.
    if (step > 0 && step == step_ + 1 && script_[size_t(step_)].hold)
        scene_ = -1;
    step_ = step;
    stepStartMs_ = nowMs_;
    const BriefingStep& s = script_[size_t(step)];
    stepCamera_.clear(), circling_ = false;
    mode2_ = s.cameraMode == 2, mode2Fresh_ = true;
    if (s.scene < 0 && !playing_)
        map_.setUnits(briefingVehicles());
    // The relief and the Tricorder drawn as the step's scene says, the
    // ground's classes from the map's deposits (nobody's view yet).
    map_.setTricorder(side(),
                      [this](int bx, int by) {
                          const int kind = map_.depositAt(bx, by);
                          return kind >= 1 && kind <= 6 && map_.depositAmount(bx, by) > 0 ? 1 + kind : 0;
                      },
                      {});
    // (Each step sets the scheme, zoom and view of both Tricorders.)
    map_.setTricorderScheme(s.scheme);
    tricorderZoom_ = std::clamp(s.zoom, 0, 2);
    tricorderView_ = std::clamp(s.tricorderView, 0, 3);
    stepOnMap_ = hasMap_ && (s.view == BriefingView::Ground || s.view == BriefingView::Relief);
    briefingGround_.clear();
    if (stepOnMap_) {
        map_.setColouring(0); // (a relief step's Tricorder is drawn over it: drawBriefingTricorder)
        map_.lookAt(s.siteA, s.siteB, s.view == BriefingView::Ground);
        lastTurnMs_ = nowMs_;
        // A ground step circles the object at its site (the game names an
        // object, a building or unit; Reluva's steps keep its place): the
        // starting world's nearest within a block, else a point of radius
        // 1000 on the ground there.
        // (A relief step too: its camera mode is the same orbit, 1, and the
        // Tricorder's sheet lies round that camera's eye, 0x531f40, its
        // scene box the camera's view: J6F008 circles the Romulan hub.)
        orbiting_ = s.siteA >= 0 && s.scene < 0;
        lagged_ = shoulder_ = false;
        map_.setDistanceFog(true);
        if (orbiting_) {
            // The starting world's object nearest a point (within a block),
            // its origin (raised by its model's depth, as the game stands
            // it), radius, top and facing.
            struct Obj {
                int id = 0;
                bool found = false;
                float x = 0, y = 0, z = 0, r = 1000, top = 0, heading = 0;
                bool hubCam = false; // it has the camera the game gives the player's hubs as they load
            };
            auto objectAt = [&](float px, float py) {
                Obj o;
                o.x = px, o.y = py;
                const Unit* best = nullptr;
                float bestD = MapViewer::kBlockUnits;
                if (briefingWorld_)
                    for (const Unit& u : briefingWorld_->world().units())
                        if (!u.kind.model.empty())
                            if (const float d = std::hypot(u.x - px, u.y - py); d < bestD)
                                bestD = d, best = &u;
                float lift = 0;
                if (best) {
                    const CombatType* ct = combatType(best->type);
                    const float scale = ct && ct->scale > 0 ? ct->scale : 1.0f;
                    const float r = map_.modelRadius(best->kind.model) * scale;
                    lift = map_.modelDepth(best->kind.model) * scale;
                    o.found = true, o.id = best->id, o.x = best->x, o.y = best->y, o.heading = best->heading;
                    o.hubCam = hasLoadCamera(*best);
                    o.top = map_.modelTop(best->kind.model) * scale;
                    if (r > 0)
                        o.r = r;
                }
                o.z = map_.heightAt(o.x, o.y) + lift;
                return o;
            };
            // The object the game names (0x582ccc: its set's first member,
            // slots 0-6 in turn), its starting world's; else the nearest to
            // the step's site.
            auto namedObject = [&](const std::string& set, Obj& o) {
                if (set.empty() || !briefingWorld_)
                    return false;
                const std::string label = selectionSetLabel(set);
                for (int slot = 0; slot < 7; ++slot)
                    for (const Unit& u : briefingWorld_->world().units())
                        if (u.slot == slot && u.label == label && !u.kind.model.empty()) {
                            o = objectAt(u.x, u.y);
                            return true;
                        }
                return false;
            };
            Obj first;
            if (!namedObject(s.objectSet, first))
                first = objectAt(float(s.siteB) / 8 * MapViewer::kBlockUnits, float(s.siteA) / 8 * MapViewer::kBlockUnits);
            orbitX_ = first.x, orbitY_ = first.y, orbitZ_ = first.z, orbitR_ = first.r;
            cameraUnit_ = first.id;
            orbitDirX_ = std::cos(first.heading), orbitDirY_ = std::sin(first.heading);
            // The camera's distance d (0x5d2230; every step's code keeps the
            // camera's, 0x4d808f): a ground view forces 2000; else a camera
            // already made on the object for an earlier step keeps its d
            // (0x5d01e0), a new one starts at 1000 (0x5d1e0a). The orbit's
            // k is d / 800: 7.5 R out on the ground, 3.75 R in a relief.
            // The camera lasts the briefing (0x5cfed0 ticks every camera
            // each tick, deleting one only with its object), so a later step
            // on the same object takes it up with its orbit's angle where it
            // has got to: a mode 1 camera's angle goes on 256 a tick
            // (0x5d293e) on screen or not, a new one's from 0 (0x5d1e50);
            // the step ticks it once at once (0x4d80bd). (The J3R
            // recording's hub steps 10-12 so: two whole turns apart less
            // those ticks.)
            // Modes 8, 11 and 12 circle by the camera's own angle (+0x17c),
            // run on the same way.
            {
                stepCamera_ = first.found ? "u" + std::to_string(first.id)
                                          : "p" + std::to_string(std::lround(first.x / 64)) + "," +
                                                std::to_string(std::lround(first.y / 64));
                const BriefingCamera& cam = takeCamera(stepCamera_, first.hubCam, s);
                orbitK_ = cam.d * 0.00125f;
                orbitStartMs_ = nowMs_, orbitPhase_ = cam.turns;
                circling_ = cam.mode == 8 || cam.mode == 11 || cam.mode == 12;
            }
            // Mode 13 (0x5d27ec): from the first object A raised by twice
            // its model's top, the eye 3 R (A's radius) further along the
            // line from the second's base B, looking at the second's
            // origin.
            Obj a = first, q;
            bool towardFound = s.cameraMode == 13 && namedObject(s.towardSet, q);
            if (s.cameraMode == 13 && !towardFound && s.shoulderA >= 0) {
                auto at = [](int pa, int pb) { return std::pair{float(pb) / 8 * MapViewer::kBlockUnits, float(pa) / 8 * MapViewer::kBlockUnits}; };
                const auto [ax0, ay0] = at(s.shoulderA, s.shoulderB);
                const auto [qx0, qy0] = at(s.towardA, s.towardB);
                a = objectAt(ax0, ay0), q = objectAt(qx0, qy0), towardFound = true;
            }
            shoulder_ = towardFound;
            if (shoulder_) {
                const float az = a.z + 2 * a.top, bz = map_.heightAt(q.x, q.y);
                const float dx = a.x - q.x, dy = a.y - q.y, dz = az - bz, len = std::max(1.0f, std::sqrt(dx * dx + dy * dy + dz * dz));
                lookX_ = q.x, lookY_ = q.y, lookZ_ = q.z;
                wantX_ = a.x + 3 * a.r * dx / len, wantY_ = a.y + 3 * a.r * dy / len, wantZ_ = az + 3 * a.r * dz / len;
                orbitX_ = a.x, orbitY_ = a.y, orbitZ_ = a.z, orbitR_ = a.r;
                cameraUnit_ = 0; // (the shoulder view stays as set)
                orbitDirX_ = std::cos(a.heading), orbitDirY_ = std::sin(a.heading);
            }
            // A lagged step's new camera (0x5d1cb0) starts 3 R ahead of its
            // object along its facing and 0.8 R up, then eases to its place
            // (0x5d4ce2).
            lagged_ = s.lag == 1;
            if (lagged_) {
                // (0x5d01e0: a camera already on the object is taken up as it
                // is, 0x5d0207-0x5d0275 - a hub's, made as the world loaded,
                // mode 3 with no keys placing its eye at 1.25 x (5 R along
                // its facing, 0.8 R up), capped at 12288, 0x5d3251 / 0x5d3374,
                // its view on the hub: so F1009 opens with the eye north of
                // the hub, as its recording; else a new one 3 R behind the
                // object, 0x5d02ab, 0.8 R over its origin, its view world +y,
                // 0x5d1da6: so F1014, on the Taubats' hangar.)
                const bool behind = !first.hubCam;
                if (first.hubCam) {
                    float ox = 5 * orbitR_ * orbitDirX_, oy = 5 * orbitR_ * orbitDirY_, oz = 0.8f * orbitR_;
                    if (const float ol = std::sqrt(ox * ox + oy * oy + oz * oz); ol > 12288.0f)
                        ox *= 12288.0f / ol, oy *= 12288.0f / ol, oz *= 12288.0f / ol;
                    lagX_ = orbitX_ + 1.25f * ox, lagY_ = orbitY_ + 1.25f * oy, lagZ_ = orbitZ_ + 1.25f * oz;
                } else {
                    lagX_ = orbitX_ - 3 * orbitR_ * orbitDirX_, lagY_ = orbitY_ - 3 * orbitR_ * orbitDirY_;
                    lagZ_ = orbitZ_ + 0.8f * orbitR_;
                }
                lagV_ = 0, lagMs_ = nowMs_, lagObjSet_ = false;
                // (Its view at first on its own object, then eased round to
                // its look-at point: the recordings of F1009 and F1014 open
                // on the step's object, F1014's swinging to the Taubat houses
                // within half a second. The game's new camera faces world +y
                // (0x5d1cb0) and is ticked at once (0x4d80bd); what turns it
                // onto its object before the first frame isn't traced.)
                lagDirX_ = lagDirY_ = lagDirZ_ = 0, spinX_ = spinY_ = spinZ_ = 0;
                lagUpX_ = lagUpY_ = 0, lagUpZ_ = 1, upSpinX_ = upSpinY_ = upSpinZ_ = 0; // (world up, still)
                {
                    const float dx = orbitX_ - lagX_, dy = orbitY_ - lagY_, dz = orbitZ_ - lagZ_, l = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (l > 1)
                        lagDirX_ = dx / l, lagDirY_ = dy / l, lagDirZ_ = dz / l;
                    if (behind)
                        lagDirX_ = 0, lagDirY_ = 1, lagDirZ_ = 0;
                }
            }
            orbitCamera(nowMs_);
        }
        // A relief step's scene dialog shows the playfield: the orbiting
        // camera's view, live; drawn once, as the step begins, without
        // one.
        if (s.view == BriefingView::Relief && s.sceneSlot && !orbiting_)
            briefingGround_ = map_.sceneWith(0);
    }
    // The galaxy, star system and model views are drawn through the
    // step's camera on its object as well (0x4d84d2 builds the view from
    // the cameras, 0x4d87a5 / 0x4d8931 draw the object, +0x7b0, through
    // it; views 2-4 take a camera as the map views do, 0x4d7f97-0x4d80bd),
    // so they turn as that camera does: a mode 1 model view by the orbit's
    // +0x164, the galaxy (mode 12), the star system (mode 11) and the
    // mode 12 model views (J4's, R1's and R8's) by +0x17c, all run on
    // through the briefing: a later step on the same object (J1F012 after
    // J1F011, F14011, J9F012; J3K's, J4F's, J7R's and K12's galaxy back to
    // back, J9F's and MarkL1's galaxy again) takes it up where it has got
    // to. (Reluva had started each such step's turn afresh.)
    if (!stepOnMap_ && !s.objectSet.empty() &&
        (s.view == BriefingView::Galaxy || s.view == BriefingView::StarSystem || s.view == BriefingView::Model)) {
        // (Its object as the map steps find it, 0x582ccc: the set's first
        // member, slots 0-6 in turn; one not in the starting world, such
        // as the galaxy's construct, by its name.)
        std::string key = "n" + s.objectSet;
        bool loadTime = false;
        if (briefingWorld_) {
            const std::string label = selectionSetLabel(s.objectSet);
            const Unit* found = nullptr;
            for (int slot = 0; slot < 7 && !found; ++slot)
                for (const Unit& u : briefingWorld_->world().units())
                    if (u.slot == slot && u.label == label && !u.kind.model.empty()) {
                        found = &u;
                        break;
                    }
            if (found)
                key = "u" + std::to_string(found->id), loadTime = hasLoadCamera(*found);
        }
        stepCamera_ = key;
        takeCamera(key, loadTime, s);
    }
    // Its clip, if the game folder has it; it lasts the longer of the
    // clip and its minimum (5 s if it has neither).
    stepDoneMs_ = 0;
    stepEndMs_ = nowMs_ + uint64_t(1000 * (s.minimum > 0 ? s.minimum : 5.0));
    stepMinimumMs_ = stepEndMs_;
    const auto it = std::find(clips_.begin(), clips_.end(), s.clip);
    if (!s.clip.empty() && it != clips_.end()) {
        playClip(int(it - clips_.begin()));
        if (clipHandle_ != audio::kNoSound)
            stepEndMs_ = 0;
        else if (!mixer_)
            // (No sound out, headless or muted: the step still lasts as
            // long as its clip would, as the game's steps run to their
            // clips' ends; the recordings' step times are the clips'.)
            if (const auto sound = loadSound(s.clip); sound && sound->rate > 0)
                stepEndMs_ = std::max(stepEndMs_, nowMs_ + uint64_t(sound->frames()) * 1000 / uint64_t(sound->rate));
    }
    redraw();
    updateTitle();
}

namespace {

// A texture from whichever archive has it; false if none does or it doesn't decode.
bool loadTexture(const Archives& archives, const std::string& name, Texture& out) {
    for (const auto& a : archives)
        if (const CatEntry* e = a->find(name)) {
            std::vector<uint8_t> data;
            return !a->read(*e, data) && !decodeTexture(data, out);
        }
    return false;
}

} // namespace

bool MissionViewer::loadScreen(const std::string& prefix, Texture& screen) const {
    screen = Texture{};
    screen.width = 640;
    screen.height = 480;
    screen.rgba.assign(size_t(640) * 480 * 4, 0);
    for (int t = 0; t < 6; ++t) {
        Texture tile;
        if (!loadTexture(archives_, prefix + std::to_string(t + 1) + ".lbp", tile))
            return false;
        const int x0 = (t % 3) * 256, y0 = (t / 3) * 256;
        for (int y = 0; y < tile.height && y0 + y < 480; ++y)
            for (int x = 0; x < tile.width && x0 + x < 640; ++x)
                std::copy_n(&tile.rgba[(size_t(y) * size_t(tile.width) + size_t(x)) * 4], 4,
                            &screen.rgba[(size_t(y0 + y) * 640 + size_t(x0 + x)) * 4]);
    }
    return true;
}

void MissionViewer::loadBriefingArt() {
    // The emblem screens are six tiles, three across and two down:
    // 256 + 256 + 128 by 256 + 224, the 640 x 480 screen.
    // The lost screens are cut the same way (f_lose01-06, ...).
    const std::pair<char, const char*> sets[] = {{'F', "lbp/gui/ufp00"}, {'K', "lbp/gui/kliemp0"}, {'R', "lbp/gui/romemp0"}};
    for (const auto& [side, prefix] : sets) {
        const char s = char(std::tolower(static_cast<unsigned char>(side)));
        Texture screen;
        if (loadScreen(prefix, screen))
            emblems_[side] = std::move(screen);
        if (loadScreen(std::string("lbp/gui/") + s + "_lose0", screen))
            losses_[side] = std::move(screen);
    }
    // The galaxy: a slab of star field round three flat layers (blue arm,
    // red ribbon, stars), numbering tabras01-04 in name order.
    for (const auto& a : archives_)
        if (const CatEntry* e = a->find("geo/solsys/tabras.geo")) {
            std::vector<uint8_t> data;
            if (a->read(*e, data) || parseGeo(data, galaxy_))
                galaxy_ = GeoModel{};
            break;
        }
    for (int t = 1; t <= 4 && !galaxy_.faces.empty(); ++t) {
        Texture tex;
        loadTexture(archives_, "lbp/txr/solsys/tabras0" + std::to_string(t) + ".mp0", tex);
        galaxyTextures_.push_back(std::move(tex));
    }
    // The star systems' models, by name (the galaxy isn't one).
    for (const auto& a : archives_)
        for (const CatEntry& e : a->entries()) {
            std::string folder, stem, ext;
            splitName(e.name, folder, stem, ext);
            if (folder == "solsys" && ext == "geo" && stem != "tabras" &&
                std::find(systemNames_.begin(), systemNames_.end(), stem) == systemNames_.end())
                systemNames_.push_back(stem);
        }
}

// The star system the mission's table names, with its pictures.
void MissionViewer::loadStarSystem() {
    system_ = GeoModel{};
    systemLayout_ = {};
    systemTextures_.clear();
    // The mission planet's own system (its record's metamodel, 0x5a6393:
    // mdl/solsys/<the system's first six letters>.mdl, its geometry the
    // .geo's); else the system the briefing's text names most.
    const PlanetInfo* planet = hasMap_ ? map_.planet() : nullptr;
    std::string mdlPath = planet && planet->systemModel ? planet->systemModel : "";
    if (!mdlPath.empty()) {
        const std::string stem = mdlPath.substr(mdlPath.rfind('/') + 1, mdlPath.size() - mdlPath.rfind('/') - 5);
        for (const std::string& name : systemNames_)
            if (name.compare(0, stem.size(), stem) == 0) {
                systemName_ = name;
                break;
            }
    }
    if (systemName_.empty())
        systemName_ = starSystemName(table_, systemNames_), mdlPath.clear();
    if (systemName_.empty())
        return;
    for (const auto& a : archives_)
        if (const CatEntry* e = a->find("geo/solsys/" + systemName_ + ".geo")) {
            std::vector<uint8_t> data;
            if (a->read(*e, data) || parseGeo(data, system_))
                system_ = GeoModel{};
            break;
        }
    if (system_.faces.empty())
        return;
    systemLayout_ = readStarSystem(system_);
    if (systemLayout_.bodies.empty() && systemLayout_.backdropSlots.empty()) {
        system_ = GeoModel{}; // nothing in it to draw (a corrupt model)
        return;
    }
    // Its pictures: the metamodel's material list, one per texture number
    // (0x509660; every one plain lit, kind 0x0e): which body is the star,
    // which the planets, is the data's, not a rule.
    if (!mdlPath.empty()) {
        size_t slots = 0;
        for (const GeoModel::Face& f : system_.faces)
            if (!f.corners.empty())
                slots = std::max(slots, size_t(f.corners.back().extra[4]) + 1);
        for (const auto& a : archives_)
            if (const CatEntry* e = a->find(mdlPath)) {
                std::vector<uint8_t> data;
                std::vector<MdlMaterial> materials;
                for (size_t n = slots; !a->read(*e, data) && n > 0 && materials.empty(); --n)
                    materials = mdlMaterials(data, n);
                for (const MdlMaterial& m : materials) {
                        Texture tex;
                        if (!m.isColour())
                            map_.textureSetLevel(m.textureSet, tex);
                        systemTextures_.push_back(std::move(tex));
                    }
                break;
            }
        // (A texture number past the list, as gestas's starfield's 6 of
        // 6 materials, draws nothing.)
        systemTextures_.resize(std::max(systemTextures_.size(), slots));
        if (std::any_of(systemTextures_.begin(), systemTextures_.end(), [](const Texture& t) { return !t.rgba.empty(); }))
            return;
        systemTextures_.clear();
    }
    for (const std::string& stem : starSystemTextures(systemLayout_, hasMap_ ? planetPicture(map_.mapArchive()) : "",
                                                          systemName_)) {
        Texture tex;
        if (!stem.empty())
            loadTexture(archives_, "lbp/txr/solsys/" + stem + ".mp0", tex);
        systemTextures_.push_back(std::move(tex));
    }
}

// The system from near the mission's planet, turning about it: the
// starfield adding its light behind (its alpha layer is its brightness,
// dimmed as in the recordings), the star and planets as stacks of round
// pictures, each turned to face the camera (so its slices stand one behind
// another, a ball from any side; seen edge-on they'd be a pile of discs).
namespace {
// Without the mission's planet: the lights Reluva had fitted to the J6
// recordings (the star field, the galaxy).
constexpr float kViewFourLight = 0.3f, kGalaxyLight = 0.21f;
} // namespace

bool MissionViewer::briefingSun(std::array<float, 3>& sun) const {
    if (!map_.planet())
        return false;
    // 45 degrees up, on the game's sun clock as the briefing map's
    // (sunTick: due south at 0, turning 4 of 65536 a tick, one turn in
    // 819 s).
    const float turn = kSunAtZero + float(double(sunTicks_ & 0x3fff) * 4.0 / 65536.0 * 6.283185307);
    sun = {0.70710678f * std::cos(turn), 0.70710678f * std::sin(turn), 0.70710678f};
    return true;
}

std::array<float, 3> MissionViewer::briefingLit(float nx, float ny, float nz, float fallback) const {
    std::array<float, 3> sun{};
    if (!briefingSun(sun))
        return {fallback, fallback, fallback};
    const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    const float facing = len > 0 ? std::max(0.0f, -(nx * sun[0] + ny * sun[1] + nz * sun[2]) / len) : 0.0f;
    const PlanetInfo& p = *map_.planet();
    std::array<float, 3> out{};
    for (size_t k = 0; k < 3; ++k)
        out[k] = std::min(1.0f, p.ambient[k] + p.diffuse[k] * facing);
    return out;
}

bool MissionViewer::drawStarSystem() {
    if (system_.faces.empty())
        return false;
    fillScreen(screen_, Color{});
    // STNW.exe's camera mode 11 (0x5d1f38, 0x5d4b92) round the system's
    // actor, looking at its origin: the eye k (R a, 0, (R c + b)(cos t + 3)
    // / 4) turned by t about z, k 1.25 (its distance, 1000), b 500, a = c
    // 0.6 for 50 ticks then 0.5875, R the model's radius; t a turn in 256
    // ticks (12.8 s, as recordings of F12 and J2 show it), the step's
    // camera's own (circlingEye: from when it was made, a tick at once).
    BriefingCamera fresh;
    fresh.made(11), fresh.run(float(nowMs_ - stepStartMs_) / 50.0f + 1);
    const BriefingCamera* step = stepCamera();
    const BriefingCamera bc = step ? step->at(nowMs_) : fresh;
    const float t = bc.spin * 6.2831853f, r = std::max(1.0f, system_.radius);
    float ex = 0, ey = 0, up = 0;
    circlingEye(bc, r, ex, ey, up);
    const float across = std::hypot(ex, ey);
    // (OrbitCamera's eye is off along (sin yaw, -cos yaw): yaw t + pi/2
    // puts it along (cos t, sin t).)
    // (The model is drawn half a turn round, as every model is: its
    // matrix's columns -right, -forward, up, 0x5d7060 / 0x516d80, the
    // actor at heading 0; as for the galaxy, the eye half a turn on.)
    const OrbitCamera cam({0, 0, 0}, t + 1.5707963f + 3.1415927f, std::atan2(up, across), std::hypot(across, up), screen_.w, screen_.h);
    raster_.begin(screen_);
    // The sun in the model's own axes (the model half a turn round), and
    // the planet's light.
    std::array<float, 3> sun{};
    const bool haveSun = briefingSun(sun);
    const float modelSun[3] = {-sun[0], -sun[1], sun[2]};
    std::array<float, 3> ambient{kViewFourLight, kViewFourLight, kViewFourLight}, diffuse{};
    if (haveSun)
        for (size_t k = 0; k < 3; ++k)
            ambient[k] = map_.planet()->ambient[k], diffuse[k] = map_.planet()->diffuse[k];
    for (int pass = 0; pass < 2; ++pass) // the starfield first
        for (size_t f = 0; f < system_.faces.size(); ++f) {
            const GeoModel::Face& face = system_.faces[f];
            const int slot = systemLayout_.faceSlot[f];
            const bool backdrop = std::find(systemLayout_.backdropSlots.begin(), systemLayout_.backdropSlots.end(),
                                            slot) != systemLayout_.backdropSlots.end();
            if (slot < 0 || size_t(slot) >= systemTextures_.size() || systemTextures_[size_t(slot)].rgba.empty() ||
                backdrop != (pass == 0) || face.corners.size() < 3 || face.part >= system_.parts.size())
                continue;
            const Texture& tex = systemTextures_[size_t(slot)];
            const auto& verts = system_.parts[face.part].vertices;
            std::vector<ViewVertex> poly;
            for (const GeoModel::Corner& c : face.corners) {
                if (c.vertex >= verts.size())
                    break;
                const GeoModel::Vec3& p = verts[c.vertex];
                const Vec at{p.x, p.y, p.z}; // (the bodies as the model has them: the game turns none to face the eye)
                poly.push_back(cam.toView(at, c.u, c.v));
                // Lit per corner by its stored normal (the part's second
                // normal list, 0x513c40), the sun taken into the model's
                // axes (it stands half a turn round): its share of the
                // sun, between the corners as the game's per-vertex light.
                const auto& lists = system_.parts[face.part].normalLists;
                float facing = -1;
                if (haveSun && lists.size() > 1 && c.extra[0] < lists[1].size()) {
                    const GeoModel::Vec3& n = lists[1][c.extra[0]];
                    const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                    if (len > 0)
                        facing = std::max(0.0f, -(n.x * modelSun[0] + n.y * modelSun[1] + n.z * modelSun[2]) / len);
                }
                poly.back().s = facing;
            }
            if (poly.size() != face.corners.size())
                continue;
            clipNearInPlace(poly, cam.nearZ);
            if (poly.size() < 3)
                continue;
            std::vector<ScreenVertex> s;
            for (const ViewVertex& v : poly)
                s.push_back(cam.project(v));
            // Lit by the planet's camera, as every briefing view (the
            // star is no light of its own: the bodies take the sun's
            // direction).
            std::array<float, 3> light{};
            const bool perCorner = std::all_of(poly.begin(), poly.end(), [](const ViewVertex& v) { return v.s >= 0; });
            {
                const auto& c0 = verts[face.corners[0].vertex];
                const auto& c1 = verts[face.corners[1].vertex];
                const auto& c2 = verts[face.corners[2].vertex];
                const Vec a0{c0.x, c0.y, c0.z}, a1{c1.x, c1.y, c1.z}, a2{c2.x, c2.y, c2.z};
                const Vec n = cross(a1 - a0, a2 - a0);
                light = briefingLit(-n.x, -n.y, n.z, kViewFourLight);
            }
            if (!perCorner)
                for (ScreenVertex& v : s)
                    v.s = -1;
            auto shade = [&](float u, float v, float lit, uint8_t* out) {
                const int tx = std::clamp(int(u * float(tex.width)), 0, tex.width - 1);
                const int ty = std::clamp(int(v * float(tex.height)), 0, tex.height - 1);
                const size_t i = size_t(ty) * size_t(tex.width) + size_t(tx);
                const int a = tex.alpha.empty() ? 255 : tex.alpha[i];
                std::array<float, 3> here = light;
                if (perCorner)
                    for (size_t k = 0; k < 3; ++k)
                        here[k] = std::min(1.0f, ambient[k] + diffuse[k] * std::max(0.0f, lit));
                // Blended by its texture's alpha (its brightness), as the
                // game's view-4 objects (0x5682b0: SRCALPHA, INVSRCALPHA),
                // under the camera's per-vertex light (0x513c40).
                const float al = float(a) / 255.0f;
                for (int k = 0; k < 3; ++k)
                    out[k] = uint8_t(float(out[k]) * (1 - al) + float(tex.rgba[i * 4 + size_t(k)]) * here[size_t(k)] * al);
                return !backdrop && a >= 128;
            };
            for (size_t i = 1; i + 1 < s.size(); ++i)
                raster_.drawTriangle(s[0], s[i], s[i + 1], shade);
        }
    return true;
}

bool MissionViewer::drawEmblem(char side) {
    const auto it = emblems_.find(side);
    if (it == emblems_.end())
        return false;
    const Texture& e = it->second;
    for (int y = 0; y < screen_.h; ++y) {
        uint8_t* row = screen_.row(y);
        const int sy = y * e.height / screen_.h;
        for (int x = 0; x < screen_.w; ++x, row += 4) {
            const uint8_t* p = &e.rgba[(size_t(sy) * size_t(e.width) + size_t(x * e.width / screen_.w)) * 4];
            row[0] = p[0], row[1] = p[1], row[2] = p[2], row[3] = 255;
        }
    }
    return true;
}


bool MissionViewer::drawGalaxy() {
    if (galaxy_.faces.empty())
        return false;
    fillScreen(screen_, Color{});
    // Tabula Rasa (geo/solsys/tabras.geo): eight flat squares, each a
    // textured top (a quad) and its underside (two triangles, the star
    // field again), seen from above; the game culls the undersides, so
    // only the tops, drawn far to near, each blended by its texture's alpha
    // (its brightness; 0x5682b0, SRCALPHA/INVSRCALPHA), so faint dots stay
    // faint. Reluva had added every face, undersides too: the bright stars
    // stacked into a column.
    // Its camera, mode 12 (0x5d1f24, 0x5d4b89): the eye 1.25 (1.6 R, 0,
    // (0.4 R + 4000)(cos t + 3) / 4) turned by t about z, looking at its
    // middle, t a turn in 256 ticks (12.8 s), the step's camera's own: a
    // galaxy step after another (J3K's, J4F's, J7R's, K12's) or again
    // later (J9F's, MarkL1's) takes up the first's camera, turned on
    // since (circlingEye).
    BriefingCamera fresh;
    fresh.made(12), fresh.run(float(nowMs_ - stepStartMs_) / 50.0f + 1);
    const BriefingCamera* step = stepCamera();
    const BriefingCamera bc = step ? step->at(nowMs_) : fresh;
    const float r = std::max(1.0f, galaxy_.radius), t = bc.spin * 6.2831853f;
    float ex = 0, ey = 0, up = 0;
    circlingEye(bc, r, ex, ey, up);
    const float across = std::hypot(ex, ey);
    // (Recordings of J2, F12 and J3 put the eye on the other side, half a
    // turn on from the trace's reading, at its highest at the start.)
    const OrbitCamera cam({0, 0, 0}, t + 1.5707963f + 3.1415927f, std::atan2(up, across), std::hypot(across, up), screen_.w, screen_.h);
    raster_.begin(screen_);
    struct Layer {
        const GeoModel::Face* face;
        float depth;
    };
    std::vector<Layer> layers;
    for (const GeoModel::Face& face : galaxy_.faces) {
        if (face.corners.size() != 4 || face.part >= galaxy_.parts.size())
            continue;
        const auto& verts = galaxy_.parts[face.part].vertices;
        float depth = 0;
        for (const GeoModel::Corner& c : face.corners)
            if (c.vertex < verts.size())
                depth += cam.toView({verts[c.vertex].x, verts[c.vertex].y, verts[c.vertex].z}).z;
        layers.push_back({&face, depth});
    }
    std::sort(layers.begin(), layers.end(), [](const Layer& a, const Layer& b) { return a.depth > b.depth; });
    for (const Layer& layer : layers) {
        const GeoModel::Face& face = *layer.face;
        const uint32_t ti = face.corners.back().extra[4];
        if (ti >= galaxyTextures_.size() || galaxyTextures_[ti].rgba.empty())
            continue;
        const Texture& tex = galaxyTextures_[ti];
        const auto& verts = galaxy_.parts[face.part].vertices;
        std::vector<ViewVertex> poly;
        for (const GeoModel::Corner& c : face.corners) {
            if (c.vertex >= verts.size())
                break;
            const GeoModel::Vec3& p = verts[c.vertex];
            poly.push_back(cam.toView({p.x, p.y, p.z}, c.u, c.v));
        }
        if (poly.size() != face.corners.size())
            continue;
        clipNearInPlace(poly, cam.nearZ);
        if (poly.size() < 3)
            continue;
        std::vector<ScreenVertex> sv;
        for (const ViewVertex& v : poly)
            sv.push_back(cam.project(v));
        // Lit as any model (0x513c40): the planet's ambient and its
        // diffuse x the sun's share on the corners' stored normals,
        // (0, 0, -1) each, so the sun's height (0.707). The F1 and J2
        // recordings, cropped right, average 2.9 and 2.1 times the ambient
        // alone over the galaxy.
        const std::array<float, 3> light = briefingLit(0, 0, -1, kGalaxyLight);
        auto shade = [&](float u, float v, uint8_t* out) {
            const int tx = std::clamp(int(u * float(tex.width)), 0, tex.width - 1);
            const int ty = std::clamp(int(v * float(tex.height)), 0, tex.height - 1);
            const size_t i = size_t(ty) * size_t(tex.width) + size_t(tx);
            const float al = (tex.alpha.empty() ? 255.0f : float(tex.alpha[i])) / 255.0f;
            for (int k = 0; k < 3; ++k)
                out[k] = uint8_t(float(out[k]) * (1 - al) + float(tex.rgba[i * 4 + size_t(k)]) * light[size_t(k)] * al);
            return false;
        };
        for (size_t i = 1; i + 1 < sv.size(); ++i)
            raster_.drawTriangle(sv[0], sv[i], sv[i + 1], shade);
    }
    return true;
}

const Texture& MissionViewer::wallpaper(char side) {
    auto [wp, fresh] = wallpapers_.try_emplace(side);
    if (fresh) {
        const std::string file = std::string("lbp/gui/") + (side == 'K' ? "kln" : side == 'R' ? "rom" : "fed") + "/wallpapr.lbp";
        for (const auto& a : archives_)
            if (const CatEntry* e = a->find(file)) {
                std::vector<uint8_t> data;
                if (!a->read(*e, data))
                    decodeTexture(data, wp->second);
                break;
            }
    }
    return wp->second;
}

bool MissionViewer::drawModel(const std::string& name, char race, bool solid) {
    if (name.empty())
        return false;
    auto [it, added] = models_.try_emplace(name);
    BriefingModel& m = it->second;
    if (added)
        m.ok = loadTexturedModel(archives_, textureFiles_, name, m.model);
    if (!m.ok)
        return false;

    // Behind it the side's wallpaper (its interface archive's 64 x 64
    // wallpapr.lbp: the Federation's grid, the Klingons' red lattice, the
    // Romulans' green crosses), tiled a texel a pixel, as the recordings at
    // 1024 x 768 show; a single object drawn solid (view 4) on black.
    const char side = this->side();
    fillScreen(screen_, Color{});
    if (!solid) {
        const Texture& t = wallpaper(side);
        if (!t.rgba.empty())
            for (int y = 0; y < screen_.h; ++y) {
                uint8_t* row = screen_.row(y);
                const uint8_t* src = &t.rgba[size_t(y % t.height) * size_t(t.width) * 4];
                for (int x = 0; x < screen_.w; ++x, row += 4) {
                    const uint8_t* p = src + size_t(x % t.width) * 4;
                    row[0] = p[0], row[1] = p[1], row[2] = p[2], row[3] = 255;
                }
            }
    }
    // Turning, lit in its own race's colour, a third opaque
    // (the game's view 2, 0x4d87a5); its view-4 single objects solid and
    // under the view's own light (0x4d8931 sets neither).
    ModelViewStyle style = briefingModelStyle(side);
    if (solid)
    {
        // (The single solid object, view 4, as the J6 recording's Metar
        // colony hub: its outward faces only, those without a texture of
        // their own not drawn (its base plate: none shows), lit by the
        // mission planet's camera (0x4d8931 changes no light): the planet's
        // ambient and diffuse, the sun as in play. Without a planet, the
        // light Reluva had fitted. Its blue tips glow: their slot's unlit
        // layer, MdlMaterial::glowSet.)
        style.opacity = 1, style.cull = -1, style.texturedOnly = true,
        style.ambient = 0.1f, style.diffuse = 0.3f;
        if (map_.planet() && briefingSun(style.sun)) {
            // (In the model's own axes: it stands a half turn from them,
            // drawModelOrbit.)
            style.sun[0] = -style.sun[0], style.sun[1] = -style.sun[1];
            style.planetLight = true;
            for (size_t k = 0; k < 3; ++k)
                style.planetAmbient[k] = map_.planet()->ambient[k], style.planetDiffuse[k] = map_.planet()->diffuse[k];
        }
    }
    else
        style.light = briefingModelLight(race);
    // (Round it once in 12.8 s, 256/65536 of a turn a tick at 20 a second:
    // the rate that fits the J6 recording; the turn the step's camera's,
    // from when it was made, run on through the briefing: J1F012, F14011
    // and J9F012 take up their object's camera from the ground and relief
    // steps before them, J1F012's at the ground step's d, 2000.)
    const BriefingCamera* step = stepCamera();
    BriefingCamera cam;
    if (step)
        cam = step->at(nowMs_);
    else
        cam.made(1), cam.run(float(nowMs_ - stepStartMs_) / 50.0f + 1);
    if (cam.mode == 8 || cam.mode == 11 || cam.mode == 12) {
        // (A circling camera, J4's and R1's portal, R8's colony core: its
        // eye (circlingEye) in the model's own axes, half a turn round.)
        float ex = 0, ey = 0, ez = 0;
        circlingEye(cam, std::max(1.0f, m.model.geo.radius), ex, ey, ez);
        ex = -ex, ey = -ey;
        const float across = std::hypot(ex, ey);
        return drawModelView(screen_, raster_, m.model, std::atan2(ex, -ey), std::atan2(ez, across), style,
                             std::hypot(across, ez));
    }
    return drawModelOrbit(screen_, raster_, m.model, cam.turns * 6.2831853f, style, cam.d * 0.00125f);
}

// The briefing's views without a map: the game's galaxy, star system,
// models and emblem where the archives have them; else Reluva's own
// stand-ins.
void MissionViewer::drawBackdrop(BriefingView view) {
    const char side = this->side();
    if ((view == BriefingView::Galaxy && drawGalaxy()) || (view == BriefingView::Emblem && drawEmblem(side)) ||
        (view == BriefingView::StarSystem && drawStarSystem()) ||
        (view == BriefingView::Model && drawModel(script_[size_t(step_)].model, script_[size_t(step_)].modelRace,
                                                   script_[size_t(step_)].solid)))
        return;
    const int w = screen_.w, h = screen_.h;
    fillScreen(screen_, Color{});
    uint32_t seed = 12345;
    auto rnd = [&] { return (seed = seed * 1664525u + 1013904223u) >> 8; };
    switch (view) {
    case BriefingView::Galaxy:
        for (int i = 0; i < 900; ++i) {
            // A flattened disc of stars with a red and a blue arm.
            const float t = float(rnd() % 1000) / 1000.0f * 6.283f, rr = float(rnd() % 1000) / 1000.0f;
            const int x = w / 2 + int(std::cos(t) * rr * float(w) * 0.32f);
            const int y = h / 2 + int(std::sin(t) * rr * float(h) * 0.16f);
            const uint8_t v = uint8_t(120 + rnd() % 136);
            plot(screen_, x, y, v, v, v);
        }
        for (int i = 0; i < 300; ++i) {
            const int x = int(rnd() % unsigned(w / 3)), d = int(rnd() % 9) - 4;
            plot(screen_, w / 3 + x, h / 2 - 30 + x / 4 + d, 200, 40, 40);
            plot(screen_, w / 3 + x, h / 2 + 20 - x / 5 + d, 60, 80, 220);
        }
        break;
    case BriefingView::StarSystem:
        for (int i = 0; i < 400; ++i) {
            // Drawn into locals so every compiler gets the same stars
            // (the order of a call's arguments is unspecified): y first,
            // as GCC drew them.
            const int y = int(rnd() % unsigned(h)), x = int(rnd() % unsigned(w));
            plot(screen_, x, y, 90, 90, 110);
        }
        for (int i = 0; i < 7; ++i) {
            const int cx = int(rnd() % unsigned(w)), cy = int(rnd() % unsigned(h)), r = 2 + int(rnd() % 5);
            const uint8_t cr = uint8_t(rnd() % 256), cg = uint8_t(rnd() % 256), cb = uint8_t(rnd() % 256);
            for (int y = -r; y <= r; ++y)
                for (int x = -r; x <= r; ++x)
                    if (x * x + y * y <= r * r)
                        plot(screen_, cx + x, cy + y, cr, cg, cb);
        }
        break;
    case BriefingView::Model:
    case BriefingView::Ground:
    case BriefingView::Relief:
        // A dim red grid, as the model views have (and the map views when
        // there's no map).
        for (int y = 0; y < h; y += 24)
            for (int x = 0; x < w; x += 4)
                plot(screen_, x, y, 70, 14, 14);
        for (int x = 0; x < w; x += 24)
            for (int y = 0; y < h; y += 4)
                plot(screen_, x, y, 70, 14, 14);
        drawText(kPanelMargin, kPanelMargin, view == BriefingView::Model ? "(a model turning)" : mapNote_, kNoteColor);
        break;
    case BriefingView::Emblem: {
        const char* name = side == 'K' ? "KLINGON EMPIRE" : side == 'R' ? "ROMULAN STAR EMPIRE" : "UNITED FEDERATION OF PLANETS";
        const Color c = side == 'K' ? Color{200, 60, 40} : side == 'R' ? Color{60, 170, 90} : Color{90, 140, 230};
        const int scale = 3, tw = int(font::length(name)) * font::kAdvance * scale;
        font::drawText(screen_, (w - tw) / 2, h / 3, name, c, scale);
        break;
    }
    }
}

} // namespace reluva::newworlds
