// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/materials.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <utility>

namespace reluva::factor5 {

namespace {

constexpr size_t kHeader = 8;
constexpr size_t kName = 20;
constexpr size_t kNameSize = 16;
constexpr int kTextured = 1; // a material's kind; the other, 2, has none

} // namespace

Error parseMaterials(std::span<const uint8_t> data, MaterialSet &out) {
    out = {};
    const Error damaged = Error::fail("The materials are damaged");
    if (data.size() < kHeader)
        return damaged;
    const uint64_t count = readLE32(data.data());
    const uint64_t table = readLE32(&data[4]);
    if (table != kHeader + count * kMaterialSize || !inside(data, table, 4))
        return damaged;
    const uint64_t textures = readLE32(&data[size_t(table)]);
    if (!inside(data, table + 4, textures * kPictureRecordSize))
        return damaged;
    for (size_t at = kHeader; at < table; at += kMaterialSize) {
        MaterialSet::Material material;
        material.name = readName(data, at + kName, kNameSize);
        if (readLE16(&data[at]) == kTextured) {
            material.texture = readLE16(&data[at + 2]);
            if (uint64_t(material.texture) >= textures)
                return damaged;
        }
        out.materials.push_back(std::move(material));
    }
    for (size_t i = 0; i < textures; ++i) {
        NamedPicture texture;
        if (Error err = parsePictureRecord(data, size_t(table) + 4 + i * kPictureRecordSize, 0, texture))
            return err;
        out.textures.push_back(std::move(texture));
    }
    return Error::success();
}

} // namespace reluva::factor5
