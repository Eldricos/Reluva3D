// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simfarm/formats/crop.h"

#include "engines/simfarm/formats/archive.h"

#include <string_view>

namespace reluva::simfarm {

Error readCrop(std::span<const uint8_t> file, Crop &out) {
    constexpr size_t kSize = 5890;
    if (file.size() < kSize)
        return Error::fail("isn't a crop");
    const auto text = [&](size_t at, size_t size) {
        const std::string_view all(reinterpret_cast<const char *>(file.data()) + at, size);
        return readableLines(all.substr(0, all.find('\0')));
    };
    out.stages = readTiles(file.first(1024), kCropStages);
    out.closeUp = readPlanes(file.subspan(1024, 3584), 112, 64);
    out.icon = readTiles(file.subspan(4608, 512), 2);
    out.buttons = readTiles(file.subspan(5120, 256), 2);
    const auto name = text(5376, 16);
    out.name = name.empty() ? "" : name.front();
    out.advice = text(5504, 128);
    out.needs = text(5632, 258);
    return Error::success();
}

} // namespace reluva::simfarm
