// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The texture and Z buffer formats offered.

#include "emulation/x86/directx/internal.h"

namespace reluva::x86::dx {

namespace {

PixelFormat format(uint32_t flags, uint32_t bits, uint32_t a, uint32_t r, uint32_t g, uint32_t b) {
    PixelFormat f;
    f.flags = flags | (a ? uint32_t(kPfAlphaPixels) : 0u);
    f.bits = bits, f.a = a, f.r = r, f.g = g, f.b = b;
    return f;
}

} // namespace

bool PixelFormat::compressed() const {
    return (flags & kPfFourCC) && image::isDxt(fourCC);
}

std::vector<uint32_t> fourCCs(DirectX::Formats formats) {
    if (formats == DirectX::Formats::kPlain)
        return {};
    return {kDxt1, kDxt2, kDxt3, kDxt4, kDxt5};
}

std::vector<PixelFormat> textureFormats(DirectX::Formats formats) {
    std::vector<PixelFormat> all = {
        format(kPfRgb, 16, 0, 0xf800, 0x07e0, 0x001f),           format(kPfRgb, 16, 0x8000, 0x7c00, 0x03e0, 0x001f),
        format(kPfRgb, 16, 0xf000, 0x0f00, 0x00f0, 0x000f),      format(kPfRgb, 16, 0, 0x7c00, 0x03e0, 0x001f),
        format(kPfRgb, 32, 0xff000000u, 0xff0000, 0xff00, 0xff), format(kPfRgb, 32, 0, 0xff0000, 0xff00, 0xff)};
    if (formats == DirectX::Formats::kPlain)
        return all;
    all.push_back(rgbFormat(8));
    all.push_back(format(kPfLuminance, 8, 0, 0xff, 0, 0));
    all.push_back(format(kPfLuminance, 8, 0xf0, 0x0f, 0, 0));
    all.push_back(format(kPfLuminance, 16, 0xff00, 0xff, 0, 0));
    // V8U8, L6V5U5 and L8V8U8 in 32 bits.
    all.push_back(format(kPfBumpDuDv, 16, 0, 0x00ff, 0xff00, 0));
    all.push_back(format(kPfBumpDuDv | kPfBumpLuminance, 16, 0, 0x001f, 0x03e0, 0xfc00));
    all.push_back(format(kPfBumpDuDv | kPfBumpLuminance, 32, 0, 0x0000ff, 0x00ff00, 0xff0000));
    for (const uint32_t code : fourCCs(formats)) {
        PixelFormat f;
        f.flags = kPfFourCC;
        f.fourCC = code;
        all.push_back(f);
    }
    return all;
}

std::vector<PixelFormat> depthFormats(DirectX::Formats formats) {
    PixelFormat z24 = zFormat(32);
    z24.g = 0xffffff;
    std::vector<PixelFormat> all = {zFormat(16), z24, zFormat(32)};
    if (formats == DirectX::Formats::kPlain)
        return all;
    z24.flags |= kPfStencilBuffer;
    z24.r = 8; // dwStencilBitDepth
    z24.b = 0xff000000u;
    all.push_back(z24);
    return all;
}

} // namespace reluva::x86::dx
