// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "audio/pc_speaker.h"
#include "common/system.h"
#include "engines/engine.h"
#include "engines/wof/formats/program.h"

#include <map>
#include <memory>
#include <string>

namespace reluva::wof {

/** The game's screen and its speaker, for the game and for its data viewer. */
class Output {
public:
    /**
     * @param system Must outlive it.
     * @param settings The game's, for its volume.
     */
    Output(System &system, const std::map<std::string, std::string> &settings);
    /** Ends the sound. */
    ~Output();
    /** It has the system's sound as its own. */
    ///@{
    Output(const Output &) = delete;
    Output &operator=(const Output &) = delete;
    ///@}

    /** Sets up the screen in the game's colours. Without a sound device nothing is heard, but all is well. */
    Error open();
    /** The speaker. */
    audio::PCSpeaker &speaker() { return *_speaker; }
    /** Plays one of the program's tunes, in place of the one that's playing. */
    void play(const Tune &tune) { _speaker->play(tune.notes, tune.repeat); }

private:
    System &_sys;
    audio::Mixer _mixer;
    std::shared_ptr<audio::PCSpeaker> _speaker;
    bool _heard = false;
};

} // namespace reluva::wof
