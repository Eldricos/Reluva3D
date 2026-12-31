// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/save.h"

#include "common/bytes.h"
#include "engines/director/battlegammon/places.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <string>

namespace reluva::director::battlegammon {

namespace {

constexpr int32_t kMark = 123308;
constexpr size_t kNameSize = 50;
constexpr size_t kMessageSize = 200;
constexpr size_t kHeaderSize = 136;
constexpr size_t kPositionSize = 456;

/** Reads a file whose size was checked. */
class Reader {
public:
    explicit Reader(std::span<const uint8_t> bytes) : _bytes(bytes) {}

    int32_t number() {
        const int32_t value = int32_t(readLE32(_bytes.data() + _at));
        _at += 4;
        return value;
    }
    /** One of 0 to `most`. */
    int upTo(int most) {
        const int32_t value = number();
        _isWrong = _isWrong || value < 0 || value > most;
        return _isWrong ? 0 : value;
    }
    std::string text(size_t size) {
        const auto from = _bytes.begin() + ptrdiff_t(_at);
        _at += size;
        return {from, std::find(from, from + ptrdiff_t(size), uint8_t{0})};
    }
    template<size_t N>
    void numbers(std::array<int, N> &out, int most) {
        for (int &n : out)
            n = upTo(most);
    }
    void refuse() { _isWrong = true; }
    bool isWrong() const { return _isWrong; }

private:
    std::span<const uint8_t> _bytes;
    size_t _at = 0;
    bool _isWrong = false;
};

class Writer {
public:
    void number(int value) {
        for (int shift = 0; shift < 32; shift += 8)
            bytes.push_back(uint8_t(uint32_t(value) >> shift));
    }
    template<size_t N>
    void numbers(const std::array<int, N> &all) {
        for (const int n : all)
            number(n);
    }
    void text(const std::string &text, size_t size) {
        const size_t used = std::min(text.size(), size - 1);
        bytes.insert(bytes.end(), text.begin(), text.begin() + ptrdiff_t(used));
        bytes.resize(bytes.size() + size - used);
    }

    std::vector<uint8_t> bytes;
};

Position readPosition(Reader &in) {
    Position position;
    const int turn = in.upTo(2);
    if (turn == 0)
        in.refuse();
    position.turn = turn == 2 ? kWhite : kBlack;
    if (const int doubler = in.upTo(2))
        position.lastDoubler = doubler - 1;
    // As white sees the board: white's own pieces first.
    Side side;
    in.numbers(side.own, kPieces);
    in.numbers(side.others, kPieces);
    for (const Counts &counts : {side.own, side.others})
        if (std::accumulate(counts.begin(), counts.end(), 0) != kPieces)
            in.refuse();
    position.board.set(kWhite, side);
    position.turnIsOver = in.number() != 0;
    position.doublings = in.upTo(kMostDoublings);
    // The library can throw a 7 (rules.md, Chance).
    in.numbers(position.left, 7);
    in.numbers(position.thrown, 7);
    position.message = in.text(kMessageSize);
    return position;
}

void writePosition(const Position &position, Writer &out) {
    out.number(position.turn + 1);
    out.number(position.lastDoubler ? *position.lastDoubler + 1 : 0);
    const Side side = position.board.seenBy(kWhite);
    out.numbers(side.own);
    out.numbers(side.others);
    out.number(position.turnIsOver);
    out.number(position.doublings);
    out.numbers(position.left);
    out.numbers(position.thrown);
    out.text(position.message, kMessageSize);
}

} // namespace

Error readSave(std::span<const uint8_t> bytes, Save &out) {
    const Error damaged = Error::fail("isn't a saved game of Battlegammon, or is damaged");
    if (bytes.size() < kHeaderSize + kPositionSize)
        return damaged;
    Reader in(bytes);
    Save save;
    if (in.number() != kMark)
        return damaged;
    save.table.board = in.upTo(3);
    save.table.is3D = in.number() != 0;
    save.table.homeOnTheRight = in.number() != 0;
    for (GamePlayer &player : save.players) {
        player.level = in.upTo(3);
        player.score = in.upTo(kMostScore);
        player.name = in.text(kNameSize);
    }
    const int32_t positions = in.number();
    if (in.isWrong() || save.table.board == 0 || positions < 1 ||
        size_t(positions) > (bytes.size() - kHeaderSize) / kPositionSize)
        return damaged;
    for (int32_t i = 0; i < positions; ++i)
        save.history.push_back(readPosition(in));
    if (in.isWrong())
        return damaged;
    out = std::move(save);
    return Error::success();
}

std::vector<uint8_t> writeSave(const Save &save) {
    Writer out;
    out.number(kMark);
    out.number(save.table.board);
    out.number(save.table.is3D);
    out.number(save.table.homeOnTheRight);
    for (const GamePlayer &player : save.players) {
        out.number(player.level);
        out.number(player.score);
        out.text(player.name, kNameSize);
    }
    out.number(int(save.history.size()));
    for (const Position &position : save.history)
        writePosition(position, out);
    return std::move(out.bytes);
}

} // namespace reluva::director::battlegammon
