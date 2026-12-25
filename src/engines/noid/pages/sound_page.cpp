// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: the songs on an AdLib, the same tunes as a PC without
// one plays them, and the speaker's effects and laughs.
//   Up/Down: sound   PageUp/PageDown: a kind at a time   Home/End: first/last
//   Space or Enter: play or stop

#include "engines/noid/pages/pages.h"

#include "common/events.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>

namespace reluva::noid {

namespace {

constexpr int kRate = 44100;
constexpr int kRowH = 12;
constexpr int kTop = 4;

double tuneSeconds(const std::vector<audio::SpeakerNote> &notes) {
    double ticks = 0;
    for (const audio::SpeakerNote &note : notes)
        ticks += note.ticks;
    return ticks / audio::kPcTickRate;
}

// Where a song or tune is heard.
std::string heardOn(int song) {
    if (song == 0)
        return "title, street";
    if (song == kSongs - 1)
        return "last scene";
    if (song == kRoof)
        return "roof";
    return "floors " + std::to_string(song * kStoreys - 2) + " to " + std::to_string(song * kStoreys);
}

class SoundPage : public Page {
public:
    SoundPage(Surface &screen, const GameData &data, audio::Mixer *mixer)
        : _screen(screen), _data(data), _mixer(mixer) {
        for (size_t i = 0; i < data.songs.size(); ++i)
            add(Kind::kSong, i, "Song, AdLib", audio::adLibSongSeconds(data.songs[i]), heardOn(int(i)));
        for (size_t i = 0; i < data.tables.tunes.size(); ++i)
            if (!data.tables.tunes[i].empty())
                add(Kind::kTune, i, "Tune, speaker", tuneSeconds(data.tables.tunes[i]), heardOn(int(i)));
        for (size_t i = 0; i < data.effects.size(); ++i)
            add(Kind::kEffect, i, "Effect, speaker", bitSeconds(data.effects[i]), "SOUNDS.SND");
        for (size_t i = 0; i < data.laughs.size(); ++i)
            add(Kind::kLaugh, i, "Laugh, speaker", bitSeconds(data.laughs[i]), "LAUGH2");
    }

    const char *name() const override { return "Sounds"; }
    void activate(uint64_t) override { draw(); }
    void deactivate() override { stop(); }

    void handleKey(uint32_t key, uint64_t) override {
        const int last = int(_items.size()) - 1;
        const int before = _current;
        switch (key) {
        case key::kDown:
            ++_current;
            break;
        case key::kUp:
            --_current;
            break;
        case key::kPageDown:
            while (_current < last && _items[size_t(_current)].kind == _items[size_t(before)].kind)
                ++_current;
            break;
        case key::kPageUp:
            while (_current > 0 && _items[size_t(_current)].kind == _items[size_t(before)].kind)
                --_current;
            break;
        case key::kHome:
            _current = 0;
            break;
        case key::kEnd:
            _current = last;
            break;
        case key::kSpace:
        case key::kReturn:
            if (playing())
                stop();
            else
                play();
            break;
        default:
            return;
        }
        _current = std::clamp(_current, 0, std::max(0, last));
        if (_current != before)
            stop();
        draw();
    }

    void update(uint64_t) override {
        if (_playing != audio::kNoSound && !playing()) {
            stop();
            draw();
        }
    }

private:
    enum class Kind { kSong, kTune, kEffect, kLaugh };
    struct Item {
        Kind kind;
        size_t index;
        std::string text;
    };

    static double bitSeconds(const SpeakerSound &sound) { return double(sound.size()) * 8 / kSpeakerBitRate; }

    void add(Kind kind, size_t index, const char *what, double seconds, const std::string &where) {
        char text[96];
        std::snprintf(text, sizeof text, "%-16s %2zu   %6.2f s   %s", what, index + 1, seconds, where.c_str());
        _items.push_back({kind, index, text});
    }

    bool playing() const { return _mixer && _playing != audio::kNoSound && _mixer->isPlaying(_playing); }

    void play() {
        stop();
        if (!_mixer || _items.empty())
            return;
        const Item &item = _items[size_t(_current)];
        switch (item.kind) {
        case Kind::kSong:
            _playing =
                _mixer->play(std::make_shared<audio::AdLibPlayer>(_data.songs[item.index], _data.instruments, kRate),
                             audio::SoundType::kMusic);
            break;
        case Kind::kTune:
            _playing = _mixer->play(std::make_shared<audio::SpeakerTune>(_data.tables.tunes[item.index], kRate),
                                    audio::SoundType::kMusic);
            break;
        case Kind::kEffect:
        case Kind::kLaugh: {
            const SpeakerSound &bits = (item.kind == Kind::kEffect ? _data.effects : _data.laughs)[item.index];
            _playing =
                _mixer->play(std::make_shared<const audio::Sound>(audio::speakerSample(bits, kSpeakerBitRate, kRate)),
                             audio::SoundType::kEffects);
            break;
        }
        }
    }

    void stop() {
        if (_mixer && _playing != audio::kNoSound)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
    }

    void draw() {
        fillRect(_screen, 0, 0, kPageW, kViewH, {24, 24, 32});
        const int shown = (kViewH - 2 * kTop) / kRowH;
        const int first = std::clamp(_current - shown / 2, 0, std::max(0, int(_items.size()) - shown));
        for (int i = 0; i < shown && first + i < int(_items.size()); ++i) {
            const int row = first + i;
            if (row == _current)
                fillRect(_screen, 0, kTop + i * kRowH - 1, kPageW, kRowH, {60, 60, 100});
            font::drawText(_screen, 8, kTop + i * kRowH, _items[size_t(row)].text, {230, 230, 230});
        }
        std::string state =
            "Sound " + std::to_string(_items.empty() ? 0 : _current + 1) + " of " + std::to_string(_items.size());
        if (!_mixer)
            state += ": no sound output";
        else if (playing())
            state += ": playing";
        drawInfo(_screen, state, "Up/Down: sound   PageUp/PageDown: kind   Space: play or stop   Tab: page");
    }

    Surface &_screen;
    const GameData &_data;
    audio::Mixer *_mixer;
    std::vector<Item> _items;
    int _current = 0;
    audio::SoundHandle _playing = audio::kNoSound;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(Surface &screen, const GameData &data, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(screen, data, mixer);
}

} // namespace reluva::noid
