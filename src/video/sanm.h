// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace reluva::sanm {

/**
 * LucasArts' later SMUSH video (.snm, docs/common/video/sanm.md), as
 * X-Wing Alliance's movies have it: 16-bit pictures of the codec `Bl16`,
 * and VIMA sound. The earlier, 8-bit kind is smush::Decoder's.
 */
class Decoder {
public:
    /** Reads the file's headers and finds its frames; false if it isn't one, or is cut short. */
    bool open(const std::filesystem::path &path);

    /** The movie's size. A scene's pictures can be smaller, and then stand in the middle. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    int frameCount() const { return int(_frames.size()); }
    /** The frame last decoded; -1 before the first. */
    int currentFrame() const { return _frame; }
    uint32_t frameMicros() const { return _frameMicros; }
    bool endOfVideo() const { return _frame + 1 >= frameCount(); }

    /** Decodes the next frame; false at the end, or if its picture or sound doesn't decode. */
    bool decodeNextFrame();
    /** The picture, RGBA. */
    const Surface &surface() const { return _surface; }

    bool hasAudio() const { return _audioRate > 0; }
    int audioRate() const { return _audioRate; }
    bool audioStereo() const { return _audioChannels == 2; }
    /**
     * The sound decoded since the last call, 16-bit samples. The first
     * frame holds more than its share: sound runs ahead of the picture.
     */
    std::vector<int16_t> takeAudio();

private:
    struct Chunk {
        uint64_t at = 0; // of its contents
        uint32_t size = 0;
    };
    /** Which pixels of a block take a glyph's first colour, a bit for each, the top left one the lowest. */
    using Glyphs = std::array<uint64_t, 256>;

    static Glyphs makeGlyphs(int size);
    bool picture(const uint8_t *data, size_t size);
    bool sound(const uint8_t *data, size_t size);
    bool blocks(const uint8_t *header, const uint8_t *p, const uint8_t *end);
    void show();

    std::ifstream _file;
    std::vector<Chunk> _frames;
    std::vector<uint8_t> _chunk;
    int _frame = -1;
    int _width = 0;
    int _height = 0;
    uint32_t _frameMicros = 0;
    int _audioRate = 0;
    int _audioChannels = 0;
    std::vector<int16_t> _audio;
    Surface _surface;

    // Pictures of 5, 6 and 5 bits a colour: the one being made, the last
    // and the one before, _pitch by _rows, whole blocks.
    std::vector<uint16_t> _current;
    std::vector<uint16_t> _last;
    std::vector<uint16_t> _older;
    int _pictureWidth = 0;
    int _pictureHeight = 0;
    int _pitch = 0;
    int _rows = 0;
    int _sequence = -1;
    Glyphs _glyphs4 = makeGlyphs(4);
    Glyphs _glyphs8 = makeGlyphs(8);
};

} // namespace reluva::sanm
