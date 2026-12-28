// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "common/iso9660.h"
#include "emulation/x86/cpu.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::audio {
struct Sound;
}

namespace reluva::dos {

/**
 * MSCDEX's answers to a program and its CD drives
 * (docs/common/dos/machine.md), at interrupt 2Fh's 15xxh: the drives'
 * count, letters and check, the version, the volume descriptors (1505h)
 * and the device driver's requests (1510h): its status, sizes and
 * sectors, read from the disc's image, and its audio tracks played
 * (docs/common/dos/cd-audio.md). The drives' files are DOS's, as any
 * drive's.
 */
class Mscdex {
public:
    /** The CD drives' letters, in capitals, in order. */
    explicit Mscdex(std::string drives) : _drives(std::move(drives)) {}

    /** The disc in `drive`: its data track's image, for its sectors. */
    Error insert(char drive, const IsoTrack &track);
    /**
     * The disc in `drive` from its image: a cue sheet's tracks, data and
     * audio, or an .iso's one data track.
     */
    Error insertImage(char drive, const std::filesystem::path &cueOrIso);
    /**
     * A disc in `drive` whose files are a folder's, with no image: its
     * volume descriptors made up (ISO 9660's primary one with `label`,
     * and the set's terminator), `sectors` long, its other sectors zeros.
     */
    void insertVolume(char drive, const std::string &label, uint32_t sectors);
    /** A disc's audio track from outside its image: its length, and its sound, asked when it's first played. */
    struct AudioTrack {
        uint32_t sectors = 0;
        std::function<std::shared_ptr<const audio::Sound>()> load;
    };
    /**
     * Audio tracks after the last of the disc's in `drive`, end to end and
     * numbered on from it, as tracks ripped from a disc are; nothing
     * without a disc there.
     */
    void addAudioTracks(char drive, std::vector<AudioTrack> tracks);
    /** Whether `drive` has a disc in it. */
    bool hasDisc(char drive) const { return _discs.contains(drive); }

    /** Where the driver's header goes, a real-mode address below 1 MB, for request 00h. */
    void setHeader(uint32_t linear) { _header = linear; }
    /** Writes the driver's header there; once the processor's memory is set. */
    void start(x86::Cpu &cpu) const;

    /** Sees to interrupt 2Fh's 15xxh; false for the rest. `real`: from real mode, offsets 16 bits. */
    bool interrupt(x86::Cpu &cpu, bool real);
    /** The machine's time in the board's cycles, for where the audio plays; none, always 0. */
    std::function<uint64_t()> clock;
    /** Whether a disc's audio is playing now. */
    bool playing() const;
    /**
     * Adds what plays to `mix`, stereo at 44.1 kHz, `frames` of it from
     * the machine's frame `first`, counted from its start as the clock's
     * cycles make them.
     */
    void addAudio(uint64_t first, int32_t *mix, size_t frames);

    /** Called with AX for a 15xxh function, or 1510h's command (AX 1510h, high byte the command), that isn't supported. */
    std::function<void(uint16_t ax)> onUnsupported;

    /** Its state, saved or loaded: an audio track playing and its channels; the discs are the machine's settings, put in again before. */
    void sync(SavedState &s);

private:
    struct Track {
        int number = 1;
        bool audio = false;
        uint32_t start = 0; // its first sector on the disc
        uint32_t length = 0;
        std::filesystem::path file; // an audio track's samples in an image
        uint64_t offset = 0;
        bool bigEndian = false;
        std::function<std::shared_ptr<const audio::Sound>()> load; // or its sound from elsewhere
        std::shared_ptr<const audio::Sound> sound;
    };
    struct Disc {
        IsoTrackReader reader;
        uint32_t sectors = 0;             // the data track's
        std::vector<uint8_t> descriptors; // without an image: sectors 16 and 17
        std::vector<Track> tracks;
        uint32_t leadOut() const;
        const Track *trackAt(uint32_t sector) const;
        Track *trackAt(uint32_t sector);
        Error read(uint32_t first, uint32_t count, uint8_t *to);
    };
    // A play, in the machine's sound frames and the disc's: from the
    // machine's frame `from`, the disc's `discFrom` on, to the machine's
    // `to`; resumed from `resumeAt` once stopped.
    struct Play {
        char drive = 0;
        bool active = false;
        bool paused = false;
        uint32_t start = 0; // sectors, as asked
        uint32_t end = 0;
        uint64_t from = 0;
        uint64_t discFrom = 0;
        uint64_t to = 0;
        uint32_t resumeAt = 0;
    };
    void request(x86::Cpu &cpu, char drive, uint32_t header);
    uint16_t ioctlInput(x86::Cpu &cpu, Disc *disc, uint32_t block) const;
    uint16_t ioctlOutput(x86::Cpu &cpu, uint32_t block);
    uint64_t nowFrame() const;
    uint32_t audioSector() const;
    void play(char drive, uint32_t start, uint32_t end);
    void pause();

    std::string _drives;
    std::map<char, std::unique_ptr<Disc>> _discs;
    uint32_t _header = 0xf1000;
    Play _play;
    uint32_t _lastSector = 0;
    std::array<uint8_t, 8> _channels{0, 0xff, 1, 0xff, 2, 0, 3, 0}; // each output's input and volume
    std::ifstream _samples;
    std::filesystem::path _samplesFile;
};

} // namespace reluva::dos
