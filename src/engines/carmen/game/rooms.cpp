// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's rooms (from 0444:0511 on), desks (0444:0cf0), Personnel
// (07cf:0006) and Hall of Fame (0349:03c9).

#include "engines/carmen/game/rooms.h"

#include "engines/carmen/game/animate.h"
#include "engines/carmen/game/roster.h"

#include <algorithm>
#include <array>

namespace reluva::carmen {

namespace {

constexpr int kBasement = 0;
constexpr int kFirstDesk = 2; // the floor of the first, and of Personnel
constexpr int kLab = 3;
constexpr int kLounge = 4;
constexpr int kDesk = 0; // the way to it, as Rooms::enter() has it

// Of the program's colours.
constexpr uint8_t kBlack = 0;
constexpr uint8_t kFormShadow = 7;
constexpr uint8_t kBlue = 9;
constexpr uint8_t kRed = 12;
constexpr uint8_t kWhite = 15;

// Everybody's portrait: Diane, then each desk's agent. Each has one of the sets of colours that the first of them gives.
constexpr uint16_t kStaff = 71;
constexpr int kDianeBank = 5;
constexpr int kDeskBank = 4;
constexpr int kStaffMiddle = 72;

constexpr Rect kAnyKeyArea{160, 140, 280, 170}; // DS:2074
constexpr Rect kDianeSays{8, 0, 146, 73};       // DS:3456
constexpr Rect kDeskSays{8, 0, 134, 67};        // DS:2756
constexpr Rect kDeskSaysMore{8, 0, 160, 67};    // DS:275e

// The duty roster.
constexpr Rect kBoard{147, 24, 320, 184}; // DS:2746
constexpr Rect kSheet{150, 26, 317, 182}; // DS:274e
constexpr int kBoardMargin = 7;
constexpr uint16_t kLiftSet = 100;
constexpr int kClipPicture = 19; // in the lift's set
constexpr int kClipTop = 23;
constexpr int kBoardColor = 10; // of its colours
constexpr int kSheetColor = 4;
// Its lines for names, in two columns (DS:398a).
constexpr int kLines = 12;
constexpr Rect kFirstLine{152, 47, 234, 58};
constexpr Rect kNextColumn{234, 47, 316, 58};

// The form.
constexpr Rect kForm{164, 40, 318, 190};     // DS:3436
constexpr Rect kFormText{172, 46, 312, 186}; // DS:343e
constexpr Rect kNameLine{198, 74, 286, 84};  // DS:3446
constexpr Rect kUnderName{196, 84, 288, 85}; // DS:344e
constexpr uint8_t kAgentName = 6;            // of the names that texts call for
constexpr uint8_t kAgentRank = 7;

// The Lab and the Lounge.
constexpr uint16_t kLabSet = 200;
constexpr uint16_t kLoungeSet = 220;
constexpr int kRoomBank = 5;
constexpr uint16_t kLabSayings = 7050;
constexpr uint16_t kLoungeSayings = 7051;      // and the two after it, as what the machine does
constexpr Rect kSayingArea{40, 150, 280, 184}; // DS:2058
constexpr int kSayingTicks = 216;

// The Hall of Fame.
constexpr uint16_t kFameSet = 240;
constexpr uint16_t kFameTune = 12020;
constexpr Rect kFirstName{68, 48, 300, 59};
constexpr int kSecondNames = 176;               // where their other column starts
constexpr Rect kFameKeyArea{72, 180, 248, 197}; // DS:206c

Rect moved(Rect area, int across, int down) {
    area.translate(across, down);
    return area;
}

// The places on a duty roster, whether or not they have a name: the arrow keys go to all of them.
std::vector<Button> lines() {
    std::vector<Button> all;
    for (int i = 0; i < 2 * kLines; ++i) {
        const Rect &first = i < kLines ? kFirstLine : kNextColumn;
        const int row = i % kLines;
        all.push_back({moved(first, 0, row * first.height()), row, row + kLines, std::max(i - 1, i - row),
                       std::min(i + 1, i - row + kLines - 1)});
    }
    return all;
}

// The rank and cases of an agent whose name is the word a developer's starts with, then a figure from 1 to 7
// (07cf:0325).
void promote(Agent &agent, std::string_view word, const std::array<uint8_t, kRanks> &promotions) {
    constexpr int kLastCase = 69;
    if (word.empty() || agent.name.size() <= word.size() || !sameName(agent.name.substr(0, word.size()), word))
        return;
    const int figure = agent.name[word.size()] - '0';
    if (figure < 1 || figure > kRanks)
        return;
    agent.rank = uint8_t(std::min(figure, kRanks - 1));
    agent.cases = uint8_t(figure == kRanks ? kLastCase : promotions[size_t(figure)] - 1);
}

} // namespace

bool Rooms::enter(int floor, int way) {
    const WhileWaiting still(_screen, {});
    if (way != kDesk && floor > kLounge) {
        fame();
        return false;
    }
    _screen.reveal({});
    if (way == kDesk && floor == kBasement) {
        RosterWindow(_screen, _sounds, _windows, _agency).run();
        return false;
    }
    if (way == kDesk)
        return desk(floor, false);
    if (floor == kFirstDesk)
        return personnel() && desk(floor, true);
    if (floor == kLab)
        lab();
    else
        lounge();
    return false;
}

void Rooms::say(const std::string &words, const Rect &area) {
    const Canvas under = _screen.canvas();
    _windows.bubble(words, area);
    _windows.pressAnyKey(kAnyKeyArea);
    _screen.canvas() = under;
}

std::string Rooms::rankName(const Agent &agent) const {
    return _screen.data().rankName(agent.rank);
}

// By 0444:0f52.
std::vector<Agent> Rooms::agentsOf(int floor) const {
    std::vector<Agent> agents;
    std::ranges::copy_if(_agency.agents(), std::back_inserter(agents),
                         [&](const Agent &agent) { return agent.floor() == floor; });
    return agents;
}

// By 0444:1086.
void Rooms::showStaff(int who, int bank) {
    const PictureBank portrait = _screen.loadOne(DataFile::kInterface, uint16_t(kStaff + who), bank);
    const Picture &picture = portrait[0];
    _screen.canvas().picture(kStaffMiddle - picture.width / 2, kScreenHeight - picture.height, picture);
}

bool Rooms::desk(int floor, bool isNew) {
    const int which = floor - kFirstDesk;
    showStaff(1 + which, kDeskBank);
    const std::vector<Agent> agents = agentsOf(floor);
    if (agents.empty()) {
        say(text(TextGroup::kNobodyHere, which), kDeskSaysMore);
        return false;
    }
    if (isNew) {
        say(text(Text::kNewAgent), kDeskSaysMore);
    } else {
        say(text(TextGroup::kGreetings, which), kDeskSays);
        say(text(Text::kNotOnRoster), kDeskSays);
        say(text(Text::kApplicants), kDeskSaysMore);
        const std::optional<Agent> agent = choose(floor, agents);
        if (!agent)
            return false;
        _agency.signIn(*agent);
    }
    const Agent &agent = *_agency.current();
    say(_screen.data().writeOut(text(TextGroup::kChronoskimmer, which),
                                {{kAgentName, agent.name}, {kAgentRank, rankName(agent)}}),
        kDeskSaysMore);
    return true;
}

// By 0444:0bb1, for the board.
std::optional<Agent> Rooms::choose(int floor, const std::vector<Agent> &agents) {
    Canvas &canvas = _screen.canvas();
    const Font &font = _screen.font();
    const Canvas under = canvas;
    const PictureBank clips = _screen.load(DataFile::kInterface, kLiftSet);
    const Picture &clip = clips[kClipPicture];
    canvas.fill(kBoard, clips.color(kBoardColor));
    canvas.fill(kSheet, clips.color(kSheetColor));
    canvas.picture(kBoard.left + (kBoard.width() - clip.width) / 2, kClipTop, clip);
    const std::string title = fillIn(text(Text::kDutyRoster), {text(TextGroup::kFloors, floor - kFirstDesk)});
    const Rect inside{kSheet.left, kSheet.top + kBoardMargin, kSheet.right, kSheet.bottom - kBoardMargin};
    write(canvas, font, title, moved(inside, 1, 1), Along::kCenter, Along::kStart, kBlack);
    write(canvas, font, title, inside, Along::kCenter, Along::kStart, kRed);

    const std::vector<Button> names = lines();
    for (size_t i = 0; i < agents.size(); ++i)
        write(canvas, font, agents[i].name, names[i].area, Along::kStart, Along::kCenter, kBlack);
    _windows.bubble(text(_windows.keyboard() ? Text::kCheckInByKeys : Text::kCheckInByMouse), kDeskSays);
    const int chosen = _windows.choose(names, 0, int(agents.size()));
    canvas = under;
    return chosen < 0 ? std::nullopt : std::optional(agents[size_t(chosen)]);
}

bool Rooms::personnel() {
    const Canvas under = _screen.canvas();
    showStaff(0, kDianeBank);
    say(text(Text::kWelcome), kDianeSays);
    if (_agency.full()) {
        say(text(Text::kNoOpenings), kDianeSays);
        _screen.canvas() = under;
        RosterWindow(_screen, _sounds, _windows, _agency).run();
        if (_agency.full())
            return false;
        showStaff(0, kDianeBank);
    } else {
        say(text(Text::kAssignments), kDianeSays);
    }
    const std::optional<Agent> agent = apply();
    if (!agent)
        return false;
    if (const Error err = _agency.hire(*agent))
        _windows.message(err.message);
    _agency.signIn(*agent);
    say(text(Text::kHired), kDianeSays);
    say(_screen.data().writeOut(text(Text::kCheckIn), {{kAgentName, agent->name}}), kDianeSays);
    _screen.reveal({});
    return true;
}

// By 07cf:01a3.
std::optional<Agent> Rooms::apply() {
    Canvas &canvas = _screen.canvas();
    const Font &font = _screen.font();
    std::string name;
    {
        const Canvas under = canvas;
        canvas.fill(moved(kForm, 1, 1), kFormShadow);
        canvas.fill(kForm, kWhite);
        write(canvas, font, text(Text::kFormHeading), kFormText, Along::kCenter, Along::kStart, kBlack);
        canvas.fill(kUnderName, kBlue);
        write(canvas, font, text(Text::kForm), kFormText, Along::kStart, Along::kEnd, kBlack);
        name = askName();
        canvas = under;
    }
    if (name.empty())
        return std::nullopt;
    if (const Agent *known = _agency.find(name)) {
        sayOnFile(*known);
        return std::nullopt;
    }
    Agent agent;
    agent.name = name;
    const Program &program = _screen.data().program();
    promote(agent, program.text(Text::kShortcut), program.promotions());
    return agent;
}

// A name nobody else has, or an agent's; empty if the player gave up (07cf:03d1).
std::string Rooms::askName() {
    const auto among = [&](const std::vector<std::string> &names, const std::string &name) {
        return std::ranges::any_of(names, [&](const std::string &other) { return sameName(name, other); });
    };
    for (Text says = Text::kEnterName;;) {
        const Canvas under = _screen.canvas();
        _windows.bubble(text(says), kDianeSays);
        std::string name = _windows.type(kNameLine, kLongestName);
        _screen.canvas() = under;
        name.erase(0, std::min(name.find_first_not_of(' '), name.size()));
        name.erase(name.find_last_not_of(' ') + 1);
        if (name.empty())
            return name;
        if (name[0] >= 'a' && name[0] <= 'z')
            name[0] = char(name[0] - 'a' + 'A');
        if (_agency.find(name))
            return name;
        if (sameName(name, text(Text::kCrook)) || sameName(name, text(Text::kOtherCrook)) ||
            among(_screen.data().program().texts(TextGroup::kSuspects), name))
            says = Text::kCriminal;
        else if (among(_agency.fame(), name))
            says = Text::kRetired;
        else
            return name;
    }
}

void Rooms::sayOnFile(const Agent &agent) {
    const int desk = agent.floor() - kFirstDesk;
    const std::string where =
        desk ? fillIn(text(Text::kOnFloor), {text(TextGroup::kFloors, desk)}) : text(Text::kDownTheHall);
    say(fillIn(text(Text::kOnFile), {rankName(agent), agent.name, text(TextGroup::kFloorAgents, desk)}) + where,
        kDianeSays);
}

void Rooms::lab() {
    playScene(kLabSet, _screen.data().program().labAnimation(), kLabSayings);
}

void Rooms::lounge() {
    const auto &animations = _screen.data().program().loungeAnimations();
    const int which = _chance.upTo(int(animations.size()) - 1);
    playScene(kLoungeSet, animations[size_t(which)], uint16_t(kLoungeSayings + which));
}

void Rooms::playScene(uint16_t set, const Animation &animation, uint16_t sayings) {
    const PictureBank pictures = _screen.load(DataFile::kInterface, set, kRoomBank);
    animate(_screen, _sounds, animation, pictures);
    TextList texts;
    if (Error err = _screen.data().loadTexts(sayings, texts))
        throw Ending{err};
    if (const int count = std::min(texts.count, int(texts.strings.size())))
        write(_screen.canvas(), _screen.font(), _screen.data().writeOut(texts.strings[size_t(_chance.upTo(count - 1))]),
              kSayingArea, Along::kCenter, Along::kCenter, kWhite);
    _screen.wait(kSayingTicks);
}

// The room, with the names in white, each with a shadow.
void Rooms::fame() {
    Canvas next;
    next.picture(0, 0, _screen.load(DataFile::kInterface, kFameSet, kRoomBank)[0]);
    const auto put = [&](const std::string &words, const Rect &area, Along across) {
        write(next, _screen.font(), words, moved(area, 1, 1), across, Along::kCenter, kBlack);
        write(next, _screen.font(), words, area, across, Along::kCenter, kWhite);
    };
    const std::vector<std::string> &names = _agency.fame();
    for (size_t i = 0; i < names.size(); ++i) {
        Rect area = moved(kFirstName, 0, int(i / 2) * kFirstName.height());
        if (i % 2)
            area.left = kSecondNames;
        put(names[i], area, Along::kStart);
    }
    if (names.empty())
        put(text(Text::kFameEmpty), kWholeScreen, Along::kCenter);
    else
        _sounds.play(kFameTune);
    _screen.reveal(next);
    _windows.pressAnyKey(kFameKeyArea);
    _sounds.stop();
}

} // namespace reluva::carmen
