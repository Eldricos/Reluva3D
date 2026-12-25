// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/place.h"
#include "engines/carmen/formats/program.h"
#include "engines/carmen/formats/saved_case.h"
#include "engines/carmen/formats/text.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/places.h"
#include "engines/carmen/game_data.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::carmen {

/** Picks one of a few things at random, but none that has been picked before till all have. */
class Variety {
public:
    static constexpr int kMost = 16;

    /**
     * @param count How many there are; the first of them is 0.
     * @param but One not to pick, if there's any other left.
     */
    int pick(Chance &chance, int count, int but = -1);
    /** Has one be taken as picked. */
    void take(int which) { _picked = uint16_t(_picked | 1U << which); }
    /** Has one be picked again as if it hadn't been. */
    void putBack(int which) { _picked = uint16_t(_picked & ~(1U << which)); }
    void clear() { _picked = 0; }

    /** Which have been picked, a bit for each. */
    ///@{
    uint16_t picked() const { return _picked; }
    void setPicked(uint16_t picked) { _picked = picked; }
    ///@}

private:
    uint16_t _picked = 0;
};

/** What a run of the game goes round, from one case to the next. */
struct Varieties {
    Variety thieves;
    Variety warnings;
    Variety accomplices;
    Variety voices;
    Variety henchmen;
    Variety cries;
};

/** Who or what can be asked about the thief at a place, in the order of the menu. */
enum Source { kWitness, kInformant, kScanner, kSources };

/** What a source has to say, in texts that are still to be written out. */
struct Clue {
    std::string words;
    std::string more;      // a second page, or none
    int accomplice = -1;   // which of the thief's shows up first, once
    int voice = 0;         // which of theirs is heard
    bool pictured = false; // the scanner has found the object that the next place shows, instead of words
};

/**
 * An agent's case: the thief, the trail, the hours and what's known. These
 * are its rules alone, with nothing of how it's shown; what it draws at
 * random comes in the original's order if its functions are called in the
 * original's (docs/engines/carmen/systems/case.md).
 */
class Case {
public:
    Case(const GameData &data, Places &places, Chance &chance, Varieties &varieties);

    /** Reads the phrases that every case is made with. */
    Error open();

    // The start.

    /** Chooses where something has been stolen, what, and by whom. @param solved How many cases the agent has solved. */
    Error begin(int rank, int solved);
    /** Has it as it was saved, or as it is if that can't be. The places are joined as they were then. */
    Error resume(int rank, const SavedCase &saved);
    SavedCase save() const;
    /** Chooses how many hours there are. */
    void allotHours();
    /** What the program's texts call the thief, the treasure and where it was, by their numbers. */
    const Names &names() const { return _names; }
    /** When the theft was. */
    int theftYear() const { return _theftYear; }
    int scene() const { return _scene; }

    // Travelling.

    int here() const { return _here; }
    /** Which places can be reached from there. */
    const std::vector<int> &ways() const { return _places.from(_here); }
    /** Its era, palette and country only. */
    const Place &place(int which) const { return _places[which]; }
    /** Has the agent go to a place, and gives the year they get to: the thief's, or any of the place's own time. */
    int yearAt(int place);
    /** The year they're in. */
    int year() const { return _tripYear; }
    /** Chooses how long the trip takes. */
    int tripHours();
    /** Has the agent be at a place, and the thief go on to the next if that's where they were. */
    void arrive(int place);
    /** Chooses what there's to find out there. */
    Error findClues();

    // Searching.

    /** Whether the agent has come to where the thief just left. */
    bool onTrail() const { return _here == _last; }
    /** Whether the thief is still there, as they've nowhere else to go. */
    bool cornered() const { return _here == _hideout; }
    /** Whether they've searched nowhere there yet. */
    bool firstSearch() const { return _firstSearch; }
    /** Whether the thief is found by a search. They never are by the first at a place. */
    bool finds(Source source);
    /** Searches, and gives what's found. From then on it's this source's year that a trip to the thief goes to. */
    const Clue &search(Source source);
    /** How long a search takes; the first at a place is quicker. */
    int searchHours(Source source) const { return _firstSearch || source == kScanner ? 1 : 2; }
    /** Has the search be over. */
    void endSearch(Source source);
    /** Which of the gang's henchmen shows up at the next search, if one does: once for each move of the thief's but the first. */
    std::optional<int> henchman() const;
    int cry() const { return _cry; } ///< Which of theirs is heard.
    void dismissHenchman() { _henchmanComes = false; }
    /** Whether it's early enough for a henchman to be a good sign. */
    bool early() const { return _moved <= 2; }
    /** Where the thief has gone, with the object that points there. */
    ///@{
    int hideout() const { return _hideout; }
    const Place &next() const { return _next; }
    ///@}
    /** What the scanner says when it finds that object. */
    std::string nameObject() { return any(_phrases.finds) + _next.shown.name; }

    // The clock.

    int hours() const { return _hours; }
    void spend(int hours) { _hours = std::max(_hours - hours, 0); }

    // The evidence.

    /** What the agent has entered for a trait, from 1, or 0 for nothing. */
    int evidence(int trait) const { return _evidence[size_t(trait)]; }
    /** Goes on to the next that it can be, and after the last to nothing. */
    void changeEvidence(int trait);
    /** The words for it, or none. */
    std::string evidenceWords(int trait) const;
    bool anyEvidence() const;
    /** Every suspect that it's all true of. */
    std::vector<int> matches() const;

    /** Whom there's a warrant for. */
    ///@{
    std::optional<int> warrant() const { return _warrant; }
    void setWarrant(std::optional<int> suspect) { _warrant = suspect; }
    ///@}
    int thief() const { return _thief; }
    const Suspect &suspect(int which) const { return _data.program().suspects().at(size_t(which)); }
    /** Has the thief be at large, so that they can come up again before the others have. */
    void letGo() { _varieties.thieves.putBack(_thief); }

private:
    /** Lists of phrases, all in CAR4.DAT. */
    struct Phrases {
        TextList jobs;
        std::array<TextList, kSources> nothing;  // said at a wrong place
        std::array<TextList, kSources> warnings; // each in two parts, with a danger between
        TextList dangers;
        TextList finds;                                        // what the scanner begins with
        std::array<TextList, 2> pronouns;                      // by the thief's sex
        std::array<std::array<TextList, 4>, kTraits - 1> told; // of all but the sex, by what it is
        std::array<TextList, kTraits> evidence;
    };

    std::string any(const TextList &list);
    /** Has what's true of the case from its start to its end, by the scene, the treasure and the thief. */
    void setStart(int rank, const Place &scene, int treasure);
    /** Has a source point to where the thief has gone. */
    Error pointOn(Source source, Clue &clue);
    /** The last warning and the last accomplice, not to be picked again at once. */
    struct Warned {
        int warning = -1;
        int accomplice = -1;
        int voice = -1;
    };
    /** Has a source warn that the thief is here. */
    void warn(Source source, Clue &clue, Warned &last);

    const GameData &_data;
    Places &_places;
    Chance &_chance;
    Varieties &_varieties;
    Phrases _phrases;
    Names _names;

    int _rank = 0;
    int _hours = 0;
    int _thief = 0;
    std::optional<int> _warrant;
    std::array<int, kTraits> _evidence{};
    Variety _told;     // which of the thief's traits have been
    int _treasure = 0; // which of the scene's
    int _theftYear = 0;
    int _tripYear = 0; // which the last trip went to

    // The trail.
    int _moves = 0; // how many the thief makes in all
    int _moved = 0;
    int _here = 0;
    int _scene = 0;
    int _hideout = 0; // where the thief is
    int _last = -1;   // where they were before
    Place _next;

    // What there is here.
    std::array<Clue, kSources> _clues;
    std::array<int, kSources> _years{}; // of the thief's place, by what each source has pointed to
    int _year = 0;                      // of those, the last one's
    Source _hiding = kWitness;          // where the thief is, if they're here
    bool _firstSearch = true;
    bool _henchmanComes = false;
    int _henchman = 0;
    int _cry = 0;
};

} // namespace reluva::carmen
