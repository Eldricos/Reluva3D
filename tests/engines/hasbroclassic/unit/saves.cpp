// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games' unit tests: the card games' saved games and list
// of players (formats/saves.h), and which of them can be gone on with
// (game/saved_games.h), on files built in the test.

#include "common/zip.h"
#include "engines/hasbroclassic/formats/saves.h"
#include "engines/hasbroclassic/game/saved_games.h"

#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::hasbroclassic;
namespace stdfs = std::filesystem;

namespace {

void put16(std::vector<uint8_t> &d, uint32_t v) {
    d.push_back(uint8_t(v));
    d.push_back(uint8_t(v >> 8));
}
void put32(std::vector<uint8_t> &d, uint32_t v) {
    put16(d, v & 0xffff);
    put16(d, v >> 16);
}
void putName(std::vector<uint8_t> &d, const std::string &name) {
    d.insert(d.end(), name.begin(), name.end());
    d.resize(d.size() + 16 - name.size());
}

// A gzip file with its data stored as it is, in one block.
std::vector<uint8_t> gzipped(const std::vector<uint8_t> &data) {
    std::vector<uint8_t> d = {0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 0x0b, 1};
    put16(d, uint32_t(data.size()));
    put16(d, ~uint32_t(data.size()) & 0xffff);
    d.insert(d.end(), data.begin(), data.end());
    put32(d, crc32(data.data(), data.size()));
    put32(d, uint32_t(data.size()));
    return d;
}

std::vector<uint8_t> unpackedSave(const std::string &player, uint32_t game, uint32_t variation = 0) {
    std::vector<uint8_t> d;
    put16(d, 0x100);
    put16(d, 0);
    put16(d, game);
    put32(d, 20); // the game's own data
    putName(d, player);
    d.resize(10 + 0x80);
    put16(d, 4); // at the table
    put16(d, game);
    put16(d, variation);
    put16(d, 1); // level
    d.resize(d.size() + 20, 0xaa);
    return d;
}

std::vector<uint8_t> save(const std::string &player, uint32_t game) {
    return gzipped(unpackedSave(player, game));
}

std::vector<uint8_t> players(const std::vector<std::string> &names) {
    std::vector<uint8_t> d;
    put16(d, 0);
    put16(d, uint32_t(names.size()));
    for (const std::string &name : names) {
        putName(d, name);
        d.resize(d.size() + 0x689 - 16);
    }
    return gzipped(d);
}

void testSavedGame() {
    SavedGame s;
    CHECK(!readSavedGame(gzipped(unpackedSave("Tom", 5, 2)), s));
    CHECK(s.player == "Tom" && s.game == 5 && s.variation == 2 && s.players == 4 && s.level == 1);
    // Rack-O's and Hearts' endings are each other's.
    CHECK(cardGames().size() == 9);
    CHECK(std::string(cardGames()[3].name) == "Rack-O" && std::string(cardGames()[3].saveEnding) == "hrt");
    CHECK(std::string(cardGames()[4].name) == "Hearts" && std::string(cardGames()[4].saveEnding) == "rak");
}

// Each changed in one place, and refused.
void testNotASavedGame() {
    SavedGame s;
    const std::vector<uint8_t> good = unpackedSave("Tom", 5);
    const auto changed = [&good](size_t at, uint8_t value) {
        std::vector<uint8_t> d = good;
        d[at] = value;
        return gzipped(d);
    };
    CHECK(!readSavedGame(gzipped(good), s));
    CHECK(bool(readSavedGame(changed(1, 2), s)));         // another version
    CHECK(bool(readSavedGame(changed(2, 1), s)));         // the board games'
    CHECK(bool(readSavedGame(changed(4, 6), s)));         // two games named
    CHECK(bool(readSavedGame(changed(6, 21), s)));        // cut short
    CHECK(bool(readSavedGame(changed(10, 0), s)));        // nobody's
    CHECK(bool(readSavedGame(changed(10 + 0x80, 5), s))); // five at the table
    CHECK(bool(readSavedGame(changed(10 + 0x84, 3), s))); // a fourth variation
    CHECK(bool(readSavedGame(gzipped(unpackedSave("Tom", 9)), s)));

    std::vector<uint8_t> file = gzipped(good);
    file[40] ^= 1; // its checksum wrong
    CHECK(bool(readSavedGame(file, s)));
    file = gzipped(good);
    for (size_t size = 0; size < file.size(); ++size)
        CHECK(bool(readSavedGame({file.begin(), file.begin() + std::ptrdiff_t(size)}, s)));
    CHECK(s.player == "Tom"); // as it was last read
}

void testPlayers() {
    std::vector<std::string> names;
    CHECK(!readPlayers(players({"Tom", "Exactly16letters", "Ann"}), names));
    CHECK(names == (std::vector<std::string>{"Tom", "Exactly16letters", "Ann"}));
    CHECK(findPlayer(names, "ann") == 2);
    CHECK(findPlayer(names, "Ben") == -1);
    CHECK(!readPlayers(players({}), names));
    CHECK(names.empty());
    std::vector<uint8_t> d;
    put16(d, 0);
    put16(d, 2);
    d.resize(4 + 0x689); // one of the two
    CHECK(bool(readPlayers(gzipped(d), names)));
}

void testResults() {
    std::vector<uint8_t> d;
    put16(d, 0);
    put16(d, 2);
    for (const char *name : {"Tom", "Ann"}) {
        const size_t from = d.size();
        putName(d, name);
        d.resize(from + 0x689);
    }
    // Tom's Rook, the sixth game, in its second variation; and one that's no count.
    const auto put = [&d](size_t kind, size_t variation, uint32_t bits) {
        const size_t at = 4 + 0x21 + 5 * 0xa4 + 4 + kind * 16 + variation * 4;
        for (size_t i = 0; i < 4; ++i)
            d[at + i] = uint8_t(bits >> 8 * i);
    };
    put(0, 1, 0x40400000); // 3
    put(1, 1, 0x40000000); // 2
    put(2, 1, 0xbf800000); // -1
    put(0, 2, 0x7fc00000); // not a number
    std::vector<Results> results;
    CHECK(!readResults(gzipped(d), results));
    CHECK(results.size() == 1);
    CHECK(results[0].player == "Tom" && results[0].game == 5 && results[0].variation == 1);
    CHECK(results[0].played == 3 && results[0].won == 2 && results[0].hardestBeaten == -1);
    d.pop_back();
    CHECK(bool(readResults(gzipped(d), results)));
}

void testWhichCanBeGoneOnWith(const stdfs::path &dir) {
    const stdfs::path install = dir / "install";
    const stdfs::path saves = dir / "saves";
    const auto aged = [](const stdfs::path &file, int hours) {
        stdfs::last_write_time(file, stdfs::file_time_type::clock::now() - std::chrono::hours(hours));
    };
    CHECK(savedGames(install, saves).empty()); // neither there
    test::writeFile(install / "Player_Card9.dat", players({"Ann"}));
    test::writeFile(install / "saved games/Ann.spd", save("Ann", 2));
    test::writeFile(install / "saved games/Ann.rmy", save("Ann", 0));
    aged(install / "saved games/Ann.spd", 1);
    aged(install / "saved games/Ann.rmy", 3);
    auto found = savedGames(install, saves);
    CHECK(found.size() == 2);
    CHECK(found[0].id == "Ann.spd" && found[0].label == "Ann, Spades");
    CHECK(found[0].modified > found[1].modified);

    // What the program has written since comes first, and hides what's of the same name.
    test::writeFile(saves / "Player_Card9.dat", players({"Ann", "Tom"}));
    test::writeFile(saves / "saved games/Ann.spd", save("Ann", 2));
    test::writeFile(saves / "saved games/Tom.hrt", save("Tom", 3));
    aged(saves / "saved games/Ann.spd", 5);
    aged(saves / "saved games/Tom.hrt", 2);
    test::writeFile(saves / "saved games/Tom.rak", save("Tom", 3));          // Hearts' ending
    test::writeFile(saves / "saved games/Ben.spd", save("Ben", 2));          // no player
    test::writeFile(saves / "saved games/Tom.spd", save("Ann", 2));          // another's
    test::writeFile(saves / "saved games/Tom.sol", std::vector<uint8_t>(9)); // damaged
    found = savedGames(install, saves);
    CHECK(found.size() == 3);
    CHECK(found[0].id == "Tom.hrt" && found[0].label == "Tom, Rack-O");
    CHECK(found[1].id == "Ann.rmy" && found[2].id == "Ann.spd");

    SavedGame s;
    int player = -1;
    CHECK(!openSavedGame(install, saves, "Tom.hrt", s, player));
    CHECK(s.game == 3 && player == 1);
    CHECK(!openSavedGame(install, saves, "Ann.rmy", s, player));
    CHECK(s.game == 0 && player == 0);
    for (const char *id : {"Tom.rmy", "Tom.sol", "Ben.spd", "../Player_Card9.dat", "", ".."})
        CHECK(bool(openSavedGame(install, saves, id, s, player)));
}

} // namespace

static const reluva::test::Suite
    kSuite("hasbroclassic.unit.saves",
           {
               {"a saved game", [](const stdfs::path &) { testSavedGame(); }},
               {"not a saved game", [](const stdfs::path &) { testNotASavedGame(); }},
               {"players", [](const stdfs::path &) { testPlayers(); }},
               {"results", [](const stdfs::path &) { testResults(); }},
               {"which can be gone on with", [](const stdfs::path &dir) { testWhichCanBeGoneOnWith(dir); }},
           });
