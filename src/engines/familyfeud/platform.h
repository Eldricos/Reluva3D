// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "engines/familyfeud/ui/controls.h"
#include "engines/familyfeud/ui/host.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::familyfeud {

/** The size of the frames shown: the picture, stretched to a 4:3 screen's shape. */
///@{
constexpr int kFrameWidth = 640;
constexpr int kFrameHeight = 480;
///@}

/**
 * The picture as a frame of that size, in RGBA. A CGA screen's 320 by 200
 * pixels fill a 4:3 monitor, so each is taller than it's wide.
 */
Surface frameOf(const Surface &picture);

/** The game's host on a real System: its window, its clock, the player's controls and the mixer. */
class Platform : public Host {
public:
    /**
     * All of them have to outlive it.
     * @param mixer Null for no sound.
     * @param settings The player's bindings among them.
     * @param confirmLeaving Asks the player who wants to leave whether to, for the launcher or for good.
     */
    Platform(System &system, audio::Mixer *mixer, const Program &program,
             const std::map<std::string, std::string> &settings, std::function<bool(bool toLauncher)> confirmLeaving);

    bool left() const override { return _left; }
    void wait(const Surface &picture, int sixteenths) override;
    Key key(const Surface &picture, Asked asked) override;
    std::optional<Key> pressed(const Surface &picture, Asked asked) override;
    void play(TuneId tune) override;
    void silence() override {
        if (_mixer)
            _mixer->stop(_playing);
    }
    void startClock() override;
    void stopClock() override {
        _startedAt.reset();
        _waitEnd.reset();
    }
    uint16_t ticks() const override { return uint16_t(count()); }

private:
    uint64_t count() const;
    // While time counts, or families race to ring, a question isn't to be thought over in a pause.
    void hideInPause() { _sys.setFocusPauseScreen(FocusPauseScreen::kBlack); }
    void setAsked(Asked asked);
    void look();
    void show(const Surface &picture);

    System &_sys;
    audio::Mixer *_mixer;
    const Program &_program;
    Controls _controls;
    std::function<bool(bool)> _confirmLeaving;
    bool _left = false;
    bool _typing = false;
    bool _hadPad = false;

    uint64_t _pcTicks; // the PC's own count at _madeAt
    uint64_t _madeAt;
    std::optional<uint64_t> _startedAt; // nothing while the game's clock is stopped
    std::optional<uint64_t> _waitEnd;   // the last wait's, by count(), since the clock was set

    std::vector<uint8_t> _shown; // the picture's pixels
    Surface _frame;              // and its frame
    uint64_t _shownAt = 0;

    std::array<std::shared_ptr<const audio::Sound>, size_t(TuneId::kCount)> _tunes; // made as they're first played
    audio::SoundHandle _playing = audio::kNoSound;
};

} // namespace reluva::familyfeud
