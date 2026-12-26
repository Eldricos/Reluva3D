// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of sound: the WAV sounds, with the sound table's rows
// that play each, and the Ogg Vorbis music, with the music table's.

#include "audio/compressed.h"
#include "audio/wav.h"
#include "common/text.h"
#include "engines/stlegacy/pages/pages.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>

namespace reluva::stlegacy {

namespace {

constexpr Color kBackground = {32, 34, 44};
constexpr Color kText = {220, 220, 220};
constexpr Color kWave = {120, 200, 140};
constexpr Color kPlayhead = {255, 220, 90};
constexpr int kGap = 8;

// The sound's waveform in a box, its channels mixed, and where it's
// playing (a fraction of its length; below 0 when it isn't).
void drawWave(Surface &screen, const audio::Sound &sound, int x, int y, int w, int h, double playing) {
    fillRect(screen, x, y, w, h, {24, 24, 30});
    fillRect(screen, x, y + h / 2, w, 1, {70, 70, 80});
    const size_t frames = sound.frames();
    if (frames == 0)
        return;
    for (int col = 0; col < w; ++col) {
        const size_t from = frames * size_t(col) / size_t(w);
        const size_t to = std::max(from + 1, frames * size_t(col + 1) / size_t(w));
        int lo = 0;
        int hi = 0;
        for (size_t f = from; f < to && f < frames; ++f) {
            int v = 0;
            for (int c = 0; c < sound.channels; ++c)
                v += sound.samples[f * size_t(sound.channels) + size_t(c)];
            v /= sound.channels;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        const int top = y + h / 2 - hi * (h / 2) / 32768;
        const int bottom = y + h / 2 - lo * (h / 2) / 32768;
        fillRect(screen, x + col, top, 1, std::max(1, bottom - top), kWave);
    }
    if (playing >= 0)
        fillRect(screen, x + int(playing * w), y, 2, h, kPlayhead);
}

/**
 * A list of sound files, each decoded when it's shown: its waveform, and
 * the table's rows that name it (the rows' file names matched by their
 * bare name, in any case, as the program's search finds them). Space plays
 * it, A plays each as it's picked.
 */
class SoundListPage : public ListPage {
public:
    SoundListPage(const ViewerData &data, const char *name, std::vector<std::string> files, const DbTable &table,
                  bool music)
        : _data(data), _name(name), _files(std::move(files)), _music(music) {
        for (const DbRow &row : table.rows)
            if (!row.fields.empty())
                _rows[text::toLower(leafName(text::trim(row.fields[0])))].push_back(&row);
    }

    const char *name() const override { return _name; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, Space: play or stop, A: play each as it's picked"; }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed)) {
            if (_auto)
                _playWhenLoaded = true;
            return true;
        }
        if (pressed == ' ') {
            if (playing())
                stop();
            else
                play();
            return true;
        }
        if (pressed == 'a') {
            _auto = !_auto;
            return true;
        }
        return false;
    }

    bool update(uint64_t /*millis*/) override {
        // While it plays, the playhead moves; once more when it stops.
        const bool now = playing();
        const bool moved = now || now != _wasPlaying;
        _wasPlaying = now;
        return moved;
    }

    void leave() override { stop(); }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const std::string &path = _files[_index];
        std::string line = place(path);
        load();
        if (!_error.empty())
            return finish(screen, line + "  " + _error, false);
        drawWave(screen, *_sound, kGap, kGap, kViewerW - 2 * kGap, 300, position());
        line += text::format("  %d Hz %s, %.2f s", _sound->rate, _sound->channels == 1 ? "mono" : "stereo",
                             double(_sound->frames()) / _sound->rate);
        int y = kGap + 300 + kGap;
        const auto it = _rows.find(text::toLower(leafName(path)));
        const size_t rows = it == _rows.end() ? 0 : it->second.size();
        drawLabel(screen, kGap, y, text::format("%zu rows of the %s table name it", rows, _music ? "music" : "sound"),
                  kText);
        y += 14;
        for (size_t i = 0; i < rows && y < kViewerH - kStatusH - 12; ++i, y += 12) {
            const DbRow &row = *it->second[i];
            std::string fields;
            for (size_t f = 1; f < row.fields.size(); ++f)
                fields += (f > 1 ? ", " : "") + row.fields[f];
            drawLabel(screen, kGap, y, row.name + ": " + fields, kText);
        }
        line += text::format(", %zu table rows", rows);
        if (!_data.mixer)
            line += ", no sound output";
        else if (_auto)
            line += ", playing each";
        finish(screen, line, true);
    }

private:
    void changed() override {
        stop();
        _loaded = false;
    }

    void load() {
        if (_loaded)
            return;
        _loaded = true;
        _sound.reset();
        std::vector<uint8_t> bytes;
        auto sound = std::make_shared<audio::Sound>();
        Error err = _data.files.read(_files[_index], bytes);
        if (!err)
            err = _music ? audio::decodeVorbis(bytes, *sound) : audio::decodeWav(bytes, *sound);
        if (!err && (sound->channels < 1 || sound->rate <= 0))
            err = Error::fail("no samples");
        _error = err ? err.message : "";
        if (!err)
            _sound = std::move(sound);
        if (_playWhenLoaded && _sound)
            play();
        _playWhenLoaded = false;
    }

    void play() {
        stop();
        if (_data.mixer && _sound)
            _handle = _data.mixer->play(_sound, _music ? audio::SoundType::kMusic : audio::SoundType::kEffects);
    }

    void stop() {
        if (_data.mixer && _handle != audio::kNoSound)
            _data.mixer->stop(_handle);
        _handle = audio::kNoSound;
    }

    bool playing() const { return _data.mixer && _handle != audio::kNoSound && _data.mixer->isPlaying(_handle); }

    double position() const {
        if (!playing() || !_sound || _sound->frames() == 0)
            return -1;
        return std::min(1.0, _data.mixer->position(_handle) * _sound->rate / double(_sound->frames()));
    }

    const ViewerData &_data;
    const char *_name;
    std::vector<std::string> _files;
    bool _music;
    std::map<std::string, std::vector<const DbRow *>> _rows; // a file's lowercased bare name -> the rows naming it
    bool _loaded = false;
    std::shared_ptr<audio::Sound> _sound;
    std::string _error;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _auto = false;
    bool _playWhenLoaded = false;
    bool _wasPlaying = false;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(const ViewerData &data) {
    return std::make_unique<SoundListPage>(data, "Sounds", data.filesEnding(".wav"), data.soundTable, false);
}

std::unique_ptr<Page> makeMusicPage(const ViewerData &data) {
    return std::make_unique<SoundListPage>(data, "Music", data.filesEnding(".ogg"), data.musicTable, true);
}

} // namespace reluva::stlegacy
