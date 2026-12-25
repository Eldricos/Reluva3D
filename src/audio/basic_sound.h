// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/pc_speaker.h"
#include "common/types.h"

#include <string_view>
#include <vector>

namespace reluva::audio {

/**
 * What Microsoft's compiled BASIC plays on the PC speaker for its SOUND and
 * PLAY statements, note for note (docs/common/audio/pc-speaker.md). A tune's
 * tempo, octave, lengths and style stay for the next one, as they do there.
 */
class BasicSound {
public:
    /**
     * Adds SOUND's note.
     * @param frequency In Hz, 37 or more; 0 is silence.
     * @param duration In ticks of the PC's clock, 18.2 a second. A note under
     *     about a 44th of a tick is none.
     */
    Error sound(int frequency, float duration, std::vector<SpeakerNote> &out) const;
    /**
     * Adds PLAY's notes. Fails for what BASIC wouldn't play, and for X and
     * "=", which name a program's variables; the notes before are added.
     */
    Error play(std::string_view tune, std::vector<SpeakerNote> &out);
    /** Whether the last tune said the program goes on while it plays (MB) rather than waits (MF). */
    bool inBackground() const { return _inBackground; }

private:
    void addNote(int frequency, int length, int dots, std::vector<SpeakerNote> &out) const;

    enum class Style { kNormal, kLegato, kStaccato };
    int _tempo = 120; // quarter notes a minute
    int _length = 4;  // 1 for a whole note, 4 for a quarter...
    int _octave = 4;  // 0-6
    Style _style = Style::kNormal;
    bool _inBackground = false;
};

} // namespace reluva::audio
