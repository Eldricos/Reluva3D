// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/motoe/progress.h"

#include "engines/awe/game/story.h"

#include <algorithm>
#include <initializer_list>
#include <string_view>

namespace reluva::awe::motoe {

namespace {

bool tagged(const GameState &state, const char *tag) {
    return state.tags.count(tag) != 0;
}

int64_t tagNumber(const GameState &state, const char *tag) {
    const auto it = state.tags.find(tag);
    return it == state.tags.end() ? 0 : it->second;
}

int64_t countTagged(const GameState &state, std::initializer_list<const char *> tags) {
    return std::count_if(tags.begin(), tags.end(), [&](const char *tag) { return tagged(state, tag); });
}

// The act's number and letter: 52 for act 05B. 0 before the first.
int64_t act(const GameState &state) {
    int major = 0;
    int minor = 0;
    return parseActName(state.act, major, minor) ? major * 10 + minor : 0;
}

// Klaus thanks her for the cleaver she names; "wrongcleaver" is of the
// other, named first.
int64_t cleaver(const GameState &state) {
    if (!testCondition("talk dia_cleaver 01a ab", state))
        return 0;
    return tagged(state, "wrongcleaver") ? 2 : 1;
}

int64_t ashes(const GameState &state) {
    if (!tagged(state, "ashes_hatframedone"))
        return 0;
    return tagged(state, "triedicetongs") ? 2 : 1;
}

int64_t documents(const GameState &state) {
    return countTagged(state, {"letterthreat1", "letterthreat2", "exabible", "letterfriend", "letterchatty",
                               "letterratchett", "letterconfession", "solved_tornletter"});
}

// The magnifier's tags are "<suspect's card>=<card found>".
int64_t matches(const GameState &state) {
    return std::count_if(state.tags.begin(), state.tags.end(), [](const auto &tag) {
        return tag.first.starts_with("print") && tag.first.find('=') != std::string::npos;
    });
}

// "windraught" and "failcrate" and the like: what the scrapbook's page of
// the challenge lists for the three solutions.
int64_t mistakes(const GameState &state) {
    return countTagged(state,
                       {"failhardman", "faildarkman", "faildraught", "failkiller", "failtime", "failamerica",
                        "failsuspects", "failarbuthnot", "failcomplicity", "failuncle", "failengineer", "failcrate"});
}

struct Fact {
    std::string_view name;
    int64_t (*value)(const GameState &state);
};

constexpr Fact kFacts[] = {
    {"story.act", act},
    {"story.finished", [](const GameState &s) { return int64_t(testCondition("talk dia_lastdecision 08a ca", s)); }},
    {"market.cleaver", cleaver},
    {"market.parasol", [](const GameState &s) { return int64_t(tagged(s, "finishparasol")); }},
    {"train.eavesdropped", [](const GameState &s) { return tagNumber(s, "eavesdrop04a"); }},
    {"train.heat", [](const GameState &s) { return int64_t(tagged(s, "heatfixed")); }},
    {"train.radio", [](const GameState &s) { return int64_t(tagged(s, "barnabymovie")); }},
    {"mountain.wolves", [](const GameState &s) { return countTagged(s, {"wolf1gone", "wolf2gone"}); }},
    {"mountain.hut", [](const GameState &s) { return int64_t(tagged(s, "hutparasol")); }},
    {"puzzle.ashes", ashes},
    {"puzzle.torn-letter", [](const GameState &s) { return int64_t(tagged(s, "solved_tornletter")); }},
    {"puzzle.box", [](const GameState &s) { return int64_t(tagged(s, "puzzlebox_solved")); }},
    {"puzzle.safe", [](const GameState &s) { return int64_t(tagged(s, "safe_solved")); }},
    {"evidence.clues", [](const GameState &s) { return int64_t(tagged(s, "winclues")); }},
    {"evidence.passports", [](const GameState &s) { return int64_t(passportsHeld(s)); }},
    {"evidence.fingerprints", [](const GameState &s) { return int64_t(fingerprintsHeld(s)); }},
    {"evidence.matches", matches},
    {"evidence.shoes", [](const GameState &s) { return tagNumber(s, "shoecompare"); }},
    {"evidence.documents", documents},
    {"challenge.accepted", [](const GameState &s) { return int64_t(tagged(s, "hardon")); }},
    {"challenge.score", [](const GameState &s) { return tagNumber(s, "challengescore"); }},
    {"solution.reached",
     [](const GameState &s) {
         return countTagged(s, {"firstsolutiondone", "secondsolutiondone", "thirdsolutiondone"});
     }},
    {"solution.mistakes", mistakes},
};

} // namespace

std::vector<std::string> progressFacts() {
    std::vector<std::string> names;
    for (const Fact &f : kFacts)
        names.emplace_back(f.name);
    return names;
}

std::optional<int64_t> progressFact(const GameState &state, const std::string &name) {
    for (const Fact &f : kFacts)
        if (f.name == name)
            return f.value(state);
    return std::nullopt;
}

} // namespace reluva::awe::motoe
