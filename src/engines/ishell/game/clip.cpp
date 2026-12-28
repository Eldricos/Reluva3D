// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/game/clip.h"

#include "audio/aiff.h"
#include "common/bytes.h"
#include "common/stream.h"

#include <array>
#include <fstream>
#include <string_view>

namespace reluva::ishell {

Error Clip::open(const std::filesystem::path &file) {
    // By what it is, not its name: one of The Crystal Key's sounds is a movie named as an AIFF file.
    std::array<char, 4> tag{};
    std::ifstream in(file, std::ios::binary);
    if (!in.read(tag.data(), tag.size()))
        return Error::fail(file.filename().string() + " can't be read");
    if (std::string_view(tag.data(), tag.size()) == "FORM") {
        std::vector<uint8_t> data;
        auto sound = std::make_shared<audio::Sound>();
        if (!readFile(file, data))
            return Error::fail(file.filename().string() + " can't be read");
        if (Error err = audio::decodeAiff(data, *sound))
            return err;
        _duration = sound->rate ? double(sound->frames()) * 1000 / sound->rate : 0;
        _sound = std::move(sound);
        return Error::success();
    }
    if (Error err = _movie.open(file))
        return err;
    _duration = _movie.timeScale() ? double(_movie.duration()) * 1000 / _movie.timeScale() : 0;
    _video = _movie.first(tagBE('v', 'i', 'd', 'e'));
    if (_video) {
        _width = _video->width;
        _height = _video->height;
    }
    if (const quicktime::Track *track = _movie.first(tagBE('s', 'o', 'u', 'n'))) {
        auto sound = std::make_shared<audio::Sound>();
        if (Error err = _movie.readSound(*track, *sound))
            return err;
        if (sound->frames())
            _sound = std::move(sound);
    }
    return Error::success();
}

int Clip::frameAt(double ms) const {
    if (!_video || _video->samples.empty())
        return -1;
    // At its very end a movie stays on its last frame.
    const uint64_t length = _movie.duration();
    uint64_t time = uint64_t(std::max(ms, 0.0) * _movie.timeScale() / 1000);
    if (length)
        time = std::min(time, length - 1);
    const int64_t at = _movie.trackTime(*_video, time);
    return at < 0 ? -1 : _video->sampleAt(at);
}

const Surface *Clip::picture(int frame) {
    if (!_video || frame < 0 || size_t(frame) >= _video->samples.size())
        return nullptr;
    if (frame != _decoded || !_decoder) {
        // On from the frame decoded last, or from the last key frame before this one if that's nearer or it's behind.
        int from = frame;
        while (from > 0 && !_video->samples[size_t(from)].key)
            from--;
        if (_decoder && _decoded >= from && _decoded < frame)
            from = _decoded + 1;
        std::vector<uint8_t> data;
        for (int n = from; n <= frame; n++) {
            const quicktime::Sample &sample = _video->samples[size_t(n)];
            if (!_decoder || sample.description != _decoderDescription) {
                quicktime::ImageDescription description;
                if (size_t(sample.description) >= _video->descriptions.size())
                    return nullptr;
                const std::vector<uint8_t> &bytes = _video->descriptions[size_t(sample.description)];
                if (!description.parse(bytes.data(), bytes.size()))
                    return nullptr;
                _decoder = quicktime::PictureDecoder::create(description);
                _decoderDescription = sample.description;
                if (!_decoder)
                    return nullptr;
            }
            if (_movie.read(sample, data) || !_decoder->decode(data.data(), uint32_t(data.size())))
                return nullptr;
        }
        _decoded = frame;
    }
    return &_decoder->surface();
}

} // namespace reluva::ishell
