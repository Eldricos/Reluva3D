// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/ui/system_screen.h"

#include "engines/botf/formats/lexicon.h"

#include <algorithm>
#include <iterator>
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
constexpr int kTradeGoods = 5;   // a system's build order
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

std::string role(const Widget &w, const char *which) {
    for (const auto &[r, file] : w.pictures)
        if (r == which)
            return file;
    return {};
}

std::string signedNumber(int n) {
    return (n >= 0 ? "+" : "") + std::to_string(n);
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
    showPanel(_production, true);
    std::vector<uint8_t> data;
    if (_assets.archive().read("edifice.bst", data) || _buildings.load(data))
        _buildings = {};
    if (_assets.archive().read("planboni.bin", data) || _bonuses.load(data))
        _bonuses = {};
    return Error::success();
}

void SystemScreen::open(const GameState &state, int system) {
    _state = &state;
    _system = system;
    _tab = Tab::kProduction;
    // A row without buildings has no arrows (Xerxes' screenshot).
    const SystemProduction p = systemProduction(state.data(), system, _buildings, _bonuses);
    for (int i = 0; i < kWorkLines; ++i)
        for (const int32_t id : {kRowLess + i * kRowStep, kRowMore + i * kRowStep}) {
            if (p.lines[size_t(i)].kind)
                _hidden.erase(id);
            else
                _hidden.insert(id);
        }
    // Buttons that can't be used (dimmed on the screenshots): Systems with
    // one system to show, Buy while building trade goods, which can't be
    // bought, and Shipbuilding without a building that builds ships (" Builds
    // Ships", Xerxes').
    _disabled.clear();
    const SavedSystem &shown = state.galaxy().systems[size_t(system)];
    int held = 0;
    for (const SavedSystem &other : state.galaxy().systems)
        held += other.controllingRace == shown.controllingRace;
    if (held <= 1)
        _disabled.insert(kSystemsButton);
    if (shown.buildOrder == kTradeGoods)
        _disabled.insert(kBuyButton);
    bool shipyard = false;
    for (const SavedBuildings &b : shown.buildings)
        if (const BuildingKind *kind = _buildings.find(b.building))
            shipyard = shipyard || (kind->outputType == kBuildsShips && b.count > 0);
    if (!shipyard)
        _disabled.insert(int32_t(Tab::kShipbuilding));
}

bool SystemScreen::handle(const Event &e) {
    trackPointer(e);
    if (e.type == EventType::kMouseMove || e.type == EventType::kMouseDown)
        setPulsing(0);
    return e.type == EventType::kMouseDown;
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
    drawProduction(screen, p);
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

void SystemScreen::drawQueue(Surface &screen) const {
    const SavedSystem &s = _state->galaxy().systems[size_t(_system)];
    const Colors &c = kColors[_empire];
    drawHeading(screen, kQueueTitle, upperAscii(word(lex::kBuildQueue, "BUILD QUEUE")));
    drawText(screen, kModeText, upperAscii(word(lex::kManual, "MANUAL")), c.label);
    // What it's building first: trade goods, or a building; a ship's
    // pictures aren't worked out yet.
    std::string picture;
    std::string name;
    if (s.buildOrder == kTradeGoods) {
        picture = "tg";
        name = word(lex::kTradeGoods, "Trade Goods");
        drawText(screen, kCreditsText, upperAscii(word(lex::kGeneratedCredits, "Generated Credits")), c.figure);
    } else if (const BuildingKind *kind = s.buildOrder == 1 ? _buildings.find(s.building) : nullptr) {
        picture = kind->picture;
        name = kind->name;
    }
    if (!picture.empty())
        drawPicture(screen, kBuildPicture, picture + ".tga");
    const Font *font = nullptr;
    for (size_t i = 0; i < std::size(kQueueSlots); ++i) {
        const Placed *slot = find(kQueueSlots[i]);
        if (!slot)
            continue;
        const bool item = i == 0 && !picture.empty();
        const image::Image *icon = _assets.picture(item ? picture + "_30.tga" : "mt_30.tga");
        if (icon)
            blitClipped(screen, *icon, slot->x + kSlotPictureX, slot->y + kSlotPictureY, slot->x, slot->y,
                        slot->widget->w, slot->widget->h);
        if (!font)
            font =
                _assets.font(find(kQueueTitle)->widget->fonts.empty() ? "" : find(kQueueTitle)->widget->fonts[0].file);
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

} // namespace reluva::botf
