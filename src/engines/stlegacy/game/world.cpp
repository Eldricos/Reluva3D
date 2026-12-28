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

// A model's box about its points, in its own axes: its mesh nodes' points
// placed by their nodes, every level of detail's.
struct ModelBox {
    bool found = false;
    std::array<float, 3> lo = {0, 0, 0};
    std::array<float, 3> hi = {0, 0, 0};
};

ModelBox modelBox(const GameFiles &files, const std::string &name) {
    ModelBox box;
    const std::optional<std::string> path = files.findModel(name);
    std::vector<uint8_t> bytes;
    M3dModel model;
    if (!path || files.read(*path, bytes) || readM3d(bytes, model))
        return box;
    const std::vector<Xform> placed = placeNodes(model);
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
        }
    }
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
    if (box.found)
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
    for (GameObject &o : _objects)
        if (!o.dead && !o.removed && o.craft() && o.order.kind != CraftOrder::Kind::kNone)
            stepCraft(o, dt, paths);
}

void World::stepCraft(GameObject &o, float dt, const std::vector<SolPath> &paths) const {
    const float before = o.speed;
    if (o.maxSpeed > 0 && o.acceleration > 0) {
        const float change = o.acceleration * dt;
        if (o.speed < o.maxSpeed)
            o.speed = std::min(o.maxSpeed, o.speed + change);
        else
            o.speed = std::max(o.maxSpeed, o.speed - change);
    }
    float left = (before + o.speed) * 0.5f * dt;
    while (left > 0) {
        std::array<float, 3> to;
        if (o.order.kind == CraftOrder::Kind::kPath) {
            if (o.order.path >= paths.size() || o.order.point >= paths[o.order.path].points.size()) {
                o.order = {};
                o.speed = 0;
                return;
            }
            to = paths[o.order.path].points[o.order.point];
        } else {
            const GameObject *target = find(o.order.target);
            if (!target || target->dead || target == &o)
                return;
            to = target->position();
        }
        // The point is made for by the craft's position (+0xe8), not its model's.
        const std::array<float, 3> at = o.position();
        const std::array<float, 3> way = {to[0] - at[0], to[1] - at[1], to[2] - at[2]};
        const float distance = length3(way);
        if (distance > 0)
            faceAlong(o.transform, way);
        if (distance > left) {
            for (size_t k = 0; k < 3; ++k)
                o.transform[9 + k] += way[k] / distance * left;
            return;
        }
        // There, with the facing it came by: the position is moved, not the centre.
        const std::array<float, 3> now = o.position();
        for (size_t k = 0; k < 3; ++k)
            o.transform[9 + k] += to[k] - now[k];
        left -= distance;
        if (o.order.kind == CraftOrder::Kind::kObject) {
            o.speed = 0;
            return;
        }
        if (++o.order.point >= paths[o.order.path].points.size()) {
            o.order = {};
            o.speed = 0;
            return;
        }
    }
}

} // namespace reluva::stlegacy
