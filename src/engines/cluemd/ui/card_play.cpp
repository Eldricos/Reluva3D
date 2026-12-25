// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/card_play.h"

#include "engines/cluemd/ui/card_table.h"

#include <algorithm>

namespace reluva::cluemd {

namespace {

using Layout = CardTable::Layout;
using Prompt = CardTable::Prompt;

constexpr uint8_t kNameColour = 3;

Outcome chooseFrom(Desk &desk, int first, int count, Prompt prompt, uint8_t &card) {
    std::vector<uint8_t> cards;
    for (int i = 0; i < count; ++i)
        cards.push_back(uint8_t(first + i));
    CardTable table(desk, count > 10 ? Layout::kTwelve : Layout::kTen, cards, prompt);
    table.draw(false);
    int chosen = 0;
    const Outcome outcome = table.choose(chosen);
    card = uint8_t(first + chosen);
    return outcome;
}

// Shows cards' backs, each turned over while the button is held on it,
// until [ Exit ]. `mayLook` is asked before one is turned.
template<typename MayLook>
Outcome look(Desk &desk, CardTable &table, const std::vector<uint8_t> &cards, MayLook mayLook) {
    for (;;) {
        if (const Outcome outcome = desk.wait(); outcome != Outcome::kGoOn)
            return outcome;
        const Point at = desk.stage().pointer();
        if (table.exitAt(at))
            return Outcome::kGoOn;
        const int place = table.cardAt(at);
        if (place < 0 || !mayLook(place))
            continue;
        table.put(place, cards[size_t(place)]);
        desk.stage().waitForRelease();
        table.put(place, kCardBack);
    }
}

} // namespace

std::string nameOf(const GameText &text, const Match &match, int who) {
    const std::string &name = match.seats[size_t(who)].name;
    return text.suspects[size_t(who)] + (name.empty() ? "" : " (" + name + ")");
}

Outcome chooseSuggestion(Desk &desk, Theory &theory) {
    const Outcome outcome = chooseFrom(desk, kFirstSuspectCard, kSuspects, Prompt::kSuggestSuspect, theory.suspect);
    return outcome == Outcome::kGoOn
               ? chooseFrom(desk, kFirstWeaponCard, kWeapons, Prompt::kSuggestWeapon, theory.weapon)
               : outcome;
}

Outcome chooseAccusation(Desk &desk, Theory &theory) {
    Outcome outcome = chooseFrom(desk, kFirstSuspectCard, kSuspects, Prompt::kAccuseSuspect, theory.suspect);
    if (outcome == Outcome::kGoOn)
        outcome = chooseFrom(desk, kFirstRoomCard, kRooms, Prompt::kAccuseRoom, theory.room);
    if (outcome == Outcome::kGoOn)
        outcome = chooseFrom(desk, kFirstWeaponCard, kWeapons, Prompt::kAccuseWeapon, theory.weapon);
    return outcome;
}

// 0649:01a7.
Outcome chooseReplies(Desk &desk, const Match &match, std::vector<Answer> &answers) {
    const GameText &text = desk.data().program.text;
    for (Answer &answer : answers) {
        if (match.seats[size_t(answer.who)].autoReply || answer.cards.size() < 2)
            continue;
        ask(desk.stage(), "[0][|" + nameOf(text, match, answer.who) + message(text, Message::kReplyByHand));
        CardTable table(desk, Layout::kTen, answer.cards);
        table.draw(false);
        int chosen = 0;
        if (const Outcome outcome = table.choose(chosen); outcome != Outcome::kGoOn)
            return outcome;
        answer.shown = answer.cards[size_t(chosen)];
    }
    return Outcome::kGoOn;
}

// 0392:0781.
Outcome showAnswers(Desk &desk, Match &match, const std::vector<Answer> &answers) {
    const GameText &text = desk.data().program.text;
    std::vector<uint8_t> shown;
    for (const Answer &answer : answers)
        shown.push_back(answer.shown);

    constexpr int kNameColumns[] = {0, 13, 26}; // ds:04d9
    constexpr int kNameRow = 10;
    CardTable table(desk, Layout::kThree, std::vector<uint8_t>(shown.size(), kCardBack));
    table.draw(true);
    for (size_t i = 0; i < answers.size(); ++i) {
        Canvas &canvas = desk.stage().canvas();
        const std::string &name = match.seats[size_t(answers[i].who)].name;
        canvas.write(kNameColumns[i], kNameRow, kNameColour, text.suspects[size_t(answers[i].who)]);
        if (!name.empty())
            canvas.write(kNameColumns[i], kNameRow + 1, kNameColour, "(" + name + ")");
    }
    const Outcome outcome = look(desk, table, shown, [](int) { return true; });
    for (const uint8_t card : shown) // looked at or not
        match.seat().mark(card, kSeenMark);
    return outcome;
}

// 0608:0009.
Outcome snoop(Desk &desk, Match &match, Chance &chance) {
    constexpr int kNamesPerRow = 5; // ds:0445
    constexpr int kNameColumns = 8;
    constexpr int kNameRows[] = {10, 22};

    std::vector<int> others;
    std::vector<uint8_t> suspects;
    for (int who = 0; who < kSuspects; ++who)
        if (who != match.current && !match.seats[size_t(who)].cards.empty()) {
            others.push_back(who);
            suspects.push_back(uint8_t(kFirstSuspectCard + who));
        }
    CardTable players(desk, Layout::kTen, suspects, Prompt::kSnoopPlayer);
    players.draw(false);
    for (int i = 0; i < int(others.size()); ++i)
        desk.stage().canvas().write(i % kNamesPerRow * kNameColumns, kNameRows[i / kNamesPerRow], kNameColour,
                                    match.seats[size_t(others[size_t(i)])].name);
    int chosen = 0;
    if (const Outcome outcome = players.choose(chosen); outcome != Outcome::kGoOn)
        return outcome;

    // Their cards, from any one of them on, so that a card isn't known by its place.
    std::vector<uint8_t> cards = match.seats[size_t(others[size_t(chosen)])].cards;
    std::ranges::rotate(cards, cards.begin() + chance.below(int(cards.size())));
    CardTable table(desk, Layout::kTen, std::vector<uint8_t>(cards.size(), kCardBack), Prompt::kSnoopCard);
    table.draw(true);
    int seen = -1;
    return look(desk, table, cards, [&](int place) {
        if (seen >= 0 && place != seen)
            return false;
        seen = place;
        match.seat().mark(cards[size_t(place)], kSeenMark);
        return true;
    });
}

Outcome showOwnCards(Desk &desk, const Seat &seat) {
    CardTable table(desk, Layout::kTen, std::vector<uint8_t>(seat.cards.size(), kCardBack));
    table.draw(true);
    return look(desk, table, seat.cards, [](int) { return true; });
}

} // namespace reluva::cluemd
