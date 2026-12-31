// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The pages for pictures, fonts and sounds.

#include "audio/decode.h"
#include "common/stream.h"
#include "common/system.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::tgb {

namespace {

std::string placeInList(size_t current, const std::vector<std::string> &files) {
    return std::to_string(current + 1) + "/" + std::to_string(files.size()) + "  " + files[current];
}

// Squares of two greys, as pictures can be see-through.
Color backgroundAt(int x, int y) {
    constexpr int kSquare = 8;
    return (x / kSquare + y / kSquare) % 2 ? Color{70, 70, 70} : Color{100, 100, 100};
}

// How much of a pixel a letter covers.
int coverage(const image::Image &picture, int x, int y) {
    return picture.pixel(x, y)[0];
}

void drawLetter(Surface &screen, const Font &font, const Font::Letter &letter, int x, int foot) {
    const image::Image &picture = font.pictures[size_t(letter.picture)];
    for (int row = 0; row < letter.height; row++)
        for (int column = 0; column < letter.width; column++) {
            const auto level = uint8_t(coverage(picture, letter.x + column, letter.y + row));
            if (level)
                fillRect(screen, x + letter.across + column, foot - letter.up + row, 1, 1, {level, level, level});
        }
}

} // namespace

PicturePage::PicturePage(const GameData &game) : _game(game), _files(game.files({".xpng", ".png"})) {
}

void PicturePage::select(size_t index) {
    _current = index;
    _error.clear();
    _picture = {};
    std::vector<uint8_t> file;
    if (!readFile(_game.folder / _files[index], file))
        _error = "can't be read";
    else if (Error err = decodePicture(std::move(file), _game.key, _picture))
        _error = err.message;
}

void PicturePage::draw(Surface &screen) {
    const std::string size = std::to_string(_picture.w) + "x" + std::to_string(_picture.h);
    drawHeading(screen, placeInList(_current, _files) + (_error.empty() ? "  " + size : ": " + _error));
    if (_picture.w > 0 && _picture.h > 0) {
        const int room = screen.h - 2 * kHeadingHeight;
        const double scale = std::min({1.0, double(screen.w) / _picture.w, double(room) / _picture.h});
        const int width = std::max(1, int(_picture.w * scale));
        const int height = std::max(1, int(_picture.h * scale));
        const int left = (screen.w - width) / 2;
        const int top = kHeadingHeight + (room - height) / 2;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                const uint8_t *from = _picture.pixel(int(x / scale), int(y / scale));
                const Color under = backgroundAt(x, y);
                const auto blend = [&](int over, int below) {
                    return uint8_t((over * from[3] + below * (255 - from[3]) + 127) / 255);
                };
                fillRect(screen, left + x, top + y, 1, 1,
                         {blend(from[0], under.r), blend(from[1], under.g), blend(from[2], under.b)});
            }
    }
    drawKeys(screen, "Left/Right: picture  PageUp/PageDown: ten");
}

FontPage::FontPage(const GameData &game) : _game(game), _files(game.files({".uft"})) {
}

void FontPage::select(size_t index) {
    _current = index;
    _error.clear();
    std::vector<uint8_t> file;
    if (!readFile(_game.folder / _files[index], file))
        _error = "can't be read";
    else if (Error err = _font.read(file))
        _error = err.message;
}

void FontPage::draw(Surface &screen) {
    const auto letters = size_t(std::count_if(_font.map.begin(), _font.map.end(), [](int32_t n) { return n >= 0; }));
    const std::string about = "  " + std::to_string(letters) + " letters, a line " + std::to_string(_font.lineHeight) +
                              " high, " + std::to_string(_font.foot) + " above the foot";
    drawHeading(screen, placeInList(_current, _files) + (_error.empty() ? about : ": " + _error));
    constexpr int kMargin = 8;
    constexpr int kSmallest = 44; // room for a letter's number under it
    const int wide = std::max(_font.lineHeight + kMargin, kSmallest);
    const int high = _font.lineHeight + font::kLineHeight + kMargin;
    int x = kMargin;
    int y = kHeadingHeight + kMargin;
    for (size_t n = 0; n < _font.map.size(); n++) {
        const uint32_t character = _font.firstCharacter + uint32_t(n);
        const Font::Letter *letter = _font.letter(character);
        if (!letter)
            continue;
        fillRect(screen, x, y + _font.foot, std::max(1, letter->advance), 1, {60, 60, 120});
        drawLetter(screen, _font, *letter, x, y + _font.foot);
        font::drawText(screen, x, y + _font.lineHeight + 2, std::to_string(character), {120, 120, 120});
        x += wide;
        if (x + wide > screen.w) {
            x = kMargin;
            y += high;
        }
    }
    drawKeys(screen, "Left/Right: font");
}

SoundPage::SoundPage(const GameData &game, audio::Mixer *mixer)
    : _game(game), _files(game.files({".ogg", ".wav"})), _mixer(mixer) {
}

void SoundPage::select(size_t index) {
    leave();
    _current = index;
    _error.clear();
    auto sound = std::make_shared<audio::Sound>();
    std::vector<uint8_t> file;
    if (!readFile(_game.folder / _files[index], file))
        _error = "can't be read";
    else if (Error err = audio::decodeSound(file, *sound))
        _error = err.message;
    _sound = _error.empty() ? std::move(sound) : nullptr;
}

void SoundPage::handleKey(uint32_t key) {
    if (key != key::kSpace || !_mixer)
        return;
    const bool playing = _playing != audio::kNoSound && _mixer->isPlaying(_playing);
    leave();
    if (!playing && _sound)
        _playing = _mixer->play(_sound, audio::SoundType::kEffects);
}

void SoundPage::leave() {
    if (_mixer && _playing != audio::kNoSound)
        _mixer->stop(_playing);
    _playing = audio::kNoSound;
}

void SoundPage::draw(Surface &screen) {
    if (!_sound) {
        drawHeading(screen, placeInList(_current, _files) + ": " + _error);
    } else {
        const size_t frames = _sound->frames();
        drawHeading(screen, placeInList(_current, _files) + "  " + std::to_string(_sound->rate) + " Hz, " +
                                (_sound->channels == 2 ? "stereo" : "mono") + ", " +
                                std::to_string(_sound->rate ? frames * 1000 / size_t(_sound->rate) : 0) + " ms");
        const int height = (screen.h - 2 * kHeadingHeight) / std::max(1, _sound->channels);
        for (int channel = 0; channel < _sound->channels; channel++) {
            const int middle = kHeadingHeight + height * channel + height / 2;
            fillRect(screen, 0, middle, screen.w, 1, {60, 60, 60});
            for (int x = 0; x < screen.w; x++) {
                const size_t from = frames * size_t(x) / size_t(screen.w);
                const size_t to = std::min(frames, std::max(from + 1, frames * size_t(x + 1) / size_t(screen.w)));
                int loudest = 0;
                for (size_t n = from; n < to; n++)
                    loudest = std::max(loudest,
                                       std::abs(int(_sound->samples[n * size_t(_sound->channels) + size_t(channel)])));
                const int reach = loudest * (height / 2 - 4) / 32768;
                fillRect(screen, x, middle - reach, 1, 2 * reach + 1, {90, 170, 120});
            }
        }
    }
    drawKeys(screen, _mixer ? "Left/Right: sound  Space: play, stop" : "Left/Right: sound  (no audio device)");
}

} // namespace reluva::tgb
