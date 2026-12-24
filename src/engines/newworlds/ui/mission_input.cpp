// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/ui/mission.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace reluva::newworlds {

void Mission::selectUnits(const std::vector<int> &ids) {
    _world->select(ids);
    _play.selectedBuilding = _play.razeAsked = _play.cancelAsked = _play.cancelFrom = 0;
    _play.colonyDetails = false;
}

// The selection's order on another side's unit or building: the field
// work chosen (S, M, E, C), else a scout or science vehicle scans it (the
// game's default for them: a science scan) and the rest attack it.
void Mission::orderOn(int target) {
    std::vector<int> attackers;
    for (int id : _world->selection()) {
        const Unit *u = _world->unit(id);
        if (!u)
            continue;
        if (_fieldWork)
            _fieldWork->cancel(id);
        const FieldWork::Kind kind = _play.pendingOrder == 'm'   ? FieldWork::kMedical
                                     : _play.pendingOrder == 'e' ? FieldWork::kEngineering
                                                                 : FieldWork::kScience;
        if (_fieldWork && _play.pendingOrder == 'c' && FieldWork::canCapture(*u) && _world->unit(target) &&
            _fieldWork->capturable(*_world->unit(target)) && _fieldWork->capture(id, target))
            continue;
        if (_fieldWork && _play.pendingOrder != 'c' && FieldWork::canScan(*u) && _fieldWork->scan(id, target, kind))
            continue;
        attackers.push_back(id);
    }
    // Attacks only on what the player is hostile to.
    const Unit *t = _world->unit(target);
    if (t && _world->stance(_playerSlot, t->slot) != 3)
        attackers.clear();
    if (!attackers.empty() && _play.pendingOrder == 'a')
        _world->assault(attackers, target);
    else if (!attackers.empty() && _play.pendingOrder != 's' && _play.pendingOrder != 'm' && _play.pendingOrder != 'e')
        _world->attack(attackers, target);
    _play.pendingOrder = 0;
}

// The cursor as STNW.exe picks it in the world view (0x5411d0): the
// placement test's build or no-build while a building is being placed;
// else, as the order a click would give previews it, attack on what the
// selected units may attack (or the assault order), protect for the
// protect order, scan for a scan order, move on the ground with units
// selected; the pointer otherwise, and over the panels.
CursorKind Mission::cursorKind() const {
    if (!_playing || !_world || !_mouseSeen || panelAt(_mouseX, _mouseY) >= 0)
        return CursorKind::kPoint;
    if (!_play.placing.empty())
        return _play.ghostOk ? CursorKind::kBuild : CursorKind::kNoBuild;
    bool movers = false;
    for (int id : _world->selection())
        if (const Unit *u = _world->unit(id); u && !u->building && u->slot == _playerSlot)
            movers = true;
    if (!movers)
        return CursorKind::kPoint;
    // What's under the pointer: another side's unit or building, as a click
    // picks it (18 pixels; a building's middle 1500 up, twice as near).
    const Unit *under = nullptr;
    int bestD = 18 * 18;
    for (const Unit &u : _world->units()) {
        int sx = 0;
        int sy = 0;
        if (u.slot == _playerSlot || !visible(u) ||
            !_view.worldToScreen(
                u.x, u.y, const_cast<WorldView &>(_view).groundAtWorld(u.x, u.y) + (u.building ? 1500 : 300), sx, sy))
            continue;
        const int d = (sx - _mouseX) * (sx - _mouseX) + (sy - _mouseY) * (sy - _mouseY);
        if (d < (u.building ? 2 : 1) * bestD)
            under = &u, bestD = u.building ? d / 2 : d;
    }
    switch (_play.pendingOrder) {
    case 'p':
        return CursorKind::kProtect;
    case 's':
    case 'm':
    case 'e':
        return CursorKind::kScan;
    case 'a':
    case 'c':
        return under ? CursorKind::kAttack : CursorKind::kMove;
    default:
        break;
    }
    if (under && _world->stance(_playerSlot, under->slot) == 3)
        return CursorKind::kAttack;
    // (Over another side's unit the player isn't hostile to, the plain
    // pointer: the F1 recording over the neutral Klingon scout.)
    if (under)
        return CursorKind::kPoint;
    return CursorKind::kMove;
}

bool Mission::playEvent(const Event &ev) {
    if (ev.type == EventType::kMouseMove || ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp)
        _mouseX = ev.mouseX, _mouseY = ev.mouseY, _mouseSeen = true, _view.setPointer(ev.mouseX, ev.mouseY);
    // The camera's held keys let go (and all of them as the window loses
    // the focus, or the pointer leaves it).
    if (ev.type == EventType::kKeyUp)
        _view.gameKeyUp(ev.key);
    if (ev.type == EventType::kFocusLost)
        for (uint32_t k : {key::kUp, key::kDown, key::kLeft, key::kRight, key::kPageUp, key::kPageDown})
            _view.gameKeyUp(k);
    if (ev.type == EventType::kFocusLost)
        for (uint32_t d = 0; d <= 9; ++d)
            _view.gameKeyUp(key::kKp0 + d);
    if (ev.type == EventType::kFocusLost) {
        _view.setPointer(-1, -1);
        _view.setMouseZoom(0);
        _quitHeld = 0;
    }
    const bool ctrl = (ev.mods & keymod::kCtrl) != 0;
    const bool shift = (ev.mods & keymod::kShift) != 0;
    const bool alt = (ev.mods & keymod::kAlt) != 0;
    // The window losing the focus freezes the mission: no time passes and
    // nothing on the map can be touched; nothing says so (docs/engines/newworlds/systems/interface.md#keys).
    // Without the focus freeze, the system's pause does it (and the game's
    // Pause key is the system's).
    if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
        _unfocused = _focusFreeze && ev.type == EventType::kFocusLost;
        _play.boxing = false;
        return true;
    }
    if (_play.paused || _unfocused)
        return true;
    // Escape's box: quit the mission, yes or no; the mission goes on
    // meanwhile. Its buttons as every GUI button (0x6188d0 / 0x618a10, the
    // state table 0x6760d0): pressed by either mouse button, acting on the
    // release over the one pressed (dragged off, nothing). No key answers
    // it (its key slots do nothing; a second Escape opens no other); the
    // game's other keys still work, its clicks go to the box alone.
    if (_play.quitAsked) {
        if (ev.type == EventType::kMouseDown && (ev.button == MouseButton::kLeft || ev.button == MouseButton::kRight)) {
            _quitHeld = _quitYes.contains(ev.mouseX, ev.mouseY) ? 1 : _quitNo.contains(ev.mouseX, ev.mouseY) ? 2 : 0;
            redraw();
            return true;
        }
        if (ev.type == EventType::kMouseUp && _quitHeld) {
            const int held = _quitHeld;
            _quitHeld = 0;
            redraw();
            if (held == 1 && _quitYes.contains(ev.mouseX, ev.mouseY)) {
                _play.quitAsked = false;
                if (_flow == Flow::kPlaying)
                    endFlow();
                else
                    stopPlay();
            } else if (held == 2 && _quitNo.contains(ev.mouseX, ev.mouseY)) {
                _play.quitAsked = false;
            }
            return true;
        }
        if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp ||
            (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
            return true;
    }
    // The tutorials wait for keys, by the game's (Windows) key codes.
    if (ev.type == EventType::kKeyDown && _run && !_run->finished()) {
        int code = 0;
        if (ev.key == key::kTab)
            code = 9;
        else if (ev.key == key::kUp || ev.key == key::kDown || ev.key == key::kLeft || ev.key == key::kRight)
            code = ev.key == key::kLeft ? 37 : ev.key == key::kUp ? 38 : ev.key == key::kRight ? 39 : 40;
        else if (ev.key >= key::kF1 && ev.key < key::kF1 + 12)
            code = 112 + int(ev.key - key::kF1);
        else if (ev.key >= key::kKp0 && ev.key <= key::kKp0 + 9)
            code = 96 + int(ev.key - key::kKp0);
        else if (ev.key == key::kLCtrl || ev.key == key::kRCtrl)
            code = 17;
        else if (ev.key >= '0' && ev.key <= '9')
            code = int(ev.key);
        else if (ev.key == key::kHome)
            code = 36;
        if (code) {
            const ScriptEvent k{"key", {std::to_string(code)}};
            deliver(k, _run->fire(k));
        }
    }
    switch (ev.type) {
    case EventType::kKeyDown:
        if (ev.key == key::kEscape && _play.trainingView) {
            _play.trainingView = false;
            break;
        }
        if (ev.key == key::kEscape && (!_play.playbook.empty() || _play.staffView || _play.pickedOfficer >= 0)) {
            _play.playbook.clear();
            _play.staffView = false;
            _play.pickedOfficer = -1;
            break;
        }
        if (ev.key == key::kEscape && (_play.researchMenu || _play.vehicleMenu)) {
            _play.researchMenu = _play.vehicleMenu = false;
            break;
        }
        if (ev.key == key::kEscape && (_play.buildMenu || !_play.placing.empty())) {
            _play.buildMenu = false;
            _play.placing.clear();
            _view.setGhost({}, 0, 0, false);
            break;
        }
        if (ev.key == key::kEscape) {
            _play.quitAsked = true;
            break;
        }
        // R: the research topics open to the colony; a number starts one.
        if (ev.key == 'r' && _research) {
            _play.researchMenu = !_play.researchMenu;
            _play.buildMenu = _play.vehicleMenu = false;
            break;
        }
        // V: the vehicles the yards can make (the game's vehicle menu); a
        // number orders one.
        if (ev.key == 'v' && !shift && !ctrl && !alt && _economy) {
            _play.vehicleMenu = !_play.vehicleMenu;
            _play.menuPage = 0;
            _play.buildMenu = _play.researchMenu = false;
            break;
        }
        if (_play.vehicleMenu && _economy && ev.key >= '0' && ev.key <= '9') {
            const size_t n = ev.key == '0' ? 9 : size_t(ev.key - '1');
            const auto menu = vehicleMenu();
            if (n < menu.size())
                _economy->orderVehicle(*menu[n]);
            break;
        }
        if (_play.researchMenu && _research && ev.key >= '1' && ev.key <= '9') {
            const auto offered = _research->offered();
            if (size_t(ev.key - '1') < offered.size())
                _research->start(offered[size_t(ev.key - '1')]);
            break;
        }
        // Shift or Ctrl + B / V: the camera to the next of the colony's
        // buildings / fighting vehicles (docs/engines/newworlds/systems/interface.md#keys).
        if ((ev.key == 'b' || ev.key == 'v') && (shift || ctrl)) {
            cycleCamera(ev.key == 'b');
            break;
        }
        // C: the colony's details (the hub's INFO page).
        if (ev.key == 'c' && !alt && !ctrl) {
            for (size_t i = 0; _economy && i < colonyObjects().size() && i < structureIds().size(); ++i)
                if (const ColonyStructure *c = structureOf(colonyObjects()[i]); c && c->type == "colony-hub") {
                    _world->clearSelection();
                    if (_play.selectedBuilding != colonyObjects()[i])
                        _play.razeAsked = _play.cancelAsked = _play.cancelFrom = 0;
                    _play.selectedBuilding = colonyObjects()[i];
                    _play.colonyDetails = true;
                    _play.buildMenu = _play.vehicleMenu = _play.researchMenu = false;
                    break;
                }
            break;
        }
        // A, G, S, T, P: all the colony's APCs, ground scouts, science
        // vehicles, tanks, photon artillery selected.
        if (!alt && !ctrl && (ev.key == 'a' || ev.key == 'g' || ev.key == 's' || ev.key == 't' || ev.key == 'p')) {
            selectAllOfKind(char(ev.key));
            break;
        }
        if (ev.key == 'b') {
            _play.researchMenu = _play.vehicleMenu = false;
            _play.buildMenu = !_play.buildMenu;
            _play.menuPage = 0;
            _play.placing.clear();
            _view.setGhost({}, 0, 0, false);
            break;
        }
        if (_play.buildMenu && ev.key >= '0' && ev.key <= '9') {
            // 1-9, then 0 for the tenth.
            const size_t n = ev.key == '0' ? 9 : size_t(ev.key - '1');
            const auto menu = buildMenu();
            if (n < menu.size())
                choose(*menu[n]);
            break;
        }
        if (ev.key == key::kTab) {
            _play.tricorderFull = !_play.tricorderFull;
            break;
        }
        // Space: the camera to the next of the colony's objects lately hit
        // (the game's alerts), in their order, round again.
        if (ev.key == ' ' && _world) {
            std::vector<const Unit *> alerted;
            for (const Unit &u : _world->units())
                if (u.slot == _playerSlot && u.hp > 0 && _sim->alerted(u.id))
                    alerted.push_back(&u);
            if (!alerted.empty()) {
                size_t next = 0;
                for (size_t i = 0; i < alerted.size(); ++i)
                    if (alerted[i]->id == _play.alertedLast)
                        next = (i + 1) % alerted.size();
                _play.alertedLast = alerted[next]->id;
                cameraTo(*alerted[next]);
            }
            break;
        }
        if (ev.key == key::kHome) {
            float x = 0;
            float y = 0;
            if (hubPosition(x, y))
                _view.centreOn(x, y);
            break;
        }
        // Battle groups 1-5, as the game's (docs/engines/newworlds/systems/interface.md#keys).
        if (ev.key >= '1' && ev.key <= '5') {
            // Ctrl+N: the last pushed selection stored as group N (at the
            // start, the level's starting set); N: the group selected;
            // Shift+N: selected and the camera to its first member.
            const int n = int(ev.key - '0');
            noteSelection();
            if (ctrl) {
                _world->setGroup(n, _play.lastPushed);
                const Unit *first = _play.lastPushed.empty() ? nullptr : _world->unit(_play.lastPushed[0]);
                _play.groupPicture[size_t(n - 1)] = first ? first->type : 0;
            } else if (shift)
                recallGroup(n);
            else if (_world->selectGroup(n))
                selectUnits(_world->selection());
            showUnits();
            break;
        }
        if (ev.key == 'i') {
            _interface = !_interface;
            break;
        }
        // Field work, for the selection (Reluva's keys for the playbook's
        // orders, under Alt, the game's own letters being taken): Alt+S,
        // M, E a science, medical or engineering scan and Alt+C a capture
        // (on the next unit or building clicked); O takes aboard the
        // officers of the building beside it (Shift+O puts them down).
        // Alt+A attack en route (on the ground) or assault (on a target),
        // Alt+P protect a spot (or, mobile shield generators, the building
        // clicked), Y back to the rally point.
        if (alt &&
            (ev.key == 's' || ev.key == 'm' || ev.key == 'e' || ev.key == 'c' || ev.key == 'a' || ev.key == 'p') &&
            !_world->selection().empty()) {
            _play.pendingOrder = _play.pendingOrder == char(ev.key) ? 0 : char(ev.key);
            break;
        }
        // Ctrl+X: quit at once, unasked (the game's key table 0x66a6a0, its
        // 'X' entry 0x55fa90 with Ctrl held sets the quit flag).
        if (ev.key == 'x' && ctrl && !shift) {
            _play.quitAsked = false;
            if (_flow == Flow::kPlaying)
                endFlow();
            else
                stopPlay();
            return true;
        }
        // Ctrl+Shift+X: the script's walkthrough a step on (Reluva's testing
        // aid, as X is on the missions page).
        if (ev.key == 'x' && ctrl && shift && _run) {
            if (_walk.empty())
                _walk = _run->walkthrough(), _walkPos = 0;
            stepScript();
            break;
        }
        if (ev.key == 'y' && !_world->selection().empty()) {
            rallySelected();
            break;
        }
        if (ev.key == 'o' && _fieldWork) {
            int moved = 0;
            for (int id : _world->selection())
                moved += shift ? _fieldWork->disembark(id) : _fieldWork->board(id);
            _walkNote = std::to_string(moved) + (shift ? " officers put down" : " officers aboard");
            break;
        }
        if (_view.gameKey(ev.key, _mouseX, _mouseY))
            break;
        return true; // the data viewer's keys don't apply in play
    case EventType::kMouseDown: {
        // The panels are over the map, and the full-screen Tricorder over
        // them: what's under them isn't clicked.
        const int panel = panelAt(ev.mouseX, ev.mouseY);
        // Ctrl + the left button held zooms in on the pointer, the right
        // out (STNW.exe's mouse bindings, 0x66a4b0, asked each tick while
        // held, as numpad 8 and 2).
        if (ctrl && _play.placing.empty() && panel < 0 && !_play.tricorderFull &&
            (ev.button == MouseButton::kLeft || ev.button == MouseButton::kRight)) {
            _view.setMouseZoom(ev.button == MouseButton::kLeft ? 1 : -1);
            break;
        }
        if (!_play.placing.empty() && !ctrl &&
            (ev.button == MouseButton::kRight ||
             (ev.button == MouseButton::kLeft && panel < 0 && !_play.tricorderFull))) {
            // Left click on the map builds where the hologram is green;
            // right click puts it away.
            if (ev.button == MouseButton::kLeft)
                updateGhost(), placeBuilding();
            else {
                _play.placing.clear();
                _view.setGhost({}, 0, 0, false);
            }
            break;
        }
        // The playbook open: a click on one of its icons gives that order;
        // any other click (or the right button) puts it away.
        if (!_play.playbook.empty()) {
            for (size_t i = 0; ev.button == MouseButton::kLeft && i < _play.playbook.size(); ++i)
                if (playbookIcon(int(i)).contains(ev.mouseX, ev.mouseY)) {
                    playbookOrder(_play.playbook[i].order);
                    break;
                }
            _play.playbook.clear();
            redraw();
            break;
        }
        // A click on a Tricorder's map (a left click, or a double right
        // click) takes the camera there. The full-screen one takes every
        // click: the darkened panels and the hidden map under it aren't
        // there to click.
        {
            const Relief relief = tricorderRelief();
            float wx = 0;
            float wy = 0;
            const bool onMap = (_play.tricorderFull || panel >= 0) && relief.w > 0 &&
                               Rect{relief.x, relief.y, relief.w, relief.h}.contains(ev.mouseX, ev.mouseY) &&
                               _view.reliefToWorld(relief, ev.mouseX, ev.mouseY, wx, wy);
            if (onMap && !ctrl &&
                (ev.button == MouseButton::kLeft || (ev.button == MouseButton::kRight && ev.clicks >= 2))) {
                _view.stopFollowing();
                _play.followed = 0;
                _view.centreOn(wx, wy);
                break;
            }
            if (_play.tricorderFull)
                break;
        }
        // A panel: its buttons, the topmost first; the rest of it covers
        // the map.
        if (panel >= 0) {
            if (ev.button == MouseButton::kLeft || (ev.button == MouseButton::kRight && !ctrl))
                pressButton(ev.mouseX, ev.mouseY, ev.button == MouseButton::kRight, ev.clicks);
            break;
        }
        if (ev.button == MouseButton::kLeft && ctrl) {
            _view.zoomAt(ev.mouseX, ev.mouseY, true);
        } else if (ev.button == MouseButton::kRight && ctrl) {
            _view.zoomAt(ev.mouseX, ev.mouseY, false);
        } else if (ev.button == MouseButton::kRight && ev.clicks >= 2) {
            // A double right click takes the camera to the ground there, on
            // the map or the Tricorder (above; docs/engines/newworlds/systems/camera.md#cameras).
            float wx = 0;
            float wy = 0;
            if (_view.screenToGround(ev.mouseX, ev.mouseY, wx, wy)) {
                _view.stopFollowing();
                _play.followed = 0;
                _view.centreOn(wx, wy);
            }
        } else if (ev.button == MouseButton::kRight) {
            // Right-click drops the selection, or the camera's lock.
            if (_view.locked())
                _view.unlock();
            else
                selectUnits({});
            showUnits();
        } else if (ev.button == MouseButton::kLeft) {
            _play.boxing = true;
            _boxX = ev.mouseX, _boxY = ev.mouseY;
            return true;
        }
        break;
    }
    case EventType::kMouseMove:
        if (!_play.placing.empty())
            updateGhost();
        // What the panels show under the pointer (the menu's item, the
        // Tricorder's readout, the playbook's names) follows it.
        if (!_play.boxing) {
            if (_interface || !_play.playbook.empty())
                redraw();
            return true;
        }
        break;
    case EventType::kMouseUp: {
        if (ev.button == MouseButton::kLeft || ev.button == MouseButton::kRight)
            _view.setMouseZoom(0);
        if (ev.button != MouseButton::kLeft || !_play.boxing)
            return true;
        _play.boxing = false;
        const int x0 = std::min(_boxX, ev.mouseX);
        const int x1 = std::max(_boxX, ev.mouseX);
        const int y0 = std::min(_boxY, ev.mouseY);
        const int y1 = std::max(_boxY, ev.mouseY);
        std::vector<int> picked;
        if (x1 - x0 >= kBoxDrag || y1 - y0 >= kBoxDrag) {
            // A box: the side's units inside it.
            for (const Unit &u : _world->units()) {
                int sx = 0;
                int sy = 0;
                if (u.slot == _playerSlot && !u.building &&
                    _view.worldToScreen(u.x, u.y, _view.groundAtWorld(u.x, u.y) + u.alt, sx, sy) && sx >= x0 &&
                    sx <= x1 && sy >= y0 && sy <= y1)
                    picked.push_back(u.id);
            }
            selectUnits(picked);
        } else {
            // A click: the nearest unit to it, if close; else, with units
            // selected, they go there; a double click on the ground locks
            // the camera on it.
            // With units selected, a click on another side's unit or
            // building sends them to attack it.
            int best = -1;
            int bestD = 18 * 18;
            int other = -1;
            int otherD = 18 * 18;
            for (const Unit &u : _world->units()) {
                int sx = 0;
                int sy = 0;
                // (A transport aloft where it's drawn, its height over the
                // ground added: the game picks what's drawn, 0x501470.)
                if (!_view.worldToScreen(u.x, u.y, _view.groundAtWorld(u.x, u.y) + (u.building ? 1500 : 300) + u.alt,
                                         sx, sy))
                    continue;
                const int d = (sx - ev.mouseX) * (sx - ev.mouseX) + (sy - ev.mouseY) * (sy - ev.mouseY);
                if (u.slot == _playerSlot && !u.building && d < bestD)
                    best = u.id, bestD = d;
                else if (u.slot != _playerSlot && visible(u) && d < (u.building ? 2 : 1) * otherD)
                    other = u.id, otherD = u.building ? d / 2 : d;
            }
            float gx = 0;
            float gy = 0;
            // Protecting one of the colony's buildings: mobile shield
            // generators guard it (the game's "protect area"), the rest
            // hold the spot.
            int ownBuilding = -1;
            int ownD = 30 * 30;
            if (_play.pendingOrder == 'p')
                for (const Unit &u : _world->units()) {
                    int sx = 0;
                    int sy = 0;
                    if (u.slot != _playerSlot || !u.building ||
                        !_view.worldToScreen(u.x, u.y, _view.groundAtWorld(u.x, u.y) + 1500, sx, sy))
                        continue;
                    const int d = (sx - ev.mouseX) * (sx - ev.mouseX) + (sy - ev.mouseY) * (sy - ev.mouseY);
                    if (d < ownD)
                        ownBuilding = u.id, ownD = d;
                }
            // A building clicked with nothing to order: selected, its
            // details in the panel (the colony's, or another side's seen).
            int building = -1;
            int buildingD = 30 * 30;
            if (!_play.pendingOrder)
                for (const Unit &u : _world->units()) {
                    int sx = 0;
                    int sy = 0;
                    if (!u.building || u.kind.model.empty() || (u.slot != _playerSlot && !visible(u)) ||
                        !_view.worldToScreen(u.x, u.y, _view.groundAtWorld(u.x, u.y) + 1500, sx, sy))
                        continue;
                    const int d = (sx - ev.mouseX) * (sx - ev.mouseX) + (sy - ev.mouseY) * (sy - ev.mouseY);
                    if (d < buildingD)
                        building = u.id, buildingD = d;
                }
            // An officer picked on the STAFF panel: the building or vehicle
            // clicked takes them.
            if (_play.pickedOfficer >= 0 && _fieldWork) {
                const int into = best >= 0                                                      ? best
                                 : building >= 0 && _world->unit(building)->slot == _playerSlot ? building
                                                                                                : -1;
                if (into >= 0) {
                    _walkNote = _fieldWork->moveOfficer(size_t(_play.pickedOfficer), into) ? "officer moved"
                                                                                           : "can't take an officer";
                    _play.pickedOfficer = -1;
                    showUnits();
                    break;
                }
            }
            // A double click with units selected: the playbook, for what
            // was clicked (another side's object, one of the colony's
            // buildings, or the ground).
            if (ev.clicks >= 2 && !_world->selection().empty() && best < 0) {
                float px = 0;
                float py = 0;
                _view.screenToGround(ev.mouseX, ev.mouseY, px, py);
                const int target = other >= 0                                                     ? other
                                   : building >= 0 && _world->unit(building)->slot == _playerSlot ? building
                                                                                                  : 0;
                openPlaybook(target, px, py);
                break;
            }
            const bool ordering = !_world->selection().empty() && other >= 0 && building == other;
            if (building >= 0 && best < 0 && !ordering && _world->selection().empty()) {
                _world->clearSelection();
                if (building != _play.selectedBuilding) // (a question is dropped with its building)
                    _play.razeAsked = _play.cancelAsked = _play.cancelFrom = 0;
                _play.selectedBuilding = building;
                if (ev.clicks >= 2)
                    doubleClicked(building);
            } else if (best >= 0 && ev.clicks >= 2 && (other < 0 || otherD >= bestD)) {
                selectUnits({best});
                doubleClicked(best);
            } else if (ownBuilding >= 0 && !_world->selection().empty()) {
                const Unit &b = *_world->unit(ownBuilding);
                const std::vector<int> chosen = _world->selection();
                std::vector<int> shields;
                std::vector<int> others;
                for (int id : chosen)
                    if (const Unit *u = _world->unit(id))
                        (u->name == "mobile-shield-generator" ? shields : others).push_back(id);
                _world->protect(shields, {ownBuilding});
                _world->select(others);
                _world->moveSelected(b.x, b.y - 1.2f * kTile, UnitOrder::kProtect);
                _world->protect(others);
                _world->select(chosen);
                _play.pendingOrder = 0;
                orderSpoken(false);
            } else if (other >= 0 && !_world->selection().empty() && (best < 0 || otherD < bestD)) {
                orderOn(other);
                orderSpoken(false);
            } else if (best >= 0)
                selectUnits({best});
            else if (_view.screenToGround(ev.mouseX, ev.mouseY, gx, gy)) {
                if (!_world->selection().empty()) {
                    for (int id : _world->selection())
                        if (_fieldWork)
                            _fieldWork->cancel(id);
                    // A move fires on the way (cloaking units hold fire);
                    // attack en route fires, cloaked or not; protect holds
                    // the spot.
                    _world->moveSelected(gx, gy,
                                         _play.pendingOrder == 'a'   ? UnitOrder::kEnRoute
                                         : _play.pendingOrder == 'p' ? UnitOrder::kProtect
                                                                     : UnitOrder::kMove);
                    if (_play.pendingOrder == 'p')
                        _world->protect(_world->selection());
                    _play.pendingOrder = 0;
                    orderSpoken(true);
                } else if (ev.clicks >= 2)
                    _view.lockOn(gx, gy);
            }
        }
        showUnits();
        break;
    }
    case EventType::kMouseWheel:
        _view.wheelZoom(ev.wheelY);
        return true;
    default:
        return true;
    }
    redraw();
    updateTitle();
    return true;
}

// The playbook a double click opens (docs/engines/newworlds/systems/interface.md#orders): for another side's
// object, the attack orders (and capture, for armed APCs on a building),
// or the scans when the selection is all scouts and science vehicles; for
// one of the colony's buildings with mobile shield generators selected,
// protect area; otherwise, on the ground, the move orders.
void Mission::openPlaybook(int target, float gx, float gy) {
    _play.playbook.clear();
    const std::vector<int> sel = _world->selection();
    if (sel.empty())
        return;
    bool scanners = true;
    bool apcs = false;
    bool shields = false;
    for (int id : sel)
        if (const Unit *u = _world->unit(id)) {
            scanners = scanners && FieldWork::canScan(*u);
            apcs = apcs || FieldWork::canCapture(*u);
            shields = shields || u->name == "mobile-shield-generator";
        }
    const Unit *t = target ? _world->unit(target) : nullptr;
    // By the player's stance towards it (docs/engines/newworlds/systems/field-work.md#scans-and-captures): on a
    // hostile one, scans (scouts and science vehicles) or attacks, and a
    // building's capture (armed APCs); on a neutral one only the scans; on
    // a friendly one nothing (as the ground). Props offer nothing.
    const int stance = t && t->slot != _playerSlot ? _world->stance(_playerSlot, t->slot) : 1;
    const CombatType *ct = t ? combatType(t->type) : nullptr;
    if (t && ct && (ct->mask & 0x800000))
        t = nullptr;
    if (t && t->slot != _playerSlot && (stance == 3 || (stance == 2 && scanners))) {
        if (scanners)
            _play.playbook = {{"science", "SCIENCE SCAN", 's'},
                              {"medical", "MEDICAL SCAN", 'm'},
                              {"engine", "ENGINEERING SCAN", 'e'}};
        else
            _play.playbook = {{"pbattack", "FOLLOW AND ATTACK ENEMY", 'f'},
                              {"pbbombrd", "ASSAULT ENEMY/LOCATION", 'b'}};
        if (!scanners && apcs && t->building && stance == 3 && _fieldWork && _fieldWork->capturable(*t))
            _play.playbook.push_back({"pbcaptre", "CAPTURE BUILDING", 'c'});
    } else if (t && t->building && t->slot == _playerSlot && shields) {
        _play.playbook = {{"pbprohre", "PROTECT AREA", 'a'}};
    } else {
        t = nullptr;
        _play.playbook = {{"pbdefend", "ATTACK EN ROUTE", 'r'},
                          {"pbprotct", "PROTECT FROM LOCATION", 'l'},
                          {"pbmove", "MOVE WITHOUT ATTACKING", 'v'},
                          {"pbreturn", "RETURN TO VEHICLE RALLY POINT", 'y'}};
    }
    _play.playbookTarget = t ? t->id : 0;
    _play.playbookX = gx, _play.playbookY = gy;
}

void Mission::playbookOrder(char order) {
    const int target = _play.playbookTarget;
    _play.playbook.clear();
    if (!_world || _world->selection().empty())
        return;
    switch (order) {
    case 'f':
    case 'b':
    case 'c':
    case 's':
    case 'm':
    case 'e':
        if (_world->unit(target)) {
            _play.pendingOrder = order == 'f' ? 0 : order == 'b' ? 'a' : order;
            orderOn(target);
        }
        break;
    case 'a': {
        std::vector<int> shields;
        for (int id : _world->selection())
            if (const Unit *u = _world->unit(id); u && u->name == "mobile-shield-generator")
                shields.push_back(id);
        _world->protect(shields, {target});
        break;
    }
    case 'y':
        rallySelected();
        break;
    default:
        for (int id : _world->selection())
            if (_fieldWork)
                _fieldWork->cancel(id);
        _world->moveSelected(_play.playbookX, _play.playbookY,
                             order == 'r'   ? UnitOrder::kEnRoute
                             : order == 'l' ? UnitOrder::kProtect
                                            : UnitOrder::kMove);
        if (order == 'l')
            _world->protect(_world->selection());
    }
    showUnits();
}

// The selected armed vehicles back to the rally point.
void Mission::rallySelected() {
    float hx = 0;
    float hy = 0;
    if (!hubPosition(hx, hy))
        return;
    for (int id : _world->selection())
        if (const Unit *u = _world->unit(id); u && u->weapon.kind != WeaponKind::kNone) {
            const LaagerPlace at = joinLaager(*_world, _playerSlot, id, hx, hy);
            const auto [px, py] = _world->openSpot(at.x, at.y);
            _world->rally(id, px, py);
        }
}

int Mission::panelAt(int x, int y) const {
    if (!_interface)
        return -1;
    for (size_t i = _play.panels.size(); i-- > 0;)
        if (_play.panels[i].at.contains(x, y))
            return int(i);
    return -1;
}

// A click on a panel's button: true if one was hit. The buttons drawn last
// are on top: those of the topmost panel under the click, or of panels
// drawn after it; a panel's own covers those under it.
bool Mission::pressButton(int x, int y, bool right, int clicks) {
    const int panel = panelAt(x, y);
    const size_t first = panel < 0 ? 0 : _play.panels[size_t(panel)].firstButton;
    for (size_t i = _play.buttons.size(); i-- > first;) {
        const PanelButton &b = _play.buttons[i];
        if (!b.at.contains(x, y))
            continue;
        const bool entry = b.action.rfind("msel", 0) == 0 && b.action.size() > 4 && std::isdigit(uint8_t(b.action[4]));
        if (right && !entry)
            return false;
        const Unit *u = _play.selectedBuilding && _world ? _world->unit(_play.selectedBuilding) : nullptr;
        if (entry && _world) {
            // A MULTISELECTION entry: right click ticks it; a click selects
            // it alone; a double click is a double click on it.
            const int id = std::atoi(b.action.c_str() + 4);
            if (right) {
                if (!_play.multiTicked.erase(id))
                    _play.multiTicked.insert(id);
            } else if (clicks >= 2) {
                doubleClicked(id);
            } else {
                selectUnits({id});
            }
        } else if (b.action == "msel-delete" && _world) {
            std::vector<int> kept;
            for (int id : _world->selection())
                if (!_play.multiTicked.count(id))
                    kept.push_back(id);
            _world->select(kept);
            _play.multiTicked.clear();
        } else if (b.action == "msel-invert" && _world) {
            std::set<int> flipped;
            for (int id : _world->selection())
                if (!_play.multiTicked.count(id))
                    flipped.insert(id);
            _play.multiTicked = std::move(flipped);
        } else if (b.action == "msel-prev" || b.action == "msel-next") {
            _play.multiPage += b.action == "msel-next" ? 1 : -1;
        } else if (b.action == "staff") {
            _play.staffView = !_play.staffView;
            _play.trainingView = false;
            _play.pickedOfficer = -1;
        } else if (b.action == "training") {
            _play.trainingView = true, _play.menuPage = 0;
        } else if (b.action == "training-close") {
            _play.trainingView = false;
        } else if (b.action.rfind("course", 0) == 0 && _fieldWork) {
            _fieldWork->train(size_t(std::atoi(b.action.c_str() + 6)));
        } else if (b.action.rfind("menu-item", 0) == 0) {
            const size_t n = size_t(std::atoi(b.action.c_str() + 9));
            _play.menuFlash = {int(n), _nowMs};
            if (_play.buildMenu) {
                const auto menu = buildMenu();
                if (n < menu.size())
                    choose(*menu[n]);
            } else if (_play.vehicleMenu && _economy) {
                const auto menu = vehicleMenu();
                if (n < menu.size())
                    _economy->orderVehicle(*menu[n]);
            }
        } else if (b.action == "menu-prev" || b.action == "menu-next") {
            _play.menuPage += b.action == "menu-next" ? 1 : -1;
        } else if (b.action == "menu-close") {
            _play.buildMenu = _play.vehicleMenu = _play.researchMenu = false;
        } else if (b.action.rfind("topic", 0) == 0 && _research) {
            const auto offered = _research->offered();
            if (const size_t topic = size_t(std::atoi(b.action.c_str() + 5)); topic < offered.size())
                _research->start(offered[topic]);
        } else if (b.action.rfind("order", 0) == 0 && _economy) {
            // A vehicle order on the yards' list: asked, then cancelled
            // (the whole cost back if a yard had started on it).
            const int order = std::atoi(b.action.c_str() + 5);
            if (_play.orderAsked == order)
                _economy->cancelVehicle(order), _play.orderAsked = 0;
            else
                _play.orderAsked = order;
        } else if (b.action.rfind("comms-", 0) == 0) {
            const int n = int(_log.size());
            const int shown = _play.commsShown < 0 || _play.commsShown >= n ? n - 1 : _play.commsShown;
            if (b.action == "comms-delete" && n > 0) {
                _log.erase(_log.begin() + shown);
                _play.commsShown = std::min(shown, int(_log.size()) - 1);
            } else if (b.action == "comms-first" && n > 0) {
                _play.commsShown = 0;
            } else if (b.action == "comms-prev" && n > 0) {
                _play.commsShown = std::max(0, shown - 1);
            } else if (b.action == "comms-next" && n > 0) {
                _play.commsShown = std::min(n - 1, shown + 1);
            } else if (b.action == "comms-last") {
                _play.commsShown = -1;
            } else if (b.action == "comms-mission") {
                _play.commandShown = true; // (the game's shows it; its close box puts it away)
            } else if (b.action == "comms-close") {
                _play.commsClosed = true;
            }
        } else if (b.action == "tri-comms") {
            _play.commsClosed = false;
        } else if (b.action == "cmd-close") {
            _play.commandShown = false;
        } else if (b.action == "cmd-prev" || b.action == "cmd-next") {
            _play.commandPage += b.action == "cmd-next" ? 1 : -1;
        } else if (b.action == "tri-zoom") {
            _tricorderZoom = (_tricorderZoom + 1) % 3;
        } else if (b.action.rfind("objupgrade:", 0) == 0) {
            // An upgrade picked on its building's page: ordered, as from the
            // build menu.
            for (const BuildingType *t : upgradesOffered())
                if (t->id == b.action.substr(11))
                    choose(*t);
        } else if (b.action == "page-prev" || b.action == "page-next") {
            // (Clamped to the pages there are when drawn.)
            int &page = _play.pagingDetails ? _play.detailsPage : _play.objectPage;
            page = std::max(0, page + (b.action == "page-next" ? 1 : -1));
        } else if (b.action.rfind("opacity:", 0) == 0) {
            // The opacity button: the panel's fading on or off (off, it's
            // straight back to opaque; 0x534400).
            PlayUi::Fade &f = _play.fades[b.action.substr(8)];
            f.on = !f.on;
            f.alpha = 255;
        } else if (b.action == "tri-ally") {
            _play.allyOpen = !_play.allyOpen, _play.allyPick = -1;
        } else if (b.action.rfind("ally-race", 0) == 0) {
            const int slot = std::atoi(b.action.c_str() + 9);
            _play.allyPick = _play.allyPick == slot ? -1 : slot;
        } else if (b.action.rfind("ally-set", 0) == 0 && _world && _play.allyPick >= 0) {
            // The player's posture towards that race (theirs unchanged);
            // set neutral, it turns hostile at their first shot.
            _sim->setPosture(_play.allyPick, std::atoi(b.action.c_str() + 8));
            _play.allyPick = -1;
        } else if (b.action == "info") {
            _play.colonyDetails = !_play.colonyDetails;
        } else if (b.action.rfind("jump", 0) == 0) {
            jumpTo(std::atoi(b.action.c_str() + 4));
        } else if (b.action == "raze" && u) {
            _play.razeAsked = u->id;
        } else if (b.action == "cancel-yes") {
            // (Only the question asked on this building's details.)
            const std::vector<int> pending = pendingBuilds();
            if (_sim && u && _play.cancelFrom == u->id && _play.colonyDetails &&
                std::find(pending.begin(), pending.end(), _play.cancelAsked) != pending.end() &&
                _sim->cancelBuild(_play.cancelAsked))
                showColony();
            _play.cancelAsked = _play.cancelFrom = 0;
        } else if (b.action == "cancel-no") {
            _play.cancelAsked = _play.cancelFrom = 0;
        } else if (b.action.rfind("cancel", 0) == 0 && u) {
            _play.cancelAsked = std::atoi(b.action.c_str() + 6);
            _play.cancelFrom = u->id;
        } else if (b.action == "raze-no") {
            _play.razeAsked = 0;
        } else if (b.action == "raze-yes" && u && _economy) {
            _play.razeAsked = 0;
            if (_sim)
                _sim->raze(u->id);
        } else if (b.action == "build") {
            _play.buildMenu = !(u && u->name == "vehicle-yard");
            _play.vehicleMenu = u && u->name == "vehicle-yard";
            _play.menuPage = 0;
        } else if (b.action == "research") {
            _play.researchMenu = true;
        } else if ((b.action == "crew-" || b.action == "crew+") && u && _economy) {
            for (size_t slot = 0; slot < colonyObjects().size() && slot < structureIds().size(); ++slot)
                if (colonyObjects()[slot] == u->id)
                    for (const ColonyStructure &c : _economy->structures())
                        if (c.id == structureIds()[slot]) {
                            const BuildingType *t = buildingType(c.type);
                            const int now = c.target < 0 ? (t ? t->crewSlots : 0) : c.target;
                            _economy->setCrewTarget(c.id, now + (b.action == "crew+" ? 1 : -1));
                        }
        } else if (b.action.rfind("officer", 0) == 0) {
            // A click picks the officer; a second on the same card brings
            // the camera to whatever they're in (docs/engines/newworlds/systems/crew.md#crew-and-efficiency).
            const int officer = std::atoi(b.action.c_str() + 7);
            if (officer == _play.pickedOfficer && _nowMs - _play.officerClickMs < 400 && _fieldWork &&
                size_t(officer) < _fieldWork->officers().size())
                if (const Unit *in = _world ? _world->unit(_fieldWork->officers()[size_t(officer)].in) : nullptr)
                    cameraTo(*in);
            _play.pickedOfficer = officer;
            _play.officerClickMs = _nowMs;
        }
        redraw();
        return true;
    }
    return false;
}

void Mission::noteSelection() {
    if (!_world)
        return;
    if (std::vector<int> sel = _world->selection(); !sel.empty())
        _play.lastPushed = std::move(sel);
    else if (_play.selectedBuilding && _world->unit(_play.selectedBuilding))
        _play.lastPushed = {_play.selectedBuilding};
    else if (_play.lastPushed.empty())
        _play.lastPushed = _play.startSet;
}

void Mission::recallGroup(int n) {
    if (!_world->selectGroup(n))
        return;
    selectUnits(_world->selection());
    if (const Unit *first = _world->unit(_world->selection().front()))
        _view.centreOn(first->x, first->y);
}

// JUMP TO, a left slot: the camera to the next of the colony's objects of
// its class (round again after the last), those being razed or destroyed
// skipped; a right slot: battle group n selected, and the camera on it.
void Mission::jumpTo(int slot) {
    if (!_world)
        return;
    if (slot >= 5) {
        recallGroup(slot - 4);
        showUnits();
        return;
    }
    const char side = this->side();
    const int race = side == 'K' ? 1 : side == 'R' ? 2 : 0;
    auto matches = [&](const Unit &u) {
        if (u.slot != _playerSlot || u.hp <= 0 || (_sim && _sim->razing(u.id)))
            return false;
        const CombatType *t = combatType(u.type);
        if (slot == 1)
            return t && (t->mask & 0x8) != 0; // the mines
        if (slot == 4)
            return t && (t->mask & 0x4440100) != 0; // fighting, science and scouting vehicles
        return u.type == kJumpIcons[race][slot];
    };
    std::vector<const Unit *> all;
    for (const Unit &u : _world->units())
        if (matches(u))
            all.push_back(&u);
    if (all.empty())
        return;
    size_t next = 0;
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i]->id == _play.jumpedTo[size_t(slot)])
            next = (i + 1) % all.size();
    _play.jumpedTo[size_t(slot)] = all[next]->id;
    _view.jumpTo(all[next]->x, all[next]->y); // (the camera only; nothing selected)
}

// A, G, S, T, P (docs/engines/newworlds/systems/interface.md#keys): the colony's vehicles of a kind selected.
void Mission::selectAllOfKind(char k) {
    if (!_world)
        return;
    std::vector<int> ids;
    for (const Unit &u : _world->units()) {
        if (u.slot != _playerSlot || u.building || u.hp <= 0)
            continue;
        const std::string &n = u.name;
        const bool artillery = n.find("artillery") != std::string::npos && n.find("defensive") == std::string::npos;
        const bool is = k == 'a'   ? n.find("apc") != std::string::npos
                        : k == 'g' ? n == "ground-scout"
                        : k == 's' ? n == "science-vehicle"
                        : k == 'p' ? artillery
                                   : (n.find("tank") != std::string::npos || n.find("battery") != std::string::npos);
        if (is)
            ids.push_back(u.id);
    }
    selectUnits(ids);
    showUnits();
}

// Shift or Ctrl + B / V: the camera on to the next of the colony's
// buildings, or of its fighting, science and scouting vehicles.
void Mission::cycleCamera(bool buildings) {
    if (!_world)
        return;
    std::vector<const Unit *> all;
    for (const Unit &u : _world->units()) {
        if (u.slot != _playerSlot || u.hp <= 0 || u.building != buildings)
            continue;
        const CombatType *t = combatType(u.type);
        if (!buildings && !(t && (t->mask & 0x4440100)))
            continue;
        all.push_back(&u);
    }
    if (all.empty())
        return;
    int &last = buildings ? _play.cycledBuilding : _play.cycledVehicle;
    size_t next = 0;
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i]->id == last)
            next = (i + 1) % all.size();
    last = all[next]->id;
    cameraTo(*all[next]);
}

// A double click on one of the player's objects (docs/engines/newworlds/systems/camera.md#cameras): a
// finished building plays its own sound (docs/engines/newworlds/systems/sound.md#sounds), from where it
// stands: full by the camera's spot, fading out 8 blocks off, panned to
// its side; only one at a time. In F1 the camera then follows it; in F2
// and F3 it stays put.
void Mission::doubleClicked(int unit) {
    const Unit *u = _world ? _world->unit(unit) : nullptr;
    if (!u || u->slot != _playerSlot)
        return;
    if (const auto [archive, stem] = buildingSound(u->type); !archive.empty() && u->built >= 1) {
        if (_mixer)
            _mixer->stop(_objectSoundHandle);
        _objectSoundHandle = playAt(archive, stem, u->x, u->y, 2);
    }
    followInF1(unit);
}

// F1's camera on to one of the player's objects, following it.
void Mission::followInF1(int unit) {
    const Unit *u = _world ? _world->unit(unit) : nullptr;
    if (!u || u->slot != _playerSlot || _view.view() != WorldView::View::kFirstPerson)
        return;
    _play.followed = unit;
    _view.startFollowing();
    const Pose at = drawnAt(*u);
    _view.follow(at.x, at.y, at.heading, u->kind.model);
}

// The camera to one of the player's objects (JUMP TO, Space): in F1 it
// follows it, as after a double click (but without the sound); else it
// centres on it.
void Mission::cameraTo(const Unit &u) {
    if (_view.view() == WorldView::View::kFirstPerson && u.slot == _playerSlot)
        followInF1(u.id);
    else
        _view.centreOn(u.x, u.y);
}

} // namespace reluva::newworlds
