// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sounds page: the effects in the packfiles, and the music and speech
// in Streams, with the line a catalog gives for it.
//   Space or Enter: play or stop

#include "audio/decode.h"
#include "common/events.h"
#include "common/text.h"
#include "engines/starfighter/formats/tables.h"
#include "engines/starfighter/pages/pages.h"

#include <algorithm>
#include <map>

namespace reluva::starfighter {

namespace {

class SoundPage : public Page {
public:
    SoundPage(Surface &screen, const GameData &data, audio::Mixer *mixer) : Page(screen, data), _mixer(mixer) {
        for (const char *ending : {".wav", ".mp3"})
            for (const GameData::File *file : data.filesEnding(ending)) {
                _files.push_back(file);
                _names.push_back(file->name);
            }
        for (const GameData::File *file : data.filesEnding(".catalog")) {
            std::string text;
            std::vector<CatalogItem> items;
            if (!data.readText(*file, text) && !readCatalog(text, items))
                for (const CatalogItem &item : items)
                    if (!item.text.empty())
                        _lines.emplace(text::toLower(item.sound), item.text);
        }
    }

    const char *name() const override { return "Sounds"; }

    void deactivate() override {
        if (_mixer)
            _mixer->stop(_playing);
        _playing = audio::kNoSound;
    }

protected:
    Error load(size_t index, uint64_t) override {
        deactivate();
        _sound = std::make_shared<audio::Sound>();
        std::vector<uint8_t> bytes;
        if (Error err = data().read(*_files[index], bytes))
            return err;
        return audio::decodeSound(bytes, *_sound);
    }

    bool moving() const override { return _mixer && _mixer->isPlaying(_playing); }

    bool pressed(uint32_t key, uint64_t) override {
        if (key != key::kSpace && key != key::kReturn)
            return false;
        const bool was = moving();
        deactivate();
        if (_mixer && !was)
            _playing = _mixer->play(_sound, audio::SoundType::kEffects);
        return true;
    }

    // Its loudness along its length, with where it's got to.
    void draw(Surface &view, uint64_t, std::string &line1, std::string &line2) override {
        const size_t frames = _sound->frames();
        if (frames == 0)
            return;
        const size_t channels = size_t(_sound->channels);
        const int heard = moving() ? int(_mixer->position(_playing) * _sound->rate * view.w / double(frames)) : -1;
        for (int x = 0; x < view.w; ++x) {
            const size_t from = frames * size_t(x) / size_t(view.w);
            const size_t to = std::max(from + 1, frames * size_t(x + 1) / size_t(view.w));
            for (size_t c = 0; c < channels; ++c) {
                int low = 0;
                int high = 0;
                for (size_t i = from; i < to; ++i) {
                    low = std::min<int>(low, _sound->samples[i * channels + c]);
                    high = std::max<int>(high, _sound->samples[i * channels + c]);
                }
                const int half = view.h / int(channels) / 2;
                const int middle = half + int(c) * half * 2;
                const int top = middle - high * (half - 4) / 32768;
                fillRect(view, x, top, 1, middle - low * (half - 4) / 32768 - top + 1,
                         x <= heard ? Color{240, 200, 90} : Color{110, 140, 200});
            }
        }
        line1 = text::format("%s, %d Hz, %s, %.2f s", audio::formatName(_sound->format), _sound->rate,
                             channels == 2 ? "stereo" : "mono", double(frames) / _sound->rate);
        const std::string &file = _files[chosen()]->name;
        if (const auto it = _lines.find(text::toLower(file.substr(0, file.rfind('.')))); it != _lines.end())
            line2 = "\"" + text::windows1252ToUtf8(it->second) + "\"";
    }

private:
    audio::Mixer *_mixer;
    std::vector<const GameData::File *> _files;
    std::map<std::string, std::string> _lines; // speech, by its sound's name in lower case
    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _playing = audio::kNoSound;
};

} // namespace

std::unique_ptr<Page> makeSoundPage(Surface &screen, const GameData &data, audio::Mixer *mixer) {
    return std::make_unique<SoundPage>(screen, data, mixer);
}

} // namespace reluva::starfighter
