// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/pages/viewers.h"

#include "common/fs.h"
#include "common/stream.h"
#include "image/image.h"
#include "video/pict.h"

#include <algorithm>
#include <set>
#include <system_error>

namespace reluva::ishell {

namespace {

const std::set<std::string> kPictures = {".pct", ".pict", ".pic", ".jpg"};
const std::set<std::string> kClips = {".mov", ".smov", ".aif", ".aiff"};

std::string extension(const std::filesystem::path &file) {
    return fs::toLower(file.extension().string());
}

} // namespace

MediaPage::MediaPage(const std::filesystem::path &content, audio::Mixer *mixer) : _folder(content), _mixer(mixer) {
    std::error_code ec;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(content, ec))
        if (kPictures.count(extension(entry.path())) || kClips.count(extension(entry.path())))
            _files.push_back(entry.path());
    std::sort(_files.begin(), _files.end());
}

void MediaPage::select(size_t index) {
    leave();
    _current = index;
    _error.clear();
    _clip.reset();
    _picture = {};
    const std::filesystem::path &file = _files[index];
    if (kClips.count(extension(file))) {
        _clip = std::make_unique<Clip>();
        if (Error err = _clip->open(file)) {
            _error = err.message;
            _clip.reset();
        }
        _begin = true;
        return;
    }
    std::vector<uint8_t> data;
    image::Image image;
    if (!readFile(file, data)) {
        _error = "can't be read";
    } else if (Error err = pict::isPict(data) ? pict::decode(data, image) : image::decode(data, image)) {
        _error = err.message;
    } else {
        _picture.create(image.w, image.h, PixelFormat::kRGBA32);
        for (int y = 0; y < image.h; y++)
            std::copy_n(image.pixel(0, y), size_t(image.w) * 4, _picture.row(y));
    }
}

void MediaPage::handleKey(uint32_t key) {
    if (key == key::kSpace)
        _begin = true;
}

void MediaPage::leave() {
    if (_mixer && _playing != audio::kNoSound)
        _mixer->stop(_playing);
    _playing = audio::kNoSound;
}

void MediaPage::draw(Surface &screen, uint64_t now) {
    if (_begin) {
        leave();
        _began = now;
        if (_mixer && _clip && _clip->sound())
            _playing = _mixer->play(_clip->sound(), audio::SoundType::kEffects);
        _begin = false;
    }
    std::string heading = std::to_string(_current + 1) + "/" + std::to_string(count()) + "  " +
                          _files[_current].lexically_relative(_folder).generic_string();
    if (!_error.empty()) {
        heading += ": " + _error;
    } else if (_clip) {
        const double at = std::min(double(now - _began), _clip->duration());
        if (const Surface *frame = _clip->picture(_clip->frameAt(at)))
            drawPicture(screen, *frame);
        heading += "  " + std::to_string(int(at)) + " of " + std::to_string(int(_clip->duration())) + " ms" +
                   (_clip->sound() ? ", with sound" : "");
    } else {
        drawPicture(screen, _picture);
        heading += "  " + std::to_string(_picture.w) + "x" + std::to_string(_picture.h);
    }
    drawHeading(screen, heading);
    drawKeys(screen, "Left/Right: file  Space: play again");
}

} // namespace reluva::ishell
