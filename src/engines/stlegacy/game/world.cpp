// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/world.h"

#include "common/text.h"
#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/render/model_gpu.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <utility>

namespace reluva::stlegacy {

namespace {

struct ClassName {
    ObjectClass type;
    const char *label;
};

constexpr ClassName kClasses[] = {
    {ObjectClass::kCraft, "craft"}, {ObjectClass::kStarbase, "starbase"}, {ObjectClass::kPlanet, "planet"},
    {ObjectClass::kScrap, "scrap"}, {ObjectClass::kNebula, "nebula_obj"}, {ObjectClass::kBackground, "background_obj"},
};

// A model's scale for its realLength (0x56f63d): the length over its box's
// along z, times these.
constexpr float kRealLengthTimes = 112.31669616699219f; // 0x6d79b8
constexpr float kRealLengthOver = 305;                  // 0x6d79b4

// The shield's pad a definition without `shieldPad` has (0x4c943c).
constexpr float kShieldPad = 0.5f;

// A model's box about its points, in its own axes: its mesh nodes' points
// placed by their nodes, every level of detail's.
struct ModelBox {
    bool found = false;
    std::array<float, 3> lo = {0, 0, 0};
    std::array<float, 3> hi = {0, 0, 0};
    /**
     * The biggest of the box's half-extents times the square root of 3,
     * the ellipsoid 0x4c83b0 starts from, made as small as still holds
     * every point (0x4c7ee0): in the model's own units.
     */
    float reach = 0;
};

// How far out of the box's ellipsoid its furthest point is, squared
// (0x4c7ee0): over each point, the sum of its offsets from the box's
// middle over the ellipsoid's half-axes, squared. An axis of no extent
// would be a division by 0 in the program: it is left out here.
float ellipsoidReach(const ModelBox &box, const std::vector<std::array<float, 3>> &points) {
    std::array<double, 3> middle;
    std::array<double, 3> axis;
    for (size_t k = 0; k < 3; ++k) {
        middle[k] = (double(box.lo[k]) + double(box.hi[k])) * 0.5;
        axis[k] = float((double(box.hi[k]) - double(box.lo[k])) * 1.7320507764816284 * 0.5); // 0x6c2780
    }
    double most = 0;
    for (const std::array<float, 3> &p : points) {
        double sum = 0;
        for (size_t k = 0; k < 3; ++k)
            if (axis[k] > 0) {
                const double u = (double(p[k]) - middle[k]) / axis[k];
                sum += u * u;
            }
        most = std::max(most, sum);
    }
    return float(std::max({axis[0], axis[1], axis[2]}) * std::sqrt(most));
}

ModelBox modelBox(const GameFiles &files, const std::string &name) {
    ModelBox box;
    const std::optional<std::string> path = files.findModel(name);
    std::vector<uint8_t> bytes;
    M3dModel model;
    if (!path || files.read(*path, bytes) || readM3d(bytes, model))
        return box;
    const std::vector<Xform> placed = placeNodes(model);
    std::vector<std::array<float, 3>> all;
    for (size_t n = 0; n < model.nodes.size(); ++n) {
        const int mesh = model.nodes[n].mesh;
        if (mesh < 0 || size_t(mesh) >= model.meshes.size())
            continue;
        const std::vector<float> &points = model.meshes[size_t(mesh)].positions;
        for (size_t i = 0; i + 2 < points.size(); i += 3) {
            const std::array<float, 3> p = placed[n].apply(&points[i]);
            for (size_t k = 0; k < 3; ++k) {
                box.lo[k] = box.found ? std::min(box.lo[k], p[k]) : p[k];
                box.hi[k] = box.found ? std::max(box.hi[k], p[k]) : p[k];
            }
            box.found = true;
            all.push_back(p);
        }
    }
    if (box.found)
        box.reach = ellipsoidReach(box, all);
    return box;
}

// The centre and scale of an object's model, by its definition.
void placeModel(const GameFiles &files, const OdfObject &def, GameObject &g, std::map<std::string, ModelBox> &boxes) {
    std::string name = g.odf;
    if (const std::string *base = def.table.find("baseName"))
        name = odfQuoted(*base).value_or(*base);
    auto it = boxes.find(text::toLower(name));
    if (it == boxes.end())
        it = boxes.emplace(text::toLower(name), modelBox(files, name)).first;
    const ModelBox &box = it->second;
    // Above -1 (0x4c7b89, against 0x6aa8a0), realLength sets the scale;
    // else scaleM3D does (0x4c7bbd), both read by 0x4c8c9b.
    const std::string *real = def.table.find("realLength");
    const float length = real ? odfReal(*real) : -1;
    const float depth = box.hi[2] - box.lo[2];
    if (length > -1) {
        // A box of no depth would make it infinite: not reproduced, kept at 1.
        if (depth > 0)
            g.modelScale = length * kRealLengthTimes / (depth * kRealLengthOver);
    } else if (const std::string *scale = def.table.find("scaleM3D")) {
        g.modelScale = odfReal(*scale);
    }
    if (!box.found)
        return;
    // The node's sphere is the ellipsoid's biggest half-axis with the
    // shield's pad added (0x4c857b, 0x4c85cb).
    const std::string *pad = def.table.find("shieldPad");
    g.radius = box.reach * g.modelScale + (pad ? odfReal(*pad) : kShieldPad);
    for (size_t k = 0; k < 3; ++k)
        g.centre[k] = (box.lo[k] + box.hi[k]) * 0.5f * g.modelScale;
}

float length3(const std::array<float, 3> &v) {
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

} // namespace

std::array<float, 3> GameObject::position() const {
    const std::array<float, 12> &t = transform;
    std::array<float, 3> p;
    for (size_t k = 0; k < 3; ++k)
        p[k] = t[9 + k] + centre[0] * t[k] + centre[1] * t[3 + k] + centre[2] * t[6 + k];
    return p;
}

void faceAlong(std::array<float, 12> &transform, const std::array<float, 3> &forward) {
    const float len = length3(forward);
    if (!(len > 0))
        return;
    const std::array<float, 3> f = {forward[0] / len, forward[1] / len, forward[2] / len};
    // Right is up (0, 1, 0) crossed with forward: (f.z, 0, -f.x).
    std::array<float, 3> r = {f[2], 0, -f[0]};
    const float rl = length3(r);
    if (rl > 1e-6f)
        r = {r[0] / rl, 0, r[2] / rl};
    else
        r = {1, 0, 0};
    const std::array<float, 3> u = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]};
    for (size_t k = 0; k < 3; ++k) {
        transform[k] = r[k];
        transform[3 + k] = u[k];
        transform[6 + k] = f[k];
    }
}

ObjectClass objectClassNamed(std::string_view label) {
    for (const ClassName &c : kClasses)
        if (text::equalsIgnoreCase(label, c.label))
            return c.type;
    return ObjectClass::kOther;
}

const char *objectClassName(ObjectClass c) {
    for (const ClassName &k : kClasses)
        if (k.type == c)
            return k.label;
    return "other";
}

bool GameObject::craft() const {
    return type == ObjectClass::kCraft || type == ObjectClass::kStarbase || type == ObjectClass::kPlanet;
}

void World::spawn(const GameFiles &files, const SolMap &map, bool planetsInTeams) {
    _objects.clear();
    _byId.clear();
    _teams.clear();
    _skipped = {};
    _engineSettings = readEngineSettings(files);
    std::map<std::string, ModelBox> boxes;
    for (size_t i = 0; i < map.objects.size(); ++i) {
        const SolObject &o = map.objects[i];
        OdfObject def;
        if (files.readOdf(o.odf, def) || def.files.empty()) {
            ++_skipped.noDefinition;
            continue;
        }
        // The class is the factory whose name the quoted value gives
        // (0x62c710 reads it, 32 bytes at most); without one nothing is
        // built (0x486b91).
        const std::string *value = def.table.find("classLabel");
        const std::optional<std::string> label = value ? odfQuoted(*value) : std::nullopt;
        if (!label || label->empty()) {
            ++_skipped.noClass;
            continue;
        }
        GameObject g;
        g.id = int32_t(o.entityId);
        g.label = o.label;
        g.odf = o.odf;
        g.classLabel = *label;
        g.type = objectClassNamed(*label);
        g.team = o.team;
        std::copy(std::begin(o.transform), std::end(o.transform), g.transform.begin());
        g.mapIndex = i;
        placeModel(files, def, g, boxes);
        if (g.type == ObjectClass::kCraft)
            g.flightDefinition = readFlightDefinition(files, def);
        // A planet's sphere is half as big again as its definition's
        // radius: 1500 for 1000 and 600 for 400, as the program's nodes
        // have them (+4's +0x50) in STL12 (inferred).
        if (g.type == ObjectClass::kPlanet)
            if (const std::string *r = def.table.find("radius"))
                g.radius = odfReal(*r) * 1.5f;
        if (const std::string *m = def.table.find("warpSuppressionRadiusMultiplier"))
            g.warpSuppression = odfReal(*m);
        g.flight.warp.radius = g.radius;
        // The id table takes an id once (0x485e70 keeps what 0x4859c0
        // gives back); what it gives a second object of the same id isn't
        // traced, so here that one has none.
        if (_byId.count(g.id)) {
            ++_skipped.idsTaken;
            g.id = 0;
        } else {
            _byId[g.id] = _objects.size();
            // Setting its team puts a craft last in the team's list (0x4866c0, 0x4810ae).
            if (g.craft() && g.team >= 0 && g.team < kTeams && (planetsInTeams || g.type != ObjectClass::kPlanet))
                _teams[g.team].push_back(g.id);
        }
        _objects.push_back(std::move(g));
    }
}

std::map<std::string, size_t> World::classCounts() const {
    std::map<std::string, size_t> out;
    for (const GameObject &o : _objects)
        ++out[text::toLower(o.classLabel)];
    return out;
}

const GameObject *World::find(int32_t id) const {
    if (id >= 0)
        return nullptr;
    const auto it = _byId.find(id);
    return it == _byId.end() || _objects[it->second].removed ? nullptr : &_objects[it->second];
}

GameObject *World::find(int32_t id) {
    return const_cast<GameObject *>(std::as_const(*this).find(id));
}

const GameObject *World::live(int32_t id) const {
    const GameObject *o = find(id);
    return o && !o->dead ? o : nullptr;
}

const GameObject *World::liveCraft(int32_t id) const {
    const GameObject *o = live(id);
    return o && o->craft() ? o : nullptr;
}

const std::vector<int32_t> &World::teamCrafts(int32_t team) const {
    static const std::vector<int32_t> kNone;
    const auto it = _teams.find(team);
    return it == _teams.end() ? kNone : it->second;
}

size_t World::count(const ObjectCount &what) const {
    std::string odf;
    if (!what.odf.empty()) {
        odf = text::toLower(what.odf);
        if (odf.find('.') == std::string::npos)
            odf += ".odf";
    }
    // The radius is compared squared, as a float (0x40d9dc); the distance
    // squared as the x87 unit has it, at double precision.
    const auto radius2 = float(double(what.radius) * double(what.radius));
    size_t n = 0;
    for (const GameObject &o : _objects) {
        if (o.dead)
            continue;
        if (what.team >= 0 && o.team != what.team)
            continue;
        if (!odf.empty()) {
            std::string own = text::toLower(o.odf);
            if (own.find('.') == std::string::npos)
                own += ".odf";
            if (own != odf)
                continue;
        }
        if (what.radius >= 0) {
            const std::array<float, 3> p = o.position();
            const double dx = double(what.at[0]) - double(p[0]);
            const double dy = double(what.at[1]) - double(p[1]);
            const double dz = double(what.at[2]) - double(p[2]);
            if (dz * dz + dy * dy + dx * dx > double(radius2))
                continue;
        }
        if (o.craft() && o.uncounted)
            continue;
        ++n;
    }
    return n;
}

void World::remove(int32_t id) {
    GameObject *o = find(id);
    if (!o)
        return;
    o->removed = true;
    if (o->craft())
        o->dead = true;
}

const GameObject *World::findLabel(std::string_view label) const {
    for (const GameObject &o : _objects)
        if (o.label == label)
            return &o;
    return nullptr;
}

void World::step(float dt, const std::vector<SolPath> &paths) {
    for (GameObject &o : _objects) {
        if (o.dead || o.removed || !o.craft() || !o.flightDefinition.found)
            continue;
        if (o.direct)
            flyDirect(o.transform, o.flight, o.control, o.flightDefinition, _engineSettings, dt);
        else if (o.order.kind != CraftOrder::Kind::kNone)
            stepCraft(o, dt, paths);
        checkWarp(o, dt);
        // Its warp drive's own step, after the craft's (0x634210): asked
        // to start it engages, keeping the AI asking; else, not engaged,
        // the AI's asking is let go.
        Warp &w = o.flight.warp;
        if (w.starting) {
            w.starting = false;
            w.engaged = true;
            w.asked = true;
        } else if (!w.engaged) {
            w.asked = false;
        }
    }
}

void World::checkWarp(GameObject &o, float dt) const {
    Warp &w = o.flight.warp;
    w.inhibitTimer = float(double(w.inhibitTimer) - double(dt));
    if (w.inhibitTimer > 0)
        return;
    w.inhibitTimer = _engineSettings.warpSuppressionTimer;
    const std::array<float, 3> at = o.position();
    // Within the two spheres, compared squared as the program does (0x4ac041).
    const auto within = [&](const GameObject &other, float reach) {
        const std::array<float, 3> c = other.position();
        const float dx = c[0] - at[0];
        const float dy = c[1] - at[1];
        const auto dz = float(double(c[2]) - double(at[2]));
        const auto r = double(reach) + double(o.radius);
        return r * r > double(dz) * double(dz) + double(dx * dx + dy * dy);
    };
    w.inhibited = false;
    for (const GameObject &p : _objects)
        if (!p.removed && p.type == ObjectClass::kPlanet &&
            within(p, float(double(p.radius) * double(_engineSettings.planetWarpSuppression)))) {
            w.inhibited = true;
            return;
        }
    for (const GameObject &c : _objects) {
        if (c.removed || c.dead || !c.craft() || &c == &o)
            continue;
        const auto reach = float(double(c.radius) * double(c.warpSuppression));
        if (reach > 0 && within(c, reach)) {
            w.inhibited = true;
            return;
        }
    }
}

std::array<float, 3> World::clearOf(const GameObject &o, const std::array<float, 3> &at,
                                    std::array<float, 3> goal) const {
    // Seen level, the way from the craft to the goal (0x438136); straight
    // along x when the goal is right above or below it.
    std::array<float, 3> way = {goal[0] - at[0], 0, goal[2] - at[2]};
    const float flat = way[0] * way[0] + way[2] * way[2];
    if (!(flat >= 1e-6f)) // 0x6ab9a4
        way = {1, 0, 0};
    else
        way = {way[0] / std::sqrt(flat), 0, way[2] / std::sqrt(flat)};
    // Each point in a planet's sphere is moved to before it along that
    // way, as far from its middle as the two spheres, a tenth more, and a
    // fifth of the craft's own (the control's +8); at most 10000 times
    // (0x43821d).
    for (int tries = 0; tries < 10000; ++tries) {
        const GameObject *in = nullptr;
        for (const GameObject &p : _objects) {
            if (p.dead || p.removed || p.type != ObjectClass::kPlanet || &p == &o)
                continue;
            const std::array<float, 3> c = p.position();
            const float dx = c[0] - goal[0];
            const float dy = c[1] - goal[1];
            const float dz = c[2] - goal[2];
            if (p.radius * p.radius > dz * dz + (dx * dx + dy * dy)) { // 0x4380e3
                in = &p;
                break;
            }
        }
        if (!in)
            break;
        const float off = (o.radius + in->radius) * 1.1f + o.radius * 0.2f; // 0x438828
        const std::array<float, 3> c = in->position();
        goal = {c[0] - way[0] * off, c[1] - way[1] * off, c[2] - way[2] * off};
    }
    return goal;
}

void World::stepCraft(GameObject &o, float dt, const std::vector<SolPath> &paths) const {
    // The AI's steering and its flight go by the node's position, not +0xe8 (0x485cf0).
    const std::array<float, 3> at = {o.transform[9], o.transform[10], o.transform[11]};
    const float ahead = lookAhead(o.flight, o.radius);
    std::array<float, 3> point;
    std::array<float, 3> goal;
    FlightState &f = o.flight;
    const bool atWarp = f.engines.throttle > 1;
    if (o.order.kind == CraftOrder::Kind::kPath) {
        if (o.order.path >= paths.size() || paths[o.order.path].points.empty()) {
            o.order = {};
            return;
        }
        const std::vector<std::array<float, 3>> &points = paths[o.order.path].points;
        // The AI asks to warp while the path's end is past the warp's
        // limit, or it is at warp, for a warp order (0x4489f1).
        const std::array<float, 3> here = o.position();
        const std::array<float, 3> &end = points.back();
        const double ex = float(end[0] - here[0]);
        const double ey = float(end[1] - here[1]);
        const double ez = float(end[2] - here[2]);
        const double far2 = ex * ex + ey * ey + ez * ez;
        const float far = far2 > 0 ? float(std::sqrt(far2)) : 0;
        if (warpLimit(o.flightDefinition, _engineSettings, f.engines) < far || atWarp)
            f.warp.asked = o.order.type == 0x2d;
        else
            f.warp.asked = false;
        o.order.point = std::min(o.order.point, points.size() - 1);
        // Within the look ahead of a point but the last, it makes for the
        // next, planning the way there anew (0x4414af, 0x441620).
        if (o.order.point + 1 < points.size()) {
            const std::array<float, 3> &p = points[o.order.point];
            const float dx = p[0] - at[0];
            const float dy = p[1] - at[1];
            const float dz = p[2] - at[2];
            if (dz * dz + (dx * dx + dy * dy) < ahead * ahead) {
                ++o.order.point;
                o.order.planned = false;
            }
        }
        if (!o.order.planned) {
            o.order.leg = {at, points[o.order.point]};
            o.order.planned = true;
        }
        point = pointAhead(o.order.leg, at, ahead);
        goal = clearOf(o, at, points.back());
    } else {
        const GameObject *target = find(o.order.target);
        if (!target || target->dead || target == &o)
            return;
        point = goal = target->position();
    }
    f.desiredSpeed = engineTopSpeed(o.flightDefinition, _engineSettings, f.engines, 10000);
    if (f.warp.asked) {
        // How far the goal is, squared; passed at warp, 0 (0x4b7900).
        const std::array<float, 3> here = o.position();
        const double gx = float(goal[0] - here[0]);
        const double gy = float(goal[1] - here[1]);
        const double gz = float(goal[2] - here[2]);
        const auto d2 = float(gx * gx + gy * gy + gz * gz);
        f.warp.goal2 = atWarp && d2 > f.warp.goal2 ? 0 : d2;
    }
    steerFor(f, at, point, goal);
    if (f.warp.asked)
        askWarp(f, o.transform, point, o.flightDefinition, _engineSettings);
    fly(o.transform, f, o.flightDefinition, _engineSettings, dt);
    // Stopped at a path's end, the order is done: what the program does
    // there (0x441897) isn't followed.
    if (o.order.kind == CraftOrder::Kind::kPath && o.flight.velocity == std::array<float, 3>{0, 0, 0}) {
        const float dx = o.transform[9] - goal[0];
        const float dy = o.transform[10] - goal[1];
        const float dz = o.transform[11] - goal[2];
        if (dx * dx + dy * dy + dz * dz < 1e-4f)
            o.order = {};
    }
}

} // namespace reluva::stlegacy
