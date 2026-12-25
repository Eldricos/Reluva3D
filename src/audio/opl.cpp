// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/opl.h"

#include <opl3.h>

namespace reluva::audio {

struct OPLChip::Chip {
    opl3_chip opl;
};

OPLChip::OPLChip(int rate) : _chip(std::make_unique<Chip>()) {
    OPL3_Reset(&_chip->opl, uint32_t(rate));
}

OPLChip::~OPLChip() = default;

void OPLChip::write(int reg, uint8_t value) {
    OPL3_WriteRegBuffered(&_chip->opl, uint16_t(reg), value);
}

std::array<int16_t, 2> OPLChip::next() {
    std::array<int16_t, 2> frame{};
    OPL3_GenerateResampled(&_chip->opl, frame.data());
    return frame;
}

} // namespace reluva::audio
