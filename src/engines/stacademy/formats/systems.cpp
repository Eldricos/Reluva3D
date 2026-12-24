// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/systems.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <cstring>

namespace reluva::stacademy {

namespace {

// A length, then the text with its NUL, filled to 4 bytes.
std::string readText(MemoryReadStream &in) {
    const uint32_t length = in.readUint32BE();
    if (int64_t(length) > in.size() - in.pos()) {
        in.seek(0, SEEK_END);
        in.readByte(); // sets err()
        return {};
    }
    std::string text = in.readFixedString(length);
    if (length % 4)
        in.skip(4 - length % 4);
    return text;
}

float readFloat(MemoryReadStream &in) {
    const uint32_t bits = in.readUint32BE();
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

} // namespace

Error readSystem(const uint8_t *data, size_t size, StarSystem &out) {
    out = {};
    if (size < 12 || readBE32(data) != tagBE('F', 'O', 'R', 'M') || readBE32(data + 8) != tagBE('S', 'F', 'A', 'S'))
        return Error::fail("not a star system");
    int planet = -1;
    for (size_t at = 12; at + 8 <= size;) {
        const uint32_t tag = readBE32(data + at);
        const size_t length = readBE32(data + at + 4);
        at += 8;
        if (length > size - at)
            return Error::fail("a star system cut short");
        MemoryReadStream in(std::vector<uint8_t>(data + at, data + at + length));
        at += length + length % 2;
        SystemBody body;
        switch (tag) {
        case tagBE('N', 'A', 'M', 'E'):
            out.name = readText(in);
            break;
        case tagBE('Q', 'S', 'S', ' '):
            for (uint32_t &value : out.place)
                value = in.readUint32BE();
            break;
        case tagBE('S', 'U', 'N', ' '):
            body.kind = SystemBody::Kind::kSun;
            break;
        case tagBE('P', 'L', 'A', 'N'):
            body.kind = SystemBody::Kind::kPlanet;
            planet = int(out.bodies.size());
            break;
        case tagBE('M', 'O', 'O', 'N'):
            body.kind = SystemBody::Kind::kMoon;
            body.parent = planet; // the last one before it
            break;
        case tagBE('B', 'E', 'L', 'T'):
            body.kind = SystemBody::Kind::kBelt;
            break;
        default:
            continue;
        }
        if (tag != tagBE('N', 'A', 'M', 'E') && tag != tagBE('Q', 'S', 'S', ' ')) {
            const bool sun = body.kind == SystemBody::Kind::kSun;
            if (!sun)
                body.values[0] = in.readUint32BE();
            for (float &value : body.position)
                value = readFloat(in);
            body.values[1] = in.readUint32BE();
            body.object = readText(in);
            body.name = readText(in);
            if (!sun)
                for (float &value : body.movement)
                    value = readFloat(in);
            out.bodies.push_back(std::move(body));
        }
        if (in.err())
            return Error::fail("a star system cut short");
    }
    return Error::success();
}

const char *bodyKindName(SystemBody::Kind kind) {
    switch (kind) {
    case SystemBody::Kind::kSun:
        return "sun";
    case SystemBody::Kind::kPlanet:
        return "planet";
    case SystemBody::Kind::kMoon:
        return "moon";
    case SystemBody::Kind::kBelt:
        return "belt";
    }
    return "?";
}

} // namespace reluva::stacademy
