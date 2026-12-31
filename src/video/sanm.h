// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/draw.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reluva::sanm {

/**
 * LucasArts' later SMUSH video (.snm), as Rogue Squadron 3D's front end
 * has it (docs/common/video/sanm.md): 16-bit pictures of codec `Bl16`,
 * without sound.
 */
class Decoder {
public:
    Decoder();
    ~Decoder();
    Decoder(Decoder &&) noexcept;
    Decoder &operator=(Decoder &&) noexcept;

    /** Reads the file's header and finds its pictures; false if it isn't one of these. */
    bool load(std::vector<uint8_t> data);

    int width() const { return _width; }
    int height() const { return _height; }
    int frameCount() const { return int(_frames.size()); }
    /** The frame last decoded; -1 before the first. */
    int currentFrame() const { return _frame; }
    uint32_t frameMicros() const { return _frameMicros; }
    bool endOfVideo() const { return _frame + 1 >= frameCount(); }

    /** Decodes the next frame; false at the end, or if its picture doesn't decode. */
    bool decodeNextFrame();
    /** The picture, RGBA32. */
    const Surface &surface() const { return _surface; }

private:
    struct Bl16;

    std::vector<uint8_t> _data;
    std::vector<std::vector<std::span<const uint8_t>>> _frames; // each frame's Bl16 chunks
    int _frame = -1;
    int _width = 0;
    int _height = 0;
    uint32_t _frameMicros = 0;
    Surface _surface;
    std::unique_ptr<Bl16> _pictures;
};

} // namespace reluva::sanm
