// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: every sound and tune, and playing them.
//   Up/Down: previous/next   Page Up/Page Down: 20 on   Home/End: first/last
//   Space or Enter: play or stop

#include "engines/carmen/pages/pages.h"

#include "common/events.h"
#include "engines/carmen/formats/sound.h"

#include <algorithm>
#include <cstdio>

namespace reluva::carmen {

namespace {

constexpr int kRate = 44100;
constexpr int kPageStep = 20;

class SoundPage : public Page {
public:
    SoundPage(const GameData &data, audio::Mixer *mixer) : _data(data), _mixer(mixer) {
        std::vector<std::string> rows;
        for (const Resource &resource : data.resources()) {
            const std::string about = describe(resource);
            if (about.empty())
                continue;
            char row[160];
            std::snprintf(row, sizeof row, "%-13s %5u  %s", dataFileName(resource.file), unsigned(resource.id),
                          about.c_str());
            rows.emplace_back(row);
            _sounds.push_back(resource);
        }
        _list.show(std::move(rows));
    }

    const char *name() const override { return "Sounds"; }

    void leave() override { stop(); }

    void handleKey(uint32_t key) override {
        const int before = _current;
        switch (key) {
        case key::kUp:
            --_current;
            break;
        case key::kDown:
            ++_current;
            break;
        case key::kPageUp:
            _current -= kPageStep;
            break;
        case key::kPageDown:
            _current += kPageStep;
            break;
        case key::kHome:
            _current = 0;
            break;
        case key::kEnd:
            _current = int(_sounds.size()) - 1;
            break;
        case key::kSpace:
        case key::kReturn:
            if (_mixer && _mixer->isPlaying(_playing))
                stop();
            else
                play();
            return;
        default:
            return;
        }
        _current = std::clamp(_current, 0, std::max(0, int(_sounds.size()) - 1));
        if (_current != before)
            stop();
    }

    void draw(Surface &screen) override {
        fillRect(screen, {0, 0, kPageW, kViewH}, {24, 24, 32});
        _list.draw(screen, _current);
        const bool playing = _mixer && _mixer->isPlaying(_playing);
        drawInfo(screen,
                 std::to_string(_current + 1) + "/" + std::to_string(_sounds.size()) + "   " +
                     (playing ? "playing" : _why),
                 "Up/Down: sound   Space: play or stop   Tab: next page");
    }

private:
    // What a sound is, or nothing for another kind of resource.
    std::string describe(const Resource &resource) const {
        char about[96];
        if (resource.kind == ResourceKind::kSpeakerSound) {
            SpeakerSound sound;
            if (Error err = readSpeakerSound(_data.bytes(resource), sound))
                return err.message;
            std::snprintf(about, sizeof about, "PC speaker, %zu notes%s", sound.notes.size(),
                          sound.repeats ? ", repeats" : "");
        } else if (resource.kind == ResourceKind::kDigitisedSound) {
            DigitisedSound sound;
            if (Error err = readDigitisedSound(_data.bytes(resource), sound))
                return err.message;
            std::snprintf(about, sizeof about, "digitised, %d Hz%s", sound.sound.rate,
                          sound.repeats ? ", repeats" : "");
        } else if (resource.kind == ResourceKind::kTune) {
            audio::MidiFile tune;
            if (Error err = readTune(_data.bytes(resource), tune))
                return err.message;
            std::snprintf(about, sizeof about, "tune for a sound card, %.1f s", tune.seconds);
        } else {
            return {};
        }
        return about;
    }

    void play() {
        stop();
        if (_sounds.empty())
            return;
        const Resource &resource = _sounds[size_t(_current)];
        auto sound = std::make_shared<audio::Sound>();
        bool repeats = false;
        if (resource.kind == ResourceKind::kSpeakerSound) {
            SpeakerSound speaker;
            if (!readSpeakerSound(_data.bytes(resource), speaker))
                *sound = playOnSpeaker(speaker, kRate);
            repeats = speaker.repeats;
        } else if (resource.kind == ResourceKind::kDigitisedSound) {
            DigitisedSound digitised;
            if (!readDigitisedSound(_data.bytes(resource), digitised))
                *sound = std::move(digitised.sound);
            repeats = digitised.repeats;
        } else {
            // On General MIDI's instruments it would be another tune.
            _why = "not played yet: it needs the game's own instruments";
            return;
        }
        if (!sound->rate)
            _why = "not played: it doesn't say its rate";
        else if (!_mixer)
            _why = "no sound output";
        else
            _playing = _mixer->play(sound, audio::SoundType::kEffects, audio::kMaxVolume, 0, repeats);
    }

    void stop() {
        if (_mixer && _playing != audio::kNoSound)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
        _why.clear();
    }

    const GameData &_data;
    audio::Mixer *_mixer;
    TextPanel _list{{8, 8, kPageW - 8, kViewH - 4}};
    std::vector<Resource> _sounds;
    int _current = 0;
    audio::SoundHandle _playing = audio::kNoSound;
    std::string _why; // it isn't playing, if it was asked to
};

} // namespace

std::unique_ptr<Page> makeSoundPage(const GameData &data, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(data, mixer);
}

} // namespace reluva::carmen
