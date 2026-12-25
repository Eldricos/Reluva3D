// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/avi_movie.h"

#include "audio/wav.h"
#include "common/stream.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

bool readProgramFile(const Win32Process &process, const std::string &name, std::vector<uint8_t> &out) {
    const auto path = process.mapPath ? process.mapPath(process.fullPath(name), false) : std::nullopt;
    return path && readFile(*path, out);
}

bool AviMovie::open(std::vector<uint8_t> file, bool mp3) {
    const auto bytes = std::make_shared<const std::vector<uint8_t>>(std::move(file));
    _file = std::make_unique<avi::Decoder>();
    if (!_file->load(std::make_unique<MemoryReadStream>(bytes, 0, uint32_t(bytes->size()))) || _file->frameCount() == 0)
        return false;
    _decoder = video::makeWindowsDecoder(_file->frameFormat());
    _shown = -1;
    if (!_decoder)
        return false;
    const avi::Decoder &d = *_file;
    if (!d.hasAudio() || (d.audioBits() != 16 && d.audioBits() != 8) || d.audioChannels() <= 0 ||
        (!mp3 && d.audioTag() == audio::kWaveMpegLayer3))
        return true;
    _sound = std::make_shared<audio::Sound>();
    _sound->rate = d.audioRate();
    _sound->channels = d.audioChannels();
    _sound->format = 1;
    _sound->sourceBits = d.audioBits();
    const std::vector<uint8_t> &a = d.audio();
    if (d.audioBits() == 16)
        for (size_t i = 0; i + 1 < a.size(); i += 2)
            _sound->samples.push_back(int16_t(a[i] | a[i + 1] << 8));
    else
        for (const uint8_t v : a)
            _sound->samples.push_back(int16_t((v - 128) << 8));
    return true;
}

bool AviMovie::show(int frame) {
    frame = std::clamp(frame, 0, frames() - 1);
    if (frame == _shown)
        return false;
    // An earlier one is decoded again from the start.
    if (frame < _shown) {
        _decoder = video::makeWindowsDecoder(_file->frameFormat());
        _shown = -1;
    }
    std::vector<uint8_t> data;
    bool changed = false;
    while (_shown < frame) {
        ++_shown;
        if (const auto palette = _file->newPalette(_shown)) {
            _decoder->setPalette(*palette);
            changed = true;
        }
        // The picture stays for a dropped frame, and for a damaged one until the next key frame mends it.
        if (_file->readFrame(_shown, data) && !data.empty() && _decoder->decode(data.data(), uint32_t(data.size())))
            changed = true;
    }
    return changed;
}

void AviMovie::draw(Win32Process &process, uint32_t window, const std::array<int, 4> &to) const {
    const Surface &s = picture();
    const auto [left, top, w, h] = to;
    if (s.w <= 0 || s.h <= 0 || w <= 0 || h <= 0)
        return;
    std::vector<uint32_t> pixels(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = s.row(int(int64_t(y) * s.h / h));
        for (int x = 0; x < w; ++x) {
            const uint8_t *p = row + 4 * (int64_t(x) * s.w / w);
            pixels[size_t(y) * size_t(w) + size_t(x)] = uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
        }
    }
    process.drawIntoWindow(window, left, top, w, h, pixels.data());
}

} // namespace reluva::x86
