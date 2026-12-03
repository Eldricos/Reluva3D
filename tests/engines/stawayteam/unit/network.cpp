// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Network games over the in-memory network: finding a game, joining it,
// a third refused, the lobby's chat, mission and countdown, a lossy
// network, a player gone; and the Choose Netgame and Net Lobby screens.

#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/netplay.h"
#include "engines/stawayteam/ui/net_menus.h"

#include "tests/engines/stawayteam/support.h"
#include "tests/support/test.h"

#include <cstring>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stawayteam;
using namespace reluva::stawayteam::netplay;

namespace {

// About one datagram in three lost, by a hash of its number, so that the
// loss doesn't keep step with the resends.
bool dropAboutAThird(const net::Address &, const net::Address &, size_t index) {
    return (uint32_t(index) * 2654435761u >> 16) % 3 == 0;
}

void testSession(bool lossy) {
    auto network = net::LoopbackNetwork::create();
    if (lossy)
        network->setDropFilter(dropAboutAThird);
    auto host = Session::host(network->open(kDefaultPort), "Kirk");
    auto browser = Session::browse(network->open(0), {net::Address::broadcast(kDefaultPort)});
    uint64_t now = 1000;
    std::vector<Session *> all{host.get(), browser.get()};
    const auto run = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 20) {
            now += 20;
            for (Session *s : all)
                s->update(now);
        }
    };
    run(2000);
    if (lossy && browser->found().empty()) {
        browser->refresh();
        run(2000);
    }
    CHECK(browser->found().size() == 1);
    if (browser->found().empty())
        return;
    CHECK(browser->found()[0].gameName == "Kirk's Game" && browser->found()[0].players == 1 &&
          browser->found()[0].open);
    auto spock = Session::join(network->open(0), browser->found()[0].address, "Spock");
    all = {host.get(), spock.get()};
    run(2000);
    CHECK(spock->state() == Session::State::kLobby && spock->me() == 1);
    CHECK(host->players() == std::vector<std::string>({"Kirk", "Spock"}));
    CHECK(spock->players() == host->players());
    // A third: two play a game.
    auto bones = Session::join(network->open(0), browser->found()[0].address, "McCoy");
    all = {host.get(), spock.get(), bones.get()};
    run(lossy ? 6000 : 1000);
    CHECK(bones->state() == Session::State::kRefused && host->players().size() == 2);
    all = {host.get(), spock.get()};
    // Both talk; each sees every line, in the host's order.
    host->chat("Hailing frequencies open.");
    spock->chat("Fascinating.");
    spock->chat("Logical.");
    run(lossy ? 4000 : 1000);
    const auto lines = [](Session &s) {
        std::vector<std::string> out;
        ChatLine line;
        while (s.nextChat(line))
            out.push_back(std::to_string(line.from) + " " + line.text);
        return out;
    };
    const std::vector<std::string> hostSaw = lines(*host);
    CHECK(hostSaw == std::vector<std::string>({"0 Hailing frequencies open.", "1 Fascinating.", "1 Logical."}));
    CHECK(lines(*spock) == hostSaw);
    // Only the host chooses the mission and starts; both count down and start.
    spock->chooseMission(7);
    spock->start();
    host->chooseMission(3);
    run(lossy ? 3000 : 500);
    CHECK(spock->mission() == 3 && !spock->counting());
    host->start();
    run(lossy ? 1500 : 500);
    CHECK(host->counting() && spock->counting() && spock->countdownLeft() <= kCountdownMs);
    run(kCountdownMs + (lossy ? 3000 : 500));
    CHECK(host->state() == Session::State::kStarted && spock->state() == Session::State::kStarted);
    // The team selection: the host's team goes to the other; the other's
    // requests come to the host, each once, in order; the host's start
    // goes with them (0x5eb540, 0x5ebc92).
    host->setTeam({"Chad Verax"});
    spock->askTeam({"Slovaak", true});
    spock->askTeam({"Chad Verax", false});
    run(lossy ? 4000 : 500);
    CHECK(spock->team() == std::vector<std::string>({"Chad Verax"}) && !spock->going());
    std::vector<TeamRequest> asked;
    TeamRequest request;
    while (host->nextRequest(request))
        asked.push_back(request);
    CHECK(asked == std::vector<TeamRequest>({{"Slovaak", true}, {"Chad Verax", false}}));
    run(lossy ? 3000 : 500);
    CHECK(!host->nextRequest(request));
    host->setTeam({"Slovaak"});
    host->goToMission();
    run(lossy ? 3000 : 500);
    CHECK(spock->team() == std::vector<std::string>({"Slovaak"}) && spock->going());
    // The mission: the other's commands to the host, each once and in
    // order with their map; the world back, whole the first time and then
    // as what's changed, each the other has taken whole.
    Command order = Command::order(120.0f, 340.0f, true);
    order.player = 1;
    spock->sendCommand("mission 03/03 outpost.zax", order);
    spock->sendCommand("mission 03/03 outpost.zax", Command::itemKey("Hypospray"));
    run(lossy ? 3000 : 500);
    std::vector<std::pair<std::string, Command>> commands;
    std::string map;
    Command command;
    while (host->nextCommand(map, command))
        commands.emplace_back(map, command);
    CHECK(commands.size() == 2 && commands[0].first == "mission 03/03 outpost.zax" && commands[0].second == order &&
          commands[1].second == Command::itemKey("Hypospray"));
    std::vector<uint8_t> world(300000);
    for (size_t i = 0; i < world.size(); ++i)
        world[i] = uint8_t(i * 2654435761u >> 13);
    CHECK(host->worldWanted());
    host->sendWorld(world);
    CHECK(!host->worldWanted());
    // An order given as the world's on its way isn't in it: it's given
    // again over it, till a world has it.
    spock->sendCommand("mission 03/03 outpost.zax", Command::cycleMove());
    run(lossy ? 8000 : 500);
    std::vector<uint8_t> had;
    CHECK(spock->takeWorld(had) && had == world && !spock->takeWorld(had));
    const auto again = spock->commandsAfterWorld();
    CHECK(again.size() == 1 && again[0].second == Command::cycleMove());
    CHECK(host->worldWanted());
    CHECK(host->nextCommand(map, command) && command == Command::cycleMove());
    world[1234] ^= 0xff;
    world.resize(world.size() + 10, 7);
    host->sendWorld(world);
    run(lossy ? 3000 : 500);
    CHECK(spock->takeWorld(had) && had == world && spock->commandsAfterWorld().empty());
    // The end: the other's RESTART asks the host, once however often it's
    // sent; the host's new round, its team chosen again, reaches the other.
    CHECK(!host->takeRestart());
    spock->askRestart();
    run(lossy ? 3000 : 500);
    CHECK(host->takeRestart() && !host->takeRestart());
    host->beginRound(4);
    run(lossy ? 3000 : 500);
    CHECK(spock->round() == 1 && spock->mission() == 4 && spock->team().empty() && !spock->going());
    // The host gone, the other is cut off.
    host->leave();
    run(lossy ? Session::kTimeoutMs + 1000 : 500);
    CHECK(spock->state() == Session::State::kLost);
}

void testLateGame() {
    // A game made after the browser's first asks is found by its asks
    // after, without a refresh.
    auto network = net::LoopbackNetwork::create();
    auto browser = Session::browse(network->open(0), {net::Address::broadcast(kDefaultPort)});
    uint64_t now = 1000;
    std::vector<Session *> all{browser.get()};
    const auto run = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 20) {
            now += 20;
            for (Session *s : all)
                s->update(now);
        }
    };
    run(3000);
    CHECK(browser->found().empty());
    auto host = Session::host(network->open(kDefaultPort), "Kirk");
    all.push_back(host.get());
    run(Session::kAskAgainMs + 500);
    CHECK(browser->found().size() == 1 && browser->found()[0].gameName == "Kirk's Game");
}

void testDelta() {
    // A world's changes: what's the same left out, a few unchanged bytes
    // kept among changed ones; longer and shorter than the base.
    std::vector<uint8_t> base(5000, 9);
    std::vector<uint8_t> next = base;
    next[10] = 1;
    next[12] = 2;
    next[4000] = 3;
    next.resize(5100, 4);
    const std::vector<uint8_t> delta = encodeDelta(base, next);
    CHECK(delta.size() < 140);
    std::vector<uint8_t> back;
    CHECK(decodeDelta(base, delta, back) && back == next);
    std::vector<uint8_t> shorter(base.begin(), base.begin() + 100);
    CHECK(decodeDelta(base, encodeDelta(base, shorter), back) && back == shorter);
    CHECK(decodeDelta({}, encodeDelta({}, next), back) && back == next);
    std::vector<uint8_t> damaged = delta;
    damaged.pop_back();
    CHECK(!decodeDelta(base, damaged, back));
}

void testSessions() {
    testSession(false);
    testSession(true);
}

void testCountdownGoesOn() {
    auto network = net::LoopbackNetwork::create();
    auto host = Session::host(network->open(kDefaultPort), "Kirk");
    auto spock = Session::join(network->open(0), {0x7f000001u, kDefaultPort}, "Spock");
    uint64_t now = 0;
    const auto run = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 20) {
            now += 20;
            host->update(now);
            if (spock)
                spock->update(now);
        }
    };
    run(500);
    host->start(); // no mission yet: nothing
    run(200);
    CHECK(!host->counting());
    host->chooseMission(1);
    host->start();
    run(1000);
    CHECK(spock->counting());
    // Another mission chosen goes with it; the other leaving doesn't stop
    // it, and the game stays shut till it's done.
    host->chooseMission(2);
    run(300);
    CHECK(host->counting() && spock->counting() && spock->mission() == 2);
    spock->leave();
    spock.reset();
    run(300);
    CHECK(host->counting() && host->players().size() == 1);
    run(kCountdownMs);
    CHECK(host->state() == Session::State::kStarted);
}

TextObject netRules() {
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\nMenu=CAnimatedMenuInfo\n{\nMenu Name=Choose Netgame\n"
                          "Menu Definition=CStarTrekChooseNetGameMenu\n{\nList Pos=66,28\nList Size=142,182\n"
                          "Name Pos=229,62\nEnterNameText Pos=302,32\n}\n}\n"
                          "Menu=CAnimatedMenuInfo\n{\nMenu Name=Net Lobby\n"
                          "Menu Definition=CStarTrekNetLobbyMenu\n{\nChat Pos=50,58\nChatMargin Size=8,7\n}\n}\n}\n",
                          rules));
    return rules;
}

Event typed(const char *text) {
    Event ev;
    ev.type = EventType::kTextInput;
    std::strncpy(ev.text, text, sizeof ev.text - 1);
    return ev;
}

Event keyDown(uint32_t key) {
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = key;
    return ev;
}

void testScreens() {
    MemoryArchive data;
    const TextObject rules = netRules();
    // Without a network it says so, and nothing can be made or joined.
    ChooseNetGameScreen none(data, rules, {}, "Kirk", 640, 480);
    CHECK(none.message() == "No Network Detected");
    // A game made on the network is found; the name typed is kept, cut
    // at 16.
    auto network = net::LoopbackNetwork::create();
    NetAccess access;
    access.open = [&](uint16_t port) { return network->open(port); };
    access.askAt = {net::Address::broadcast(kDefaultPort)};
    auto host = Session::host(network->open(kDefaultPort), "Kirk");
    ChooseNetGameScreen choose(data, rules, access, "", 640, 480);
    CHECK(choose.message().empty());
    for (const char *c : {"Spock", " of Vulcan, son of Sarek"})
        choose.handleEvent(typed(c), nullptr, 0);
    CHECK(choose.name() == "Spock of Vulcan,");
    choose.handleEvent(keyDown(key::kBackspace), nullptr, 0);
    CHECK(choose.name() == "Spock of Vulcan");
    uint64_t now = 0;
    for (int i = 0; i < 50; ++i) {
        now += 20;
        host->update(now);
        CHECK(choose.update(now) == ChooseNetGameScreen::Choice::kNone);
    }
    CHECK(choose.games().size() == 1 && choose.games()[0].gameName == "Kirk's Game");
    CHECK(choose.handleEvent(keyDown(key::kEscape), nullptr, now) == ChooseNetGameScreen::Choice::kCancel);
    // The lobby: what's typed, sent with Enter, comes back as the host's
    // line; no mission is chosen till the host picks one.
    auto spock = Session::join(network->open(0), {0x7f000001u, kDefaultPort}, "Spock");
    NetLobbyScreen hostLobby(data, rules, {{4, "Academy", "Detain Admiral Quay."}, {5, "Ship", ""}}, std::move(host));
    NetLobbyScreen spockLobby(data, rules, {{4, "Academy", ""}, {5, "Ship", ""}}, std::move(spock));
    const auto run = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 20) {
            now += 20;
            hostLobby.update(now);
            spockLobby.update(now);
        }
    };
    run(500);
    CHECK(hostLobby.session().mission() == 0 && spockLobby.session().mission() == 0);
    hostLobby.session().chooseMission(4);
    run(500);
    CHECK(spockLobby.session().mission() == 4);
    spockLobby.handleEvent(typed("Live long"), nullptr);
    spockLobby.handleEvent(keyDown(key::kReturn), nullptr);
    run(500);
    CHECK(hostLobby.lines() == std::vector<std::string>({"Spock: Live long"}));
    CHECK(spockLobby.lines() == hostLobby.lines());
    // Started, each is told once.
    hostLobby.session().start();
    int starts = 0;
    for (uint64_t t = 0; t < kCountdownMs + 1000; t += 20) {
        now += 20;
        starts += hostLobby.update(now) == NetLobbyScreen::Choice::kStart;
        starts += spockLobby.update(now) == NetLobbyScreen::Choice::kStart;
    }
    CHECK(starts == 2);
    // Leaving, the other's lobby closes.
    CHECK(hostLobby.handleEvent(keyDown(key::kEscape), nullptr) == NetLobbyScreen::Choice::kExit);
    CHECK(spockLobby.update(now + 20) == NetLobbyScreen::Choice::kExit);
}

} // namespace

static const reluva::test::Suite kSuite("stawayteam.unit.network",
                                        {
                                            {"delta", [](const std::filesystem::path &) { testDelta(); }},
                                            {"a game made late", [](const std::filesystem::path &) { testLateGame(); }},
                                            {"sessions", [](const std::filesystem::path &) { testSessions(); }},
                                            {"countdown", [](const std::filesystem::path &) { testCountdownGoesOn(); }},
                                            {"screens", [](const std::filesystem::path &) { testScreens(); }},
                                        });
