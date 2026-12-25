// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/game/investigation.h"
#include "engines/carmen/tools/player.h"
#include "graphics/draw.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::carmen {

/**
 * An agent at work on cases in the Chronoskimmer, played by one who knows
 * where the thief is and who they are. What they do is given in steps
 * first; each comes when the game waits for it. What goes wrong ends the
 * game with an error, as an Ending.
 */
struct Sleuth {
    /** Of a menu's small buttons, the ones it starts with, and the one that says yes. */
    enum Small { kBack, kFirst, kSecond, kThird, kYes = 5 };
    static constexpr int kToday = 2001;
    static constexpr uint64_t kTap = 10; // that a button's held, which takes longest to play

    const GameData &data;
    Player player;
    Agency agency;
    std::map<std::string, std::string> settings;
    std::optional<Screen> screen;
    std::optional<Sounds> sounds;
    std::optional<Windows> windows;
    Chance chance;
    Places places;
    Varieties varieties;
    std::optional<Dashboard> dashboard;
    std::optional<Case> theCase;
    std::set<uint16_t> heard;
    bool showAnswer = true;

    using Step = std::function<void()>;
    std::deque<Step> steps; // what the player still does, each when the game waits for it
    uint64_t now = 0;

    /** @param saves The folder their agency's in, with nothing in it but what's been written there before. */
    Sleuth(const GameData &game, const std::filesystem::path &saves, const Agent &agent, uint32_t seed)
        : data(game), agency(saves), chance(seed) {
        must(agency.hire(agent));
        agency.signIn(agent);
        screen.emplace(player, data, settings);
        must(screen->open());
        sounds.emplace(player, data, settings);
        windows.emplace(*screen, *sounds);
        must(places.open(data.file(DataFile::kPlaces), chance));
        dashboard.emplace(*screen, *sounds, chance, *windows);
        theCase.emplace(data, places, chance, varieties);
        must(theCase->open());
        next();
        listen();
    }

    static void must(const Error &err) {
        if (err)
            throw Ending{err};
    }

    // Goes on with the steps, each once the game has shown the pointer for a while, which it does only as it waits for
    // the player; leaves if it still waits after them.
    static constexpr uint64_t kThinking = 600;
    void next() {
        constexpr uint64_t kLook = 50;
        constexpr uint64_t kLongest = 300000;
        const uint64_t time = player.getMillis();
        if (!screen->pointerShown())
            _hidden = time;
        if (time > _last + kLongest)
            must(Error::fail("The game waits for something else than it should"));
        if (time < _hidden + kThinking)
            return player.at(time + kLook, [this] { next(); });
        _hidden = _last = now = time;
        if (steps.empty())
            return player.leave(now);
        const Step step = std::move(steps.front());
        steps.pop_front();
        step();
        player.at(time + kLook, [this] { next(); });
    }
    void listen() {
        for (const uint16_t id : sounds->playing())
            heard.insert(id);
        player.at(player.getMillis() + 40, [this] { listen(); });
    }

    Sleuth &then(Step step) {
        steps.push_back(std::move(step));
        return *this;
    }
    // Has a step do some more before those after it.
    void first(const std::function<void()> &more) {
        std::deque<Step> later;
        std::swap(later, steps);
        more();
        std::ranges::move(later, std::back_inserter(steps));
    }

    Sleuth &small(int button) {
        return then([this, button] { player.click(now, 175, button ? 40 + 16 * (button - 1) : 131, kTap); });
    }
    Sleuth &large(int button) {
        return then([this, button] { player.click(now, 176 + 38 * button, 179, kTap); });
    }
    Sleuth &key(uint32_t key) {
        return then([this, key] { player.press(now, key); });
    }
    // The mouse out of the way of what's looked at.
    Sleuth &away() {
        return then([this] { player.move(now, 319, 199); });
    }
    Sleuth &goOn(int times) {
        for (int i = 0; i < times; ++i)
            small(kBack);
        return *this;
    }

    // The Chief's alert and the hours, then the trip there.
    Sleuth &begin() { return goOn(4); }
    Sleuth &travel(const std::function<int()> &where) {
        return large(kTravel).then([this, where] {
            first([&] { small(1 + int(std::ranges::find(theCase->ways(), where()) - theCase->ways().begin())); });
        });
    }
    // Follows the thief to the end of the trail.
    Sleuth &follow() {
        return then([this] {
            if (!theCase->cornered())
                first([&] { travel([this] { return theCase->hideout(); }).follow(); });
            else if (!theCase->hours())
                must(Error::fail("There were no hours left to find the thief in"));
        });
    }
    // Finds them there, which takes a first search.
    Sleuth &find() {
        return large(kSearch).small(1 + kWitness).goOn(1).then([this] {
            first([&] { large(kSearch).small(1 + (theCase->finds(kInformant) ? kInformant : kScanner)); });
        });
    }
    // Enters what's true of a suspect.
    Sleuth &enter(const std::function<int()> &whom) {
        return large(kData).small(kFirst).then([this, whom] {
            first([&] {
                for (int trait = 0; trait < kTraits; ++trait) {
                    const int most = trait ? 4 : 2;
                    const int presses =
                        theCase->suspect(whom()).traits[size_t(trait)] - theCase->evidence(trait) + most + 1;
                    for (int i = 0; i < presses % (most + 1); ++i)
                        small(1 + trait);
                }
                goOn(1);
            });
        });
    }
    Sleuth &wasteTime() {
        return then([this] {
            if (theCase->hours())
                first([&] { travel([this] { return theCase->ways().front(); }).wasteTime(); });
        });
    }

    // Has the case solved, to where the Chief says what comes of it.
    Sleuth &solve() {
        begin().enter([this] { return theCase->thief(); }).follow().find().goOn(4);
        return then([this] {
            first([&] { goOn(theCase->thief() ? 1 : 0); }); // the leader's needs no words about a prison
        });
    }
    // Goes on to the test, and gives answers to it, each by the word that's right.
    Sleuth &answer(const std::vector<std::function<std::string(const std::string &)>> &answers) {
        return then([this, answers] {
            TextList words;
            must(data.loadTexts(9020, words));
            Chance same = chance; // the word is the next thing it's asked for
            const std::string right = data.writeOut(words.strings.at(size_t(same.upTo(kQuestions - 1))));
            constexpr uint64_t kEach = 3000;
            uint64_t when = now;
            player.click(when, 175, 131);
            for (const auto &given : answers) {
                player.type(when += kEach, given(right));
                player.press(when + kEach / 2, key::kReturn);
            }
        });
    }

    // Doesn't want another case.
    Sleuth &noMore() { return goOn(3); }

    // Does a case with the steps; gives nothing if the game was left, as it is when there are no more.
    std::optional<Next> work() {
        try {
            return Investigation(*dashboard, *theCase, agency, kToday, showAnswer).run();
        } catch (const Ending &ending) {
            must(ending.why);
            return {};
        }
    }
    int shown(int x, int y) const { return *draw::at(player.screen(), x, y); }

private:
    uint64_t _hidden = 0; // since when the pointer has been
    uint64_t _last = 0;   // when a step was last taken
};

} // namespace reluva::carmen
