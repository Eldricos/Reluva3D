// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/directx/sound3d.h"
#include "emulation/x86/win32.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace reluva::audio {
struct Environment;
class OutputStream;
} // namespace reluva::audio

namespace reluva::x86 {

struct SoundCard;

class SoundLines;

/**
 * DirectSound (DSOUND.dll's DirectSoundCreate and DirectSoundEnumerateA,
 * up to DirectX 5's interfaces) for the programs that use it, written from
 * Microsoft's documentation and SDK headers: one sound card mixing in
 * software, its buffers in the process's memory where the program writes
 * them (Lock, Unlock), and DirectSound 3D's buffers and listener
 * (sound3d.h).
 *
 * A buffer's play position follows the process's clock at its frequency,
 * so programs that stream into a buffer or wait for one to end see it
 * move whether or not anything is heard. What's heard is the card's mix,
 * output(), read from each playing buffer's memory as it plays. DirectX
 * 8's DirectSound is there once asked for (provideVersion8).
 */
class DirectSound {
public:
    /**
     * Provides DSOUND.dll's functions to `process`. Their stand-ins point
     * into this object, so it has to outlive the program's use of them;
     * output() goes silent once it's gone. The card's wave volume is
     * `lines`'s, or its own without.
     */
    explicit DirectSound(Win32Process &process, std::shared_ptr<SoundLines> lines = nullptr);
    ~DirectSound();

    /**
     * Provides DirectSoundCreate8 too, the classes to CoCreateInstance,
     * buffers' position notifications, and the rest of DSOUND.dll, for a
     * program of DirectX 8 or later; call it once, before the program is
     * loaded. It's asked for, not always there, as its interfaces take room
     * in the process's memory: the programs without it keep the addresses
     * their tests' records have. An engine setting
     * Win32Process::createComObject itself does so first.
     */
    void provideVersion8();

    /**
     * The card's output: every playing buffer mixed at its play position,
     * for audio::Mixer::playOutput. It reads the process's memory on the
     * mixer's thread.
     */
    std::shared_ptr<audio::OutputStream> output();
    /** How 3D buffers fall off with distance (Rolloff::kInverse unless set). */
    void setRolloff(Rolloff rolloff);
    /**
     * 3D buffers placed for headphones (audio::Binaural), each ear
     * hearing a sound as a head would bring it, in place of the
     * speakers' pan. Off unless set.
     */
    void useHeadphones(bool on);
    /**
     * A card that mixes and places `buffers` of the program's buffers
     * itself (none unless set), for programs that use 3D sound only on
     * one. They are heard as the others are, and give the interfaces of
     * the card's own property sets.
     */
    void offerHardware(uint32_t buffers);
    /**
     * A card with Aureal's A3D 1: its class makes a DirectSound object,
     * which has A3D's interfaces too and is heard as any other.
     */
    void offerA3d();
    /**
     * Tells the program its machine has `card` (none: the generic card, as
     * without the call): what GetCaps gives, the buffers it mixes and
     * places itself, and its EAX and A3D.
     */
    void useCard(const SoundCard *card);
    /**
     * What a program streaming into its buffers has kept up with, by blocks
     * of 256 bytes: those played, those played again without having been
     * written since, and of these the ones with something in them, and when
     * (by the process's clock, the first thousand). 3D buffers aren't
     * counted, as each holds a sound to be played again.
     */
    struct Freshness {
        uint64_t blocks = 0;
        uint64_t stale = 0;
        uint64_t staleAudible = 0;
        std::vector<uint64_t> staleAudibleMs;
    };
    /**
     * Counts blocks' freshness from here on, and plays a streamed buffer's
     * stale ones (one written past its size) as silence. A card plays them
     * as they are, heard as a stutter when the program stalls.
     */
    void silenceStale();
    Freshness freshness() const;
    /** Where the listener is: what 3D buffers' sounds are reflected by (null, nothing). */
    void setEnvironment(const audio::Environment *environment);
    /** Buffers made so far (duplicates too), and those playing now. */
    ///@{
    size_t buffersMade() const;
    size_t buffersPlaying() const;
    ///@}

    struct State;

private:
    std::shared_ptr<State> _s;
};

} // namespace reluva::x86
