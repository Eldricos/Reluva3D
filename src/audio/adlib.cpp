// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/adlib.h"

#include <opl3.h>

#include <algorithm>

namespace reluva::audio {

namespace {

// The emulated chip is an OPL3, whose level leaves room for 18 voices: twice
// what this one has.
constexpr int kGain = 2;

} // namespace

struct AdLib::Chip {
    opl3_chip opl;
};

AdLib::AdLib(int rate) : _chip(std::make_unique<Chip>()), _rate(std::max(rate, 1)) {
    // As it starts, an OPL3 behaves as an OPL2 does.
    OPL3_Reset(&_chip->opl, uint32_t(_rate));
}

AdLib::~AdLib() = default;

void AdLib::write(uint8_t reg, uint8_t value) {
    // Buffered, as the chip takes them no faster: a key let go and pressed
    // again between two samples would otherwise not be noticed.
    OPL3_WriteRegBuffered(&_chip->opl, reg, value);
}

void AdLib::read(int16_t *out, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        int16_t frame[2];
        OPL3_GenerateResampled(&_chip->opl, frame);
        out[i] = int16_t(std::clamp(frame[0] * kGain, -32768, 32767));
    }
}

} // namespace reluva::audio
