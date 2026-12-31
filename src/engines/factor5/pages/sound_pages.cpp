// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of sound: the front end's sounds, the speech, the
// samples of the game's sound library, and the songs' notes.

#include "engines/factor5/formats/song.h"
#include "engines/factor5/formats/sound.h"
#include "engines/factor5/pages/pages.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>

namespace reluva::factor5 {

namespace {

constexpr Color kWave = {120, 200, 140};
constexpr Color kPlayhead = {255, 220, 90};
constexpr int kWaveHeight = 300;

// The sound's waveform, and where it's playing (a fraction of its length;
// below 0 when it isn't).
void drawWave(Surface &screen, const audio::Sound &sound, double playing) {
    const int w = kViewerW - 2 * kViewerGap;
    const int middle = kViewerGap + kWaveHeight / 2;
    fillRect(screen, kViewerGap, kViewerGap, w, kWaveHeight, {24, 24, 30});
    const size_t frames = sound.frames();
    if (frames == 0)
        return;
    for (int x = 0; x < w; ++x) {
        const size_t from = frames * size_t(x) / size_t(w);
        const size_t to = std::max(from + 1, frames * size_t(x + 1) / size_t(w));
        const auto [low, high] = std::minmax_element(sound.samples.begin() + std::ptrdiff_t(from),
                                                     sound.samples.begin() + std::ptrdiff_t(to));
        const int top = middle - *high * (kWaveHeight / 2) / 32768;
        const int bottom = middle - *low * (kWaveHeight / 2) / 32768;
        fillRect(screen, kViewerGap + x, top, 1, std::max(1, bottom - top), kWave);
    }
    if (playing >= 0)
        fillRect(screen, kViewerGap + int(playing * w), kViewerGap, 2, kWaveHeight, kPlayhead);
}

/** Sounds one at a time; the pages under it say which. */
class SoundPage : public Page {
public:
    explicit SoundPage(const ViewerData &data) : _data(data) {}

    const char *keys() const override { return "Left/Right, Space: play or stop"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, count(), _index)) {
            leave();
            _sound.reset();
            return true;
        }
        if (pressed != ' ')
            return false;
        if (playing())
            leave();
        else if (_data.mixer && _sound)
            _handle = _data.mixer->play(_sound, audio::SoundType::kEffects);
        return true;
    }

    bool update() override {
        // While it plays, the playhead moves; once more when it stops.
        const bool now = playing();
        const bool changed = now || now != _wasPlaying;
        _wasPlaying = now;
        return changed;
    }

    void leave() override {
        if (_data.mixer && _handle != audio::kNoSound)
            _data.mixer->stop(_handle);
        _handle = audio::kNoSound;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kViewerBackground);
        std::string line = placeText(_index, count(), label(_index));
        if (!_sound) {
            auto sound = std::make_shared<audio::Sound>();
            if (Error err = load(_index, *sound)) {
                drawStatus(screen, line + "  " + err.message);
                return;
            }
            _sound = std::move(sound);
        }
        const double length = std::max<double>(1, double(_sound->frames())); // none in an empty clip
        drawWave(screen, *_sound,
                 playing() ? std::min(1.0, _data.mixer->position(_handle) * _sound->rate / length) : -1);
        char info[96];
        std::snprintf(info, sizeof(info), "  %d Hz, %.2f s%s%s", _sound->rate, length / _sound->rate,
                      _sound->loopEnd ? ", loops" : "", _data.mixer ? "" : ", no sound output");
        drawStatus(screen, line + info);
    }

protected:
    virtual std::string label(size_t index) const = 0;
    virtual Error load(size_t index, audio::Sound &out) const = 0;

private:
    bool playing() const { return _data.mixer && _handle != audio::kNoSound && _data.mixer->isPlaying(_handle); }

    const ViewerData &_data;
    size_t _index = 0;
    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _wasPlaying = false;
};

/** The front end's sounds. */
class FrontEndSoundPage : public SoundPage {
public:
    explicit FrontEndSoundPage(const ViewerData &data)
        : SoundPage(data), _files(filesOf(data.files, {FileKind::kFrontEndSound})) {}

    const char *name() const override { return "Front End Sounds"; }
    size_t count() const override { return _files.size(); }

protected:
    std::string label(size_t index) const override { return _files[index].name; }
    Error load(size_t index, audio::Sound &out) const override {
        std::vector<uint8_t> bytes;
        if (Error err = _files[index].archive->read(_files[index].name, bytes))
            return err;
        return parseFrontEndSound(bytes, out);
    }

private:
    std::vector<GameFile> _files;
};

/** The samples the game's sounds and songs are made from. */
class SamplePage : public SoundPage {
public:
    explicit SamplePage(const ViewerData &data) : SoundPage(data) {
        const auto lists = filesOf(data.files, {FileKind::kSampleList});
        const auto sounds = filesOf(data.files, {FileKind::kSamples});
        std::vector<uint8_t> list;
        if (lists.empty() || sounds.empty() || lists[0].archive->read(lists[0].name, list) ||
            parseSampleList(list, _samples) || sounds[0].archive->read(sounds[0].name, _bytes))
            _samples.clear();
    }

    const char *name() const override { return "Samples"; }
    size_t count() const override { return _samples.size(); }

protected:
    std::string label(size_t index) const override {
        return "sample " + std::to_string(_samples[index].id) + ", key " + std::to_string(_samples[index].key);
    }
    Error load(size_t index, audio::Sound &out) const override { return readSample(_samples[index], _bytes, out); }

private:
    std::vector<Sample> _samples;
    std::vector<uint8_t> _bytes;
};

/** What's said in the missions. */
class SpeechPage : public SoundPage {
public:
    explicit SpeechPage(const ViewerData &data) : SoundPage(data) {
        const auto files = filesOf(data.files, {FileKind::kSpeech});
        if (files.empty() || files[0].archive->read(files[0].name, _bytes) || parseSpeech(_bytes, _clips))
            _clips.clear();
    }

    const char *name() const override { return "Speech"; }
    size_t count() const override { return _clips.size(); }

protected:
    std::string label(size_t index) const override {
        return "clip " + std::to_string(index) + (_clips[index].size == 0 ? ", empty" : "");
    }
    Error load(size_t index, audio::Sound &out) const override { return readSpeech(_clips[index], _bytes, out); }

private:
    std::vector<SpeechClip> _clips;
    std::vector<uint8_t> _bytes;
};

/** The songs, each track's notes along its length in a colour of its own. */
class SongPage : public Page {
public:
    explicit SongPage(const ViewerData &data) : _files(filesOf(data.files, {FileKind::kSong})) {}

    const char *name() const override { return "Songs"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right"; }
    bool handleKey(uint32_t pressed) override { return stepIndex(pressed, _files.size(), _index); }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kViewerBackground);
        std::string line = placeText(_index, _files.size(), _files[_index].name);
        std::vector<uint8_t> bytes;
        Song song;
        Error err = _files[_index].archive->read(_files[_index].name, bytes);
        if (!err)
            err = parseSong(bytes, song);
        if (err) {
            drawStatus(screen, line + "  " + err.message);
            return;
        }
        uint32_t end = 1;
        bool loops = false;
        for (const Song::Track &track : song.tracks) {
            end = std::max(end, track.end);
            loops |= track.loops;
        }
        const int w = kViewerW - 2 * kViewerGap;
        const auto place = [&](uint32_t tick) { return kViewerGap + int(uint64_t(tick) * uint64_t(w) / end); };
        constexpr int kKeyHeight = 4;
        size_t notes = 0;
        for (size_t t = 0; t < song.tracks.size(); ++t) {
            const auto shade = [t](unsigned turn) { return uint8_t(90 + (t * 67 + turn) % 160); };
            const Color color = {shade(0), shade(53), shade(107)};
            for (const Song::Region &region : song.tracks[t].regions)
                for (const Song::Event &event : song.patterns[size_t(region.pattern)]) {
                    if (event.kind != Song::Event::Kind::kNote)
                        continue;
                    ++notes;
                    const int x = place(region.tick + event.tick);
                    fillRect(screen, x, kViewerGap + (127 - event.number) * kKeyHeight,
                             std::max(1, place(region.tick + event.tick + event.length) - x), kKeyHeight - 1, color);
                }
        }
        line += "  " + std::to_string(song.tracks.size()) + " tracks, " + std::to_string(notes) + " notes, " +
                std::to_string(song.tempos[0].beats) + " beats a minute, " + std::to_string(end) + " ticks" +
                (loops ? ", loops" : "");
        drawStatus(screen, line);
    }

private:
    std::vector<GameFile> _files;
    size_t _index = 0;
};

} // namespace

std::vector<std::unique_ptr<Page>> makeSoundPages(const ViewerData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(std::make_unique<SongPage>(data));
    pages.push_back(std::make_unique<SamplePage>(data));
    pages.push_back(std::make_unique<SpeechPage>(data));
    pages.push_back(std::make_unique<FrontEndSoundPage>(data));
    return pages;
}

} // namespace reluva::factor5
