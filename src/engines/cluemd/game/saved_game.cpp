// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/saved_game.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <string>

namespace reluva::cluemd {

namespace {

// Where everything is: first what the game has from ds:3702, the ten
// players in it, and then its history.
constexpr size_t kFlagsAt = 0;
constexpr size_t kCurrentAt = 2;
constexpr size_t kSolutionAt = 4; // the room, the suspect and the weapon
constexpr size_t kDiceAt = 7;
constexpr size_t kStepsAt = 9;
constexpr size_t kChosenAt = 11;
constexpr size_t kWalkedAt = 13;
constexpr size_t kWayAt = 15;
constexpr size_t kPlayersAt = 28;
constexpr size_t kPlayerSize = 354;
constexpr size_t kHistoryAt = kPlayersAt + kSuspects * kPlayerSize; // how many, and then each
constexpr size_t kSaidSize = 7;
static_assert(kHistoryAt + 1 + kSavedHistory * kSaidSize == kSavedGameSize);
constexpr size_t kLongestWay = kPlayersAt - kWayAt;
constexpr int kGate = Board::kFirstOther; // the last place there is to stand

constexpr uint16_t kComments = 0x8000;
constexpr uint16_t kFast = 0x4000;
constexpr uint16_t kDiceShown = 0x2000;
constexpr uint16_t kSuggestShown = 0x1000;
constexpr uint16_t kDoneShown = 0x0800;
constexpr uint16_t kPlaying = 0x0400;

// In a player's record.
constexpr size_t kPlaceAt = 2;
constexpr size_t kCardCountAt = 4;
constexpr size_t kCardsAt = 6;
constexpr size_t kNotesAt = 15; // a person's; or for a computer, a row for each holder
constexpr size_t kNameAt = 345;
constexpr size_t kMostCards = kNotesAt - kCardsAt;
constexpr int kKindShift = 13;
constexpr uint16_t kIsComputer = 0x0400; // not set yet while the players are chosen
constexpr uint16_t kOut = 0x0200;
constexpr uint16_t kAutoReply = 0x0100;
constexpr uint16_t kCalled = 0x0080;

constexpr uint8_t kAccusation = 0x80; // with the suspect, of something said

Theory readTheory(const uint8_t *bytes) {
    return {bytes[0], bytes[1], bytes[2]};
}

bool isTheory(const Theory &theory) {
    const auto among = [](uint8_t card, int first, int count) { return card >= first && card < first + count; };
    return among(theory.room, kFirstRoomCard, kRooms) && among(theory.suspect, kFirstSuspectCard, kSuspects) &&
           among(theory.weapon, kFirstWeaponCard, kWeapons);
}

void writeTheory(uint8_t *bytes, const Theory &theory) {
    std::ranges::copy(theory.cards(), bytes);
}

uint16_t flagsOf(const SavedGame &game) {
    uint16_t flags = 0;
    if (game.comments)
        flags |= kComments;
    if (game.fast)
        flags |= kFast;
    if (!game.match)
        return flags;
    flags |= kPlaying;
    if (game.part == TurnPart::kDone)
        return flags | kDoneShown;
    if (game.part == TurnPart::kSuggesting)
        flags |= kSuggestShown;
    return flags | kDiceShown;
}

// All there is of a player before the game: on the way in, taking no turns yet.
void writePlayer(uint8_t *bytes, PlayerKind kind) {
    writeLE16(bytes, uint16_t(int(kind) << kKindShift | kOut | kAutoReply));
    writeLE16(bytes + kPlaceAt, Board::kCloakRoom);
}

void writeSeat(uint8_t *bytes, const Seat &seat, const Deductions &known) {
    int flags = int(seat.kind) << kKindShift;
    if (isComputer(seat.kind))
        flags |= kIsComputer;
    if (seat.out)
        flags |= kOut;
    if (seat.autoReply)
        flags |= kAutoReply;
    if (seat.called)
        flags |= kCalled;
    writeLE16(bytes, uint16_t(flags));
    writeLE16(bytes + kPlaceAt, seat.place);
    writeLE16(bytes + kCardCountAt, uint16_t(seat.cards.size()));
    std::ranges::copy(seat.cards, bytes + kCardsAt);
    if (!isComputer(seat.kind)) {
        std::ranges::copy(seat.notes, bytes + kNotesAt);
        return;
    }
    uint8_t *to = bytes + kNotesAt;
    for (int holder = 0; holder < Deductions::kHolders; ++holder)
        for (int card = 1; card < kCards; ++card)
            *to++ = uint8_t(known.of(holder, uint8_t(card)));
}

bool readSeat(const uint8_t *bytes, Seat &seat, Deductions &known) {
    const uint16_t flags = readLE16(bytes);
    seat.out = flags & kOut;
    seat.autoReply = flags & kAutoReply;
    seat.called = flags & kCalled;
    const uint16_t place = readLE16(bytes + kPlaceAt);
    const size_t count = readLE16(bytes + kCardCountAt);
    if (place > kGate || count > kMostCards)
        return false;
    seat.place = uint8_t(place);
    seat.cards.assign(bytes + kCardsAt, bytes + kCardsAt + count);
    const uint8_t *notes = bytes + kNotesAt;
    if (!isComputer(seat.kind)) {
        constexpr std::array kMarks = {kNoMark, kUnsureMark, kSeenMark, kGuiltyMark, kOwnMark};
        for (char &mark : seat.notes) {
            mark = char(*notes++);
            if (std::ranges::find(kMarks, mark) == kMarks.end())
                return false;
        }
        return true;
    }
    for (int holder = 0; holder < Deductions::kHolders; ++holder)
        for (int card = 1; card < kCards; ++card) {
            if (*notes > uint8_t(Deductions::Known::kHas))
                return false;
            known.remember(holder, uint8_t(card), Deductions::Known(*notes++));
        }
    return true;
}

// Whether every card is somebody's or the solution's, once, and enough play.
bool isDeal(const Match &match) {
    std::vector<uint8_t> cards = {match.solution().room, match.solution().suspect, match.solution().weapon};
    int players = 0;
    for (const Seat &seat : match.seats) {
        cards.insert(cards.end(), seat.cards.begin(), seat.cards.end());
        const bool plays = seat.kind != PlayerKind::kNeutral;
        players += plays;
        if (!plays && !(seat.out && seat.cards.empty()))
            return false;
    }
    std::ranges::sort(cards);
    if (players < kFewestPlayers || cards.size() != size_t(kCards - 1))
        return false;
    for (size_t i = 0; i < cards.size(); ++i)
        if (cards[i] != i + 1)
            return false;
    return true;
}

// Whether the board lets someone go along these places, none of them twice.
bool isWay(const std::vector<uint8_t> &places, const Board &board) {
    for (size_t i = 0; i < places.size(); ++i) {
        if (places[i] > kGate || std::ranges::count(places, places[i]) != 1)
            return false;
        if (i > 0 && std::ranges::count(board.places[places[i - 1]].ways, places[i]) == 0)
            return false;
    }
    return true;
}

// The way of whose turn it is, from where they are.
bool readWalk(const std::vector<uint8_t> &bytes, const Board &board, const Seat &seat, Walk &out) {
    const int steps = readLE16(&bytes[kStepsAt]);
    const size_t chosen = readLE16(&bytes[kChosenAt]);
    const size_t walked = readLE16(&bytes[kWalkedAt]);
    const Dice dice = {bytes[kDiceAt], bytes[kDiceAt + 1]};
    out.begin(seat.place, {});
    std::vector<uint8_t> places;
    if (chosen < kLongestWay && walked <= chosen)
        places.assign(&bytes[kWayAt], &bytes[kWayAt] + chosen + 1);
    const bool way = !places.empty() && places[walked] == seat.place && isWay(places, board);
    if (!steps) { // a way that's over is only for show, and what's left of it may be of another turn
        if (way && walked == chosen)
            out = Walk(places, walked, {});
        return true;
    }
    if (!way || steps > 2 * kDie)
        return false;
    if (dice.first <= kDie && dice.second <= kDie && steps == dice.total() + int(chosen - walked)) {
        out = Walk(places, walked, dice);
        return true;
    }
    // The original goes on with a computer player's turn from fewer dice
    // than steps, and may have been saved again since.
    if (!isComputer(seat.kind))
        return false;
    const int first = std::min(steps, kDie);
    out.begin(seat.place, {first, steps - first});
    return true;
}

bool readHistory(const uint8_t *bytes, std::vector<Said> &out) {
    const size_t count = *bytes++;
    if (count > kSavedHistory)
        return false;
    for (size_t i = 0; i < count; ++i, bytes += kSaidSize) {
        Said said;
        said.who = bytes[0];
        said.theory = readTheory(bytes + 1);
        said.accusation = bytes[2] & kAccusation;
        said.theory.suspect &= uint8_t(~kAccusation);
        if (said.who >= kSuspects || !isTheory(said.theory))
            return false;
        out.push_back(said);
        if (said.accusation) // which nobody answers: the original leaves something else there
            continue;
        for (size_t answer = 4; answer < kSaidSize; ++answer) {
            if (bytes[answer] > kSuspects)
                return false;
            if (bytes[answer])
                out.back().answered[size_t(bytes[answer]) - 1] = true;
        }
    }
    return true;
}

void writeHistory(uint8_t *bytes, const std::vector<Said> &history) {
    const size_t count = std::min(history.size(), kSavedHistory);
    *bytes++ = uint8_t(count);
    for (size_t i = history.size() - count; i < history.size(); ++i, bytes += kSaidSize) {
        const Said &said = history[i];
        bytes[0] = said.who;
        writeTheory(bytes + 1, said.theory);
        if (said.accusation)
            bytes[2] |= kAccusation;
        size_t answer = 4;
        for (int who = 0; who < kSuspects; ++who)
            if (said.answered[size_t(who)] && answer < kSaidSize)
                bytes[answer++] = uint8_t(who + 1);
    }
}

} // namespace

std::vector<uint8_t> writeSavedGame(const SavedGame &game) {
    std::vector<uint8_t> out(kSavedGameSize);
    writeLE16(&out[kFlagsAt], flagsOf(game));
    for (size_t i = 0; i < game.players.size(); ++i) {
        uint8_t *record = &out[kPlayersAt + i * kPlayerSize];
        if (game.match)
            writeSeat(record, game.match->seats[i], game.known[i]);
        else
            writePlayer(record, game.players[i].kind);
        std::ranges::copy(game.players[i].name.substr(0, kLongestName), record + kNameAt);
    }
    if (!game.match)
        return out;

    const Match &match = *game.match;
    writeLE16(&out[kCurrentAt], uint16_t(match.current));
    writeTheory(&out[kSolutionAt], match.solution());
    const Dice dice = match.walk.dice();
    out[kDiceAt] = uint8_t(dice.first);
    out[kDiceAt + 1] = uint8_t(dice.second);
    const std::vector<uint8_t> &places = match.walk.places();
    writeLE16(&out[kStepsAt], uint16_t(match.walk.steps()));
    writeLE16(&out[kChosenAt], uint16_t(places.size() - 1));
    writeLE16(&out[kWalkedAt], uint16_t(match.walk.walked()));
    std::ranges::copy(places, &out[kWayAt]);
    writeHistory(&out[kHistoryAt], match.history);
    return out;
}

Error readSavedGame(const std::vector<uint8_t> &bytes, const Board &board, SavedGame &out) {
    const Error damaged = Error::fail("It isn't a saved game, or it's damaged");
    if (bytes.size() != kSavedGameSize)
        return damaged;
    const uint16_t flags = readLE16(&bytes[kFlagsAt]);
    out = {};
    out.comments = flags & kComments;
    out.fast = flags & kFast;
    for (size_t i = 0; i < out.players.size(); ++i) {
        const uint8_t *record = &bytes[kPlayersAt + i * kPlayerSize];
        const int kind = readLE16(record) >> kKindShift;
        if (kind >= kPlayerKinds)
            return damaged;
        out.players[i].kind = PlayerKind(kind);
        for (size_t c = 0; c < kLongestName && record[kNameAt + c]; ++c) {
            const char letter = char(record[kNameAt + c]);
            if (letter < ' ' || letter > '~')
                return damaged;
            out.players[i].name += letter;
        }
    }
    if (!(flags & kPlaying))
        return Error::success();

    const Theory solution = readTheory(&bytes[kSolutionAt]);
    Match &match = out.match.emplace(board, solution);
    for (size_t i = 0; i < match.seats.size(); ++i) {
        Seat &seat = match.seats[i];
        seat.kind = out.players[i].kind;
        seat.name = out.players[i].name;
        if (!readSeat(&bytes[kPlayersAt + i * kPlayerSize], seat, out.known[i]))
            return damaged;
    }
    match.current = readLE16(&bytes[kCurrentAt]);
    if (!isTheory(solution) || !isDeal(match) || match.current >= kSuspects ||
        match.seat().kind == PlayerKind::kNeutral || !readWalk(bytes, board, match.seat(), match.walk) ||
        !readHistory(&bytes[kHistoryAt], match.history))
        return damaged;

    const bool person = !isComputer(match.seat().kind);
    if (person && (match.seat().out || (flags & kDoneShown)))
        out.part = TurnPart::kDone;
    else if (person && (flags & kSuggestShown) && Board::isRoom(match.seat().place) &&
             match.seat().place != Board::kCloakRoom)
        out.part = TurnPart::kSuggesting;
    return Error::success();
}

} // namespace reluva::cluemd
