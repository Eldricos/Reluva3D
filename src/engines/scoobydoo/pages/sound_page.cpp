// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: every sound of HD.MMA and the CD's Mummy.MMA, with a
// line's lips drawn under the list.
//   Up/Down: previous/next   PageUp/PageDown: a page at a time   Home/End: first/last
//   Space or Enter: play or stop   A: play each as it's chosen

#include "engines/scoobydoo/pages/pages.h"

#include "common/events.h"

#include <algorithm>
#include <cstdio>

namespace reluva::scoobydoo {

namespace {

constexpr int kLipsH = 90; // the lips' graph, at the bottom of the picture's place
constexpr int kPageRows = 30;
constexpr uint32_t kLipsStep = 40; // a lip shape for each 40 ms (formats/mmfw.md, the sounds' entries)

struct Item {
    size_t file = 0;
    size_t sound = 0;
};

const char *codecName(SoundCodec codec) {
    switch (codec) {
    case SoundCodec::kBytes:
        return "SoundBytes";
    case SoundCodec::kEpac:
        return "EPAC";
    }
    return "codec ?";
}

class SoundPage : public Page {
public:
    SoundPage(Surface &screen, GameData &data, audio::Mixer *mixer) : _screen(screen), _data(data), _mixer(mixer) {
        const auto &files = _data.soundFiles();
        for (size_t f = 0; f < files.size(); ++f)
            for (size_t i = 0; i < files[f].file.sounds().size(); ++i) {
                const SoundInfo &info = files[f].file.sounds()[i];
                char row[160];
                std::snprintf(row, sizeof row, "%-14s #%-5zu %-36s %6.2f s  %s%s", files[f].name.c_str(), i,
                              files[f].file.resources().entries()[i].name.c_str(), info.milliseconds() / 1000.0,
                              codecName(info.codec()), info.channels() == 2 ? ", stereo" : "");
                _rows.emplace_back(row);
                _items.push_back({f, i});
            }
    }

    const char *name() const override { return "sounds"; }
    size_t count() const override { return _items.size(); }

    void activate(uint64_t nowMs) override {
        select();
        draw(nowMs);
    }

    void deactivate() override { stop(); }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int n = int(_items.size());
        const int before = _current;
        switch (key) {
        case key::kDown:
            _current = std::min(n - 1, _current + 1);
            break;
        case key::kUp:
            _current = std::max(0, _current - 1);
            break;
        case key::kPageDown:
            _current = std::min(n - 1, _current + kPageRows);
            break;
        case key::kPageUp:
            _current = std::max(0, _current - kPageRows);
            break;
        case key::kHome:
            _current = 0;
            break;
        case key::kEnd:
            _current = n - 1;
            break;
        case key::kSpace:
        case key::kReturn:
            if (playing())
                stop();
            else
                play(nowMs);
            break;
        case 'a':
            _autoPlay = !_autoPlay;
            break;
        default:
            return;
        }
        if (_current != before) {
            stop();
            select();
            if (_autoPlay)
                play(nowMs);
        }
        draw(nowMs);
    }

    void update(uint64_t nowMs) override {
        // The position moves along the lips while it plays.
        if (_started && nowMs - _drawn >= 40)
            draw(nowMs);
    }

    std::string title() const override {
        const Item &it = _items[size_t(_current)];
        return "Jinx at the Sphinx sounds: " + _data.soundFiles()[it.file].file.resources().entries()[it.sound].name;
    }

private:
    ResourceRef ref() const {
        const Item &it = _items[size_t(_current)];
        return {uint16_t(it.sound), _data.soundFiles()[it.file].file.fileNumber()};
    }

    void select() {
        _lips.clear();
        _info.clear();
        if (_items.empty())
            return;
        const Item &it = _items[size_t(_current)];
        SoundEntry entry;
        if (Error e = _data.soundFiles()[it.file].file.readEntry(it.sound, entry))
            _info = e.message;
        else
            _lips = std::move(entry.lips);
    }

    bool playing() const { return _started && (!_mixer || _mixer->isPlaying(_playing)); }

    void play(uint64_t nowMs) {
        stop();
        auto sound = std::make_shared<audio::Sound>();
        if (Error e = _data.decodeSound(ref(), *sound)) {
            _info = e.message;
            return;
        }
        _length = uint32_t(sound->frames() * 1000 / size_t(std::max(1, sound->rate)));
        _start = nowMs;
        _started = true;
        _info.clear();
        if (_mixer)
            _playing = _mixer->play(sound, audio::SoundType::kSpeech);
        else
            _info = "no sound output";
    }

    void stop() {
        if (_mixer && _playing != audio::kNoSound)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
        _started = false;
    }

    void draw(uint64_t nowMs) {
        _drawn = nowMs;
        if (_items.empty()) {
            fillRect(_screen, 0, 0, kPageW, kPictureH, {24, 24, 32});
            drawInfo(_screen, "No sounds", _data.soundsError().message);
            return;
        }
        drawList(_screen, _rows, _current, kPictureH - kLipsH);
        const int top = kPictureH - kLipsH;
        fillRect(_screen, 0, top, kPageW, kLipsH, {12, 12, 18});
        uint32_t into = 0;
        if (_started) {
            into = uint32_t(nowMs - _start);
            if (into >= _length)
                _started = _mixer && _mixer->isPlaying(_playing);
        }
        if (!_lips.empty()) {
            const int most = std::max<int>(1, *std::max_element(_lips.begin(), _lips.end()));
            const int barW = std::max(1, kPageW / int(_lips.size()));
            const int shown = std::min(int(_lips.size()), kPageW / barW);
            for (int i = 0; i < shown; ++i) {
                const int h = _lips[size_t(i)] * (kLipsH - 8) / most;
                const bool heard = _started && uint32_t(i) * kLipsStep <= into;
                fillRect(_screen, i * barW, kPictureH - 4 - h, std::max(1, barW - 1), h,
                         heard ? Color{240, 200, 90} : Color{110, 140, 200});
            }
        }
        std::string state = _info;
        if (_started) {
            char buf[48];
            std::snprintf(buf, sizeof buf, "playing %.1f s", into / 1000.0);
            state = state.empty() ? buf : state + "   " + buf;
        }
        if (_autoPlay)
            state += "   [plays each]";
        drawInfo(_screen,
                 std::to_string(_current + 1) + "/" + std::to_string(_items.size()) + "   " +
                     std::to_string(_lips.size()) + " lip shapes",
                 state);
    }

    Surface &_screen;
    GameData &_data;
    audio::Mixer *_mixer;
    std::vector<std::string> _rows;
    std::vector<Item> _items;
    int _current = 0;
    bool _autoPlay = false;
    std::vector<uint8_t> _lips;
    std::string _info;
    audio::SoundHandle _playing = audio::kNoSound;
    bool _started = false;
    uint64_t _start = 0;
    uint32_t _length = 0; // in milliseconds
    uint64_t _drawn = 0;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(Surface &screen, GameData &data, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(screen, data, mixer);
}

} // namespace reluva::scoobydoo
