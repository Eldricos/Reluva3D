// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: the music, the effects and the voices, played.
//   Up/Down: previous/next sound   PageUp/PageDown: 20 at a time
//   Home/End: first/last   Left/Right: the other files
//   Space or Enter: play or stop

#include "engines/terraglyph/pages/pages.h"

#include "common/events.h"

#include <algorithm>
#include <cstdio>

namespace reluva::terraglyph {

namespace {

class SoundPage : public Page {
public:
    SoundPage(Surface &screen, GameData &data, audio::Mixer *mixer) : _screen(screen), _data(data), _mixer(mixer) {}

    const char *name() const override { return "Sounds"; }

    size_t count() const override {
        size_t n = 0;
        for (const GameData::Sounds &s : _data.sounds())
            n += s.file.entries().size();
        return n;
    }

    void activate(uint64_t) override { draw(); }
    void deactivate() override { stop(); }

    void handleKey(uint32_t key, uint64_t) override {
        const auto &files = _data.sounds();
        const int n = int(files[size_t(_file)].file.entries().size());
        switch (key) {
        case key::kDown:
            _entry = std::min(n - 1, _entry + 1);
            break;
        case key::kUp:
            _entry = std::max(0, _entry - 1);
            break;
        case key::kPageDown:
            _entry = std::min(n - 1, _entry + 20);
            break;
        case key::kPageUp:
            _entry = std::max(0, _entry - 20);
            break;
        case key::kHome:
            _entry = 0;
            break;
        case key::kEnd:
            _entry = n - 1;
            break;
        case key::kRight:
        case key::kLeft:
            stop();
            _file = (_file + (key == key::kRight ? 1 : int(files.size()) - 1)) % int(files.size());
            _entry = 0;
            break;
        case key::kSpace:
        case key::kReturn:
            if (_mixer && _playing != audio::kNoSound && _mixer->isPlaying(_playing))
                stop();
            else
                play();
            break;
        default:
            return;
        }
        draw();
    }

    void update(uint64_t) override {
        // The line under the list says whether it plays; redrawn when it stops.
        if (_playing != audio::kNoSound && _mixer && !_mixer->isPlaying(_playing)) {
            _playing = audio::kNoSound;
            draw();
        }
    }

    std::string title() const override { return _title; }

private:
    void play() {
        stop();
        auto sound = std::make_shared<audio::Sound>();
        const SoundFile &file = _data.sounds()[size_t(_file)].file;
        if (Error err = file.readSound(size_t(_entry), SoundSamples::kWritten, *sound)) {
            _status = err.message;
            return;
        }
        SoundHeader h;
        if (!file.readHeader(size_t(_entry), h) && h.loops)
            sound->loopEnd = sound->frames();
        _status.clear();
        if (_mixer)
            _playing = _mixer->play(sound, _file == 0   ? audio::SoundType::kMusic
                                           : _file == 1 ? audio::SoundType::kEffects
                                                        : audio::SoundType::kSpeech);
    }

    void stop() {
        if (_mixer && _playing != audio::kNoSound)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
    }

    void draw() {
        const GameData::Sounds &f = _data.sounds()[size_t(_file)];
        std::vector<std::string> rows;
        for (size_t i = 0; i < f.file.entries().size(); i++)
            rows.push_back(std::to_string(i) + "  " + f.file.entries()[i].name);
        drawList(_screen, rows, _entry);
        const std::string &entryName = f.file.entries()[size_t(_entry)].name;
        _title = "Phantom of the Knight sounds: " + f.name + " " + entryName;
        SoundHeader h;
        std::string detail;
        if (Error err = f.file.readHeader(size_t(_entry), h)) {
            detail = err.message;
        } else {
            char buf[200];
            const double seconds = double(h.bytes) / (2.0 * h.channels * h.rate);
            std::snprintf(buf, sizeof buf, "%.2f s, %u a second, %s, volume %u%s", seconds, h.rate,
                          h.channels == 2 ? "stereo" : "mono", h.volume, h.loops ? ", loops" : "");
            detail = buf;
            if (!h.lips.empty())
                detail += ", " + std::to_string(h.lips.size()) + " lips at " + std::to_string(h.lipRate) + " a second";
        }
        if (!_status.empty())
            detail = _status;
        else if (!_mixer)
            detail += "   (no sound out)";
        else if (_playing != audio::kNoSound)
            detail += "   playing";
        drawInfo(_screen,
                 "#" + std::to_string(_entry) + " " + entryName + "   " + std::to_string(_entry + 1) + "/" +
                     std::to_string(f.file.entries().size()) + " in " + f.name,
                 detail);
    }

    Surface &_screen;
    GameData &_data;
    audio::Mixer *_mixer;
    int _file = 0;
    int _entry = 0;
    audio::SoundHandle _playing = audio::kNoSound;
    std::string _status;
    std::string _title;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(Surface &screen, GameData &data, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(screen, data, mixer);
}

} // namespace reluva::terraglyph
