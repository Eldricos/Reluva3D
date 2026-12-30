// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/formats/model.h"

#include "common/bytes.h"

#include <cstring>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr size_t kHeader = 0x200;
constexpr size_t kObject = 0x100;
constexpr size_t kFace = 0x40;
constexpr size_t kVertex = 0x40;
constexpr size_t kUv = 8;
constexpr size_t kCorners = 12;    // three indices a face
constexpr size_t kTable = 0x10000; // read after the objects and kept, its use not known (0x459140)
constexpr size_t kMaterial = 0x10;
constexpr uint32_t kNoData = 0x84000; // (0x458f7b)
constexpr uint32_t kTextured = 0x400; // (0x4593c1)
constexpr uint32_t kMaxCount = 1u << 20;

float readFloat(const uint8_t *p) {
    const uint32_t v = readLE32(p);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

Model::Vec3 readVec3(const uint8_t *p) {
    return {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
}

bool fits(const std::vector<uint8_t> &bytes, size_t at, size_t count, size_t size) {
    return at <= bytes.size() && count <= (bytes.size() - at) / size;
}

/** Reads an object's data from the offsets its record gives; `end` is moved past what it read. */
Error readObject(const std::vector<uint8_t> &bytes, const uint8_t *r, Model::Object &out, size_t &end) {
    const uint32_t faces = readLE32(r + 0x30);
    const uint32_t vertices = readLE32(r + 0x34);
    const uint32_t uvs = readLE32(r + 0x38);
    const uint32_t faceAt = readLE32(r + 0x44);
    const uint32_t vertexAt = readLE32(r + 0x48);
    const uint32_t cornerAt = readLE32(r + 0x4c);
    const uint32_t uvAt = readLE32(r + 0x50);
    const uint32_t uvCornerAt = readLE32(r + 0x54);
    if (faces > kMaxCount || vertices > kMaxCount || uvs > kMaxCount || !fits(bytes, faceAt, faces, kFace) ||
        !fits(bytes, vertexAt, vertices, kVertex) || !fits(bytes, cornerAt, faces, kCorners) ||
        (uvs && (!fits(bytes, uvAt, uvs, kUv) || !fits(bytes, uvCornerAt, faces, kCorners))))
        return Error::fail(out.name + "'s data runs past the end");
    // Read in this order (0x458faf on), each at its own offset.
    end = size_t(cornerAt) + size_t(faces) * kCorners;
    if (uvs)
        end = size_t(uvCornerAt) + size_t(faces) * kCorners;

    out.vertices.resize(vertices);
    for (uint32_t i = 0; i < vertices; ++i) {
        const uint8_t *v = bytes.data() + vertexAt + size_t(i) * kVertex;
        out.vertices[i] = {readVec3(v), readVec3(v + 0x30)};
    }
    out.uvs.resize(uvs);
    for (uint32_t i = 0; i < uvs; ++i) {
        const uint8_t *t = bytes.data() + uvAt + size_t(i) * kUv;
        out.uvs[i] = {readFloat(t), readFloat(t + 4)};
    }
    out.faces.resize(faces);
    const size_t cornerEnd = size_t(faces) * kCorners;
    for (uint32_t i = 0; i < faces; ++i) {
        const uint8_t *f = bytes.data() + faceAt + size_t(i) * kFace;
        Model::Face &face = out.faces[i];
        if (readLE32(f) != 3)
            return Error::fail(out.name + " has a face of " + std::to_string(readLE32(f)) +
                               " corners: not a kind seen");
        face.flags = readLE32(f + 4);
        face.material = readLE32(f + 8);
        face.normal = readVec3(f + 0x18); // as the drawing copies it (0x45f94c)
        // The corners' places are byte offsets into the lists (0x45923f).
        const uint32_t corner = readLE32(f + 0xc);
        const uint32_t uvCorner = readLE32(f + 0x10);
        if (corner > cornerEnd - kCorners || (uvs && uvCorner > cornerEnd - kCorners))
            return Error::fail(out.name + " has a face out of range");
        for (size_t k = 0; k < 3; ++k) {
            face.corners[k] = readLE32(bytes.data() + cornerAt + corner + 4 * k);
            if (face.corners[k] >= vertices)
                return Error::fail(out.name + " has a corner out of range");
            if (uvs) {
                face.uvs[k] = readLE32(bytes.data() + uvCornerAt + uvCorner + 4 * k);
                if (face.uvs[k] >= uvs)
                    return Error::fail(out.name + " has a texture corner out of range");
            }
        }
    }
    return Error::success();
}

} // namespace

Error parseModel(const std::vector<uint8_t> &bytes, Model &out) {
    out = {};
    // Version 3 is made a 4 as it's read (0x458ea7); no file has it.
    if (bytes.size() < kHeader || readLE32(bytes.data()) != 4 || readLE32(bytes.data() + 4) != 0x3c0)
        return Error::fail("not a version 4 model");
    const uint32_t objects = readLE32(bytes.data() + 0x10c);
    const uint32_t materials = readLE32(bytes.data() + 0x110);
    if (objects == 0 || objects > 256 || materials > 256 || !fits(bytes, kHeader, objects, kObject))
        return Error::fail(std::to_string(objects) + " objects, " + std::to_string(materials) +
                           " materials: not a model");
    out.boundsMin = readVec3(bytes.data() + 0x114);
    out.boundsMax = readVec3(bytes.data() + 0x120);

    size_t at = kHeader + size_t(objects) * kObject;
    out.objects.resize(objects);
    for (uint32_t i = 0; i < objects; ++i) {
        const uint8_t *r = bytes.data() + kHeader + size_t(i) * kObject;
        Model::Object &obj = out.objects[i];
        obj.name.assign(reinterpret_cast<const char *>(r + 2), strnlen(reinterpret_cast<const char *>(r + 2), 0x2e));
        obj.flags = readLE32(r + 0xa4);
        obj.kind = int32_t(readLE32(r + 0xbc));
        obj.boundsMin = readVec3(r + 0x64);
        obj.boundsMax = readVec3(r + 0x70);
        obj.position = readVec3(r + 0xd0);
        for (size_t k = 0; k < 4; ++k)
            obj.links[k] = int32_t(readLE32(r + 0xc0 + 4 * k));
        if (obj.flags & kNoData)
            continue;
        if (Error err = readObject(bytes, r, obj, at))
            return err;
    }
    for (const Model::Object &obj : out.objects)
        for (const Model::Face &face : obj.faces)
            if (face.material >= materials)
                return Error::fail(obj.name + " has a material out of range");

    // The table and the materials follow where the last object's data ends.
    if (!fits(bytes, at, 1, kTable))
        return Error::fail("cut short before its materials");
    at += kTable;
    out.materials.resize(materials);
    for (uint32_t i = 0; i < materials; ++i) {
        if (!fits(bytes, at, 1, kMaterial))
            return Error::fail("its materials are cut short");
        Model::Material &mat = out.materials[i];
        mat.flags = readLE32(bytes.data() + at);
        at += kMaterial;
        mat.textured = mat.flags & kTextured;
        if (mat.textured)
            if (Error err = parsePicture(bytes, at, mat.texture))
                return Error::fail("material " + std::to_string(i) + "'s texture: " + err.message);
    }
    return Error::success();
}

} // namespace reluva::surfacethunder
