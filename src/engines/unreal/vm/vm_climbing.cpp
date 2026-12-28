// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Fallen's player climbing, for a running level (ScriptLevel): ledges
// and ladders found as the player walks or jumps into them, and its three
// physics modes for them: hanging from a ledge (PHYS_Hanging), climbing a
// ladder (PHYS_Climbing) and pulling up onto a ledge (PHYS_Clambering).
// The engine finds them and asks the player's scripts (ChangePhysics); the
// scripts' states play the animations and turn the input into
// Acceleration. As Engine.dll's ACTVE_PlayerPawn (TestForLedge,
// CheckClimbing, TestStepUp, TestForHangLedge, TestForHandHold and the
// three physics), read from its code and written anew; where Reluva's
// collision has no counterpart (BSP node items, a ladder's edges) it does
// without. See docs/engines/unreal/games/ds9fallen/systems/climbing.md.

#include "common/maths.h"
#include "engines/unreal/vm/vm_level.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace reluva::unreal {

namespace {

using Vec = std::array<float, 3>;

constexpr float kPi = 3.14159265358979f;
constexpr int kPhysWalking = 1;
constexpr int kPhysFalling = 2;
constexpr int kPhysClambering = 13;
constexpr int kPhysClimbing = 14;
constexpr int kPhysHanging = 15;
constexpr int kLadderTag = 1; // Texture.TexTag's TT_Ladder

Vec add(const Vec &a, const Vec &b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
Vec sub(const Vec &a, const Vec &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Vec mul(const Vec &a, float s) {
    return {a[0] * s, a[1] * s, a[2] * s};
}
float dot(const Vec &a, const Vec &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
float length(const Vec &a) {
    return std::sqrt(dot(a, a));
}
Vec flat(const Vec &a) {
    const float l = std::sqrt(a[0] * a[0] + a[1] * a[1]);
    return l > 1e-4f ? Vec{a[0] / l, a[1] / l, 0} : Vec{0, 0, 0};
}
Vec unit(const Vec &a) {
    const float l = length(a);
    return l > 1e-4f ? mul(a, 1 / l) : Vec{0, 0, 0};
}
// A rotator (65536 a turn) facing along a direction, no roll.
std::array<int32_t, 3> facing(const Vec &d) {
    const float pitch = maths::atan2(d[2], std::sqrt(d[0] * d[0] + d[1] * d[1]));
    const float yaw = maths::atan2(d[1], d[0]);
    return {int32_t(std::lround(pitch * 32768 / kPi)) & 0xffff, int32_t(std::lround(yaw * 32768 / kPi)) & 0xffff, 0};
}

} // namespace

float ScriptLevel::climbFloat(VmObject *a, const char *name, float otherwise) {
    const Value *v = prop(a, name);
    return v ? v->asFloat() : otherwise;
}

// A line or box swept from `from` to `to` against the world and its movers.
ScriptLevel::Sweep ScriptLevel::sweep(VmObject *a, const Vec &from, const Vec &to, const Vec &extent) {
    Sweep s;
    Vec at;
    Vec n;
    s.actor = trace(a, from, to, extent, false, at, n, &s.node);
    if (!s.actor) {
        s.at = to;
        return s;
    }
    const float l = length(sub(to, from));
    s.time = l > 1e-4f ? std::clamp(length(sub(at, from)) / l, 0.0f, 1.0f) : 0;
    s.at = at;
    s.normal = n;
    return s;
}

// The player's view axis X (Rotation, with its pitch).
std::array<float, 3> ScriptLevel::viewX(VmObject *a) {
    const Value *r = prop(a, "Rotation");
    if (!r)
        return {1, 0, 0};
    const auto rot = Vm::rotatorOf(*r);
    const auto x = rotationAxes({rot[0], rot[1], rot[2]})[0];
    return {x[0], x[1], x[2]};
}

// The CTVE_PlayerPawn class's own default CollisionRadius (Engine.dll
// reads the class's defaults, not the subclass's).
float ScriptLevel::defaultRadius(VmObject *a) {
    for (const VmClass *c = a->cls; c; c = c->parent())
        if (c->name.size() == 15 && std::equal(c->name.begin(), c->name.end(), "ctve_playerpawn",
                                               [](char p, char q) { return std::tolower((unsigned char)p) == q; }))
            if (VmProperty *p = c->findProperty(_vm.name("CollisionRadius")); p && size_t(p->slot) < c->defaults.size())
                return c->defaults[size_t(p->slot)].asFloat();
    return climbFloat(a, "CollisionRadius", 17);
}

// TestStepUp (0x10369b50), for a move by `delta` from `start` (a box
// `extent`) blocked by `hit`: up, on by the move, then down onto a floor.
// Against a wall of the level it climbs only to the top of the wall's own
// polygon when that's within reach, so a step under a low lintel is found;
// else up to `stepHeight` + 1 (all of it, or the climb fails). On meeting
// another wall it climbs again, while the move is still under a tenth
// done. Found, the ledge is told: LedgeHeight (the feet on it), LedgeNormal
// (its floor's), LedgeItem (its node), and with `height` the room over it
// (HeadRoom, a half-height). `hit` becomes the wall a move barely begun
// met instead. How far on it got (0-1), 0 if nowhere.
float ScriptLevel::testStepUp(VmObject *a, Sweep &hit, float stepHeight, float height, const Vec &start, Vec delta,
                              const Vec &extent) {
    auto set = [&](const char *name, const Value &v) {
        if (Value *p = prop(a, name))
            *p = v;
    };
    if (const Value *loc = prop(a, "Location"))
        set("LedgeHeight", Value::floatValue(Vm::vectorOf(*loc)[2] - climbFloat(a, "CollisionHeight", 0)));
    // What was hit (GetSurfaceInfo): its node and surface on the level's
    // BSP, a ladder's surface told apart; SurfaceHitType keeps it.
    auto surfaceOf = [&](const Sweep &h, int32_t &node, int32_t &surf) {
        node = -1;
        surf = -1;
        int type = 0;
        if (h.actor == _levelInfo && h.node >= 0 && size_t(h.node) < _model.nodes.size()) {
            node = h.node;
            surf = _model.nodes[size_t(node)].surf;
            type = 3;
            if (surf >= 0 && size_t(surf) < _model.surfs.size())
                if (VmObject *t = surfaceTextureOf(surf))
                    if (const Value *tag = prop(t, "TexTag"); tag && tag->asInt() == kLadderTag)
                        type = 4;
        } else if (h.actor) {
            type = _vm.isA(h.actor, "Mover") ? 2 : 1;
        }
        return type;
    };
    int32_t node = -1;
    int32_t surf = -1;
    int type = surfaceOf(hit, node, surf);
    if (Value *p = prop(a, "SurfaceHitType"))
        *p = Value::byteValue(type);
    const float len2d = maths::hypot(delta[0], delta[1]);
    Vec p = start;
    Vec v{};
    float done = 0;
    bool byNode = false;
    bool last = false;
    while (p[2] - start[2] < stepHeight && !last) {
        const int32_t wasNode = node;
        const int32_t wasSurf = surf;
        const float left = stepHeight - (p[2] - start[2]);
        float up = left;
        if (node >= 0) {
            const float top = nodeTop(node) - (p[2] - extent[2]);
            if (top >= 0 && top <= left && hit.normal[2] <= 0.65f) {
                up = top;
                byNode = true;
            }
        }
        v = {0, 0, up + 1};
        const Sweep rise = sweep(a, p, add(p, v), extent);
        if (rise.hit()) {
            if (type != 2)
                break;
            last = true;
        }
        p = add(p, mul(v, rise.time));
        Sweep on = sweep(a, p, add(p, delta), extent);
        p = add(p, mul(delta, on.time));
        done += (1 - done) * on.time;
        if (!on.hit() || on.node < 0)
            break;
        on.node = touchingNode(on.node, on.normal, p, extent[0], extent[2]);
        type = surfaceOf(on, node, surf);
        if (surf == wasSurf && node == wasNode) {
            done = 0;
            break;
        }
        if (surf != wasSurf) {
            // Another wall: climbed again only if the move had barely begun
            // and its last climb was clear; a different one met at once
            // is what blocked the move.
            if (done >= 0.1f || std::fabs((p[2] - start[2]) - v[2]) > 1e-3f)
                break;
            if (std::fabs(on.normal[0] - hit.normal[0]) > 1e-4f || std::fabs(on.normal[1] - hit.normal[1]) > 1e-4f ||
                std::fabs(on.normal[2] - hit.normal[2]) > 1e-4f) {
                if (done < 0.01f) {
                    hit = on;
                    done = 0;
                }
                break;
            }
        }
        node = on.node;
        delta = mul(delta, 1 - on.time);
    }
    if (len2d * done < 3 && done < 0.99f)
        return 0;
    const Sweep down = sweep(a, p, add(p, {0, 0, -((p[2] - start[2]) + 1)}), extent);
    if (!down.hit())
        return 0;
    if (down.normal[2] <= 0.65f) {
        const bool same = std::fabs(down.normal[0] - hit.normal[0]) < 1e-4f &&
                          std::fabs(down.normal[1] - hit.normal[1]) < 1e-4f &&
                          std::fabs(down.normal[2] - hit.normal[2]) < 1e-4f;
        if (!byNode || !((done > 0.1f && down.time < 0.1f) || same))
            return 0;
    }
    set("LedgeHeight", Value::floatValue(down.at[2] - extent[2]));
    set("LedgeItem", Value::intValue(down.node));
    set("LedgeNormal", _vm.vectorValue(down.normal[0], down.normal[1], down.normal[2]));
    if (height == 0)
        return done;
    // The room over it: swept twice the box's reach, counted once (as the
    // engine does).
    const float d = height - extent[2];
    if (d == 0) {
        set("HeadRoom", Value::floatValue(height));
        return done;
    }
    const Sweep room = sweep(a, down.at, add(down.at, {0, 0, 2 * d}), extent);
    set("HeadRoom", Value::floatValue(d * room.time + extent[2]));
    return done;
}

// GetNodeHighPoint: the top of a BSP node's own polygon.
float ScriptLevel::nodeTop(int32_t node) {
    float top = -1e8f;
    if (node < 0 || size_t(node) >= _model.nodes.size())
        return top;
    const BspNode &n = _model.nodes[size_t(node)];
    for (int k = 0; k < n.vertexCount; ++k) {
        const size_t v = size_t(n.vertPool + k);
        if (v >= _model.verts.size())
            break;
        const int32_t pi = _model.verts[v].point;
        if (pi >= 0 && size_t(pi) < _model.points.size())
            top = std::max(top, _model.points[size_t(pi)][2]);
    }
    return top;
}

// TestHitIntegrity's choice (0x10369610): of the nodes sharing the plane
// hit, the first whose polygon reaches the box at `at`, its reach along a
// slanted wall widened toward its corners' (and 0.1 more); else `node`.
int32_t ScriptLevel::touchingNode(int32_t node, const Vec &normal, const Vec &at, float radius, float height) {
    if (node < 0 || std::fabs(normal[2]) > 0.99f)
        return node;
    const Vec in = flat(mul(normal, -1));
    if (length(in) < 1e-4f)
        return node;
    const Vec x = unit(in);
    const Vec y{-x[1], x[0], 0};
    const float hx = std::fabs(x[0]);
    const float hy = std::fabs(x[1]);
    const float wide = std::max(hx, hy) > 0 ? std::min(hx, hy) / std::max(hx, hy) : 0;
    const float r = radius + wide * (std::sqrt(2.0f) * radius - radius) + 0.1f;
    const float h = height + 0.1f;
    for (int32_t at2 = node, guard = 0; at2 >= 0 && size_t(at2) < _model.nodes.size() && guard < 1000; ++guard) {
        const BspNode &n = _model.nodes[size_t(at2)];
        bool beyond[5] = {true, true, true, true, true};
        for (int k = 0; k < n.vertexCount; ++k) {
            const size_t v = size_t(n.vertPool + k);
            if (v >= _model.verts.size())
                break;
            const int32_t pi = _model.verts[v].point;
            if (pi < 0 || size_t(pi) >= _model.points.size())
                continue;
            const Vec3f &q = _model.points[size_t(pi)];
            const Vec d{q[0] - at[0], q[1] - at[1], q[2] - at[2]};
            const float along = dot(d, y);
            beyond[0] = beyond[0] && along > r;
            beyond[1] = beyond[1] && along < -r;
            beyond[2] = beyond[2] && d[2] > h;
            beyond[3] = beyond[3] && d[2] < -h;
            beyond[4] = beyond[4] && dot(d, x) < -r;
        }
        if (n.vertexCount > 0 && !(beyond[0] || beyond[1] || beyond[2] || beyond[3] || beyond[4]))
            return at2;
        if (n.planeNode <= 0 || n.planeNode == at2)
            break;
        at2 = n.planeNode;
    }
    return node;
}

// TestForStrongLedgeFooting: floor (0.9 or flatter) 2 units under the
// ledge's top just past the wall: 10, 20 or 24 units in from the player's
// side.
bool ScriptLevel::strongFooting(VmObject *a, const Vec &normal, const Vec &at) {
    const float radius = climbFloat(a, "CollisionRadius", 17);
    const float ledge = climbFloat(a, "LedgeHeight", 0);
    for (const float in : {10.0f, 20.0f, 24.0f}) {
        const Vec p{at[0] - normal[0] * (radius + in), at[1] - normal[1] * (radius + in), ledge + 1};
        const Sweep s = sweep(a, p, add(p, {0, 0, -2}), {});
        if (s.hit() && std::fabs(s.normal[2]) > 0.9f)
            return true;
    }
    return false;
}

// TestForHandHold: the wall facing the player 2 under the ledge's top,
// and floor under the hands 8 units to either side along it; the player's
// Base becomes what the hands are on.
bool ScriptLevel::handHold(VmObject *a, const Vec &normal, const Vec &at) {
    const float radius = climbFloat(a, "CollisionRadius", 17);
    const float ledge = climbFloat(a, "LedgeHeight", 0);
    const Vec from{at[0], at[1], ledge - 2};
    const Sweep wall = sweep(a, from, sub(from, mul(normal, 1.6f * radius)), {});
    if (!wall.hit() || dot(normal, wall.normal) <= 0.99f)
        return false;
    const Vec hands = add(sub(wall.at, mul(normal, 0.9f)), {0, 0, 3});
    const Vec side{-normal[1], normal[0], 0};
    VmObject *on = nullptr;
    for (const float k : {8.0f, -8.0f}) {
        const Vec p = add(hands, mul(side, k));
        const Sweep s = sweep(a, p, add(p, {0, 0, -2}), {});
        if (!s.hit() || std::fabs(s.normal[2]) <= 0.9f)
            return false;
        on = s.actor;
    }
    const Value *base = prop(a, "Base");
    if (on && (!base || base->asObject() != on))
        setBase(a, on);
    return true;
}

// TestForHangLedge: from the hands (`at` raised by StandCollisionHeight +
// ArmCollisionHeight) up clear by twice the hands' height, 4 units into
// the wall clear, and down onto the ledge; `at` ends there.
bool ScriptLevel::hangLedge(VmObject *a, const Vec &normal, Vec &at) {
    const float radius = climbFloat(a, "CollisionRadius", 17);
    const float hand = climbFloat(a, "HandCollisionHeight", 4);
    at[2] += climbFloat(a, "StandCollisionHeight", 49.5f) + climbFloat(a, "ArmCollisionHeight", 7.5f);
    const Vec e{radius, radius, hand};
    const Vec up = add(at, {0, 0, 2 * hand});
    if (sweep(a, at, up, e).hit())
        return false;
    const Vec in = sub(up, mul(normal, 4));
    if (sweep(a, up, in, e).hit())
        return false;
    const Sweep down = sweep(a, in, add(in, {0, 0, -2 * hand}), e);
    if (!down.hit())
        return false;
    at = down.at;
    return true;
}

// TestForLedge, for a move blocked by `hit` with `delta`
// of it left. True for a ledge to pull up onto: head on to an upright
// wall (the move and the view both within -0.85 of it), not crouching,
// and not in a level without action unless climbing; probed up to twice
// ArmCollisionHeight + StandCollisionHeight. Over MaxStepHeight + 1 up,
// it's deep enough (1.6 of the class's radius over 45 high, else 0.5),
// flat (0.9), with footing and a hand hold. With `out`, a lower step: the
// share of the move it took (0x1036badd), the player ducked or moved up
// onto it.
bool ScriptLevel::testForLedge(VmObject *a, Sweep &hit, const Vec &delta, float *out) {
    if (out)
        *out = 0;
    const Vec f = flat(delta);
    if (length(f) < 1e-4f)
        return false;
    const Value *loc = prop(a, "Location");
    if (!loc)
        return false;
    const Vec at = Vm::vectorOf(*loc);
    const float dR = defaultRadius(a);
    const float s = 2 * dR;
    const float radius = climbFloat(a, "CollisionRadius", 17);
    const float height = climbFloat(a, "CollisionHeight", 49.5f);
    const float duck = climbFloat(a, "DuckCollisionHeight", 32.5f);
    const float step = climbFloat(a, "MaxStepHeight", 25);
    const float arm = climbFloat(a, "ArmCollisionHeight", 7.5f);
    const float stand = climbFloat(a, "StandCollisionHeight", 49.5f);
    const int physics = prop(a, "Physics") ? prop(a, "Physics")->asInt() : 0;
    const bool crouching = prop(a, "bIsCrouching") && prop(a, "bIsCrouching")->asBool();
    bool noAction = false;
    if (VmObject *li = _levelInfo)
        if (const Value *v = prop(li, "bNoActionLevel"))
            noAction = v->asBool();
    // Which of the polygons in the plane hit the box is on (TestHitIntegrity).
    if (hit.actor == _levelInfo)
        hit.node = touchingNode(hit.node, hit.normal, at, radius, height);
    const bool headOn = std::fabs(hit.normal[2]) < 0.1f && dot(f, hit.normal) < -0.85f &&
                        dot(viewX(a), hit.normal) < -0.85f && !crouching && (!noAction || physics == kPhysClimbing);
    if (!headOn && !out)
        return false;
    // Standing and walking, it looks from the feet with its ducked box: if
    // that could go on, pushing on over 0.3 s ducks it under (auto-duck).
    Vec start = at;
    Vec e{radius, radius, height};
    bool autoDuck = false;
    const Value *duckStage = prop(a, "DuckStage");
    if (height > duck + 1 && (!duckStage || duckStage->asInt() == 0) && physics == kPhysWalking) {
        start[2] = at[2] - height + duck + 1;
        e[2] = duck + 1;
        Vec hit;
        Vec normal;
        autoDuck = !trace(a, start, add(start, mul(f, s)), e, true, hit, normal) &&
                   climbFloat(a, "PushToAutoDuckTimer", 0) > 0.3f;
    }
    const float r = headOn ? testStepUp(a, hit, 2 * (arm + stand), stand, start, mul(f, s), e)
                           : testStepUp(a, hit, step, height, start, mul(f, s), e);
    const float depth = r * s;
    if (Value *p = prop(a, "LedgeDepth"))
        *p = Value::floatValue(depth);
    const float rise = climbFloat(a, "LedgeHeight", 0) - (at[2] - height);
    if (rise > step + 1) {
        const Value *ln = prop(a, "LedgeNormal");
        const Value *item = prop(a, "LedgeItem");
        return headOn && r > 0 && depth > dR * (rise > 45 ? 1.6f : 0.5f) && ln && Vm::vectorOf(*ln)[2] > 0.9f &&
               (!item || item->asInt() >= 0) && strongFooting(a, hit.normal, at) && handHold(a, hit.normal, at);
    }
    if (!out)
        return false;
    if (r <= 0 || rise <= 0.01f) {
        if (autoDuck) {
            forceDuck(a);
            *out = 1;
        }
        return false;
    }
    // A step: at least 0.4 of the class's radius deep (a third of a unit's
    // depth or more, as the engine's share comes to), with room over it,
    // else (walking, not crouching) the player ducks to go on.
    const float share = std::clamp(depth / 3, 0.0f, 1.0f);
    if (depth < 0.4f * dR || share <= 0.99f)
        return false;
    if (!crouching && climbFloat(a, "HeadRoom", height) < height) {
        if (physics == kPhysWalking) {
            forceDuck(a);
            *out = share;
        }
        return false;
    }
    *out = stepUpOnto(a, rise, delta);
    return false;
}

// TestForLedge's step: the player moved up onto it (at least 1) and on by
// the move (at least 3 across); stopped at once there on a slope, up
// MaxStepHeight + 1 and on again. How far on it got (0 when it didn't, the
// player put back down).
float ScriptLevel::stepUpOnto(VmObject *a, float rise, const Vec &delta) {
    const float step = climbFloat(a, "MaxStepHeight", 25);
    const Vec forward = maths::hypot(delta[0], delta[1]) < 3 ? mul(flat(delta), 3) : Vec{delta[0], delta[1], 0};
    float up = std::max(rise, 1.0f);
    moveActor(a, {0, 0, up});
    MoveHit on = moveActor(a, forward);
    const Value *ln = prop(a, "LedgeNormal");
    if (on.time < 0.01f && ln && Vm::vectorOf(*ln)[2] < 0.999f && up < step + 1) {
        up = step + 1;
        moveActor(a, {0, 0, up});
        on = moveActor(a, forward);
    }
    if (on.time < 0.01f) {
        moveActor(a, {0, 0, -up});
        return 0;
    }
    return on.time;
}

// ForceDuck: the player made to crouch where it is (its scripts' walking
// state shrinks it to its ducked height and keeps it so while
// CollisionHeightOverride is set and it's near ForceDuckLocation).
void ScriptLevel::forceDuck(VmObject *a) {
    const float height = climbFloat(a, "CollisionHeight", 49.5f);
    const float duck = climbFloat(a, "DuckCollisionHeight", 32.5f);
    if (Value *o = prop(a, "CollisionHeightOverride"); o && o->asFloat() == 0)
        *o = Value::floatValue(height);
    if (Value *f = prop(a, "ForceDuckLocation")) {
        const Vec at = Vm::vectorOf(*prop(a, "Location"));
        _vm.setVector(*f, at[0], at[1], at[2] + duck - height);
    }
    if (Value *c = prop(a, "bIsCrouching"))
        *c = Value::boolValue(true);
}

// CheckClimbing: a ladder (its texture's TexTag TT_Ladder) 1.6 radii
// ahead at the feet (4 over them), the chest and/or the head (4 under
// it), as asked. With `snap`, ahead is into the wall met (upright, met
// head on), and the player is put against the ladder, 2 units off it.
bool ScriptLevel::checkClimbing(VmObject *a, const Vec &wallNormal, const Vec &dir, bool snap, bool feet, bool chest,
                                bool head) {
    if (const Value *c = prop(a, "bIsCrouching"); c && c->asBool())
        return false;
    const Value *loc = prop(a, "Location");
    if (!loc)
        return false;
    const float radius = climbFloat(a, "CollisionRadius", 17);
    const float height = climbFloat(a, "CollisionHeight", 49.5f);
    const Vec x = viewX(a);
    Vec ahead;
    if (snap) {
        if (std::fabs(wallNormal[2]) > 0.1f || dot(wallNormal, unit(dir)) > 0.85f || dot(wallNormal, x) > 0.85f)
            return false;
        ahead = mul(wallNormal, -1.6f * radius);
    } else {
        ahead = mul(x, 1.6f * radius);
    }
    const Vec at = Vm::vectorOf(*loc);
    auto ladderFrom = [&](const Vec &from) {
        VmObject *t = surfaceTexture(from, add(from, ahead));
        const Value *tag = t ? prop(t, "TexTag") : nullptr;
        return tag && tag->asInt() == kLadderTag;
    };
    if (feet && !ladderFrom({at[0], at[1], at[2] - height + 4}))
        return false;
    if (chest && !ladderFrom(at))
        return false;
    if (head && !ladderFrom({at[0], at[1], at[2] + height - 4}))
        return false;
    if (snap) {
        moveActor(a, ahead);
        if (a->deleted)
            return false;
        // 2 units off it, and kept 12 inside the ladder polygon's edges
        // (GetNodeXOffsets).
        const Vec now = Vm::vectorOf(*prop(a, "Location"));
        const Vec side{-wallNormal[1], wallNormal[0], 0};
        float lo = 0;
        float hi = 0;
        float o = 0;
        if (nodeSideExtent(now, add(now, mul(wallNormal, -(radius + 8))), side, lo, hi))
            o = lo > -12 ? lo + 12 : hi < 12 ? hi - 12 : 0;
        setLocation(a, add(add(now, mul(wallNormal, 2)), mul(side, o)));
    }
    return true;
}

// Facing into the wall, then the player's scripts asked to change to
// `physics`; their Rotation put back if they say no.
bool ScriptLevel::askClimb(VmObject *a, const Vec &wallNormal, int physics) {
    Value *r = prop(a, "Rotation");
    const Value before = r ? *r : Value{};
    if (r) {
        const auto f = facing(mul(wallNormal, -1));
        *r = _vm.rotatorValue(f[0], f[1], f[2]);
    }
    const bool yes = _vm.callEvent(a, "ChangePhysics", {Value::byteValue(physics)}).asBool();
    if (!yes && r && !a->deleted)
        *r = before;
    return yes;
}

// physFalling's catch, after a falling move of the player in its
// reaching jump (CollisionHeight = StandCollisionHeight +
// ArmCollisionHeight) moving toward what's 6 units ahead: a ladder there
// (Climbing), else a ledge its hands can hang from (Hanging), the player
// put there with the box's top at the ledge.
void ScriptLevel::climbCheck(VmObject *a, bool falling, float dt) {
    (void)dt;
    if (!falling || !_vm.isA(a, "CTVE_PlayerPawn"))
        return;
    const Value *loc = prop(a, "Location");
    if (!loc)
        return;
    const float radius = climbFloat(a, "CollisionRadius", 17);
    const float height = climbFloat(a, "CollisionHeight", 49.5f);
    const float arm = climbFloat(a, "ArmCollisionHeight", 7.5f);
    const float stand = climbFloat(a, "StandCollisionHeight", 49.5f);
    const float hand = climbFloat(a, "HandCollisionHeight", 4);
    if (std::fabs(height - (stand + arm)) > 0.01f)
        return;
    const Vec x = viewX(a);
    const Vec f6 = mul(x, 6);
    const Value *vel = prop(a, "Velocity");
    if (vel && dot(Vm::vectorOf(*vel), f6) <= -1)
        return;
    const Vec at = Vm::vectorOf(*loc);
    const Vec s = add(at, {0, 0, stand});
    const Sweep wall = sweep(a, s, add(s, f6), {radius, radius, arm + hand});
    if (!wall.hit() || std::fabs(wall.normal[2]) >= 0.1f || dot(x, wall.normal) >= 0.85f)
        return;
    const Vec n = wall.normal;
    if (checkClimbing(a, n, f6, true, false, true, true) && askClimb(a, n, kPhysClimbing))
        return;
    if (a->deleted)
        return;
    Vec p = add(add(s, mul(f6, wall.time)), n);
    p[2] -= arm;
    Sweep met = wall;
    const float got = testStepUp(a, met, 2 * (arm + hand), stand, p, mul(x, radius), {radius, radius, hand});
    const float depth = got * radius;
    if (Value *d = prop(a, "LedgeDepth"))
        *d = Value::floatValue(depth);
    const Value *ln = prop(a, "LedgeNormal");
    if (got <= 0 || depth < 4 || !ln || Vm::vectorOf(*ln)[2] <= 0.9f)
        return;
    Vec hang{p[0], p[1], climbFloat(a, "LedgeHeight", 0) - stand - arm};
    const Vec e{radius, radius, height};
    if (sweep(a, at, hang, e).hit()) {
        const Vec nearer = add(at, mul(sub(hang, at), 0.98f));
        const float dx = nearer[0] - hang[0];
        const float dy = nearer[1] - hang[1];
        if (std::sqrt(dx * dx + dy * dy) > 4 || sweep(a, at, nearer, e).hit())
            return;
        hang = nearer;
    }
    Vec ledge = hang;
    if (!hangLedge(a, n, ledge) || !handHold(a, n, hang))
        return;
    if (askClimb(a, n, kPhysHanging) && !a->deleted)
        setLocation(a, hang);
}

// Moved straight there (the climbing moves are the animations'), with the
// camera's smoothing told so it eases after, as the scripts do for their
// own jumps of the player (LocationOffset).
void ScriptLevel::setLocation(VmObject *a, const Vec &to) {
    Value *loc = prop(a, "Location");
    if (!loc)
        return;
    const Vec from = Vm::vectorOf(*loc);
    _vm.setVector(*loc, to[0], to[1], to[2]);
    updateRegion(a);
    if (Value *off = prop(a, "LocationOffset")) {
        const Vec o = sub(Vm::vectorOf(*off), sub(to, from));
        _vm.setVector(*off, o[0], o[1], o[2]);
    }
}

void ScriptLevel::climbPhysics(VmObject *a, int physics, float dt) {
    Value *velocity = prop(a, "Velocity");
    Value *loc = prop(a, "Location");
    if (!velocity || !loc || dt <= 0)
        return;
    const Vec accel = prop(a, "Acceleration") ? Vm::vectorOf(*prop(a, "Acceleration")) : Vec{};
    const float height = climbFloat(a, "CollisionHeight", 49.5f);
    const Vec x = viewX(a);
    const Vec old = Vm::vectorOf(*loc);
    auto moved = [&] {
        if (a->deleted)
            return;
        const Vec v = mul(sub(Vm::vectorOf(*loc), old), 1 / dt);
        _vm.setVector(*velocity, v[0], v[1], v[2]);
    };

    if (physics == kPhysClimbing) {
        // physClimbing: by its acceleration while there's ladder at the
        // feet going down, at the head going up; onto a floor, landed. At
        // the top, 4 units on and a ledge there pulled up onto; at the
        // bottom with no ladder, fallen.
        const Vec d = mul(accel, dt);
        if (checkClimbing(a, {}, d, false, d[2] < 0, false, d[2] > 0)) {
            const MoveHit h = moveActor(a, d);
            if (!a->deleted && h.hit() && h.normal[2] > 0) {
                Value *v = prop(a, "Velocity");
                if (v) {
                    Vec now = Vm::vectorOf(*v);
                    _vm.setVector(*v, now[0], now[1], 0);
                }
                _vm.callEvent(a, "Landed", {_vm.vectorValue(h.normal[0], h.normal[1], h.normal[2])});
                return;
            }
        } else if (d[2] > 0) {
            const MoveHit h = moveActor(a, mul(x, 4));
            Sweep hit = sweepOf(h);
            if (!a->deleted && h.hit() && testForLedge(a, hit, mul(x, 4)) &&
                _vm.callEvent(a, "ChangePhysics", {Value::byteValue(kPhysClambering)}).asBool())
                return;
        } else if (_vm.callEvent(a, "ChangePhysics", {Value::byteValue(kPhysFalling)}).asBool()) {
            return;
        }
        moved();
        return;
    }

    if (physics == kPhysHanging) {
        // physHanging: along the ledge by its acceleration, a hand's box
        // swept over the ledge, as far as there's a hand hold; no ledge
        // under the hands, it falls (the scripts' Falling).
        Vec d = mul(accel, dt);
        const Vec n = flat(mul(x, -1));
        Vec p = Vm::vectorOf(*loc);
        if (!hangLedge(a, n, p)) {
            _vm.callEvent(a, "Falling");
        } else {
            const float radius = climbFloat(a, "CollisionRadius", 17);
            const float hand = climbFloat(a, "HandCollisionHeight", 4);
            d = mul(d, sweep(a, p, add(p, d), {radius, radius, hand}).time);
            if (handHold(a, n, add(Vm::vectorOf(*loc), d)))
                moveActor(a, d);
        }
        moved();
        return;
    }

    // Clambering, as ACTVE_PlayerPawn::physClambering: up at
    // DodgeClickTimer units a second (its scripts' PlayClambering sets
    // 100 or 130) until its feet are over the ledge (LedgeHeight), feeling
    // 4 units forward; once clear (or 4 over), Landed with what it felt
    // (its scripts set the rise to 0); then forward at 120 a second until
    // something stops it, when it walks. Blocked going up: it falls.
    _vm.setVector(*velocity, 0, 0, 0);
    if (Value *ac = prop(a, "Acceleration"))
        _vm.setVector(*ac, 0, 0, 0);
    const float rise = climbFloat(a, "DodgeClickTimer", 0);
    if (rise > 0) {
        const MoveHit up = moveActor(a, {0, 0, rise * dt});
        if (a->deleted)
            return;
        if (up.hit()) {
            _vm.callEvent(a, "ChangePhysics", {Value::byteValue(kPhysFalling)});
            return;
        }
    }
    const float over = Vm::vectorOf(*loc)[2] - height - climbFloat(a, "LedgeHeight", 0);
    if (over < 0)
        return;
    if (rise > 0) {
        const MoveHit ahead = moveActor(a, mul(x, 4));
        if (!a->deleted && (!ahead.hit() || over > 4))
            _vm.callEvent(a, "Landed", {_vm.vectorValue(ahead.normal[0], ahead.normal[1], ahead.normal[2])});
    } else {
        const MoveHit on = moveActor(a, mul(x, 120 * dt));
        if (!a->deleted && on.hit())
            _vm.callEvent(a, "ChangePhysics", {Value::byteValue(kPhysWalking)});
    }
}

// Where a pull up onto a ledge ends: standing on it, past the wall.
std::array<float, 3> ScriptLevel::Clamber::to(float height) const {
    return {from[0] + forward[0] * reach, from[1] + forward[1] * reach, ledge + height + 1};
}

// A pull up ended (its scripts walk again as its animation ends): on the
// ledge, wherever the animation had got to.
void ScriptLevel::endClamber(VmObject *a) {
    auto it = _clambers.find(a);
    if (it == _clambers.end())
        return;
    const float height = prop(a, "CollisionHeight") ? prop(a, "CollisionHeight")->asFloat() : 49.5f;
    const Vec to = it->second.to(height);
    _clambers.erase(it);
    if (clear(to, extentOf(a), a))
        setLocation(a, to);
}

} // namespace reluva::unreal
