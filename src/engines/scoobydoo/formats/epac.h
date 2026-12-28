// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::scoobydoo {

/** Samples a channel in each EPAC block. */
constexpr size_t kEpacBlockSamples = 1024;

/**
 * What EPAC decoding takes from `Scooby.exe`: its code trees, windows and
 * bands (docs/engines/scoobydoo/games/jinx/formats/epac.md).
 */
struct EpacTables {
    /**
     * The code trees: books 1 to 15, then the scale factors'. Each node is
     * a leaf's value, or with 0x10000 set, a branch: a 0 bit goes on by its
     * low 16 bits, a 1 bit to the next node.
     */
    std::array<std::vector<uint32_t>, 16> trees;
    /** The long window's rising half; it and its mirror's squares add to 1. */
    std::array<float, 1024> longWindow{};
    std::array<float, 128> shortWindow{};
    /** Where each long block's band ends, in coefficients. */
    std::array<int16_t, 49> longBands{};
    /** Where each band of a short window ends, in its 128 coefficients. */
    std::array<int16_t, 14> shortBands{};
};

/** Reads the EPAC tables from `Scooby.exe`, checking that each looks like it should. */
Error readEpacTables(const std::filesystem::path &exe, EpacTables &out);

/**
 * Decodes one EPAC sound, a block at a time. Each block holds 1024 samples
 * a channel, and overlaps the next, so a sound's blocks go through one
 * decoder in order.
 */
class EpacDecoder {
public:
    /** @param channels 1 or 2. */
    EpacDecoder(const EpacTables &tables, int channels);

    /**
     * Decodes a block into 1024 samples a channel, interleaved. An empty
     * block is a block of silence, as in the game.
     */
    Error decode(const uint8_t *data, size_t size, int16_t *out);

private:
    void synthesize(int type, std::vector<double> &coefs, std::vector<double> &overlap, std::vector<double> &out);

    const EpacTables &_tables;
    int _channels;
    /** What each scale factor multiplies by: 0x463950's table. */
    std::array<double, 97> _gains{};
    // The windows as the joins take them, in pairs, scaled (0x464fc0).
    std::vector<double> _longPairs;
    std::vector<double> _shortPairs;
    std::vector<double> _joinPairs; // where a long block meets a short one: four a pair
    // Each channel's coefficients, the half kept for the next block, and its samples.
    std::array<std::vector<double>, 2> _coefs;
    std::array<std::vector<double>, 2> _overlap;
    std::array<std::vector<double>, 2> _out;
};

} // namespace reluva::scoobydoo
