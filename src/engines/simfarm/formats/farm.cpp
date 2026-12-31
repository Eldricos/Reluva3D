// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simfarm/formats/farm.h"

#include "common/bytes.h"
#include "engines/simfarm/formats/crop.h"

#include <algorithm>

namespace reluva::simfarm {

namespace {

constexpr size_t kFarmSize = 139072;
constexpr size_t kCells = 0x152c4;
constexpr size_t kCellSize = 5;
constexpr size_t kCropNames = 0x21193;
constexpr size_t kCropNameSize = 14;

constexpr int kSheetWidth = 640;
constexpr int kSheetHeight = 544;
constexpr int kSheetAcross = kSheetWidth / kTile;
constexpr int kFirstCropTile = 688;
constexpr int kFirstObject = 848;
constexpr int kLastObject = 1047;
constexpr int kObjectTile = 32;  // from an object's number to its tile
constexpr int kObjectMask = 200; // from that to its mask, white where the ground shows

} // namespace

Error readFarm(std::span<const uint8_t> file, Farm &out) {
    if (file.size() != kFarmSize)
        return Error::fail("isn't a farm of 1.0c's");
    for (size_t i = 0; i < out.crops.size(); ++i) {
        const auto name = file.subspan(kCropNames + i * kCropNameSize, kCropNameSize);
        out.crops[i].assign(name.begin(), std::ranges::find(name, uint8_t(0)));
    }
    out.cells.assign(size_t(kFarmTiles) * kFarmTiles, {});
    for (int x = 0; x < kFarmTiles; ++x)
        for (int y = 0; y < kFarmTiles; ++y) { // the file goes down each column
            const uint8_t *cell = &file[kCells + (size_t(x) * kFarmTiles + size_t(y)) * kCellSize];
            // The bits above these are flags.
            out.cells[size_t(y) * kFarmTiles + size_t(x)] = {uint16_t(readLE16(cell) & 0x3ff),
                                                             uint16_t(readLE16(cell + 2) & 0x7ff)};
        }
    return Error::success();
}

Error drawFarm(const Farm &farm, const Picture &tiles, const std::array<Picture, kFarmCrops> &stages, Picture &out) {
    if (tiles.w != kSheetWidth || tiles.h != kSheetHeight)
        return Error::fail("WTILE isn't the size it should be");
    if (farm.cells.empty())
        return Error::fail("no farm");
    out = Picture(kFarmTiles * kTile, kFarmTiles * kTile);
    const auto sheet = [&](int tile, int x, int y) {
        return tiles.dot(tile % kSheetAcross * kTile + x, tile / kSheetAcross * kTile + y);
    };
    for (int cy = 0; cy < kFarmTiles; ++cy)
        for (int cx = 0; cx < kFarmTiles; ++cx) {
            const Farm::Cell &cell = farm.at(cx, cy);
            const int growth = cell.ground - kFirstCropTile;
            const Picture *crop = nullptr;
            if (growth >= 0 && growth < kFarmCrops * kCropStages)
                crop = &stages[size_t(growth / kCropStages)];
            const bool stands = cell.object >= kFirstObject && cell.object <= kLastObject;
            for (int y = 0; y < kTile; ++y)
                for (int x = 0; x < kTile; ++x) {
                    uint8_t dot = 0;
                    if (!crop)
                        dot = sheet(cell.ground, x, y);
                    else if (crop->w == kCropStages * kTile && crop->h == kTile)
                        dot = crop->dot(growth % kCropStages * kTile + x, y);
                    if (stands) {
                        const int tile = cell.object + kObjectTile;
                        dot = uint8_t((dot & sheet(tile + kObjectMask, x, y)) | sheet(tile, x, y));
                    }
                    out.dot(cx * kTile + x, cy * kTile + y) = dot;
                }
        }
    return Error::success();
}

Error drawOverview(const Farm &farm, std::span<const uint8_t> dots, Picture &out) {
    // A picture 640 by 6, two dots to a byte, in which each tile has 2 by 2.
    constexpr size_t kAcross = 320;
    constexpr size_t kRow = 320;
    if (dots.size() != kRow * 6)
        return Error::fail("isn't the Map's dots");
    if (farm.cells.empty())
        return Error::fail("no farm");
    out = Picture(kFarmTiles * 2, kFarmTiles * 2);
    for (int cy = 0; cy < kFarmTiles; ++cy)
        for (int cx = 0; cx < kFarmTiles; ++cx) {
            const size_t tile = farm.at(cx, cy).ground;
            if (tile >= kAcross * 3)
                continue;
            for (int y = 0; y < 2; ++y) {
                const uint8_t pair = dots[tile / kAcross * 2 * kRow + size_t(y) * kRow + tile % kAcross];
                out.dot(cx * 2, cy * 2 + y) = pair >> 4;
                out.dot(cx * 2 + 1, cy * 2 + y) = pair & 15;
            }
        }
    return Error::success();
}

} // namespace reluva::simfarm
