// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::terraglyph {

/** The unit the sound files are laid out in, and their header's size. */
constexpr uint32_t kSoundBlock = 0x800;
/** Where an entry's samples start as the file was written: after its 8 KB header. */
constexpr uint32_t kSoundSamples = 0x2000;

/** A sound file's entry, as its table gives it. */
struct SoundFileEntry {
    std::string name;    // as "Room.What_CHARACTER"
    uint32_t offset = 0; // of its header, in the file
};

/** The header at an entry's offset (docs/engines/terraglyph/formats/sounds.md, The entries). */
struct SoundHeader {
    uint32_t bytes = 0; // the samples' size
    uint32_t rate = 0;
    uint8_t channels = 0;
    uint8_t bits = 0;
    uint8_t volume = 0; // 0 to 100; what it does isn't known
    bool loops = false;
    /** Lip shapes a second, and the shapes: one for each, from the sound's start. */
    uint8_t lipRate = 0;
    std::vector<uint8_t> lips;

    /**
     * Where the program starts reading the samples, from the entry's
     * offset: its header and lips rounded up to whole blocks (0x445b16).
     */
    uint32_t playedFrom() const;
};

/** Which samples readSound gives. */
enum class SoundSamples {
    kWritten, // from kSoundSamples: the sound as it was made
    kPlayed,  // from SoundHeader::playedFrom(), as the program reads them
};

/**
 * `MUSIC.DAT`, `SFX.DAT` or `VOICE.DAT`: a header, the sounds, and a
 * table of their names at the end (0x43d2d0). The file is kept by its
 * path; sounds are read when asked.
 */
class SoundFile {
public:
    /** Reads the header and the table, and checks them against the file's size. */
    Error open(const std::filesystem::path &path);

    const std::vector<SoundFileEntry> &entries() const { return _entries; }
    /** The index of the entry named `name`, in any case, or -1. */
    int find(const std::string &name) const;

    Error readHeader(size_t index, SoundHeader &out) const;
    /** Entry `index`'s samples. Whether it loops is its header's: the player's to do. */
    Error readSound(size_t index, SoundSamples which, audio::Sound &out) const;

private:
    /** Where entry `index` ends: the next one's offset, or the table's. */
    uint64_t end(size_t index) const;

    std::filesystem::path _path;
    uint64_t _tableOffset = 0;
    std::vector<SoundFileEntry> _entries;
};

} // namespace reluva::terraglyph
