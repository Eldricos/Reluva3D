// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/models.h"

#include "common/bytes.h"
#include "common/maths.h"

#include <cmath>
#include <cstring>

namespace reluva::stacademy {

namespace {

constexpr float kPi = 3.14159265f;

float readFloat(const uint8_t *p) {
    const uint32_t bits = readBE32(p);
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

// Text up to its NUL; `at` moves on past it, to an even place from `start`.
std::string readText(const uint8_t *start, size_t size, size_t &at) {
    const size_t from = at;
    while (at < size && start[at])
        ++at;
    std::string text(reinterpret_cast<const char *>(start) + from, at - from);
    ++at;
    at += at % 2;
    return text;
}

bool readPolygons(const uint8_t *data, size_t size, Model &out) {
    for (size_t at = 0; at + 4 <= size;) {
        const size_t count = readBE16(data + at);
        at += 2;
        if (count * 2 + 2 > size - at)
            return false;
        ModelPolygon polygon;
        polygon.first = uint32_t(out.corners.size());
        polygon.count = uint32_t(count);
        for (size_t i = 0; i < count; ++i, at += 2) {
            const uint16_t corner = readBE16(data + at);
            if (corner >= out.points.size())
                return false;
            out.corners.push_back(corner);
        }
        // Surfaces count from 1; below 0 the polygon has others on it, their
        // number next, which no model of the game's does.
        const auto surface = int16_t(readBE16(data + at));
        at += 2;
        if (surface <= 0 || size_t(surface) > out.surfaces.size())
            return false;
        polygon.surface = uint16_t(surface - 1);
        out.polygons.push_back(polygon);
    }
    return true;
}

bool readSurface(const uint8_t *data, size_t size, Model &out) {
    size_t at = 0;
    const std::string name = readText(data, size, at);
    ModelSurface *surface = nullptr;
    for (ModelSurface &s : out.surfaces)
        if (s.name == name)
            surface = &s;
    if (!surface)
        return true;
    bool ofColor = false; // the texture parts after CTEX, up to the next texture
    while (at + 6 <= size) {
        const uint32_t tag = readBE32(data + at);
        const size_t length = readBE16(data + at + 4);
        at += 6;
        if (length > size - at)
            return false;
        const uint8_t *p = data + at;
        at += length + length % 2;
        ModelTexture &texture = surface->texture;
        const auto three = [&](std::array<float, 3> &to) {
            for (size_t i = 0; ofColor && length >= 12 && i < 3; ++i)
                to[i] = readFloat(p + i * 4);
        };
        const auto text = [&] {
            const std::string s(reinterpret_cast<const char *>(p), length);
            return s.substr(0, s.find('\0'));
        };
        switch (tag) {
        case tagBE('C', 'O', 'L', 'R'):
            if (length >= 3)
                surface->color = {p[0], p[1], p[2]};
            break;
        case tagBE('F', 'L', 'A', 'G'):
            if (length >= 2)
                surface->flags = readBE16(p);
            break;
        // Each of these a 256th first, then, from later versions, as a float.
        case tagBE('D', 'I', 'F', 'F'):
        case tagBE('L', 'U', 'M', 'I'):
        case tagBE('T', 'R', 'A', 'N'):
        case tagBE('V', 'D', 'I', 'F'):
        case tagBE('V', 'L', 'U', 'M'):
        case tagBE('V', 'T', 'R', 'N'): {
            const bool isFloat = tag >> 24 == 'V';
            if (length < (isFloat ? 4u : 2u))
                break;
            const float value = isFloat ? readFloat(p) : float(readBE16(p)) / 256.0f;
            if (tag == tagBE('D', 'I', 'F', 'F') || tag == tagBE('V', 'D', 'I', 'F'))
                surface->diffuse = value;
            else if (tag == tagBE('L', 'U', 'M', 'I') || tag == tagBE('V', 'L', 'U', 'M'))
                surface->luminosity = value;
            else
                surface->transparency = value;
            break;
        }
        case tagBE('C', 'T', 'E', 'X'): {
            ofColor = true;
            const std::string kind = text();
            texture.mapping = kind == "Planar Image Map"        ? ModelTexture::Mapping::kPlanar
                              : kind == "Cylindrical Image Map" ? ModelTexture::Mapping::kCylindrical
                              : kind == "Spherical Image Map"   ? ModelTexture::Mapping::kSpherical
                                                                : ModelTexture::Mapping::kOther;
            break;
        }
        case tagBE('D', 'T', 'E', 'X'):
        case tagBE('L', 'T', 'E', 'X'):
        case tagBE('S', 'T', 'E', 'X'):
            ofColor = false;
            break;
        case tagBE('T', 'I', 'M', 'G'):
            if (ofColor) {
                texture.picture = text();
                surface->hasTexture = texture.mapping != ModelTexture::Mapping::kOther && !texture.picture.empty() &&
                                      texture.picture != "(none)";
            }
            break;
        case tagBE('T', 'F', 'L', 'G'):
            if (ofColor && length >= 2)
                texture.flags = readBE16(p);
            break;
        case tagBE('T', 'S', 'I', 'Z'):
            three(texture.size);
            break;
        case tagBE('T', 'C', 'T', 'R'):
            three(texture.centre);
            break;
        default: // shine, smoothing and the like, for LightWave's own drawing
            break;
        }
    }
    return true;
}

} // namespace

Error readModel(const uint8_t *data, size_t size, Model &out) {
    out = {};
    if (size < 12 || readBE32(data) != tagBE('F', 'O', 'R', 'M') || readBE32(data + 8) != tagBE('L', 'W', 'O', 'B'))
        return Error::fail("not a LightWave model");
    const Error damaged = Error::fail("a model with a part that can't be read");
    for (size_t at = 12; at + 8 <= size;) {
        const uint32_t tag = readBE32(data + at);
        const size_t length = readBE32(data + at + 4);
        at += 8;
        if (length > size - at)
            return damaged;
        const uint8_t *p = data + at;
        at += length + length % 2;
        if (tag == tagBE('P', 'N', 'T', 'S')) {
            for (size_t i = 0; i + 12 <= length; i += 12)
                out.points.push_back({readFloat(p + i), readFloat(p + i + 4), readFloat(p + i + 8)});
        } else if (tag == tagBE('S', 'R', 'F', 'S')) {
            for (size_t i = 0; i < length;) {
                ModelSurface surface;
                surface.name = readText(p, length, i);
                out.surfaces.push_back(std::move(surface));
            }
        } else if (tag == tagBE('P', 'O', 'L', 'S')) {
            if (!readPolygons(p, length, out))
                return damaged;
        } else if (tag == tagBE('S', 'U', 'R', 'F')) {
            if (!readSurface(p, length, out))
                return damaged;
        }
    }
    return Error::success();
}

std::array<float, 2> textureCoordinates(const ModelTexture &texture, const std::array<float, 3> &point) {
    const auto across = [&](size_t i) {
        const float size = texture.size[i] != 0.0f ? texture.size[i] : 1.0f;
        return (point[i] - texture.centre[i]) / size;
    };
    const float x = point[0] - texture.centre[0];
    const float y = point[1] - texture.centre[1];
    const float z = point[2] - texture.centre[2];
    if (texture.mapping == ModelTexture::Mapping::kPlanar) {
        switch (texture.axis()) {
        case 0:
            return {across(2) + 0.5f, 0.5f - across(1)};
        case 1:
            return {across(0) + 0.5f, 0.5f - across(2)};
        default:
            return {across(0) + 0.5f, 0.5f - across(1)};
        }
    }
    // Round the axis, `along` it, starting at the back.
    float right = x;
    float back = -z;
    float along = y;
    size_t axis = 1;
    if (texture.axis() == 0) {
        right = z;
        back = -y;
        along = x;
        axis = 0;
    } else if (texture.axis() == 2) {
        back = -y;
        along = z;
        axis = 2;
    }
    const float u = 0.5f - maths::atan2(right, back) / (2.0f * kPi);
    if (texture.mapping == ModelTexture::Mapping::kCylindrical)
        return {u, 0.5f - across(axis)};
    return {u, 0.5f - maths::atan2(along, std::sqrt(right * right + back * back)) / kPi};
}

} // namespace reluva::stacademy
