// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"
#include "engines/scoobydoo/formats/epac.h"
#include "engines/scoobydoo/formats/mmfw.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::scoobydoo {

/** SoundInfo::kind's bits (docs/engines/scoobydoo/games/jinx/formats/mma.md, The flags). */
///@{
constexpr uint8_t kSoundStereo = 0x08;
constexpr uint8_t kSoundLips = 0x40; // the entry starts with a lip shape for each 25th of a second
///@}

/** How a sound's samples are stored: SoundInfo::kind2's low two bits. */
enum class SoundCodec : uint8_t {
    kBytes = 1, // a byte a sample, looked up in Scooby.exe's table (SoundBytes)
    kEpac = 2,  // EPAC, in blocks of 1024 samples a channel (formats/epac.h)
};

/** The rate every sound's flags give: code 1, 22,050 samples a second (0x41dd00). */
constexpr int kSoundRate = 22050;

/** What the sounds' table gives for one sound. */
struct SoundInfo {
    uint8_t kind = 0;  // kSoundStereo, kSoundLips, and the rate code 1 and 16-bit samples, set in every sound
    uint8_t kind2 = 0; // its codec in the low two bits; the rest a number the game doesn't use in play
    /** With lips, how many lip shapes, a 25th of a second each; else 0. */
    uint32_t length = 0;
    /** Its size once unpacked, 16-bit samples; for EPAC, a whole number of blocks. */
    uint32_t unpackedSize = 0;

    SoundCodec codec() const { return SoundCodec(kind2 & 3); }
    int channels() const { return kind & kSoundStereo ? 2 : 1; }
    /** How long it plays, in milliseconds: its lips' time if it has them, else its samples'. */
    uint32_t milliseconds() const;
};

/** A sound entry's parts: its lips, and its samples as stored. */
struct SoundEntry {
    /** The mouth's openness for each 25th of a second, 0 to 40 *(inferred)*. */
    std::vector<uint8_t> lips;
    /** EPAC's blocks' sizes, in bytes, one for each 1024 samples a channel. */
    std::vector<uint16_t> blocks;
    std::vector<uint8_t> data; // the samples' bytes, after the lips and the blocks' sizes
};

/** The 256 values a SoundBytes sound's bytes stand for, as Scooby.exe holds them. */
using SoundBytesTable = std::array<int16_t, 256>;

/**
 * Reads the SoundBytes table from `Scooby.exe` (at 0x4a5eb8), checking
 * that it's the table: the codes from 48 on step by powers of two.
 */
Error readSoundBytesTable(const std::filesystem::path &exe, SoundBytesTable &out);

/**
 * Decodes SoundBytes samples: a byte a sample, interleaved by channel.
 * Codes 0 to 47 and 128 to 175 are a level; the rest, but for 248, are a
 * step from the channel's last sample (0x42c570).
 */
std::vector<int16_t> decodeSoundBytes(const SoundBytesTable &table, const std::vector<uint8_t> &bytes, int channels);

/** Each channel's last SoundBytes sample, which the next step is from. */
using SoundBytesLast = std::array<int16_t, 2>;

/**
 * Decodes SoundBytes samples as above, from the channels' last samples
 * given, which are left at the last decoded: a film's track goes on from
 * its last run's (0x407f20, 0x42c550).
 */
std::vector<int16_t> decodeSoundBytes(const SoundBytesTable &table, const std::vector<uint8_t> &bytes, int channels,
                                      SoundBytesLast &last);

/** What decoding the sounds takes from `Scooby.exe`. */
struct SoundTables {
    SoundBytesTable bytes{};
    EpacTables epac;
};

/** Reads the SoundBytes and EPAC tables from `Scooby.exe`. */
Error readSoundTables(const std::filesystem::path &exe, SoundTables &out);

/** `HD.MMA` or `Mummy.MMA`: its sounds' table and entries. */
class SoundFile {
public:
    /** Opens the file and reads its table. */
    Error open(const std::filesystem::path &path);

    const ResourceFile &resources() const { return _file; }
    const std::vector<SoundInfo> &sounds() const { return _sounds; }
    /** The number the header holds at 0x18, as the scripts name the file by: 10000 or 0. */
    uint16_t fileNumber() const { return _file.field18(); }

    /** Sound `index`'s entry, split into its parts. */
    Error readEntry(size_t index, SoundEntry &out) const;
    /** Sound `index` decoded, cut to its unpacked size. */
    Error decode(size_t index, const SoundTables &tables, audio::Sound &out) const;

private:
    ResourceFile _file;
    std::vector<SoundInfo> _sounds;
};

} // namespace reluva::scoobydoo
