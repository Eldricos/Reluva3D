// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/euts/script.h"

#include "common/fs.h"
#include "engines/awe/game/conditions.h"

#include <cstdlib>
#include <tuple>
#include <utility>

namespace reluva::awe::euts {

bool verb(GameState &state, const std::vector<std::string> &words, std::string &then) {
    if (words.empty() || fs::toLower(words[0]) != "shuffle")
        return false;
    // (0x409c40) Each part tested as "talk <conversation> <letter + i>" (heard); then
    // the C library's rand() modulo n until a part not heard, or once if
    // all were.
    const std::string conversation = words.size() > 1 ? words[1] : std::string();
    const char first = words.size() > 2 && !words[2].empty() ? words[2][0] : 'a';
    const int n = words.size() > 3 ? std::atoi(words[3].c_str()) : 0;
    if (n <= 0)
        return true;
    std::vector<bool> heard(static_cast<size_t>(n));
    bool all = true;
    for (int i = 0; i < n; i++) {
        heard[size_t(i)] = testCondition("talk " + conversation + " " + std::string(1, char(first + i)), state);
        all &= heard[size_t(i)];
    }
    int pick = std::rand() % n;
    while (!all && heard[size_t(pick)])
        pick = std::rand() % n;
    then = "talk " + conversation + " " + std::string(1, char(first + pick));
    return true;
}

bool condition(const GameState &state, const std::vector<std::string> &words, bool &holds) {
    if (!words.empty() && words[0] == "notevalid") {
        // 0x408cbd: an instruction in the notebook not done yet.
        holds = state.notesLeft && state.notesLeft();
        return true;
    }
    if (!words.empty() && words[0] == "fosvalid") {
        // 0x408c3f: the Finger of Suspicion has a hint to give.
        holds = state.fingerHints && state.fingerHints();
        return true;
    }
    if (words.empty() || words[0] != "eventsleft")
        return false;
    // The number read from the whole word, so 0 after a '<' or '>', as
    // the game reads it; the one use is "eventsleft 1".
    const std::string a = words.size() > 1 ? words[1] : std::string();
    const int n = std::atoi(a.c_str());
    const int left = state.eventsLeft ? state.eventsLeft() : -1;
    holds = !a.empty() && a[0] == '<' ? left < n : !a.empty() && a[0] == '>' ? left > n : left == n;
    return true;
}

std::string stopwatch(const GameState &state, const std::string &scene) {
    if (scene.empty())
        return {};
    const std::string s = fs::toLower(scene);
    auto in = [&](const char *name) { return s.find(name) != std::string::npos; };
    auto holds = [&](const std::string &c) { return testCondition(c, state); };
    // The place's tags and its line in gen_timing, by the scene; timed to
    // the summit's ladder, but the tunnels' to the cutters' cave.
    std::string key;
    int line = 0;
    std::string to = "ext.islandsummit_ladderdeck 3 0";
    if (in("ext.ledges_ledges01"))
        key = "ledges", line = 2;
    else if (in("ext.bathingbeach_beach01"))
        key = "beach", line = 3;
    else if (in("ext.entrance_entryway"))
        key = "hotel", line = 4;
    else if (in("ext.tennis_court01"))
        key = "tennis", line = 5;
    else if (in("ext.monastery_sanctuary"))
        key = "sanctuary", line = 6;
    else if (in("ext.monastery_interior"))
        // The tunnel's, once the ruins are timed and it's begun.
        std::tie(key, line) = holds("tag ruins_timing 2, tag ruinstunnel_timing >0") ? std::pair{"ruinstunnel", 8}
                                                                                     : std::pair{"ruins", 7};
    else if (in("ext.monastery_tunneldoor") || in("ext.tunnels_monastery01"))
        key = "ruinstunnel", line = 8, to = "ext.tunnels_cutterscave01 3 0";
    else if (in("int.smugglersend_basement01") || in("ext.tunnels_smugglersend01"))
        key = "pubtunnel", line = 9, to = "ext.tunnels_cutterscave01 3 0";
    const std::string timing = "tag " + key + "_timing ";
    const std::string said = "talk gen_timing " + std::to_string(line);
    if (!key.empty() && holds(timing + "2"))
        return said; // timed already
    if (key.empty() || !holds(timing + "1"))
        return "talk gen_poirotadd 8";
    // There and back, the seventh timing's remark after.
    std::string run = "fade out, tag total_timing +1, " + timing + "+1, savescene this, scene " + to + ", fade in, " +
                      said + ", fade out, gotoscene, fade in";
    if (holds("tag total_timing 7"))
        run += ", talk gen_timing 10";
    return run;
}

} // namespace reluva::awe::euts
