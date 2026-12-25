// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

/** A text the game shows (.msg; docs/engines/jedi/games/darkforces/formats/msg.md). */
struct Message {
    int number = 0;
    int priority = 0; // 0 the most important
    std::string text; // a line break after each blank that ends a line
};

Error parseMessages(const std::vector<uint8_t> &data, std::vector<Message> &out);

/** A level in the menu's order (JEDI.LVL; docs/engines/jedi/games/darkforces/formats/lvl.md). */
struct LevelEntry {
    std::string title;
    std::string file; // the name its files have, without a kind
};

Error parseLevelList(const std::vector<uint8_t> &data, std::vector<LevelEntry> &out);

/** A cut scene (CUTSCENE.LST; docs/engines/jedi/games/darkforces/formats/cutscene-lst.md). */
struct CutScene {
    int number = 0;
    std::string archive; // the .lfd
    std::string film;    // in the archive
    int speed = 0;       // frames a second
    int next = 0;        // the scene after it; 0 for none
    int skip = 0;        // the scene after it when it is skipped; 0 for none
    int music = 0;       // the sequence in CUTMUSE.TXT to start; 0 to go on with the last
    int volume = 0;      // of the music, in hundredths of the player's
};

Error parseCutScenes(const std::vector<uint8_t> &data, std::vector<CutScene> &out);

/** What is shown before a level (BRIEFING.LST; docs/engines/jedi/games/darkforces/formats/briefing-lst.md). */
struct Briefing {
    std::string level;
    std::string archive; // the .lfd
    std::string background;
    std::string palette;
};

Error parseBriefings(const std::vector<uint8_t> &data, std::vector<Briefing> &out);

/** The music of a run of cut scenes (CUTMUSE.TXT; docs/engines/jedi/games/darkforces/formats/cutmuse-txt.md). */
struct MusicSequence {
    /** What a film's cue does to the music. */
    struct Cue {
        std::string music; // the GMD's name
        /** From which place, a part's letter and a number in it, to which. */
        ///@{
        char fromPart = 0;
        int from = 0;
        char toPart = 0;
        int to = 0;
        ///@}
    };

    int number = 0;
    std::vector<Cue> cues;
};

Error parseMusicSequences(const std::vector<uint8_t> &data, std::vector<MusicSequence> &out);

} // namespace reluva::jedi
