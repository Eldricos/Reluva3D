// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "engines/zero/formats/ucfb.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::zero {

/** A sound, a piece of a stream or a film, in a Pack. */
struct PackItem {
    uint32_t name = 0; ///< Hashed.
    int rate = 0;      ///< Of a sound: samples a second.
    uint32_t frames = 0;
    uint64_t offset = 0; ///< In the file.
    uint32_t size = 0;
};

/**
 * What a file has of things kept end to end behind a list of them: a bank of
 * sounds, a stream's pieces, or films
 * (docs/engines/zero/games/swbf/formats/sounds.md, movies.md).
 */
struct Pack {
    /** What it holds. */
    enum class Kind : uint8_t { kBank, kStream, kFilms };
    Kind kind = Kind::kBank;
    std::filesystem::path file;
    uint32_t name = 0; ///< Hashed.
    int format = 0;    ///< kFormatPcm or kFormatAdpcm, but for films.
    int channels = 1;
    bool hasData = false; ///< Without: a list only, of sounds another file has.
    std::vector<PackItem> items;

    /** The item with this name; null without one. */
    const PackItem *find(uint32_t item) const;
};

/** Pack::format's numbers, as the files have them. */
///@{
constexpr int kFormatPcm = 2;
constexpr int kFormatAdpcm = 5;
///@}

/** Reads a pack's "Info" chunk; the items' places count from its data's start. */
Error readPackInfo(const UcfbChunk &info, Pack &out);
/** Lists the packs in a file, reading only what's about them. */
Error findPacks(const std::filesystem::path &file, std::vector<Pack> &out);
/** Reads an item's bytes. */
Error loadPackItem(const Pack &pack, const PackItem &item, std::vector<uint8_t> &out);
/** Reads a sound or a piece of a stream, decoded. */
Error loadPackSound(const Pack &pack, const PackItem &item, audio::Sound &out);

/**
 * Decodes the streams' ADPCM: blocks of a 4-byte start for each channel, then
 * 32 bytes for each, 4 at a time in turn; 64 samples a channel.
 */
std::vector<int16_t> decodeStreamAdpcm(const std::vector<uint8_t> &data, int channels);

} // namespace reluva::zero
