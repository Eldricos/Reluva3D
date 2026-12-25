// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Saving a game and loading one, with the list to choose from
// (docs/engines/agi/games/mumg/systems/saving.md).

#include "engines/agi/game/interpreter.h"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace reluva::agi {

namespace {

constexpr int kBlack = 0;
constexpr int kWhite = 15;

constexpr uint8_t kUp = 1;
constexpr uint8_t kDown = 5;

} // namespace

// 0x6fd6
void Interpreter::keepEvent(const SavedEvent &event) {
    if (!_state.flags[flag::kKeepsNoEvents])
        _events.push_back(event);
}

bool Interpreter::loadForRoom(ResourceType type, uint8_t number) {
    using Kind = SavedEvent::Kind;
    constexpr std::array<Kind, kResourceTypes.size()> kKinds = {Kind::kLoadLogic, Kind::kLoadPicture, Kind::kLoadView,
                                                                Kind::kLoadSound};
    // A script counts each time, anything else once (0x117d, 0x39f5).
    if (type == ResourceType::kLogic || !_library.loaded(type, number))
        keepEvent({kKinds[size_t(type)], number});
    return load(type, number);
}

// 0x2751
void Interpreter::saveGame() {
    stopSound();
    if (!_saves.usable())
        return;
    _clockStopped = true;
    if (const std::optional<int> slot = chooseSlot(true))
        if (_saves.write(*slot, gameNow()))
            tell("The game couldn't be saved.\nEnter: go on without.");
    closeWindow();
    _clockStopped = false;
}

// 0x2510
void Interpreter::restoreGame() {
    stopSound();
    if (!_saves.usable())
        return;
    _clockStopped = true;
    if (const std::optional<int> slot = chooseSlot(false)) {
        SavedGame game;
        // The original gives up altogether here.
        if (_saves.read(_gameId, *slot, game))
            tell("This game can't be read.\nIts file is damaged.\nEnter: go on without.");
        else if (const Error err = goBackTo(game))
            _state.fail("The saved game can't be gone on with: " + err.message);
    }
    closeWindow();
    _clockStopped = false;
}

// A saved game has no menus, and is found by what the game calls itself. The
// first script gives both in its first cycle, so that goes by before this.
void Interpreter::startInSavedGame() {
    const int number = *std::exchange(_toGoOnWith, std::nullopt);
    SavedGame game;
    Error err = _saves.read(_gameId, number, game);
    if (!err)
        err = goBackTo(game);
    if (err)
        return _state.fail("The saved game can't be gone on with: " + err.message);
    _slotsListed = true;
    _saveName = game.description;
}

void Interpreter::tell(const std::string &message) {
    closeWindow();
    _screen.openWindow(message, {}, *this);
    waitAtWindow();
    closeWindow();
}

// 0x8739. Only the first time is there a list: from then on the player's
// game is known by its name.
std::optional<int> Interpreter::chooseSlot(bool toSave) {
    if (_saveName.empty()) {
        _state.fail("The scripts save or load a game without a name (set.simple), which can't be done yet.");
        return std::nullopt;
    }
    const auto all = _saves.slots(_gameId);
    std::vector<SaveFolder::Slot> slots;
    std::ranges::copy_if(all, std::back_inserter(slots), [&](const auto &slot) { return toSave || slot.taken; });

    const bool firstTime = !_slotsListed;
    _slotsListed = true;
    if (!firstTime || slots.empty()) {
        const auto called = [&](const std::string &name) {
            const auto it = std::ranges::find(slots, name, &SaveFolder::Slot::description);
            return it == slots.end() ? std::nullopt : std::optional(it->number);
        };
        const std::optional<int> own = called(_saveName);
        const std::optional<int> found = own || !toSave ? own : called({});
        if (found || !toSave)
            return found;
    }
    const std::optional<size_t> chosen = chooseFrom(slots, firstTime ? _texts.chooseSave : _texts.replaceSave);
    if (!chosen)
        return std::nullopt;
    if (!toSave)
        _saveName = slots[*chosen].description;
    return slots[*chosen].number;
}

std::optional<size_t> Interpreter::chooseFrom(const std::vector<SaveFolder::Slot> &slots, const std::string &message) {
    constexpr int kWidth = 34;
    constexpr int kLinesAbove = 5;
    constexpr char kPointer = 0x1a;
    closeWindow();
    WindowPlace place;
    place.width = kWidth;
    place.lines = kLinesAbove + int(slots.size());
    const Rect cells = _screen.openWindow(message, place, *this);
    const int firstRow = cells.top + kLinesAbove;
    const TextColours colours = _screen.textColours();
    _screen.setTextColours(kBlack, kWhite);
    // The last one saved is where the pointer starts.
    size_t chosen = 0;
    for (size_t i = 0; i < slots.size(); ++i) {
        _screen.write(firstRow + int(i), cells.left, " - " + slots[i].description);
        if (slots[i].taken && (!slots[chosen].taken || slots[i].time > slots[chosen].time))
            chosen = i;
    }
    const auto point = [&](char with) { _screen.write(firstRow + int(chosen), cells.left, {&with, 1}); };
    point(kPointer);

    std::optional<bool> sure;
    while (!sure && going()) {
        const std::optional<InputEvent> event = _input.take();
        if (!event) {
            tick();
        } else if (event->kind == InputEvent::Kind::kKey) {
            if (event->value == pckey::kEnter || event->value == pckey::kEscape)
                sure = event->value == pckey::kEnter;
        } else if (event->kind == InputEvent::Kind::kDirection && (event->value == kUp || event->value == kDown)) {
            point(' ');
            chosen = (chosen + (event->value == kUp ? slots.size() - 1 : 1)) % slots.size();
            point(kPointer);
        }
    }
    _screen.setTextColours(colours);
    closeWindow();
    return sure.value_or(false) ? std::optional(chosen) : std::nullopt;
}

SavedGame Interpreter::gameNow() {
    SavedGame game;
    game.description = _saveName;
    game.gameId = _gameId;
    game.variables = _state.variables;
    game.gameFlags = _state.flags;
    game.strings = _state.strings;
    game.playerControl = _state.playerControl;
    game.ticks = _ticks;
    game.picture = _picture;
    game.horizon = _stage.horizon();
    game.block = _stage.block();
    for (size_t i = 0; i < _stage.figures(); ++i)
        game.figures.push_back(_stage.figure(uint8_t(i)));
    game.keys = _keys.all();
    game.text = {_screen.textColours().foreground,
                 _screen.textColours().background != 0,
                 false,
                 _typingRow,
                 _cursor,
                 _statusShown,
                 _statusRow,
                 _screen.pictureRow()};
    game.items = _objects.items;
    game.mostEvents = _mostEvents;
    game.events = _events;
    for (const uint8_t number : _library.loadedOf(ResourceType::kLogic))
        game.starts.push_back({number, 0});
    return game;
}

// 0x25c2, 0x6741
Error Interpreter::goBackTo(const SavedGame &game) {
    if (game.figures.size() != _stage.figures())
        return Error::fail("it has another number of figures");
    if (std::ranges::any_of(game.starts, [](const SavedStart &start) { return start.offset != 0; }))
        return Error::fail("a script of its starts in the middle, which can't be done yet");

    _state.variables = game.variables;
    _state.flags = game.gameFlags;
    _state.strings = game.strings;
    _state.playerControl = game.playerControl;
    _ticks = game.ticks;
    _keys = KeyMap(game.keys);
    _cursor = game.text.cursor;
    _statusShown = game.text.statusShown;
    _statusRow = game.text.statusRow;
    _typingRow = game.text.typingRow;
    _screen.setPictureRow(game.text.pictureRow);
    _screen.setTextColours(game.text.foreground, game.text.onWhite ? kWhite : kBlack);
    _objects.items = game.items;
    _mostEvents = game.mostEvents;
    _events = game.events;
    _picture = game.picture;
    tellComputer();

    _library.unloadAll();
    _stage.setHorizon(game.horizon);
    _stage.setBlock(game.block);
    _stage.startRestoring(game.figures);
    for (const SavedEvent &event : game.events)
        if (const Error err = doAgain(event))
            return err;
    _stage.finishRestoring(game.figures, [this](uint8_t view) {
        return _library.loaded(ResourceType::kView, view) ? _library.view(view) : nullptr;
    });
    _stage.showPicture();
    showStatus();
    _state.flags[flag::kRestored] = true;
    _controllers.reset();
    // The scripts go on from the start of a cycle, as in a new room.
    _roomChanged = true;
    return Error::success();
}

Error Interpreter::doAgain(const SavedEvent &event) {
    using Kind = SavedEvent::Kind;
    const auto &added = event.added;
    switch (event.kind) {
    case Kind::kLoadLogic:
        load(ResourceType::kLogic, event.number);
        break;
    case Kind::kLoadView:
        load(ResourceType::kView, event.number);
        break;
    case Kind::kLoadPicture:
        load(ResourceType::kPicture, event.number);
        break;
    case Kind::kLoadSound:
        load(ResourceType::kSound, event.number);
        break;
    case Kind::kDrawPicture:
        drawPicture(event.number);
        break;
    case Kind::kAddToPicture:
        addToPicture(added[0], added[1], added[2], added[3], added[4], added[5]);
        break;
    case Kind::kDiscardPicture:
        discard(ResourceType::kPicture, event.number);
        break;
    case Kind::kDiscardView:
        discard(ResourceType::kView, event.number);
        break;
    case Kind::kOverlayPicture:
        return Error::fail("it draws a picture over another, which can't be done yet");
    }
    return _state.fault.empty() ? Error::success() : Error::fail(_state.fault);
}

} // namespace reluva::agi
