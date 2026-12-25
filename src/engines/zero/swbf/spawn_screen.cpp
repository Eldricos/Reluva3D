// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/spawn_screen.h"

#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>

namespace reluva::zero::swbf {

namespace {

constexpr const char *kScreen = "ifs_pc_SpawnSelect";
constexpr int kWindows = 5;
constexpr uint8_t kChosenAlpha = 255; // 0x51b1a0
constexpr uint8_t kOtherAlpha = 128;

std::string windowOf(int unit) {
    return "Info.SlotWindow" + std::to_string(unit);
}

bool covers(const InterfaceObject &object, float x, float y) {
    if (!object.visible)
        return false;
    const InterfaceRect rect = object.hotSpot ? *object.hotSpot : object.displayRect();
    if (rect.right > rect.left)
        if (const auto at = onPlane(object, x, y, float(kShellWidth), float(kShellHeight));
            at && (*at)[0] >= rect.left && (*at)[0] < rect.right && (*at)[1] >= rect.top && (*at)[1] < rect.bottom)
            return true;
    return std::any_of(object.children.begin(), object.children.end(),
                       [&](const auto &child) { return covers(*child, x, y); });
}

} // namespace

std::string iconModelOf(Side side) {
    switch (side) {
    case Side::kAlliance:
        return "com_icon_alliance";
    case Side::kEmpire:
        return "com_icon_imperial";
    case Side::kRepublic:
        return "com_icon_republic";
    case Side::kCis:
        return "com_icon_CIS";
    default:
        return {};
    }
}

SpawnScreen::SpawnScreen(Shell &shell, ClassBook &book, const Conquest &conquest, const Fixtures &fixtures,
                         const MissionSetup &setup, const BattleNames &names, size_t file)
    : _shell(shell), _book(book), _conquest(conquest), _fixtures(fixtures), _setup(setup), _names(names), _file(file) {
}

InterfaceObject *SpawnScreen::find(const std::string &path) const {
    InterfaceObject *object = _shell.screens().find(kScreen);
    for (size_t at = 0; object && at < path.size();) {
        const size_t dot = std::min(path.find('.', at), path.size());
        object = object->find(path.substr(at, dot - at));
        at = dot + 1;
    }
    return object;
}

void SpawnScreen::setText(const std::string &path, const std::u16string &text) const {
    if (auto *there = dynamic_cast<InterfaceText *>(find(path)))
        there->text = text;
}

void SpawnScreen::playFor(const char *what) const {
    if (const auto it = _setup.sounds.find(what); it != _setup.sounds.end())
        _shell.sounds().play(it->second);
}

void SpawnScreen::open(int team, bool canSwitch) {
    _team = team;
    _canSwitch = canSwitch;
    _ready = false;
    _open = true;
    _shell.screens().push(kScreen);
    _shell.state().cursor = true;
    for (const int side : {0, 1})
        if (auto *model = dynamic_cast<InterfaceModel *>(find("Info.SideModel" + std::to_string(side))))
            model->model = iconModelOf(_conquest.sideOf(side + 1));
    _shell.host().call("ifs_pc_spawnselect_animateicons", {team - 1});
    fill();
}

void SpawnScreen::close() {
    if (!_open)
        return;
    _open = false;
    _shell.screens().pop();
    _shell.state().cursor = false;
}

void SpawnScreen::fill() {
    const auto &classes = _setup.teams[size_t(_team)].classes;
    _unit = std::clamp(_unit, 0, std::max(0, int(classes.size()) - 1));
    for (int i = 0; i < kWindows; ++i) {
        InterfaceObject *window = find(windowOf(i));
        if (!window)
            continue;
        window->visible = i < int(classes.size()) && !classes[size_t(i)].isHero;
        if (!window->visible)
            continue;
        const std::string &type = classes[size_t(i)].name;
        setText(windowOf(i) + ".titleBarElement", _names.unit(type));
        std::u16string weapons;
        if (const SoldierClass *soldier = _book.soldier(type, _file))
            for (const WeaponSlot &slot : soldier->weapons)
                weapons += (weapons.empty() ? u"" : u"\n") + _names.weapon(slot.weapon);
        setText(windowOf(i) + ".InfoText", weapons);
    }
    std::u16string objectives;
    for (const auto &[color, key] : _setup.teams[size_t(_team)].objectives)
        objectives += (objectives.empty() ? u"" : u"\n") + _names.text(key);
    setText("Info.ObjectiveWindow.titleBarElement", _names.text("game.mapdisplay.objectives"));
    setText("Info.ObjectiveWindow.Text", objectives);
    showUnits();
    update();
    showPost();
}

void SpawnScreen::showUnits() const {
    for (int i = 0; i < kWindows; ++i)
        if (InterfaceObject *window = find(windowOf(i)))
            window->color[3] = i == _unit ? kChosenAlpha : kOtherAlpha;
}

void SpawnScreen::showPost() const {
    setText("Info.PopupWindow.titleBarElement", _post >= 0 ? _names.post(_post) : std::u16string());
    std::u16string vehicles;
    for (const std::string &type : _fixtures.vehiclesAt(_post))
        vehicles += (vehicles.empty() ? u"" : u"\n") + _names.unit(type);
    setText("Info.PopupWindow.Text", vehicles.empty() ? _names.text("common.none") : vehicles);
}

void SpawnScreen::chooseTeam(int team) {
    if (!_canSwitch || team == _team)
        return;
    _team = team;
    _post = -1;
    _ready = false;
    _shell.host().call("ifs_pc_spawnselect_animateicons", {team - 1});
    playFor("SpawnDisplayUnitChange");
    fill();
}

void SpawnScreen::chooseUnit(int unit) {
    const auto &classes = _setup.teams[size_t(_team)].classes;
    if (unit < 0 || unit >= int(classes.size()) || classes[size_t(unit)].isHero || unit == _unit)
        return;
    _unit = unit;
    _ready = false;
    playFor("SpawnDisplayUnitChange");
    showUnits();
}

void SpawnScreen::choosePost(int post) {
    if (post == _post || !_conquest.canSpawn(_team, post))
        return;
    _post = post;
    _ready = false;
    playFor("SpawnDisplaySpawnPointChange");
    showPost();
}

bool SpawnScreen::isOver(const std::string &path, float x, float y) const {
    const InterfaceObject *object = find(path);
    return object && covers(*object, x, y);
}

void SpawnScreen::handle(const Event &event, const BattleMap &map) {
    if (event.type == EventType::kKeyDown && event.key == key::kReturn && !event.repeat && _post >= 0) {
        _ready = true;
        playFor("SpawnDisplaySpawnPointAccept");
        return;
    }
    if (event.type != EventType::kMouseDown || event.button != MouseButton::kLeft)
        return;
    const auto x = float(event.mouseX);
    const auto y = float(event.mouseY);
    for (int i = 0; i < kWindows; ++i)
        if (isOver(windowOf(i), x, y)) {
            chooseUnit(i);
            return;
        }
    if (isOver("Info.Ok", x, y)) {
        if (_post >= 0) {
            _ready = true;
            playFor("SpawnDisplaySpawnPointAccept");
        }
        return;
    }
    // Both sides' boxes are the same one, so a click on it is for the other side.
    if (isOver("Info.SideIcon0", x, y)) {
        chooseTeam(3 - _team);
        return;
    }
    if (const int post = map.postAt(x, y, float(kShellWidth), float(kShellHeight)); post >= 0)
        choosePost(post);
}

void SpawnScreen::update() {
    if (!_open)
        return;
    if (_post < 0 || !_conquest.canSpawn(_team, _post)) {
        const gfx::Vec3 from = _post < 0 ? gfx::Vec3{} : originOf(_conquest.posts()[size_t(_post)].place());
        _post = _conquest.nearestSpawn(_team, from);
        _ready = _ready && _post >= 0;
        showPost();
    }
    const std::string seconds = std::to_string(std::max(0, int(std::ceil(_conquest.nextWave()))));
    setText("Info.TextOk",
            _ready ? std::u16string(seconds.begin(), seconds.end()) : _names.text("ifs.SpawnDisplay.Spawn"));
}

} // namespace reluva::zero::swbf
