// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/world.h"

#include "common/text.h"
#include "engines/stlegacy/formats/odf.h"

#include <algorithm>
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

} // namespace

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

void World::spawn(const GameFiles &files, const SolMap &map) {
    _objects.clear();
    _byId.clear();
    _teams.clear();
    _skipped = {};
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
        // The id table takes an id once (0x485e70 keeps what 0x4859c0
        // gives back); what it gives a second object of the same id isn't
        // traced, so here that one has none.
        if (_byId.count(g.id)) {
            ++_skipped.idsTaken;
            g.id = 0;
        } else {
            _byId[g.id] = _objects.size();
            // Setting its team puts a craft last in the team's list (0x4866c0, 0x4810ae).
            if (g.craft() && g.team >= 0 && g.team < kTeams)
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

} // namespace reluva::stlegacy
