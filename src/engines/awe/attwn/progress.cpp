// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/attwn/progress.h"

#include "engines/awe/attwn/script.h"
#include "engines/awe/game/conditions.h"

#include <algorithm>
#include <initializer_list>

namespace reluva::awe::attwn {

namespace {

// Items found, those used up since too.
int64_t countFound(const GameState &state, std::initializer_list<const char *> items) {
    return std::count_if(items.begin(), items.end(), [&](const char *item) { return state.itemState(item) != 0; });
}

// Everything in place for the projector's switch to play the last film and
// the credits (script.cpp's machine): the story itself is gone by the time
// they're over.
int64_t finished(const GameState &state) {
    return actNumber(state) == 102 && tagged(state, "projector_moviehello") && tagged(state, "projector_bulb") &&
           !tagged(state, "projector_moviehome") && !tagged(state, "screenup");
}

// The four who each want something, and open up once given it. Nothing else
// raises these four's.
int64_t gifts(const GameState &state) {
    int64_t count = 0;
    for (const char *tag : {"suspicion_armstrong", "suspicion_brent", "suspicion_mackenzie", "suspicion_wargrave"})
        count += tagNumber(state, tag) > 0;
    return count;
}

int64_t invitations(const GameState &state) {
    return countTagged(state, {"read_armstrongsletter", "read_bloresletter", "read_brentsletter", "read_lombardsletter",
                               "read_mackenziesletter", "read_marstonstelegram", "read_rogersletter",
                               "read_verasletter", "read_wargravesletter"});
}

int64_t books(const GameState &state) {
    return countTagged(state, {"read_bookbeekeep", "read_bookbirddev", "read_bookhisdev", "read_booknavpan",
                               "read_bookrobdi", "read_booksafepass", "read_booksailflo"});
}

int64_t cards(const GameState &state) {
    return countFound(state, {"cardlightonsubject", "cardoldbones", "cardpoolresources", "cardrowyourboat",
                              "cardtakeair", "cardtalkischeap"});
}

int64_t gramophone(const GameState &state) {
    return countTagged(state,
                       {"gramophone_needle", "gramophone_replacerecord", "gramophone_tube1", "gramophone_tube2"}) == 4;
}

} // namespace

std::vector<ProgressFact> progressFacts() {
    return {
        {"story.act", actNumber},
        {"story.finished", finished},
        {"story.lombard-saved", [](const GameState &s) { return int64_t(tagged(s, "9a_lombardsaved")); }},
        {"story.vera-saved", [](const GameState &s) { return int64_t(tagged(s, "10a_verasaved")); }},
        {"guests.gifts", gifts},
        {"guests.keyholes",
         [](const GameState &s) { return countTagged(s, {"keyhole_lombard", "keyhole_mac", "keyholearmstrong"}); }},
        {"evidence.rhyme", [](const GameState &s) { return int64_t(tagged(s, "rhyme")); }},
        {"evidence.invitations", invitations},
        {"evidence.books", books},
        {"evidence.cards", cards},
        {"evidence.telegram", [](const GameState &s) { return int64_t(tagged(s, "read_decodedmessage")); }},
        {"evidence.fingerprints",
         [](const GameState &s) { return countTagged(s, {"compare_brent", "compare_marston", "compare_rogers"}); }},
        {"puzzle.bookcase", [](const GameState &s) { return int64_t(tagged(s, "bookcasesolved")); }},
        {"puzzle.safe", [](const GameState &s) { return int64_t(tagged(s, "safecombodone")); }},
        {"puzzle.deposit-boxes", [](const GameState &s) { return int64_t(tagged(s, "depositboxsolved")); }},
        {"machine.parlor-radio", [](const GameState &s) { return int64_t(machineReady(s, "parlorradio")); }},
        {"machine.safe-radio", [](const GameState &s) { return int64_t(tagged(s, "owenswarning")); }},
        {"machine.gramophone", gramophone},
        {"machine.projector", [](const GameState &s) { return int64_t(tagged(s, "projector_bulb")); }},
        {"machine.apple-press", [](const GameState &s) { return countFound(s, {"juiceglass", "ciderglass"}); }},
        {"machine.generator", [](const GameState &s) { return int64_t(tagged(s, "generatorfixed")); }},
        {"island.bees", [](const GameState &s) { return int64_t(tagged(s, "smokerused")); }},
        {"island.goats", [](const GameState &s) { return int64_t(tagged(s, "thicketgone")); }},
        {"island.beacon", [](const GameState &s) { return countFound(s, {"homingbeacon"}); }},
    };
}

} // namespace reluva::awe::attwn
