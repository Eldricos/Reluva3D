// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/bwm.h"

#include "common/bytes.h"

#include <cstring>
#include <string>

namespace reluva::odyssey {

namespace {

constexpr size_t kHeaderBytes = 136;
constexpr size_t kBoxBytes = 44;

float f32(const uint8_t *p) {
    const uint32_t bits = readLE32(p);
    float f = 0;
    std::memcpy(&f, &bits, 4);
    return f;
}

std::array<float, 3> vec3(const uint8_t *p) {
    return {f32(p), f32(p + 4), f32(p + 8)};
}

} // namespace

Error Walkmesh::load(const std::vector<uint8_t> &bytes) {
    *this = {};
    if (bytes.size() < kHeaderBytes || std::memcmp(bytes.data(), "BWM V1.0", 8) != 0)
        return Error::fail("not a walkmesh: no BWM V1.0 header");
    const uint8_t *p = bytes.data();
    // A part of `count` entries of `size` bytes at the offset in the
    // header's field `at`, inside the file.
    std::string why;
    const auto part = [&](size_t count, size_t size, size_t at, const char *what) -> const uint8_t * {
        const size_t offset = readLE32(p + at);
        if (count == 0)
            return nullptr;
        if (count > bytes.size() / size || offset > bytes.size() || count * size > bytes.size() - offset) {
            if (why.empty())
                why = std::string("its ") + what + " run past the file's end";
            return nullptr;
        }
        return p + offset;
    };
    room = readLE32(p + 8) == 1;
    for (size_t i = 0; i < 5; ++i)
        points[i] = vec3(p + 12 + 12 * i);
    const size_t nVertices = readLE32(p + 72);
    const size_t nFaces = readLE32(p + 80);
    const size_t nBoxes = readLE32(p + 100);
    const size_t nAdjacent = readLE32(p + 112);
    const size_t nEdges = readLE32(p + 120);
    const size_t nPerimeters = readLE32(p + 128);
    const uint8_t *v = part(nVertices, 12, 76, "vertices");
    const uint8_t *f = part(nFaces, 12, 84, "faces");
    const uint8_t *m = part(nFaces, 4, 88, "materials");
    const uint8_t *n = part(nFaces, 12, 92, "normals");
    const uint8_t *dist = part(nFaces, 4, 96, "distances");
    const uint8_t *b = part(nBoxes, kBoxBytes, 104, "boxes");
    const uint8_t *adj = part(nAdjacent, 12, 116, "adjacency");
    const uint8_t *e = part(nEdges, 8, 124, "edges");
    const uint8_t *per = part(nPerimeters, 4, 132, "perimeters");
    if (!why.empty()) {
        *this = {};
        return Error::fail(why);
    }
    for (size_t i = 0; i < nVertices; ++i)
        vertices.push_back(vec3(v + 12 * i));
    for (size_t i = 0; i < nFaces; ++i) {
        std::array<uint32_t, 3> face{readLE32(f + 12 * i), readLE32(f + 12 * i + 4), readLE32(f + 12 * i + 8)};
        for (const uint32_t k : face)
            if (k >= nVertices)
                why = "face " + std::to_string(i) + "'s vertex " + std::to_string(k) + " is past its " +
                      std::to_string(nVertices);
        faces.push_back(face);
        materials.push_back(readLE32(m + 4 * i));
        normals.push_back(vec3(n + 12 * i));
        distances.push_back(f32(dist + 4 * i));
    }
    for (size_t i = 0; i < nBoxes; ++i) {
        const uint8_t *x = b + kBoxBytes * i;
        Box box;
        box.least = vec3(x);
        box.greatest = vec3(x + 12);
        box.face = int32_t(readLE32(x + 24));
        box.plane = readLE32(x + 32);
        box.left = int32_t(readLE32(x + 36));
        box.right = int32_t(readLE32(x + 40));
        if (box.face >= int64_t(nFaces) || box.left >= int64_t(nBoxes) || box.right >= int64_t(nBoxes) ||
            box.left < -1 || box.right < -1 || box.face < -1)
            why = "box " + std::to_string(i) + " names a face or box past the end";
        boxes.push_back(box);
    }
    for (size_t i = 0; i < nAdjacent; ++i) {
        std::array<int32_t, 3> a{int32_t(readLE32(adj + 12 * i)), int32_t(readLE32(adj + 12 * i + 4)),
                                 int32_t(readLE32(adj + 12 * i + 8))};
        for (const int32_t k : a)
            if (k < -1 || k >= int64_t(nFaces) * 3)
                why = "face " + std::to_string(i) + "'s neighbour " + std::to_string(k) + " is past the faces";
        adjacency.push_back(a);
    }
    for (size_t i = 0; i < nEdges; ++i) {
        const Edge edge{int32_t(readLE32(e + 8 * i)), int32_t(readLE32(e + 8 * i + 4))};
        if (edge.edge < 0 || edge.edge >= int64_t(nFaces) * 3)
            why = "edge " + std::to_string(i) + " is past the faces";
        edges.push_back(edge);
    }
    for (size_t i = 0; i < nPerimeters; ++i) {
        perimeters.push_back(readLE32(per + 4 * i));
        if (perimeters.back() > nEdges)
            why = "perimeter " + std::to_string(i) + " ends past the edges";
    }
    if (!why.empty()) {
        *this = {};
        return Error::fail(why);
    }
    return {};
}

} // namespace reluva::odyssey
