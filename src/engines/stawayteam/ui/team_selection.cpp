// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/ui/team_selection.h"
#include "engines/stawayteam/ui/blend.h"

#include "engines/stawayteam/formats/binary_object.h"
#include "engines/stawayteam/formats/rds_script.h"
#include "engines/stawayteam/ui/animation.h"
#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/main_menu.h"
#include "engines/stawayteam/ui/widgets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace reluva::stawayteam {

namespace {

const char *const kExitQuestion = "Are you sure you want to quit the game and exit to the main menu?"; // 0x63a9e0
const char *const kEmptyTeam = "Select at least one team member before continuing.";                   // 0x64ae70
const char *const kMissingItems = "The selected team is missing one or more required items.  Click on a RED "
                                  "required item to cycle through the team members with that item.";   // 0x64aea4
const char *const kRequired = "%s is a required team member for this mission, and cannot be removed."; // 0x64ae28
const char *const kDoubleClick = " (Double-Click for description)";                                    // 0x64af38
const char *const kNone = "NONE";                                                                      // 0x64af30
const char *const kNeeded = "NEEDED";                                                                  // 0x64b08c
const char *const kOk = "OK";                                                                          // 0x635fb4
const char *const kRequiredTitle = "Required Items for Mission";                                       // 0x64b094
const char *const kRecommendedTitle = "Recommended Items";                                             // 0x64b078
const char *const kBeep = "Interface/Generic Beep.wav";                                                // 0x64b0b0
// The description window's typing, the typewriter's own speed (0x568d68),
// in characters a second.
constexpr float kDescriptionSpeed = 90.0f;
// A message's time on the screen: the 50 seconds the program sets
// (0x5ebc1f), counted by the windows' frame time (0x5e9f2a).
constexpr uint64_t kMessageMs = 50000;
// An attribute's value that fills its bar: every attribute's most
// (0x5e5830).
constexpr int kAttributeMax = 100;

// The screen's buttons, in ButtonGroup order: Rules.txt's key and the
// pictures' name (0x5ea31e...).
struct ButtonSpec {
    const char *key;
    const char *picture;
    bool rightAligned;
};
constexpr std::array<ButtonSpec, 7> kButtons = {{{"ExitButton", "Exit", false},
                                                 {"BriefingButton", "Briefing", false},
                                                 {"ContinueButton", "Continue", true},
                                                 {"AddMemberButton", "Add Member", false},
                                                 {"RemoveMemberButton", "Remove Member", false},
                                                 {"InventoryButton", "Inventory", false},
                                                 {"CharacterInfoButton", "Character", false}}};
enum ButtonIndex : int { kExit, kBriefing, kStart, kAdd, kRemove, kInventory, kOfficers };

} // namespace

TeamSelectionScreen::TeamSelectionScreen(const Archive &data, const TextObject &rules, const Mission &mission,
                                         std::vector<TeamMember> roster)
    : _data(data), _rules(rules), _def(menuDefinition(rules, "Team Selection")), _mission(mission),
      _roster(std::move(roster)), _background(screenPicture(data, "Team Selection/Background")) {
    _pictures.resize(_roster.size());
    _fields = loadFields(data);
    // The menu's font (Rules.txt's Menu Font), and the red for what's missing.
    (void)_font.load(data, "Trek Small");
    (void)_redFont.load(data, "Trek Small Red");
    (void)_goldFont.load(data, "Trek Small Gold");
    _texts = readStaticTexts(data, _def);

    _buttonFonts.resize(kButtons.size());
    for (size_t i = 0; i < kButtons.size(); ++i) {
        const std::string key = kButtons[i].key;
        int x = 0;
        int y = 0;
        readPoint(_def, key + " Pos", x, y);
        Button button(data, "Team Selection", kButtons[i].picture, x, y);
        int textX = 0;
        int textY = 0;
        readPoint(_def, key + " Text Pos", textX, textY);
        (void)_buttonFonts[i].load(data, readText(_def, key + " Font"));
        button.setLabel(readText(_def, key + " Text"), &_buttonFonts[i], textX, textY);
        // START MISSION's label is on its right (0x5eac5d).
        if (kButtons[i].rightAligned)
            button.alignLabelRight();
        button.setSound(gameSound(data, readText(_def, key + " Press Sound")));
        _buttons.add(std::move(button));
    }
    _buttons.button(kOfficers).setChecked(true);

    _characterBackground = screenPicture(data, "Team Selection/Character Background");
    _inventoryBackground = screenPicture(data, "Team Selection/Inventory Background");
    _portraitBackground = screenPicture(data, "Team Selection/Portrait Background");
    _attributeBar = screenPicture(data, "Team Selection/Attribute Bar");
    _rosterBackground = screenPicture(data, "Roster Window/Team Roster Background");
    _iconBackground = screenPicture(data, "Roster Window/Icon Background");
    _iconSelected = screenPicture(data, "Roster Window/Icon Select Background");

    // The roster's field tabs, Class Button Spacing apart (0x54f429).
    int fx = 0;
    int fy = 0;
    readPoint(_def, "ClassButton Pos", fx, fy);
    const int spacing = _def ? int(_def->integer("Class Button Spacing").value_or(0)) : 0;
    for (size_t i = 0; i < _fields.size(); ++i) {
        Button tab(data, "Roster Window", _fields[i], fx + int(i) * spacing, fy);
        tab.setSound(gameSound(data, "Interface/Roster Window/" + _fields[i] + " Tab.wav"));
        tab.setChecked(i == 0);
        _fieldButtons.add(std::move(tab));
    }
    int rx = 0;
    int ry = 0;
    readPoint(_def, "RosterDisplay Pos", rx, ry);
    _fieldButtons.setOrigin(rx, ry);

    // The transporter: its background's sequence, places and texts
    // (Transporter Backgrounds/<name>.txt), and the selection's marker
    // (Interface/Selection, 0x5e6c73).
    std::vector<uint8_t> bytes;
    TextObject background;
    if (!data.read("Transporter Backgrounds/" + _mission.transporterBackground + ".txt", bytes) &&
        !readTextObject(std::string(bytes.begin(), bytes.end()), background)) {
        (void)_transporter.load(data, readText(&background, "Background Sequence"));
        if (const TextObject *places = background.object("Position"))
            for (const TextField *item : places->items()) {
                const size_t comma = item->value.find(',');
                _places.emplace_back(std::atoi(item->value.c_str()),
                                     comma == std::string::npos ? 0 : std::atoi(item->value.c_str() + comma + 1));
            }
        _transporterTexts = readStaticTexts(data, &background);
        _transporterNumbers = readRandomNumbers(data, &background, 1);
    }
    (void)_marker.load(data, "Interface/Selection", "Idle");

    // The inventory's items and the frames of its icons (0x5ea65b), and
    // the description window (0x5e8d60).
    _items = loadItems(data);
    _itemTypes = loadItemTypes(data);
    _itemFrame = screenPicture(data, "Roster Window/Item Frame");
    _descriptionBackground = screenPicture(data, "Team Selection/Inventory Description Background");
    _descriptionIconBackground = screenPicture(data, "Team Selection/Inventory Description Icon Background");
    {
        const std::string key = "InventoryDescriptionExitButton";
        int x = 0;
        int y = 0;
        int textX = 0;
        int textY = 0;
        readPoint(_def, key + " Pos", x, y);
        readPoint(_def, key + " Text Pos", textX, textY);
        Button done(data, "Team Selection", "Inventory Done", x, y);
        (void)_descriptionButtonFont.load(data, readText(_def, key + " Font"));
        done.setLabel(readText(_def, key + " Text"), &_descriptionButtonFont, textX, textY);
        done.setSound(gameSound(data, readText(_def, key + " Press Sound")));
        _descriptionButtons.add(std::move(done));
        _descriptionButtons.setOrigin((_background.w - _descriptionBackground.w) / 2,
                                      (_background.h - _descriptionBackground.h) / 2);
    }
    _beep = gameSound(data, kBeep);

    // The team to start with: who the mission says (0x5ea2f0).
    for (const std::string &id : _mission.whoShouldStart)
        for (size_t i = 0; i < _roster.size(); ++i)
            if (_roster[i].id == id && int(_team.size()) < _mission.maxMembers)
                _team.push_back(i);
    updateButtons();
}

TeamSelectionScreen::~TeamSelectionScreen() = default;

TeamSelectionScreen::Pictures &TeamSelectionScreen::pictures(size_t member) {
    Pictures &p = _pictures[member];
    if (!p.loaded) {
        p.loaded = true;
        const TeamMember &m = _roster[member];
        p.portrait = cachePicture(_data, "Character/Character Portraits/" + m.portrait);
        p.icon = cachePicture(_data, "Character/Character Icons/" + m.headIcon);
        (void)p.figure.load(_data, "Characters/" + m.name());
        (void)p.body.load(_data, m.bodyModel, "");
    }
    return p;
}

std::vector<size_t> TeamSelectionScreen::rosterShown() const {
    std::vector<size_t> out;
    if (_field >= _fields.size())
        return out;
    for (size_t i = 0; i < _roster.size(); ++i)
        if (_roster[i].available && _roster[i].field == _fields[_field] &&
            std::find(_team.begin(), _team.end(), i) == _team.end())
            out.push_back(i);
    return out;
}

bool TeamSelectionScreen::required(size_t member) const {
    return std::find(_mission.whoShouldStart.begin(), _mission.whoShouldStart.end(), _roster[member].id) !=
           _mission.whoShouldStart.end();
}

void TeamSelectionScreen::showMessage(const std::string &text, uint64_t now) {
    _message = text;
    _messageUntil = now + kMessageMs;
}

bool TeamSelectionScreen::addMember(size_t member) {
    if (member >= _roster.size() || int(_team.size()) >= _mission.maxMembers ||
        std::find(_team.begin(), _team.end(), member) != _team.end())
        return false;
    _team.push_back(member);
    return true;
}

bool TeamSelectionScreen::removeAt(int place, uint64_t now) {
    if (place < 0 || place >= int(_team.size()))
        return false;
    const size_t member = _team[size_t(place)];
    if (required(member)) {
        char text[256];
        std::snprintf(text, sizeof text, kRequired, _roster[member].name().c_str());
        showMessage(text, now);
        return false;
    }
    _team.erase(_team.begin() + place);
    return true;
}

void TeamSelectionScreen::followHost(std::function<void(size_t member, bool add)> ask) {
    _ask = std::move(ask);
    updateButtons();
}

void TeamSelectionScreen::setTeam(std::vector<size_t> team) {
    std::erase_if(team, [&](size_t m) { return m >= _roster.size(); });
    if (team == _team)
        return;
    _team = std::move(team);
    if (_placeChosen >= int(_team.size()))
        _placeChosen = -1;
    updateButtons();
}

bool TeamSelectionScreen::request(size_t member, bool add, uint64_t now) {
    if (add) {
        const bool done = addMember(member);
        updateButtons();
        return done;
    }
    const auto it = std::find(_team.begin(), _team.end(), member);
    const bool done = it != _team.end() && removeAt(int(it - _team.begin()), now);
    if (done && _placeChosen >= int(_team.size()))
        _placeChosen = -1;
    updateButtons();
    return done;
}

void TeamSelectionScreen::updateButtons() {
    const bool chosenFree =
        _rosterChosen >= 0 && std::find(_team.begin(), _team.end(), size_t(_rosterChosen)) == _team.end();
    _buttons.button(kAdd).setEnabled(chosenFree && int(_team.size()) < _mission.maxMembers);
    _buttons.button(kRemove).setEnabled(_placeChosen >= 0 && _placeChosen < int(_team.size()));
    _buttons.button(kStart).setEnabled(!_ask);
}

int TeamSelectionScreen::rosterAt(int x, int y) const {
    int rx = 0;
    int ry = 0;
    int ix = 0;
    int iy = 0;
    int ox = 0;
    int oy = 0;
    readPoint(_def, "RosterDisplay Pos", rx, ry);
    readPoint(_def, "RosterIcon Pos", ix, iy);
    readPoint(_def, "RosterIconOffset Pos", ox, oy);
    const int step = _def ? int(_def->integer("Roster Icon Y Spacing").value_or(0)) : 0;
    const int perRow = std::max(1, _def ? int(_def->integer("Roster Icon Width").value_or(1)) : 1);
    const auto shown = rosterShown();
    for (size_t i = 0; i < shown.size(); ++i) {
        const int cx = rx + ix + ox + int(i) % perRow * step;
        const int cy = ry + iy + oy + int(i) / perRow * step;
        if (x >= cx && y >= cy && x < cx + _iconBackground.w && y < cy + _iconBackground.h)
            return int(shown[i]);
    }
    return -1;
}

int TeamSelectionScreen::figureFrame(int k, uint64_t now) {
    // At the head's rate plus 2k / n less 0.1 a second for the kth of n, so
    // they don't move as one (0x5e7870), by the screen's own clock, from 0
    // as it's made and moved on as it's updated (0x5e6c65, 0x5e6e70).
    if (!_openedAt)
        _openedAt = now;
    const Pictures &p = pictures(_team[size_t(k)]);
    const Animation &rate = p.figure.perDirection() > 0 ? p.figure : p.body;
    const int count = rate.perDirection();
    if (count <= 0)
        return -1;
    const double speed = double(rate.fps) + 2.0 * k / double(_team.size()) - 0.1;
    return int(std::lrint(speed * double(now - _openedAt) / 1000.0) % count);
}

int TeamSelectionScreen::placeAt(int x, int y, uint64_t now) {
    int tx = 0;
    int ty = 0;
    int mx = 0;
    int my = 0;
    readPoint(_def, "TeamDisplay Pos", tx, ty);
    readPoint(_def, "TeamSelectionMemberOffset Pos", mx, my);
    // An officer on the team answers where their figure's body or head, as
    // it's drawn now, meets the point by the frame's own test (0x5e71b0,
    // its slot 0xc8: 0x4b4d00, Frame::hits); an empty place doesn't.
    const auto shows = [&](const Animation::Picture *pic, int px, int py) {
        if (!pic)
            return false;
        const int u = x - (px - pic->originX);
        const int v = y - (py - pic->originY);
        if (u < 0 || v < 0 || u >= pic->image.w || v >= pic->image.h)
            return false;
        const size_t at = size_t(v) * size_t(pic->image.w) + size_t(u);
        return at < pic->hits.size() ? pic->hits[at] : pic->image.pixel(u, v)[3] != 0;
    };
    const int limit = std::min({_mission.maxMembers, int(_places.size()), int(_team.size())});
    for (int k = 0; k < limit; ++k) {
        const int frame = figureFrame(k, now);
        if (frame < 0)
            continue;
        const Pictures &p = pictures(_team[size_t(k)]);
        const int px = tx + _places[size_t(k)].first + mx;
        const int py = ty + _places[size_t(k)].second + my;
        if (shows(p.body.frame(frame, 0), px, py) || shows(p.figure.frame(frame, 0), px, py))
            return k;
    }
    return -1;
}

TeamSelectionScreen::Choice TeamSelectionScreen::handleEvent(const Event &ev, audio::Mixer *mixer, uint64_t now) {
    if (_confirm) {
        const std::optional<bool> answer = _confirm->handleEvent(ev, mixer);
        if (answer && *answer)
            return Choice::kExit;
        if (answer)
            _confirm.reset();
        return Choice::kNone;
    }
    if (_describing) {
        // CONTINUE closes it, its default and cancel button: Enter or Esc
        // too (0x5e8e55).
        if (_descriptionButtons.handleEvent(ev, mixer) >= 0 ||
            (ev.type == EventType::kKeyDown &&
             (ev.key == key::kEscape || ev.key == key::kReturn || ev.key == key::kKpEnter)))
            _describing = false;
        return Choice::kNone;
    }
    if (ev.type == EventType::kMouseMove) {
        _rosterHover = rosterAt(ev.mouseX, ev.mouseY);
        _placeHover = placeAt(ev.mouseX, ev.mouseY, now);
        const ItemDefinition *item = _inventoryShown ? inventoryItemAt(ev.mouseX, ev.mouseY) : nullptr;
        _itemHover = item ? item->name : std::string();
    }
    if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
        int sx = 0;
        int sy = 0;
        int sw = 0;
        int sh = 0;
        readPoint(_def, "Skill Pos", sx, sy);
        readPoint(_def, "Skill Size", sw, sh);
        if (const int member = rosterAt(ev.mouseX, ev.mouseY); member >= 0) {
            _rosterChosen = member;
            _placeChosen = -1;
        } else if (const int place = placeAt(ev.mouseX, ev.mouseY, now); place >= 0) {
            _placeChosen = place;
            _rosterChosen = -1;
        } else if (const ItemDefinition *item = _inventoryShown ? inventoryItemAt(ev.mouseX, ev.mouseY) : nullptr) {
            // A double click on an item describes it (0x5eb090).
            if (ev.clicks >= 2)
                describe(*item, now);
        } else if (ev.mouseX >= sx && ev.mouseX < sx + sw && ev.mouseY >= sy && ev.mouseY < sy + sh) {
            // An item of the lists: on to the next officer who has it, with
            // a beep (0x5e9ad9).
            for (const ItemRow &row : itemRows())
                if (row.kind == ItemRow::Kind::kItem && ev.mouseY >= sy + row.y &&
                    ev.mouseY < sy + row.y + _font.height() + 1) {
                    cycleTo(*row.item);
                    if (mixer && _beep)
                        mixer->play(_beep, audio::SoundType::kEffects);
                }
        }
        updateButtons();
    }
    if (const int tab = _fieldButtons.handleEvent(ev, mixer); tab >= 0) {
        _field = size_t(tab);
        for (size_t i = 0; i < _fields.size(); ++i)
            _fieldButtons.button(i).setChecked(i == _field);
        _rosterChosen = -1;
        updateButtons();
    }
    const int chosen = _buttons.handleEvent(ev, mixer);
    switch (chosen) {
    case kBriefing:
        return Choice::kBriefing;
    case kExit:
        _confirm = std::make_unique<ConfirmDialog>(_data, _rules, kExitQuestion, _background.w, _background.h);
        break;
    case kStart: {
        if (_ask)
            break;
        // No one, or an item the mission needs that none of them has,
        // keeps the team here (0x5ebad6).
        if (_team.empty()) {
            showMessage(kEmptyTeam, now);
            break;
        }
        for (const std::string &item : _mission.items)
            if (std::none_of(_team.begin(), _team.end(), [&](size_t m) { return _roster[m].hasItem(item); })) {
                showMessage(kMissingItems, now);
                return Choice::kNone;
            }
        return Choice::kStartMission;
    }
    case kAdd:
        if (_rosterChosen >= 0 && _ask) {
            _ask(size_t(_rosterChosen), true);
            _rosterChosen = -1;
        } else if (_rosterChosen >= 0 && addMember(size_t(_rosterChosen))) {
            _placeChosen = int(_team.size()) - 1;
            _rosterChosen = -1;
        }
        break;
    case kRemove:
        if (_ask && _placeChosen >= 0 && _placeChosen < int(_team.size())) {
            _ask(_team[size_t(_placeChosen)], false);
            _placeChosen = -1;
        } else if (removeAt(_placeChosen, now)) {
            _placeChosen = -1;
        }
        break;
    case kInventory:
    case kOfficers:
        // The two tabs, one panel shown at a time (0x5eb9ea).
        _inventoryShown = chosen == kInventory;
        _buttons.button(kInventory).setChecked(_inventoryShown);
        _buttons.button(kOfficers).setChecked(!_inventoryShown);
        break;
    default:
        break;
    }
    updateButtons();
    return Choice::kNone;
}

int TeamSelectionScreen::shownMember() const {
    if (_rosterChosen >= 0)
        return _rosterChosen;
    if (_placeChosen >= 0 && _placeChosen < int(_team.size()))
        return int(_team[size_t(_placeChosen)]);
    return -1;
}

void TeamSelectionScreen::choose(size_t member) {
    const auto onTeam = std::find(_team.begin(), _team.end(), member);
    if (onTeam != _team.end()) {
        _placeChosen = int(onTeam - _team.begin());
        _rosterChosen = -1;
        return;
    }
    _rosterChosen = int(member);
    _placeChosen = -1;
    for (size_t i = 0; i < _fields.size(); ++i)
        if (_fields[i] == _roster[member].field) {
            _field = i;
            _fieldButtons.button(i).setChecked(true);
        } else {
            _fieldButtons.button(i).setChecked(false);
        }
}

void TeamSelectionScreen::cycleTo(const std::string &item) {
    const size_t n = _roster.size();
    if (!n)
        return;
    const int shown = shownMember();
    for (size_t step = 1; step <= n; ++step) {
        const size_t i = (size_t(shown < 0 ? -1 : shown) + step) % n;
        if (_roster[i].available && _roster[i].hasItem(item)) {
            choose(i);
            return;
        }
    }
}

bool TeamSelectionScreen::teamHas(const std::string &item) const {
    return std::any_of(_team.begin(), _team.end(), [&](size_t m) { return _roster[m].hasItem(item); });
}

std::vector<std::vector<const ItemDefinition *>> TeamSelectionScreen::inventoryColumns() const {
    std::vector<std::vector<const ItemDefinition *>> columns(_itemTypes.size());
    const int shown = shownMember();
    if (shown < 0)
        return columns;
    // A column for each item type, in the types' order (0x5e6b80), the
    // officer's items each in its type's, those shown in the inventory only
    // (0x5ec2bd).
    for (const TeamMember::Item &held : _roster[size_t(shown)].inventory) {
        const auto def = _items.find(held.name);
        if (def == _items.end() || !def->second.displayInInventory)
            continue;
        const auto type = std::find(_itemTypes.begin(), _itemTypes.end(), def->second.type);
        if (type != _itemTypes.end())
            columns[size_t(type - _itemTypes.begin())].push_back(&def->second);
    }
    return columns;
}

const ItemDefinition *TeamSelectionScreen::inventoryItemAt(int x, int y) const {
    int px = 0;
    int py = 0;
    int sx = 0;
    int sy = 0;
    int iw = 0;
    int ih = 0;
    readPoint(_def, "Inventory Pos", px, py);
    readPoint(_def, "Inventory Strip Pos", sx, sy);
    readPoint(_def, "Inventory Icon Size", iw, ih);
    const int gap = _def ? int(_def->integer("Inventory Icon Spacing").value_or(0)) : 0;
    const auto columns = inventoryColumns();
    for (size_t c = 0; c < columns.size(); ++c)
        for (size_t r = 0; r < columns[c].size(); ++r) {
            const int cx = px + sx + int(c) * (iw + gap);
            const int cy = py + sy - int(r) * (ih + gap);
            if (x >= cx && y >= cy && x < cx + iw && y < cy + ih)
                return columns[c][r];
        }
    return nullptr;
}

const image::Image &TeamSelectionScreen::itemIcon(const std::string &name) {
    auto it = _icons.find(name);
    if (it == _icons.end())
        it = _icons.emplace(name, cachePicture(_data, "Inventory/Icon Frames/" + name)).first;
    return it->second;
}

std::vector<TeamSelectionScreen::ItemRow> TeamSelectionScreen::itemRows() const {
    std::vector<ItemRow> rows;
    // Each list its title, then its items a line each; the required with
    // NONE when there are none, the recommended left out (0x5e9620). The
    // recommended list ends at the panel's foot, lower the fewer its items,
    // as Missions 14 and 15's footage shows; under the required if they meet.
    const int title = _goldFont.loaded() ? _goldFont.height() : _font.height();
    const int line = _font.height() + 1;
    int sw = 0;
    int sh = 0;
    readPoint(_def, "Skill Size", sw, sh);
    int y = 0;
    for (int list = 0; list < 2; ++list) {
        const std::vector<std::string> &items = list == 0 ? _mission.items : _mission.recommendedItems;
        if (items.empty() && list == 1)
            continue;
        if (list == 1)
            y = std::max(y, sh - title - 4 - int(items.size()) * line);
        rows.push_back({ItemRow::Kind::kTitle, list == 0, nullptr, y});
        y += title + 4;
        if (items.empty()) {
            rows.push_back({ItemRow::Kind::kNone, list == 0, nullptr, y});
            y += line;
        }
        for (const std::string &item : items) {
            rows.push_back({ItemRow::Kind::kItem, list == 0, &item, y});
            y += line;
        }
    }
    return rows;
}

void TeamSelectionScreen::describe(const ItemDefinition &item, uint64_t now) {
    _describing = true;
    _descriptionTitle = item.printableName;
    _descriptionIcon = item.iconImage;
    _descriptionText.clear();
    _descriptionTyped = 0.0f;
    _descriptionLast = now;
    // Its words, the item's script's entry (0x5dad60).
    std::vector<uint8_t> bytes;
    if (!_data.read("Levels/" + item.briefingScript + ".RDS", bytes)) {
        const RdsScript script = readRdsScript(std::string(bytes.begin(), bytes.end()));
        if (const std::string *text = script.find(item.briefingText))
            _descriptionText = *text;
    }
}

void TeamSelectionScreen::drawInventory(Surface &screen) {
    int px = 0;
    int py = 0;
    int sx = 0;
    int sy = 0;
    int iw = 0;
    int ih = 0;
    readPoint(_def, "Inventory Pos", px, py);
    readPoint(_def, "Inventory Strip Pos", sx, sy);
    readPoint(_def, "Inventory Icon Size", iw, ih);
    blit16(screen, _inventoryBackground, px, py);
    const int gap = _def ? int(_def->integer("Inventory Icon Spacing").value_or(0)) : 0;
    const auto columns = inventoryColumns();
    // A column a type, its items from the strip upward (0x423040): each
    // over a black square of the icon's size, in the middle of its Item
    // Frame (0x423120); `Selected Icon Background` is only under a
    // column's own chosen item, which this screen never sets (0x42330c,
    // set in the game's inventory, 0x423da0). An empty column the icon's
    // size of (10,10,40) at alpha 128 (0x423059), blended as the fill does.
    const auto fill = [&](int x0, int y0, const uint8_t(&rgb)[3], int alpha) {
        for (int y = std::max(0, y0); y < std::min(screen.h, y0 + ih); ++y)
            for (int x = std::max(0, x0); x < std::min(screen.w, x0 + iw); ++x) {
                uint8_t *p = screen.row(y) + x * 4;
                if (alpha >= 255)
                    std::copy(rgb, rgb + 3, p);
                else
                    blend16(p, rgb, alpha);
            }
    };
    static constexpr uint8_t kEmptyColumn[3] = {10, 10, 40};
    static constexpr uint8_t kBehindItem[3] = {0, 0, 0};
    for (size_t c = 0; c < columns.size(); ++c) {
        const int cx = px + sx + int(c) * (iw + gap);
        if (columns[c].empty()) {
            fill(cx, py + sy, kEmptyColumn, 128);
            continue;
        }
        for (size_t r = 0; r < columns[c].size(); ++r) {
            const ItemDefinition *item = columns[c][r];
            const int cy = py + sy - int(r) * (ih + gap);
            fill(cx, cy, kBehindItem, 255);
            blit16(screen, _itemFrame, cx + (iw - _itemFrame.w) / 2, cy + (ih - _itemFrame.h) / 2);
            const image::Image &icon = itemIcon(item->iconImage);
            blit16(screen, icon, cx + (iw - icon.w) / 2, cy + (ih - icon.h) / 2);
        }
    }
    // The item under the mouse, centred under the strip (0x5eb345).
    if (!_itemHover.empty() && _font.loaded()) {
        const auto def = _items.find(_itemHover);
        const std::string text = (def == _items.end() ? _itemHover : def->second.printableName) + kDoubleClick;
        const int centre = px + sx + (iw + 2) * int(columns.size()) / 2;
        _font.draw(screen, centre - _font.width(text) / 2, py + sy + ih + gap, text);
    }
}

void TeamSelectionScreen::drawDescription(Surface &screen, uint64_t now) {
    _descriptionTyped =
        std::min(float(_descriptionText.size()),
                 _descriptionTyped + float(now - std::min(now, _descriptionLast)) / 1000.0f * kDescriptionSpeed);
    _descriptionLast = now;
    // In the middle of the screen: the title centred, then the icon on its
    // background, the words typed out beside and under it (0x5e8ec0).
    const int wx = (_background.w - _descriptionBackground.w) / 2;
    const int wy = (_background.h - _descriptionBackground.h) / 2;
    blit16(screen, _descriptionBackground, wx, wy);
    int dx = 0;
    int dy = 0;
    int mx = 0;
    int my = 0;
    readPoint(_def, "Description Pos", dx, dy);
    readPoint(_def, "Description Margin", mx, my);
    const int left = wx + dx + mx;
    const int width = _descriptionBackground.w - 2 * (dx + mx);
    int y = wy + dy + my;
    if (_font.loaded()) {
        _font.draw(screen, left + (width - _font.width(_descriptionTitle)) / 2, y, _descriptionTitle);
        y += 2 * _font.height();
        int indent = 0;
        int narrow = 0;
        if (_descriptionIconBackground.w) {
            blit16(screen, _descriptionIconBackground, left, y);
            const image::Image &icon = itemIcon(_descriptionIcon);
            blit16(screen, icon, left + (_descriptionIconBackground.w - icon.w) / 2,
                   y + (_descriptionIconBackground.h - icon.h) / 2);
            indent = _descriptionIconBackground.w + 4;
            narrow = _descriptionIconBackground.h / std::max(1, _font.height()) + 1;
        }
        const auto lines =
            _font.wrap(std::string_view(_descriptionText).substr(0, size_t(_descriptionTyped)), width, indent, narrow);
        for (size_t i = 0; i < lines.size(); ++i)
            _font.draw(screen, left + (int(i) < narrow ? indent : 0), y + int(i) * _font.height(), lines[i]);
    }
    _descriptionButtons.draw(screen);
}

void TeamSelectionScreen::drawCharacter(Surface &screen, size_t member) {
    int cx = 0;
    int cy = 0;
    readPoint(_def, "CharacterDisplay Pos", cx, cy);
    const TeamMember &m = _roster[member];
    Pictures &p = pictures(member);
    // The portrait in the middle of its background (0x5e86a2).
    int px = 0;
    int py = 0;
    readPoint(_def, "PortraitDisplay Pos", px, py);
    blit16(screen, _portraitBackground, cx + px, cy + py);
    blit16(screen, p.portrait, cx + px + (_portraitBackground.w - p.portrait.w) / 2,
           cy + py + (_portraitBackground.h - p.portrait.h) / 2);
    if (!_font.loaded())
        return;
    // A line each, its value after its label (0x5e8756).
    int ix = 0;
    int iy = 0;
    readPoint(_def, "InfoDisplay Pos", ix, iy);
    const std::array<std::pair<const char *, std::string>, 5> info = {
        {{"Name: ", m.name()}, {"Rank: ", m.rank}, {"Race: ", m.race}, {"Gender: ", m.gender}, {"Field: ", m.field}}};
    for (size_t i = 0; i < info.size(); ++i) {
        const int y = cy + iy + int(i) * _font.height();
        _font.draw(screen, cx + ix, y, info[i].first);
        _font.draw(screen, cx + ix + _font.width(info[i].first), y, info[i].second);
    }
    // The attributes: the bar as long as the value, its name on it and the
    // value at its end (0x5e8b40).
    int ax = 0;
    int ay = 0;
    readPoint(_def, "AttributeDisplay Pos", ax, ay);
    const int width = std::min(_def ? int(_def->integer("AttributeDisplay Width").value_or(0)) : 0, _attributeBar.w);
    const int gap = _def ? int(_def->integer("AttributeDisplay Spacing").value_or(0)) : 0;
    int y = cy + ay + (_attributeBar.h - _font.height()) / 2;
    for (const TeamMember::Attribute &a : m.attributes) {
        const image::Image &bar = _attributeBar;
        const int shown = std::clamp(width * a.value / kAttributeMax, 0, bar.w);
        image::Image cut;
        cut.w = shown;
        cut.h = bar.h;
        cut.rgba.resize(size_t(shown) * size_t(bar.h) * 4);
        for (int r = 0; r < bar.h; ++r)
            std::copy_n(bar.pixel(0, r), size_t(shown) * 4, cut.pixel(0, r));
        blit16(screen, cut, cx + ax, y);
        _font.draw(screen, cx + ax + 2, y, a.name);
        const std::string value = std::to_string(a.value);
        _font.draw(screen, cx + ax + width - _font.width(value), y, value);
        y += _attributeBar.h + gap;
    }
    // The description, the character's script's entry (0x5e8cc8).
    std::vector<uint8_t> bytes;
    if (!_data.read("Levels/" + m.characterScript + ".RDS", bytes)) {
        const RdsScript script = readRdsScript(std::string(bytes.begin(), bytes.end()));
        if (const std::string *text = script.find(m.characterText)) {
            int dx = 0;
            int dy = 0;
            int dw = 0;
            int dh = 0;
            readPoint(_def, "CharacterDescription Pos", dx, dy);
            readPoint(_def, "CharacterDescription Size", dw, dh);
            _font.drawWrapped(screen, cx + dx, cy + dy, dw, *text, Font::Align::kLeft, 2);
        }
    }
}

void TeamSelectionScreen::drawRoster(Surface &screen) {
    int rx = 0;
    int ry = 0;
    readPoint(_def, "RosterDisplay Pos", rx, ry);
    blit16(screen, _rosterBackground, rx, ry);
    _fieldButtons.draw(screen);
    int ix = 0;
    int iy = 0;
    int ox = 0;
    int oy = 0;
    int tx = 0;
    int ty = 0;
    readPoint(_def, "RosterIcon Pos", ix, iy);
    readPoint(_def, "RosterIconOffset Pos", ox, oy);
    readPoint(_def, "RosterTitle Pos", tx, ty);
    ix += rx;
    iy += ry;
    const int step = _def ? int(_def->integer("Roster Icon Y Spacing").value_or(0)) : 0;
    const int perRow = std::max(1, _def ? int(_def->integer("Roster Icon Width").value_or(1)) : 1);
    // The name of the officer under the mouse, or chosen, centred on its
    // place (0x5e6080).
    const int named = _rosterHover >= 0 ? _rosterHover : _rosterChosen;
    if (named >= 0 && _font.loaded()) {
        const std::string name = _roster[size_t(named)].name();
        _font.draw(screen, ix + tx - _font.width(name) / 2, iy + ty, name);
    }
    // Each icon on its background, in the middle of it (0x5e60e6).
    const auto shown = rosterShown();
    for (size_t i = 0; i < shown.size(); ++i) {
        const int cx = ix + ox + int(i) % perRow * step;
        const int cy = iy + oy + int(i) / perRow * step;
        const image::Image &bg = int(shown[i]) == _rosterChosen ? _iconSelected : _iconBackground;
        blit16(screen, bg, cx, cy);
        const image::Image &icon = pictures(shown[i]).icon;
        blit16(screen, icon, cx + (bg.w - icon.w) / 2, cy + (bg.h - icon.h) / 2);
    }
    // The field's name, at the end of the third column and second row
    // (0x5e61e9).
    if (_font.loaded() && _field < _fields.size())
        _font.draw(screen, ix + ox + 3 * step - _font.width(_fields[_field]), iy + oy + 2 * step - 4 - _font.height(),
                   _fields[_field]);
}

void TeamSelectionScreen::drawTransporter(Surface &screen, uint64_t now) {
    int tx = 0;
    int ty = 0;
    readPoint(_def, "TeamDisplay Pos", tx, ty);
    int bx = 0;
    int by = 0;
    readPoint(_def, "TeamTransporter Pos", bx, by);
    // The name of the officer under the mouse, or chosen, first: the
    // transporter's picture, figures and texts go over it (0x5e7b61).
    int titleX = 0;
    int titleY = 0;
    readPoint(_def, "Team Selection Title Pos", titleX, titleY);
    const int named = _placeHover >= 0 && _placeHover < int(_team.size())     ? int(_team[size_t(_placeHover)])
                      : _placeChosen >= 0 && _placeChosen < int(_team.size()) ? int(_team[size_t(_placeChosen)])
                                                                              : -1;
    if (named >= 0 && _font.loaded()) {
        const std::string name = _roster[size_t(named)].name();
        _font.draw(screen, tx + titleX - _font.width(name) / 2, ty + titleY, name);
    }
    blitBy(screen, _transporter.at(now), tx + bx, ty + by);
    int mx = 0;
    int my = 0;
    int sx = 0;
    int sy = 0;
    readPoint(_def, "TeamSelectionMemberOffset Pos", mx, my);
    readPoint(_def, "TeamSelectionMemberSelectOffset Pos", sx, sy);
    // Every place's marker at half brightness but the chosen one's
    // (0x5e7c0f); then the team, from the last, the chosen place's marker
    // whole, each officer's figure on their place (0x5e7d37).
    const int limit = std::min(_mission.maxMembers, int(_places.size()));
    for (int k = 0; k < limit; ++k)
        if (k != _placeChosen)
            blitBy(screen, _marker.at(now), tx + _places[size_t(k)].first + mx + sx,
                   ty + _places[size_t(k)].second + my + sy, 0.5f);
    for (int k = std::min(int(_team.size()), limit) - 1; k >= 0; --k) {
        const int px = tx + _places[size_t(k)].first + mx;
        const int py = ty + _places[size_t(k)].second + my;
        if (k == _placeChosen)
            blitBy(screen, _marker.at(now), px + sx, py + sy);
        // The body, the head over it, a frame of each together.
        const int frame = figureFrame(k, now);
        if (frame < 0)
            continue;
        const Pictures &p = pictures(_team[size_t(k)]);
        blitBy(screen, p.body.frame(frame, 0), px, py);
        blitBy(screen, p.figure.frame(frame, 0), px, py);
    }
    if (_placeChosen >= 0 && _placeChosen >= int(_team.size()) && _placeChosen < limit)
        blitBy(screen, _marker.at(now), tx + _places[size_t(_placeChosen)].first + mx + sx,
               ty + _places[size_t(_placeChosen)].second + my + sy);
    // The transporter's texts and random numbers, over all (0x5e8034).
    for (const StaticText &t : _transporterTexts)
        t.draw(screen, tx, ty);
    const float dt = _numbersLast ? float(now - std::min(now, _numbersLast)) / 1000.0f : 0.0f;
    _numbersLast = now;
    for (RandomNumbers &n : _transporterNumbers) {
        n.update(dt);
        n.draw(screen, tx, ty);
    }
}

void TeamSelectionScreen::drawMission(Surface &screen, uint64_t now) {
    if (!_font.loaded())
        return;
    // "Mission NN" and its name, centred one over the other (0x5ea1d0).
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    readPoint(_def, "MissionName Pos", x, y);
    readPoint(_def, "MissionName Size", w, h);
    char number[32];
    std::snprintf(number, sizeof number, "%s %02d", "Mission", _mission.number);
    _font.draw(screen, x + (w - _font.width(number)) / 2, y, number);
    _font.draw(screen, x + (w - _font.width(_mission.name)) / 2, y + _font.height(), _mission.name);
    // The required and recommended items: each list's title centred, its
    // items on the left, those no one on the team has in red, the required
    // ones OK or NEEDED on the right; a band behind those the officer shown
    // has (0x5e9620).
    int sx = 0;
    int sy = 0;
    int sw = 0;
    int sh = 0;
    readPoint(_def, "Skill Pos", sx, sy);
    readPoint(_def, "Skill Size", sw, sh);
    const Font &titleFont = _goldFont.loaded() ? _goldFont : _font;
    const Font &redFont = _redFont.loaded() ? _redFont : _font;
    const int shown = shownMember();
    for (const ItemRow &row : itemRows()) {
        const int y = sy + row.y;
        // Only what fits in the panel, as the program's (0x5e9620) draws
        // no more (inferred: the lists have no scrolling).
        if (y + _font.height() > sy + sh)
            break;
        if (row.kind == ItemRow::Kind::kTitle) {
            const char *title = row.required ? kRequiredTitle : kRecommendedTitle;
            titleFont.draw(screen, sx + (sw - titleFont.width(title)) / 2, y, title);
            continue;
        }
        if (row.kind == ItemRow::Kind::kNone) {
            _font.draw(screen, sx, y, kNone);
            continue;
        }
        const auto def = _items.find(*row.item);
        const std::string name = def == _items.end() ? *row.item : def->second.printableName;
        const bool had = teamHas(*row.item);
        // Behind an item the officer shown has, a band pulsing every 2
        // seconds, 64 and up to 16 either way: blue if the team has the
        // item, else red (0x5e9781, 0x5e986d).
        if (shown >= 0 && _roster[size_t(shown)].hasItem(*row.item)) {
            const double pulse = std::sin(3.14159265358979 * double(now) / 1000.0);
            const uint8_t level = uint8_t(64 - std::lround(-16.0 * pulse));
            for (int by = std::max(0, y); by < y + _font.height() + 1 && by < screen.h; ++by)
                for (int bx = std::max(0, sx); bx < sx + sw && bx < screen.w; ++bx) {
                    uint8_t *p = screen.row(by) + bx * 4;
                    p[0] = had ? 0 : level;
                    p[1] = 0;
                    p[2] = had ? level : 0;
                }
        }
        const Font &f = had ? _font : redFont;
        f.draw(screen, sx, y, name);
        if (row.required) {
            const char *status = had ? kOk : kNeeded;
            f.draw(screen, sx + sw - f.width(status), y, status);
        }
    }
}

void TeamSelectionScreen::draw(Surface &screen, uint64_t now) {
    blit16(screen, _background, 0, 0);
    for (const StaticText &t : _texts)
        t.draw(screen, 0, 0);
    int cx = 0;
    int cy = 0;
    if (_inventoryShown) {
        drawInventory(screen);
    } else {
        readPoint(_def, "CharacterDisplay Pos", cx, cy);
        blit16(screen, _characterBackground, cx, cy);
        const int shown = shownMember();
        if (shown >= 0)
            drawCharacter(screen, size_t(shown));
    }
    drawRoster(screen);
    drawTransporter(screen, now);
    drawMission(screen, now);
    if (!_message.empty() && now < _messageUntil && _font.loaded()) {
        int mx = 0;
        int my = 0;
        int mw = 0;
        int mh = 0;
        readPoint(_def, "Message Pos", mx, my);
        readPoint(_def, "Message Size", mw, mh);
        _font.drawWrapped(screen, mx + mw / 2, my, mw, _message, Font::Align::kCenter, 2);
    }
    _buttons.draw(screen);
    if (_describing)
        drawDescription(screen, now);
    if (_confirm)
        _confirm->draw(screen);
}

} // namespace reluva::stawayteam
