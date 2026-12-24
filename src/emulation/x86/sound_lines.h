// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace reluva::x86 {

/**
 * A sound card's lines, whose volumes the program sets by waveOut, midiOut,
 * the auxiliary devices or the mixer functions, and hears in everything
 * the line carries. They are the program's own: never the player's
 * settings, nor the computer's volume. Set on the process's threads, read
 * on any.
 */
class SoundLines {
public:
    /** Everything (the speakers), then what comes into it: waves (waveOut's, DirectSound's), MIDI, and the CD. */
    enum Line : uint8_t { kSpeakers, kWave, kMidi, kCd, kLines };

    /** Left volume in the low word, right in the high, each to 0xffff. */
    ///@{
    uint32_t volume(Line line) const { return _volumes[line]; }
    void setVolume(Line line, uint32_t volume) {
        _volumes[line] = volume;
        changed(line, false);
    }
    ///@}
    /** Whether it's muted, which keeps its volume. */
    ///@{
    bool muted(Line line) const { return _muted[line]; }
    void setMuted(Line line, bool muted) {
        _muted[line] = muted;
        changed(line, true);
    }
    ///@}

    /** How much of a line is heard at the speakers: left and right, 0 to 1. */
    std::pair<double, double> gains(Line line) const {
        std::pair<double, double> out{1, 1};
        for (const Line each : {kSpeakers, line}) {
            const uint32_t v = _muted[each] ? 0 : uint32_t(_volumes[each]);
            out.first *= (v & 0xffff) / 65535.0;
            out.second *= (v >> 16) / 65535.0;
        }
        return out;
    }
    /** Sets a sound's volume and pan to its line's, `share` (0 to 1) being its own. */
    void apply(audio::Mixer &mixer, audio::SoundHandle sound, Line line, double share = 1) const {
        const auto [left, right] = gains(line);
        const double peak = left > right ? left : right;
        mixer.setVolume(sound, int(share * peak * audio::kMaxVolume + 1e-6));
        mixer.setPan(sound, peak > 0 ? int((right - left) * audio::kMaxPan / peak) : 0);
    }

    /** Has `heard` called when a volume, or `mute` a mute, changes. It has to stay callable while this is used. */
    void onChange(std::function<void(Line line, bool mute)> heard) { _listeners.push_back(std::move(heard)); }

private:
    void changed(Line line, bool mute) const {
        for (const auto &heard : _listeners)
            heard(line, mute);
    }

    std::array<std::atomic<uint32_t>, kLines> _volumes{0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff};
    std::array<std::atomic<bool>, kLines> _muted{};
    std::vector<std::function<void(Line, bool)>> _listeners;
};

/** `lines`, or ones of its own for a device that shares none. */
inline std::shared_ptr<SoundLines> orOwnLines(std::shared_ptr<SoundLines> lines) {
    return lines ? std::move(lines) : std::make_shared<SoundLines>();
}

} // namespace reluva::x86
