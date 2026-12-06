// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The security cameras: turning, seeing the team, and their alarms
// (docs/engines/stawayteam/systems/maps.md#security-cameras).

#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/map_screen.h"

#include <cmath>

namespace reluva::stawayteam {

namespace {

constexpr float kPi = 3.14159265f;
// Up and down counted this much more than across, measuring what a camera
// sees (0x559e9a, 0x616fb8).
constexpr float kDownToRound = 1.402985f;
// Waiting to raise the alarm, unless it says (0x5599ba).
constexpr float kTimeBeforeAlert = 3.0f;
// Its Max Distance and Vision Arc unless it says (0x55934a, 0x5593e5).
constexpr float kReachDefault = 300.0f;
constexpr float kArcDefault = kPi / 2.0f;

float number(const TextObject *o, const char *key, float fallback = 0.0f) {
    return o ? float(o->number(key).value_or(fallback)) : fallback;
}

float wrap(float a) {
    while (a > kPi)
        a -= 2 * kPi;
    while (a < -kPi)
        a += 2 * kPi;
    return a;
}

} // namespace

void MapScreen::setupCameras() {
    _cameras.clear();
    for (size_t i = 0; i < _map.parts.size(); ++i)
        for (const TextObject *ai : _map.parts[i].activities)
            if (ai->className == "CSecurityCameraAI") {
                Camera c;
                c.part = i;
                c.ai = ai;
                const std::string state = readText(ai, "Cur State");
                c.state = state == "Targeting" ? 1 : state == "Alerting" ? 2 : 0;
                c.alertLeft = number(ai, "Cur Alert Time");
                c.scan = readScan(ai->object("Scanning AI"));
                _cameras.push_back(c);
                break;
            }
}

float MapScreen::cameraReach(const Camera &c) {
    return number(c.ai, "Max Distance", kReachDefault);
}

float MapScreen::cameraArc(const Camera &c) {
    return number(c.ai, "Vision Arc", kArcDefault);
}

void MapScreen::beginCamera(Camera &c) {
    // Its own Turning settings given to its Scanning AI, which turns
    // between the ends of its model's turning: from its facing, put
    // between them, round to each end (0x55a018, 0x505d70, 0x5563f0).
    const MapPart &p = _map.parts[c.part];
    const Animation &body = animation(p.model, "Idle");
    const float low = body.rotationOffset;
    const float high = body.rotationOffset + body.rotationRange;
    float facing = p.angle;
    if (facing < low) {
        facing += 2 * kPi;
        if (facing < low || facing >= high)
            facing = low;
    }
    if (facing > high) {
        facing -= 2 * kPi;
        if (facing < low || facing >= high)
            facing = high;
    }
    Scan &scan = c.scan;
    scan.start = (low - facing) * 180.0f / kPi;
    scan.end = (high - facing) * 180.0f / kPi;
    scan.startWaiting = number(c.ai, "Start Out Waiting") != 0.0f;
    scan.counterclockwise = number(c.ai, "Start Counterclockwise") != 0.0f;
    scan.speed = number(c.ai, "Turning Speed");
    scan.between = number(c.ai, "Time Between Turning");
    scan.eachTurn = number(c.ai, "Execute Each Turn") != 0.0f;
    beginScan(scan, p.angle);
}

bool MapScreen::cameraSees(const Camera &c, float x, float y) const {
    // Within half its Vision Arc either side of its facing and nearer
    // than its Max Distance, up and down measured round (0x55a3a0,
    // 0x55a3e0).
    const MapPart &p = _map.parts[c.part];
    const float dx = x - p.x;
    const float dy = (y - p.y) * kDownToRound;
    const float reach = cameraReach(c);
    if (std::abs(wrap(std::atan2(dy, -dx) - p.angle)) > cameraArc(c) / 2.0f)
        return false;
    return dx * dx + dy * dy < reach * reach;
}

void MapScreen::cameraLooks(Camera &c) const {
    // One it has stays seen while in its arc and reach; otherwise the
    // nearest of its Valid Targets it sees with nothing full height
    // between (0x55a153, 0x559d70, the line's test 0x497e10). The team are
    // Player and Team Member; one faded by a cloaking band isn't seen.
    const MapPart &p = _map.parts[c.part];
    if (c.officer >= 0) {
        const Officer &o = _officers[size_t(c.officer)];
        if (o.present && o.alive() && cameraSees(c, o.x, o.y))
            return;
    }
    if (c.body >= 0) {
        float bx = 0.0f;
        float by = 0.0f;
        placeOf(size_t(c.body), bx, by);
        if (shown(size_t(c.body)) && cameraSees(c, bx, by))
            return;
    }
    c.officer = -1;
    c.body = -1;
    const std::string valid = readText(c.ai, "Valid Targets");
    float nearest = 0.0f;
    const auto consider = [&](float x, float y, int officer, int body) {
        const float dx = x - p.x;
        const float dy = (y - p.y) * kDownToRound;
        const float distance = dx * dx + dy * dy;
        if ((c.officer >= 0 || c.body >= 0) && distance >= nearest)
            return;
        if (!cameraSees(c, x, y) || !clearSight(p.x, p.y, x, y, c.part))
            return;
        nearest = distance;
        c.officer = officer;
        c.body = body;
    };
    if (inCategory("Player,Team Member", valid))
        for (size_t i = 0; i < _officers.size(); ++i) {
            const Officer &o = _officers[i];
            if (o.present && o.alive() && o.opacity > 0.35f)
                consider(o.x, o.y, int(i), -1);
        }
    if (inCategory("Dead Bodies", valid))
        for (size_t part = 0; part < _map.parts.size(); ++part) {
            const std::string &category = _map.parts[part].category;
            if (part == c.part || category.empty() || !inCategory(category, "Dead Bodies") || !shown(part))
                continue;
            float bx = 0.0f;
            float by = 0.0f;
            placeOf(part, bx, by);
            consider(bx, by, -1, int(part));
        }
}

void MapScreen::updateCameras(float seconds) {
    // Scanning, it turns and looks; seeing someone, its Saw Someone Action,
    // and it stops to watch them (Targeting); still seeing them after Time
    // Before Alert, its Alert Action (Alerting); losing sight of them,
    // Targeting or Alerting, its All Clear Action and it scans again
    // (0x55a100). The actions have the camera as their trigger and whom
    // it saw as their instigator (0x410500).
    for (Camera &c : _cameras) {
        const PartState &state = _partStates[c.part];
        if (!state.active || state.deleted)
            continue;
        MapPart &p = _map.parts[c.part];
        const int camera = int(c.part);
        if (!c.begun) {
            c.begun = true;
            beginCamera(c);
        }
        if (c.state == 0 && runScan(c.scan, p.angle, seconds))
            runAction(c.ai->object("End Turn Action"), -1, camera);
        cameraLooks(c);
        const bool sees = c.officer >= 0 || c.body >= 0;
        if (c.state == 0) {
            if (!sees)
                continue;
            c.alertLeft = number(c.ai, "Time Before Alert", kTimeBeforeAlert);
            c.state = 1;
            runAction(c.ai->object("Saw Someone Action"), c.officer, camera);
            continue;
        }
        if (c.state == 1)
            c.alertLeft -= seconds;
        if (!sees) {
            runAction(c.ai->object("All Clear Action"), -1, camera);
            c.state = 0;
            beginCamera(c);
            continue;
        }
        if (c.state == 1 && c.alertLeft <= 0.0f) {
            runAction(c.ai->object("Alert Action"), c.officer, camera);
            c.state = 2;
        }
    }
}

int MapScreen::cameraAt(float x, float y) const {
    // By its picture, or about where it stands, as an officer's (inferred).
    const int part = partAt(x, y);
    for (size_t i = 0; i < _cameras.size(); ++i) {
        const Camera &c = _cameras[i];
        const MapPart &p = _map.parts[c.part];
        if (!shown(c.part))
            continue;
        if (int(c.part) == part || (std::abs(p.x - x) <= 12.0f && y >= p.y - 20.0f && y <= p.y + 24.0f))
            return int(i);
    }
    return -1;
}

} // namespace reluva::stawayteam
