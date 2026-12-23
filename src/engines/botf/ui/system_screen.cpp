// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/ui/system_screen.h"

#include "engines/botf/formats/lexicon.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <utility>
#include <vector>

namespace reluva::botf {

namespace {

// ?solars.wdf's widgets.
constexpr int32_t kTitle = 2036;    // "SOL SYSTEM"
constexpr int32_t kTurnText = 2037; // "TURN 1"
constexpr int32_t kInfoTitle = 2043;
constexpr int32_t kMenu = 2041;     // system.mnu, not shown
constexpr int32_t kTabPlace = 2038; // where the tab's panel goes
constexpr int32_t kBuildPicture = 2010;
constexpr int32_t kQueueTitle = 2045;
constexpr int32_t kCreditsText = 2031; // "GENERATED CREDITS", building trade goods
constexpr int32_t kModeText = 2030;    // "MANUAL"
constexpr int32_t kQueueSlots[] = {2051, 2052, 2053, 2055};
constexpr int32_t kSystemsButton = 2054;
constexpr int32_t kBuyButton = 2009;
constexpr int32_t kBuildButton = 2056;
constexpr int kBuildsShips = 18; // a building's output type: " Builds Ships"

// The system's figures, a line each from the top: its morale, who lives
// there, then its credits, food, industry, energy, intelligence and
// research; the box above them (2035) is empty on every screenshot.
constexpr int32_t kMorale = 2020;
constexpr int32_t kPeople = 2046;
constexpr int32_t kFigureLines[] = {2021, 2018, 2016, 2019, 2027, 2017};
// The Production tab's panel (?labor.wdf): a row for each line of work,
// its picture, its text, its slider and the slider's arrows, at ids 10
// apart; then the labor pool.
constexpr int32_t kProductionTitle = 2350;
constexpr int32_t kRowPicture = 2300;
constexpr int32_t kRowText = 2301;
constexpr int32_t kRowLess = 2304;
constexpr int32_t kRowMore = 2305;
constexpr int32_t kRowSlider = 2306;
constexpr int32_t kRowStep = 10;
constexpr int32_t kPoolText = 2351;
constexpr int32_t kPoolSlider = 2352;
// The Energy tab's panel (?senergy.wdf): two rows of buildings that use
// energy, Special and Defense, each building's picture with its energy
// below; then the system's energy as a slider. A picture with a slider
// beside it (2464, 2404 and its arrows) and a third heading (2403) are
// empty on both screenshots.
constexpr int32_t kEnergyTitle = 2400;
constexpr int32_t kSpecialText = 2401;
constexpr int32_t kDefenseText = 2402;
constexpr int32_t kEnergyText = 2406;
constexpr int32_t kEnergySlider = 2405;
constexpr int32_t kSpecialPictures = 2410;
constexpr int32_t kSpecialFigures = 2420;
constexpr int32_t kDefensePictures = 2430;
constexpr int32_t kDefenseFigures = 2440;
constexpr int kEnergyRowLength = 7;
constexpr int32_t kEnergyUnused[] = {2403, 2464, 2404, 2460, 2461};
// A cell of the energy slider for each 10 energy: Sol's 265 show 26, the
// 210 left after its buildings' 55 lit.
constexpr int kEnergyPerCell = 10;
constexpr int kDefenseCategory = 4;
// The Structures tab's panel (?solcur.wdf): six of the system's buildings,
// in two columns of three, each with its name, its picture and what it
// makes; back and next scroll a column.
constexpr int32_t kStructuresTitle = 2242;
constexpr int32_t kStructuresBack = 2198;
constexpr int32_t kStructuresNext = 2199;
struct StructureSlot {
    int32_t name;
    int32_t picture;
    int32_t output;
};
constexpr StructureSlot kStructureSlots[] = {{2104, 2103, 2105}, {2113, 2112, 2114}, {2123, 2122, 2124},
                                             {2108, 2107, 2109}, {2118, 2117, 2119}, {2128, 2127, 2129}};
constexpr int kStructureColumn = 3;
// The Build List and Shipbuilding tabs' panel (?solbld.wdf): a list of
// what the system can build, with its turns, a row a line; and the chosen
// one's picture and details below.
constexpr int32_t kBuildTitle = 2216;
constexpr int32_t kBuildList = 2201;
constexpr int32_t kBuildPictureBox = 2202;
constexpr int32_t kBuildDetails = 2208;
constexpr int32_t kListUp = 2039;
constexpr int32_t kListDown = 2040;
constexpr int32_t kListBar = 2215;
constexpr int32_t kPictureFrame = 2212; // drawn over the picture, its edges hiding the picture's
// The list's rows, 16 pixels apart from its top, the first its headings;
// their text 5 pixels in, the turns 270 (Sol's and Xerxes' screenshots).
constexpr int kListRow = 16;
constexpr int kListTextX = 5;
constexpr int kListTurnsX = 270;
// The details' lines, 17 pixels apart from the box's top.
constexpr int kDetailLine = 17;
// The list's colours: the chosen row in the title's, the others purple.
constexpr Color kRowColor{99, 77, 181};
// The output types whose buildings the planets' bonuses add to (Sol's
// farms' +345, 300 and Earth's 15%; its reactors' +260).
constexpr int kFoodOutput = 0;
constexpr int kEnergyOutput = 2;

/** The screen's text colours, by the empire's palette (galaxy_parts.h's, measured again here). */
struct Colors {
    Color label;  // "SYSTEM INFO", the figures' names, the build mode
    Color figure; // the figures, who lives there, "GENERATED CREDITS"
    Color blue;   // the turn, the rows, the queue's items
};
constexpr Colors kColors[] = {{{255, 138, 66}, {90, 215, 140}, {74, 203, 189}},
                              {{247, 121, 33}, {173, 227, 115}, {24, 101, 189}},
                              {{165, 60, 231}, {255, 182, 255}, {239, 77, 66}},
                              {{123, 77, 189}, {156, 211, 115}, {123, 162, 214}},
                              {{33, 199, 90}, {222, 203, 255}, {156, 117, 255}}};
// The title and a row without buildings, on the Federation's screenshots.
constexpr Color kTitleColor{255, 150, 16};
// A building's energy on the Energy tab when it's switched off.
constexpr Color kSwitchedOff{255, 0, 0};
constexpr int kSwitchedOffBrightness = 50;
constexpr char kLetters[] = {'c', 'h', 'f', 'k', 'r'};

// The figures end 6 pixels short of their boxes' right edges, and a row's
// output 6 short of its box's (Sol's and Xerxes' screenshots).
constexpr int kFigureMargin = 6;
// A slider's cells, one for each building or worker: the rows' sliders'
// pictures are five sizes of cells, 18, 9, 6, 4 and 3 pixels apart (row
// one's hs_sld10.tga and hs_sld11.tga, 18 ...). The rows share the size the
// most buildings in a row fit in, and the labor pool takes the size its
// workers fit in: Sol's 15 replicators and 31 workers have 9 and 4, Xerxes'
// 2 farms and 1 worker 18 (each slider on both screenshots).
constexpr int kCellPitches[kWorkLines] = {18, 9, 6, 4, 3};
// A queue slot's picture and its item's name, from the slot's corner.
constexpr int kSlotPictureX = 3;
constexpr int kSlotPictureY = 3;
constexpr int kSlotTextX = 39;
constexpr int kSlotTextY = 3;

// The lines' output words, in WorkLine's order.
struct OutputWord {
    int entry;
    const char *english;
};
constexpr OutputWord kOutputWords[] = {{lex::kFood, "Food"},
                                       {lex::kIndustry, "Industry"},
                                       {lex::kEnergy, "Energy"},
                                       {lex::kIntelligence, "Intelligence"},
                                       {lex::kResearch, "Research"}};
// The morale levels, worst first, and where each starts (tables.md).
constexpr OutputWord kMoraleWords[] = {
    {lex::kRebellious, "Rebellious"}, {lex::kDefiant, "Defiant"}, {lex::kDisgruntled, "Disgruntled"},
    {lex::kApathetic, "Apathetic"},   {lex::kContent, "Content"}, {lex::kPleased, "Pleased"},
    {lex::kLoyal, "Loyal"},           {lex::kFanatic, "Fanatic"}};
constexpr int kMoraleFrom[] = {0, 25, 51, 76, 100, 126, 151, 176};
// What each role of ship is for, in ShipRole's order; none for those the
// shipyard doesn't build.
constexpr OutputWord kRoleWords[] = {{lex::kForExploring, "For exploration and reconnaissance"},
                                     {lex::kForRaiding, "For raiding strikes or border patrols"},
                                     {lex::kForEscorting, "For attack, defense, and escort duty"},
                                     {lex::kForAssault, "For planetary assault"},
                                     {lex::kForCommand, "For command and control"},
                                     {lex::kForColonizing, "For colonization and terraforming"},
                                     {0, nullptr},
                                     {0, nullptr},
                                     {0, nullptr},
                                     {lex::kForInvading, "For invasion, outpost and starbase construction"}};

std::string role(const Widget &w, const char *which) {
    for (const auto &[r, file] : w.pictures)
        if (r == which)
            return file;
    return {};
}

std::string signedNumber(int n) {
    return (n >= 0 ? "+" : "") + std::to_string(n);
}

// The lexicon's text with its placeholders ("%s", "%d1", "%2") filled in.
std::string withArguments(std::string text, std::initializer_list<std::pair<const char *, std::string>> arguments) {
    for (const auto &[mark, value] : arguments)
        if (const size_t at = text.find(mark); at != std::string::npos)
            text.replace(at, std::strlen(mark), value);
    return text;
}

} // namespace

Error SystemScreen::load(int empire) {
    _empire = std::clamp(empire, 0, 4);
    _letter = kLetters[_empire];
    const std::string l(1, _letter);
    _hidden = {kMenu};
    if (Error err = loadLayouts((l + "solars.wdf").c_str(),
                                {kTitle, kTurnText, kInfoTitle, kTabPlace, kBuildPicture, kQueueTitle, kCreditsText,
                                 kModeText, kMorale, kPeople, kQueueSlots[0]},
                                false))
        return err;
    std::vector<int32_t> rows;
    for (int i = 0; i < kWorkLines; ++i)
        for (int32_t id : {kRowPicture, kRowText, kRowLess, kRowMore, kRowSlider})
            rows.push_back(id + i * kRowStep);
    if (Error err =
            addPanel((l + "labor.wdf").c_str(), kTabPlace, {kProductionTitle, kPoolText, kPoolSlider}, _production))
        return err;
    for (int32_t id : rows)
        if (!find(id))
            return Error::fail(l + "labor.wdf has no widget " + std::to_string(id));
    // The sliders are only their cells, drawn here: the game doesn't show
    // their backgrounds past the last cell.
    for (int i = 0; i < kWorkLines; ++i)
        _hidden.insert(kRowSlider + i * kRowStep);
    _hidden.insert(kPoolSlider);
    if (Error err = addPanel((l + "senergy.wdf").c_str(), kTabPlace,
                             {kEnergyTitle, kSpecialText, kDefenseText, kEnergyText, kEnergySlider}, _energy))
        return err;
    for (int i = 0; i < kEnergyRowLength; ++i)
        for (int32_t id : {kSpecialPictures, kSpecialFigures, kDefensePictures, kDefenseFigures})
            if (!find(id + i))
                return Error::fail(l + "senergy.wdf has no widget " + std::to_string(id + i));
    _hidden.insert(kEnergySlider);
    _hidden.insert(std::begin(kEnergyUnused), std::end(kEnergyUnused));
    if (Error err = addPanel((l + "solbld.wdf").c_str(), kTabPlace,
                             {kBuildTitle, kBuildList, kBuildPictureBox, kBuildDetails, kListUp, kListDown}, _builds))
        return err;
    if (Error err = addPanel((l + "solcur.wdf").c_str(), kTabPlace,
                             {kStructuresTitle, kStructuresBack, kStructuresNext}, _structures))
        return err;
    for (const StructureSlot &slot : kStructureSlots)
        for (int32_t id : {slot.name, slot.picture, slot.output})
            if (!find(id))
                return Error::fail(l + "solcur.wdf has no widget " + std::to_string(id));
    showTab(Tab::kProduction);
    std::vector<uint8_t> data;
    if (_assets.archive().read("edifice.bst", data) || _buildings.load(data))
        _buildings = {};
    if (_assets.archive().read("planboni.bin", data) || _bonuses.load(data))
        _bonuses = {};
    if (_assets.archive().read("edifbnft.bst", data) || _buildings.loadBenefits(data))
        _buildings.loadBenefits({});
    std::vector<uint8_t> tech;
    if (_assets.archive().read("shiplist.sst", data))
        data.clear();
    if (_assets.archive().read("shiptech.sst", tech))
        tech.clear();
    if (_ships.load(data, tech))
        _ships = {};
    return Error::success();
}

void SystemScreen::open(GameState &state, int system) {
    _state = &state;
    _system = system;
    showTab(Tab::kProduction);
    // A row without buildings has no arrows (Xerxes' screenshot).
    const SystemProduction p = systemProduction(state.data(), system, _buildings, _bonuses);
    for (int i = 0; i < kWorkLines; ++i)
        for (const int32_t id : {kRowLess + i * kRowStep, kRowMore + i * kRowStep}) {
            if (p.lines[size_t(i)].kind)
                _hidden.erase(id);
            else
                _hidden.insert(id);
        }
    dimButtons();
}

void SystemScreen::dimButtons() {
    // Buttons that can't be used (dimmed on the screenshots): Systems with
    // one system to show, Buy while building trade goods, which can't be
    // bought, and Shipbuilding without a building that builds ships (" Builds
    // Ships", Xerxes').
    _disabled.clear();
    const SavedSystem &shown = _state->galaxy().systems[size_t(_system)];
    int held = 0;
    for (const SavedSystem &other : _state->galaxy().systems)
        held += other.controllingRace == shown.controllingRace;
    if (held <= 1)
        _disabled.insert(kSystemsButton);
    if (shown.buildOrder == kBuildTradeGoods)
        _disabled.insert(kBuyButton);
    bool shipyard = false;
    for (const SavedBuildings &b : shown.buildings)
        if (const BuildingKind *kind = _buildings.find(b.building))
            shipyard = shipyard || (kind->outputType == kBuildsShips && b.count > 0);
    if (!shipyard)
        _disabled.insert(int32_t(Tab::kShipbuilding));
}

void SystemScreen::showTab(Tab tab) {
    _tab = tab;
    _firstStructure = 0;
    _chosen = 0;
    _firstChoice = 0;
    _choices.clear();
    if (_state && tab == Tab::kBuildList)
        _choices = buildableStructures(_state->data(), _system, _buildings);
    else if (_state && tab == Tab::kShipbuilding)
        _choices = buildableShips(_state->data(), _system, _buildings, _ships);
    showPanel(_production, tab == Tab::kProduction);
    showPanel(_energy, tab == Tab::kEnergy);
    showPanel(_builds, tab == Tab::kBuildList || tab == Tab::kShipbuilding);
    showPanel(_structures, tab == Tab::kStructures);
    // The list's scroll bar and arrows only when it doesn't fit: neither
    // shows on any screenshot, Xerxes' ten rows filling it.
    for (const int32_t id : {kListUp, kListDown, kListBar}) {
        if (int(_choices.size()) > listRows())
            _hidden.erase(id);
        else
            _hidden.insert(id);
    }
}

int SystemScreen::listRows() const {
    const Placed *list = find(kBuildList);
    return list ? list->widget->h / kListRow - 1 : 0;
}

bool SystemScreen::handle(const Event &e) {
    trackPointer(e);
    if (e.type == EventType::kMouseMove || e.type == EventType::kMouseDown)
        setPulsing(0);
    if (e.type != EventType::kMouseDown || e.button != MouseButton::kLeft)
        return false;
    // A queued item is taken off.
    for (size_t i = 0; i < std::size(kQueueSlots); ++i)
        if (const Placed *slot = find(kQueueSlots[i]); slot && slot->contains(e.mouseX, e.mouseY)) {
            if (_state && unqueueBuild(_state->data(), _system, int(i)))
                dimButtons();
            return true;
        }
    // A row of the list chooses what it shows.
    if (const Placed *list = find(kBuildList); list && panelShown(_builds) && list->contains(e.mouseX, e.mouseY)) {
        const int row = (e.mouseY - list->y) / kListRow - 1 + _firstChoice;
        if (row >= _firstChoice && row < int(_choices.size()))
            _chosen = row;
        return true;
    }
    switch (const int32_t button = buttonAt(e.mouseX, e.mouseY)) {
    case int32_t(Tab::kProduction):
    case int32_t(Tab::kEnergy):
    case int32_t(Tab::kBuildList):
    case int32_t(Tab::kShipbuilding):
    case int32_t(Tab::kStructures):
        showTab(Tab(button));
        return true;
    case kListUp:
        _firstChoice = std::max(0, _firstChoice - 1);
        return true;
    case kListDown:
        _firstChoice = std::max(0, std::min(_firstChoice + 1, int(_choices.size()) - listRows()));
        return true;
    case kBuildButton:
        // An upgrade's place in the queue isn't known yet.
        if (_chosen < int(_choices.size()) && !_choices[size_t(_chosen)].upgrading) {
            const BuildChoice &c = _choices[size_t(_chosen)];
            const QueuedBuild item = c.ship ? QueuedBuild{3, 0, c.ship->number} : QueuedBuild{1, c.building->number};
            if (queueBuild(_state->data(), _system, item))
                dimButtons();
        }
        return true;
    case kStructuresBack:
        _firstStructure = std::max(0, _firstStructure - kStructureColumn);
        return true;
    case kStructuresNext:
        // As far as the last column (Sol's eight buildings: the second
        // screenshot shows the fourth to the eighth).
        if (_firstStructure + int(std::size(kStructureSlots)) < structureCount())
            _firstStructure += kStructureColumn;
        return true;
    default:
        return true;
    }
}

void SystemScreen::draw(Surface &screen) const {
    drawLayouts(screen, {int32_t(_tab)});
    if (!_state || _system < 0 || size_t(_system) >= _state->galaxy().systems.size())
        return;
    const SavedSystem &s = _state->galaxy().systems[size_t(_system)];
    const Colors &c = kColors[_empire];
    drawText(screen, kTitle, upperAscii(s.name + " " + word(lex::kSystem, "system")), kTitleColor);
    drawText(screen, kTurnText, upperAscii(word(lex::kTurn, "Turn")) + " " + std::to_string(_state->turn()), c.blue);
    const SystemProduction p = systemProduction(_state->data(), _system, _buildings, _bonuses);
    drawInfo(screen, p);
    drawQueue(screen);
    switch (_tab) {
    case Tab::kProduction:
        drawProduction(screen, p);
        break;
    case Tab::kEnergy:
        drawEnergy(screen, p);
        break;
    case Tab::kBuildList:
    case Tab::kShipbuilding:
        drawBuildList(screen, p);
        break;
    case Tab::kStructures:
        drawStructures(screen, p);
        break;
    }
}

void SystemScreen::drawRight(Surface &screen, int32_t textBox, const std::string &text, Color color, int margin) const {
    const Placed *box = find(textBox);
    if (!box || box->widget->fonts.empty())
        return;
    const Widget &w = *box->widget;
    if (const Font *font = _assets.font(w.fonts[0].file))
        drawTextAt(screen, w, box->x + w.w - margin - font->measure(text) - w.textX, box->y, text, color);
}

void SystemScreen::drawHeading(Surface &screen, int32_t textBox, const std::string &text) const {
    // In "SYSTEM INFO"'s font, larger than the boxes' own (the screenshots'
    // "BUILD QUEUE" and "PRODUCTION SUMMARY").
    const Placed *box = find(textBox);
    const Placed *info = find(kInfoTitle);
    if (!box || !info || info->widget->fonts.empty())
        return;
    Widget heading = *box->widget;
    heading.children.clear();
    heading.fonts = {info->widget->fonts[0]};
    drawTextAt(screen, heading, box->x, box->y, text, kColors[_empire].label);
}

void SystemScreen::drawInfo(Surface &screen, const SystemProduction &p) const {
    const SavedSystem &s = _state->galaxy().systems[size_t(_system)];
    const Colors &c = kColors[_empire];
    drawText(screen, kInfoTitle, upperAscii(word(lex::kSystemInfo, "SYSTEM INFO")), c.label);
    // Its morale's level, in the labels' colour.
    drawText(screen, kMorale, upperAscii(word(lex::kMorale, "MORALE")), c.label);
    size_t level = 0;
    while (level + 1 < std::size(kMoraleFrom) && s.morale >= kMoraleFrom[level + 1])
        ++level;
    drawRight(screen, kMorale, word(kMoraleWords[level].entry, kMoraleWords[level].english), c.label, kFigureMargin);
    // Who lives there, as the strip names them.
    std::string people;
    if (s.residentRace == 1)
        people = word(lex::kHumans, "HUMANS");
    drawText(screen, kPeople, people, c.figure);
    const LineOfWork *lines = p.lines.data();
    const std::string names[] = {word(lex::kCredits, "Credits"),
                                 word(kOutputWords[0].entry, kOutputWords[0].english),
                                 word(kOutputWords[1].entry, kOutputWords[1].english),
                                 word(kOutputWords[2].entry, kOutputWords[2].english),
                                 word(kOutputWords[3].entry, kOutputWords[3].english),
                                 word(kOutputWords[4].entry, kOutputWords[4].english)};
    // Food and energy less what's eaten and used, signed.
    const std::string figures[] = {std::to_string(p.credits),
                                   signedNumber(lines[int(WorkLine::kFood)].output - p.foodEaten),
                                   std::to_string(p.industry),
                                   signedNumber(lines[int(WorkLine::kEnergy)].output - p.energyUsed),
                                   std::to_string(lines[int(WorkLine::kIntelligence)].output),
                                   std::to_string(lines[int(WorkLine::kResearch)].output)};
    for (size_t i = 0; i < std::size(kFigureLines); ++i) {
        drawText(screen, kFigureLines[i], upperAscii(names[i]), c.label);
        drawRight(screen, kFigureLines[i], figures[i], c.figure, kFigureMargin);
    }
}

std::pair<std::string, std::string> SystemScreen::queuedLook(const QueuedBuild &item) const {
    if (item.buildOrder == kBuildTradeGoods)
        return {"tg", word(lex::kTradeGoods, "Trade Goods")};
    if (const BuildingKind *kind = item.buildOrder == 1 ? _buildings.find(item.building) : nullptr)
        return {kind->picture, kind->name};
    // A ship's pictures are its model's, i_ first, with no _ before the size.
    if (const ShipClass *ship = item.buildOrder == 3 ? _ships.find(item.ship) : nullptr)
        return {"i_" + ship->model, ship->name};
    return {};
}

void SystemScreen::drawQueue(Surface &screen) const {
    const SavedSystem &s = _state->galaxy().systems[size_t(_system)];
    const Colors &c = kColors[_empire];
    drawHeading(screen, kQueueTitle, upperAscii(word(lex::kBuildQueue, "BUILD QUEUE")));
    drawText(screen, kModeText, upperAscii(word(lex::kManual, "MANUAL")), c.label);
    if (s.buildOrder == kBuildTradeGoods)
        drawText(screen, kCreditsText, upperAscii(word(lex::kGeneratedCredits, "Generated Credits")), c.figure);
    // A save's queue is never empty: one made by an older Reluva, or
    // without one, shows what systInfo says is built.
    std::vector<QueuedBuild> queue = s.queue;
    if (queue.empty())
        queue.push_back({s.buildOrder, s.building, s.ship});
    const bool ship = queue[0].buildOrder == 3;
    if (const auto [picture, name] = queuedLook(queue[0]); !picture.empty())
        drawPicture(screen, kBuildPicture, picture + (ship ? "120.tga" : ".tga"));
    const Placed *title = find(kQueueTitle);
    const Font *font = title && !title->widget->fonts.empty() ? _assets.font(title->widget->fonts[0].file) : nullptr;
    for (size_t i = 0; i < std::size(kQueueSlots); ++i) {
        const Placed *slot = find(kQueueSlots[i]);
        if (!slot)
            continue;
        auto [picture, name] = i < queue.size() ? queuedLook(queue[i]) : std::pair<std::string, std::string>{};
        const bool item = !picture.empty();
        const bool small = item && queue[i].buildOrder == 3;
        if (item && queue[i].count > 1)
            name = std::to_string(queue[i].count) + " " + name;
        const image::Image *icon = _assets.picture(item ? picture + (small ? "30.tga" : "_30.tga") : "mt_30.tga");
        if (icon)
            blitClipped(screen, *icon, slot->x + kSlotPictureX, slot->y + kSlotPictureY, slot->x, slot->y,
                        slot->widget->w, slot->widget->h);
        if (font)
            font->drawInColor(screen, slot->x + kSlotTextX, slot->y + kSlotTextY,
                              item ? name : word(lex::kEmpty, "empty"), c.blue);
    }
}

int SystemScreen::cellSize(int count) const {
    const Placed *bar = find(kRowSlider);
    const int width = bar ? bar->widget->w : 0;
    for (int size = 0; size + 1 < kWorkLines; ++size)
        if (count * kCellPitches[size] <= width)
            return size;
    return kWorkLines - 1;
}

void SystemScreen::drawCells(Surface &screen, int32_t slider, int size, int count, int on) const {
    const Placed *bar = find(slider);
    const Placed *pictures = find(kRowSlider + size * kRowStep);
    if (!bar || !pictures)
        return;
    // The size's pictures cut short after the cells, the lit ones from the
    // "on" picture: the last of Sol's 31 workers shows two of its three
    // columns, cut at 31 times 4.
    const int pitch = kCellPitches[size];
    const int h = bar->widget->h;
    const int lit = std::min(on, count) * pitch;
    const int all = std::min(count * pitch, bar->widget->w);
    if (const image::Image *img = _assets.picture(role(*pictures->widget, "cell on")))
        blitClipped(screen, *img, bar->x, bar->y, bar->x, bar->y, std::min(lit, all), h);
    if (const image::Image *img = _assets.picture(role(*pictures->widget, "cell off")))
        blitClipped(screen, *img, bar->x, bar->y, bar->x + lit, bar->y, all - lit, h);
}

void SystemScreen::drawProduction(Surface &screen, const SystemProduction &p) const {
    const Colors &c = kColors[_empire];
    drawHeading(screen, kProductionTitle, upperAscii(word(lex::kProductionSummary, "PRODUCTION SUMMARY")));
    int most = 0;
    for (const LineOfWork &line : p.lines)
        most = std::max(most, line.built);
    const int rowsSize = cellSize(most);
    for (int i = 0; i < kWorkLines; ++i) {
        const LineOfWork &line = p.lines[size_t(i)];
        const int32_t step = i * kRowStep;
        const std::string what = word(kOutputWords[i].entry, kOutputWords[i].english);
        if (!line.kind) {
            // "No Industry structures", and no picture, slider or arrows.
            std::string none = word(lex::kNoStructures, "No %s structures");
            if (const size_t at = none.find("%s"); at != std::string::npos)
                none.replace(at, 2, what);
            drawText(screen, kRowText + step, none, kTitleColor);
        }
        drawRight(screen, kRowText + step,
                  upperAscii(word(lex::kOutput, "OUTPUT")) + ": " + std::to_string(line.output) + " " + what, c.blue,
                  kFigureMargin);
        if (!line.kind)
            continue;
        const std::string count =
            std::to_string(line.built) + " " + (line.built == 1 ? line.kind->name : line.kind->plural);
        drawText(screen, kRowText + step, count, c.blue);
        drawPicture(screen, kRowPicture + step, line.kind->picture + "_60.tga");
        drawCells(screen, kRowSlider + step, rowsSize, line.built, line.manned);
    }
    drawText(screen, kPoolText, upperAscii(word(lex::kLaborPool, "LABOR POOL")), c.blue);
    // The workers, those manning no building lit.
    drawCells(screen, kPoolSlider, cellSize(p.workers), p.workers, p.idle);
}

void SystemScreen::drawEnergy(Surface &screen, const SystemProduction &p) const {
    const SavedSystem &s = _state->galaxy().systems[size_t(_system)];
    const Colors &c = kColors[_empire];
    drawHeading(screen, kEnergyTitle, upperAscii(word(lex::kEnergyManagement, "ENERGY MANAGEMENT")));
    drawText(screen, kSpecialText, word(lex::kSpecial, "Special"), c.blue);
    drawText(screen, kDefenseText, word(lex::kDefense, "Defense"), c.blue);
    drawText(screen, kEnergyText, word(lex::kEnergy, "Energy"), c.label);
    // Each building that uses energy, in the save's order, with the energy
    // it uses: in the figures' colour if switched on; if not, its picture
    // at half brightness and its energy red (Sol's scanner). Which buildings go under Special isn't known: here, those
    // not in the defense category.
    int shown[2] = {};
    for (const SavedBuildings &b : s.buildings) {
        const BuildingKind *kind = _buildings.find(b.building);
        if (!kind || kind->energyCost <= 0)
            continue;
        const bool defense = kind->category == kDefenseCategory;
        int &n = shown[defense ? 1 : 0];
        for (int i = 0; i < b.count && n < kEnergyRowLength; ++i, ++n) {
            const int32_t picture = (defense ? kDefensePictures : kSpecialPictures) + n;
            if (i < b.powered) {
                drawPicture(screen, picture, kind->picture + "_30.tga");
            } else if (const Placed *at = find(picture)) {
                if (const image::Image *img = _assets.dimmed(kind->picture + "_30.tga", kSwitchedOffBrightness))
                    blitClipped(screen, *img, at->x, at->y, at->x, at->y, at->widget->w, at->widget->h);
            }
            drawText(screen, (defense ? kDefenseFigures : kSpecialFigures) + n, std::to_string(kind->energyCost),
                     i < b.powered ? c.figure : kSwitchedOff);
        }
    }
    // The energy made, in cells, those left after what's used lit.
    const int made = p.lines[size_t(WorkLine::kEnergy)].output;
    const int cells = made / kEnergyPerCell;
    drawCells(screen, kEnergySlider, cellSize(cells), cells, std::max(0, made - p.energyUsed) / kEnergyPerCell);
}

void SystemScreen::drawName(Surface &screen, int32_t textBox, const std::string &text) const {
    // The box holds two lines; a name on one is on the lower, by the
    // picture (each of Sol's).
    const Placed *box = find(textBox);
    if (!box || box->widget->fonts.empty())
        return;
    const Font *font = _assets.font(box->widget->fonts[0].file);
    if (font && font->measure(text) > box->widget->w) {
        drawText(screen, textBox, text, kColors[_empire].blue, 0);
        return;
    }
    Widget lower = *box->widget;
    lower.h /= 2;
    lower.textH /= 2;
    drawTextAt(screen, lower, box->x, box->y + lower.h, text, kColors[_empire].blue);
}

int SystemScreen::structureCount() const {
    if (!_state || _system < 0)
        return 0;
    int n = 0;
    for (const SavedBuildings &b : _state->galaxy().systems[size_t(_system)].buildings)
        n += b.count > 0 && _buildings.find(b.building);
    return n;
}

void SystemScreen::drawStructures(Surface &screen, const SystemProduction &p) const {
    const SavedSystem &s = _state->galaxy().systems[size_t(_system)];
    const Colors &c = kColors[_empire];
    drawHeading(screen, kStructuresTitle, upperAscii(word(lex::kCurrentStructures, "CURRENT STRUCTURES")));
    const int race = std::clamp(s.controllingRace, 0, 5);
    int n = 0;
    for (const SavedBuildings &b : s.buildings) {
        const BuildingKind *kind = _buildings.find(b.building);
        if (!kind || b.count <= 0)
            continue;
        const int slot = n++ - _firstStructure;
        if (slot < 0 || slot >= int(std::size(kStructureSlots)))
            continue;
        const StructureSlot &at = kStructureSlots[slot];
        drawName(screen, at.name, upperAscii(b.count == 1 ? kind->name : std::to_string(b.count) + " " + kind->plural));
        drawPicture(screen, at.picture, kind->picture + "_60.tga");
        // All of them, manned or not, with the planets' bonuses but not
        // the 4% the Production tab adds: Sol's 10 farms +345, its 15
        // replicators +225. A wording without a figure keeps its space: " BUILDS SHIPS".
        int made = b.count * kind->output[size_t(race)];
        if (kind->outputType == kFoodOutput)
            made = withBonus(made, p.foodBonus);
        else if (kind->outputType == kEnergyOutput)
            made = withBonus(made, p.energyBonus);
        std::string what = _buildings.benefit(kind->outputType);
        if (made != 0)
            what = signedNumber(made) + what;
        drawText(screen, at.output, upperAscii(what), c.blue);
    }
}

void SystemScreen::drawBuildList(Surface &screen, const SystemProduction &p) const {
    const Placed *list = find(kBuildList);
    if (!list || list->widget->fonts.empty())
        return;
    const bool ships = _tab == Tab::kShipbuilding;
    drawHeading(screen, kBuildTitle,
                upperAscii(ships ? word(lex::kShipList, "SHIP LIST") : word(lex::kBuildList, "BUILD LIST")));
    // A row of the list: its text and, if it has them, its turns.
    Widget row = *list->widget;
    row.h = kListRow;
    row.textX = 0;
    row.textY = 0;
    row.textW = row.w;
    row.textH = kListRow;
    auto drawRow = [&](int i, const std::string &text, const std::string &turns, Color color, Color turnsColor) {
        const int y = list->y + i * kListRow;
        drawTextAt(screen, row, list->x + kListTextX, y, text, color);
        drawTextAt(screen, row, list->x + kListTurnsX, y, turns, turnsColor);
    };
    // The headings, "TURNS" in the rows' colour.
    drawRow(0, upperAscii(ships ? word(lex::kShips, "Ships") : word(lex::kStructures, "STRUCTURES")),
            upperAscii(word(lex::kTurns, "TURNS")), kTitleColor, kRowColor);
    for (int i = 0; i < listRows() && _firstChoice + i < int(_choices.size()); ++i) {
        const BuildChoice &c = _choices[size_t(_firstChoice + i)];
        const Color color = _firstChoice + i == _chosen ? kTitleColor : kRowColor;
        std::string name;
        if (c.ship) {
            name = c.ship->name;
        } else if (c.upgrading) {
            name = withArguments(word(lex::kUpgradeTo, "Upgrade to %s"), {{"%s", c.building->name}});
        } else {
            name = c.building->name;
        }
        drawRow(i + 1, name, std::to_string(buildTurns(c.cost, p.industry)), color, color);
    }
    if (_chosen < int(_choices.size()))
        drawChoice(screen, _choices[size_t(_chosen)]);
}

int SystemScreen::drawDetail(Surface &screen, int line, const std::string &label, const std::string &figure,
                             Color color) const {
    const Placed *box = find(kBuildDetails);
    if (!box || box->widget->fonts.empty())
        return line;
    const Font *font = _assets.font(box->widget->fonts[0].file);
    if (!font)
        return line;
    Widget row = *box->widget;
    row.h = kDetailLine;
    row.textX = 0;
    row.textY = 0;
    row.textW = row.w;
    row.textH = kDetailLine;
    // A label too long for a line wraps onto the next (Xerxes' upgrade).
    for (const std::string &part : font->wrap(label, row.w)) {
        drawTextAt(screen, row, box->x, box->y + line++ * kDetailLine, part, color);
    }
    if (!figure.empty())
        drawTextAt(screen, row, box->x + row.w - kFigureMargin - font->measure(figure),
                   box->y + (line - 1) * kDetailLine, figure, kColors[_empire].figure);
    return line;
}

void SystemScreen::drawChoice(Surface &screen, const BuildChoice &c) const {
    const Colors &colors = kColors[_empire];
    const std::string buildCost = word(lex::kIndustryBuildCost, "Industry Build Cost");
    // Its picture's background, the colour in its corner, shows the panel's
    // stars (the farm's dark grey, the colony ship's black).
    const std::string picture = c.ship       ? "i_" + c.ship->model + "170.tga"
                                : c.building ? c.building->picture + "170.tga"
                                             : "";
    const Placed *box = find(kBuildPictureBox);
    if (const image::Image *img = box && !picture.empty() ? _assets.cornerKeyed(picture) : nullptr)
        blitClipped(screen, *img, box->x, box->y, box->x, box->y, box->widget->w, box->widget->h);
    if (const Placed *frame = find(kPictureFrame))
        drawPicture(screen, kPictureFrame, role(*frame->widget, "background"));
    if (c.ship) {
        drawShip(screen, *c.ship);
        return;
    }
    if (!c.building)
        return;
    const std::string peopleCost = word(lex::kPopulationMaintenanceCost, "Population Maintenance Cost");
    const int race = std::clamp(_state->galaxy().systems[size_t(_system)].controllingRace, 0, 5);
    const std::string benefit = _buildings.benefit(c.building->outputType);
    int line = 0;
    if (c.upgrading) {
        // An upgrade's details are in the title's colour (Xerxes' farms).
        const BuildingKind &from = *c.upgrading;
        const BuildingKind &to = *c.building;
        line = drawDetail(screen, line,
                          withArguments(word(lex::kUpgradeCount, "Upgrade %d1 %2 to %3"),
                                        {{"%d1", std::to_string(c.count)},
                                         {"%2", c.count == 1 ? from.name : from.plural},
                                         {"%3", c.count == 1 ? to.name : to.plural}}),
                          {}, kTitleColor);
        // The figures stand a space further from the wording, which starts
        // with its own: "+10  Food".
        const int before = from.output[size_t(race)];
        const int after = to.output[size_t(race)];
        line = drawDetail(screen, line, word(lex::kTotalIncrease, "Total Increase"),
                          signedNumber(c.count * (after - before)) + " " + benefit, kTitleColor);
        line = drawDetail(screen, line, word(lex::kUnitIncrease, "Unit Increase"),
                          std::to_string(before) + " to " + std::to_string(after) + " " + benefit, kTitleColor);
        line = drawDetail(screen, line, peopleCost, std::to_string(c.count * to.populationCost), kTitleColor);
        drawDetail(screen, line, buildCost, std::to_string(c.cost), kTitleColor);
        return;
    }
    line = drawDetail(screen, line, c.building->name, {}, colors.label);
    line = drawDetail(screen, line, signedNumber(c.building->output[size_t(race)]) + benefit, {}, colors.label);
    line = drawDetail(screen, line, buildCost, std::to_string(c.cost), colors.label);
    drawDetail(screen, line, peopleCost, std::to_string(c.building->populationCost), colors.label);
}

void SystemScreen::drawShip(Surface &screen, const ShipClass &ship) const {
    const Color color = kColors[_empire].label;
    int line = drawDetail(
        screen, 0, withArguments(word(lex::kShipClass, "%s1 Class %2"), {{"%s1", ship.className}, {"%2", ship.name}}),
        {}, color);
    const size_t role = size_t(ship.role);
    if (role < std::size(kRoleWords) && kRoleWords[role].english)
        line = drawDetail(screen, line, word(kRoleWords[role].entry, kRoleWords[role].english), {}, color);
    line = drawDetail(screen, line, word(lex::kIndustryBuildCost, "Industry Build Cost"),
                      std::to_string(ship.buildCost), color);
    line = drawDetail(screen, line, word(lex::kHitPointsShields, "Hit Points / Shields"),
                      std::to_string(ship.hitPoints) + " / " + std::to_string(ship.shields), color);
    // A colony ship's "No beam weapons" and "No torpedoes" are all that's
    // been seen; the figures of a ship that has them are Reluva's own.
    line = ship.beams ? drawDetail(screen, line, "Beam Weapons",
                                   std::to_string(ship.beams) + " x " + std::to_string(ship.beamDamage), color)
                      : drawDetail(screen, line, word(lex::kNoBeamWeapons, "No beam weapons"), {}, color);
    line = ship.torpedoes
               ? drawDetail(screen, line, "Torpedoes",
                            std::to_string(ship.torpedoes) + " x " + std::to_string(ship.torpedoDamage), color)
               : drawDetail(screen, line, word(lex::kNoTorpedoes, "No torpedoes"), {}, color);
    const OutputWord ranges[] = {{lex::kShort, "Short"}, {lex::kMedium, "Medium"}, {lex::kLong, "Long"}};
    const OutputWord &range = ranges[size_t(std::clamp(ship.range, 0, 2))];
    line = drawDetail(screen, line, word(lex::kGalRange, "Gal. Range") + "/" + word(lex::kGalSpeed, "Gal. Speed"),
                      word(range.entry, range.english) + "/" + std::to_string(ship.speed), color);
    drawDetail(screen, line, word(lex::kMaintenanceCost, "Maintenance Cost"), std::to_string(ship.maintenance), color);
}

} // namespace reluva::botf
