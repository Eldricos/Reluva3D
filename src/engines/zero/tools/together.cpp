// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero together: several games in one process, whose players
// find each other through the menus and fight the same battles, over a
// network in memory and by one clock.

#include "common/fs.h"
#include "common/net.h"
#include "devtools/tool.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/game.h"
#include "engines/zero/swbf/network.h"
#include "engines/zero/tools/blind_renderer.h"
#include "engines/zero/tools/menu_walk.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

constexpr float kFrame = 1.0f / 30;
constexpr int kLongestWait = 30 * 60 * 20; // frames
constexpr int kRate = 44100;
constexpr const char *kStages[] = {"choosing", "playing", "dead", "over", "stats", "watching"};

// What each sees: the menus, or the battle.
class Table {
public:
    Table(const Catalog &catalog, int players) : _catalog(catalog) {
        for (int i = 0; i < players; ++i)
            _players.push_back(std::make_unique<Player>());
    }

    Error start(const std::filesystem::path &data, const std::string &saves) {
        for (size_t i = 0; i < _players.size(); ++i) {
            Player &player = *_players[i];
            swbf::Network::Machine machine;
            machine.open = [this](uint16_t port) { return _wire->open(port); };
            machine.now = [this] { return _nowMs; };
            player.network = std::make_unique<swbf::Network>(std::move(machine), "", 1);
            player.game = std::make_unique<swbf::Game>(player.renderer, player.mixer, _catalog, uint32_t(i + 1),
                                                       player.network.get());
            player.game->setPrepare([this](swbf::BattleGame &battle, const swbf::Mission &) {
                if (_helped != 0)
                    battle.setHelp([team = _helped](Battle &fought, float) {
                        for (const auto &fighter : fought.fighters())
                            if (fought.areEnemies(fighter->team, team))
                                fighter->body.hurt(fighter->body.health());
                    });
            });
            player.walk = std::make_unique<tools::MenuWalk>(*player.game, player.mixer, [this] { frame(); });
            if (Error err = player.game->start(swbf::ShellState(data, saves + "/" + std::to_string(i + 1))))
                return err;
        }
        frame();
        return Error::success();
    }

    // A step of one player's, "2:enter", as the menus' (MenuWalk::step), or:
    // "2:battle" until they're in one, "2:menus" until they aren't,
    // "2:stage:<stage>" until that; "2:who" lists who's in the session, and
    // the score. "help:1" has that side win the battles that begin from then
    // on: nobody of the other lives.
    bool step(const std::string &step) {
        const std::string who = step.substr(0, step.find(':'));
        const std::string what = step.substr(std::min(step.size(), who.size() + 1));
        if (who == "help") {
            _helped = std::atoi(what.c_str());
            return true;
        }
        const int number = std::atoi(who.c_str());
        if (number < 1 || size_t(number) > _players.size() || what.empty()) {
            std::fprintf(stderr, "there's no step %s\n", step.c_str());
            return false;
        }
        Player &player = *_players[size_t(number - 1)];
        if (what == "battle")
            return waitUntil([&] { return player.game->battle() && !player.game->isLoading(); });
        if (what == "menus")
            return waitUntil([&] { return !player.game->battle() && !player.game->isLoading(); });
        if (what == "who") {
            list(player);
            return true;
        }
        if (what.starts_with("stage:"))
            return waitUntil([&] { return stageOf(player) == what.substr(6); });
        return player.walk->step(what) && _ok;
    }

    std::string shown(size_t number) const {
        const Player &player = *_players[number];
        std::string out = stageOf(player);
        if (const Session *session = player.network->session())
            out += ", " + std::to_string(session->members().size()) + " in the session";
        return out + (out.empty() ? "" : ", ") + player.walk->shown();
    }
    size_t size() const { return _players.size(); }

    std::set<std::string> problems() const {
        std::set<std::string> out;
        for (const auto &player : _players)
            out.merge(player->walk->problems());
        return out;
    }

private:
    struct Player {
        BlindRenderer renderer;
        audio::Mixer mixer{kRate};
        std::unique_ptr<swbf::Network> network;
        std::unique_ptr<swbf::Game> game;
        std::unique_ptr<tools::MenuWalk> walk;
    };

    static std::string stageOf(const Player &player) {
        if (player.game->isLoading())
            return "loading";
        const swbf::BattleGame *battle = player.game->battle();
        return battle ? kStages[size_t(battle->stage())] : "";
    }

    static void list(const Player &player) {
        const Session *session = player.network->session();
        if (!session)
            return;
        for (const Session::Member &member : session->members())
            std::printf("  %d %s, %d ms\n", member.seat, member.name.c_str(), member.ping);
        const Session::Vote &vote = session->vote();
        if (vote.seat >= 0)
            std::printf("  a vote on %d: %d for, %d seconds\n", vote.seat, vote.yes, vote.seconds);
        const swbf::BattleGame *battle = player.game->battle();
        if (!battle)
            return;
        const Conquest &conquest = battle->conquest();
        std::printf("  %d against %d; the same after %u beats: %08x\n", conquest.team(1).reinforcements,
                    conquest.team(2).reinforcements, battle->shared()->checked().first,
                    battle->shared()->checked().second);
        for (const Character &who : conquest.characters())
            if (who.player && !who.gone)
                std::printf("  on side %d%s\n", who.team, who.fighter >= 0 ? ", on the map" : "");
    }

    void frame() {
        constexpr int kEach = kRate / 30;
        std::vector<int16_t> heard(size_t(kEach) * 2);
        _nowMs += _isLongFrame ? 34 : 33;
        _isLongFrame = !_isLongFrame;
        for (const auto &player : _players) {
            Error err = player->game->goOn();
            if (!err) {
                player->game->update(kFrame);
                err = player->game->draw();
            }
            if (err) {
                std::fprintf(stderr, "%s\n", err.message.c_str());
                _ok = false;
            }
            // Heard by nobody, but sounds only end by being mixed.
            player->mixer.mix(heard.data(), kEach);
        }
    }

    template<typename Is>
    bool waitUntil(const Is &is) {
        for (int i = 0; i < kLongestWait && _ok && !is(); ++i)
            frame();
        return _ok && is();
    }

    const Catalog &_catalog;
    std::shared_ptr<net::LoopbackNetwork> _wire = net::LoopbackNetwork::create();
    std::vector<std::unique_ptr<Player>> _players;
    uint64_t _nowMs = 1000;
    bool _isLongFrame = false;
    int _helped = 0;
    bool _ok = true;
};

int cmdTogether(int argc, char **argv) {
    const int players = argc < 5 ? 0 : std::atoi(argv[4]);
    if (players < 1) {
        std::fprintf(
            stderr,
            "usage: reluva-tool zero together <game folder> <save folder> <players> [step ...]\n"
            "each player's saves are in <save folder>/1, 2 and so on\n"
            "a step: <player>:<step of zero menus>, <player>:battle (waits until they're in one),\n"
            "<player>:menus (until they aren't), <player>:stage:<choosing playing dead over\n"
            "stats watching loading> (until that), <player>:who (is there, and the score), help:<side> (that side wins from then on)\n");
        return 2;
    }
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2]);
    Table table(catalog, players);
    if (!err)
        err = table.start(*dir, argv[3]);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    bool ok = true;
    for (int i = 5; i < argc && ok; ++i) {
        ok = table.step(argv[i]);
        std::printf("%s:\n", argv[i]);
        for (size_t player = 0; player < table.size(); ++player)
            std::printf("  %d: %s\n", int(player + 1), table.shown(player).c_str());
        std::fflush(stdout);
    }
    const std::set<std::string> problems = table.problems();
    for (const std::string &problem : problems)
        std::printf("problem: %s\n", problem.c_str());
    return ok && problems.empty() ? 0 : 1;
}

const Commands kCommands("zero", {{"together", "<game folder> <save folder> <players> [step ...]",
                                   "several games at once, playing together without a window", cmdTogether}});

} // namespace
