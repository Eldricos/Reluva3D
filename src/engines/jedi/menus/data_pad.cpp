// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/menus/data_pad.h"

#include "engines/jedi/formats/archives.h"
#include "engines/jedi/game/read_file.h"

#include <algorithm>
#include <array>
#include <string>

namespace reluva::jedi {

namespace {

constexpr const char *kArchive = "dfbrief.lfd";

// The buttons after the pages' own, which come first.
constexpr int kExit = 5;
constexpr int kUp = 6;
constexpr int kRight = 7;
constexpr int kDown = 8;
constexpr int kLeft = 9;
constexpr int kZoomOut = 10;
constexpr int kZoomIn = 11;
constexpr int kLayerUp = 12;
constexpr int kLayerDown = 13;
constexpr int kButtons = 14;

// More of its pictures: each button has two after these, down and up.
constexpr size_t kGlass = 1; // drawn over what a page shows
constexpr size_t kFirstButton = 2;
constexpr size_t kSecretsLabel = 30;
constexpr size_t kSecretsPlace = 31;

// What a page may draw on (0xf9048).
constexpr Area kPlace{15, 12, 305, 168};
constexpr uint8_t kMapGround = 0x4f;
// The middle of the layer's number, on the map.
constexpr int kLayerX = 0x105;
constexpr int kLayerY = 0x73;

constexpr uint8_t kSecretsEdge = 0x5b;
constexpr uint8_t kSecretsColor = 0x13;

constexpr int kLine = 12;
constexpr int kPage = 120;

// In the pictures' order (0x2f880, 0x2f940).
constexpr std::array kWeaponsShown{Thing::kPistol,   Thing::kRifle,           Thing::kDetonators,
                                   Thing::kRepeater, Thing::kFusionCutter,    Thing::kMines,
                                   Thing::kMortar,   Thing::kConcussionRifle, Thing::kCannon};
constexpr std::array kItemsShown{Thing::kRedKey,
                                 Thing::kYellowKey,
                                 Thing::kBlueKey,
                                 Thing::kGoggles,
                                 Thing::kCleats,
                                 Thing::kMask,
                                 Thing::kPlans,
                                 Thing::kPhrik,
                                 Thing::kDataTape,
                                 Thing::kNava,
                                 Thing::kDarkTrooperWeapon,
                                 Thing::kUnknown};

/** Writes with one of the game's own fonts, centred on a place. */
void writeCentered(Surface &on, const Font &font, std::string_view text, int x, int y) {
    int width = 0;
    for (const char c : text)
        if (const Font::Glyph *glyph = font.find(c))
            width += glyph->w + font.gap;
    x -= width / 2;
    for (const char c : text) {
        const Font::Glyph *glyph = font.find(c);
        if (!glyph)
            continue;
        for (int row = 0; row < font.height && y + row < on.h; ++row)
            for (int column = 0; column < glyph->w && x + column < on.w; ++column)
                if (const uint8_t pixel = glyph->pixels[size_t(row) * size_t(glyph->w) + size_t(column)])
                    on.row(y + row)[x + column] = pixel;
        x += glyph->w + font.gap;
    }
}

} // namespace

// 0x936e0
void DataPadPictures::open(const GameFiles &files, const std::string &level) {
    *this = {};
    readFile(files, level + ".GOL", parseGoals, goalList);
    readFile(files, "map-nums.fnt", parseFont, numbers);
    LfdArchive archive;
    const auto *path = files.findLfd(kArchive);
    if (!path || archive.open(*path))
        return;
    const auto read = [&archive](const std::string &name, auto parse, auto &out) {
        std::vector<uint8_t> data;
        if (archive.read(name, data) || parse(data, out))
            out = {};
    };
    read("guns.ANIM", parseAnimation, weapons);
    read("items.ANIM", parseAnimation, items);
    read(level + ".ANIM", parseAnimation, goals);
    read(level + ".DELT", parseDelta, briefing);
}

DataPad::DataPad(MenuScreen &screen, const DataPadPictures &pictures, const Mission &mission, Automap &map)
    : Menu(screen, MenuPictures::kDataPad, nullptr), _shown(pictures), _mission(mission), _map(map) {
    for (int i = 0; i < kButtons; ++i) {
        const size_t picture = kFirstButton + size_t(i) * 2;
        _buttons.push_back({.number = i, .up = picture + 1, .down = picture, .scrolls = i >= kUp});
    }
    const int unseen = _shown.briefing.bottom - _shown.briefing.top + 1 - (kPlace.bottom - kPlace.top);
    _mostScrolled = std::max(unseen + kLine - unseen % kLine, 0);
    _map.goTo(_mission);
    turnTo(kMap);
}

// 0x93e5b
void DataPad::turnTo(Page page) {
    _page = page;
    for (int i = kUp; i < kButtons; ++i)
        button(i).shown = page == kMap || (page == kBriefing && (i == kUp || i == kDown));
}

bool DataPad::looksDown(const MenuButton &button) const {
    return Menu::looksDown(button) || button.number == _page;
}

// 0x93930
void DataPad::act(int button) {
    if (button != _lastKeyed)
        _lastKeyed = -1;
    if (button < kPages)
        turnTo(Page(button));
    else if (button == kExit)
        end(1);
    else if (_page == kMap)
        moveMap(button);
    else
        scroll(button == kUp ? -kLine : kLine);
}

void DataPad::moveMap(int button) {
    switch (button) {
    case kUp:
        return _map.shift(0, 1);
    case kDown:
        return _map.shift(0, -1);
    case kLeft:
        return _map.shift(-1, 0);
    case kRight:
        return _map.shift(1, 0);
    case kZoomOut:
    case kZoomIn:
        return _map.zoom(button == kZoomIn);
    default:
        _map.changeLayer(button == kLayerUp ? 1 : -1);
        return;
    }
}

void DataPad::scroll(int by) {
    _scrolled = std::clamp(_scrolled + by, 0, _mostScrolled);
}

int DataPad::buttonFor(uint32_t key) const {
    if (key == key::kEscape || key == key::kF1)
        return kExit;
    if (_page != kMap && _page != kBriefing)
        return -1;
    if (key == key::kUp || key == key::kDown)
        return key == key::kUp ? kUp : kDown;
    if (_page != kMap)
        return -1;
    switch (key) {
    case key::kLeft:
        return kLeft;
    case key::kRight:
        return kRight;
    case '=':
    case key::kKpPlus:
        return kZoomIn;
    case '-':
    case key::kKpMinus:
        return kZoomOut;
    case ']':
        return kLayerUp;
    case '[':
        return kLayerDown;
    default:
        return -1;
    }
}

// 0x93b77
bool DataPad::pressKey(uint32_t key, uint16_t mods) {
    _lastKeyed = -1;
    if (key == key::kSpace)
        pressBriefly(button((int(_page) + (mods & keymod::kShift ? kPages - 1 : 1)) % kPages));
    else if (key == key::kTab && (mods & keymod::kAlt) && _page == kMap)
        _map.toggleLayers();
    else if ((key == key::kPageUp || key == key::kPageDown) && _page == kBriefing)
        scroll(key == key::kPageUp ? -kPage : kPage);
    else if (const int number = buttonFor(key); number >= 0) {
        _lastKeyed = number;
        pressBriefly(button(number));
    }
    return true;
}

void DataPad::draw(Canvas &canvas) const {
    canvas.draw(pictures().front());
    switch (_page) {
    case kMap:
        drawMap(canvas);
        break;
    case kWeapons:
        drawWeapons(canvas);
        break;
    case kItems:
        drawItems(canvas);
        break;
    case kGoals:
        drawGoals(canvas);
        break;
    default:
        drawBriefing(canvas);
        break;
    }
    canvas.draw(pictures()[kGlass]);
    // The original draws a button that comes up over the one that was down, which shows through.
    for (const MenuButton &b : _buttons)
        if (b.number == _lastKeyed && b.shown)
            canvas.draw(pictures()[b.down]);
    drawButtons(canvas);
}

// 0x1bff7
void DataPad::drawMap(Canvas &canvas) const {
    Surface map;
    map.create(kPlace.right - kPlace.left, kPlace.bottom - kPlace.top, PixelFormat::kCLUT8);
    std::ranges::fill(map.pixels, kMapGround);
    _map.drawAlone(_mission, map);
    std::string layer = std::to_string(_map.layer());
    std::ranges::replace(layer, '-', ':'); // which is how the font has it
    writeCentered(map, _shown.numbers, layer, kLayerX, kLayerY);
    canvas.put(kPlace.left, kPlace.top, map.pixels, map.w);
}

void DataPad::drawWeapons(Canvas &canvas) const {
    const Belongings &has = _mission.state().carried;
    for (size_t i = 0; i < std::min(kWeaponsShown.size(), _shown.weapons.size()); ++i) {
        const Thing weapon = kWeaponsShown[i];
        const bool isThere = weapon == Thing::kDetonators ? has.count(Supply::kDetonators) > 0
                             : weapon == Thing::kMines    ? has.count(Supply::kMines) > 0
                                                          : has.has(weapon);
        if (isThere)
            canvas.draw(_shown.weapons[i]);
    }
}

void DataPad::drawItems(Canvas &canvas) const {
    const Belongings &has = _mission.state().carried;
    for (size_t i = 0; i < _shown.items.size(); ++i) {
        const size_t thing =
            i < kItemsShown.size() ? size_t(kItemsShown[i]) : size_t(Thing::kFirstCode) + i - kItemsShown.size();
        if (thing < size_t(Thing::kCount) && has.has(Thing(thing)))
            canvas.draw(_shown.items[i]);
    }
}

// 0x941e3
void DataPad::drawGoals(Canvas &canvas) const {
    if (_shown.goals.empty())
        return;
    canvas.draw(_shown.goals.front());
    const MissionState &state = _mission.state();
    for (size_t i = 1; i < _shown.goals.size(); ++i) {
        const bool isMet = std::ranges::any_of(_shown.goalList, [&](const Goal &goal) {
            const auto &met = goal.isItem ? state.itemGoals : state.triggerGoals;
            return size_t(goal.number) + 1 == i && goal.value >= 0 && size_t(goal.value) < met.size() &&
                   met[size_t(goal.value)];
        });
        if (isMet)
            canvas.draw(_shown.goals[i]);
    }
    canvas.draw(pictures()[kSecretsLabel]);
    const std::string text = std::to_string(state.secretsPercent()) + '%';
    const Delta &place = pictures()[kSecretsPlace];
    canvas.write(place.left + 1, place.top, text, kSecretsEdge);
    canvas.write(place.left, place.top + 1, text, kSecretsEdge);
    canvas.write(place.left, place.top, text, kSecretsColor);
}

// 0x94074
void DataPad::drawBriefing(Canvas &canvas) const {
    const Delta &text = _shown.briefing;
    // In the middle across.
    const int x = kPlace.left + (kPlace.right - kPlace.left - (text.right - text.left)) / 2 - text.left;
    Canvas whole = canvas;
    whole.draw(text, x, kPlace.top - text.top - _scrolled);
    canvas.copy(whole, kPlace);
}

} // namespace reluva::jedi
