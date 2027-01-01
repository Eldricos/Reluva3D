// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/tools/script.h"

#include "common/stream.h"
#include "engines/hasbroclassic/game/saved_games.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <sstream>

namespace reluva::hasbroclassic {

namespace {

constexpr double kHeld = 0.1; // seconds a button or key is held, as a hand would

void writeShot(const std::vector<uint32_t> &pixels, const std::string &file) {
    image::Image picture;
    picture.w = Player::kWidth;
    picture.h = Player::kHeight;
    picture.rgba.resize(pixels.size() * 4);
    for (size_t i = 0; i < pixels.size(); ++i) {
        picture.rgba[i * 4] = uint8_t(pixels[i] >> 16);
        picture.rgba[i * 4 + 1] = uint8_t(pixels[i] >> 8);
        picture.rgba[i * 4 + 2] = uint8_t(pixels[i]);
        picture.rgba[i * 4 + 3] = 255;
    }
    if (!writeFile(file, image::encodeTga(picture)))
        std::fprintf(stderr, "can't write %s\n", file.c_str());
}

void doStep(Player &player, const Step &step, const std::vector<uint32_t> &picture) {
    if (step.kind == Step::Kind::kShot) {
        writeShot(picture, step.file);
        return;
    }
    Event ev;
    ev.mouseX = step.x;
    ev.mouseY = step.y;
    ev.button = MouseButton::kLeft;
    ev.key = step.key;
    ev.type = step.kind == Step::Kind::kMove      ? EventType::kMouseMove
              : step.kind == Step::Kind::kPress   ? EventType::kMouseDown
              : step.kind == Step::Kind::kRelease ? EventType::kMouseUp
              : step.kind == Step::Kind::kKeyDown ? EventType::kKeyDown
                                                  : EventType::kKeyUp;
    player.input(ev);
}

// What a sweep does now, one thing at a time: called when the game takes its
// input, so that its clicks don't pile up while a turn takes long.
void doSweep(Player &player, Sweep &sweep, double now) {
    if (now < sweep.from)
        return;
    const auto [x, y] = sweep.places[sweep.next];
    Step step{now, sweep.held ? Step::Kind::kRelease : Step::Kind::kPress, {}, x, y};
    doStep(player, step, {});
    if (sweep.held)
        sweep.next = (sweep.next + 1) % sweep.places.size();
    sweep.held = !sweep.held;
    sweep.from = now + sweep.every / 2;
}

// A key held from `at`, with Shift for a capital.
void addKey(std::vector<Step> &steps, double at, uint32_t key, bool shift) {
    if (shift)
        steps.push_back({at, Step::Kind::kKeyDown, {}, 0, 0, key::kLShift});
    steps.push_back({at, Step::Kind::kKeyDown, {}, 0, 0, key});
    steps.push_back({at + kHeld, Step::Kind::kKeyUp, {}, 0, 0, key});
    if (shift)
        steps.push_back({at + kHeld, Step::Kind::kKeyUp, {}, 0, 0, key::kLShift});
}

// Reads a sweep's places, as "x,y x,y"; false if they aren't.
bool parsePlaces(const std::string &text, std::vector<std::pair<int, int>> &places) {
    std::istringstream in(text);
    int x = 0;
    int y = 0;
    char comma = 0;
    while (in >> x >> comma >> y && comma == ',')
        places.emplace_back(x, y);
    return in.eof() && !places.empty();
}

// Reads one input or shot from args at `a`, moving it past; false if it isn't one.
bool parseStep(const std::vector<std::string> &args, size_t &a, std::vector<Step> &steps) {
    const std::string &arg = args[a];
    const auto number = [&args, a](size_t i) { return std::atoi(args[a + i].c_str()); };
    if (a + 2 >= args.size())
        return false;
    const double at = std::atof(args[a + 1].c_str());
    if (arg == "-shot") {
        steps.push_back({at, Step::Kind::kShot, args[a + 2]});
    } else if (arg == "-type") {
        double next = at;
        for (const char c : args[a + 2]) {
            // Printable keys are their lower-case ASCII (common/events.h).
            const bool capital = c >= 'A' && c <= 'Z';
            addKey(steps, next, uint32_t(capital ? c - 'A' + 'a' : c), capital);
            next += 2 * kHeld;
        }
    } else if (arg == "-key") {
        static const std::map<std::string, uint32_t> kKeys = {
            {"return", key::kReturn}, {"escape", key::kEscape}, {"backspace", key::kBackspace}, {"f1", key::kF1}};
        const auto key = kKeys.find(args[a + 2]);
        if (key == kKeys.end())
            return false;
        addKey(steps, at, key->second, false);
    } else if ((arg == "-click" || arg == "-move") && a + 3 < args.size()) {
        steps.push_back({at, Step::Kind::kMove, {}, number(2), number(3)});
        if (arg == "-click") {
            steps.push_back({at, Step::Kind::kPress, {}, number(2), number(3)});
            steps.push_back({at + kHeld, Step::Kind::kRelease, {}, number(2), number(3)});
        }
        ++a;
    } else {
        return false;
    }
    a += 2;
    return true;
}

// The games finished by the players in a save folder.
std::vector<Results> resultsIn(const std::string &saveDir) {
    std::vector<uint8_t> file;
    std::vector<Results> results;
    // It may be only partly written as it's read, and is looked at again.
    if (!readFile(std::filesystem::path(saveDir) / "Player_Card9.dat", file) || readResults(file, results))
        results.clear();
    return results;
}

int countPlayed(const std::vector<Results> &results) {
    int played = 0;
    for (const Results &r : results)
        played += r.played;
    return played;
}

void printResults(const std::vector<Results> &results) {
    static constexpr const char *kLevels[] = {"Beginner", "Average", "Expert", "Master"};
    for (const Results &r : results)
        std::printf("%s, %s, variation %d: %d played, %d won, hardest beaten: %s\n", r.player.c_str(),
                    cardGames()[size_t(r.game)].name, r.variation, r.played, r.won,
                    r.hardestBeaten >= 0 && r.hardestBeaten < 4 ? kLevels[r.hardestBeaten] : "none");
}

} // namespace

bool Script::parse(const std::vector<std::string> &args, size_t &a, std::string &error) {
    const std::string &arg = args[a];
    const bool more = a + 1 < args.size();
    if (arg == "-save" && more) {
        saveDir = args[++a];
    } else if (arg == "-for" && more) {
        seconds = std::atof(args[++a].c_str());
    } else if (arg == "-no-cd") {
        withCd = false;
    } else if (arg == "-skip-movies") {
        skipMovies = true;
    } else if (arg == "-hurry") {
        hurried = true;
    } else if (arg == "-last-shot" && more) {
        _lastShot = args[++a];
    } else if (arg == "-until-played" && more) {
        _afterPlayed = std::max(0.0, std::atof(args[++a].c_str()));
    } else if (arg == "-sweep" && a + 3 < args.size()) {
        Sweep sweep{std::atof(args[a + 1].c_str()), std::atof(args[a + 2].c_str()), {}};
        if (!parsePlaces(args[a + 3], sweep.places) || sweep.every <= 0) {
            error = "-sweep takes seconds, seconds and \"x,y x,y...\"";
            return false;
        }
        _sweeps.push_back(std::move(sweep));
        a += 3;
    } else if (!parseStep(args, a, _steps)) {
        error = "unknown option " + arg;
        return false;
    }
    return true;
}

bool Script::ready(std::string &error) {
    // The program would write its players and saved games among the game's own files.
    if (saveDir.empty()) {
        error = "say where it's to save, with -save";
        return false;
    }
    std::stable_sort(_steps.begin(), _steps.end(), [](const Step &a, const Step &b) { return a.at < b.at; });
    _playedBefore = countPlayed(resultsIn(saveDir));
    return true;
}

void Script::setUp(Player &player) const {
    if (!withCd)
        player.setWithoutCd();
    if (hurried)
        player.setHurried();
    if (skipMovies)
        player.setSkipOpeningMovies();
}

void Script::lookForEnd(double now) {
    if (_afterPlayed < 0 || now < _nextLook)
        return;
    _nextLook = now + 1;
    const std::vector<Results> results = resultsIn(saveDir);
    if (countPlayed(results) == _playedBefore)
        return;
    seconds = std::min(seconds, now + _afterPlayed);
    _afterPlayed = -1;
    _sweeps.clear();
    printResults(results);
}

void Script::turn(Player &player, double now, const std::vector<uint32_t> &picture) {
    lookForEnd(now);
    for (; _next < _steps.size() && now >= _steps[_next].at; ++_next)
        doStep(player, _steps[_next], picture);
    for (Sweep &sweep : _sweeps)
        doSweep(player, sweep, now);
}

void Script::end(const std::vector<uint32_t> &picture) {
    if (!_lastShot.empty())
        writeShot(picture, _lastShot);
    _lastShot.clear();
}

} // namespace reluva::hasbroclassic
