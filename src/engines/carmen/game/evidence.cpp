// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/game/evidence.h"

#include "engines/carmen/game/animate.h"
#include "engines/carmen/game/search.h"
#include "engines/carmen/ui/window.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace reluva::carmen {

namespace {

constexpr Point kWindowMiddle{76, 107};
constexpr int kLast = 5; // of the small buttons

// The evidence computer.
constexpr uint16_t kTraitNames = 9005; // after another
constexpr int kFirstFavorite = 3;      // the artist, then the author
constexpr uint16_t kComputing = 10025;
constexpr int kComputeTicks = 108;
constexpr int kThinkTicks = 72;
constexpr int kInputTicks = 72;
constexpr int kEnteredTicks = 216;
constexpr int kResultTicks = 144;
constexpr size_t kFullList = 8; // of suspects, which leaves no room for the empty line above them

// The Capture Robot being got ready.
constexpr uint16_t kRobotSet = 900;
constexpr int kRobotMargin = 8;
constexpr WindowFrame kRobotFrame{3, 3, false}; // DS:42f4
constexpr std::array<uint16_t, 4> kRobotSounds = {10007, 10322, 10320, 10324};
constexpr uint16_t kRobotReady = 10005;
constexpr int kBuiltTicks = 48;
constexpr int kReadyTicks = 36;
constexpr int kActivatedTicks = 144;

// The dossiers.
constexpr uint16_t kPortraits = 850;
constexpr uint16_t kPromotedLeader = 866; // the leader's, for an agent who has caught them once
constexpr int kPromotedRank = 6;
constexpr int kPortraitBank = 4;
constexpr int kPortraitMargin = 1;
constexpr WindowFrame kPortraitFrame{3, 12, false}; // DS:11d4
constexpr uint16_t kFiles = 9015;
constexpr int kPages = 4;
constexpr int kOnPage = 4;

TextList loadTexts(const Dashboard &dashboard, uint16_t id) {
    TextList texts;
    if (Error err = dashboard.screen().data().loadTexts(id, texts))
        throw Ending{err};
    return texts;
}

Rect inTheMiddle(int width, int height, int margin) {
    const Point at{kWindowMiddle.x - width / 2, kWindowMiddle.y - height / 2};
    return grown({at.x, at.y, at.x + width, at.y + height}, margin, margin);
}

// By 0560:1ec0.
void readyRobot(Dashboard &dashboard) {
    Screen &screen = dashboard.screen();
    const Animation &robot = dashboard.program().scene(Scene::kWarrant).at(0);
    const PictureBank pictures = screen.load(DataFile::kInterface, kRobotSet);
    const Window window(screen.canvas(), inTheMiddle(robot.area.width(), robot.area.height(), kRobotMargin),
                        kRobotFrame);
    animate(screen, dashboard.sounds(), robot, pictures, kRobotSounds);
    screen.wait(kBuiltTicks);
    dashboard.playThrough(kRobotReady);
    screen.wait(kReadyTicks);
    dashboard.say(dashboard.text(Text::kRobotActivated));
    screen.wait(kActivatedTicks);
}

void issueWarrant(Dashboard &dashboard, Case &theCase, int suspect) {
    const std::string &name = dashboard.program().text(TextGroup::kSuspects, suspect);
    dashboard.say(dashboard.text(Text::kWarrantEntered));
    dashboard.screen().wait(kEnteredTicks);
    dashboard.say(fillIn(dashboard.text(Text::kWarrantIssued), {name}));
    if (!theCase.warrant()) {
        readyRobot(dashboard);
    } else {
        if (theCase.warrant() != suspect) {
            dashboard.screen().wait(kEnteredTicks);
            dashboard.say(dashboard.text(Text::kWarrantCanceled));
        }
        dashboard.screen().wait(kEnteredTicks);
    }
    theCase.setWarrant(suspect);
}

// By 0560:1ccc. It gives what the other two do.
int compute(Dashboard &dashboard, Case &theCase) {
    Screen &screen = dashboard.screen();
    if (!theCase.anyEvidence()) {
        dashboard.announce(Text::kInputRequired, kInputTicks);
        return kNoButton;
    }
    dashboard.sounds().play(kComputing);
    for (const uint64_t end = screen.after(kComputeTicks); !screen.over(end);)
        dashboard.blink(kNoButton, false);
    dashboard.sounds().stop();
    screen.wait(kThinkTicks);
    const std::vector<int> suspects = theCase.matches();
    spend(dashboard, theCase, 1);
    if (suspects.size() == 1) {
        issueWarrant(dashboard, theCase, suspects.front());
        return kNoButton;
    }

    if (suspects.empty()) {
        dashboard.say(dashboard.text(Text::kNoSuspects), Along::kCenter, Along::kCenter);
    } else {
        dashboard.announce(Text::kInsufficientData, kResultTicks);
        std::string list = dashboard.text(Text::kPossibleSuspects);
        if (suspects.size() != kFullList)
            list += '\r';
        for (size_t i = 0; i < suspects.size(); ++i)
            list += (i ? "\r" : "") + dashboard.program().text(TextGroup::kSuspects, suspects[i]);
        dashboard.say(list, Along::kCenter);
    }
    return dashboard.waitForAny(dashboard.text(Text::kContinue));
}

// By 02fb:0099.
int readDossier(Dashboard &dashboard, int suspect, int rank, const std::string &file) {
    Screen &screen = dashboard.screen();
    const bool promoted = !suspect && rank == kPromotedRank;
    const PictureBank portrait =
        screen.loadOne(DataFile::kSuspects, promoted ? kPromotedLeader : uint16_t(kPortraits + suspect), kPortraitBank);
    dashboard.say(dashboard.program().text(TextGroup::kSuspects, suspect) + ", " + file);
    const Rect inside = inTheMiddle(portrait[0].width, portrait[0].height, kPortraitMargin);
    const Window window(screen.canvas(), inside, kPortraitFrame);
    screen.canvas().picture(inside.left + kPortraitMargin, inside.top + kPortraitMargin, portrait[0]);
    return dashboard.waitForAny(dashboard.text(Text::kContinue));
}

} // namespace

// By 0560:1b03.
int useEvidence(Dashboard &dashboard, Case &theCase) {
    const GameData &data = dashboard.screen().data();
    const TextList names = loadTexts(dashboard, kTraitNames);
    const auto show = [&](int trait) {
        const std::string now = data.writeOut(theCase.evidenceWords(trait));
        // Artists and authors say themselves what they are.
        const bool named = trait < kFirstFavorite || now.empty();
        dashboard.labelSetting(trait + 1, named ? data.writeOut(names.strings.at(size_t(trait) + 1)) + ": " : "", now);
    };
    dashboard.clearPanel();
    for (int trait = 0; trait < kTraits; ++trait)
        show(trait);
    dashboard.label(0, dashboard.text(Text::kCompute));
    int current = 1;
    for (;;) {
        const int chosen = dashboard.choose(current);
        if (chosen == kNoButton)
            return kNoButton;
        if (chosen >= kSmallButtons)
            return dashboard.pressLarge(chosen - kSmallButtons);
        dashboard.pressSmall(chosen);
        if (!chosen)
            return compute(dashboard, theCase);
        current = chosen;
        theCase.changeEvidence(chosen - 1);
        show(chosen - 1);
    }
}

// By 0560:1a5c.
int readDossiers(Dashboard &dashboard, int rank) {
    const TextList files = loadTexts(dashboard, kFiles);
    int page = 0;
    int current = kLast;
    dashboard.showMenu(Menu::kDossiers, page);
    for (;;) {
        const Dashboard::Choice choice = dashboard.pick(current);
        if (!choice.small)
            return choice.large;
        current = choice.small;
        if (current == kLast) {
            page = (page + 1) % kPages;
        } else {
            const int suspect = page * kOnPage + current - 1;
            const int pressed = readDossier(dashboard, suspect, rank, files.strings.at(size_t(suspect)));
            if (pressed != kNoButton)
                return pressed;
        }
        dashboard.showMenu(Menu::kDossiers, page);
    }
}

} // namespace reluva::carmen
