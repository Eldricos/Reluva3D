// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Commander Keen engine's data viewer, in reluva-viewer: a page for
// each kind of thing in an episode's files. Tab: next page; Left/Right,
// PageUp/PageDown, Home/End: which thing; A, D, W, S: move over it; +, -:
// its size; N: the numbers over it, on or off; Space: play again; Esc:
// leave.

#include "engines/viewer.h"

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/keen/pages/items.h"
#include "engines/keen/releases.h"
#include "graphics/font.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

namespace reluva {

namespace {

using keen::Item;
using keen::ItemList;
using keen::Shown;

constexpr int kWidth = 800;
constexpr int kHeight = 600;
constexpr int kBar = 16; // the heading's height, and the keys'
constexpr int kRoom = kHeight - 2 * kBar;
constexpr int kMostScale = 16;
constexpr int kStep = 32; // of the picture's own pixels, at each press
constexpr Color kGround = {40, 40, 56};
constexpr Color kLabel = {255, 255, 85};

class KeenViewer : public Engine {
public:
    KeenViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return err;
        int episode = 0;
        const auto &games = keen::games();
        for (size_t i = 0; i < games.size(); ++i)
            if (_target.gameId == games[i].id)
                episode = int(i) + 1;
        if (Error err = keen::listItems(_target.path, episode, _lists))
            return err;
        _at.assign(_lists.size(), 0);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        _mixer = heard ? &mixer : nullptr;
        _sys.setWindowTitle("Reluva - Commander Keen Data");
        show();
        if (heard)
            _sys.stopAudio();
        _mixer = nullptr;
        return Error::success();
    }

private:
    const Item &item() const { return _lists[_page].items[_at[_page]]; }

    void show() {
        select();
        _screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                    return;
                if (ev.type == EventType::kKeyDown)
                    press(ev.key);
            }
            draw();
            _sys.updateScreen(_screen);
            _sys.delayMillis(10);
        }
    }

    void press(uint32_t key) {
        size_t &at = _at[_page];
        const size_t count = _lists[_page].items.size();
        constexpr size_t kJump = 10;
        const size_t before = at;
        switch (key) {
        case key::kTab:
            _page = (_page + 1) % _lists.size();
            select();
            return;
        case key::kRight:
            at = (at + 1) % count;
            break;
        case key::kLeft:
            at = (at + count - 1) % count;
            break;
        case key::kPageDown:
            at = std::min(at + kJump, count - 1);
            break;
        case key::kPageUp:
            at -= std::min(at, kJump);
            break;
        case key::kHome:
            at = 0;
            break;
        case key::kEnd:
            at = count - 1;
            break;
        case key::kSpace:
            play();
            break;
        case 'n':
            _labels = !_labels;
            break;
        case '+':
        case '=':
            _scale = std::min(_scale + 1, kMostScale);
            break;
        case '-':
            _scale = std::max(_scale - 1, 1);
            break;
        case 'a':
            _left -= kStep;
            break;
        case 'd':
            _left += kStep;
            break;
        case 'w':
            _top -= kStep;
            break;
        case 's':
            _top += kStep;
            break;
        default:
            break;
        }
        if (at != before)
            select();
    }

    void select() {
        _shown = item().show ? item().show() : Shown{};
        const keen::Picture &picture = _shown.picture;
        _left = 0;
        _top = 0;
        _scale = 1;
        while (picture.width > 0 && picture.height > 0 && _scale < kMostScale &&
               picture.width * (_scale + 1) <= kWidth && picture.height * (_scale + 1) <= kRoom)
            ++_scale;
        play();
    }

    void play() {
        if (!_mixer)
            return;
        _mixer->stop(_playing);
        _playing = audio::kNoSound;
        if (item().sound)
            _playing = _mixer->play(item().sound(), audio::SoundType::kEffects);
        else if (item().music)
            _playing = _mixer->play(item().music(_sys.audioRate(), 0), audio::SoundType::kMusic);
    }

    void draw() {
        for (size_t i = 0; i < _screen.pixels.size(); i += 4) {
            _screen.pixels[i] = kGround.r;
            _screen.pixels[i + 1] = kGround.g;
            _screen.pixels[i + 2] = kGround.b;
            _screen.pixels[i + 3] = 255;
        }
        drawShown();
        for (const int top : {0, kHeight - kBar})
            std::fill_n(_screen.row(top), size_t(kBar) * size_t(_screen.pitch), uint8_t(0));
        const ItemList &list = _lists[_page];
        std::string heading = list.name + " " + std::to_string(_at[_page] + 1) + "/" +
                              std::to_string(list.items.size()) + "  " + item().name;
        if (!item().detail.empty())
            heading += "  " + item().detail;
        font::drawText(_screen, 4, 4, heading, {230, 230, 230});
        font::drawText(_screen, 4, kHeight - 12,
                       item().show ? "Left/Right: item  Tab: next page  A/D/W/S: move  +/-: size  N: numbers"
                                   : "Left/Right: item  Tab: next page  Space: play again",
                       {150, 150, 170});
    }

    void drawShown() {
        const keen::Picture &picture = _shown.picture;
        if (picture.pixels.empty())
            return;
        const int wide = kWidth / _scale;
        const int high = kRoom / _scale;
        _left = std::clamp(_left, 0, std::max(0, picture.width - wide));
        _top = std::clamp(_top, 0, std::max(0, picture.height - high));
        const int x0 = std::max(0, (kWidth - picture.width * _scale) / 2);
        const int y0 = kBar + std::max(0, (kRoom - picture.height * _scale) / 2);
        const int width = std::min(kWidth - x0, (picture.width - _left) * _scale);
        const int height = std::min(kBar + kRoom - y0, (picture.height - _top) * _scale);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                const uint8_t pixel = picture.at(_left + x / _scale, _top + y / _scale);
                if (pixel & keen::kClear)
                    continue;
                const Color color = ega::standardColors()[pixel];
                uint8_t *to = _screen.row(y0 + y) + ptrdiff_t(x0 + x) * 4;
                to[0] = color.r;
                to[1] = color.g;
                to[2] = color.b;
            }
        if (!_labels)
            return;
        for (const Shown::Label &label : _shown.labels) {
            const int x = x0 + (label.x - _left) * _scale;
            const int y = y0 + (label.y - _top) * _scale;
            if (x >= 0 && x < kWidth && y >= kBar && y < kBar + kRoom)
                font::drawText(_screen, x, y, label.text, kLabel);
        }
    }

    System &_sys;
    GameTarget _target;
    std::vector<ItemList> _lists;
    size_t _page = 0;
    std::vector<size_t> _at; // which item each page is at
    audio::Mixer *_mixer = nullptr;
    audio::SoundHandle _playing = audio::kNoSound;
    Surface _screen;
    Shown _shown;
    int _scale = 1; // screen pixels to one of the picture's
    int _left = 0;  // the part of the picture that's at the top left
    int _top = 0;
    bool _labels = true;
};

class KeenMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "keen"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<KeenViewer>(system, target);
    }
};

} // namespace

const MetaViewer &keenMetaViewer() {
    static const KeenMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
