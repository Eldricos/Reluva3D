// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Carmen Sandiego command for the tunes: what each writes to
// AdLib's chip, to be compared with what the original does, and how it
// sounds.

#include "audio/wav.h"
#include "common/md5.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/carmen/audio/tune_player.h"
#include "engines/carmen/formats/sound.h"
#include "engines/carmen/game_data.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::carmen;
using namespace reluva::tool;

constexpr int kRate = 44100;

// Everything a tune writes to the chip, a line each: when, in milliseconds, the register and its new value.
std::string writesOf(const audio::MidiFile &tune, const AdLib::Instruments &instruments) {
    constexpr int kStep = TunePlayer::kTimer / 10000;
    std::string lines;
    int64_t counts = 0;
    TunePlayer player(instruments, [&](uint8_t reg, uint8_t value) {
        char line[48];
        std::snprintf(line, sizeof line, "%.1f %02x %02x\n", double(counts) * 1000 / TunePlayer::kTimer, unsigned(reg),
                      unsigned(value));
        lines += line;
    });
    player.run(TunePlayer::kTimer); // the chip set up
    lines.clear();
    player.play(tune, false);
    const auto end = int64_t((TunePlayer::length(tune) + 0.1) * TunePlayer::kTimer);
    for (; counts < end; counts += kStep)
        player.run(kStep);
    return lines;
}

audio::Sound render(const audio::MidiFile &tune, const AdLib::Instruments &instruments) {
    audio::Sound sound;
    sound.rate = kRate;
    sound.channels = 2;
    FMCard card(instruments, kRate);
    card.play(tune, false);
    const auto frames = size_t((TunePlayer::length(tune) + 1) * kRate); // a second to fade in
    sound.samples.resize(frames * 2);
    card.read(sound.samples.data(), int(frames), kRate);
    return sound;
}

int cmdTunes(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: reluva-tool carmen tunes <game folder> [output folder]\n");
        return 2;
    }
    GameData data;
    AdLib::Instruments instruments{};
    Error err = data.open(releases(), argv[2]);
    if (!err)
        err = readFmInstruments(data.file(DataFile::kInterface).get(kFmInstruments), instruments);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    for (const ResourceFile::Entry &entry : data.file(DataFile::kTunes).entries()) {
        Tune tune;
        if (Error bad = readTune(data.file(DataFile::kTunes).get(entry.id), tune)) {
            std::fprintf(stderr, "%u: %s\n", unsigned(entry.id), bad.message.c_str());
            return 1;
        }
        const std::string writes = writesOf(tune.midi, instruments);
        Md5 sum;
        sum.update(writes.data(), writes.size());
        std::printf("%5u  %6.2f s  %5zu writes  %s\n", unsigned(entry.id), TunePlayer::length(tune.midi),
                    size_t(std::count(writes.begin(), writes.end(), '\n')), sum.hexDigest().c_str());
        if (argc < 4)
            continue;
        std::error_code ec;
        std::filesystem::create_directories(argv[3], ec);
        const std::string path = (std::filesystem::path(argv[3]) / std::to_string(entry.id)).string();
        if (!writeFile(path + ".txt", Bytes(writes.begin(), writes.end())) ||
            !writeFile(path + ".wav", audio::encodePcmWav(render(tune.midi, instruments)))) {
            std::fprintf(stderr, "cannot write %s\n", path.c_str());
            return 1;
        }
    }
    return 0;
}

const Commands kCommands("carmen", {{"tunes", "<game folder> [output folder]",
                                     "each tune's length and a checksum of what it writes to AdLib's chip, and those "
                                     "writes (TXT) and its sound (WAV)",
                                     cmdTunes}});

} // namespace
