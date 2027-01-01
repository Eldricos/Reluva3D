// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The graphics card a hosted program can be told its machine has
// (docs/common/x86/directx.md#the-card): what DirectDraw and Direct3D say
// of its name, memory, limits and formats, and what they then refuse.

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace reluva::x86 {

/** The graphics_card setting's value for none: DirectX's generic card, whose answers the tests record. */
inline constexpr std::string_view kLegacyCard = "legacy";

/** A card, as DirectDraw and Direct3D describe it to a program (DirectX::card). */
struct GraphicsCard {
    std::string_view id;          // the graphics_card setting's value: "voodoo3"
    std::string_view name;        // to list it by: "3dfx Voodoo3 (16 MB)"
    std::string_view description; // DirectDraw's and Direct3D 8's device identifier
    uint16_t vendorId = 0;        // the PCI configuration space's
    uint16_t deviceId = 0;
    uint32_t videoMemoryMb = 0;
    uint32_t largestTexture = 0; // texels along a side
    uint32_t largestAspect = 0;  // the most one side is the other's
    uint16_t textures = 0;       // textures drawn at once, and blend stages
    // Draws only into 16-bit (5-6-5) targets with a 16-bit depth buffer and
    // no stencil.
    bool only16 = false;
    // Textures only of sides that are powers of two (D3DPTEXTURECAPS_POW2).
    bool powersOfTwo = false;
    // No transform and lighting or vertex shaders of its own: Direct3D 8
    // makes no device with hardware vertex processing on it.
    bool noTransform = false;
    bool cubeTextures = false;
    // Its video output filters 16-bit frames as 3dfx's later boards' does
    // (DirectX::videoFilter).
    bool videoFilter = false;
    // The texture formats it takes, as D3DFORMATs; the lists Direct3D gives
    // keep their own order.
    std::span<const uint32_t> textureFormats;
};

/** The cards offered, in the order a list of them gives them. */
std::span<const GraphicsCard> graphicsCards();

/**
 * A Voodoo Graphics (`voodoo2` false) or Voodoo2 as DirectDraw's second
 * device describes it (DirectX::offerVoodoo): not one of graphicsCards(),
 * as neither drew the desktop.
 */
const GraphicsCard &voodooDeviceCard(bool voodoo2);

/**
 * The card whose id is `id`.
 * @return Null for kLegacyCard, and for an id no card has.
 */
const GraphicsCard *findGraphicsCard(std::string_view id);

} // namespace reluva::x86
