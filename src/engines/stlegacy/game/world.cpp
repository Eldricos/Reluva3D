// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/world.h"

#include "common/maths.h"
#include "common/random.h"
#include "common/text.h"
#include "engines/stlegacy/formats/c_header.h"
#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/render/model_gpu.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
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
    /** The hardpoints, the children of the node `hardpoints` (0x6d9848), by their names in lower case. */
    std::map<std::string, Xform> hardpoints;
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
    for (size_t n = 0; n < model.nodes.size(); ++n) {
        const int parent = model.nodes[n].parent;
        if (parent >= 0 && size_t(parent) < model.nodes.size() &&
            text::toLower(model.nodes[size_t(parent)].name) == "hardpoints")
            box.hardpoints.emplace(text::toLower(model.nodes[n].name), placed[n]);
    }
    return box;
}

// A craft's weapons' hardpoints, by their nodes in its model, at its
// scale (0x55fb40 finds each, 0x570d30 places it). One the model hasn't
// is left out, as the program leaves it (0x6372e7); without a model
// they stand at the craft's centre, facing its way.
void placeHardpoints(const ModelBox &box, GameObject &g) {
    if (!box.found)
        return;
    for (WeaponDefinition &w : g.combatDefinition.weapons) {
        std::vector<WeaponDefinition::Hardpoint> found;
        for (WeaponDefinition::Hardpoint h : w.hardpoints) {
            const auto it = box.hardpoints.find(text::toLower(h.name));
            if (it == box.hardpoints.end())
                continue;
            const std::array<float, 12> &m = it->second.m;
            for (size_t k = 0; k < 3; ++k) {
                h.at[k] = m[9 + k] * g.modelScale;
                h.axis[k] = m[6 + k];
            }
            found.push_back(h);
        }
        w.hardpoints = std::move(found);
        w.placed = true;
    }
}

// The centre and scale of an object's model, by its definition; the model's box.
const ModelBox &placeModel(const GameFiles &files, const OdfObject &def, GameObject &g,
                           std::map<std::string, ModelBox> &boxes) {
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
        return box;
    // The node's sphere is the ellipsoid's biggest half-axis with the
    // shield's pad added (0x4c857b, 0x4c85cb).
    const std::string *pad = def.table.find("shieldPad");
    g.radius = box.reach * g.modelScale + (pad ? odfReal(*pad) : kShieldPad);
    for (size_t k = 0; k < 3; ++k)
        g.centre[k] = (box.lo[k] + box.hi[k]) * 0.5f * g.modelScale;
    return box;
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

IdTable::IdTable() {
    reset();
}

void IdTable::reset() {
    _value.resize(kSlots);
    _next.resize(kSlots);
    for (uint32_t i = 0; i < kSlots; ++i) {
        _value[i] = 0x8000 | i;
        _next[i] = i + 1 < kSlots ? int32_t(i + 1) : kNone;
    }
    _low = 0;
    _high = int32_t(kHigh);
    _used = 0;
}

uint32_t IdTable::slotOf(int32_t id) {
    // The low 15 bits: the program takes them signed (0x485a36), so one
    // past the table's entries reads before it; here it's none.
    return uint32_t(id) & 0x7fff;
}

int32_t IdTable::take() {
    // Taken up to where the high slots begin (0x4857f4).
    if (_low == kNone || uint32_t(_low) == kHigh)
        return 0;
    const auto slot = uint32_t(_low);
    _low = _next[slot];
    _value[slot] |= 0x80000000u;
    ++_used;
    return int32_t(_value[slot]);
}

int32_t IdTable::claim(int32_t id) {
    const uint32_t slot = slotOf(id);
    if (slot >= kSlots || (_value[slot] & 0x80000000u))
        return 0;
    // Out of the low list, wherever it is in it (0x485acc): the program
    // walks only that one, which goes on into the high slots', and leaves
    // the high list's head as it was. A slot it doesn't find would fault
    // there (0x485af2); here it's none.
    if (_low == int32_t(slot)) {
        _low = _next[slot];
    } else {
        int32_t at = _low;
        while (at != kNone && _next[size_t(at)] != int32_t(slot))
            at = _next[size_t(at)];
        if (at == kNone)
            return 0;
        _next[size_t(at)] = _next[slot];
    }
    ++_used;
    _value[slot] = (uint32_t(id) & 0x7fff8000u) | slot | 0x80000000u;
    return int32_t(_value[slot]);
}

void IdTable::give(int32_t id) {
    const uint32_t slot = slotOf(id);
    if (slot >= kSlots || _value[slot] != uint32_t(id))
        return;
    // One more to the slot's count, bits 15 to 30: past 0x7fff it starts
    // again at 1 (0x4854f9).
    uint32_t count = ((_value[slot] >> 15) & 0xffff) + 1;
    if (count & 0x8000)
        count = 1;
    _value[slot] = (count << 15) | slot;
    int32_t &head = slot < kHigh ? _low : _high;
    _next[slot] = head;
    head = int32_t(slot);
    if (slot < kHigh)
        --_used;
}

namespace {

// An object of a definition, as the maker (0x4c7d00) has it before its
// place, label, id and team: false, counting why, when the definition or
// its class isn't found.
bool makeObject(const GameFiles &files, const std::string &odf, GameObject &g, World::Skipped &skipped,
                std::map<std::string, ModelBox> &boxes) {
    OdfObject def;
    if (files.readOdf(odf, def) || def.files.empty()) {
        ++skipped.noDefinition;
        return false;
    }
    // The class is the factory whose name the quoted value gives
    // (0x62c710 reads it, 32 bytes at most); without one nothing is
    // built (0x486b91).
    const std::string *value = def.table.find("classLabel");
    const std::optional<std::string> label = value ? odfQuoted(*value) : std::nullopt;
    if (!label || label->empty()) {
        ++skipped.noClass;
        return false;
    }
    g.odf = odf;
    g.classLabel = *label;
    g.type = objectClassNamed(*label);
    const ModelBox &box = placeModel(files, def, g, boxes);
    if (g.type == ObjectClass::kCraft)
        g.flightDefinition = readFlightDefinition(files, def);
    if (g.craft()) {
        g.combatDefinition = readCombatDefinition(files, def);
        placeHardpoints(box, g);
    }
    if (g.craft())
        g.attackDefinition = readAttackDefinition(def);
    // A planet's sphere is half as big again as its definition's
    // radius: 1500 for 1000 and 600 for 400, as the program's nodes
    // have them (+4's +0x50) in STL12 (inferred).
    if (g.type == ObjectClass::kPlanet)
        if (const std::string *r = def.table.find("radius"))
            g.radius = odfReal(*r) * 1.5f;
    if (const std::string *m = def.table.find("warpSuppressionRadiusMultiplier"))
        g.warpSuppression = odfReal(*m);
    if (const std::string *c = def.table.find("cameraRadiusScale"))
        g.cameraRadiusScale = odfReal(*c);
    if (const std::string *c = def.table.find("pivotRadiusScale"))
        g.pivotRadiusScale = odfReal(*c);
    // The program reads it of any definition (0x4c462b); a planet's
    // making draws its turning from it (World::drawSpin).
    if (const std::string *r = def.table.find("rotationSpeed"))
        g.spin = odfReal(*r);
    g.flight.warp.radius = g.radius;
    // Its own label, read as a string (0x4c8a20), for one spawned.
    if (const std::string *own = def.table.find("label"))
        g.label = odfQuoted(*own).value_or(*own);
    return true;
}

} // namespace

RuleSettings readRuleSettings(const GameFiles &files) {
    RuleSettings rules;
    const auto text = [&](std::string_view name) -> std::optional<std::string> {
        const std::optional<std::string> path = files.findByName(name);
        std::vector<uint8_t> data;
        if (!path || files.read(*path, data))
            return std::nullopt;
        return std::string(data.begin(), data.end());
    };
    const std::optional<std::string> main = text("RTS_CFG.h");
    CDeclarations decl;
    if (!main || parseCDeclarations(*main, text, decl))
        return rules;
    const auto take = [&](std::string_view name, float &out) {
        if (const CVariable *v = decl.find(name); v && v->values.size() == 1)
            out = float(v->values[0].number());
    };
    take("ANCHOR_PURSUIT_POINT_ANGLE", rules.pursuitAngle);
    take("ANCHOR_PURSUIT_FORCE", rules.pursuitForce);
    take("MAP_EDGE_BUFFER", rules.mapEdgeBuffer);
    take("cfgPLANET_REVERSE_ROT_CHANCE", rules.reverseSpin);
    return rules;
}

void World::drawSpin(GameObject &g) {
    if (g.type != ObjectClass::kPlanet)
        return;
    // 0.7 to 1.3 times its definition's (0x62ebf0, 0x6bf968), then back
    // when a draw of 0 to 1 is under the rules' chance (0x62ec20).
    const float wobble = random::between(_random, -1.0f, 1.0f);
    g.spin = float(double(g.spin) * (1 + 0.3 * double(wobble)));
    if (random::unit(_random) < _rules.reverseSpin)
        g.spin = -g.spin;
}

void World::joinTeam(const GameObject &o) {
    if (o.craft() && o.team >= 0 && o.team < kTeams && (_planetsInTeams || o.type != ObjectClass::kPlanet))
        _teams[o.team].push_back(o.id);
}

void World::leaveTeam(const GameObject &o) {
    const auto it = _teams.find(o.team);
    if (it != _teams.end())
        it->second.erase(std::remove(it->second.begin(), it->second.end(), o.id), it->second.end());
}

void World::spawn(const GameFiles &files, const SolMap &map, bool planetsInTeams) {
    _objects.clear();
    _byId.clear();
    _teams.clear();
    _skipped = {};
    _ids.reset();
    _planetsInTeams = planetsInTeams;
    _labels = 0;
    _random.seed(std::mt19937::default_seed);
    // Each axis's least then its greatest (0x4829d0 reads them to +0 and +0xc, +4 and +0x10, +8 and +0x14).
    for (size_t i = 0; i < 3; ++i) {
        _low[i] = map.extent[2 * i];
        _high[i] = map.extent[2 * i + 1];
    }
    _engineSettings = readEngineSettings(files);
    _rules = readRuleSettings(files);
    _combatSettings = readCombatSettings(files);
    _attackSettings = readAttackSettings(files);
    _teamDamaged.clear();
    _clock = 0;
    _hitsTaken.clear();
    _combatRandom = ProgramRandom();
    std::map<std::string, ModelBox> boxes;
    for (size_t i = 0; i < map.objects.size(); ++i) {
        const SolObject &o = map.objects[i];
        GameObject g;
        if (!makeObject(files, o.odf, g, _skipped, boxes))
            continue;
        g.label = o.label;
        g.team = o.team;
        g.secondTeam = o.team;
        std::copy(std::begin(o.transform), std::end(o.transform), g.transform.begin());
        g.mapIndex = i;
        g.combat = makeCombat(g.combatDefinition, _combatSettings);
        g.reaches = weaponReaches(g.combatDefinition.weapons, g.attackDefinition.weaponsLevel, 1, _attackSettings);
        drawSpin(g);
        // Every object takes the table's next id as it's made (0x4861b8);
        // one of the map's gives it back for the map's own, which another
        // object's slot leaves it without (0x485e70, 0x4859c0). The map's
        // 0 is none, and it keeps the one it took (0x4c7dba).
        g.id = _ids.take();
        if (o.entityId) {
            _ids.give(g.id);
            g.id = _ids.claim(int32_t(o.entityId));
            if (!g.id)
                ++_skipped.idsTaken;
        }
        if (g.id) {
            _byId[g.id] = _objects.size();
            // Setting its team puts a craft last in the team's list (0x4866c0, 0x4810ae).
            joinTeam(g);
        }
        _objects.push_back(std::move(g));
    }
}

const GameObject *World::spawnObject(const GameFiles &files, const std::string &odf, int32_t team,
                                     const std::array<float, 3> &at) {
    GameObject g;
    std::map<std::string, ModelBox> boxes;
    Skipped skipped;
    if (!makeObject(files, odf, g, skipped, boxes))
        return nullptr;
    g.combat = makeCombat(g.combatDefinition, _combatSettings);
    g.reaches = weaponReaches(g.combatDefinition.weapons, g.attackDefinition.weaponsLevel, 1, _attackSettings);
    drawSpin(g);
    g.id = _ids.take();
    if (!g.id)
        return nullptr;
    // A definition without a label gives one of its name's first 8
    // letters and the count (0x4c7d71 to 0x4c7da9).
    if (g.label.empty()) {
        std::string name = text::toLower(odf);
        if (name.find('.') == std::string::npos)
            name += ".odf";
        g.label = name.substr(0, 8) + std::to_string(_labels++);
    }
    g.team = team;
    g.secondTeam = team;
    g.transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, at[0], at[1], at[2]};
    g.mapIndex = SIZE_MAX;
    _byId[g.id] = _objects.size();
    joinTeam(g);
    _objects.push_back(std::move(g));
    return &_objects.back();
}

void World::setTeam(GameObject &o, int32_t team) {
    leaveTeam(o);
    o.team = team;
    joinTeam(o);
    o.order = {};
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
        if (o.gone || o.dead)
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

void World::sweep() {
    // The object list's order, the newest first, as the ids given back
    // show it: the last given back heads the table's list (0x48c620).
    for (auto it = _objects.rbegin(); it != _objects.rend(); ++it) {
        GameObject &o = *it;
        if (!o.removed || o.gone)
            continue;
        o.gone = true;
        leaveTeam(o);
        _byId.erase(o.id);
        _ids.give(o.id);
    }
}

const GameObject *World::findLabel(std::string_view label) const {
    for (auto it = _objects.rbegin(); it != _objects.rend(); ++it)
        if (!it->gone && it->label == label)
            return &*it;
    return nullptr;
}

void World::step(float dt, const std::vector<SolPath> &paths) {
    sweep();
    _clock += dt;
    _hitsTaken.clear();
    std::vector<Hit> hits;
    // The AI's processes first, in the order they were made (0x404de0,
    // each 0x441970): each gives its craft's control where to go and
    // chooses its weapons (0x4a6c30), before any craft flies (traced: an
    // ambusher's and the Enterprise's attacks aim at each other's places
    // as the pass began).
    for (GameObject &o : _objects) {
        o.flies = false;
        if (o.gone || o.removed || o.dead || !o.craft())
            continue;
        // The engines' figures go by their system's health (+0x10 over
        // +8, 0x484710), as the hits and repairs have left it: traced, the
        // Enterprise's speed asked 105.6581 at STL12's 4,148 on 1.0, where
        // full health gives 105.6824.
        const ShipSystem &engines = o.combat.engines;
        if (engines.present && engines.max > 0)
            o.flight.engines.health = engines.current / engines.max;
        if (o.flightDefinition.found && !o.direct)
            o.flies = steer(o, paths);
        choose(o);
    }
    // Then each craft's own step, the newest first (0x48d4b0, each
    // 0x4ac1e0): its fight, its control's flight (0x4b7bb0), its check of
    // whether it may warp, and its weapons system (0x4939a0).
    for (auto it = _objects.rbegin(); it != _objects.rend(); ++it) {
        GameObject &o = *it;
        if (o.gone || o.removed || !o.craft())
            continue;
        stepFight(o, dt);
        if (o.dead)
            continue;
        if (o.flightDefinition.found) {
            if (o.direct)
                flyDirect(o.transform, o.flight, o.control, o.flightDefinition, _engineSettings, dt);
            else if (o.flies)
                fly(o.transform, o.flight, o.flightDefinition, _engineSettings, dt);
            checkWarp(o, dt);
            nearPlanets(o);
            // Its warp drive's own step (0x634210): asked to start it
            // engages, keeping the AI asking; else, not engaged, the AI's
            // asking is let go.
            Warp &w = o.flight.warp;
            if (w.starting) {
                w.starting = false;
                w.engaged = true;
                w.asked = true;
            } else if (!w.engaged) {
                w.asked = false;
            }
        }
        stepWeapons(o, dt);
    }
    // Their repair, after the world's sweep (0x4aa5c0, from 0x4ac724).
    for (auto it = _objects.rbegin(); it != _objects.rend(); ++it)
        if (!it->gone && !it->removed && !it->dead && it->craft())
            repairSystems(it->combat, it->combatDefinition, dt, _combatSettings);
    // Then every weapon's step, and the shots under way (0x637b50, from
    // the world's step's end), once every craft has flown.
    for (GameObject &o : _objects)
        if (!o.gone && !o.removed && !o.dead && o.craft())
            fire(o, dt, hits);
    // The shots' hits come after the crafts' part: a craft hit to its
    // end begins dying the next cycle (traced in STL12's ambush).
    if (weaponsHit)
        for (const Hit &h : hits)
            hit(h, hitRules, _combatRandom);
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

void World::nearPlanets(GameObject &o) const {
    const std::array<float, 3> at = {o.transform[9], o.transform[10], o.transform[11]};
    for (const GameObject &p : _objects) {
        if (p.dead || p.removed || p.type != ObjectClass::kPlanet)
            continue;
        // Node to node, the height in: 0x4a822b leaves it out unless a
        // mode, [[[0x7a413c]+0x50]+0x10]+0x110, is 2 (0x4a811d), which
        // STL12's is taken to be.
        const float dx = at[0] - p.transform[9];
        const float dy = at[1] - p.transform[10];
        const float dz = at[2] - p.transform[11];
        const auto far2 = float(double(dz) * dz + double(dx) * dx + double(dy) * dy);
        // The planet's sphere times the multiplier (its +0x6c, 0x4b8c20), and its own (0x4a84a4).
        const double reach =
            double(float(double(p.radius) * double(_engineSettings.planetWarpSuppression))) + double(o.radius);
        if (!(double(far2) > reach * reach)) {
            o.flight.warp.inhibitTimer = 0;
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

namespace {

// Within a least and a greatest, the least winning when they cross (0x482700).
float within(float v, double low, float high) {
    if (!(low < double(v)))
        return float(low);
    return v < high ? v : high;
}

} // namespace

std::array<float, 3> orbitApproach(const Orbit &orbit, const std::array<float, 3> &at) {
    const std::array<float, 3> &c = orbit.centre;
    const std::array<float, 3> n = unitOf({at[0] - c[0], at[1] - c[1], at[2] - c[2]});
    return {float(double(c[0]) + double(float(n[0] * orbit.radius))),
            float(double(c[1]) + double(float(n[1] * orbit.radius))),
            float(double(c[2]) + double(float(n[2] * orbit.radius)))};
}

std::array<float, 3> orbitHeading(const Orbit &orbit, const std::array<float, 3> &at, const std::array<float, 3> &low,
                                  const std::array<float, 3> &high, const RuleSettings &rules) {
    const std::array<float, 3> &c = orbit.centre;
    // The way from the middle to the craft, seen level, the rules' angle
    // on: pi added as a double, the angle as the float it's kept as
    // (0x6b0830, 0x736c0c), the sum not rounded before its cosine and sine.
    const auto dx = float(c[0] - at[0]);
    const auto dz = float(c[2] - at[2]);
    constexpr double kHalfTurn = 3.14159265358979312;
    const double on = rules.pursuitAngle;
    double a = maths::atan2(double(dz), double(dx));
    a = orbit.back ? a + kHalfTurn - on : a + on + kHalfTurn;
    // x as one sum; z's sine times the radius kept as a float first (0x4432af).
    std::array<float, 3> p = {float(double(c[0]) + maths::cos(a) * double(orbit.radius)), c[1],
                              float(double(c[2]) + double(float(maths::sin(a) * double(orbit.radius))))};
    const double edge = rules.mapEdgeBuffer;
    for (size_t i = 0; i < 3; ++i)
        p[i] = within(p[i], double(low[i]) + edge, float(double(high[i]) - edge));
    const std::array<float, 3> n = unitOf({p[0] - at[0], p[1] - at[1], p[2] - at[2]});
    const float force = rules.pursuitForce;
    std::array<float, 3> way = {n[0] * force, n[1] * force, n[2] * force};
    if (at[1] > high[1] && way[1] > 0)
        way[1] = 0;
    if (at[1] < low[1] && way[1] < 0)
        way[1] = 0;
    return way;
}

std::array<float, 3> warpKeyPoint(const std::array<float, 12> &t) {
    // 0x41cf90 turns (0, 0, 80000) by the node's axes and adds its position.
    return {float(double(t[6]) * 80000 + double(t[9])), float(double(t[7]) * 80000 + double(t[10])),
            float(double(t[8]) * 80000 + double(t[11]))};
}

void World::stepCraft(GameObject &o, float dt, const std::vector<SolPath> &paths) {
    if (steer(o, paths))
        fly(o.transform, o.flight, o.flightDefinition, _engineSettings, dt);
}

bool World::steer(GameObject &o, const std::vector<SolPath> &paths) {
    // The AI's steering and its flight go by the node's position, not +0xe8 (0x485cf0).
    if (o.order.kind == CraftOrder::Kind::kNone) {
        idle(o.flight);
        return true;
    }
    const std::array<float, 3> at = {o.transform[9], o.transform[10], o.transform[11]};
    const float ahead = lookAhead(o.flight, o.radius);
    std::array<float, 3> point;
    std::array<float, 3> goal;
    FlightState &f = o.flight;
    const bool atWarp = f.engines.throttle > 1;
    f.desiredSpeed = engineTopSpeed(o.flightDefinition, _engineSettings, f.engines, 10000);
    if (o.order.kind == CraftOrder::Kind::kPath || o.order.kind == CraftOrder::Kind::kPoint) {
        // A point order is a path of the one point (0x48d570 makes it from the order's +0x18).
        const std::vector<std::array<float, 3>> one = {o.order.to};
        const bool alongPath = o.order.kind == CraftOrder::Kind::kPath;
        if (alongPath && (o.order.path >= paths.size() || paths[o.order.path].points.empty())) {
            o.order = {};
            return false;
        }
        const std::vector<std::array<float, 3>> &points = alongPath ? paths[o.order.path].points : one;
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
            f.warp.asked = o.order.type == CraftOrder::kWarpOrder;
        else
            f.warp.asked = false;
        // Its first pass follows the way the AI had before, if any, to
        // its goal: the new one is made after, from where it was
        // (0x448d81, 0x441400).
        const bool first = !o.order.begun;
        o.order.begun = true;
        if (first && o.way.held) {
            point = pointAhead(o.way.leg, at, ahead);
            goal = o.way.goal;
            o.order.leg = {at, points.front()};
            o.order.planned = true;
            o.way.held = false;
            steerFor(f, at, point, goal);
            if (f.warp.asked)
                askWarp(f, o.transform, point, o.flightDefinition, _engineSettings);
            return true;
        }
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
        goal = clearOf(o, at, points.back());
        // Arrived within the lesser of the control's radius and a fifth of
        // its sphere, which are one (0x43f4e0, 0x6afcd4), the order
        // gives way to the order to wait (0x440032, 0x48d7d0's 4) and the
        // control is given nothing this pass.
        const double gx = double(at[0]) - goal[0];
        const double gy = double(at[1]) - goal[1];
        const double gz = double(at[2]) - goal[2];
        const auto reach = float(0.2f * double(o.radius));
        if (gx * gx + gy * gy + gz * gz < double(reach) * reach) {
            o.order = {};
            o.way.held = false;
            idle(f);
            return true;
        }
        if (!o.order.planned) {
            o.order.leg = {at, points[o.order.point]};
            o.order.planned = true;
        }
        o.way = {true, o.order.leg, goal};
        point = pointAhead(o.order.leg, at, ahead);
    } else {
        const GameObject *target = find(o.order.target);
        if (!target || target->dead || target == &o) {
            // An orbit or an attack of what's gone gives way to the order
            // to wait (0x44126d, 0x445aa0; 0x48d7d0's 4).
            if (o.order.type == CraftOrder::kOrbitOrder || o.order.type == CraftOrder::kAttackOrder) {
                o.order = {};
                o.way.held = false;
                idle(f);
                return true;
            }
            return false;
        }
        if (o.order.type == CraftOrder::kAttackOrder) {
            attack(o, *target);
            return true;
        }
        point = goal = target->position();
        if (o.order.type == CraftOrder::kOrbitOrder) {
            // The AI's mode 0x34 (0x440e20): about the planet's node, the
            // two spheres and 700 apart (0x732c20).
            Orbit orbit;
            orbit.centre = {target->transform[9], target->transform[10], target->transform[11]};
            orbit.radius = float(double(o.radius) + double(target->radius) + 700);
            orbit.back = target->spin < 0;
            const double dx = float(at[0] - orbit.centre[0]);
            const double dy = float(at[1] - orbit.centre[1]);
            const double dz = float(at[2] - orbit.centre[2]);
            const auto far = float(std::sqrt(dx * dx + dy * dy + dz * dz)); // 0x405550
            f.warp.asked = false;
            if (double(orbit.radius) + 100 < double(far)) {
                // Further off, it makes for the orbit as for a path's end
                // (0x43ff70), along the way planned once from where it
                // was to there, but never arriving (0x440f69 passes 0).
                if (!o.order.planned) {
                    o.order.leg = {at, clearOf(o, at, orbitApproach(orbit, at))};
                    o.order.planned = true;
                }
                o.way = {true, o.order.leg, o.order.leg.to};
                point = pointAhead(o.order.leg, at, ahead);
                goal = o.order.leg.to;
            } else {
                // When the program plans its way anew isn't traced: here once it
                // has been on the orbit.
                o.order.planned = false;
                // On it, no faster than 50 (0x4411fb, 0x732d18), round
                // the planet the way it turns: the speed it keeps is its
                // engines' top, which the control holds to what the AI
                // asks (0x4bf450, 0x4c0670).
                f.desiredSpeed = std::min(f.desiredSpeed, 50.0f);
                steerOnOrbit(o, orbit);
                return true;
            }
        }
    }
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
    return true;
}

void World::steerOnOrbit(GameObject &o, const Orbit &orbit) const {
    FlightState &f = o.flight;
    f.steer = orbitHeading(orbit, o.position(), _low, _high, _rules);
    f.steering = true;
    f.mode = 0;
    const double share = std::min(1.0, std::sqrt(double(f.steer[0]) * f.steer[0] + double(f.steer[1]) * f.steer[1] +
                                                 double(f.steer[2]) * f.steer[2]));
    f.keepSpeed = float(share * double(engineTopSpeed(o.flightDefinition, _engineSettings, f.engines, 10000)));
}

void World::giveDraws(std::vector<GivenDraw> draws) {
    _givenDraws = std::move(draws);
    _nextDraw = 0;
}

ProgramRandom &World::aiRandom(AiDraw what) {
    while (_nextDraw < _givenDraws.size() && _givenDraws[_nextDraw].pass < pass)
        ++_nextDraw;
    // The next of its kind this pass, those of other kinds before it passed over.
    for (size_t i = _nextDraw; i < _givenDraws.size() && _givenDraws[i].pass == pass; ++i)
        if (_givenDraws[i].what == what) {
            _combatRandom = ProgramRandom(_givenDraws[i].state);
            _nextDraw = i + 1;
            break;
        }
    return _combatRandom;
}

void World::attack(GameObject &o, const GameObject &target) {
    FlightState &f = o.flight;
    CraftOrder &order = o.order;
    const bool player = o.id == playerCraft;
    const AiRandom random = [this](AiDraw what) -> ProgramRandom & { return aiRandom(what); };
    // Its manoeuvre is chosen as the attack begins (0x4429c0, from the AI's mode 0xa's start).
    if (!order.begun) {
        order.begun = true;
        order.manoeuvre = chooseManoeuvre(player, true, o.attackDefinition, _attackSettings, random);
        order.flyBy = {};
    }
    // A craft of the AI's fires at what it attacks, choosing its weapons
    // as World::choose has it, before its manoeuvre's flight draws
    // (0x443850 before 0x445890: traced, the flyby ambusher's weapons
    // draw before its side's at STL12's 3,781 on 1.0); the player's fires
    // by its keys. When 0x445240 lets it (its result's byte) isn't
    // followed: here every pass.
    if (!player) {
        o.combat.target = target.id;
        o.combat.attacking = true;
        o.combat.firingPhotons = true;
        choose(o);
    }
    f.warp.asked = false;
    // The control's speed no more than its engines' top (0x445a1f, 0x43aef0).
    f.desiredSpeed = engineTopSpeed(o.flightDefinition, _engineSettings, f.engines, 10000);
    const std::array<float, 3> at = {o.transform[9], o.transform[10], o.transform[11]};
    if (order.manoeuvre == Manoeuvre::kCloverleaf) {
        // 0x445150 and 0x444790, steering as an orbit does (0x4431d0).
        const float sensors = sensorReach(o.attackDefinition.sensorsLevel, o.combat.sensors.disabled, _attackSettings);
        const Cloverleaf size = cloverleafSize(target.radius, o.reaches.most, sensors, _attackSettings);
        const Orbit orbit =
            cloverleafOrbit(size, target.position(), o.position(), f.velocity, _low, _high, _attackSettings, random);
        steerOnOrbit(o, orbit);
        return;
    }
    // A flyby (0x4445e0), and in the chase's and the circle's place,
    // which aren't followed: to its goal as to a point (0x43ff70),
    // steering straight for it, not for a point ahead on a way (0x4401be
    // with the pathfinder's flag [0x763aa0] clear: traced, the control's
    // +0xe0 the goal less the node). Its arrival, which would end the
    // order, can't come before the flyby's goal is let go at 20.
    const float radius =
        flyByRadius(target.radius, o.radius, target.craft(), player, o.reaches.flyBy(), _attackSettings);
    const std::array<float, 3> node = {target.transform[9], target.transform[10], target.transform[11]};
    std::array<float, 3> goal = flyByGoal(order.flyBy, at, flyByAim(target.position()), radius, o.reaches,
                                          target.radius, target.craft(), node, _attackSettings, random);
    goal = withinExtent(goal, _low, _high, _rules.mapEdgeBuffer);
    const std::array<float, 3> to = clearOf(o, at, goal);
    if (!order.planned || goal != order.to) {
        order.to = goal;
        order.leg = {at, to};
        order.planned = true;
    }
    o.way = {true, order.leg, goal};
    steerFor(f, at, to, to);
}

void World::idle(FlightState &f) {
    // What the control is left with each pass when the AI gives it
    // nothing (0x4be720, 0x4be700): steering for nothing, following no
    // point, keeping no speed (0x4c065c) and asked for any (1e9).
    f.steering = false;
    f.mode = 0;
    f.keepSpeed = 0;
    f.desiredSpeed = 1e9f;
}

HitResult World::hit(const Hit &h, const HitRules &rules, ProgramRandom &random) {
    GameObject *o = find(h.target);
    HitTaken taken;
    taken.hit = h;
    taken.state = random.state();
    if (!o || !o->craft() || o->dead || o->removed) {
        _hitsTaken.push_back(taken);
        return taken.result;
    }
    const GameObject *by = find(h.attacker);
    const int32_t byTeam = by ? by->team : -1;
    // Its attacker known as the hit comes (0x488a30, from the shots' hits
    // before the craft's is asked, 0x5d9537, so even on a team that takes
    // no damage): an enemy's marks the time, which the shields' recharge
    // looks at. Enemies are the teams that aren't the same, neither 0: the
    // relations table's (0x488870) stand-in.
    if (by && by->team != o->team && by->team != 0 && o->team != 0)
        o->combat.lastAttacked = _clock;
    if (!teamDamaged(o->team)) {
        _hitsTaken.push_back(taken);
        return taken.result;
    }
    // Not spared for being flown by the keys: whether the program's +0x43c,
    // which spares one, is what they set isn't traced (combat.md).
    taken.result = takeHit(o->combat, o->combatDefinition, h, o->team, byTeam, false, _combatSettings, rules, random);
    if (taken.result.killed)
        kill(*o);
    _hitsTaken.push_back(taken);
    return taken.result;
}

void World::setTeamDamaged(int32_t team, bool on) {
    if (team >= 0) {
        _teamDamaged[team] = on;
        return;
    }
    for (int32_t t = 0; t < 9; ++t)
        _teamDamaged[t] = on;
}

bool World::teamDamaged(int32_t team) const {
    const auto it = _teamDamaged.find(team);
    return it == _teamDamaged.end() || it->second;
}

void World::kill(GameObject &o) {
    if (o.dead)
        return;
    o.dead = true;
    for (ShipSystem *sys : {&o.combat.shields.system, &o.combat.engines, &o.combat.sensors, &o.combat.weapons})
        if (sys->present)
            sys->damage(sys->max, _combatSettings); // vfunc +8 (0x4905e0)
    o.combat.firingPhasers = false;
    o.combat.firingPhotons = false;
}

void World::stepFight(GameObject &o, float dt) {
    CraftCombat &c = o.combat;
    if (o.dead) {
        // Craft's step (0x4ac34a): begun the cycle after its death, then
        // its explosion's time runs down by each cycle's (0x4a9480), and
        // the cycle it has none left it is removed (0x4a97b0, 0x4a6420).
        if (!c.dying) {
            c.dying = true;
            c.dyingTimer = 3; // 0x739590
        } else if (c.dyingTimer > 0) {
            c.dyingTimer -= dt;
        } else {
            remove(o.id);
        }
        return;
    }
    rechargeShields(c, dt, _clock, _combatSettings);
}

namespace {

float squaredApart(const std::array<float, 3> &a, const std::array<float, 3> &b) {
    const float dx = b[0] - a[0];
    const float dy = b[1] - a[1];
    const float dz = b[2] - a[2];
    return dx * dx + dy * dy + dz * dz;
}

} // namespace

float World::levelWeight(const GameObject &o) const {
    // The weapons system's level weighs every shot as it is made
    // (0x5d78f0, of its craft's +0x1d0): out of 2000, by
    // cfg_weaponDamageWeight, and one less the weight.
    const double weight = _combatSettings.weaponDamageWeight;
    return float(double(o.attackDefinition.weaponsLevel) / 2000 * weight + (1 - weight));
}

bool World::inArc(const GameObject &o, const WeaponDefinition &w, const std::array<float, 3> &to) const {
    // From any of its hardpoints within its half arc of the hardpoint's z
    // axis (0x635120); an arc of none or less is any way (0x6353e4).
    const std::array<float, 12> &t0 = o.transform;
    if (!w.placed) {
        const std::array<float, 3> at = o.position();
        const float d = std::sqrt(squaredApart(at, to));
        const float along = (t0[6] * (to[0] - at[0]) + t0[7] * (to[1] - at[1]) + t0[8] * (to[2] - at[2])) / d;
        return along >= float(maths::cos(double(w.fireArc) * (0.5 * 3.14159265358979 / 180)));
    }
    for (const WeaponDefinition::Hardpoint &h : w.hardpoints) {
        if (!(h.halfArc > 0))
            return true;
        std::array<float, 3> from{};
        std::array<float, 3> axis{};
        for (size_t k = 0; k < 3; ++k) {
            from[k] = t0[9 + k] + h.at[0] * t0[k] + h.at[1] * t0[3 + k] + h.at[2] * t0[6 + k];
            axis[k] = h.axis[0] * t0[k] + h.axis[1] * t0[3 + k] + h.axis[2] * t0[6 + k];
        }
        if (hardpointAngle(axis, {to[0] - from[0], to[1] - from[1], to[2] - from[2]}) < double(h.halfArc))
            return true;
    }
    return false;
}

bool World::reaches(const GameObject &o, const WeaponDefinition &w) const {
    // Within the AI's reckoning of its reach and the two radii (vfunc
    // +0x30, 0x6368f0 into 0x635270), and within its arc.
    const GameObject *t = liveCraft(o.combat.target);
    if (!t || t == &o || w.special)
        return false;
    const float d2 = squaredApart(o.position(), t->position());
    return std::sqrt(d2) != 0 &&
           withinReach(weaponReach(w, o.attackDefinition.weaponsLevel, 1, _attackSettings), o.radius, t->radius, d2) &&
           inArc(o, w, t->position());
}

void World::firePulses(GameObject &o) {
    // Its pulse cannons fired at the target (0x4937a0), any that reaches
    // keeping them firing.
    CraftCombat &c = o.combat;
    const std::vector<WeaponDefinition> &weapons = o.combatDefinition.weapons;
    c.pulsesFiring = false;
    if (!pulsesMayFire(c.weaponsEnergy, o.combatDefinition))
        return;
    for (size_t i = weapons.size(); i-- > 0;)
        if (weapons[i].kind == WeaponKind::kPulse && reaches(o, weapons[i])) {
            c.fired[i] = 1;
            c.pulsesFiring = true;
        }
}

void World::firePhasers(GameObject &o, bool ai) {
    // Its beams, last to first, each that reaches, no more than its
    // definition holds at once, while its energy lets them; then its
    // pulses (0x493e60).
    CraftCombat &c = o.combat;
    const CombatDefinition &def = o.combatDefinition;
    c.beamsFiring = false;
    c.pulsesFiring = false;
    if (beamsMayFire(c.weaponsEnergy, ai, _combatSettings)) {
        int32_t n = 0;
        for (size_t i = def.weapons.size(); i-- > 0 && n < def.phaserBeams;)
            if (def.weapons[i].kind == WeaponKind::kPhaser && reaches(o, def.weapons[i])) {
                c.fired[i] = 1;
                c.beamsFiring = true;
                ++n;
            }
    }
    firePulses(o);
}

void World::choose(GameObject &o) {
    // The AI's choice, in its attack's step (0x443850 into 0x4a6a40): its
    // phasers fired each time its time is out, its time drawn anew. Its
    // torpedoes, which that choice would weigh by their stock, their
    // chance and the target's shields (0x4a6ad4 on), aren't chosen: they
    // fire whenever they can.
    CraftCombat &c = o.combat;
    if (o.id == playerCraft)
        return;
    const GameObject *t = liveCraft(c.target);
    if (c.attacking && t && t != &o && c.weaponTimer <= 0) {
        c.weaponTimer = nextWeaponTimer(aiRandom(AiDraw::kWeapons), _attackSettings);
        firePhasers(o, true);
    }
    c.attacking = false;
}

void World::stepWeapons(GameObject &o, float dt) {
    CraftCombat &c = o.combat;
    // The choice's time runs down in the craft's step (0x4ac494), to nothing at least.
    if (o.id != playerCraft) {
        c.weaponTimer = float(double(c.weaponTimer) - double(dt));
        if (!(c.weaponTimer > 0))
            c.weaponTimer = 0;
    }
    // The weapons system's own step (0x4939a0): its energy, and its
    // pulses fired again while they were (0x493ce9).
    if (stepWeaponsEnergy(c, o.combatDefinition, dt, _combatSettings) && c.pulsesFiring)
        firePulses(o);
}

void World::fire(GameObject &o, float dt, std::vector<Hit> &hits) {
    CraftCombat &c = o.combat;
    const CombatDefinition &def = o.combatDefinition;
    const std::vector<WeaponDefinition> &weapons = def.weapons;
    const std::array<float, 3> at = o.position();
    const float byLevel = levelWeight(o);
    // The pulses and torpedoes under way, flying straight until they meet
    // their target's sphere or their life runs out.
    for (auto it = c.shots.begin(); it != c.shots.end();) {
        Shot &shot = *it;
        if (shot.kind == WeaponKind::kPhaser) {
            ++it;
            continue;
        }
        const WeaponDefinition &w = weapons[shot.weapon];
        const GameObject *t = liveCraft(shot.target);
        shot.age += dt;
        bool done = !t || shot.age > w.lifeSpan;
        if (!done) {
            // Its way in the pass, not only where it ends: a pulse of 2100
            // a second goes 210 in a pass of STL12's ambush, 0.1 seconds,
            // more than a craft's sphere. How the program meets its target
            // (0x5d76f0) isn't read.
            const std::array<float, 3> from = shot.at;
            for (size_t i = 0; i < 3; ++i)
                shot.at[i] += shot.velocity[i] * dt;
            if (passesWithin(from, shot.at, t->position(), t->radius)) {
                // Its whole weaponDamage: so all 997 of STL12's
                // ambushers' pulses on 1.0 hit, whatever the distance,
                // where 0x5e2c70 would weigh it (traced).
                hits.push_back({t->id, w.weaponDamage * byLevel, 0, 0, o.id, shot.kind == WeaponKind::kPhoton ? 2 : 1});
                done = true;
            }
        }
        it = done ? c.shots.erase(it) : it + 1;
    }
    // The craft's power to its weapons, a third as STL12's crafts keep
    // it (traced), as c.energy is.
    const double seconds = weaponSeconds(dt, c.energy, _combatSettings);
    for (size_t i = 0; i < weapons.size(); ++i)
        c.cooldown[i] = weapons[i].kind == WeaponKind::kPulse ? pulseWait(c.cooldown[i], seconds)
                                                              : std::max(0.0f, c.cooldown[i] - dt);
    const bool player = o.id == playerCraft;
    const GameObject *t = liveCraft(c.target);
    const bool aimed = t && t != &o;
    const float d2 = aimed ? squaredApart(at, t->position()) : 0;
    const float d = std::sqrt(d2);
    // Each weapon's step (0x637b50): one fired shoots if it is ready, a
    // cannon's shot always at its target (0x6311e0).
    for (size_t i = 0; i < weapons.size(); ++i) {
        const WeaponDefinition &w = weapons[i];
        const bool photon = w.kind == WeaponKind::kPhoton;
        const bool fired = c.fired[i] != 0;
        c.fired[i] = 0;
        if (w.special || !aimed || d == 0 || !(photon ? c.firingPhotons && d2 <= w.range * w.range : fired))
            continue;
        if (c.cooldown[i] > 0)
            continue;
        Shot shot;
        shot.kind = w.kind;
        shot.target = t->id;
        shot.weapon = i;
        shot.at = at;
        if (w.kind == WeaponKind::kPhaser) {
            // A beam, held while the weapons system's beams are (0x5d33a5);
            // one a bank. Whether a bank holding one may be fired again isn't traced.
            if (std::any_of(c.shots.begin(), c.shots.end(),
                            [&](const Shot &s) { return s.kind == WeaponKind::kPhaser && s.weapon == i; }))
                continue;
            c.shots.push_back(shot);
            continue;
        }
        if (w.kind == WeaponKind::kPulse) {
            // Its wait drawn again, and its energy spent (0x636600, 0x636670).
            c.cooldown[i] += pulseDelay(w, aiRandom(AiDraw::kShot));
            c.weaponsEnergy -= def.energyPerPulse;
        } else {
            // A torpedo's, Reluva's own: within its range and arc, at its hit chance.
            if (!inArc(o, w, t->position()))
                continue;
            c.cooldown[i] = w.shotDelay;
            if (random::unit(_random) >= w.hitChance)
                continue;
        }
        const std::array<float, 3> to = t->position();
        for (size_t k = 0; k < 3; ++k)
            shot.velocity[k] = (to[k] - at[k]) / d * w.shotSpeed;
        c.shots.push_back(shot);
    }
    // The beams held (0x5e0670): once the weapons system's beams stop,
    // let go without a hit; else a hit each pass, grown by its seconds
    // held, and by how far its target is over its reach, not its range
    // (0x5e0b50), wherever the target is.
    for (auto it = c.shots.begin(); it != c.shots.end();) {
        Shot &shot = *it;
        if (shot.kind != WeaponKind::kPhaser) {
            ++it;
            continue;
        }
        const GameObject *target = liveCraft(shot.target);
        if (!c.beamsFiring || !target) {
            it = c.shots.erase(it);
            continue;
        }
        const WeaponDefinition &w = weapons[shot.weapon];
        shot.age += dt;
        const float reach = weaponReach(w, o.attackDefinition.weaponsLevel, 1, _attackSettings);
        const float damage =
            beamDamage(w, shot.age, squaredApart(at, target->position()), reach, _combatSettings) * byLevel;
        hits.push_back({target->id, damage * kBeamOnCraft, 0, 0, o.id, 1});
        ++it;
    }
    // The player's fire key, taken after the weapons' steps (0x4a6c30):
    // its beams shoot at their next.
    if (player && c.firingPhasers) {
        c.firingPhasers = false;
        firePhasers(o, false);
    }
}

} // namespace reluva::stlegacy
