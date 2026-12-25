// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of the cut scenes: the films (FILM) and the music
// (.gmd).

#include "audio/fm_synth.h"
#include "audio/imuse.h"
#include "common/events.h"
#include "engines/jedi/formats/music.h"
#include "engines/jedi/game/film_player.h"
#include "engines/jedi/game/film_sounds.h"
#include "engines/jedi/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <memory>
#include <string>
#include <utility>

namespace reluva::jedi {

namespace {

constexpr Color kText = {150, 150, 160};
constexpr Color kActive = {255, 220, 90};

/** A film's frames, without its sounds, and what is told to do something in each; Space plays them. */
class FilmPage : public FilePage {
public:
    explicit FilmPage(const ViewerData &data) : FilePage(data, data.filesOf({"film"})) {}

    const char *name() const override { return "Films"; }
    const char *keys() const override { return "Left/Right, Up/Down: frame, Space: play or stop"; }

    bool update(uint64_t millis) override {
        if (!_playing)
            return false;
        if (_due == 0)
            _due = millis;
        if (millis < _due)
            return false;
        _due += kFrameMillis;
        _playing = !_player.finished();
        if (_playing)
            next();
        return true;
    }

    void leave() override { _playing = false; }

protected:
    Error load(const std::vector<uint8_t> &) override { return rewind(); }

    bool handleOther(uint32_t pressed) override {
        const int shown = _player.frame() - 1;
        if (pressed == ' ') {
            _playing = !_playing;
            _due = 0;
            if (_playing && _player.finished())
                (void)rewind();
        } else if (pressed == key::kDown && !_player.finished()) {
            next();
        } else if (pressed == key::kUp && shown > 0) {
            // It only goes forwards.
            if (!rewind())
                while (_player.frame() < shown)
                    next();
        } else {
            return false;
        }
        return true;
    }

    void drawFile(Surface &screen) override {
        constexpr int kScale = 2;
        const FilmPicture &picture = _player.picture();
        Palette palette;
        palette.loadVga(picture.colors.data());
        for (int y = 0; y < kScreenHeight; ++y)
            for (int x = 0; x < kScreenWidth; ++x)
                fillRect(screen, x * kScale, y * kScale, kScale, kScale,
                         colorOf(palette, picture.pixels[size_t(y) * kScreenWidth + size_t(x)]));
        constexpr int kLine = 11;
        int y = 4;
        const int shown = _player.frame() - 1;
        for (const Film::Part &part : _player.film().parts) {
            const bool told = std::ranges::find(part.commands, shown, &Film::Command::frame) != part.commands.end();
            font::drawText(screen, kScreenWidth * kScale + 8, y, part.file, told ? kActive : kText);
            y += kLine;
        }
    }

    std::string more() const override { return ", frame " + std::to_string(_player.frame()); }

private:
    static constexpr uint64_t kFrameMillis = 100;

    Error rewind() {
        const std::string &name = file().name;
        // One film alone has the crawling text.
        if (Error err = _player.open(*file().archive, name.substr(0, name.rfind('.')), 0))
            return err;
        next();
        return Error::success();
    }

    void next() { _player.next(_player.frame() ? _player.picture().colors : Colors{}); }

    FilmPlayer _player;
    bool _playing = false;
    uint64_t _due = 0;
};

/** A piece of music, a track at a time: its notes, and where it may go elsewhere; Space plays it from there. */
class MusicPage : public FilePage {
public:
    explicit MusicPage(const ViewerData &data) : FilePage(data, data.filesOf({"gmd"})) {
        _player->setSpeed(kImuseSpeed);
    }

    const char *name() const override { return "Music"; }
    const char *keys() const override { return "Left/Right, Up/Down: track, Space: play or stop"; }

    bool update(uint64_t /*millis*/) override {
        if (!_player->playing())
            return false;
        _track = size_t(_player->place().track) - 1;
        return true;
    }

    void leave() override {
        _player->stop();
        if (data().mixer && _handle != audio::kNoSound)
            data().mixer->stop(_handle);
        _handle = audio::kNoSound;
    }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        _track = 0;
        auto music = std::make_shared<audio::MidiTracks>();
        const Error err = parseMusic(bytes, *music);
        _music = std::move(music);
        return err;
    }

    bool handleOther(uint32_t pressed) override {
        if (_music->tracks.empty())
            return false;
        if (pressed == key::kUp || pressed == key::kDown) {
            leave();
            step(_track, _music->tracks.size(), pressed == key::kDown);
        } else if (pressed == ' ' && _player->playing()) {
            leave();
        } else if (pressed == ' ' && data().mixer) {
            _player->start(_music);
            _player->jump({int(_track) + 1, 1}, false);
            _handle = data().mixer->playOutput(_player, audio::SoundType::kMusic);
        } else {
            return false;
        }
        return true;
    }

    void drawFile(Surface &screen) override {
        const audio::MidiTrack &track = _music->tracks[_track];
        const auto columnOf = [&](uint32_t tick) {
            return kGap + int(uint64_t(tick) * kWidth / std::max<uint32_t>(track.ticks, 1));
        };
        fillRect(screen, kGap, kGap, kWidth, 128 * kKeyHeight, {24, 24, 30});
        const uint32_t measure = uint32_t(_music->division) * kBeats;
        for (uint32_t tick = 0; measure && tick < track.ticks; tick += measure)
            fillRect(screen, columnOf(tick), kGap, 1, 128 * kKeyHeight, {44, 44, 54});
        const auto draw = [&](int channel, int key, uint32_t from, uint32_t to) {
            fillRect(screen, columnOf(from), kGap + (127 - key) * kKeyHeight,
                     std::max(columnOf(to) - columnOf(from), 1), kKeyHeight,
                     kChannels[size_t(channel) % std::size(kChannels)]);
        };
        std::array<std::array<uint32_t, 128>, 16> since; // one past the note's start; 0 for none
        for (auto &keys : since)
            keys.fill(0);
        for (const audio::MidiTrack::Event &e : track.events) {
            const int kind = e.status & 0xf0;
            if (e.status == audio::MidiTrack::kSystemExclusive && e.body.size() > 1 && e.body[1] == kJump)
                fillRect(screen, columnOf(e.tick), kGap, 1, 128 * kKeyHeight, kText);
            if (kind != 0x80 && kind != 0x90)
                continue;
            uint32_t &start = since[size_t(e.status & 15)][e.data1];
            if (start)
                draw(e.status & 15, e.data1, start - 1, e.tick);
            start = kind == 0x90 && e.data2 ? e.tick + 1 : 0;
        }
        if (_player->playing()) {
            const auto at = _player->place();
            fillRect(screen,
                     columnOf(uint32_t((at.measure - 1) * kBeats + at.beat - 1) * _music->division + uint32_t(at.tick)),
                     kGap, 2, 128 * kKeyHeight, kActive);
        }
    }

    std::string more() const override {
        return ", track " + std::to_string(_track + 1) + " of " +
               std::to_string(_music->tracks[_track].ticks / (uint32_t(_music->division) * kBeats)) + " measures";
    }

private:
    static constexpr int kGap = 8;
    static constexpr int kWidth = kViewerW - 2 * kGap;
    static constexpr int kKeyHeight = 4;
    static constexpr int kBeats = 4; // to a measure, in all of the game's
    static constexpr int kJump = 1;  // iMUSE's message that takes the music elsewhere
    static constexpr Color kChannels[] = {{120, 200, 140}, {110, 160, 230}, {230, 150, 110}, {200, 130, 220},
                                          {220, 210, 110}, {110, 210, 210}, {230, 120, 150}, {170, 170, 180}};

    std::shared_ptr<audio::ImusePlayer> _player =
        std::make_shared<audio::ImusePlayer>([](int rate) { return std::make_unique<audio::FMSynth>(rate); });
    std::shared_ptr<const audio::MidiTracks> _music;
    audio::SoundHandle _handle = audio::kNoSound;
    size_t _track = 0;
};

} // namespace

std::unique_ptr<Page> makeFilmPage(const ViewerData &data) {
    return std::make_unique<FilmPage>(data);
}

std::unique_ptr<Page> makeMusicPage(const ViewerData &data) {
    return std::make_unique<MusicPage>(data);
}

} // namespace reluva::jedi
