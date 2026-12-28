// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/world.h"

#include "common/text.h"
#include "engines/stlegacy/formats/odf.h"

#include <algorithm>
#include <iterator>
#include <optional>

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

void World::spawn(const GameFiles &files, const SolMap &map) {
    _objects.clear();
    _byId.clear();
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
    return it == _byId.end() ? nullptr : &_objects[it->second];
}

const GameObject *World::findLabel(std::string_view label) const {
    for (const GameObject &o : _objects)
        if (o.label == label)
            return &o;
    return nullptr;
}

} // namespace reluva::stlegacy
