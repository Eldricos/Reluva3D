// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/worlds.h"

namespace reluva::zero {

namespace {

constexpr size_t kTransformSize = 48;

void addProperty(const UcfbChunk &chunk, Properties &out) {
    if (chunk.size >= 4)
        out.emplace_back(chunk.u32(0), chunk.text(4));
}

bool readObject(const UcfbChunk &chunk, WorldObject &out) {
    UcfbReader reader(chunk);
    UcfbChunk c;
    bool placed = false;
    while (reader.next(c)) {
        if (c.tag == tag("PROP"))
            addProperty(c, out.properties);
        if (c.tag != tag("INFO"))
            continue;
        UcfbReader info(c);
        UcfbChunk part;
        while (info.next(part)) {
            if (part.tag == tag("TYPE"))
                out.type = part.text();
            else if (part.tag == tag("NAME"))
                out.name = part.text();
            else if (part.tag == tag("XFRM") && part.size >= kTransformSize) {
                out.place = readTransform(part, 0);
                placed = true;
            }
        }
        if (info.err())
            return false;
    }
    return !reader.err() && placed && !out.type.empty();
}

} // namespace

std::string ObjectClass::value(std::string_view property) const {
    const uint32_t hash = hashName(property);
    for (auto it = properties.rbegin(); it != properties.rend(); ++it)
        if (it->first == hash)
            return it->second;
    return {};
}

Error readClass(const UcfbChunk &chunk, ObjectClass &out) {
    out = {};
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("TYPE"))
            out.name = c.text();
        else if (c.tag == tag("BASE"))
            out.base = c.text();
        else if (c.tag == tag("PROP"))
            addProperty(c, out.properties);
    }
    return reader.err() || out.name.empty() ? Error::fail("a class that can't be read") : Error::success();
}

Error readWorld(const UcfbChunk &chunk, World &out) {
    out = {};
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (c.tag == tag("NAME"))
            out.name = c.text();
        else if (c.tag == tag("TNAM"))
            out.terrain = c.text();
        else if (c.tag == tag("SNAM"))
            out.sky = c.text();
        else if (c.tag == tag("regn"))
            ++out.regions;
        else if (c.tag == tag("BARR"))
            ++out.barriers;
        else if (c.tag == tag("Hint"))
            ++out.hints;
        else if (c.tag == tag("inst")) {
            WorldObject object;
            if (!readObject(c, object))
                return Error::fail(out.name + ": something in it has no place");
            out.objects.push_back(std::move(object));
        }
    }
    return reader.err() ? Error::fail(out.name + ": it's cut short") : Error::success();
}

} // namespace reluva::zero
