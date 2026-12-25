// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/career.h"

#include <limits>
#include <optional>
#include <string>
#include <utility>

namespace reluva::carmen {

namespace {

constexpr int kHighestRank = kRanks - 1;
constexpr int kCommended = 10; // after so many cases, again and again, at that rank

constexpr uint16_t kAnswers = 9020;
constexpr Rect kAnswerLine{206, 112, 290, 126}; // DS:1040
constexpr int kAnswerMargin = 4;
constexpr Rect kAnswerShown{190, 128, 306, 138};
constexpr int kLongestAnswer = 12;
constexpr int kTries = 5;
constexpr uint8_t kWhite = 15;
constexpr uint8_t kYellow = 14;

std::string trimmed(const std::string &words) {
    const size_t first = words.find_first_not_of(' ');
    return first == std::string::npos ? "" : words.substr(first, words.find_last_not_of(' ') + 1 - first);
}

// Asks for the word on one of the encyclopedia's pages, by 0166:185a.
bool passTest(Dashboard &dashboard, bool showAnswer) {
    Screen &screen = dashboard.screen();
    TextList answers;
    if (Error err = screen.data().loadTexts(kAnswers, answers))
        throw Ending{err};
    if (answers.strings.size() < size_t(kQuestions))
        throw Ending{Error::fail("CAR4.DAT: the encyclopedia's words are missing")};
    dashboard.tell(dashboard.text(Text::kOneMoreTest));
    const auto which = size_t(dashboard.chance().upTo(kQuestions - 1));
    const std::string answer = screen.data().writeOut(answers.strings[which]);
    dashboard.say(fillIn(dashboard.text(Text::kEncyclopedia), {std::to_string(dashboard.program().pages()[which])}));
    screen.canvas().fill(kAnswerLine, kWhite);
    if (showAnswer)
        write(screen.canvas(), screen.font(), "Answer: " + answer, kAnswerShown, Along::kCenter, Along::kCenter,
              kYellow);
    for (int i = 0; i < kTries; ++i) {
        const std::string typed = dashboard.type(kAnswerLine, kLongestAnswer, kAnswerMargin);
        dashboard.blink();
        if (sameName(trimmed(typed), answer))
            return true;
        dashboard.playThrough(kBeep);
    }
    dashboard.soundAlarm();
    return false;
}

// Where an agent has a new desk from a rank on, and who's there.
std::optional<std::pair<Text, Text>> newDesk(int rank) {
    switch (rank) {
    case 1:
        return std::pair(Text::kThirdFloor, Text::kAtThirdFloor);
    case 3:
        return std::pair(Text::kFourthFloor, Text::kAtFourthFloor);
    case 5:
        return std::pair(Text::kFifthFloor, Text::kAtFifthFloor);
    default:
        return {};
    }
}

} // namespace

// By 0166:07f0.
bool reward(Dashboard &dashboard, Agency &agency, bool leader, bool showAnswer) {
    const auto tell = [&](Text text) { dashboard.tell(dashboard.text(text)); };
    const auto keep = [&](const Error &err) {
        if (err)
            dashboard.warn(err);
    };
    const auto &promotions = dashboard.program().promotions();
    Agent agent = *agency.current();
    if (agent.cases < std::numeric_limits<uint8_t>::max())
        ++agent.cases;

    if (!leader && agent.cases == promotions[kHighestRank]) {
        keep(agency.retire());
        tell(Text::kRetiring);
        tell(Text::kFarewell);
        return false;
    }
    const bool promoted = agent.rank < kHighestRank && (leader || agent.cases >= promotions[agent.rank]);
    // Who fails hasn't solved the case either: the original ends before it writes anything.
    if (promoted && !leader && !passTest(dashboard, showAnswer))
        throw Ending{};
    if (promoted) {
        ++agent.rank;
        dashboard.names()[kAgentRank] = dashboard.screen().data().rankName(agent.rank);
    }
    keep(agency.update(agent));

    if (leader) {
        keep(agency.honor());
        for (const Text text : {Text::kLeaderCaught, Text::kTopRank, Text::kIntoFame, Text::kWatchOut})
            tell(text);
    } else if (promoted) {
        tell(agent.rank == 1 ? Text::kFirstPromotion : Text::kPromotion);
        if (const auto desk = newDesk(agent.rank)) {
            tell(desk->first);
            tell(desk->second);
        }
    } else {
        const bool commended = agent.rank == kHighestRank && agent.cases % kCommended == 0;
        tell(commended ? Text::kCommendation : Text::kOnYourRecord);
    }
    return true;
}

} // namespace reluva::carmen
