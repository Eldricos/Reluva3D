// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/compressed.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace reluva::nightfire {

/**
 * vorbisfile.dll's calls that AudioFilterogg.dll makes, as it streams the
 * music, answered natively with stb_vorbis in place of the DLL's code,
 * which then isn't loaded, nor the vorbis.dll and ogg.dll it imports
 * (docs/engines/nightfire/systems/hosting.md, The music). The samples are
 * 16-bit, as the game asks, in the same format, channels, rate and number,
 * but not bit for bit the DLL's (KNOWN_DIFFERENCES.md): so for the wall
 * clock only, where the instruction clock's records don't see them.
 */
class VorbisFile {
public:
    /** What it did. */
    struct Counts {
        uint64_t opened = 0;  // streams opened
        uint64_t refused = 0; // opens that weren't Ogg Vorbis, or failed to read
        uint64_t frames = 0;  // frames decoded, a sample of each channel
    };
    /**
     * Supplies ov_open_callbacks, ov_read and ov_raw_seek in `process`,
     * before AudioFilterogg.dll is loaded.
     */
    void provide(x86::Win32Process &process);
    /** So far. */
    const Counts &counts() const { return _counts; }

private:
    struct Stream {
        std::unique_ptr<audio::VorbisStream> decoder;
        uint32_t info = 0; // the vorbis_info the program reads, in its memory
        uint64_t used = 0; // when last read, by _uses
    };
    uint32_t open(x86::Cpu &cpu);
    uint32_t read(x86::Cpu &cpu);
    uint32_t rawSeek(x86::Cpu &cpu);
    void drop(std::map<uint32_t, Stream>::iterator stream);

    x86::Win32Process *_process = nullptr;
    uint32_t _scratch = 0;               // the program's memory its read callback fills
    std::map<uint32_t, Stream> _streams; // by the address of the program's OggVorbis_File
    uint64_t _uses = 0;
    std::vector<int16_t> _pcm;
    Counts _counts;
};

} // namespace reluva::nightfire
