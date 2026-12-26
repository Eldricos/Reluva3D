// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/iso9660.h"
#include "emulation/x86/cpu.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::dos {

/**
 * MSCDEX's answers to a program and its CD drives
 * (docs/common/dos/mscdex.md), at interrupt 2Fh's 15xxh: the drives'
 * count, letters and check, the version, the volume descriptors (1505h)
 * and the device driver's requests (1510h): its status, sizes and
 * sectors, read from the disc's image. The drives' files are DOS's, as
 * any drive's. No audio.
 */
class Mscdex {
public:
    /** The CD drives' letters, in capitals, in order. */
    explicit Mscdex(std::string drives) : _drives(std::move(drives)) {}

    /** The disc in `drive`: its data track's image, for its sectors. */
    Error insert(char drive, const IsoTrack &track);
    /**
     * A disc in `drive` whose files are a folder's, with no image: its
     * volume descriptors made up (ISO 9660's primary one with `label`,
     * and the set's terminator), `sectors` long, its other sectors zeros.
     */
    void insertVolume(char drive, const std::string &label, uint32_t sectors);
    /** Where the driver's header goes, a real-mode address below 1 MB, for request 00h. */
    void setHeader(uint32_t linear) { _header = linear; }
    /** Writes the driver's header there; once the processor's memory is set. */
    void start(x86::Cpu &cpu) const;

    /** Sees to interrupt 2Fh's 15xxh; false for the rest. `real`: from real mode, offsets 16 bits. */
    bool interrupt(x86::Cpu &cpu, bool real);
    /** Called with AX for a 15xxh function, or 1510h's command (AX 1510h, high byte the command), that isn't supported. */
    std::function<void(uint16_t ax)> onUnsupported;

private:
    struct Disc {
        IsoTrackReader reader;
        uint32_t sectors = 0;
        std::vector<uint8_t> descriptors; // without an image: sectors 16 and 17
        Error read(uint32_t first, uint32_t count, uint8_t *to);
    };
    void request(x86::Cpu &cpu, char drive, uint32_t header);
    uint16_t ioctlInput(x86::Cpu &cpu, Disc *disc, uint32_t block) const;

    std::string _drives;
    std::map<char, std::unique_ptr<Disc>> _discs;
    uint32_t _header = 0xf1000;
};

} // namespace reluva::dos
