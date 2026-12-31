// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: classic.ds's sounds, and the voices and music in the Wav folders.
//   Up/Down: previous/next   PageUp/PageDown: a page at a time   Home/End: first/last
//   Space or Enter: play or stop   A: play each as it's chosen

#include "engines/hasbroclassic/pages/pages.h"

#include "common/events.h"
#include "common/text.h"

namespace reluva::hasbroclassic {

namespace {

constexpr int kPageRows = 40;

class SoundPage : public Page {
public:
    SoundPage(Surface &screen, GameFiles &files, audio::Mixer *mixer) : _screen(screen), _files(files), _mixer(mixer) {
        for (const GameSound &s : _files.sounds()) {
            const char *where = "in classic.ds";
            if (!s.file.empty())
                where = s.entry < 0 ? "a file classic.ds doesn't name" : "a file";
            else if (_files.soundBank().sounds()[size_t(s.entry)].separate)
                where = "a file that isn't there";
            // From 1, as the menus' and charsound.dat's numbers count them.
            const std::string number = s.entry < 0 ? "" : std::to_string(s.entry + 1);
            _rows.push_back(text::format("%4s  %-28s %s", number.c_str(), s.name.c_str(), where));
        }
    }

    const char *name() const override { return "Sounds"; }
    size_t count() const override { return _rows.size(); }
    void activate(uint64_t) override { draw(); }
    void deactivate() override { stop(); }

    void handleKey(uint32_t key, uint64_t) override {
        const int before = _current;
        if (key == key::kSpace || key == key::kReturn) {
            if (_mixer && _mixer->isPlaying(_playing))
                stop();
            else
                play();
        } else if (key == 'a') {
            _each = !_each;
        } else if (!moveBy(key, key::kUp, key::kDown, kPageRows, int(count()), _current)) {
            return;
        }
        if (_current != before) {
            stop();
            _info.clear();
            if (_each)
                play();
        }
        draw();
    }

    std::string title() const override {
        return "Classic Card Games sounds: " + _files.sounds()[size_t(_current)].name;
    }

private:
    void play() {
        stop();
        auto sound = std::make_shared<audio::Sound>();
        if (Error e = _files.decodeSound(_files.sounds()[size_t(_current)], *sound)) {
            _info = e.message;
            return;
        }
        _info = text::format("%.2f s, %d a second, %s%s", double(sound->frames()) / sound->rate, sound->rate,
                             sound->channels == 2 ? "stereo" : "mono",
                             sound->format == audio::kWaveMSADPCM ? ", ADPCM" : "");
        if (_mixer)
            _playing = _mixer->play(sound, audio::SoundType::kEffects);
    }

    void stop() {
        if (_mixer && _playing != audio::kNoSound)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
    }

    void draw() {
        drawList(_screen, _rows, _current);
        drawInfo(_screen,
                 std::to_string(_current + 1) + "/" + std::to_string(count()) + (_each ? "   [plays each]" : ""),
                 _info);
    }

    Surface &_screen;
    GameFiles &_files;
    audio::Mixer *_mixer;
    std::vector<std::string> _rows;
    std::string _info;
    int _current = 0;
    bool _each = false;
    audio::SoundHandle _playing = audio::kNoSound;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(Surface &screen, GameFiles &files, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(screen, files, mixer);
}

} // namespace reluva::hasbroclassic
