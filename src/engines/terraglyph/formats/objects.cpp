// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/formats/objects.h"

#include "common/text.h"

namespace reluva::terraglyph {

namespace {

// The IDs the program tells apart (0x408fd4 to 0x40918d).
struct KindName {
    ObjectKind kind;
    const char *id;
};
constexpr KindName kKinds[] = {
    {ObjectKind::kSimple, "simpleobject"},       {ObjectKind::kClickable, "clickableobject"},
    {ObjectKind::kExit, "exitobject"},           {ObjectKind::kRequires, "requiresobject"},
    {ObjectKind::kInventory, "inventoryobject"},
};

} // namespace

ObjectKind objectKind(const std::string &id) {
    for (const KindName &k : kKinds)
        if (text::equalsIgnoreCase(id, k.id))
            return k.kind;
    return ObjectKind::kUnknown;
}

const char *objectKindName(ObjectKind kind) {
    for (const KindName &k : kKinds)
        if (k.kind == kind)
            return k.id;
    return "unknown";
}

void ObjectIni::load(const std::string &text) {
    _sections.clear();
    _byName.clear();
    Section *current = nullptr;
    for (const std::string &raw : text::split(text, '\n')) {
        const std::string line = text::trim(raw);
        if (line.empty() || line[0] == ';')
            continue;
        if (line[0] == '[') {
            const size_t close = line.find(']');
            const std::string name =
                text::trim(line.substr(1, close == std::string::npos ? std::string::npos : close - 1));
            // A section given twice adds to the first, as Windows reads it.
            const auto [it, added] = _byName.emplace(text::toUpper(name), _sections.size());
            if (added)
                _sections.push_back({name, {}});
            current = &_sections[it->second];
            continue;
        }
        const size_t eq = line.find('=');
        if (!current || eq == std::string::npos)
            continue;
        current->keys.emplace_back(text::trim(line.substr(0, eq)), text::trim(line.substr(eq + 1)));
    }
}

const ObjectIni::Section *ObjectIni::find(const std::string &section) const {
    const auto it = _byName.find(text::toUpper(section));
    return it == _byName.end() ? nullptr : &_sections[it->second];
}

std::string ObjectIni::get(const std::string &section, const std::string &key, const std::string &fallback) const {
    if (const Section *s = find(section))
        for (const auto &[k, v] : s->keys)
            if (text::equalsIgnoreCase(k, key))
                return v;
    return fallback;
}

} // namespace reluva::terraglyph
