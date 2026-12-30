// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "backends/platform/sdl3/sdl_basic_look.h"

#include "common/crt.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace reluva {

namespace {

constexpr int kVignetteSize = 64;

uint8_t shade(double light) {
    return uint8_t(std::clamp(int(std::floor(light * 255 + 0.5)), 0, 255));
}

} // namespace

SdlBasicLook::~SdlBasicLook() {
    for (SDL_Texture *t : {_target, _lines, _mask, _vignette})
        if (t)
            SDL_DestroyTexture(t);
}

SDL_Texture *SdlBasicLook::texture(SDL_Texture *&t, int w, int h, SDL_TextureAccess access) {
    if (t && (t->w != w || t->h != h)) {
        SDL_DestroyTexture(t);
        t = nullptr;
    }
    if (!t)
        t = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, access, w, h);
    return t;
}

void SdlBasicLook::multiples(const SDL_FRect &source, const SDL_FRect &dest, int &across, int &down) {
    across = source.w > 0 ? std::max(1, int(std::floor(dest.w / source.w))) : 1;
    down = source.h > 0 ? std::max(1, int(std::floor(dest.h / source.h))) : 1;
}

void SdlBasicLook::drawPrescaled(SDL_Texture *texture, const SDL_FRect &source, const SDL_FRect &dest) {
    int across = 1;
    int down = 1;
    multiples(source, dest, across, down);
    const int w = std::max(1, int(std::ceil(source.w))) * across;
    const int h = std::max(1, int(std::ceil(source.h))) * down;
    SDL_ScaleMode previous = SDL_SCALEMODE_NEAREST;
    SDL_GetTextureScaleMode(texture, &previous);
    SDL_Texture *target = this->texture(_target, w, h, SDL_TEXTUREACCESS_TARGET);
    if (!target) {
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
        SDL_RenderTexture(_renderer, texture, &source, &dest);
        SDL_SetTextureScaleMode(texture, previous);
        return;
    }
    SDL_Texture *outer = SDL_GetRenderTarget(_renderer);
    SDL_SetRenderTarget(_renderer, target);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetTextureBlendMode(texture, &blend);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    const SDL_FRect whole{0, 0, float(w), float(h)};
    SDL_RenderTexture(_renderer, texture, &source, &whole);
    SDL_SetTextureBlendMode(texture, blend);
    SDL_SetTextureScaleMode(texture, previous);
    SDL_SetRenderTarget(_renderer, outer);
    SDL_SetTextureBlendMode(target, blend);
    SDL_SetTextureScaleMode(target, SDL_SCALEMODE_LINEAR);
    SDL_RenderTexture(_renderer, target, nullptr, &dest);
}

void SdlBasicLook::drawOver(const SDL_FRect &dest, float firstRow, float rows, const DisplayOptions &options) {
    // Fewer than two window pixels a line can't show a gap between them.
    if (options.scanlines > 0 && rows > 0 && dest.h / rows >= 2) {
        // Each line two texels, lit then dark, so a line's upper half is
        // lit and its lower half its gap.
        const int dark = 100 - options.scanlines;
        constexpr int kLines = 512;
        if (texture(_lines, 1, 2 * kLines, SDL_TEXTUREACCESS_STATIC) && _linesShade != dark) {
            std::vector<uint8_t> rgba(size_t(2 * kLines) * 4, 255);
            for (int y = 1; y < 2 * kLines; y += 2)
                std::fill_n(rgba.begin() + y * 4, 3, shade(dark / 100.0));
            SDL_UpdateTexture(_lines, nullptr, rgba.data(), 4);
            SDL_SetTextureBlendMode(_lines, SDL_BLENDMODE_MOD);
            SDL_SetTextureScaleMode(_lines, SDL_SCALEMODE_NEAREST);
            _linesShade = dark;
        }
        // In pieces of kLines lines, the pattern repeating.
        if (_lines)
            for (float done = 0; done < rows;) {
                const float row = firstRow + done;
                const float into = std::fmod(row, float(kLines));
                const float n = std::min(rows - done, float(kLines) - into);
                const SDL_FRect from{0, 2 * into, 1, 2 * n};
                const SDL_FRect to{dest.x, dest.y + dest.h * done / rows, dest.w, dest.h * n / rows};
                SDL_RenderTexture(_renderer, _lines, &from, &to);
                done += n;
            }
    }
    int maskW = 3;
    int maskH = 1;
    crt::maskPeriod(options.maskType, maskW, maskH);
    if (options.mask > 0 && texture(_mask, maskW, maskH, SDL_TEXTUREACCESS_STATIC)) {
        const int shadeKey = options.mask * 4 + int(options.maskType);
        if (_maskShade != shadeKey) {
            std::vector<uint8_t> rgba;
            for (int y = 0; y < maskH; ++y)
                for (int x = 0; x < maskW; ++x) {
                    const std::array<float, 3> tint = crt::mask(options.maskType, x, y, float(options.mask) / 100.0f);
                    rgba.insert(rgba.end(), {shade(tint[0]), shade(tint[1]), shade(tint[2]), 255});
                }
            SDL_UpdateTexture(_mask, nullptr, rgba.data(), maskW * 4);
            SDL_SetTextureBlendMode(_mask, SDL_BLENDMODE_MOD);
            SDL_SetTextureScaleMode(_mask, SDL_SCALEMODE_NEAREST);
            _maskShade = shadeKey;
        }
        SDL_RenderTextureTiled(_renderer, _mask, nullptr, 1, &dest);
    }
    if (options.vignette > 0 && texture(_vignette, kVignetteSize, kVignetteSize, SDL_TEXTUREACCESS_STATIC)) {
        if (_vignetteShade != options.vignette) {
            // Dark from 0.6 of the way to the edge, by the square of how
            // far past it, to 1 - vignette in the corners.
            std::vector<uint8_t> rgba(size_t(kVignetteSize * kVignetteSize) * 4, 255);
            const double strength = options.vignette / 100.0;
            for (int y = 0; y < kVignetteSize; ++y)
                for (int x = 0; x < kVignetteSize; ++x) {
                    const double u = (x + 0.5) / kVignetteSize * 2 - 1;
                    const double v = (y + 0.5) / kVignetteSize * 2 - 1;
                    const double r = std::sqrt(u * u + v * v);
                    const double past = std::clamp((r - 0.6) / (1.41421356 - 0.6), 0.0, 1.0);
                    std::fill_n(rgba.begin() + (y * kVignetteSize + x) * 4, 3, shade(1 - strength * past * past));
                }
            SDL_UpdateTexture(_vignette, nullptr, rgba.data(), kVignetteSize * 4);
            SDL_SetTextureBlendMode(_vignette, SDL_BLENDMODE_MOD);
            SDL_SetTextureScaleMode(_vignette, SDL_SCALEMODE_LINEAR);
            _vignetteShade = options.vignette;
        }
        SDL_RenderTexture(_renderer, _vignette, nullptr, &dest);
    }
}

} // namespace reluva
