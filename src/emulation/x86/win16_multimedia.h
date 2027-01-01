// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/general_midi.h"
#include "audio/mixer.h"
#include "emulation/x86/win16.h"
#include "emulation/x86/win16_user.h"

#include <cstdint>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

class WavePlayback;

namespace mci {
class State;
} // namespace mci

/**
 * MMSYSTEM, Windows 3.1's multimedia functions, for a 16-bit program:
 * waveOut, sndPlaySound and MCI's `waveaudio` and `sequencer`, played
 * through the mixer (docs/common/x86/win16-multimedia.md). Without this
 * object the program finds no such library.
 */
class Win16Multimedia {
public:
    /**
     * Gives `process` the functions; it, `user` and the mixer have to
     * outlive this. It takes Win16User::watch.
     * @param instruments What MIDI files play on; FM voices if there are none given.
     */
    Win16Multimedia(Win16Process &process, Win16User &user, audio::Mixer &mixer,
                    std::shared_ptr<const audio::MidiInstruments> instruments = nullptr);
    ~Win16Multimedia();
    Win16Multimedia(const Win16Multimedia &) = delete;
    Win16Multimedia &operator=(const Win16Multimedia &) = delete;

private:
    using Arguments = Win16Process::Arguments;
    class MciHost;

    // How a program asked to be told things about a device.
    struct Callback {
        uint32_t type = 0; // waveOutOpen's flags for it; 0: it isn't
        uint32_t target = 0;
        uint32_t instance = 0; // the program's own number, given to its function
    };
    struct Wave {
        std::unique_ptr<WavePlayback> playback;
        Callback callback;
    };

    void provide(std::string_view name, std::initializer_list<uint8_t> sizes,
                 std::function<uint32_t(const Arguments &a)> function);
    void provideWaves();
    void provideMci();

    uint32_t openWave(const Arguments &a);
    uint32_t writeWave(Wave &wave, FarPointer header);
    // Says that buffers are done with, first in their headers.
    void finish(uint16_t handle, const Callback &callback, const std::vector<uint32_t> &headers);
    void tell(uint16_t handle, const Callback &callback, uint16_t message, uint32_t parameter);
    int watch();

    bool playSound(FarPointer name, uint16_t flags);
    std::vector<uint8_t> findSound(FarPointer name, uint16_t flags) const;
    bool isSounding() const;
    void stopSound();

    Win16Process &_process;
    Win16User &_user;
    Cpu16 &_cpu;
    audio::Mixer &_mixer;
    std::map<uint16_t, Wave> _waves;             // by handle
    uint32_t _volume = 0xffffffff;               // waveOut's, for all of them
    audio::SoundHandle _sound = audio::kNoSound; // sndPlaySound's
    uint32_t _soundStarted = 0;
    uint32_t _soundLength = 0; // milliseconds; 0: none
    bool _soundLoops = false;
    std::unique_ptr<MciHost> _mciHost;
    std::unique_ptr<mci::State> _mci;
};

} // namespace reluva::x86
