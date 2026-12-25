// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: every sound and tune, and playing them.
//   Up/Down: previous/next   Page Up/Page Down: 20 on   Home/End: first/last
//   Space or Enter: play or stop

#include "engines/carmen/pages/pages.h"

#include "common/events.h"
#include "engines/carmen/audio/tune_player.h"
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

    ~SoundPage() override { takeCardOut(); }
    SoundPage(const SoundPage &) = delete;
    SoundPage &operator=(const SoundPage &) = delete;

    void leave() override {
        stop();
        takeCardOut();
    }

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
            if (playing())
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
        drawInfo(screen,
                 std::to_string(_current + 1) + "/" + std::to_string(_sounds.size()) + "   " +
                     (playing() ? "playing" : _why),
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
            Tune tune;
            if (Error err = readTune(_data.bytes(resource), tune))
                return err.message;
            std::snprintf(about, sizeof about, "tune for a sound card, %.1f s", TunePlayer::length(tune.midi));
        } else {
            return {};
        }
        return about;
    }

    bool playing() const { return (_card && _card->playing()) || (_mixer && _mixer->isPlaying(_playing)); }

    void play() {
        stop();
        if (_sounds.empty())
            return;
        if (!_mixer) {
            _why = "no sound output";
            return;
        }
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
            sound->rate = soundBlasterRate(sound->rate);
            repeats = digitised.repeats;
        } else {
            playTune(resource);
            return;
        }
        if (!sound->rate)
            _why = "not played: the game gives it one of four rates as it plays it";
        else
            _playing = _mixer->play(sound, audio::SoundType::kEffects, audio::kMaxVolume, 0, repeats);
    }

    void playTune(const Resource &resource) {
        Tune tune;
        AdLib::Instruments instruments{};
        if (readTune(_data.bytes(resource), tune) ||
            readFmInstruments(_data.file(DataFile::kInterface).get(kFmInstruments), instruments))
            return;
        if (!_card) {
            _card = std::make_shared<FMCard>(instruments, _mixer->outputRate());
            _cardPlaying = _mixer->playOutput(_card, audio::SoundType::kMusic);
        }
        _card->play(tune.midi, tune.repeats);
    }

    void takeCardOut() {
        if (_card)
            _mixer->stop(_cardPlaying);
        _card.reset();
    }

    void stop() {
        if (_card)
            _card->stop();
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
    std::shared_ptr<FMCard> _card; // for the tunes, once one has been played
    audio::SoundHandle _cardPlaying = audio::kNoSound;
    std::string _why; // it isn't playing, if it was asked to
};

} // namespace

std::unique_ptr<Page> makeSoundPage(const GameData &data, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(data, mixer);
}

} // namespace reluva::carmen
