// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's (0560:0000).

#include "engines/carmen/game/investigation.h"

#include "common/log.h"
#include "engines/carmen/game/animate.h"
#include "engines/carmen/game/capture_robot.h"
#include "engines/carmen/game/career.h"
#include "engines/carmen/game/evidence.h"
#include "engines/carmen/game/search.h"

#include <array>
#include <utility>
#include <vector>

namespace reluva::carmen {

namespace {

// Of the program's colours.
constexpr uint8_t kBlack = 0;
constexpr uint8_t kRed = 12;
constexpr uint8_t kWhite = 15;

constexpr uint16_t kRaySet = 780; // the scanner's

// How long the panel shows something by itself.
constexpr int kReadTicks = 216;
constexpr int kLockedTicks = 72;
constexpr int kWarpTicks = 108;
constexpr int kReturningTicks = 144;

// A place, by its resources.
constexpr int kPlacePicture = 2;
constexpr int kPlaceTexts = 4;
constexpr int kPlaceBanks = 2; // which take turns, so that two places can be seen at once

constexpr uint16_t kHomeSet = 67;
constexpr int kHomeBank = 6;

// The chart, which slides in over the view and has a road to each place that can be reached.
constexpr int kChartPart = 33;
constexpr Rect kChart{0, 23, 152, 115}; // DS:29e6
constexpr uint16_t kChartSound = 10303;
constexpr int kChartSteps = 23;
constexpr int kChartStep = 4;
constexpr int kChartTicks = 4;
constexpr Point kRoadName{16, 41}; // the line that the first one's letters stand on
constexpr int kRoadTop = 44;
constexpr int kRoadHeight = 3;
constexpr int kRoadsApart = 16;
// From where to where each era's road goes (DS:2a24 and DS:2a2c), from the first to today's.
constexpr std::array<std::pair<int, int>, 4> kRoads = {{{11, 83}, {83, 115}, {115, 131}, {131, 144}}};

// The Chief's messages.
constexpr uint16_t kMessage = 10390;
constexpr int kRobotLoads = 108; // at the least, while the original reads its pictures and sounds (0166:11cf)
constexpr int kBeforeMessage = 36;
constexpr int kMessageTicks = 108;
constexpr uint16_t kWonTune = 12060;
constexpr uint16_t kLostTune = 12040;
constexpr int kLeader = 0;
constexpr int kWoman = 2;

constexpr uint16_t kWishes = 9010; // for an agent who's back

} // namespace

Investigation::Investigation(Dashboard &dashboard, Case &theCase, Agency &agency, int year, bool showAnswer)
    : _dashboard(dashboard), _case(theCase), _agency(agency), _year(year), _showAnswer(showAnswer),
      _ray(dashboard.screen().load(DataFile::kInterface, kRaySet)) {
}

Next Investigation::run() {
    start();
    int pressed = kNoButton;
    while (!_next) {
        if (!_case.hours()) {
            end(false);
        } else if (pressed != kNoButton) {
            _current = pressed;
            pressed = use(pressed);
        } else {
            const int chosen = _dashboard.chooseLarge(_current);
            if (chosen >= kLargeButtons)
                _dashboard.pressSmall(chosen - kLargeButtons);
            else if (chosen != kNoButton)
                pressed = _dashboard.pressLarge(chosen);
        }
    }
    return *_next;
}

void Investigation::start() {
    if (_agency.current()->saved && resume())
        return;
    const Agent &agent = *_agency.current();
    if (Error err = _case.begin(agent.rank, agent.cases))
        throw Ending{err};
    nameAll();
    alert();
}

void Investigation::nameAll() {
    const Agent &agent = *_agency.current();
    const GameData &data = _dashboard.screen().data();
    Names &names = _dashboard.names();
    names = _case.names();
    names[kTreasureName] = data.writeOut(names[kTreasureName]);
    names[kAgentName] = agent.name;
    names[kAgentRank] = data.rankName(agent.rank);
}

// By 0560:1272.
bool Investigation::resume() {
    _dashboard.say(_dashboard.text(Text::kCaseKept));
    const bool wanted = _dashboard.ask(Text::kResumeCase, Text::kNewCase);
    bool resumed = false;
    if (wanted) {
        _dashboard.announce(Text::kRetrieving);
        _dashboard.blink();
        _dashboard.blink();
        SavedCase saved;
        Error err = _agency.loadCase(saved);
        if (!err)
            err = _case.resume(_agency.current()->rank, saved);
        resumed = !err;
        if (err) {
            log::warning("%s: %s", kCasesFile, err.message.c_str());
            _dashboard.tell(_dashboard.text(Text::kCaseLost));
        }
    }
    if (Error err = _agency.dropCase())
        _dashboard.warn(err);
    if (resumed) {
        nameAll();
        welcomeBack();
    }
    return resumed;
}

// By 0560:13b7.
void Investigation::welcomeBack() {
    _dashboard.say(_dashboard.text(Text::kWelcomeBack));
    _dashboard.countHours(_case.hours());
    _dashboard.waitToContinue();
    _dashboard.tell(fillIn(_dashboard.text(Text::kTheftBefore), {std::to_string(_case.theftYear())}));
    const Program &program = _dashboard.program();
    if (const std::optional<int> warrant = _case.warrant())
        _dashboard.tell(fillIn(program.text(Text::kHasWarrant), {program.text(TextGroup::kSuspects, *warrant)}));
    else
        _dashboard.tell(program.text(Text::kNeedsWarrant));
    TextList wishes;
    if (Error err = _dashboard.screen().data().loadTexts(kWishes, wishes))
        throw Ending{err};
    const std::string &wish = wishes.strings.at(size_t(_dashboard.chance().upTo(wishes.count - 1)));
    const std::string &country = _case.place(_case.here()).country;
    _dashboard.tell(fillIn(program.text(Text::kGoodWishes), {wish, "", program.withArticle(country)}));
    jump(_case.here(), Trip::kBack);
}

// By 0560:14f8.
void Investigation::alert() {
    Screen &screen = _dashboard.screen();
    const std::string year = std::to_string(_case.theftYear());
    _dashboard.tell(_dashboard.text(Text::kCrimeAlert));
    _dashboard.tell(fillIn(_dashboard.text(Text::kTheft), {year}));
    _dashboard.tell(_dashboard.text(Text::kSomeoneSeen));
    _case.allotHours();
    _dashboard.say(fillIn(_dashboard.text(Text::kHoursGiven), {std::to_string(_case.hours())}));
    _dashboard.countHours(_case.hours());
    _dashboard.waitToContinue();
    for (const std::string &words :
         {_dashboard.text(Text::kCountingOnYou), fillIn(_dashboard.text(Text::kPrepareToJump), {year}),
          _dashboard.text(Text::kActivatingWarp)}) {
        _dashboard.say(words);
        screen.wait(kReadTicks);
    }
    jump(_case.scene(), Trip::kFirst);
}

// By 0560:166a.
void Investigation::jump(int place, Trip trip) {
    const bool first = trip != Trip::kNext; // of those since the agent sat down to the case
    Screen &screen = _dashboard.screen();
    const uint16_t id = placeId(place);
    const std::string &country = _case.place(place).country;
    const int year = first ? _case.year() : _case.yearAt(place);
    _dashboard.turnOff(kTravel);
    _dashboard.rollYear(year);
    if (first)
        _dashboard.say(_dashboard.text(Text::kCoordinatesLocked));
    const uint64_t ready = screen.after(first ? kLockedTicks : 0);
    _dashboard.names()[kPlaceName] = country;
    TextList descriptions;
    if (Error err = readTexts(screen.data().file(DataFile::kPlaces).get(uint16_t(id + kPlaceTexts)), descriptions))
        throw Ending{err};
    _description = descriptions.strings.at(size_t(_dashboard.chance().upTo(descriptions.count - 1)));
    _bank = _bank % kPlaceBanks + 1;
    _dashboard.setView(screen.loadOne(DataFile::kPlaces, uint16_t(id + kPlacePicture), _bank));
    screen.waitTill(ready);

    if (first)
        countDown();
    else
        _dashboard.announce(Text::kWarpSequencing, kWarpTicks);
    _dashboard.write(_dashboard.text(Text::kLaunch), Along::kCenter, Along::kCenter);
    _dashboard.leap(country);
    if (trip != Trip::kBack)
        spend(_dashboard, _case, _case.tripHours());
    _dashboard.say(_description);
    _case.arrive(place);
    if (Error err = _case.findClues())
        throw Ending{err};
    drawChart();
    _current = kSearch;
}

// By 0560:0dd5.
void Investigation::countDown() {
    constexpr int kFrom = 5;
    constexpr Point kMiddle{248, 105}; // of the panel's lower part, DS:29d6
    constexpr Point kPixel{4, 6};      // of the figures
    constexpr int kFigureTicks = 36;
    constexpr uint16_t kFigureSound = 10035;

    Screen &screen = _dashboard.screen();
    for (int i = kFrom; i; --i) {
        const uint64_t end = screen.after(kFigureTicks);
        const Font::Character *figure = screen.font().find(uint8_t('0' + i));
        if (!figure)
            continue;
        const Point at{kMiddle.x - figure->width * kPixel.x / 2, kMiddle.y - figure->height * kPixel.y / 2};
        const auto draw = [&](uint8_t color) {
            for (int y = 0; y < figure->height; ++y)
                for (int x = 0; x < figure->width; ++x)
                    if (figure->pixel(x, y)) {
                        Rect pixel{at.x, at.y, at.x + kPixel.x, at.y + kPixel.y};
                        pixel.translate(x * kPixel.x, y * kPixel.y);
                        screen.canvas().fill(pixel, color);
                    }
        };
        draw(kRed);
        _dashboard.playThrough(kFigureSound);
        screen.waitTill(end);
        draw(kBlack);
    }
}

int Investigation::use(int button) {
    _dashboard.clearPanel();
    closeChart();
    if (button == kTravel)
        openChart();
    if (button == kAbort)
        _dashboard.soundAlarm();
    else
        _dashboard.blink(button);
    switch (button) {
    case kTravel:
        return chooseTrip();
    case kSearch:
        return chooseSource();
    case kData:
        return chooseData();
    default:
        return chooseToStop();
    }
}

int Investigation::goBack(int button) {
    closeChart();
    _dashboard.turnOff(button);
    _dashboard.say(_description);
    return kNoButton;
}

int Investigation::chooseTrip() {
    const std::vector<int> &ways = _case.ways();
    std::vector<std::string> words = {_dashboard.program().menu(Menu::kSearch).front()};
    for (const int way : ways)
        words.push_back(_case.place(way).country);
    _dashboard.showMenu(words);
    Dashboard::Choice choice{1};
    for (;;) {
        choice = _dashboard.pick(choice.small);
        if (choice.large != kNoButton)
            return choice.large;
        if (!choice.small)
            return goBack(kTravel);
        if (choice.small <= int(ways.size())) {
            closeChart();
            jump(ways[size_t(choice.small) - 1], Trip::kNext);
            return kNoButton;
        }
    }
}

int Investigation::chooseSource() {
    _dashboard.showMenu(Menu::kSearch);
    Dashboard::Choice choice{1};
    do {
        choice = _dashboard.pick(choice.small);
        if (choice.large != kNoButton)
            return choice.large;
        if (!choice.small)
            return goBack(kSearch);
    } while (choice.small > kSources);

    const auto source = Source(choice.small - 1);
    _dashboard.clearPanel();
    const bool found = _case.finds(source);
    if (source == kScanner)
        scan(_dashboard, _ray);
    if (found) {
        end(true);
        return kNoButton;
    }
    const int pressed = search(_dashboard, _case, source);
    return pressed == kNoButton ? goBack(kSearch) : pressed;
}

int Investigation::chooseData() {
    enum { kEvidence = 1, kDossiers };
    _dashboard.showMenu(Menu::kData);
    Dashboard::Choice choice{1};
    for (;;) {
        choice = _dashboard.pick(choice.small);
        if (choice.large != kNoButton)
            return choice.large;
        if (!choice.small)
            return goBack(kData);
        if (choice.small > kDossiers)
            continue;
        const int pressed = choice.small == kEvidence ? useEvidence(_dashboard, _case)
                                                      : readDossiers(_dashboard, _agency.current()->rank);
        if (pressed != kNoButton || !_case.hours())
            return pressed;
        _dashboard.showMenu(Menu::kData);
    }
}

// By 0560:04a8.
int Investigation::chooseToStop() {
    enum { kSave = 1, kGiveUp, kQuit };
    _dashboard.showMenu(Menu::kAbort);
    Dashboard::Choice choice{1};
    for (;;) {
        choice = _dashboard.pick(choice.small);
        if (choice.large != kNoButton)
            return choice.large;
        switch (choice.small) {
        case 0:
            return goBack(kAbort);
        case kSave:
            if (save())
                return kNoButton;
            _dashboard.write(_dashboard.text(Text::kCaseNotSaved));
            _dashboard.waitToContinue();
            break;
        case kGiveUp:
            _case.letGo();
            drift();
            return kNoButton;
        case kQuit:
            _dashboard.say(_dashboard.text(Text::kEndProgram));
            if (_dashboard.ask(Text::kEndYes, Text::kEndNo))
                throw Ending{};
            break;
        default:
            continue;
        }
        _dashboard.showMenu(Menu::kAbort);
    }
}

// By 0560:050d.
bool Investigation::save() {
    constexpr int kSavedTicks = 144;
    _dashboard.announce(Text::kSaveCase);
    _dashboard.blink();
    _dashboard.blink();
    if (Error err = _agency.saveCase(_case.save())) {
        log::warning("%s: %s", kCasesFile, err.message.c_str());
        return false;
    }
    _dashboard.write(_dashboard.text(Text::kCaseSaved));
    _dashboard.screen().wait(kSavedTicks);
    goHome();
    return true;
}

// By 0560:0ef7.
void Investigation::drawChart() {
    const Screen &screen = _dashboard.screen();
    _chart.picture(kChart.left, kChart.top, _dashboard.part(kChartPart));
    const std::vector<int> &ways = _case.ways();
    for (size_t i = 0; i < ways.size(); ++i) {
        const Place &place = _case.place(ways[i]);
        const auto [left, right] = kRoads.at(size_t(place.era));
        const int down = int(i) * kRoadsApart;
        Rect road{left, kRoadTop + down, right, kRoadTop + down + kRoadHeight};
        road.translate(-1, 1);
        _chart.fill(road, kBlack);
        road.translate(1, -1);
        _chart.fill(road, kRed);

        Rect name{kRoadName.x, kRoadName.y + down - screen.font().ascent, kChart.right, kChart.bottom};
        name.translate(-1, 1);
        write(_chart, screen.font(), place.country, name, Along::kStart, Along::kStart, kBlack);
        name.translate(1, -1);
        write(_chart, screen.font(), place.country, name, Along::kStart, Along::kStart, kWhite);
    }
}

// By 0560:1046.
void Investigation::openChart() {
    Screen &screen = _dashboard.screen();
    _underChart = screen.canvas();
    slideChart([](int step) { return (step + 1) * kChartStep - kChart.height(); });
}

// By 0560:10eb.
void Investigation::closeChart() {
    if (!_underChart)
        return;
    slideChart([](int step) { return -(step + 1) * kChartStep; });
    _underChart.reset();
}

void Investigation::slideChart(int (*at)(int step)) {
    Screen &screen = _dashboard.screen();
    _dashboard.sounds().play(kChartSound);
    for (int i = 0; i < kChartSteps; ++i) {
        const uint64_t end = screen.after(kChartTicks);
        Canvas next = *_underChart;
        next.setClip(kChart);
        next.copy(_chart, kChart, {0, at(i)});
        screen.canvas().copy(next, kChart);
        screen.waitTill(end);
    }
    _dashboard.sounds().stop();
    _dashboard.click();
}

// By 0560:2169, as goHome() is.
void Investigation::drift() {
    constexpr int kLatestYear = 2500;
    constexpr int kStars = 100;
    constexpr std::array<uint8_t, 5> kStarColors = {8, 7, 15, 15, 7}; // DS:3208

    _dashboard.clearPanel();
    _dashboard.turnOff();
    _dashboard.showHours({});
    Chance &chance = _dashboard.chance();
    _dashboard.rollYear(chance.upTo(kLatestYear));
    Canvas space;
    for (int i = 0; i < kStars; ++i) {
        const int x = kView.left + chance.upTo(kView.width());
        const int y = kView.top + chance.upTo(kView.height());
        const uint8_t color = kStarColors[size_t(chance.upTo(int(kStarColors.size()) - 1))];
        if (kView.contains(x, y))
            space.fill({x, y, x + 1, y + 1}, color);
    }
    _dashboard.setView(space);
    _dashboard.announce(Text::kWarpSequencing, kWarpTicks);
    _dashboard.announce(Text::kLaunch);
    _dashboard.leap(_dashboard.text(Text::kNowhere));
    _dashboard.clearPanel();
    _dashboard.tell(_dashboard.text(Text::kWastingTime));
    _dashboard.clearPanel();
    _next = Next::kCase;
}

void Investigation::goHome() {
    _dashboard.announce(Text::kReturning, kReturningTicks);
    _dashboard.turnOff();
    _dashboard.showHours({});
    _dashboard.rollYear(_year);
    _dashboard.setView(_dashboard.screen().load(DataFile::kInterface, kHomeSet, kHomeBank));
    _dashboard.announce(Text::kWarpSequencing, kWarpTicks);
    _dashboard.announce(Text::kLaunch);
    _dashboard.leap(_dashboard.text(Text::kHome));
    _dashboard.clearPanel();
    _next = Next::kHome;
}

// By 0166:04f7.
void Investigation::end(bool caught) {
    Screen &screen = _dashboard.screen();
    _dashboard.turnOff();
    std::optional<CaptureRobot> robot;
    if (caught) {
        robot.emplace(_dashboard, _case.suspect(_case.thief()).traits[0] == kWoman);
        screen.wait(kRobotLoads);
        _dashboard.clearView();
        robot->capture();
    }
    _dashboard.say(_dashboard.text(Text::kStandBy));
    screen.wait(kBeforeMessage);
    _dashboard.sounds().play(kMessage);
    screen.wait(kMessageTicks);
    _dashboard.sounds().stop();
    const bool won = caught && _case.warrant() == _case.thief();
    if (won) {
        congratulate(*robot);
        if (!reward(_dashboard, _agency, _case.thief() == kLeader, _showAnswer))
            return goHome();
    } else {
        commiserate(robot);
        _case.letGo();
    }
    _dashboard.restoreView();

    _dashboard.say(_dashboard.text(Text::kNextCase));
    if (_dashboard.ask(Text::kNextYes, Text::kNextNo)) {
        _dashboard.clearPanel();
        _dashboard.turnOff();
        _dashboard.showHours({});
        _next = Next::kCase;
        return;
    }
    _dashboard.tell(_dashboard.text(won ? Text::kGoodWork : Text::kStudy));
    _dashboard.tell(_dashboard.text(won ? Text::kRest : Text::kGoodbye));
    goHome();
}

void Investigation::congratulate(CaptureRobot &robot) {
    _dashboard.say(_dashboard.text(Text::kFromTheChief) + _dashboard.text(Text::kCaseSolved));
    _dashboard.playThrough(kWonTune);
    _dashboard.waitToContinue();
    std::string &treasure = _dashboard.names()[kTreasureName]; // begins the next sentence
    if (!treasure.empty() && treasure[0] >= 'a' && treasure[0] <= 'z')
        treasure[0] = char(treasure[0] - 'a' + 'A');
    _dashboard.tell(fillIn(_dashboard.text(Text::kReturned), {std::to_string(_case.theftYear())}));
    if (_case.thief() != kLeader)
        _dashboard.tell(_dashboard.text(Text::kPrison));
    robot.takeAway();
}

void Investigation::commiserate(std::optional<CaptureRobot> &robot) {
    const std::string start = _dashboard.text(Text::kFromTheChief);
    if (!robot) {
        _dashboard.tell(start + _dashboard.text(Text::kOutOfTime));
        _dashboard.tell(_dashboard.text(Text::kUnsolved));
        return;
    }
    const std::optional<int> warrant = _case.warrant();
    _dashboard.tell(start + _dashboard.text(warrant ? Text::kTrailed : Text::kCaptured));
    if (warrant)
        _dashboard.say(
            fillIn(_dashboard.text(Text::kWrongWarrant), {_dashboard.program().text(TextGroup::kSuspects, *warrant)}));
    else
        _dashboard.say(_dashboard.text(Text::kNoWarrant));
    _dashboard.playThrough(kLostTune);
    _dashboard.waitToContinue();
    robot->letGo(warrant.has_value());
}

} // namespace reluva::carmen
