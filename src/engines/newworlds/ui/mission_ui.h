// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/types.h"

#include <algorithm>
#include <cctype>
#include <memory>
#include <string>

// What a mission's files (mission*.cpp, Mission's parts, and the missions
// page's) share: the notes' colours, the panels' layout, the side's bees.

namespace reluva::newworlds {

constexpr Color kHeadingColor{255, 220, 90};
constexpr Color kTextColor{230, 230, 230};
constexpr Color kNoteColor{150, 160, 190};
constexpr int kPanelMargin = 12; // round the page's panel, and inside it

// The game's panels (GameUi::drawPanel) round lines of text: the title
// bar and frame 30 pixels high besides the lines, the first line 15 under
// the panel's top, the lines 12 in from its sides.
constexpr int kPanelTitleH = 30;
constexpr int kPanelFirstLine = 15;
constexpr int kPanelInset = 12;

// The room the game's words have where it cuts them, in fe5pt (the
// translation check holds a pack's lines to the same): a briefing page's
// text under its heading, the COMMUNICATIONS panel's message, and each
// of the COMMAND panel's objective rows.
constexpr int kBriefingTextW = 160;
constexpr int kBriefingTextH = 108;
constexpr int kCommsTextW = 232;
constexpr int kCommsTextH = 46;
constexpr int kCommandTextW = 244;
constexpr int kCommandRowH = 42;
// The mission's title on COMMAND, one line from the panel's x + 55 to its
// right edge, 320 on (mission_hud.cpp's kCommandW).
constexpr int kCommandTitleW = 320 - 55;

// Lines of `lh` pixels each room draws (none for a font with no line
// height): a message's below its sender's line and a line's gap.
constexpr int briefingLines(int lh) {
    return lh > 0 ? kBriefingTextH / lh : 0;
}
constexpr int commsLines(int lh) {
    return lh > 0 ? std::max(0, kCommsTextH / lh - 1) : 0;
}
constexpr int commandLines(int lh) {
    return lh > 0 ? kCommandRowH / lh : 0;
}

// An objective's row, as the COMMAND panel and the mission's report give it.
inline std::string objectiveRow(const std::string &text, bool complete) {
    return "MISSION OBJECTIVE: " + text + (complete ? " - COMPLETE" : " - INCOMPLETE");
}

constexpr int kTricorderTiles = 16; // tiles across the small Tricorder at its closest (X4)
// The briefings' relief turns about 3 degrees a second (radians per
// millisecond); the Tricorder's Relief orbit view alike.
constexpr float kBriefingTurn = 0.05f / 1000;

// JUMP TO's left column (docs/engines/newworlds/systems/interface.md#the-colony-overview): per race, the type
// whose portrait each slot shows: the hub, the mining stations, the
// defensive weapons, the defensive artillery, the fighting vehicles.
constexpr int kJumpIcons[3][5] = {{23, 45, 80, 83, 56}, {28, 52, 54, 82, 40}, {43, 65, 81, 84, 64}};

inline std::string upperCase(std::string s) {
    for (char &c : s)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// A type's small portrait (lbp/gui/<side>/ptrt/...: "fapc_s"), by the
// game's type id, as STNW.exe's portrait table gives it (0x651264;
// reluva-tool exe-check compares them); "" if it has none here.
const char *portraitOf(int type);

// A name as the panels give it: upper case, a dash a space
// ("mining-station": "MINING STATION").
inline std::string upperName(std::string s) {
    std::replace(s.begin(), s.end(), '-', ' ');
    return upperCase(std::move(s));
}

// A side's bees and cargo pods (the Federation's crate, the Klingons' and
// Romulans' own), the Federation's for anyone else.
struct BeeModels {
    const char *construction;
    const char *cargo;
    const char *worker;
    const char *pod;
};

inline const BeeModels &beeModels(char side) {
    static constexpr BeeModels kFed{"geo/fed/fconbee.geo", "geo/fed/fcarb.geo", "geo/fed/workbee.geo",
                                    "geo/fed/crate_l.geo"};
    static constexpr BeeModels kKln{"geo/kln/conbee.geo", "geo/kln/kwb.geo", "geo/kln/kwb.geo", "geo/kln/kwbc.geo"};
    static constexpr BeeModels kRom{"geo/rom/rcb.geo", "geo/rom/rwbc.geo", "geo/rom/rwb.geo", "geo/rom/rc.geo"};
    return side == 'K' ? kKln : side == 'R' ? kRom : kFed;
}

// One of the game's two speech channels (docs/engines/newworlds/systems/sound.md#sounds; its stream
// player's channels 0 and 1, 0x84f0c4): 0 the announcements (buildings
// finished, objective met, low power, won or lost), 1 the officers'
// reports and the messages' own clips. A channel plays one clip at a
// time: a clip offered while one plays is dropped (0x4dee00, 0x4dee90);
// only a message's clip and won or lost cut in, which their callers do.
// Whether it started (none for no sound).
inline bool playOnChannel(audio::Mixer &mixer, audio::SoundHandle &channel, std::shared_ptr<const audio::Sound> sound) {
    if (mixer.isPlaying(channel) || !sound)
        return false;
    channel = mixer.play(std::move(sound), audio::SoundType::kSpeech);
    return channel != audio::kNoSound;
}

} // namespace reluva::newworlds
