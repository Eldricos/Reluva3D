// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/tools/self_player.h"

#include "common/random.h"
#include "common/zip.h"
#include "engines/familyfeud/tools/wordings.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <utility>

namespace reluva::familyfeud {

namespace {

using Marks = std::array<std::array<int, kSetsPerFile>, kRoundFiles>;

/** The set marked since `before`, by its file and half. Once all have been, they're cleared, and it's the only one. */
std::optional<std::pair<int, int>> newlyMarked(const Marks &before, const Marks &now) {
    std::optional<std::pair<int, int>> last;
    int marked = 0;
    for (int file = 0; file < kRoundFiles; ++file)
        for (int half = 0; half < kSetsPerFile; ++half) {
            if (!now[size_t(file)][size_t(half)])
                continue;
            last = {file, half};
            ++marked;
            if (!before[size_t(file)][size_t(half)])
                return last;
        }
    return marked == 1 && now != before ? last : std::nullopt;
}

} // namespace

int SelfPlayer::below(int n) const {
    return int(random::below(_random, uint32_t(n)));
}

void SelfPlayer::say(const std::string &what) {
    endPicture();
    std::printf("%s\n", what.c_str());
}

void SelfPlayer::show(const Surface &picture) {
    if (picture.pixels == _picture)
        return;
    endPicture();
    _picture = picture.pixels;
    _sum = crc32(_picture.data(), _picture.size());
    ++_pictures;
}

void SelfPlayer::endPicture() {
    if (_shownFor)
        std::printf("%08x for %d\n", _sum, _shownFor);
    _shownFor = 0;
}

void SelfPlayer::wait(const Surface &picture, int sixteenths) {
    show(picture);
    _shownFor += sixteenths;
}

void SelfPlayer::play(TuneId tune) {
    say(Program::tuneName(tune));
}

void SelfPlayer::silence() {
    say("silence");
}

uint16_t SelfPlayer::ticks() const {
    return uint16_t(below(0x10000));
}

void SelfPlayer::noticeQuestions() {
    const auto take = [this](bool fastMoney, const Marks &before, const Marks &now) {
        const auto set = newlyMarked(before, now);
        QuestionFile file;
        if (!set || _data.questions(fastMoney, set->first + 1, file))
            return false;
        _questions = file.sets[size_t(set->second)];
        _isFastMoney = fastMoney;
        say(questionFileName(fastMoney, set->first + 1) + ", set " + std::to_string(set->second + 1));
        return true;
    };
    if (take(false, _seen.rounds, _asked.rounds)) {
        ++_games;
        _round = -1;
        _skill = std::array{95, 65, 25}[size_t(below(3))];
    }
    if (take(true, _seen.fastMoney, _asked.fastMoney)) {
        _line = 0;
        _repeated = false;
        _firstSaid.clear();
    }
    _seen = _asked;
}

Key SelfPlayer::key(const Surface &picture, Asked asked) {
    show(picture);
    noticeQuestions();
    _shownFor += 1;
    const int chance = below(100);
    if (asked == Asked::kLine) {
        if (!_typing || _keys.empty())
            planLine();
        const Key next = _keys.back();
        _keys.pop_back();
        return next;
    }
    if (asked == Asked::kRing) {
        if (!std::exchange(_ringing, true))
            startRound();
        return chance < 45 ? 'A' : chance < 90 ? 'L' : kOtherKey;
    }
    _ringing = false;
    if (chance < 5)
        return kSoundKey;
    if (asked == Asked::kChampion)
        return chance < 45 ? kDownKey : chance < 55 ? kUpKey : chance < 90 ? kReturnKey : kEscapeKey;
    // Whichever two of them the game takes here, one comes up before long.
    if (asked == Asked::kChoice)
        return std::array{'1', '2', 'Y', 'N'}[size_t(below(4))];
    return ' ';
}

std::optional<Key> SelfPlayer::pressed(const Surface &picture, Asked asked) {
    show(picture);
    if (asked == Asked::kAnything) { // the game drops what was pressed before, and asks for something new
        _typing = false;
        return below(20) == 0 ? std::optional(kOtherKey) : std::nullopt;
    }
    if (asked == Asked::kRing) {
        if (!std::exchange(_ringing, true)) {
            noticeQuestions();
            startRound();
        }
        return _looksToRing-- == 0 ? std::optional<Key>(' ') : std::nullopt;
    }
    if (!_typing)
        planLine();
    if (_keys.empty() || ++_looks % _looksPerKey != 0)
        return std::nullopt;
    const Key next = _keys.back();
    _keys.pop_back();
    return next;
}

void SelfPlayer::startRound() {
    ++_round;
    _said.clear();
    _looksToRing = below(6); // the computer rings by the fifth
}

void SelfPlayer::planLine() {
    _typing = true;
    std::string text;
    if (_isFastMoney)
        text = fastMoneyAnswer();
    else if (_round >= 0)
        text = roundAnswer();
    else
        text = std::array{"ADA", "BOB", "THE LONGEST NAME", "CY"}[size_t(below(4))];
    _ringing = false;
    say("types " + text);
    _keys.clear();
    for (const char letter : text) {
        if (below(25) == 0)
            _keys.insert(_keys.end(), {'Q', kBackspaceKey});
        _keys.push_back(letter);
    }
    _keys.push_back(kReturnKey);
    std::ranges::reverse(_keys);
    // Now and then too slowly for any clock.
    _looks = 0;
    _looksPerKey = 300;
    if (below(12) != 0)
        _looksPerKey = 1 + below(8);
}

std::string SelfPlayer::roundAnswer() {
    // The first round's question may be the set's fifth (0x3215).
    const size_t asked = _round == 0 && below(3) == 0 ? size_t(kQuestionsPerSet) - 1 : size_t(_round);
    const std::vector<Answer> &answers = _questions[asked].answers;
    if (below(100) >= _skill) {
        if (below(2) == 0)
            return "QXJV";
        return spell(_questions[(asked + 1) % size_t(kQuestionsPerSet)].answers.front());
    }
    size_t best = 0;
    while (best + 1 < answers.size() && _said.contains(best))
        ++best;
    size_t given = best;
    if (below(4) == 0)
        given = size_t(below(int(answers.size())));
    _said.insert(given);
    return spell(answers[given]);
}

std::string SelfPlayer::fastMoneyAnswer() {
    if (_line == 0)
        ++_fastMoneys;
    constexpr size_t kEach = size_t(kQuestionsPerSet);
    const std::vector<Answer> &answers = _questions[_line % kEach].answers;
    const bool second = _line >= kEach;
    const std::optional<size_t> first = second ? _firstSaid[_line - kEach] : std::nullopt;
    if (first && !std::exchange(_repeated, false) && below(8) == 0) {
        _repeated = true; // and asked again
        return spell(answers[*first]);
    }
    std::optional<size_t> given;
    if (below(100) < _skill)
        given = first == size_t(0) && answers.size() > 1 ? 1 : 0;
    if (!second)
        _firstSaid.push_back(given);
    // The two never play more than ten lines, but a misspelt repeat may count as something else.
    _line = std::min(_line + 1, kEach * 2 - 1);
    if (given)
        return spell(answers[*given]);
    return below(3) == 0 ? "" : "QXJV";
}

std::string SelfPlayer::spell(const Answer &answer) {
    const std::vector<std::string> ways = wordings(answer.pattern);
    std::string text = ways[size_t(below(int(ways.size())))];
    if (below(5) == 0) {
        const std::vector<std::string> slips = misspellings(text);
        if (!slips.empty())
            text = slips[size_t(below(int(slips.size())))];
    }
    return text;
}

} // namespace reluva::familyfeud
