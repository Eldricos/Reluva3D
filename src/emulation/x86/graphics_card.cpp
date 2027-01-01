// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/graphics_card.h"

#include <array>

namespace reluva::x86 {

namespace {

// Banshee's and Voodoo3's: their specifications' 8- and 16-bit texture
// formats that Direct3D names and Reluva draws, R5G6B5, A1R5G5B5,
// A4R4G4B4, R3G3B2, A8, A8R3G3B2, P8, L8, A8L8 and A4L4
// (docs/common/x86/directx.md#the-card).
constexpr std::array<uint32_t, 10> kVoodooTextures = {23, 25, 26, 27, 28, 29, 41, 50, 51, 52};

// From 3dfx's specifications of Banshee (r1.1) and Avenger, the Voodoo3
// (r1.0): vendor 0x121a, each its device, 4 to 16 MB, textures of 256 down
// to 1 a side at up to 8 to 1, 16-bit colour and depth only, no geometry
// of their own; Banshee has one texture unit, Voodoo3 two; the video
// output's vidProcCfg filter modes on both.
constexpr std::array kCards = {
    GraphicsCard{"banshee", "3dfx Voodoo Banshee (16 MB)", "3dfx Voodoo Banshee", 0x121a, 0x0003, 16, 256, 8, 1, true,
                 true, true, false, true, kVoodooTextures},
    GraphicsCard{"voodoo3", "3dfx Voodoo3 (16 MB)", "3dfx Voodoo3", 0x121a, 0x0005, 16, 256, 8, 2, true, true, true,
                 false, true, kVoodooTextures},
};

// The Voodoo Graphics and Voodoo2, 3D alone past another card: their PCI
// ids as the PCI ID Repository lists them (121a:0001, 121a:0002), 4 and 12
// MB, one texture unit and two, the same texture formats (Glide 2.4
// Reference Manual, GrTextureFormat_t), the Voodoo2's video filter as
// glide::hasVideoFilter says.
constexpr std::array kVoodooDevices = {
    GraphicsCard{"voodoo1", "3dfx Voodoo Graphics (4 MB)", "3dfx Voodoo Graphics", 0x121a, 0x0001, 4, 256, 8, 1, true,
                 true, true, false, false, kVoodooTextures},
    GraphicsCard{"voodoo2", "3dfx Voodoo2 (12 MB)", "3dfx Voodoo2", 0x121a, 0x0002, 12, 256, 8, 2, true, true, true,
                 false, true, kVoodooTextures},
};

} // namespace

const GraphicsCard &voodooDeviceCard(bool voodoo2) {
    return kVoodooDevices[voodoo2 ? 1 : 0];
}

std::span<const GraphicsCard> graphicsCards() {
    return kCards;
}

const GraphicsCard *findGraphicsCard(std::string_view id) {
    for (const GraphicsCard &card : kCards)
        if (card.id == id)
            return &card;
    return nullptr;
}

} // namespace reluva::x86
