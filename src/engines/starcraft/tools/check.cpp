// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's StarCraft commands for the game-files test
// (docs/engines/starcraft/TESTING.md): every file read, and the game played
// along set routes.

#include "common/fs.h"
#include "common/mpq.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/starcraft/folders.h"
#include "engines/starcraft/formats/data_table.h"
#include "engines/starcraft/formats/dialog.h"
#include "engines/starcraft/formats/game_files.h"
#include "engines/starcraft/formats/overlay.h"
#include "engines/starcraft/formats/pictures.h"
#include "engines/starcraft/formats/scenario.h"
#include "engines/starcraft/formats/scripts.h"
#include "engines/starcraft/formats/tileset.h"
#include "engines/starcraft/formats/trigger.h"
#include "engines/starcraft/tools/stepped_game.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::starcraft;
using tool::Bytes;

/** A checksum of all it's given (FNV-1a). */
class Sum {
public:
    void add(std::span<const uint8_t> bytes) {
        for (const uint8_t b : bytes)
            _value = (_value ^ b) * 1099511628211ull;
    }
    void add(uint32_t number) {
        for (int shift = 0; shift < 32; shift += 8)
            _value = (_value ^ (number >> shift & 0xff)) * 1099511628211ull;
    }
    std::string text() const {
        char out[17];
        std::snprintf(out, sizeof(out), "%016llx", static_cast<unsigned long long>(_value));
        return out;
    }

private:
    uint64_t _value = 14695981039346656037ull;
};

int fail(const std::string &why) {
    std::fprintf(stderr, "%s\n", why.c_str());
    return 1;
}

void add(Sum &sum, const std::string &text) {
    sum.add({reinterpret_cast<const uint8_t *>(text.data()), text.size()});
}

void add(Sum &sum, const std::vector<Trigger> &triggers) {
    for (const Trigger &trigger : triggers) {
        for (const Trigger::Condition &c : trigger.conditions)
            for (const uint32_t number : {c.location, c.group, c.number, uint32_t(c.unit), uint32_t(c.comparison),
                                          uint32_t(c.kind), uint32_t(c.resource), uint32_t(c.flags)})
                sum.add(number);
        for (const Trigger::Action &a : trigger.actions)
            for (const uint32_t number : {a.location, a.text, a.sound, a.time, a.group, a.target, uint32_t(a.unit),
                                          uint32_t(a.kind), uint32_t(a.count), uint32_t(a.flags)})
                sum.add(number);
        sum.add(trigger.players);
    }
}

void add(Sum &sum, const Dialog &dialog) {
    for (const Dialog::Part &part : dialog.parts) {
        for (const int number : {int(part.kind), int(part.id), part.place.left, part.place.top, part.place.right,
                                 part.place.bottom, int(part.flags)})
            sum.add(uint32_t(number));
        add(sum, part.text);
        for (const Dialog::Movie &movie : part.movies) {
            for (const int number : {int(movie.flags), movie.x, movie.y})
                sum.add(uint32_t(number));
            add(sum, movie.file);
        }
    }
}

void add(Sum &sum, const ScriptFile &file) {
    for (const ScriptFile::Script &script : file.scripts) {
        add(sum, script.name);
        for (const uint16_t start : script.starts)
            sum.add(start);
        sum.add(script.title);
        sum.add(script.flags);
    }
    for (const auto &[at, command] : file.commands) {
        sum.add(at);
        sum.add(command.code);
        for (const uint32_t operand : command.operands)
            sum.add(operand);
    }
}

/** Reads a file with the reader for its kind, adding what it gives to `sum`; false if there's none for it. */
bool readAs(const std::string &name, const Bytes &data, Sum &sum, Error &err) {
    const std::filesystem::path path(fs::toLower(normalizeArchiveName(name)));
    const std::string extension = path.extension().string();
    if (extension == ".pcx") {
        IndexedImage picture;
        Palette palette = {};
        err = readPcx(data, picture, palette);
        sum.add(picture.pixels);
        sum.add(palette);
    } else if (extension == ".wpe") {
        Palette palette = {};
        err = readWpe(data, palette);
        sum.add(palette);
    } else if (extension == ".grp") {
        Grp grp;
        err = grp.open(data);
        for (size_t i = 0; i < grp.frames(); ++i)
            sum.add(grp.frame(i).pixels);
    } else if (extension == ".tbl") {
        std::vector<std::string> strings;
        err = readStrings(data, strings);
        for (const std::string &s : strings)
            sum.add({reinterpret_cast<const uint8_t *>(s.data()), s.size()});
    } else if (extension == ".chk") {
        Scenario map;
        err = map.open(data);
        for (const uint16_t tile : map.tiles)
            sum.add(tile);
        for (const Scenario::Unit &unit : map.units)
            for (const uint32_t number :
                 {uint32_t(unit.x), uint32_t(unit.y), uint32_t(unit.type), uint32_t(unit.player)})
                sum.add(number);
        add(sum, map.triggers);
        add(sum, map.briefings);
    } else if (extension == ".trg") {
        std::vector<Trigger> triggers;
        err = readTriggers(data, false, triggers);
        add(sum, triggers);
    } else if (extension == ".got") {
        GameKind game;
        err = game.open(data);
        add(sum, game.name + game.choice);
        for (const uint32_t number : {uint32_t(game.kind), uint32_t(game.variant), game.value})
            sum.add(number);
    } else if (extension.size() == 4 && extension.starts_with(".lo") && path.begin()->string() == "unit") {
        Overlay overlay;
        err = overlay.open(data);
        for (const std::vector<Overlay::Point> &frame : overlay.frames)
            for (const Overlay::Point &point : frame) {
                sum.add(uint32_t(point.x));
                sum.add(uint32_t(point.y));
            }
    } else if (const std::optional<ScriptFile::Kind> kind = scriptKind(name)) {
        ScriptFile file;
        err = file.open(data, *kind);
        add(sum, file);
    } else if (extension == ".bin" && path.begin()->string() == "rez") {
        Dialog dialog;
        err = dialog.open(data);
        add(sum, dialog);
    } else if (extension == ".dat" && std::ranges::count(DataTable::kinds(), path.stem().string())) {
        DataTable table;
        err = table.open(path.stem().string(), data);
        for (size_t column = 0; !err && column < table.columns().size(); ++column)
            for (size_t row = 0; row < table.rows(); ++row)
                sum.add(table.value(column, row));
    } else {
        return false;
    }
    return true;
}

int cmdCheck(int argc, char **argv) {
    if (argc != 3)
        return fail("usage: reluva-tool starcraft check <game folder>");
    const std::filesystem::path install = argv[2];
    std::vector<std::filesystem::path> discs = findCds(install, {});
    for (std::filesystem::path &disc : discs)
        disc = fs::findFile(disc, "INSTALL.EXE").value_or(disc);
    size_t files = 0;
    size_t understood = 0;
    size_t unreadable = 0;
    const auto check = [&](MpqArchive archive) {
        std::printf("%s: %zu files\n", archive.describe().c_str(), archive.fileCount());
        for (const std::string &name : archive.list()) {
            // Not the same in every install, and not to be shown.
            if (isPlayersOwn(name))
                continue;
            for (const uint16_t language : archive.languages(name)) {
                archive.setLanguage(language);
                Bytes data;
                Error err = archive.read(name, data);
                Sum bytes;
                Sum read;
                bytes.add(data);
                const bool kind = !err && readAs(name, data, read, err);
                ++files;
                understood += kind && !err;
                unreadable += bool(err);
                std::printf("%s %x: %zu %s%s%s\n", name.c_str(), language, data.size(), bytes.text().c_str(),
                            kind ? (" " + read.text()).c_str() : "", err ? (" " + err.message).c_str() : "");
            }
        }
    };
    GameFiles game;
    if (Error err = game.open(install, discs.empty() ? std::filesystem::path() : discs[0]))
        return fail(err.message);
    for (const MpqArchive &archive : game.archives())
        check(archive);
    for (size_t i = 1; i < discs.size(); ++i) {
        GameFiles other;
        if (Error err = other.open(install, discs[i]))
            return fail(err.message);
        check(other.archives().back());
    }
    if (Error err = game.open(install, discs.empty() ? std::filesystem::path() : discs[0]))
        return fail(err.message);
    for (unsigned number = 0; !Tileset::nameOf(number).empty(); ++number) {
        const std::string name = Tileset::nameOf(number);
        Tileset tileset;
        if (Error err = tileset.open(name, [&](const std::string &file, Bytes &out) { return game.read(file, out); }))
            return fail(name + ": " + err.message);
        Sum drawn;
        IndexedImage tile = {Tileset::kTilePixels, Tileset::kTilePixels, {}};
        tile.pixels.resize(size_t(tile.w) * size_t(tile.h));
        for (size_t i = 0; i < tileset.groups() * 16; ++i) {
            tileset.draw(uint16_t(i), tile, 0, 0);
            drawn.add(tile.pixels);
        }
        std::printf("terrain %s: %zu groups, %s\n", name.c_str(), tileset.groups(), drawn.text().c_str());
    }
    std::printf("files read: %zu, %zu of them by a reader of their kind; %zu it can't\n", files, understood,
                unreadable);
    return 0;
}

/** What a route has: the game's folder, one for what it writes, and one for its pictures. */
struct Route {
    std::filesystem::path install;
    std::filesystem::path work;
    std::string pictures; ///< None are kept if empty.
    int said = 0;
    bool failed = false;

    /** Prints where the game is, with its picture's checksum. */
    void say(const SteppedGame &game, const std::string &where) {
        Sum sum;
        for (const uint32_t pixel : game.pixels())
            sum.add(pixel);
        std::printf("at: %s%s\npicture: %s\n", where.c_str(), game.takesCommands() ? ", keys are commands" : "",
                    sum.text().c_str());
        std::fflush(stdout);
        if (pictures.empty())
            return;
        image::Image picture;
        picture.w = game.width();
        picture.h = game.height();
        for (const uint32_t v : game.pixels())
            for (const int shift : {16, 8, 0, 24})
                picture.rgba.push_back(shift == 24 ? 255 : uint8_t(v >> shift));
        char number[8];
        std::snprintf(number, sizeof(number), "%02d ", said++);
        writeFile(pictures + "/" + number + where + ".png", image::encodePng(picture));
    }
    /** Says why the route can't go on. */
    void stop(const SteppedGame &game, const std::string &why) {
        std::printf("stopped: %s%s%s\n", why.c_str(), game.ended() ? "; the game ended: " : "", game.error().c_str());
        say(game, "where it stopped");
        failed = true;
    }
};

/** From the start to the main menu, past the opening. */
void toMenu(SteppedGame &game) {
    // A click skips a movie, and does nothing in the menu's corner.
    for (int i = 0; i < 10; ++i) {
        game.run(2000);
        game.click(2, 2);
    }
    game.run(8000);
}

/** Into the main menu's Single Player or Multiplayer, and the game asked for. */
void choose(const Route &route, SteppedGame &game, uint32_t menuKey, bool expansion) {
    game.key(menuKey);
    game.run(3000);
    if (hasExpansion(route.install)) {
        game.key(expansion ? 'e' : 'o');
        game.run(3000);
    }
}

/** From the start to the campaigns, with a new player. */
void toCampaigns(Route &route, SteppedGame &game, bool expansion) {
    toMenu(game);
    route.say(game, "main menu");
    choose(route, game, 's', expansion);
    game.type("test");
    route.say(game, "new player");
    game.key(key::kReturn);
    game.run(2000);
    game.key(key::kReturn);
    game.run(5000);
    route.say(game, "campaigns");
}

/** Past texts, movies and briefings, until a mission starts; false, saying so, if none does. */
bool toMission(Route &route, SteppedGame &game, const std::string &mission) {
    // Two minutes of the game's: the longest wait is for a mission to load.
    for (int i = 0; i < 40 && !game.ended(); ++i) {
        game.run(3000);
        if (game.takesCommands()) {
            route.say(game, mission);
            return true;
        }
        // Start, in a briefing; and what goes on from a movie, a text and the scores.
        game.key(i % 3 == 0 ? 's' : i % 3 == 1 ? 'o' : uint32_t{key::kReturn});
    }
    route.stop(game, mission + " didn't start");
    return false;
}

/** A line typed as a message, which is how the game takes its cheats. */
void say(SteppedGame &game, const std::string &text, uint32_t messageKey = key::kReturn) {
    game.key(messageKey);
    game.run(300);
    game.type(text);
    game.key(key::kReturn);
}

/** The first mission: its menu, and a save loaded again. */
void playStart(Route &route) {
    SteppedGame game(route.install, route.work);
    toCampaigns(route, game, false);
    game.key('t');
    game.run(6000);
    route.say(game, "campaign's text");
    if (!toMission(route, game, "first mission"))
        return;
    game.run(10000);
    route.say(game, "ten seconds later");
    game.key(key::kF1 + 9);
    game.run(1000);
    route.say(game, "game menu");
    game.key(key::kEscape);
    game.run(1000);
    route.say(game, "after the menu");
    game.key('s', key::kLAlt);
    game.run(1000);
    game.type("test");
    route.say(game, "saving");
    game.key(key::kReturn);
    game.run(10000);
    route.say(game, "saved");
    game.key('l', key::kLAlt);
    game.run(1000);
    route.say(game, "loading");
    game.key(key::kReturn);
    game.run(10000);
    route.say(game, "loaded");
}

/** A campaign's first mission won, and its next begun. */
void playCampaign(Route &route, const std::string &name, uint32_t campaignKey, bool expansion) {
    SteppedGame game(route.install, route.work / name);
    toCampaigns(route, game, expansion);
    game.key(campaignKey);
    if (!toMission(route, game, name + " 1"))
        return;
    say(game, "there is no cow level");
    game.run(4000);
    route.say(game, name + " 1 won");
    game.key(key::kReturn);
    game.run(4000);
    route.say(game, name + " 1's scores");
    toMission(route, game, name + " 2");
}

/** Brood War's campaigns. */
void playExpansion(Route &route) {
    if (!hasExpansion(route.install)) {
        std::printf("Brood War isn't installed\n");
        return;
    }
    playCampaign(route, "Brood War protoss", 'p', true);
    playCampaign(route, "Brood War terran", 't', true);
    playCampaign(route, "Brood War zerg", 'z', true);
}

/** With a control moved: the key is the game's again in the boxes a mission ends with. */
void playControls(Route &route) {
    SteppedGame game(route.install, route.work, {{"binding.game.message", "key:Z"}});
    toCampaigns(route, game, false);
    game.key('t');
    if (!toMission(route, game, "first mission"))
        return;
    game.key(key::kReturn);
    game.run(500);
    route.say(game, "Enter, which isn't a message now");
    say(game, "game over man", 'z');
    game.run(4000);
    route.say(game, "lost");
    game.key(key::kReturn);
    game.run(4000);
    route.say(game, "Enter in the box");
}

/** Two copies in a game, one of them not heard from for a while. */
void playNetwork(Route &route) {
    Wire wire;
    std::vector<std::unique_ptr<SteppedGame>> games;
    for (const uint32_t address : {0x0a000001u, 0x0a000002u}) {
        Network network;
        network.sockets = wire.connect(address);
        network.address = address;
        games.push_back(std::make_unique<SteppedGame>(route.install, route.work / std::to_string(address & 0xff),
                                                      std::map<std::string, std::string>{}, network));
    }
    SteppedGame &host = *games[0];
    SteppedGame &guest = *games[1];
    // A slice each in turn, shorter than a step of the game's.
    const auto run = [&](uint32_t ms) {
        for (uint32_t done = 0; done < ms; done += 20)
            for (const auto &game : games)
                game->run(20);
    };
    const auto say = [&](const std::string &where) {
        route.say(host, where + ", the host");
        route.say(guest, where + ", the guest");
    };
    for (const auto &game : games) {
        toMenu(*game);
        choose(route, *game, 'm', false);
        game->click(130, 123); // the local network
        game->click(510, 395); // OK
        game->run(3000);
        game->type(game == games[0] ? "host" : "guest");
        game->key(key::kReturn);
        game->run(2000);
        game->key(key::kReturn);
        game->run(1000);
    }
    run(2000);
    host.key('g'); // Create Game
    run(3000);
    host.key(key::kReturn);
    run(4000);
    say("game made");
    guest.key(key::kReturn);
    run(5000);
    say("joined");
    host.click(510, 395); // OK
    for (int i = 0; i < 40 && !(host.takesCommands() && guest.takesCommands()); ++i)
        run(1000);
    if (!host.takesCommands() || !guest.takesCommands())
        return route.stop(host.takesCommands() ? guest : host, "the game didn't start");
    run(5000);
    say("playing");
    wire.cut = true;
    run(8000);
    say("cut off");
    wire.cut = false;
    run(8000);
    say("together again");
}

const std::map<std::string, std::function<void(Route &)>> kRoutes = {
    {"start", playStart},
    {"terran", [](Route &route) { playCampaign(route, "Terran", 't', false); }},
    {"zerg", [](Route &route) { playCampaign(route, "Zerg", 'z', false); }},
    {"protoss", [](Route &route) { playCampaign(route, "Protoss", 'p', false); }},
    {"expansion", playExpansion},
    {"controls", playControls},
    {"network", playNetwork},
};

int cmdCheckPlay(int argc, char **argv) {
    const auto route = argc >= 5 ? kRoutes.find(argv[4]) : kRoutes.end();
    if (route == kRoutes.end() || argc > 6) {
        std::string names;
        for (const auto &[name, play] : kRoutes)
            names += " " + name;
        return fail("usage: reluva-tool starcraft check-play <game folder> <new folder> <route> "
                    "[<folder for pictures>]\nthe routes:" +
                    names);
    }
    std::error_code ec;
    if (std::filesystem::exists(argv[3], ec) && !std::filesystem::is_empty(argv[3], ec))
        return fail(std::string(argv[3]) + " isn't empty");
    if (findCds(argv[2], {}).empty())
        return fail(missingCd(argv[2], {}));
    Route what = {argv[2], argv[3], argc == 6 ? argv[5] : ""};
    route->second(what);
    return what.failed ? 1 : 0;
}

const tool::Commands kCommands(
    "starcraft",
    {
        {"check", "<game folder>",
         "read every file in the game's archives, with a checksum of each and of what its kind's reader gives",
         cmdCheck},
        {"check-play", "<game folder> <new folder> <route> [<folder for pictures>]",
         "play the game along a route, the same every time, with a checksum of its picture at each place; the new "
         "folder is for what the game writes",
         cmdCheckPlay},
    });

} // namespace
