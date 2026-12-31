// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/formats/saves.h"

#include "common/inflate.h"
#include "common/text.h"
#include "common/zip.h"

#include <algorithm>
#include <bit>

namespace reluva::hasbroclassic {

namespace {

constexpr size_t kMost = size_t(1) << 20; // unpacked: the longest known is one of Rook's, of 11,350 bytes

constexpr uint16_t kVersion = 0x100; // the program's own (0x5b0228), which it checks
constexpr uint16_t kCardsTitle = 0;  // the collection: the card games, not the board games
constexpr size_t kHeaderSize = 10;   // version, collection, game, and the size of the game's data
constexpr size_t kTableSize = 0x88;  // who's at the table, and what's played (0x6f1ad8)
constexpr size_t kPlayersAt = 0x80;  // in the table, as the next three
constexpr size_t kGameAt = 0x82;
constexpr size_t kVariationAt = 0x84;
constexpr size_t kLevelAt = 0x86;
constexpr int kMostVariation = 2; // from 0: Rook has three, and stops at a fourth

constexpr size_t kNameSize = 16;
constexpr size_t kPlayerSize = 0x689; // as written (0x55dbff): three bytes fewer than in memory

// In a player, as written: a record for each of ten games, of a level, a
// variation, and ten counts for each of four variations.
constexpr size_t kGamesAt = 0x21;
constexpr size_t kGameSize = 0xa4;
constexpr size_t kCountsAt = 4;
constexpr int kVariations = 4;

uint16_t u16At(const std::vector<uint8_t> &d, size_t at) {
    return uint16_t(d[at] | d[at + 1] << 8);
}
uint32_t u32At(const std::vector<uint8_t> &d, size_t at) {
    return uint32_t(u16At(d, at)) | uint32_t(u16At(d, at + 2)) << 16;
}

int countAt(const std::vector<uint8_t> &d, size_t at) {
    // Each is a float; any that couldn't be a count is taken for none.
    const float value = std::bit_cast<float>(u32At(d, at));
    return value >= -1 && value <= 1e6F ? int(value) : 0;
}

std::string nameAt(const std::vector<uint8_t> &d, size_t at) {
    const auto from = d.begin() + std::ptrdiff_t(at);
    const auto to = from + std::ptrdiff_t(kNameSize);
    return std::string(from, std::find(from, to, uint8_t(0)));
}

// A gzip file (RFC 1952) with none of its optional fields, as the
// program's own zlib writes.
Error unpack(const std::vector<uint8_t> &file, std::vector<uint8_t> &out) {
    constexpr size_t kHead = 10;
    constexpr size_t kTail = 8;
    if (file.size() < kHead + kTail || file[0] != 0x1f || file[1] != 0x8b || file[2] != 8 || file[3] != 0)
        return Error::fail("not a gzip file as the game writes");
    size_t used = 0;
    if (Error e = inflateStream(file.data() + kHead, file.size() - kHead - kTail, out, used, kMost))
        return e;
    const size_t tail = kHead + used;
    if (u32At(file, tail) != crc32(out.data(), out.size()) || u32At(file, tail + 4) != out.size())
        return Error::fail("damaged: what it unpacks to doesn't match its checksum");
    return Error::success();
}

constexpr size_t kPlayersHead = 4; // which of them signed in last, and how many there are

Error unpackPlayers(const std::vector<uint8_t> &file, std::vector<uint8_t> &d) {
    if (Error e = unpack(file, d))
        return e;
    if (d.size() < kPlayersHead)
        return Error::fail("too short for a list of players");
    if (d.size() != kPlayersHead + size_t(u16At(d, 2)) * kPlayerSize)
        return Error::fail("not as long as its players come to");
    return Error::success();
}

} // namespace

const std::vector<CardGame> &cardGames() {
    // Rack-O and Hearts have each other's ending: the original's own slip.
    static const std::vector<CardGame> kGames = {{"Gin Rummy", "rmy"}, {"Free Parking", "fpk"}, {"Spades", "spd"},
                                                 {"Rack-O", "hrt"},    {"Hearts", "rak"},       {"Rook", "rok"},
                                                 {"Cribbage", "crb"},  {"Mille Bornes", "mbn"}, {"Solitaire", "sol"}};
    return kGames;
}

Error readSavedGame(const std::vector<uint8_t> &file, SavedGame &out) {
    std::vector<uint8_t> d;
    if (Error e = unpack(file, d))
        return e;
    if (d.size() < kHeaderSize + kTableSize)
        return Error::fail("too short for a saved game");
    if (u16At(d, 0) != kVersion || u16At(d, 2) != kCardsTitle)
        return Error::fail("not a saved game of this version of the card games");
    if (u32At(d, 6) != d.size() - kHeaderSize - kTableSize)
        return Error::fail("the game's data isn't as long as it says");
    SavedGame save;
    save.game = u16At(d, kHeaderSize + kGameAt);
    if (u16At(d, 4) != save.game || size_t(save.game) >= cardGames().size())
        return Error::fail("not one of the nine games");
    save.player = nameAt(d, kHeaderSize);
    save.players = u16At(d, kHeaderSize + kPlayersAt);
    save.variation = u16At(d, kHeaderSize + kVariationAt);
    save.level = u16At(d, kHeaderSize + kLevelAt);
    if (save.player.empty() || save.players < 1 || save.players > 4 || save.variation > kMostVariation ||
        save.level > 3)
        return Error::fail("nobody could be playing it");
    out = std::move(save);
    return Error::success();
}

Error readPlayers(const std::vector<uint8_t> &file, std::vector<std::string> &names) {
    names.clear();
    std::vector<uint8_t> d;
    if (Error e = unpackPlayers(file, d))
        return e;
    for (size_t at = kPlayersHead; at < d.size(); at += kPlayerSize)
        names.push_back(nameAt(d, at));
    return Error::success();
}

Error readResults(const std::vector<uint8_t> &file, std::vector<Results> &results) {
    results.clear();
    std::vector<uint8_t> d;
    if (Error e = unpackPlayers(file, d))
        return e;
    for (size_t player = kPlayersHead; player < d.size(); player += kPlayerSize)
        for (int game = 0; game < int(cardGames().size()); ++game)
            for (int variation = 0; variation < kVariations; ++variation) {
                // The counts of a kind are together: played, won, the hardest beaten, and seven more.
                const size_t at = player + kGamesAt + size_t(game) * kGameSize + kCountsAt + size_t(variation) * 4;
                const auto count = [&d, at](int kind) { return countAt(d, at + size_t(kind) * kVariations * 4); };
                if (count(0) > 0)
                    results.push_back({nameAt(d, player), game, variation, count(0), count(1), count(2)});
            }
    return Error::success();
}

int findPlayer(const std::vector<std::string> &names, std::string_view name) {
    const auto at = std::find_if(names.begin(), names.end(),
                                 [name](const std::string &other) { return text::equalsIgnoreCase(name, other); });
    return at == names.end() ? -1 : int(at - names.begin());
}

} // namespace reluva::hasbroclassic
