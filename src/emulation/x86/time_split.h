// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::x86 {

/**
 * The wall clock's time split by what it went on, for finding where a
 * hosted game's time goes: its own code, the stand-ins' work by kind, and
 * the time every thread waited. A process runs one of its threads at a
 * time (Win32Process), so one split serves them all; each host thread
 * keeps its own nesting, and time is charged to the part the thread that
 * last moved between parts was in. One split at a time on a thread.
 */
class TimeSplit {
public:
    /** What time is spent on; a part entered inside another is the inner one's alone. */
    enum Part : uint8_t {
        kHost,     // the host's own code, outside the program
        kGuest,    // the program's code, in the emulator
        kNative,   // the stand-ins without a part of their own
        kDirect3D, // DirectX's methods, but for the parts below
        kVertices, // Direct3D's vertices transformed, lit or shaded
        kDrawing,  // Direct3D's draws: set up, queued, or drawn on this thread
        kDrawWait, // waiting for the draw threads, or the GPU
        kPresent,  // a frame shown
        kSound,    // DirectSound's methods
        kIdle,     // every thread waiting
    };
    static constexpr size_t kParts = 10;
    /** Nanoseconds from any fixed point, never going back. */
    using Clock = std::function<uint64_t()>;

    /** A split by `clock`; without one, the steady clock's. */
    explicit TimeSplit(Clock clock = {});

    /**
     * From now on time goes to `part`, on the calling thread, until the
     * leave() that matches.
     * @param label Which stand-in it is, from 1 (the processor's native
     *     functions, by Cpu::nativeNameAt()): kNative's time is also
     *     charged to it, for labelled(). 0 keeps the label it's inside.
     */
    void enter(Part part, uint32_t label = 0);
    /** Back to the part the matching enter() was inside. */
    void leave();
    /**
     * The calling thread has its turn again (Win32Process's scheduler):
     * from now on time goes to the part it's in, not the one the thread
     * before it left the split in.
     */
    void resumed();

    /** Nanoseconds spent on each part, by Part, the one now up to now. */
    std::array<uint64_t, kParts> spent() const;
    /** kNative's nanoseconds by label, the one now up to now; index 0 unlabelled. */
    std::vector<uint64_t> labelled() const;
    /** Its name, for a report. */
    static const char *name(Part part);

    /** enter() and leave() around a block; nothing with no split. */
    class Scope {
    public:
        /** Enters `part` of `split`, if there's one. */
        Scope(TimeSplit *split, Part part, uint32_t label = 0) : _split(split) {
            if (_split) [[unlikely]]
                _split->enter(part, label);
        }
        ~Scope() {
            if (_split) [[unlikely]]
                _split->leave();
        }
        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;

    private:
        TimeSplit *_split;
    };

private:
    // What went on `_current` since `_since`, charged to it.
    void charge(uint64_t now);

    Clock _clock;
    Part _current = kHost;
    uint32_t _label = 0; // the current part's
    uint64_t _since = 0;
    std::array<uint64_t, kParts> _spent{};
    std::vector<uint64_t> _labelled; // kNative's, by label
};

} // namespace reluva::x86
