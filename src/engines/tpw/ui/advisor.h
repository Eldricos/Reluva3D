// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/archive.h"
#include "common/types.h"
#include "engines/tpw/sound_effects.h"
#include "engines/tpw/ui/model_view.h"
#include "engines/tpw/ui/ui_model.h"
#include "graphics/soft3d/rasterizer.h"

#include <cstdint>
#include <deque>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tpw {

/**
 * The advisor in the park: a blue creature at the bottom right, who
 * pops up and says a line of the speech bank as the player first does
 * something, as the recording has him. See
 * docs/engines/tpw/games/simcoaster/systems/advisor.md.
 */
class Advisor {
public:
    /** What sets him off, each once a park. */
    enum class Cue {
        kBuyWindow,      // the Buy window opened
        kChallenges,     // the objectives' Challenges tab
        kVisitorStats,   // Visitor Statistics opened
        kResearchLab,    // the Research Lab opened
        kPathTool,       // the path tool chosen
        kPlacing,        // an attraction bought, to be placed
        kMissionDone,    // the first mission's done
        kRideWindow,     // a ride's window opened
        kSideshowWindow, // a sideshow's
        kShopWindow,     // a shop's
        kStaffWindow,    // a member of staff's
        kRenameWindow,   // an attraction being renamed
        kMessageCenter,  // the Message Center opened
        kParkAwards,     // the Park Awards
        kPlaced,         // an attraction put down
        kBuyFacility,    // the Buy window's facilities
    };
    /** Where he stands on the 640 × 480 screen, his head where the recording has it at 3:02 (inferred); his feet run off its foot. */
    static constexpr ScreenRect kPlace{485, 300, 160, 220};

    /** Reads the world's advisor (`levels/science/advisor/Advisor_SCI.MD2`) and the speech bank. */
    Error load(const SearchSet &files, const std::string &worldFolder);
    /** Where he speaks; nullptr to say nothing aloud, his lines timed as if he did. */
    void setMixer(audio::Mixer *mixer) { _mixer = mixer; }
    /** Turned off (Options' "Advisor"), he says nothing, and stops what he's saying. */
    void setEnabled(bool enabled);
    /** Says the cue's line, the first time it comes, after any he's saying. */
    void cue(Cue cue);
    /** Says a line of the speech bank, every time, after any he's saying. */
    void say(uint32_t line);
    /** Brings him on by `ms`: his line said, the next begun. */
    void advance(uint32_t ms);
    bool talking() const { return _line != 0; }
    /**
     * Shows him for `ms` holding one of his props (`Award_ribbon03`,
     * `Ticket`), saying nothing, as he holds an award's ribbon before
     * it flies off (the second recording's `ch012` 14:01).
     */
    void present(const std::string &prop, uint32_t ms);
    /** Whether he's showing a prop. */
    bool presenting() const { return _prop >= 0 && _clock < _presentUntil; }
    /** Draws him while he talks or holds a prop. */
    void draw(Surface &screen) const;
    /**
     * Draws one of his props alone, facing us, over what's there: its
     * middle at (x, y), `height` pixels from its foot to its top, turned
     * about its upright by `turn` and over in the screen's plane by `roll`
     * (radians, anticlockwise). Nothing if he has no such prop.
     */
    void drawProp(Surface &screen, const std::string &prop, int x, int y, int height, float turn = 0,
                  float roll = 0) const;
    /** The lines he has begun, by their numbers in the speech category, in order. */
    const std::vector<uint32_t> &said() const { return _said; }
    /** The cues he's had, and so won't say again; set as a saved game left them. */
    const std::set<Cue> &cued() const { return _cued; }
    void setCued(std::set<Cue> cued) { _cued = std::move(cued); }
    /** The line a cue says. */
    static uint32_t lineOf(Cue cue);
    /** The line a mission's briefing says (its number counts from 0), each time it shows; 0 for none. */
    static uint32_t briefingLine(int mission);
    /** The line a mission done says; 0 where it isn't known. */
    static uint32_t missionDoneLine(int mission);
    /** Said as the briefing turns to its details page, and as a challenge's details show. */
    static constexpr uint32_t kDetailsLine = 1120;
    static constexpr uint32_t kChallengeLine = 1034;

private:
    void start(uint32_t line);
    int meshNamed(const std::string &name) const;

    LoadedModel _model;
    bool _loaded = false;
    std::vector<bool> _shown; // by the model's meshes: his body, not his props
    int _prop = -1;           // the mesh he holds out; -1 none
    uint32_t _presentUntil = 0;
    int _talkAnimation = -1;
    SoundEffects _speech;
    bool _speechLoaded = false;
    bool _enabled = true;
    audio::Mixer *_mixer = nullptr;
    std::set<Cue> _cued;
    std::deque<uint32_t> _waiting;
    uint32_t _line = 0; // the line he's saying; 0 for none
    audio::SoundHandle _sound = audio::kNoSound;
    uint32_t _clock = 0;
    uint32_t _lineStarted = 0;
    std::vector<uint32_t> _said;
    mutable soft3d::Rasterizer _rasterizer;
};

} // namespace reluva::tpw
