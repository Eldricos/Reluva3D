// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/opl_chip.h"

#include <opl3.h>

namespace reluva::audio {

struct OplChip::Chip {
    opl3_chip opl;
};

OplChip::OplChip(Model model, int rate) : _chip(std::make_unique<Chip>()) {
    OPL3_Reset(&_chip->opl, uint32_t(rate));
    if (model == Model::kOpl3)
        OPL3_WriteReg(&_chip->opl, 0x105, 1);
}

OplChip::~OplChip() = default;
OplChip::OplChip(OplChip &&other) noexcept = default;
OplChip &OplChip::operator=(OplChip &&other) noexcept = default;

void OplChip::write(int reg, uint8_t value) {
    OPL3_WriteRegBuffered(&_chip->opl, uint16_t(reg), value);
}

std::array<int16_t, 2> OplChip::frame() {
    std::array<int16_t, 2> out{};
    OPL3_GenerateResampled(&_chip->opl, out.data());
    return out;
}

} // namespace reluva::audio
