// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/avi_movie.h"

#include "common/stream.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

bool readProgramFile(const Win32Process &process, const std::string &name, std::vector<uint8_t> &out) {
    const auto path = process.mapPath ? process.mapPath(process.fullPath(name), false) : std::nullopt;
    return path && readFile(*path, out);
}

bool AviMovie::open(std::vector<uint8_t> file) {
    _file = std::make_shared<const std::vector<uint8_t>>(std::move(file));
    _decoder = std::make_unique<avi::Decoder>();
    if (!_decoder->load(std::make_unique<MemoryReadStream>(_file, 0, uint32_t(_file->size()))) ||
        _decoder->frameCount() == 0)
        return false;
    const avi::Decoder &d = *_decoder;
    _indeo.reset();
    if (d.videoCodec() == avi::fourcc("IV50") || d.videoCodec() == avi::fourcc("iv50")) {
        if (d.width() <= 0 || d.height() <= 0)
            return false;
        _indeo.emplace();
        _indeoShown = -1;
        _indeoPicture.create(d.width(), d.height(), PixelFormat::kRGBA32);
    } else if (!d.canDecode()) {
        return false;
    }
    if (!d.hasAudio() || (d.audioBits() != 16 && d.audioBits() != 8) || d.audioChannels() <= 0)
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
    if (_indeo)
        return showIndeo(frame);
    // An earlier one is decoded again from the start.
    if (frame < _decoder->currentFrame()) {
        _decoder = std::make_unique<avi::Decoder>();
        _decoder->load(std::make_unique<MemoryReadStream>(_file, 0, uint32_t(_file->size())));
    }
    bool changed = false;
    while (_decoder->currentFrame() < frame && _decoder->decodeNextFrame())
        changed = true;
    return changed;
}

bool AviMovie::showIndeo(int frame) {
    if (frame == _indeoShown)
        return false;
    // An earlier one is decoded again from the start.
    if (frame < _indeoShown) {
        _indeo.emplace();
        _indeoShown = -1;
    }
    std::vector<uint8_t> data;
    bool decoded = false;
    while (_indeoShown < frame)
        // The picture stays for a dropped frame, and for a damaged one until the next key frame mends it.
        if (_decoder->readFrame(++_indeoShown, data) && !data.empty() && !_indeo->decode(data.data(), data.size()))
            decoded = true;
    // The picture's size is the stream's own to say: one unlike the film's wouldn't fit.
    if (!decoded || _indeo->width() != width() || _indeo->height() != height())
        return false;
    _indeo->rgba(_indeoPicture.pixels.data(), _indeoPicture.pitch);
    return true;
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
