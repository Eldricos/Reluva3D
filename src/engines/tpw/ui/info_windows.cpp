// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The park's windows of information. Visitor Statistics, a visitor's
// window, the Message Center and the game's menu are laid out as the
// recording shows them at 640 × 480; the others in their style, by
// guess: docs/engines/tpw/games/simcoaster/systems/park-windows.md.

#include "engines/tpw/ui/info_windows.h"

#include "engines/tpw/textures.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::tpw {

namespace {

constexpr Color kWhite{255, 255, 255};
constexpr Color kLabelYellow{232, 232, 64};
using Button = WindowKit::Button;

// UITEXT's.
constexpr uint32_t kAllVisitorsText = 40; // then children, adults, senior citizens
constexpr uint32_t kHappyText = 1;        // then undecided, unhappy
constexpr uint32_t kVisitorStatisticsText = 376;
constexpr uint32_t kAverageHappinessText = 377;
constexpr uint32_t kAveragePurchasesText = 378;
constexpr uint32_t kAverageRidesText = 380;
constexpr uint32_t kAverageSideshowsText = 381;
constexpr uint32_t kDominantThoughtsText = 382;
constexpr uint32_t kInParkText = 383;
constexpr uint32_t kToDateText = 384;
constexpr uint32_t kVisitorNumberText = 658;
constexpr uint32_t kRidesRiddenText = 201;
constexpr uint32_t kSideshowsPlayedText = 202;
constexpr uint32_t kSideshowsWonText = 203;
constexpr uint32_t kPurchasesText = 204;
constexpr uint32_t kHappinessText = 205;
constexpr uint32_t kStatusText = 206;
constexpr uint32_t kExcitementText = 207;
constexpr uint32_t kListAllVisitorsText = 838;
constexpr std::array<uint32_t, 6> kVisitorColumns{366, 367, 368, 369, 370, 371};
constexpr uint32_t kListAllAttractionsText = 835;
constexpr uint32_t kParkStatisticsText = 422;
constexpr uint32_t kCurrentlyInParkText = 423; // then the arrival rate and the rating, the graph's choices
constexpr uint32_t kArrivalRateText = 424;
constexpr uint32_t kParkRatingText = 425;
constexpr uint32_t kTotalVisitorsText = 426;
constexpr uint32_t kParkAwardsText = 452;
constexpr uint32_t kFirstAwardText = 453;
constexpr size_t kAwards = Park::kAwardCount;
constexpr uint32_t kMessageCenterText = 861;
constexpr uint32_t kSubjectText = 209;
constexpr uint32_t kReceivedText = 210;
constexpr uint32_t kInboxText = 860;
constexpr uint32_t kDetailsText = 859;
constexpr uint32_t kFromText = 856;
constexpr uint32_t kToText = 855;
constexpr uint32_t kSubjectLabelText = 857;
// TAG_SYSTEM's: the president, who writes the letters.
constexpr uint32_t kPresidentText = 173;

// The visitors' tabs' models.
constexpr std::array<const char *, 4> kVisitorTabs{"tab_vall", "tab_vchild", "tab_vadult", "tab_vsenior"};
constexpr size_t kChosenTab = 5; // a tab's mesh when it's the one shown

// A visitor is happy from this, unhappy below the other (guessed).
constexpr float kHappyFrom = 66;
constexpr float kUnhappyBelow = 33;
constexpr Color kHappyBar{240, 232, 32};
constexpr Color kUndecidedBar{240, 136, 24};
constexpr Color kUnhappyBar{48, 136, 232};
constexpr Color kBarBack{48, 48, 48};

// Visitor Statistics at 7:20.
constexpr ScreenRect kStatsWindow{175, 8, 345, 392};
constexpr ScreenRect kStatsClose{486, 12, 26, 26};
constexpr int kStatsTabX = 228;
constexpr int kStatsTabY = 46;
constexpr int kStatsTabStep = 44;
constexpr ScreenRect kStatsTab{0, 0, 42, 40};
constexpr ScreenRect kStatsPanel{207, 88, 280, 196};
constexpr ScreenRect kStatsUpper{228, 128, 236, 148};
constexpr ScreenRect kStatsThoughts{276, 206, 140, 36};
constexpr ScreenRect kStatsThoughtsLabel{286, 246, 120, 18};
constexpr ScreenRect kStatsLower{228, 302, 236, 84};
constexpr ScreenRect kStatsCancel{480, 362, 28, 28};
constexpr int kStatsValueX = 357;
constexpr int kStatsBarWidth = 100;

// A visitor's window at 9:30.
constexpr ScreenRect kVisitorWindow{145, 95, 405, 232};
constexpr ScreenRect kVisitorClose{512, 99, 26, 26};
constexpr ScreenRect kVisitorPicture{165, 138, 84, 78};
constexpr ScreenRect kVisitorStats{268, 138, 233, 118};
constexpr ScreenRect kVisitorGoTo{158, 281, 28, 28};
constexpr ScreenRect kVisitorPrevious{196, 281, 28, 28};
constexpr ScreenRect kVisitorNext{229, 281, 28, 28};
constexpr ScreenRect kVisitorThought{270, 276, 232, 26};
constexpr ScreenRect kVisitorCancel{508, 281, 28, 28};
constexpr int kVisitorValueX = 395;
constexpr int kVisitorLine = 16;

// The lists, in the staff list's style.
constexpr ScreenRect kListWindow{70, 50, 500, 360};
constexpr ScreenRect kListClose{536, 54, 26, 26};
constexpr int kListTabX = 98;
constexpr int kListTabY = 88;
constexpr ScreenRect kListFrame{88, 172, 464, 196};
constexpr int kListHeaderY = 138;
constexpr ScreenRect kListOk{528, 376, 28, 28};

// Park Statistics and Awards.
// Park Statistics, as the second recording's at ch013 52:46 (and ch007
// 5:50): the counts' frame above a panel with the spans' tabs, the
// graph's choices with their lamps, and the graph.
constexpr ScreenRect kParkStatsWindow{99, 70, 494, 295};
constexpr ScreenRect kParkStatsHelp{520, 72, 26, 26};
constexpr ScreenRect kParkStatsClose{549, 72, 26, 26};
constexpr ScreenRect kParkStatsCounts{253, 110, 188, 45};
constexpr int kParkStatsCountX = 261;
constexpr int kParkStatsValueX = 390;
constexpr int kParkStatsCountY = 118;
constexpr int kParkStatsCountStep = 17;
constexpr ScreenRect kParkStatsPanel{119, 162, 459, 175};
constexpr ScreenRect kParkStatsSpan{313, 172, 77, 21}; // 1 year; 3 and 12 after it
constexpr int kParkStatsSpanStep = 84;
constexpr uint32_t kOneYearText = 872;                  // then 3 years, 12
constexpr ScreenRect kParkStatsShow{125, 229, 136, 22}; // the visitors in; the rest below
constexpr int kParkStatsShowStep = 26;
constexpr ScreenRect kParkStatsLamp{261, 226, 32, 26}; // graphlight's: its lead runs from the button
constexpr size_t kLampOff = 0;
constexpr size_t kLampOn = 1; // yellow
constexpr ScreenRect kParkStatsGraph{303, 200, 265, 128};
// The grid: 12 columns from its left axis, 10 rows up from its bottom.
constexpr int kGridLeft = 313;
constexpr int kGridRight = 548;
constexpr int kGridTop = 213;
constexpr int kGridBottom = 309;
constexpr int kGridColumns = 12;
constexpr int kGridRows = 10;
constexpr Color kGridLine{30, 56, 32};
constexpr Color kGridAxis{40, 110, 45};
constexpr Color kGridNumber{64, 170, 64};
constexpr Color kGraphLine{224, 224, 64};
constexpr std::array<int, 3> kSpanYears{1, 3, 12};

constexpr ScreenRect kSmallWindow{170, 120, 300, 220};
constexpr ScreenRect kSmallFrame{185, 158, 270, 130};
constexpr ScreenRect kSmallOk{432, 300, 28, 28};
// As the second recording's at ch012 14:34: the black within the frame
// from (135, 120) to (562, 328), a column 107 wide, the names' rows 104
// apart, each rosette 14 below its name.
constexpr ScreenRect kAwardsWindow{112, 72, 509, 287};
constexpr ScreenRect kAwardsFrame{129, 114, 440, 221};
constexpr ScreenRect kAwardsHelp{547, 74, 26, 26};
constexpr ScreenRect kAwardsClose{577, 74, 26, 26};
constexpr ScreenRect kAwardsCancel{576, 303, 28, 28};
constexpr int kAwardsColumn = 107;
constexpr int kAwardsFirstMiddle = 188;
constexpr int kAwardsNameY = 132;
constexpr int kAwardsRow = 104;
constexpr int kAwardsRosetteBelow = 14;
constexpr ScreenRect kRosette{0, 0, 48, 72};
constexpr ScreenRect kRosetteGlow{0, 0, 128, 128};
constexpr int kRosetteMedallion = 22; // its middle, below its top
// The glow pulses through its three pictures, about one and a third
// seconds round, for its first four seconds shown (the recording's).
constexpr uint32_t kGlowMillis = 4000;
constexpr uint32_t kGlowFrameMillis = 444;

// The Message Center at 20:10.
constexpr ScreenRect kCenterWindow{65, 12, 560, 388};
constexpr ScreenRect kCenterClose{590, 16, 26, 26};
constexpr ScreenRect kCenterInboxPanel{80, 80, 230, 276};
constexpr ScreenRect kCenterSubject{92, 92, 124, 30};
constexpr ScreenRect kCenterReceived{220, 92, 52, 30};
constexpr ScreenRect kCenterList{88, 128, 188, 220};
constexpr ScreenRect kCenterDetails{325, 82, 286, 270};
constexpr ScreenRect kCenterDelete{76, 366, 28, 28};
constexpr ScreenRect kCenterOk{588, 366, 28, 28};
constexpr ScreenRect kCenterGoTo{332, 315, 31, 31}; // in the details' foot
constexpr int kCenterValueX = 406;

// The game's menu at 4:20: its lines, centred, 46 pixels apart, in
// MENUBIG, cyan, white under the mouse; those that do nothing yet grey.
constexpr std::array<uint32_t, 8> kGameMenuItems{768, 769, 774, 766, 770, 50, 771, 772};
constexpr int kGameMenuTop = 66;
constexpr int kGameMenuStep = 46;
constexpr int kGameMenuHeight = 36;
constexpr size_t kLoadItem = 0;
constexpr size_t kSaveItem = 1;
constexpr size_t kNewPlayerItem = 2;
constexpr size_t kOptionsItem = 4;
constexpr size_t kResumeItem = 6;
constexpr size_t kQuitItem = 7;

bool works(size_t item) {
    return item == kLoadItem || item == kSaveItem || item == kNewPlayerItem || item == kOptionsItem ||
           item == kResumeItem || item == kQuitItem;
}
// "QUIT GAME ... Are you sure ...", "SELECT A NEW PLAYER ... (Your game
// WILL be saved)": in a box over the menu, laid out by guess.
constexpr uint32_t kQuitQuestion = 773;
constexpr uint32_t kNewPlayerQuestion = 775;
constexpr ScreenRect kAskBox{150, 150, 340, 170};
constexpr ScreenRect kAskYes{410, 278, 28, 28};
constexpr ScreenRect kAskNo{444, 280, 26, 26};
constexpr Color kMenuCyan{96, 200, 216};
constexpr Color kMenuGrey{96, 120, 128};

bool inGroup(const Park::Visitor &v, VisitorGroup group) {
    return group == VisitorGroup::kAll || v.generation == int(group) - 1;
}

const Park::Visitor *visitorOf(const Park &park, int id) {
    for (const Park::Visitor &v : park.visitorsAbout())
        if (v.id == id)
            return &v;
    return nullptr;
}

// A bar of a share, 0 to 1, in a colour.
void shareBar(Surface &screen, int x, int y, int width, float share, Color c) {
    WindowKit::fill(screen, {x, y, width, 8}, kBarBack);
    WindowKit::fill(screen, {x, y, int(float(width) * std::clamp(share, 0.0f, 1.0f)), 8}, c);
}

// What a visitor's doing, as KIDSTATES.str says it: 2 "Going to ticket
// booth", 7 "Walking around", 14 "Lining-up", 20 "Using: {0}", 19
// "Exiting attraction", 22 "Leaving the park".
std::string doingOf(const WindowKit &kit, const Park &park, const Park::Visitor &v, const ObjectNames *names) {
    switch (v.doing) {
    case Park::Doing::kComing:
        return kit.kidState(v.paid ? 5 : 2);
    case Park::Doing::kWalking:
        return kit.kidState(v.target >= 0 ? 13 : 7);
    case Park::Doing::kQueueing:
        return kit.kidState(14);
    case Park::Doing::kRiding: {
        std::string name;
        const int object = v.queue >= 0 ? park.queues()[size_t(v.queue)].object : -1;
        if (const Attractions::Attraction *a =
                object >= 0 ? park.attractions().find(park.objects()[size_t(object)].id) : nullptr)
            name = names ? names->shown(*a) : a->name;
        return kit.kidState(20, {{0, name}});
    }
    case Park::Doing::kLeaving:
        return kit.kidState(19);
    case Park::Doing::kGoingHome:
        return kit.kidState(22);
    }
    return {};
}

// Their thought now, or how they are.
uint32_t thoughtOf(const Park &park, const Park::Visitor &v) {
    return uint32_t(v.thought != Park::Thought::kNone && park.millis() < v.thoughtUntil ? v.thought : park.mood(v));
}

// A time in the park as days.
std::string daysOf(uint64_t millis) {
    return std::to_string(millis / Park::kDayMillis);
}

} // namespace

// Visitor Statistics.

ScreenRect VisitorStatsWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kTab:
        return {kStatsTabX + int(index) * kStatsTabStep, kStatsTabY, kStatsTab.w, kStatsTab.h};
    case Control::kClose:
        return kStatsCancel;
    default:
        return {};
    }
}

WindowResult VisitorStatsWindow::handle(const Event &ev) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    size_t tab = 0;
    for (size_t i = 0; i < kVisitorTabs.size(); ++i)
        if (placeOf(Control::kTab, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kTab;
            tab = i;
        }
    if (placeOf(Control::kClose).contains(ev.mouseX, ev.mouseY) || kStatsClose.contains(ev.mouseX, ev.mouseY))
        _over = Control::kClose;
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    if (_over == Control::kTab)
        _group = VisitorGroup(tab);
    if (_over != Control::kClose)
        return WindowResult::kNone;
    _open = false;
    return WindowResult::kClosed;
}

void VisitorStatsWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    kit.window(screen, kStatsWindow, kit.ui(kVisitorStatisticsText));
    kit.button(screen, Button::kClose, kStatsClose, WindowKit::kPlain);
    for (size_t i = 0; i < kVisitorTabs.size(); ++i)
        kit.piece(screen, kVisitorTabs[i], size_t(_group) == i ? kChosenTab : WindowKit::kPlain,
                  placeOf(Control::kTab, i));
    kit.panel(screen, kStatsPanel);
    const std::string heading = kit.ui(kAllVisitorsText + uint32_t(_group));
    kit.text(screen, kStatsPanel.x + (kStatsPanel.w - kit.textWidth(heading)) / 2, kStatsPanel.y + 12, heading);

    // Those in the park of the tab's group, and their averages.
    float happiness = 0;
    int rides = 0;
    int sideshows = 0;
    int purchases = 0;
    int counted = 0;
    std::array<int, 3> moods{};
    std::array<int, 64> thoughts{};
    for (const Park::Visitor &v : park.visitorsAbout()) {
        if (!v.inPark || !inGroup(v, _group))
            continue;
        ++counted;
        happiness += v.happiness;
        rides += v.ridden;
        sideshows += v.sideshowsPlayed;
        purchases += v.purchases;
        ++moods[v.happiness >= kHappyFrom ? 0 : v.happiness >= kUnhappyBelow ? 1 : 2];
        if (const uint32_t t = thoughtOf(park, v); t < thoughts.size())
            ++thoughts[t];
    }
    const auto average = [&](int total) { return counted ? std::to_string(total / counted) : std::string("0"); };
    kit.frame(screen, kStatsUpper);
    const int x = kStatsUpper.x + 8;
    kit.text(screen, x, kStatsUpper.y + 8, kit.ui(kAverageHappinessText));
    kit.bar(screen, kStatsValueX + 3, kStatsUpper.y + 9, kStatsBarWidth,
            counted ? happiness / float(counted) / 100 : 0);
    int y = kStatsUpper.y + 32;
    for (auto [label, total] : {std::pair{kAverageRidesText, rides}, std::pair{kAverageSideshowsText, sideshows},
                                std::pair{kAveragePurchasesText, purchases}}) {
        kit.text(screen, x, y, kit.ui(label));
        kit.text(screen, kStatsValueX + 33, y, average(total));
        y += kVisitorLine;
    }
    // The three thoughts most had, as words: the game shows their bubbles.
    kit.frame(screen, kStatsThoughts);
    std::array<size_t, 3> top{};
    for (size_t &t : top) {
        t = size_t(std::max_element(thoughts.begin() + 1, thoughts.end()) - thoughts.begin());
        if (thoughts[t] == 0)
            t = 0;
        thoughts[t] = 0;
    }
    std::string words;
    for (size_t t : top)
        if (t)
            words += (words.empty() ? "" : ", ") + kit.thought(uint32_t(t));
    kit.paragraph(screen, kStatsThoughts.x + 6, kStatsThoughts.y + 6, kStatsThoughts.w - 12, words);
    kit.header(screen, kStatsThoughtsLabel, kit.ui(kDominantThoughtsText));

    kit.frame(screen, kStatsLower);
    int total = park.totalVisitors();
    if (_group != VisitorGroup::kAll)
        total = park.totalVisitors(int(_group) - 1);
    y = kStatsLower.y + 8;
    kit.text(screen, x, y, kit.ui(kInParkText));
    kit.text(screen, kStatsValueX, y, std::to_string(counted));
    y += 14;
    kit.text(screen, x, y, kit.ui(kToDateText));
    kit.text(screen, kStatsValueX, y, std::to_string(total));
    y += 16;
    constexpr std::array<Color, 3> kMoodBars{kHappyBar, kUndecidedBar, kUnhappyBar};
    for (size_t m = 0; m < moods.size(); ++m) {
        kit.text(screen, x, y, kit.ui(kHappyText + uint32_t(m)));
        shareBar(screen, kStatsValueX, y + 1, kStatsBarWidth, counted ? float(moods[m]) / float(counted) : 0,
                 kMoodBars[m]);
        y += 16;
    }
    kit.button(screen, Button::kCancel, kStatsCancel, _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
}

// A visitor's window.

ScreenRect VisitorWindow::placeOf(Control control) {
    switch (control) {
    case Control::kGoTo:
        return kVisitorGoTo;
    case Control::kPrevious:
        return kVisitorPrevious;
    case Control::kNext:
        return kVisitorNext;
    case Control::kClose:
        return kVisitorCancel;
    default:
        return {};
    }
}

WindowResult VisitorWindow::handle(const Event &ev, const Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    for (Control c : {Control::kGoTo, Control::kPrevious, Control::kNext, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (kVisitorClose.contains(ev.mouseX, ev.mouseY))
        _over = Control::kClose;
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    // The arrows go through those in the park, round.
    std::vector<int> in;
    for (const Park::Visitor &v : park.visitorsAbout())
        if (v.inPark)
            in.push_back(v.id);
    const auto at = std::find(in.begin(), in.end(), _visitor);
    switch (_over) {
    case Control::kGoTo:
        return WindowResult::kChose;
    case Control::kPrevious:
    case Control::kNext:
        if (!in.empty()) {
            const size_t i = at == in.end() ? 0 : size_t(at - in.begin());
            _visitor = in[(i + (_over == Control::kNext ? 1 : in.size() - 1)) % in.size()];
        }
        return WindowResult::kNone;
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void VisitorWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    const Park::Visitor *v = visitorOf(park, _visitor);
    if (!_open || !v)
        return;
    kit.window(screen, kVisitorWindow, kit.ui(kVisitorNumberText, {{28, std::to_string(v->id)}}));
    kit.button(screen, Button::kClose, kVisitorClose, WindowKit::kPlain);
    kit.frame(screen, kVisitorPicture);
    kit.frame(screen, kVisitorStats);
    const int x = kVisitorStats.x + 6;
    int y = kVisitorStats.y + 6;
    const Park::VisitorType *type =
        v->type >= 0 && size_t(v->type) < park.visitorTypes().size() ? &park.visitorTypes()[size_t(v->type)] : nullptr;
    kit.text(screen, x, y, kit.ui(kExcitementText));
    kit.bar(screen, kVisitorValueX, y + 1, kVisitorStats.x + kVisitorStats.w - 6 - kVisitorValueX,
            type ? float(type->excitement) / 100 : 0);
    y += kVisitorLine;
    kit.text(screen, x, y, kit.ui(kHappinessText));
    kit.bar(screen, kVisitorValueX, y + 1, kVisitorStats.x + kVisitorStats.w - 6 - kVisitorValueX, v->happiness / 100);
    y += kVisitorLine;
    for (auto [label, value] :
         {std::pair{kRidesRiddenText, v->ridden}, std::pair{kPurchasesText, v->purchases},
          std::pair{kSideshowsPlayedText, v->sideshowsPlayed}, std::pair{kSideshowsWonText, v->sideshowsWon}}) {
        kit.text(screen, x, y, kit.ui(label));
        kit.text(screen, kVisitorValueX, y, std::to_string(value));
        y += kVisitorLine;
    }
    kit.text(screen, x, y, kit.ui(kStatusText));
    kit.text(screen, kVisitorValueX, y, doingOf(kit, park, *v, nullptr));
    kit.piece(screen, "b_goto", _over == Control::kGoTo ? WindowKit::kLit : WindowKit::kPlain, kVisitorGoTo);
    kit.button(screen, Button::kLeft, kVisitorPrevious,
               _over == Control::kPrevious ? WindowKit::kLit : WindowKit::kPlain);
    kit.button(screen, Button::kRight, kVisitorNext, _over == Control::kNext ? WindowKit::kLit : WindowKit::kPlain);
    kit.frame(screen, kVisitorThought);
    const std::string thought = kit.thought(thoughtOf(park, *v));
    kit.text(screen, kVisitorThought.x + 40 + (kVisitorThought.w - 40 - kit.textWidth(thought)) / 2,
             kVisitorThought.y + 9, thought);
    kit.button(screen, Button::kCancel, kVisitorCancel, _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
}

// The visitors' list.

ScreenRect VisitorListWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kTab:
        return {kListTabX + int(index) * kStatsTabStep, kListTabY, kStatsTab.w, kStatsTab.h};
    case Control::kRow:
        return {kListFrame.x + 2, kListFrame.y + 3 + int(index) * WindowKit::kRowHeight, kListFrame.w - 4,
                WindowKit::kRowHeight};
    case Control::kOk:
        return kListOk;
    case Control::kClose:
        return kListClose;
    default:
        return {};
    }
}

std::vector<int> VisitorListWindow::listed(const Park &park) const {
    std::vector<int> ids;
    for (const Park::Visitor &v : park.visitorsAbout())
        if (v.inPark && inGroup(v, _group))
            ids.push_back(v.id);
    return ids;
}

WindowResult VisitorListWindow::handle(const Event &ev, const Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    const std::vector<int> ids = listed(park);
    _over = Control::kNone;
    size_t index = 0;
    for (size_t i = 0; i < kVisitorTabs.size(); ++i)
        if (placeOf(Control::kTab, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kTab;
            index = i;
        }
    for (size_t i = 0; i < ids.size() && placeOf(Control::kRow, i).y < kListFrame.y + kListFrame.h; ++i)
        if (placeOf(Control::kRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kRow;
            index = i;
        }
    for (Control c : {Control::kOk, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kTab:
        _group = VisitorGroup(index);
        _chosen = 0;
        return WindowResult::kNone;
    case Control::kRow:
        _chosen = ids[index];
        return WindowResult::kNone;
    case Control::kOk:
        _open = false;
        return _chosen ? WindowResult::kChose : WindowResult::kClosed;
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    default:
        return WindowResult::kNone;
    }
}

void VisitorListWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    kit.window(screen, kListWindow, kit.ui(kListAllVisitorsText));
    kit.button(screen, Button::kClose, kListClose, _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    for (size_t i = 0; i < kVisitorTabs.size(); ++i)
        kit.piece(screen, kVisitorTabs[i], size_t(_group) == i ? kChosenTab : WindowKit::kPlain,
                  placeOf(Control::kTab, i));
    // Six columns across the list.
    const int width = kListFrame.w / int(kVisitorColumns.size());
    for (size_t c = 0; c < kVisitorColumns.size(); ++c)
        kit.header(screen, {kListFrame.x + int(c) * width, kListHeaderY, width - 2, 30}, kit.ui(kVisitorColumns[c]));
    kit.frame(screen, kListFrame);
    size_t row = 0;
    for (int id : listed(park)) {
        const ScreenRect r = placeOf(Control::kRow, row++);
        if (r.y + r.h > kListFrame.y + kListFrame.h)
            break;
        const Park::Visitor *v = visitorOf(park, id);
        if (id == _chosen)
            WindowKit::fill(screen, r, WindowKit::kChosenRow);
        const std::array<std::string, 5> cells{std::to_string(v->id), WindowKit::money(v->cash),
                                               daysOf(park.millis() - std::min(park.millis(), v->arrived)),
                                               std::to_string(v->ridden), kit.thought(thoughtOf(park, *v))};
        for (size_t c = 0; c < cells.size(); ++c)
            kit.text(screen, kListFrame.x + int(c) * width + 6, r.y + 1, cells[c]);
        kit.bar(screen, kListFrame.x + 5 * width + 6, r.y + 3, width - 14, v->happiness / 100);
    }
    kit.button(screen, Button::kOk, kListOk, _over == Control::kOk ? WindowKit::kLit : WindowKit::kPlain);
}

// The attractions' list.

namespace {

// As the second recording's at ch013 0:15 (and ch011 19:10).
constexpr ScreenRect kAttractionsWindow{61, 2, 573, 430};
constexpr ScreenRect kAttractionsHelp{561, 4, 26, 26};
constexpr ScreenRect kAttractionsClose{590, 4, 26, 26};
constexpr ScreenRect kAttractionsTab{106, 42, 42, 40}; // the rides'; the rest after it
constexpr int kAttractionsTabStep = 42;
constexpr ScreenRect kAttractionsPanel{81, 87, 532, 203};
constexpr ScreenRect kAttractionsNameHeader{102, 102, 88, 33};
constexpr ScreenRect kAttractionsHeader{193, 102, 72, 33}; // the second column's; the rest after it
constexpr int kAttractionsColumnStep = 75;
constexpr ScreenRect kAttractionsList{98, 142, 471, 140};
constexpr int kAttractionsRowY = 143;
constexpr int kAttractionsRow = 10;
constexpr int kAttractionsRows = 13;
constexpr int kAddOnIndent = 6;
constexpr ScreenRect kAttractionsUp{575, 103, 21, 21};
constexpr ScreenRect kAttractionsDown{575, 260, 21, 21};
constexpr ScreenRect kAttractionsTrack{585, 125, 2, 134};
constexpr ScreenRect kAttractionsThumb{574, 128, 22, 24};
constexpr ScreenRect kAttractionsInfo{228, 306, 240, 98};
constexpr int kInfoLabelX = 235;
constexpr int kInfoValueRight = 461;
constexpr std::array<int, 3> kInfoLineY{316, 333, 349};
constexpr ScreenRect kInfoWeather{281, 370, 25, 25};
constexpr int kInfoWeatherStep = 35;
constexpr ScreenRect kAttractionsOk{549, 374, 30, 30};
constexpr ScreenRect kAttractionsCancel{584, 374, 30, 30};
constexpr Color kChosenBand{36, 107, 155};
constexpr Color kChosenName{56, 92, 210};
constexpr Color kLossText{220, 40, 40};
constexpr int kBarHeight = 4;
constexpr int kFigureEnd = 9; // past the column's middle
constexpr uint32_t kRunningCostLabel = 123;
constexpr uint32_t kProfitToDateLabel = 178;
constexpr uint32_t kNotUpgradedLabel = 37;
constexpr uint32_t kUpgradedLabel = 38;

// What a column shows.
enum class Figure : uint8_t {
    kNone,
    kUsers,
    kExcitement,
    kSatisfaction,
    kRepair,
    kProfit,
    kProfitToDate,
    kOwned,
    kHealth
};

// A tab: its model, its kind, its title (All Rides and so on, 342 to 346)
// and its columns after the name, by their headers' strings. The rides'
// as the recording's; the others' from their strings, in their order
// (guessed), the facilities' as the shops'.
struct AttractionTab {
    const char *model;
    Attractions::Kind kind;
    uint32_t title;
    uint32_t name;
    std::array<std::pair<uint32_t, Figure>, 5> columns;
};
constexpr std::array<AttractionTab, 5> kAttractionTabs{{
    {"tab_arides",
     Attractions::Kind::kRide,
     342,
     347,
     {{{348, Figure::kUsers},
       {349, Figure::kExcitement},
       {355, Figure::kSatisfaction},
       {350, Figure::kRepair},
       {177, Figure::kProfit}}}},
    {"tab_asshows",
     Attractions::Kind::kSideshow,
     344,
     356,
     {{{357, Figure::kUsers},
       {358, Figure::kExcitement},
       {359, Figure::kProfit},
       {360, Figure::kProfitToDate},
       {361, Figure::kSatisfaction}}}},
    {"tab_ashops",
     Attractions::Kind::kShop,
     343,
     351,
     {{{352, Figure::kUsers},
       {353, Figure::kProfit},
       {354, Figure::kProfitToDate},
       {355, Figure::kSatisfaction},
       {0, Figure::kNone}}}},
    {"tab_afacility",
     Attractions::Kind::kFacility,
     346,
     351,
     {{{352, Figure::kUsers},
       {353, Figure::kProfit},
       {354, Figure::kProfitToDate},
       {355, Figure::kSatisfaction},
       {0, Figure::kNone}}}},
    {"tab_afeatures",
     Attractions::Kind::kFeature,
     345,
     362,
     {{{363, Figure::kOwned}, {364, Figure::kHealth}, {0, Figure::kNone}, {0, Figure::kNone}, {0, Figure::kNone}}}},
}};

ScreenRect columnRect(size_t column) {
    return {kAttractionsHeader.x + int(column) * kAttractionsColumnStep, kAttractionsHeader.y, kAttractionsHeader.w,
            kAttractionsHeader.h};
}

int profitLastMonth(const Park::PlacedObject &o) {
    return o.lastTakings - o.lastCosts - o.lastGoods;
}

} // namespace

ScreenRect AttractionListWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kTab:
        return {kAttractionsTab.x + int(index) * kAttractionsTabStep, kAttractionsTab.y, kAttractionsTab.w,
                kAttractionsTab.h};
    case Control::kRow:
        return {kAttractionsList.x + 1, kAttractionsRowY + int(index) * kAttractionsRow, kAttractionsList.w - 2,
                kAttractionsRow};
    case Control::kUp:
        return kAttractionsUp;
    case Control::kDown:
        return kAttractionsDown;
    case Control::kOk:
        return kAttractionsOk;
    case Control::kCancel:
        return kAttractionsCancel;
    case Control::kClose:
        return kAttractionsClose;
    case Control::kNone:
        break;
    }
    return {};
}

// A feature's kind once, its number owned the count of it; obstacles not
// listed; a ride's add-ons under it, as the recording's Watt-er Wheel
// Rapids with its three Wheel Deal Drops.
std::vector<AttractionListWindow::Row> AttractionListWindow::rows(const Park &park) const {
    std::vector<Row> out;
    std::vector<int> seen;
    for (size_t i = 0; i < park.objects().size(); ++i) {
        const Attractions::Attraction *a = park.attractions().find(park.objects()[i].id);
        if (!a || a->obstacle || a->kind != kAttractionTabs[_tab].kind)
            continue;
        if (a->kind == Attractions::Kind::kFeature) {
            if (std::find(seen.begin(), seen.end(), a->id) != seen.end())
                continue;
            seen.push_back(a->id);
        }
        out.push_back({i, -1});
        for (size_t n = 0; n < park.objects()[i].addOns.size(); ++n)
            out.push_back({i, int(n)});
    }
    return out;
}

WindowResult AttractionListWindow::handle(const Event &ev, const Park &park) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    const std::vector<Row> listed = rows(park);
    _over = Control::kNone;
    size_t index = 0;
    for (size_t i = 0; i < kAttractionTabs.size(); ++i)
        if (placeOf(Control::kTab, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kTab;
            index = i;
        }
    for (size_t i = 0; i < size_t(kAttractionsRows) && _first + i < listed.size(); ++i)
        if (placeOf(Control::kRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kRow;
            index = i;
        }
    for (Control c : {Control::kUp, Control::kDown, Control::kOk, Control::kCancel, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kTab:
        _tab = index;
        _chosen = -1;
        _first = 0;
        return WindowResult::kNone;
    case Control::kRow:
        _chosen = int(listed[_first + index].object);
        return WindowResult::kNone;
    case Control::kUp:
        _first -= _first > 0 ? 1 : 0;
        return WindowResult::kNone;
    case Control::kDown:
        _first += _first + size_t(kAttractionsRows) < listed.size() ? 1 : 0;
        return WindowResult::kNone;
    case Control::kOk:
        _open = false;
        return _chosen >= 0 ? WindowResult::kChose : WindowResult::kClosed;
    case Control::kCancel:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    case Control::kNone:
        break;
    }
    return WindowResult::kNone;
}

void AttractionListWindow::draw(Surface &screen, const WindowKit &kit, const Park &park,
                                const ObjectNames &names) const {
    if (!_open)
        return;
    const AttractionTab &tab = kAttractionTabs[_tab];
    const auto lit = [&](Control c) { return _over == c ? WindowKit::kLit : WindowKit::kPlain; };
    kit.window(screen, kAttractionsWindow, kit.ui(tab.title));
    kit.piece(screen, "b_help", 0, kAttractionsHelp);
    kit.button(screen, Button::kClose, kAttractionsClose, lit(Control::kClose));
    for (size_t i = 0; i < kAttractionTabs.size(); ++i)
        kit.piece(screen, kAttractionTabs[i].model, _tab == i ? kChosenTab : WindowKit::kPlain,
                  placeOf(Control::kTab, i));
    kit.panel(screen, kAttractionsPanel);
    kit.header(screen, kAttractionsNameHeader, kit.ui(tab.name));
    for (size_t c = 0; c < tab.columns.size(); ++c)
        if (tab.columns[c].first)
            kit.header(screen, columnRect(c), kit.ui(tab.columns[c].first));
    kit.frame(screen, kAttractionsList);

    const std::vector<Row> listed = rows(park);
    for (size_t i = 0; i < size_t(kAttractionsRows) && _first + i < listed.size(); ++i) {
        const Row &row = listed[_first + i];
        const ScreenRect r = placeOf(Control::kRow, i);
        const Park::PlacedObject &o = park.objects()[row.object];
        const Attractions::Attraction *a = park.attractions().find(o.id);
        const bool chosen = row.addOn < 0 && int(row.object) == _chosen;
        if (chosen)
            WindowKit::fill(screen, r, kChosenBand);
        std::string name = o.name.empty() ? names.shown(*a) : o.name;
        if (row.addOn >= 0) {
            const Attractions::Attraction *addOn = park.attractions().find(o.addOns[size_t(row.addOn)].first);
            name = addOn ? names.shown(*addOn) : "";
        }
        kit.text(screen, kAttractionsNameHeader.x + (row.addOn >= 0 ? kAddOnIndent : 0), r.y, name,
                 chosen ? kChosenName : Color{255, 255, 255});
        // An add-on's row has its ride's figures but its profits, which
        // Reluva doesn't keep apart (guessed).
        for (size_t c = 0; c < tab.columns.size(); ++c) {
            const ScreenRect h = columnRect(c);
            // Figures end a little right of the column's middle.
            const auto value = [&](const std::string &s, Color colour = Color{255, 255, 255}) {
                kit.text(screen, h.x + h.w / 2 + kFigureEnd - kit.textWidth(s), r.y, s, colour);
            };
            const auto bar = [&](float level) { kit.bar(screen, h.x, r.y + 3, h.w, level, kBarHeight); };
            const auto money = [&](int amount) {
                value(WindowKit::money(amount), amount < 0 ? kLossText : Color{255, 255, 255});
            };
            switch (tab.columns[c].second) {
            case Figure::kUsers:
                value(std::to_string(o.lastUsers));
                break;
            case Figure::kExcitement:
                bar(float(std::max(0, park.excitementOf(row.object))) / 100);
                break;
            case Figure::kSatisfaction:
                bar(std::max(0.0f, park.satisfaction(row.object)));
                break;
            case Figure::kRepair:
                bar(o.repair / 100);
                break;
            case Figure::kProfit:
                if (row.addOn < 0)
                    money(profitLastMonth(o));
                break;
            case Figure::kProfitToDate:
                if (row.addOn < 0)
                    money(o.profit);
                break;
            case Figure::kOwned:
                value(std::to_string(std::count_if(park.objects().begin(), park.objects().end(),
                                                   [&](const Park::PlacedObject &p) { return p.id == o.id; })));
                break;
            case Figure::kHealth:
                bar(a->requiresWatering ? o.water / 100 : 1);
                break;
            case Figure::kNone:
                break;
            }
        }
    }
    kit.piece(screen, "b_arup", lit(Control::kUp), kAttractionsUp);
    WindowKit::fill(screen, kAttractionsTrack, Color{0, 0, 0});
    const size_t hidden = listed.size() > size_t(kAttractionsRows) ? listed.size() - size_t(kAttractionsRows) : 0;
    const int travel = kAttractionsDown.y - kAttractionsUp.y - kAttractionsUp.h - kAttractionsThumb.h -
                       2 * (kAttractionsThumb.y - kAttractionsUp.y - kAttractionsUp.h);
    kit.piece(screen, "b_vscroller", 0,
              {kAttractionsThumb.x, kAttractionsThumb.y + (hidden ? travel * int(_first) / int(hidden) : 0),
               kAttractionsThumb.w, kAttractionsThumb.h});
    kit.piece(screen, "b_ardown", lit(Control::kDown), kAttractionsDown);

    // The one chosen: what it costs to run a month and has made, its
    // level if a ride, and the weather it's wanted more or less in.
    kit.frame(screen, kAttractionsInfo);
    if (_chosen >= 0 && size_t(_chosen) < park.objects().size()) {
        const Park::PlacedObject &o = park.objects()[size_t(_chosen)];
        const Attractions::Attraction *a = park.attractions().find(o.id);
        const Attractions::Attraction::Level *level = park.levelOf(size_t(_chosen));
        const auto right = [&](int y, const std::string &s, Color colour) {
            kit.text(screen, kInfoValueRight - kit.textWidth(s), y, s, colour);
        };
        kit.text(screen, kInfoLabelX, kInfoLineY[0], kit.ui(kRunningCostLabel));
        right(kInfoLineY[0], WindowKit::money(level ? level->runningCost : 0), kLossText);
        kit.text(screen, kInfoLabelX, kInfoLineY[1], kit.ui(kProfitToDateLabel));
        right(kInfoLineY[1], WindowKit::money(o.profit), o.profit < 0 ? kLossText : Color{255, 255, 255});
        if (a && a->kind == Attractions::Kind::kRide)
            right(kInfoLineY[2],
                  o.level > 0 ? kit.ui(kUpgradedLabel, {{3, std::to_string(o.level + 1)}}) : kit.ui(kNotUpgradedLabel),
                  Color{255, 255, 255});
        if (a) {
            static constexpr std::array<const char *, 4> kIcons{"clim_sun", "clim_rain", "clim_storm", "clim_snow"};
            int x = kInfoWeather.x;
            for (size_t w = 1; w < a->weatherPercent.size(); ++w)
                if (a->weatherPercent[w] != 100) {
                    kit.piece(screen, kIcons[w - 1], a->weatherPercent[w] > 100 ? 0 : 1,
                              {x, kInfoWeather.y, kInfoWeather.w, kInfoWeather.h});
                    x += kInfoWeatherStep;
                }
        }
    }
    kit.button(screen, Button::kOk, kAttractionsOk, lit(Control::kOk));
    kit.button(screen, Button::kCancel, kAttractionsCancel, lit(Control::kCancel));
}

// Park Statistics.

ScreenRect ParkStatsWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kSpan:
        return {kParkStatsSpan.x + int(index) * kParkStatsSpanStep, kParkStatsSpan.y, kParkStatsSpan.w,
                kParkStatsSpan.h};
    case Control::kShow:
        return {kParkStatsShow.x, kParkStatsShow.y + int(index) * kParkStatsShowStep, kParkStatsShow.w,
                kParkStatsShow.h};
    case Control::kClose:
        return kParkStatsClose;
    case Control::kNone:
        break;
    }
    return {};
}

// The span runs from the start of its block of years since the park opened
// (guessed), the arrivals a month's newcomers, and the rating its points
// (both guessed).
std::vector<int> ParkStatsWindow::points(const Park &park, size_t span, size_t shown, int &months) {
    months = kSpanYears[std::min(span, kSpanYears.size() - 1)] * 12;
    const std::vector<Park::MonthEnd> &history = park.history();
    const size_t first = history.size() / size_t(months) * size_t(months);
    const auto value = [&](size_t end) {
        // A month's end by its place, 0 the park's opening.
        const Park::MonthEnd m = end == 0 ? Park::MonthEnd{} : history[end - 1];
        switch (shown) {
        case 0:
            return m.visitors;
        case 1:
            return end == 0 ? 0 : m.totalVisitors - (end == 1 ? 0 : history[end - 2].totalVisitors);
        default:
            return m.points;
        }
    };
    std::vector<int> out;
    for (size_t end = first; end <= history.size(); ++end)
        out.push_back(value(end));
    return out;
}

WindowResult ParkStatsWindow::handle(const Event &ev) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    for (Control c : {Control::kSpan, Control::kShow})
        for (size_t i = 0; i < 3; ++i)
            if (placeOf(c, i).contains(ev.mouseX, ev.mouseY)) {
                _over = c;
                _overIndex = i;
            }
    if (placeOf(Control::kClose).contains(ev.mouseX, ev.mouseY))
        _over = Control::kClose;
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    switch (_over) {
    case Control::kSpan:
        _span = _overIndex;
        break;
    case Control::kShow:
        _shown = _overIndex;
        break;
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    case Control::kNone:
        break;
    }
    return WindowResult::kNone;
}

namespace {

// A line a pixel wide, from one point to the other.
void plot(Surface &screen, int x0, int y0, int x1, int y1, Color c) {
    const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
    for (int i = 0; i <= steps; ++i) {
        const int x = steps ? x0 + (x1 - x0) * i / steps : x0;
        const int y = steps ? y0 + (y1 - y0) * i / steps : y0;
        WindowKit::fill(screen, {x, y, 1, 1}, c);
    }
}

} // namespace

void ParkStatsWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    kit.window(screen, kParkStatsWindow, kit.ui(kParkStatisticsText));
    kit.piece(screen, "b_help", 0, kParkStatsHelp);
    kit.button(screen, Button::kClose, kParkStatsClose, _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    kit.frame(screen, kParkStatsCounts);
    int y = kParkStatsCountY;
    for (auto [label, value] :
         {std::pair{kCurrentlyInParkText, park.visitors()}, std::pair{kTotalVisitorsText, park.totalVisitors()}}) {
        kit.text(screen, kParkStatsCountX, y, kit.ui(label));
        kit.text(screen, kParkStatsValueX, y, std::to_string(value));
        y += kParkStatsCountStep;
    }
    kit.panel(screen, kParkStatsPanel);
    for (size_t i = 0; i < 3; ++i) {
        const ScreenRect span = placeOf(Control::kSpan, i);
        kit.header(screen, span, kit.ui(kOneYearText + uint32_t(i)), false, i == _span);
        const ScreenRect show = placeOf(Control::kShow, i);
        kit.header(screen, show, kit.ui(kCurrentlyInParkText + uint32_t(i)), false, i == _shown);
        kit.piece(
            screen, "graphlight", i == _shown ? kLampOn : kLampOff,
            {kParkStatsLamp.x, kParkStatsLamp.y + int(i) * kParkStatsShowStep, kParkStatsLamp.w, kParkStatsLamp.h});
    }
    kit.frame(screen, kParkStatsGraph);
    const auto columnX = [](int column) { return kGridLeft + (kGridRight - kGridLeft) * column / kGridColumns; };
    for (int r = 0; r < kGridRows; ++r)
        WindowKit::fill(screen,
                        {kGridLeft, kGridTop + (kGridBottom - kGridTop) * r / kGridRows, kGridRight - kGridLeft + 1, 1},
                        kGridLine);
    for (int c = 1; c <= kGridColumns; ++c) {
        WindowKit::fill(screen, {columnX(c), kGridTop, 1, kGridBottom - kGridTop}, kGridLine);
        const std::string number = std::to_string(c);
        kit.text(screen, columnX(c) - kit.textWidth(number) / 2, kGridBottom + 2, number, kGridNumber);
    }
    WindowKit::fill(screen, {kGridLeft, kGridTop, 1, kGridBottom - kGridTop + 1}, kGridAxis);
    WindowKit::fill(screen, {kGridLeft, kGridBottom, kGridRight - kGridLeft + 1, 1}, kGridAxis);

    // The highest point at the top, the line through a point a month, each
    // marked but the first, and the last's value by it.
    int months = 0;
    const std::vector<int> values = points(park, _span, _shown, months);
    const int top = std::max(1, *std::max_element(values.begin(), values.end()));
    const auto at = [&](size_t i) {
        return std::pair{kGridLeft + (kGridRight - kGridLeft) * int(i) / months,
                         kGridBottom - (kGridBottom - kGridTop) * std::max(0, values[i]) / top};
    };
    for (size_t i = 1; i < values.size(); ++i) {
        const auto [x0, y0] = at(i - 1);
        const auto [x1, y1] = at(i);
        plot(screen, x0, y0, x1, y1, kGraphLine);
        WindowKit::fill(screen, {x1 - 1, y1 - 1, 3, 3}, kGraphLine);
    }
    if (values.size() > 1) {
        const auto [x, y] = at(values.size() - 1);
        const std::string last = std::to_string(values.back());
        kit.text(screen, x - kit.textWidth(last) - 2, y - 9, last, kGraphLine);
    }
}

// Park Awards.

ScreenRect AwardsWindow::placeOf(Control control) {
    switch (control) {
    case Control::kClose:
        return kAwardsClose;
    case Control::kCancel:
        return kAwardsCancel;
    default:
        return {};
    }
}

WindowResult AwardsWindow::handle(const Event &ev) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    for (Control c : {Control::kClose, Control::kCancel})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (!WindowKit::isClick(ev) || _over == Control::kNone)
        return WindowResult::kNone;
    _open = false;
    return WindowResult::kClosed;
}

void AwardsWindow::draw(Surface &screen, const WindowKit &kit, const std::array<bool, Park::kAwardCount> &held) const {
    if (!_open)
        return;
    kit.window(screen, kAwardsWindow, kit.ui(kParkAwardsText, {{20, _park}}));
    kit.piece(screen, "b_help", 0, kAwardsHelp);
    kit.button(screen, Button::kClose, kAwardsClose, _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    kit.frame(screen, kAwardsFrame);
    for (size_t i = 0; i < kAwards; ++i) {
        const int middle = kAwardsFirstMiddle + int(i % 4) * kAwardsColumn;
        const int nameY = kAwardsNameY + int(i / 4) * kAwardsRow;
        const std::string name = kit.ui(kFirstAwardText + uint32_t(i));
        kit.text(screen, middle - kit.textWidth(name) / 2, nameY, name);
        if (!held[i])
            continue;
        const int top = nameY + kAwardsRosetteBelow;
        kit.piece(screen, "award", i, {middle - kRosette.w / 2, top, kRosette.w, kRosette.h});
        if (int(i) == _newest && _shownFor < kGlowMillis)
            kit.piece(screen, "awardglow", (_shownFor / kGlowFrameMillis) % 3,
                      {middle - kRosetteGlow.w / 2, top + kRosetteMedallion - kRosetteGlow.h / 2, kRosetteGlow.w,
                       kRosetteGlow.h});
    }
    kit.button(screen, Button::kCancel, kAwardsCancel, _over == Control::kCancel ? WindowKit::kLit : WindowKit::kPlain);
}

// The Message Center.

ScreenRect MessageCenterWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kRow:
        return {kCenterList.x + 2, kCenterList.y + 3 + int(index) * WindowKit::kRowHeight, kCenterList.w - 4,
                WindowKit::kRowHeight};
    case Control::kDelete:
        return kCenterDelete;
    case Control::kOk:
        return kCenterOk;
    case Control::kClose:
        return kCenterClose;
    case Control::kGoTo:
        return kCenterGoTo;
    default:
        return {};
    }
}

WindowResult MessageCenterWindow::handle(const Event &ev, std::vector<Received> &inbox) {
    if (!_open || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
        return WindowResult::kNone;
    _over = Control::kNone;
    size_t row = 0;
    for (size_t i = 0; i < inbox.size(); ++i)
        if (placeOf(Control::kRow, i).contains(ev.mouseX, ev.mouseY)) {
            _over = Control::kRow;
            row = i;
        }
    for (Control c : {Control::kDelete, Control::kOk, Control::kClose})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    if (const Received *m = chosen(inbox); m && m->message.staff && kCenterGoTo.contains(ev.mouseX, ev.mouseY))
        _over = Control::kGoTo;
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    // Listed newest first: row i is the inbox's from its end.
    switch (_over) {
    case Control::kRow:
        _chosen = row;
        return WindowResult::kNone;
    case Control::kDelete:
        if (_chosen < inbox.size()) {
            inbox.erase(inbox.end() - 1 - long(_chosen));
            _chosen = std::min(_chosen, inbox.empty() ? 0 : inbox.size() - 1);
        }
        return WindowResult::kNone;
    case Control::kOk:
    case Control::kClose:
        _open = false;
        return WindowResult::kClosed;
    case Control::kGoTo:
        return WindowResult::kChose;
    default:
        return WindowResult::kNone;
    }
}

void MessageCenterWindow::draw(Surface &screen, const WindowKit &kit, const std::vector<Received> &inbox,
                               const std::string &player, const std::function<std::string(uint32_t)> &date) const {
    if (!_open)
        return;
    kit.window(screen, kCenterWindow, kit.ui(kMessageCenterText));
    kit.button(screen, Button::kClose, kCenterClose, _over == Control::kClose ? WindowKit::kLit : WindowKit::kPlain);
    kit.text(screen, kCenterInboxPanel.x + 20, kCenterInboxPanel.y - 12, kit.ui(kInboxText));
    kit.text(screen, kCenterDetails.x - 2, kCenterInboxPanel.y - 12, kit.ui(kDetailsText));
    kit.panel(screen, kCenterInboxPanel);
    kit.header(screen, kCenterSubject, kit.ui(kSubjectText));
    kit.header(screen, kCenterReceived, kit.ui(kReceivedText));
    kit.frame(screen, kCenterList);
    for (size_t i = 0; i < inbox.size(); ++i) {
        const ScreenRect r = placeOf(Control::kRow, i);
        if (r.y + r.h > kCenterList.y + kCenterList.h)
            break;
        const Received &m = inbox[inbox.size() - 1 - i];
        if (i == _chosen)
            WindowKit::fill(screen, r, WindowKit::kChosenRow);
        kit.text(screen, r.x + 4, r.y + 1, kit.messageTitle(m.message));
        const std::string when = date(m.day);
        kit.text(screen, r.x + r.w - 4 - kit.textWidth(when), r.y + 1, when);
    }
    kit.frame(screen, kCenterDetails);
    if (_chosen < inbox.size()) {
        const Park::Message &m = inbox[inbox.size() - 1 - _chosen].message;
        int y = kCenterDetails.y + 10;
        for (auto [label, value] : {std::pair{kFromText, kit.tag(m.sender ? m.sender : kPresidentText)},
                                    std::pair{kToText, m.recipient ? kit.tag(m.recipient) : player},
                                    std::pair{kSubjectLabelText, kit.messageTitle(m)}}) {
            kit.text(screen, kCenterDetails.x + 6, y, kit.ui(label), kLabelYellow);
            kit.text(screen, kCenterValueX, y, value);
            y += 14;
        }
        y += 6;
        for (const std::string &text : kit.messageText(m))
            y = kit.paragraph(screen, kCenterDetails.x + 6, y, kCenterDetails.w - 12, text);
        if (m.staff)
            kit.piece(screen, "b_goto", _over == Control::kGoTo ? WindowKit::kLit : WindowKit::kPlain, kCenterGoTo);
    }
    kit.piece(screen, "b_delete", _over == Control::kDelete ? WindowKit::kLit : WindowKit::kPlain, kCenterDelete);
    kit.button(screen, Button::kOk, kCenterOk, _over == Control::kOk ? WindowKit::kLit : WindowKit::kPlain);
}

// The Park Map.

namespace {

// The bar, as the recording's: the drop-downs' boxes, their labels'
// middles above them, the open list's panel below its box.
constexpr int kMapScreenW = 640;
constexpr int kMapScreenH = 480;
constexpr ScreenRect kMapBar{13, 7, 620, 80};
constexpr std::array<int, ParkMapWindow::kLists> kMapListX{49, 222, 396};
constexpr int kMapListY = 46;
constexpr int kMapListW = 139;
constexpr int kMapListH = 26;
constexpr int kMapLabelY = 31;
constexpr std::array<uint32_t, ParkMapWindow::kLists> kMapLabels{488, 489, 490};
// The lists' first choices' strings, each list's in order, then "None".
constexpr std::array<uint32_t, ParkMapWindow::kLists> kMapFirstChoice{473, 478, 484};
constexpr std::array<size_t, ParkMapWindow::kLists> kMapChoices{5, 6, 4};
constexpr uint32_t kMapNoneText = 472;
constexpr int kMapDropY = 80;
constexpr int kMapDropRow = 18;
// The box's black, left of its arrow, that its choice is centred in.
constexpr int kMapListText = 116;
constexpr Color kMapItem{170, 190, 215};
constexpr Color kMapLabel{215, 230, 245};
constexpr ScreenRect kMapPad{572, 18, 48, 48};
constexpr ScreenRect kMapZoomIn{557, 50, 40, 40};
constexpr ScreenRect kMapZoomOut{597, 50, 40, 40};
constexpr ScreenRect kMapClose{605, 4, 30, 30};
// The map picture's side at first, measured on the recording's frames;
// each zoom a half again bigger, up to four times (guessed).
constexpr int kMapSide = 322;
constexpr int kMapZooms = 4;
// How far the pad moves the map a click, in pixels (guessed).
constexpr int kMapStep = 40;
// The map picture's cells: 96 across its 512 pixels, the park's cell
// (0, 0) at its left and 5.6 rows into it, as Land of Invention's entrance
// (47, 17), fence (y 48) and river (x 60) lie on it (inferred).
constexpr float kMapCells = 96;
constexpr float kMapTop = -5.6f;
// The recording's colours: paths, an attraction working, its outline,
// the visitors' glow at its brightest.
constexpr Color kMapPath{245, 192, 125};
constexpr Color kMapWorking{115, 185, 0};
constexpr Color kMapOutline{20, 50, 10};
constexpr Color kMapHappy{255, 186, 18};
// Those it doesn't show (guessed): an attraction closed or broken; an
// unhappy visitor's glow, the happiness gauge's other end.
constexpr Color kMapClosed{0, 14, 255};
constexpr Color kMapBroken{232, 32, 32}; // and a mischievous visitor's glow
constexpr Color kMapUnhappy{40, 90, 255};
// The marks' pictures, by Attractions::Kind: ride, sideshow, shop, facility, feature.
constexpr std::array<const char *, Attractions::kKinds> kMarks{"2dmap/map_ride.tga", "2dmap/map_sshow.tga",
                                                               "2dmap/map_shop.tga", "2dmap/map_facility.tga",
                                                               "2dmap/map_feature.tga"};
enum LayerMark : size_t { kGuardGlow, kEntertainerGlow, kStaffRing, kVisitorGlow };
constexpr std::array<const char *, 4> kLayerMarks{"2dmap/gsprite.tga", "2dmap/esprite.tga", "2dmap/rsprite.tga",
                                                  "2dmap/vsprite.tga"};
// How far an entertainer's glow reaches, in cells (guessed).
constexpr int kEntertainerReach = 3;

// A picture laid over what's there by its own alpha, nearest pixel,
// tinted: the glows.
void drawBlended(Surface &screen, const image::Image &picture, const ScreenRect &r, Color tint = Color{255, 255, 255}) {
    if (picture.w <= 0 || picture.h <= 0 || r.w <= 0 || r.h <= 0)
        return;
    const std::array<int, 3> by{tint.r, tint.g, tint.b};
    for (int y = std::max(0, r.y); y < std::min(screen.h, r.y + r.h); ++y)
        for (int x = std::max(0, r.x); x < std::min(screen.w, r.x + r.w); ++x) {
            const uint8_t *p = picture.pixel((x - r.x) * picture.w / r.w, (y - r.y) * picture.h / r.h);
            // A glow's picture is grey, its alpha its brightness.
            const int alpha = std::max<int>(p[3], p[0]) * (p[3] ? 1 : 0);
            uint8_t *q = screen.row(y) + x * 4;
            for (int i = 0; i < 3; ++i)
                q[i] = uint8_t((q[i] * (255 - alpha) + p[i] * by[size_t(i)] / 255 * alpha) / 255);
        }
}

// A picture drawn into a rectangle, nearest pixel, its clear pixels
// left; upside down for the map's.
void drawScaled(Surface &screen, const image::Image &picture, const ScreenRect &r, bool flipped = false) {
    if (picture.w <= 0 || picture.h <= 0)
        return;
    for (int y = std::max(0, r.y); y < std::min(screen.h, r.y + r.h); ++y)
        for (int x = std::max(0, r.x); x < std::min(screen.w, r.x + r.w); ++x) {
            const int row = (y - r.y) * picture.h / r.h;
            const uint8_t *p = picture.pixel((x - r.x) * picture.w / r.w, flipped ? picture.h - 1 - row : row);
            if (p[3] < 128)
                continue;
            uint8_t *q = screen.row(y) + x * 4;
            std::copy(p, p + 3, q);
        }
}

Color mix(Color a, Color b, float t) {
    const auto at = [t](uint8_t x, uint8_t y) { return uint8_t(float(x) + (float(y) - float(x)) * t); };
    return {at(a.r, b.r), at(a.g, b.g), at(a.b, b.b)};
}

} // namespace

void ParkMapWindow::load(const SearchSet &files, const std::string &folder) {
    if (loadPicture(files, folder + "/2dmap.tga", _map))
        _map = {};
    for (size_t k = 0; k < kMarks.size(); ++k)
        if (loadPicture(files, kMarks[k], _marks[k]))
            _marks[k] = {};
    for (size_t i = 0; i < _stars.size(); ++i)
        if (loadPicture(files, "2dmap/map_stars" + std::to_string(i + 1) + ".tga", _stars[i]))
            _stars[i] = {};
    for (size_t i = 0; i < _upgrades.size(); ++i)
        if (loadPicture(files, "2dmap/map_upgradel" + std::to_string(i + 1) + ".tga", _upgrades[i]))
            _upgrades[i] = {};
    for (size_t i = 0; i < kLayerMarks.size(); ++i)
        if (loadPicture(files, kLayerMarks[i], _layerMarks[i]))
            _layerMarks[i] = {};
}

void ParkMapWindow::open(const Park::Cell &camera, Mode mode) {
    _open = true;
    _mode = mode;
    _dropped.reset();
    _lit = -1;
    // Both recordings' maps open on these.
    _chosen = {size_t(VisitorInfo::kHappiness), size_t(StaffView::kEngineers), size_t(AttractionDetails::kState)};
    if (mode == Mode::kOpinion)
        _chosen[size_t(List::kAttractions)] = size_t(AttractionDetails::kOpinion);
    // The camera's place in the screen's middle, as the two recordings'
    // maps lie (inferred).
    _side = kMapSide;
    _zoom = 0;
    _left = 0;
    _top = 0;
    const Spot at = placeOf(camera);
    _left = kMapScreenW / 2 - at.x;
    _top = kMapScreenH / 2 - at.y;
}

ScreenRect ParkMapWindow::placeOf(Control control, size_t index) const {
    switch (control) {
    case Control::kList:
        return {kMapListX[std::min(index, kLists - 1)], kMapListY, kMapListW, kMapListH};
    case Control::kItem: {
        const int x = kMapListX[size_t(_dropped.value_or(List::kVisitors))] - 2;
        return {x, kMapDropY + 3 + int(index) * kMapDropRow, kMapListW + 4, kMapDropRow};
    }
    case Control::kLeft:
        return {kMapPad.x, kMapPad.y + kMapPad.h / 3, kMapPad.w / 3, kMapPad.h / 3};
    case Control::kRight:
        return {kMapPad.x + kMapPad.w * 2 / 3, kMapPad.y + kMapPad.h / 3, kMapPad.w / 3, kMapPad.h / 3};
    case Control::kUp:
        return {kMapPad.x + kMapPad.w / 3, kMapPad.y, kMapPad.w / 3, kMapPad.h / 3};
    case Control::kDown:
        return {kMapPad.x + kMapPad.w / 3, kMapPad.y + kMapPad.h * 2 / 3, kMapPad.w / 3, kMapPad.h / 3};
    case Control::kZoomIn:
        return {kMapZoomIn.x + 4, kMapZoomIn.y + 6, kMapZoomIn.w - 10, kMapZoomIn.h - 12};
    case Control::kZoomOut:
        return {kMapZoomOut.x + 6, kMapZoomOut.y + 6, kMapZoomOut.w - 10, kMapZoomOut.h - 12};
    case Control::kClose:
        return kMapClose;
    case Control::kMap:
        return {0, kMapBar.y + kMapBar.h, kMapScreenW, kMapScreenH - kMapBar.y - kMapBar.h};
    default:
        return {};
    }
}

ParkMapWindow::Spot ParkMapWindow::placeOf(const Park::Cell &cell) const {
    const float perCell = float(_side) / kMapCells;
    return {_left + int((float(cell.x) + 0.5f) * perCell),
            _top + int((kMapCells - (float(cell.y) + 0.5f - kMapTop)) * perCell)};
}

Park::Cell ParkMapWindow::cellAt(int x, int y) const {
    const float perCell = float(std::max(_side, 1)) / kMapCells;
    return {int(std::floor(float(x - _left) / perCell)),
            int(std::floor(kMapCells - float(y - _top) / perCell + kMapTop))};
}

WindowResult ParkMapWindow::handle(const Event &ev) {
    if (!_open)
        return WindowResult::kNone;
    const auto over = [&](Control c, size_t i = 0) { return placeOf(c, i).contains(ev.mouseX, ev.mouseY); };
    if (ev.type == EventType::kMouseMove && _dropped) {
        _lit = -1;
        for (size_t i = 0; i <= kMapChoices[size_t(*_dropped)]; ++i)
            if (over(Control::kItem, i))
                _lit = int(i);
        return WindowResult::kNone;
    }
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    // An open list takes the click: a choice, or anywhere else shuts it.
    if (_dropped) {
        const size_t list = size_t(*_dropped);
        for (size_t i = 0; i <= kMapChoices[list]; ++i)
            if (over(Control::kItem, i))
                _chosen[list] = i;
        _dropped.reset();
        _lit = -1;
        return WindowResult::kNone;
    }
    for (size_t l = 0; l < kLists; ++l)
        if (over(Control::kList, l)) {
            _dropped = List(l);
            return WindowResult::kNone;
        }
    // The map moves under a still screen, so it's the picture's corner that moves the other way.
    if (over(Control::kLeft))
        _left += kMapStep;
    else if (over(Control::kRight))
        _left -= kMapStep;
    else if (over(Control::kUp))
        _top += kMapStep;
    else if (over(Control::kDown))
        _top -= kMapStep;
    else if (over(Control::kZoomIn) || over(Control::kZoomOut)) {
        const int zoom = std::clamp(_zoom + (over(Control::kZoomIn) ? 1 : -1), 0, kMapZooms);
        const int side = int(std::lround(kMapSide * std::pow(1.5, zoom)));
        // About the screen's middle.
        _left = kMapScreenW / 2 - (kMapScreenW / 2 - _left) * side / _side;
        _top = kMapScreenH / 2 - (kMapScreenH / 2 - _top) * side / _side;
        _side = side;
        _zoom = zoom;
    } else if (over(Control::kClose)) {
        _open = false;
        return WindowResult::kClosed;
    } else if (over(Control::kMap) && !kMapBar.contains(ev.mouseX, ev.mouseY)) {
        _target = cellAt(ev.mouseX, ev.mouseY);
        return WindowResult::kChose;
    }
    return WindowResult::kNone;
}

void ParkMapWindow::draw(Surface &screen, const WindowKit &kit, const Park &park) const {
    if (!_open)
        return;
    WindowKit::fill(screen, {0, 0, screen.w, screen.h}, Color{0, 0, 0});
    const ScreenRect m{_left, _top, _side, _side};
    // Upside down, the entrance at the foot, as the recording's.
    drawScaled(screen, _map, m, true);
    const float perCell = float(_side) / kMapCells;
    const auto cellRect = [&](const Park::Cell &c) {
        const int x = _left + int(float(c.x) * perCell);
        const int y = _top + int((kMapCells - (float(c.y + 1) - kMapTop)) * perCell);
        return ScreenRect{x, y, _left + int(float(c.x + 1) * perCell) - x,
                          _top + int((kMapCells - (float(c.y) - kMapTop)) * perCell) - y};
    };
    const auto onScreen = [&](const ScreenRect &r) {
        return r.x + r.w > 0 && r.y + r.h > 0 && r.x < screen.w && r.y < screen.h;
    };
    // Land beyond the park's fence darkened, and its paths, as the recording's.
    for (int cy = 0; cy < park.groundHeight(); ++cy)
        for (int cx = 0; cx < park.groundWidth(); ++cx) {
            const Park::Cell c{cx, cy};
            const ScreenRect r = cellRect(c);
            if (!onScreen(r))
                continue;
            if (park.isPath(c)) {
                WindowKit::fill(screen, r, kMapPath);
                continue;
            }
            if (park.owns(c))
                continue;
            for (int y = std::max(0, r.y); y < std::min(screen.h, r.y + r.h); ++y)
                for (int x = std::max(0, r.x); x < std::min(screen.w, r.x + r.w); ++x) {
                    uint8_t *q = screen.row(y) + x * 4;
                    for (int i = 0; i < 3; ++i)
                        q[i] = uint8_t(q[i] / 2);
                }
        }
    const auto cellOf = [](float x, float z) {
        return Park::Cell{int(std::floor(x / Park::kCellUnits)), int(std::floor(z / Park::kCellUnits))};
    };
    // A mark or glow of so many cells across, on a cell's middle.
    const auto around = [&](const Park::Cell &c, float cells) {
        const Spot p = placeOf(c);
        const int size = std::max(3, int(cells * perCell));
        return ScreenRect{p.x - size / 2, p.y - size / 2, size, size};
    };
    // Staff To View: the kind's members, guards' patrols and entertainers' reach.
    if (staffView() != StaffView::kNone) {
        // The list's order against Park::StaffKind's.
        constexpr std::array<Park::StaffKind, 6> kKinds{Park::StaffKind::kEngineer,  Park::StaffKind::kEntertainer,
                                                        Park::StaffKind::kGuard,     Park::StaffKind::kGardener,
                                                        Park::StaffKind::kScientist, Park::StaffKind::kJanitor};
        const Park::StaffKind kind = kKinds[size_t(staffView())];
        for (const Park::StaffMember &s : park.staff()) {
            if (s.kind != kind)
                continue;
            const Park::Cell c = cellOf(s.x, s.z);
            if (kind == Park::StaffKind::kGuard && s.patrolling) {
                const ScreenRect from =
                    cellRect({std::min(s.patrolFrom.x, s.patrolTo.x) - 1, std::min(s.patrolFrom.y, s.patrolTo.y) - 1});
                const ScreenRect to =
                    cellRect({std::max(s.patrolFrom.x, s.patrolTo.x) + 1, std::max(s.patrolFrom.y, s.patrolTo.y) + 1});
                drawBlended(screen, _layerMarks[kGuardGlow],
                            {from.x, from.y, to.x + to.w - from.x, to.y + to.h - from.y});
            }
            if (kind == Park::StaffKind::kEntertainer)
                drawBlended(screen, _layerMarks[kEntertainerGlow], around(c, 2 * kEntertainerReach + 1));
            drawBlended(screen, _layerMarks[kStaffRing], around(c, 1.5f), kMapOutline);
        }
    }
    // Attraction Details.
    const AttractionDetails details = attractionDetails();
    for (size_t i = 0; i < park.objects().size(); ++i) {
        const Park::PlacedObject &o = park.objects()[i];
        const Attractions::Attraction *a = park.attractions().find(o.id);
        // A special ride not yet activated is beyond the park, not on its map (inferred).
        if (!a || a->obstacle || !o.active || details == AttractionDetails::kNone)
            continue;
        if (details == AttractionDetails::kState) {
            // Its cells filled, outlined where they meet others.
            const Park::Footprint f = Park::footprint(a->shape, o.at, o.angle);
            const Color c = o.broken ? kMapBroken : !o.open ? kMapClosed : kMapWorking;
            const auto in = [&](const Park::Cell &n) {
                return std::find(f.cells.begin(), f.cells.end(), n) != f.cells.end();
            };
            for (const Park::Cell &cell : f.cells) {
                const ScreenRect r = cellRect(cell);
                if (!onScreen(r))
                    continue;
                WindowKit::fill(screen, r, c);
                if (!in({cell.x - 1, cell.y}))
                    WindowKit::fill(screen, {r.x, r.y, 1, r.h}, kMapOutline);
                if (!in({cell.x + 1, cell.y}))
                    WindowKit::fill(screen, {r.x + r.w - 1, r.y, 1, r.h}, kMapOutline);
                if (!in({cell.x, cell.y - 1}))
                    WindowKit::fill(screen, {r.x, r.y, r.w, 1}, kMapOutline);
                if (!in({cell.x, cell.y + 1}))
                    WindowKit::fill(screen, {r.x, r.y + r.h - 1, r.w, 1}, kMapOutline);
            }
        } else if (details == AttractionDetails::kOpinion) {
            // A ride's stars by its excitement, a fifth each (guessed).
            if (const int excitement = park.excitementOf(i); excitement >= 0)
                drawScaled(screen, _stars[size_t(std::clamp(excitement / 20, 0, 4))], around(o.at, 4));
        } else if (details == AttractionDetails::kUpgrade) {
            if (o.level > 0)
                drawScaled(screen, _upgrades[size_t(std::min(o.level, 2) - 1)], around(o.at, 4));
        } else if (size_t(a->kind) < _marks.size()) {
            drawScaled(screen, _marks[size_t(a->kind)], around(o.at, 3));
        }
    }
    // Visitor Info: a glow on each, as the recording's orange; by
    // happiness, from the gauge's blue (guessed).
    if (visitorInfo() != VisitorInfo::kNone)
        for (const Park::Visitor &v : park.visitorsAbout()) {
            if (!v.inPark)
                continue;
            const Park::Thought t = park.mood(v);
            bool shown = true;
            switch (visitorInfo()) {
            case VisitorInfo::kSick:
                shown = t == Park::Thought::kSick;
                break;
            case VisitorInfo::kHungry:
                shown = t == Park::Thought::kHungry || t == Park::Thought::kHungryAndThirsty;
                break;
            case VisitorInfo::kThirsty:
                shown = t == Park::Thought::kThirsty || t == Park::Thought::kHungryAndThirsty;
                break;
            case VisitorInfo::kBored:
                shown = t == Park::Thought::kBored;
                break;
            default:
                break;
            }
            if (!shown)
                continue;
            // "The mischievous people will be shown in red" (TOTD 0).
            const Color c = v.thought == Park::Thought::kNaughty ? kMapBroken
                            : visitorInfo() == VisitorInfo::kHappiness
                                ? mix(kMapUnhappy, kMapHappy, std::clamp(v.happiness / 100, 0.0f, 1.0f))
                                : kMapHappy;
            drawBlended(screen, _layerMarks[kVisitorGlow], around(cellOf(v.x, v.z), 2), c);
        }
    // The bar: its labels over the drop-downs, each its choice.
    kit.piece(screen, "mapgizmo", 0, kMapBar);
    const auto choiceText = [&](size_t list, size_t choice) {
        return kit.ui(choice < kMapChoices[list] ? kMapFirstChoice[list] + uint32_t(choice) : kMapNoneText);
    };
    for (size_t l = 0; l < kLists; ++l) {
        const ScreenRect box = placeOf(Control::kList, l);
        const std::string label = kit.ui(kMapLabels[l]);
        kit.text(screen, box.x + (box.w - kit.textWidth(label)) / 2, kMapLabelY, label, kMapLabel);
        kit.piece(screen, "b_combo", _dropped && size_t(*_dropped) == l ? 5 : WindowKit::kPlain, box);
        const std::string choice = choiceText(l, _chosen[l]);
        kit.text(screen, box.x + (kMapListText - kit.textWidth(choice)) / 2, box.y + 8, choice);
    }
    kit.piece(screen, "mappad", 0, kMapPad);
    // Greyed where it zooms no further, as the recording's zoom out at first.
    kit.piece(screen, "comp_zoomin", _zoom == kMapZooms ? WindowKit::kGreyed : WindowKit::kPlain, kMapZoomIn);
    kit.piece(screen, "comp_zoomout", _zoom == 0 ? WindowKit::kGreyed : WindowKit::kPlain, kMapZoomOut);
    kit.button(screen, Button::kClose, kMapClose, WindowKit::kPlain);
    // The open list: its choices on a panel, the one under the mouse lit.
    if (_dropped) {
        const size_t list = size_t(*_dropped);
        const ScreenRect first = placeOf(Control::kItem, 0);
        kit.piece(screen, "!f_plain", 0, {first.x, kMapDropY, first.w, int(kMapChoices[list] + 1) * kMapDropRow + 8});
        for (size_t i = 0; i <= kMapChoices[list]; ++i) {
            const ScreenRect r = placeOf(Control::kItem, i);
            const std::string s = choiceText(list, i);
            kit.text(screen, r.x + (r.w - kit.textWidth(s)) / 2, r.y + 4, s,
                     _lit == int(i) ? Color{255, 255, 255} : kMapItem);
        }
    }
}

// The Overview Map.

namespace {

constexpr uint32_t kChallengesCompletedText = 491;
constexpr uint32_t kAreaOpenedText = 494;
constexpr uint32_t kAreaNotOpenedText = 495;
// Measured on the recording's frames at 54:37 and 54:51.
constexpr ScreenRect kOverviewPanel{5, 5, 265, 82};
constexpr int kOverviewLineY = 15;
constexpr int kOverviewLine = 16;
constexpr int kOverviewObjectiveY = 71;
constexpr ScreenRect kOverviewBar{345, 7, 289, 80};
constexpr ScreenRect kOverviewName{362, 28, 188, 33};
constexpr ScreenRect kOverviewLeft{556, 2, 40, 40};
constexpr ScreenRect kOverviewRight{596, 2, 40, 40};
constexpr ScreenRect kOverviewClose{606, 57, 28, 28};
constexpr Color kFacingWorld{232, 32, 32};
constexpr int kOverviewW = 640;
constexpr int kOverviewH = 480;
// The front end's close view, a tenth wider: the recording's globe is that
// much smaller on the screen.
constexpr float kOverviewLens = 0.9f;

soft3d::OrbitCamera overviewCamera(const Globe &globe) {
    soft3d::OrbitCamera camera = globe.camera(1, kOverviewW, kOverviewH);
    camera.focal *= kOverviewLens;
    return camera;
}

} // namespace

ScreenRect OverviewMapWindow::placeOf(Control control) {
    switch (control) {
    case Control::kTurnLeft:
        return kOverviewLeft;
    case Control::kTurnRight:
        return kOverviewRight;
    case Control::kClose:
        return kOverviewClose;
    default:
        return {};
    }
}

void OverviewMapWindow::load(const SearchSet &files) {
    _globeRead = !_scene.load(files) && !_globe.load(_scene);
}

void OverviewMapWindow::open(std::vector<World> worlds, int here, std::string objective) {
    _open = true;
    _worlds = std::move(worlds);
    _here = here;
    _objective = std::move(objective);
    _hovered = -1;
    for (size_t i = 0; i < _worlds.size(); ++i)
        if (_worlds[i].theme == here)
            _facing = i;
}

int OverviewMapWindow::worldAt(int x, int y) const {
    if (!_globeRead)
        return -1;
    const float turn = _globe.facing(int(_facing));
    const int w = _globe.worldAt(x, y, overviewCamera(_globe), turn, kOverviewW, kOverviewH);
    return w >= 0 && size_t(w) < _worlds.size() ? w : -1;
}

WindowResult OverviewMapWindow::handle(const Event &ev) {
    if (!_open)
        return WindowResult::kNone;
    if (ev.type == EventType::kMouseMove) {
        _hovered = worldAt(ev.mouseX, ev.mouseY);
        return WindowResult::kNone;
    }
    if (!WindowKit::isClick(ev) || _worlds.empty())
        return WindowResult::kNone;
    const auto over = [&](Control c) { return placeOf(c).contains(ev.mouseX, ev.mouseY); };
    // A turn a world at a time, at once (guessed: the recording can't show how fast).
    if (over(Control::kTurnLeft)) {
        _facing = (_facing + _worlds.size() - 1) % _worlds.size();
        return WindowResult::kNone;
    }
    if (over(Control::kTurnRight)) {
        _facing = (_facing + 1) % _worlds.size();
        return WindowResult::kNone;
    }
    if (over(Control::kClose)) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (kOverviewBar.contains(ev.mouseX, ev.mouseY) || kOverviewPanel.contains(ev.mouseX, ev.mouseY))
        return WindowResult::kNone;
    const int w = worldAt(ev.mouseX, ev.mouseY);
    if (w >= 0 && _worlds[size_t(w)].open && _worlds[size_t(w)].theme != _here) {
        _chosen = _worlds[size_t(w)].theme;
        _open = false;
        return WindowResult::kChose;
    }
    return WindowResult::kNone;
}

void OverviewMapWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    if (_globeRead)
        _globe.draw(screen, _rasterizer, overviewCamera(_globe), _globe.facing(int(_facing)));
    else
        WindowKit::fill(screen, {0, 0, screen.w, screen.h}, Color{0, 0, 0});
    kit.frame(screen, kOverviewPanel);
    const auto centred = [&](int y, const std::string &s, Color c) {
        kit.text(screen, kOverviewPanel.x + (kOverviewPanel.w - kit.textWidth(s)) / 2, y, s, c);
    };
    for (size_t i = 0; i < _worlds.size(); ++i) {
        const World &w = _worlds[i];
        centred(kOverviewLineY + int(i) * kOverviewLine,
                kit.ui(kChallengesCompletedText,
                       {{5, kit.worldName(w.theme)}, {22, std::to_string(w.won)}, {23, std::to_string(w.challenges)}}),
                i == _facing ? kFacingWorld : Color{255, 255, 255});
    }
    centred(kOverviewObjectiveY, _objective, Color{255, 255, 255});
    kit.piece(screen, "atmapgizmo", 0, kOverviewBar);
    kit.piece(screen, "comp_rotatel", 0, kOverviewLeft);
    kit.piece(screen, "comp_rotater", 0, kOverviewRight);
    kit.button(screen, Button::kClose, kOverviewClose, WindowKit::kPlain);
    // The world under the mouse and whether it's open, as the recording's
    // last frame before it went; else the one facing (inferred).
    std::vector<std::string> lines;
    if (_hovered >= 0) {
        const World &w = _worlds[size_t(_hovered)];
        lines = {kit.worldName(w.theme), kit.ui(w.open ? kAreaOpenedText : kAreaNotOpenedText)};
    } else if (_facing < _worlds.size()) {
        lines = {kit.worldName(_worlds[_facing].theme)};
    }
    int y = kOverviewName.y + kOverviewName.h / 2 - 4 - (int(lines.size()) - 1) * 5;
    for (const std::string &line : lines) {
        kit.text(screen, kOverviewName.x + (kOverviewName.w - kit.textWidth(line)) / 2, y, line);
        y += 10;
    }
}

// Activating a special ride, as the second recording's at ch012 12:36.

namespace {

constexpr uint32_t kActivateRideText = 984;
constexpr uint32_t kOneTicketNeededText = 986;
constexpr uint32_t kTicketsNeededText = 987;
constexpr uint32_t kNameText = 12;
constexpr uint32_t kAssignedText = 983;
constexpr uint32_t kUndiscoveredText = 114;
constexpr uint32_t kUndiscoveredNoteText = 115;
constexpr uint32_t kSpecialRideText = 116;
// No string table has "Training" as a column's label; STAFFSTATES' line
// reads the same.
constexpr uint32_t kTrainingState = 8;
constexpr ScreenRect kActivateWindow{128, 72, 440, 278};
constexpr ScreenRect kActivateClose{529, 74, 22, 22};
constexpr ScreenRect kActivateModel{142, 112, 128, 127};
constexpr int kActivateModelInset = 4;
constexpr float kActivateTurnPerSecond = 0.6f;
constexpr float kActivateModelPitch = 0.6f;
constexpr float kActivateModelDistance = 2.2f;
constexpr ScreenRect kActivateList{277, 113, 275, 182};
// The columns' left edges, the labels' line and the rows' first.
constexpr std::array<int, 3> kActivateColumns{283, 355, 465};
constexpr int kActivateLabelY = 119;
constexpr int kActivateRowsY = 134;
constexpr int kActivateTicketsY = 225;
constexpr ScreenRect kActivateOk{341, 305, 147, 34};
constexpr ScreenRect kActivateCancel{523, 308, 30, 29};

} // namespace

ScreenRect ActivateRideWindow::okRect() {
    return kActivateOk;
}
ScreenRect ActivateRideWindow::cancelRect() {
    return kActivateCancel;
}
ScreenRect ActivateRideWindow::closeRect() {
    return kActivateClose;
}

WindowResult ActivateRideWindow::handle(const Event &ev, Park &park) {
    if (!_open || !WindowKit::isClick(ev))
        return WindowResult::kNone;
    if (kActivateCancel.contains(ev.mouseX, ev.mouseY) || kActivateClose.contains(ev.mouseX, ev.mouseY)) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (!kActivateOk.contains(ev.mouseX, ev.mouseY) || park.activate(_object) != Park::Activation::kActivated)
        return WindowResult::kNone;
    _open = false;
    return WindowResult::kChose;
}

void ActivateRideWindow::draw(Surface &screen, const WindowKit &kit, const Park &park, const HireWindow &names) const {
    if (!_open || _object >= park.objects().size())
        return;
    const Attractions::Attraction *a = park.attractions().find(park.objects()[_object].id);
    if (!a)
        return;
    kit.window(screen, kActivateWindow, kit.ui(kSpecialRideText, {{0, _name}}));
    kit.button(screen, Button::kClose, kActivateClose, WindowKit::kPlain);
    kit.frame(screen, kActivateModel);
    if (_model) {
        ModelView mv;
        mv.yaw = float(_clock) / 1000 * kActivateTurnPerSecond;
        mv.pitch = kActivateModelPitch;
        mv.distance = kActivateModelDistance;
        drawModelAt(screen, kActivateModel.x + kActivateModelInset, kActivateModel.y + kActivateModelInset,
                    kActivateModel.w - 2 * kActivateModelInset, kActivateModel.h - 2 * kActivateModelInset, _rasterizer,
                    *_model, mv);
    }
    kit.frame(screen, kActivateList);
    kit.text(screen, kActivateColumns[0], kActivateLabelY, kit.ui(kNameText));
    kit.text(screen, kActivateColumns[1], kActivateLabelY, kit.staffStateText(kTrainingState));
    kit.text(screen, kActivateColumns[2], kActivateLabelY, kit.ui(kAssignedText));
    // A row for each member of staff needed: their kind, the ability, who's assigned.
    const std::vector<std::vector<int>> staff = park.activationStaff(_object);
    int y = kActivateRowsY;
    bool undiscovered = false;
    for (size_t i = 0; i < a->skills.size(); ++i) {
        const auto [ability, count] = a->skills[i];
        const std::optional<Park::StaffKind> kind = Park::abilityKind(ability);
        const bool known = park.abilityDiscovered(ability);
        undiscovered = undiscovered || !known;
        for (int n = 0; n < count; ++n) {
            if (y + WindowKit::kRowHeight > kActivateTicketsY)
                break;
            if (kind)
                kit.text(screen, kActivateColumns[0], y, kit.staffType(*kind));
            kit.text(screen, kActivateColumns[1], y, known ? kit.ability(ability) : kit.ui(kUndiscoveredText));
            if (size_t(n) < staff[i].size())
                if (const Park::StaffMember *m = park.staffMember(staff[i][size_t(n)]))
                    kit.text(screen, kActivateColumns[2], y, names.nameOf(*m));
            y += WindowKit::kRowHeight;
        }
    }
    const int width = kActivateList.x + kActivateList.w - 6 - kActivateColumns[0];
    y = kActivateTicketsY;
    if (a->ticketCost > 0)
        y = kit.paragraph(screen, kActivateColumns[0], y, width,
                          kit.ui(a->ticketCost == 1 ? kOneTicketNeededText : kTicketsNeededText,
                                 {{50, std::to_string(a->ticketCost)}, {51, std::to_string(park.goldenTickets())}}));
    if (undiscovered)
        kit.paragraph(screen, kActivateColumns[0], y + 4, width, kit.ui(kUndiscoveredNoteText));
    kit.header(screen, kActivateOk, kit.ui(kActivateRideText));
    kit.button(screen, Button::kCancel, kActivateCancel, WindowKit::kPlain);
}

// The game's menu.

ScreenRect GameMenu::itemRect(size_t item) {
    return {120, kGameMenuTop + int(item) * kGameMenuStep, 400, kGameMenuHeight};
}

ScreenRect GameMenu::askRect(bool yes) {
    return yes ? kAskYes : kAskNo;
}

GameMenu::Choice GameMenu::handle(const Event &ev) {
    if (!_open)
        return Choice::kNone;
    if (_asking >= 0) {
        const bool no = (ev.type == EventType::kKeyDown && ev.key == key::kEscape) ||
                        (WindowKit::isClick(ev) && kAskNo.contains(ev.mouseX, ev.mouseY));
        if (no) {
            _asking = -1;
            return Choice::kNone;
        }
        if (!WindowKit::isClick(ev) || !kAskYes.contains(ev.mouseX, ev.mouseY))
            return Choice::kNone;
        const bool quit = _asking == int(kQuitItem);
        _asking = -1;
        _open = false;
        return quit ? Choice::kQuit : Choice::kNewPlayer;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
        _open = false;
        return Choice::kResume;
    }
    if (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown)
        return Choice::kNone;
    _over = -1;
    for (size_t i = 0; i < kGameMenuItems.size(); ++i)
        if (itemRect(i).contains(ev.mouseX, ev.mouseY))
            _over = int(i);
    if (!WindowKit::isClick(ev) || _over < 0 || !works(size_t(_over)))
        return Choice::kNone;
    if (_over == int(kQuitItem) || _over == int(kNewPlayerItem)) {
        _asking = _over;
        return Choice::kNone;
    }
    _open = false;
    return _over == int(kResumeItem) ? Choice::kResume
           : _over == int(kQuitItem) ? Choice::kQuit
           : _over == int(kLoadItem) ? Choice::kLoad
           : _over == int(kSaveItem) ? Choice::kSave
                                     : Choice::kOptions;
}

// The park darkened beneath it, as the recording's is.
void GameMenu::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    for (int y = 0; y < screen.h; ++y) {
        uint8_t *p = screen.row(y);
        for (int x = 0; x < screen.w * 4; ++x)
            if (x % 4 != 3)
                p[x] = uint8_t(p[x] / 2);
    }
    for (size_t i = 0; i < kGameMenuItems.size(); ++i) {
        const std::string label = kit.ui(kGameMenuItems[i]);
        const bool working = works(i);
        const ScreenRect r = itemRect(i);
        kit.menuText(screen, r.x + (r.w - kit.menuTextWidth(label)) / 2, r.y, label,
                     !working          ? kMenuGrey
                     : _over == int(i) ? kWhite
                                       : kMenuCyan);
    }
    if (_asking < 0)
        return;
    kit.frame(screen, kAskBox);
    kit.paragraph(screen, kAskBox.x + 16, kAskBox.y + 16, kAskBox.w - 32,
                  kit.ui(_asking == int(kQuitItem) ? kQuitQuestion : kNewPlayerQuestion));
    kit.button(screen, WindowKit::Button::kOk, kAskYes, WindowKit::kPlain);
    kit.button(screen, WindowKit::Button::kCancel, kAskNo, WindowKit::kPlain);
}

// Save Game and Load Game.

namespace {

constexpr uint32_t kSaveGameText = 777;
constexpr uint32_t kLoadGameText = 778;
constexpr uint32_t kSaveNameText = 779;
constexpr uint32_t kSaveDateText = 780;
constexpr uint32_t kFileExistsText = 781;
constexpr uint32_t kNewSaveText = 782;
constexpr uint32_t kDeleteSaveTitle = 4;
constexpr uint32_t kDeleteSaveText = 5;
// As the second recording's Save Game, measured at 640 x 480.
constexpr ScreenRect kSaveWindow{114, 50, 460, 327};
constexpr ScreenRect kSaveClose{530, 51, 25, 25};
constexpr ScreenRect kSavePanel{138, 90, 420, 228};
constexpr std::array<ScreenRect, 2> kSaveHeaders{{{152, 103, 204, 33}, {362, 103, 151, 33}}};
constexpr ScreenRect kSaveList{150, 142, 365, 165};
constexpr ScreenRect kSaveField{235, 326, 225, 28};
constexpr ScreenRect kSaveOk{490, 325, 30, 30};
constexpr ScreenRect kSaveCancel{525, 325, 30, 30};
constexpr ScreenRect kSaveDelete{141, 325, 30, 30};
constexpr size_t kLongestSaveName = 30;
constexpr size_t kSaveRowsShown = size_t((kSaveList.h - 6) / WindowKit::kRowHeight);

} // namespace

ScreenRect SaveLoadWindow::placeOf(Control control, size_t index) {
    switch (control) {
    case Control::kRow:
        return {kSaveList.x + 3, kSaveList.y + 3 + int(index) * WindowKit::kRowHeight, kSaveList.w - 6,
                WindowKit::kRowHeight};
    case Control::kOk:
        return kSaveOk;
    case Control::kCancel:
        return kSaveCancel;
    case Control::kClose:
        return kSaveClose;
    case Control::kDelete:
        return kSaveDelete;
    case Control::kYes:
        return WindowKit::dialogPlace(WindowKit::DialogControl::kYes);
    case Control::kNo:
        return WindowKit::dialogPlace(WindowKit::DialogControl::kNo);
    case Control::kNone:
        break;
    }
    return {};
}

WindowResult SaveLoadWindow::answer(bool yes) {
    const Asking asked = std::exchange(_asking, Asking::kNone);
    if (!yes)
        return WindowResult::kNone;
    if (asked == Asking::kDelete) {
        _toDelete = _chosen;
        return WindowResult::kNone;
    }
    _open = false;
    return WindowResult::kChose;
}

WindowResult SaveLoadWindow::handle(const Event &ev) {
    if (!_open)
        return WindowResult::kNone;
    if (_asking != Asking::kNone) {
        if (ev.type == EventType::kKeyDown && (ev.key == key::kReturn || ev.key == key::kEscape))
            return answer(ev.key == key::kReturn);
        if (ev.type == EventType::kMouseMove)
            _overDialog = WindowKit::dialogControl(ev.mouseX, ev.mouseY);
        if (!WindowKit::isClick(ev))
            return WindowResult::kNone;
        const WindowKit::DialogControl c = WindowKit::dialogControl(ev.mouseX, ev.mouseY);
        return c == WindowKit::DialogControl::kNone ? WindowResult::kNone : answer(c == WindowKit::DialogControl::kYes);
    }
    if (naming() && ev.type == EventType::kTextInput) {
        if (std::exchange(_placeholder, false))
            _typed.clear();
        for (char c : std::string_view(ev.text))
            if (_typed.size() < kLongestSaveName && static_cast<unsigned char>(c) >= ' ')
                _typed.push_back(c);
        _chosen = -1;
        return WindowResult::kNone;
    }
    if (naming() && ev.type == EventType::kKeyDown && ev.key == key::kBackspace) {
        if (std::exchange(_placeholder, false))
            _typed.clear();
        while (!_typed.empty() && (static_cast<unsigned char>(_typed.back()) & 0xC0) == 0x80)
            _typed.pop_back();
        if (!_typed.empty())
            _typed.pop_back();
        _chosen = -1;
        return WindowResult::kNone;
    }
    if (ev.type == EventType::kKeyDown && ev.key == key::kEscape) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown && ev.type != EventType::kKeyDown)
        return WindowResult::kNone;
    _over = Control::kNone;
    for (Control c : {Control::kOk, Control::kCancel, Control::kClose, Control::kDelete})
        if (placeOf(c).contains(ev.mouseX, ev.mouseY))
            _over = c;
    const bool ok =
        (ev.type == EventType::kKeyDown && ev.key == key::kReturn) || (WindowKit::isClick(ev) && _over == Control::kOk);
    if (ok) {
        if (_mode == Mode::kLoad) {
            if (_chosen < 0)
                return WindowResult::kNone;
            _open = false;
            return WindowResult::kChose;
        }
        const std::string name = _placeholder ? std::string() : _typed;
        if (name.empty())
            return WindowResult::kNone;
        // A name already used is asked about, as the recording's is.
        _chosen = -1;
        for (size_t i = 0; i < _rows.size(); ++i)
            if (_rows[i].name == name)
                _chosen = int(i);
        if (_chosen >= 0) {
            _asking = Asking::kReplace;
            return WindowResult::kNone;
        }
        _open = false;
        return WindowResult::kChose;
    }
    if (!WindowKit::isClick(ev))
        return WindowResult::kNone;
    if (_over == Control::kCancel || _over == Control::kClose) {
        _open = false;
        return WindowResult::kClosed;
    }
    if (_over == Control::kDelete) {
        if (_chosen >= 0)
            _asking = Asking::kDelete;
        return WindowResult::kNone;
    }
    for (size_t i = 0; i < std::min(_rows.size(), kSaveRowsShown); ++i)
        if (placeOf(Control::kRow, i).contains(ev.mouseX, ev.mouseY)) {
            _chosen = int(i);
            _typed = _rows[i].name;
            _placeholder = false;
        }
    return WindowResult::kNone;
}

void SaveLoadWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    const auto lit = [&](Control c) {
        return _over == c && _asking == Asking::kNone ? WindowKit::kLit : WindowKit::kPlain;
    };
    kit.window(screen, kSaveWindow, kit.ui(_mode == Mode::kSave ? kSaveGameText : kLoadGameText));
    kit.button(screen, Button::kClose, kSaveClose, lit(Control::kClose));
    kit.panel(screen, kSavePanel);
    kit.header(screen, kSaveHeaders[0], kit.ui(kSaveNameText));
    kit.header(screen, kSaveHeaders[1], kit.ui(kSaveDateText));
    kit.frame(screen, kSaveList);
    for (size_t i = 0; i < std::min(_rows.size(), kSaveRowsShown); ++i) {
        const ScreenRect r = placeOf(Control::kRow, i);
        if (int(i) == _chosen)
            WindowKit::fill(screen, r, WindowKit::kChosenRow);
        kit.text(screen, r.x + 2, r.y + 1, _rows[i].name);
        kit.text(screen, r.x + r.w - 2 - kit.textWidth(_rows[i].date), r.y + 1, _rows[i].date);
    }
    // The field: "New Save" chosen till something's typed, else the name
    // and, saving, the caret.
    kit.frame(screen, kSaveField);
    const int textY = kSaveField.y + (kSaveField.h - WindowKit::kLineHeight) / 2 + 1;
    if (_placeholder) {
        const std::string s = kit.ui(kNewSaveText);
        WindowKit::fill(screen, {kSaveField.x + 7, textY - 1, kit.textWidth(s) + 2, WindowKit::kLineHeight},
                        WindowKit::kFieldSelection);
        kit.text(screen, kSaveField.x + 8, textY, s);
    } else {
        kit.text(screen, kSaveField.x + 8, textY, _typed);
        if (naming())
            WindowKit::fill(screen, {kSaveField.x + 9 + kit.textWidth(_typed), textY - 1, 2, WindowKit::kLineHeight},
                            WindowKit::kFieldSelection);
    }
    kit.piece(screen, "b_delete", lit(Control::kDelete), kSaveDelete);
    kit.button(screen, Button::kOk, kSaveOk, lit(Control::kOk));
    kit.button(screen, Button::kCancel, kSaveCancel, lit(Control::kCancel));
    if (_asking == Asking::kReplace && _chosen >= 0)
        kit.dialog(screen, kit.ui(kFileExistsText, {{31, _rows[size_t(_chosen)].name}}), _overDialog);
    else if (_asking == Asking::kDelete)
        kit.dialog(screen, kit.ui(kDeleteSaveTitle) + "\n\n" + kit.ui(kDeleteSaveText), _overDialog);
}

// Options.

namespace {

constexpr uint32_t kOptionsText = 783;
constexpr uint32_t kGraphicsTabText = 784; // then Sound, Game
constexpr uint32_t kRenderingText = 787;   // then the two ways, Video card, its two
constexpr uint32_t kHardwareText = 788;
constexpr uint32_t kSoftwareText = 789;
constexpr uint32_t kVideoCardText = 790;
constexpr uint32_t kPrimaryCardText = 791;
constexpr uint32_t kResolutionText = 793;
constexpr uint32_t k640Text = 795;
constexpr uint32_t kQualityText = 800;
constexpr uint32_t kHighText = 803;
constexpr uint32_t kSoundEffectsText = 804; // then Speech, Music
constexpr uint32_t kAudioQualityText = 807;
constexpr uint32_t kGeneralText = 812;
constexpr uint32_t kAdvisorText = 813;
constexpr uint32_t kTooltipsText = 814;
constexpr uint32_t kConfirmationsText = 815;
constexpr uint32_t kAnimateMenusText = 816;
constexpr uint32_t kTipOfTheDayText = 68;
constexpr uint32_t kGameSpeedText = 818;
constexpr uint32_t kCameraRotationText = 820;
constexpr uint32_t kSmoothText = 821;
constexpr uint32_t kStepsText = 822;
constexpr uint32_t kCameraScrollingText = 823;
constexpr uint32_t kRightButtonText = 824;
constexpr uint32_t kPushScrollText = 825;
// The window as the second recording shows it at 640 x 480: tabs over a
// page of framed groups, each its header in a box over its top left
// corner; ticks, and sliders in their panels with their values under.
constexpr ScreenRect kOptionsWindow{118, 12, 446, 392};
constexpr ScreenRect kOptionsPage{140, 78, 416, 282};
constexpr ScreenRect kOptionsOk{490, 368, 28, 28};
constexpr ScreenRect kOptionsCancel{525, 368, 28, 28};
constexpr ScreenRect kOptionsClose{533, 14, 22, 22};
constexpr int kOptionsTabX = 155;
constexpr int kOptionsTabY = 52;
constexpr int kOptionsTabW = 88;
constexpr int kOptionsTabStep = 95;
constexpr int kTickSize = 18;
constexpr int kTickStep = 22;
constexpr Color kGroupLine{150, 200, 235};
constexpr Color kOptionGrey{150, 170, 190};
// The groups: their frames, from their headers' middles down; the left
// column's and the right's.
constexpr int kLeftGroupX = 160;
constexpr int kRightGroupX = 358;
constexpr int kGroupW = 177;
constexpr int kHeaderIn = 6;
constexpr int kHeaderW = 142;
constexpr int kHeaderH = 18;
// A slider's panel (slideboxh), its minus and plus, its track and the box of its value.
constexpr int kSliderPanelW = 126;
constexpr int kSliderPanelH = 56;
constexpr int kSliderPanelIn = 26;
constexpr int kSliderTrackIn = 19; // from the panel's left
constexpr int kSliderTrackW = 85;
constexpr int kVolumeStep = 10;
// The checkbox model's meshes: an empty box, then (from the fourth) a ticked one.
constexpr size_t kEmptyBox = 0;
constexpr size_t kTickedBox = 3;

struct Group {
    int x;
    int y; // its header's top
    int h; // its frame's, from its header's middle
    uint32_t title;
};
// Graphics: Rendering, Video card; Resolution, Graphics Quality.
constexpr std::array<Group, 4> kGraphicsGroups{{
    {kLeftGroupX, 116, 76, kRenderingText},
    {kRightGroupX, 116, 76, kVideoCardText},
    {kLeftGroupX, 213, 109, kResolutionText},
    {kRightGroupX, 213, 109, kQualityText},
}};
// Sound, by Graphics' (guessed: the recording shows none of it):
// Sound Effects, Speech; Music, Audio Quality.
constexpr std::array<Group, 4> kSoundGroups{{
    {kLeftGroupX, 116, 96, kSoundEffectsText},
    {kRightGroupX, 116, 96, kSoundEffectsText + 1},
    {kLeftGroupX, 233, 96, kSoundEffectsText + 2},
    {kRightGroupX, 233, 96, kAudioQualityText},
}};
// Game: General, Game speed; Camera Rotation, Camera Scrolling.
constexpr std::array<Group, 4> kGameGroups{{
    {kLeftGroupX, 90, 145, kGeneralText},
    {kLeftGroupX, 255, 91, kGameSpeedText},
    {kRightGroupX, 134, 76, kCameraRotationText},
    {kRightGroupX, 232, 74, kCameraScrollingText},
}};

// A group's slider's panel, under its header.
ScreenRect sliderPanel(const Group &g) {
    return {g.x + kSliderPanelIn, g.y + kHeaderH + 10, kSliderPanelW, kSliderPanelH};
}

// The sliders: Graphics' two (shown only), Sound's three volumes and its
// quality (shown only), Game's speed.
const Group &sliderGroup(OptionsWindow::Tab tab, size_t slider) {
    if (tab == OptionsWindow::Tab::kGame)
        return kGameGroups[1];
    return tab == OptionsWindow::Tab::kSound ? kSoundGroups[slider] : kGraphicsGroups[2 + slider];
}

// The game's knob at 101 percent sits about a third along its track,
// so its speeds run from 10 to about 300 (inferred).
int sliderLeast(OptionsWindow::Tab tab) {
    return tab == OptionsWindow::Tab::kGame ? 10 : 0;
}
int sliderMost(OptionsWindow::Tab tab) {
    return tab == OptionsWindow::Tab::kGame ? GameOptions::kFastestSpeed : 100;
}

// A tick's row in a group: its box and its label beside it.
ScreenRect tickBox(const Group &g, size_t row) {
    const int first = g.title == kGeneralText ? 36 : 34;
    return {g.x + 10, g.y + first + int(row) * kTickStep - kTickSize / 2, kTickSize, kTickSize};
}

} // namespace

ScreenRect OptionsWindow::placeOf(Control control, size_t index) const {
    switch (control) {
    case Control::kTab:
        return {kOptionsTabX + int(index) * kOptionsTabStep, kOptionsTabY, kOptionsTabW, 26};
    case Control::kMinus:
    case Control::kPlus:
    case Control::kSlider: {
        const ScreenRect p = sliderPanel(sliderGroup(_shownTab, index));
        if (control == Control::kMinus)
            return {p.x + 3, p.y + 8, 15, 15};
        if (control == Control::kPlus)
            return {p.x + p.w - 18, p.y + 8, 15, 15};
        return {p.x + kSliderTrackIn, p.y + 6, kSliderTrackW, 20};
    }
    case Control::kAdvisor:
        return tickBox(kGameGroups[0], 0);
    case Control::kTipOfTheDay:
        return tickBox(kGameGroups[0], 4);
    case Control::kOk:
        return kOptionsOk;
    case Control::kCancel:
        return kOptionsCancel;
    case Control::kClose:
        return kOptionsClose;
    case Control::kNone:
        break;
    }
    return {};
}

int *OptionsWindow::sliderValue(size_t slider) {
    if (_tab == Tab::kGame)
        return slider == 0 ? &_options.gameSpeed : nullptr;
    if (_tab == Tab::kSound && slider < _options.volume.size())
        return &_options.volume[slider];
    return nullptr;
}

WindowResult OptionsWindow::handle(const Event &ev) {
    if (!_open || !WindowKit::isClick(ev))
        return WindowResult::kNone;
    _shownTab = _tab;
    const auto at = [&](Control c, size_t i = 0) { return placeOf(c, i).contains(ev.mouseX, ev.mouseY); };
    if (at(Control::kOk)) {
        _open = false;
        return WindowResult::kClosed;
    }
    // The cross and the close button put back what the window opened with.
    if (at(Control::kCancel) || at(Control::kClose)) {
        _open = false;
        const bool changed = _options.gameSpeed != _opened.gameSpeed || _options.volume != _opened.volume ||
                             _options.advisor != _opened.advisor || _options.tipOfTheDay != _opened.tipOfTheDay;
        _options = _opened;
        return changed ? WindowResult::kChose : WindowResult::kClosed;
    }
    for (size_t t = 0; t < 3; ++t)
        if (at(Control::kTab, t))
            _tab = _shownTab = Tab(t);
    const auto set = [&](int &value, int to) {
        const int was = value;
        value = std::clamp(to, sliderLeast(_tab), sliderMost(_tab));
        return value != was ? WindowResult::kChose : WindowResult::kNone;
    };
    // The speed moves a percent a click, as the recording's; the volumes ten.
    const int step = _tab == Tab::kGame ? 1 : kVolumeStep;
    for (size_t slider = 0; slider < 4; ++slider) {
        int *value = sliderValue(slider);
        if (!value)
            continue;
        if (at(Control::kMinus, slider))
            return set(*value, *value - step);
        if (at(Control::kPlus, slider))
            return set(*value, *value + step);
        if (at(Control::kSlider, slider)) {
            const ScreenRect track = placeOf(Control::kSlider, slider);
            const float u = std::clamp(float(ev.mouseX - track.x) / float(track.w - 1), 0.0f, 1.0f);
            return set(*value, sliderLeast(_tab) + int(std::lround(u * float(sliderMost(_tab) - sliderLeast(_tab)))));
        }
    }
    if (_tab == Tab::kGame && at(Control::kAdvisor)) {
        _options.advisor = !_options.advisor;
        return WindowResult::kChose;
    }
    if (_tab == Tab::kGame && at(Control::kTipOfTheDay)) {
        _options.tipOfTheDay = !_options.tipOfTheDay;
        return WindowResult::kChose;
    }
    return WindowResult::kNone;
}

void OptionsWindow::draw(Surface &screen, const WindowKit &kit) const {
    if (!_open)
        return;
    _shownTab = _tab;
    kit.window(screen, kOptionsWindow, kit.ui(kOptionsText));
    kit.button(screen, Button::kClose, kOptionsClose, WindowKit::kPlain);
    for (size_t t = 0; t < 3; ++t)
        kit.header(screen, placeOf(Control::kTab, t), kit.ui(kGraphicsTabText + uint32_t(t)));
    kit.panel(screen, kOptionsPage);
    const auto line = [&](int x, int y, int w, int h) { WindowKit::fill(screen, {x, y, w, h}, kGroupLine); };
    const auto box = [&](int x, int y, int w, int h) {
        line(x, y, w, 1);
        line(x, y + h - 1, w, 1);
        line(x, y, 1, h);
        line(x + w - 1, y, 1, h);
    };
    const auto group = [&](const Group &g) {
        box(g.x, g.y + kHeaderH / 2, kGroupW, g.h);
        box(g.x + kHeaderIn, g.y, kHeaderW, kHeaderH);
        kit.text(screen, g.x + kHeaderIn + 4, g.y + 5, kit.ui(g.title));
    };
    // A setting ticked or not; one Reluva doesn't follow, its label grey.
    const auto tick = [&](const Group &g, size_t row, bool on, const std::string &label, bool followed) {
        const ScreenRect r = tickBox(g, row);
        kit.piece(screen, "checkbox", on ? kTickedBox : kEmptyBox, r);
        kit.text(screen, r.x + r.w + 6, r.y + 5, label, followed ? Color{255, 255, 255} : kOptionGrey);
    };
    const auto slider = [&](size_t index, int value, const std::string &shown, bool followed) {
        const ScreenRect p = sliderPanel(sliderGroup(_tab, index));
        kit.piece(screen, "slideboxh", 0, p);
        kit.button(screen, Button::kMinus, placeOf(Control::kMinus, index), WindowKit::kPlain);
        kit.button(screen, Button::kPlus, placeOf(Control::kPlus, index), WindowKit::kPlain);
        const ScreenRect track = placeOf(Control::kSlider, index);
        const float u = float(value - sliderLeast(_tab)) / float(sliderMost(_tab) - sliderLeast(_tab));
        kit.piece(screen, "!slider", 0, {track.x + int(u * float(track.w - 8)), p.y + 4, 8, 24});
        const int w = kit.textWidth(shown);
        kit.text(screen, p.x + (p.w - w) / 2, p.y + p.h - 15, shown, followed ? Color{255, 255, 255} : kOptionGrey);
    };
    const auto percent = [](int v) { return std::to_string(v) + " %"; };
    switch (_tab) {
    case Tab::kGraphics:
        // As Reluva draws: in software, at 640 x 480, its best.
        for (const Group &g : kGraphicsGroups)
            group(g);
        tick(kGraphicsGroups[0], 0, false, kit.ui(kHardwareText), false);
        tick(kGraphicsGroups[0], 1, true, kit.ui(kSoftwareText), false);
        tick(kGraphicsGroups[1], 0, true, kit.ui(kPrimaryCardText), false);
        slider(0, 20, kit.ui(k640Text), false);
        slider(1, 100, kit.ui(kHighText), false);
        break;
    case Tab::kSound:
        for (const Group &g : kSoundGroups)
            group(g);
        for (size_t v = 0; v < _options.volume.size(); ++v)
            slider(v, _options.volume[v], percent(_options.volume[v]), true);
        slider(3, 100, kit.ui(kHighText), false);
        break;
    case Tab::kGame: {
        for (const Group &g : kGameGroups)
            group(g);
        // Reluva follows the advisor and the tip of the day; it shows
        // tooltips and asks before deleting, but doesn't animate its menus.
        tick(kGameGroups[0], 0, _options.advisor, kit.ui(kAdvisorText), true);
        tick(kGameGroups[0], 1, true, kit.ui(kTooltipsText), false);
        tick(kGameGroups[0], 2, true, kit.ui(kConfirmationsText), false);
        tick(kGameGroups[0], 3, false, kit.ui(kAnimateMenusText), false);
        tick(kGameGroups[0], 4, _options.tipOfTheDay, kit.ui(kTipOfTheDayText), true);
        slider(0, _options.gameSpeed, percent(_options.gameSpeed), true);
        tick(kGameGroups[2], 0, true, kit.ui(kSmoothText), false);
        tick(kGameGroups[2], 1, false, kit.ui(kStepsText), false);
        tick(kGameGroups[3], 0, false, kit.ui(kRightButtonText), false);
        tick(kGameGroups[3], 1, true, kit.ui(kPushScrollText), false);
        break;
    }
    }
    kit.button(screen, Button::kOk, kOptionsOk, WindowKit::kPlain);
    kit.button(screen, Button::kCancel, kOptionsCancel, WindowKit::kPlain);
}

} // namespace reluva::tpw
