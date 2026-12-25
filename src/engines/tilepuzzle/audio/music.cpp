// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/audio/music.h"

#include "audio/decode.h"
#include "audio/fm_synth.h"
#include "audio/sample_synth.h"
#include "common/fs.h"
#include "engines/tilepuzzle/formats/game_files.h"

#include <algorithm>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kEndings[] = {".mid",  ".midi", ".rmi", ".ogg", ".mp3",
                                         ".flac", ".wav",  ".voc", ".aif", ".aiff"};
constexpr size_t kMidiEndings = 3;
constexpr std::uintmax_t kLargestFile = std::uintmax_t(64) << 20;
constexpr std::uintmax_t kLargestMidi = std::uintmax_t(1) << 20;
constexpr size_t kMostFrames = size_t(10 * 60) * 48000; // ten minutes at the usual rates
// A title's, a level's and a story's: going between them doesn't read them
// again, which takes a long recording some tenths of a second.
constexpr size_t kMostKept = 3;

Error readNotes(const std::vector<uint8_t> &data, Tune &out) {
    auto notes = std::make_shared<audio::MidiFile>();
    if (Error err = audio::readMidi(data, *notes))
        return err;
    if (notes->events.empty())
        return Error::fail("there's no music in it");
    out.notes = std::move(notes);
    return Error::success();
}

Error readRecording(const std::vector<uint8_t> &data, Tune &out) {
    auto recording = std::make_shared<audio::Sound>();
    if (Error err = audio::decodeSound(data, *recording, kMostFrames))
        return err;
    if (recording->samples.empty() || recording->rate <= 0)
        return Error::fail("there's no sound in it");
    if (recording->channels > 2)
        return Error::fail("it has more than two channels");
    out.recording = std::move(recording);
    return Error::success();
}

} // namespace

std::span<const std::string_view> tuneEndings() {
    return kEndings;
}

Error loadTune(const std::filesystem::path &file, Tune &out) {
    const bool midi = endsIn(fs::toUtf8(file.filename()), std::span(kEndings).first(kMidiEndings));
    std::vector<uint8_t> data;
    if (Error err = readGameFile(file, midi ? kLargestMidi : kLargestFile, data))
        return err;
    Tune tune;
    if (Error err = midi ? readNotes(data, tune) : readRecording(data, tune))
        return err;
    out = std::move(tune);
    return Error::success();
}

Music::Music(System &sys, audio::Mixer *mixer, std::filesystem::path folder, std::filesystem::path instruments)
    : _sys(sys), _mixer(mixer), _folder(std::move(folder)), _instruments(std::move(instruments)) {
}

Music::~Music() {
    if (_mixer)
        _mixer->stop(_playing);
}

const audio::MidiPlayer::MakeSynth &Music::synth() {
    if (_makeSynth)
        return _makeSynth;
    if (!_instruments.empty())
        if (const Error err = audio::loadInstruments(_instruments, _makeSynth))
            _sys.showError("Music Instruments",
                           err.message + "\n\nThe music plays on Reluva's own instruments instead.");
    if (!_makeSynth)
        _makeSynth = [](int rate) { return std::make_unique<audio::FMSynth>(rate); };
    return _makeSynth;
}

const Tune *Music::read(const std::string &file) {
    const std::filesystem::path path = pathOf(_folder, file);
    std::error_code ec;
    const auto written = std::filesystem::last_write_time(path, ec);
    if (ec) {
        _problem = "it isn't there";
        return nullptr;
    }
    const auto same = std::find_if(_kept.begin(), _kept.end(), [&file](const Kept &k) { return k.file == file; });
    Kept kept{file, written, {}};
    if (same != _kept.end()) {
        if (same->written == written)
            kept.tune = std::move(same->tune);
        _kept.erase(same);
    }
    if (!kept.tune.notes && !kept.tune.recording)
        if (const Error err = loadTune(path, kept.tune)) {
            _problem = err.message;
            return nullptr;
        }
    _kept.insert(_kept.begin(), std::move(kept));
    if (_kept.size() > kMostKept)
        _kept.pop_back();
    return &_kept.front().tune;
}

void Music::refresh() {
    if (_file.empty())
        return;
    // The last one played is the first of those kept.
    std::error_code ec;
    _stale = !_problem.empty() || std::filesystem::last_write_time(pathOf(_folder, _file), ec) != _kept.front().written;
}

void Music::play(const std::string &file) {
    if ((file == _file && !_stale) || !_mixer)
        return;
    _stale = false;
    _file = file;
    _problem.clear();
    _mixer->stop(std::exchange(_playing, audio::kNoSound));
    const Tune *tune = file.empty() ? nullptr : read(file);
    if (!tune)
        return;
    if (tune->recording) {
        _playing = _mixer->play(tune->recording, audio::SoundType::kMusic, audio::kMaxVolume, 0, true);
        return;
    }
    auto player = std::make_shared<audio::MidiPlayer>(tune->notes, synth());
    player->setLoop(true);
    _playing = _mixer->playOutput(std::move(player), audio::SoundType::kMusic);
}

} // namespace reluva::tilepuzzle
