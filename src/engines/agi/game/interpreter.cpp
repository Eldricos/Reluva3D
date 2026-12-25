// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The interpreter's cycle, its script machine, and what waits for the
// player (docs/engines/agi/games/mumg/systems/scripts.md). What each action
// and test does is in actions.cpp.

#include "engines/agi/game/interpreter.h"

#include "common/stream.h"

#include <algorithm>

namespace reluva::agi {

namespace {

constexpr uint8_t kMainScript = 0;
constexpr int kBlack = 0;
constexpr int kWhite = 15;

// What the scripts are told they run on, whose display is an EGA (0x40e3, 0x4123).
constexpr uint8_t kPC = 0;
constexpr uint8_t kTandy = 2;
constexpr uint8_t kSpeakerVoices = 1;
constexpr uint8_t kChipVoices = 3;
constexpr uint8_t kEGA = 3;

constexpr uint8_t kMostTyped = 41;
constexpr uint8_t kLastDirection = 8;
constexpr int kLastColumn = kTextColumns - 1;

} // namespace

Interpreter::Interpreter(Host &host, uint16_t seed, SoundDevice device)
    : _host(host), _dice(seed), _stage(_state, _dice, _screen), _player(device) {
}

Error Interpreter::open(const std::filesystem::path &dir) {
    if (Error err = _library.open(dir))
        return err;
    _texts = readOwnTexts(dir);
    std::vector<uint8_t> file;
    const auto read = [&](const char *name, const auto &parse) {
        if (!readFile(dir / name, file))
            return Error::fail(std::string(name) + " can't be read");
        const Error err = parse();
        return err ? Error::fail(std::string(name) + ": " + err.message) : err;
    };
    if (Error err = read(kObjectsName, [&] { return parseObjects(file, _objects); }))
        return err;
    return read(kWordsName, [&] { return parseWords(file, _words); });
}

Error Interpreter::run() {
    start();
    while (going())
        cycle();
    return _state.fault.empty() ? Error::success() : Error::fail(_state.fault);
}

// 0xf4e
void Interpreter::start() {
    _stage.setFigures(size_t(std::max(_objects.figures, 1)));
    _stage.clear();
    _screen.setTextColours(kWhite, kBlack);
    tellComputer();
    value(variable::kMostTyped) = kMostTyped;
    _state.flags[flag::kNewRoom] = true;
    _state.flags[flag::kSound] = true;
    load(ResourceType::kLogic, kMainScript);
}

// 0x1080, and 0x264f for a saved game, which may be from another computer.
void Interpreter::tellComputer() {
    const bool tandy = _player.device() == SoundDevice::kTandy;
    value(variable::kComputer) = tandy ? kTandy : kPC;
    value(variable::kVoices) = tandy ? kChipVoices : kSpeakerVoices;
    if (tandy)
        _state.flags[flag::kThreeVoices] = true;
    value(variable::kDisplay) = kEGA;
}

// 0x7e21
bool Interpreter::tick() {
    if (!going())
        return false;
    if (!_host.nextTick(_screen.surface())) {
        _ending = true;
        return false;
    }
    _askedForKey = false;
    _timesBack = 0;
    ++_ticks;
    if (!_clockStopped)
        ++_ticksOfCycle;
    if (!_clockStopped && ++_ticksOfSecond == kTicksPerSecond) {
        _ticksOfSecond = 0;
        // Seconds, minutes, hours and days.
        constexpr std::array<uint8_t, 4> kEachHas = {60, 60, 24, 0};
        for (size_t i = 0; i < kEachHas.size(); ++i) {
            uint8_t &count = value(uint8_t(variable::kSeconds + i));
            if (++count != kEachHas[i])
                break;
            count = 0;
        }
    }
    stepSound();
    return true;
}

// 0x15b
void Interpreter::cycle() {
    // At least a tick: where the script asks for none, the original goes as
    // fast as the computer does.
    const auto length = std::max<uint32_t>(value(variable::kCycleTicks), 1);
    while (_ticksOfCycle < length)
        if (!tick())
            return;
    _ticksOfCycle = 0;
    ++_cycles;

    _controllers.reset();
    _state.flags[flag::kTyped] = false;
    _state.flags[flag::kUnderstood] = false;
    takeInput();
    Figure &player = _stage.figure(0);
    uint8_t &direction = value(variable::kDirection);
    const auto steerPlayer = [&] { player.direction = direction <= kLastDirection ? direction : uint8_t(0); };
    if (_state.playerControl)
        steerPlayer();
    else
        direction = player.direction;
    _stage.steer();

    uint8_t score = value(variable::kScore);
    const bool sound = _state.flags[flag::kSound];
    runScript(kMainScript);
    if (_toGoOnWith && going())
        startInSavedGame();
    while (_roomChanged && going()) {
        _roomChanged = false;
        value(variable::kUnknownWord) = 0;
        value(variable::kEdgeFigure) = 0;
        value(variable::kFigureEdge) = 0;
        _state.flags[flag::kTyped] = false;
        score = value(variable::kScore);
        runScript(kMainScript);
    }
    if (!going())
        return;
    steerPlayer();
    if (value(variable::kScore) != score || _state.flags[flag::kSound] != sound)
        showStatus();
    value(variable::kEdgeFigure) = 0;
    value(variable::kFigureEdge) = 0;
    _state.flags[flag::kNewRoom] = false;
    _state.flags[flag::kRestarted] = false;
    _state.flags[flag::kRestored] = false;
    if (!_screen.textScreenOpen())
        _stage.step();
}

// 0x357a
void Interpreter::takeInput() {
    value(variable::kKey) = 0;
    value(variable::kUnknownWord) = 0;
    if (_menusAsked) {
        _menusAsked = false;
        openMenus();
    }
    while (const std::optional<InputEvent> event = _input.take()) {
        std::optional<uint8_t> controller;
        switch (event->kind) {
        case InputEvent::Kind::kKey:
            controller = _keys.find(event->value);
            if (!controller)
                value(variable::kKey) = uint8_t(event->value);
            break;
        case InputEvent::Kind::kDirection: {
            // The way the player already goes means to stop.
            Figure &player = _stage.figure(0);
            value(variable::kDirection) = event->value == player.direction ? uint8_t(0) : uint8_t(event->value);
            if (_state.playerControl)
                player.motion = Motion::kNormal;
            break;
        }
        case InputEvent::Kind::kController:
            controller = uint8_t(event->value);
            break;
        }
        if (controller)
            _controllers.set(*controller);
    }
}

// 0x1792
void Interpreter::changeRoom(uint8_t room) {
    stopSound();
    _input.clear();
    _stage.clear();
    _library.unloadAll();
    _state.playerControl = true;
    value(variable::kLastRoom) = value(variable::kRoom);
    value(variable::kRoom) = room;
    value(variable::kEdgeFigure) = 0;
    value(variable::kFigureEdge) = 0;
    value(variable::kPlayerView) = _stage.figure(0).view;
    _events.clear();
    loadForRoom(ResourceType::kLogic, room);
    _stage.enter(value(variable::kPlayerEdge));
    value(variable::kPlayerEdge) = edge::kNone;
    _state.flags[flag::kNewRoom] = true;
    _controllers.reset();
    showStatus();
    _roomChanged = true;
}

bool Interpreter::load(ResourceType type, uint8_t number) {
    if (_library.loaded(type, number))
        return true;
    if (const Error err = _library.load(type, number)) {
        _state.fail(err.message);
        return false;
    }
    _stage.redraw();
    return true;
}

void Interpreter::drawPicture(uint8_t number) {
    if (!_library.loaded(ResourceType::kPicture, number))
        return _state.fail("Picture " + std::to_string(number) + " is drawn, but isn't loaded.");
    _picture = number;
    _stage.drawPicture(*_library.picture(number));
}

void Interpreter::addToPicture(uint8_t view, uint8_t loop, uint8_t cel, int x, int y, uint8_t priorityAndMargin) {
    const std::shared_ptr<const View> from = _library.view(view);
    if (!from || !_library.loaded(ResourceType::kView, view) || loop >= from->loops.size() ||
        cel >= from->loops[loop].cels.size())
        return _state.fail("View " + std::to_string(view) + " has nothing to add to the picture.");
    _stage.addToPicture(from->loops[loop].cels[cel], x, y, priorityAndMargin & 0xf, priorityAndMargin >> 4);
}

void Interpreter::discard(ResourceType type, uint8_t number) {
    if (!_library.loaded(type, number))
        return _state.fail(std::string(resourceTypeName(type)) + " " + std::to_string(number) +
                           " is discarded, but isn't loaded.");
    _library.unload(type, number);
    _stage.redraw();
}

// 0x12ae
void Interpreter::runScript(uint8_t number) {
    const bool wasLoaded = _library.loaded(ResourceType::kLogic, number);
    if (!load(ResourceType::kLogic, number))
        return;
    const std::shared_ptr<const Script> script = _library.script(number);
    const Script *const caller = _script;
    _script = script.get();
    follow(*script);
    _script = caller;
    if (!wasLoaded) {
        _library.unload(ResourceType::kLogic, number);
        _stage.redraw();
    }
}

// 0x293a
void Interpreter::follow(const Script &script) {
    size_t at = 0;
    while (at < script.code.size() && !_roomChanged && going()) {
        const Instruction &instruction = script.code[at];
        size_t next = at + 1;
        switch (instruction.kind) {
        case Instruction::Kind::kAction:
            if (instruction.action->number == kReturnAction)
                return;
            act(instruction);
            break;
        case Instruction::Kind::kIf:
            if (!isTrue(instruction))
                next = script.targets[at];
            break;
        case Instruction::Kind::kGoto:
            next = script.targets[at];
            break;
        }
        if (next <= at)
            goBack();
        at = next;
    }
}

// A script can wait for a key by asking for one again and again, with the
// time going by meanwhile. And one that would never end mustn't keep the
// player from leaving.
void Interpreter::goBack() {
    constexpr int kMostTimes = 10000;
    if (_askedForKey || ++_timesBack > kMostTimes)
        tick();
}

std::string Interpreter::messageText(int number) const {
    if (!_script || number < 1 || size_t(number) > _script->logic.messages.size())
        return {};
    return _script->logic.messages[size_t(number) - 1];
}

// 0x34bb
void Interpreter::showStatus() {
    if (!_statusShown)
        return;
    constexpr int kScoreColumn = 1;
    constexpr int kSoundColumn = 30;
    const TextColours colours = _screen.textColours();
    _screen.clearCells(_statusRow, 0, _statusRow, kLastColumn, kWhite);
    _screen.setTextColours(kBlack, kWhite);
    _screen.write(_statusRow, kScoreColumn,
                  "Score:" + std::to_string(value(variable::kScore)) + " of " +
                      std::to_string(value(variable::kMostScore)) + "  ");
    _screen.write(_statusRow, kSoundColumn, _state.flags[flag::kSound] ? "Sound:on " : "Sound:off");
    _screen.setTextColours(colours);
}

void Interpreter::openMenus() {
    if (const auto chosen = _menus.choose(_screen, _stage.canvas(), _input, [this] { return tick(); }))
        _input.addController(*chosen);
    if (_statusShown)
        showStatus();
    else
        _screen.clearCells(0, 0, 0, kLastColumn, kBlack);
}

// 0x1ce6
void Interpreter::print(const std::string &message, const WindowPlace &place) {
    closeWindow();
    _screen.openWindow(message, place, *this);
    if (_state.flags[flag::kWindowStays]) {
        _state.flags[flag::kWindowStays] = false;
        return;
    }
    waitAtWindow();
    closeWindow();
}

// Whether the window was left with Enter, not Esc; one that went by itself counts as that.
bool Interpreter::waitAtWindow() {
    constexpr uint32_t kTimeUnit = kTicksPerSecond / 2;
    uint8_t &time = value(variable::kWindowTime);
    if (time == 0)
        _input.clear();
    const uint32_t end = _ticks + time * kTimeUnit;
    bool entered = true;
    while (time == 0 || _ticks < end) {
        const std::optional<uint16_t> key = _input.takeKey();
        if (key == pckey::kEnter || key == pckey::kEscape) {
            entered = time != 0 || key == pckey::kEnter;
            break;
        }
        if (!key && !tick())
            break;
    }
    time = 0;
    return entered;
}

void Interpreter::display(int row, int column, const std::string &message) {
    _screen.write(row, column, layOutText(message, kTextColumns, *this).text);
}

uint16_t Interpreter::waitForKey() {
    while (going()) {
        const std::optional<uint16_t> key = _input.takeKey();
        if (key && *key != 0)
            return *key;
        if (!key)
            tick();
    }
    return pckey::kEscape;
}

// 0xc44, 0xda9
std::string Interpreter::ask(int row, int column, const std::string &prompt, size_t most) {
    _typing = true;
    std::string line = typedLine(row, column, prompt, most);
    _typing = false;
    return line;
}

std::string Interpreter::typedLine(int row, int column, const std::string &prompt, size_t most) {
    const std::string laidOut = layOutText(prompt, kTextColumns, *this).text;
    _screen.write(row, column, laidOut);
    int cell = row * kTextColumns + column;
    for (const char character : laidOut)
        cell = character == '\n' ? (cell / kTextColumns + 1) * kTextColumns : cell + 1;
    const auto write = [&](size_t at, char character) {
        _screen.write((cell + int(at)) / kTextColumns, (cell + int(at)) % kTextColumns, {&character, 1});
    };
    const auto erase = [&](size_t at) {
        _screen.clearCell((cell + int(at)) / kTextColumns, (cell + int(at)) % kTextColumns);
    };

    most = std::min<size_t>(most, kTextColumns - 1);
    std::string typed;
    while (going()) {
        if (_cursor)
            write(typed.size(), _cursor);
        const uint16_t key = waitForKey();
        if (_cursor)
            erase(typed.size());
        const auto character = char(key & 0xff);
        if (key == pckey::kEnter)
            return typed;
        if (key == pckey::kEscape)
            break;
        if (key == pckey::kCtrlC || key == pckey::kCtrlX) {
            while (!typed.empty()) {
                typed.pop_back();
                erase(typed.size());
            }
        } else if (key == pckey::kBackspace) {
            if (!typed.empty()) {
                typed.pop_back();
                erase(typed.size());
            }
        } else if (character != 0 && typed.size() < most) {
            write(typed.size(), character);
            typed += character;
        }
    }
    return {};
}

// 0x9be
bool Interpreter::haveKey() {
    uint8_t &key = value(variable::kKey);
    if (key == 0)
        key = uint8_t(_input.takeKey().value_or(0));
    _askedForKey = key == 0;
    return key != 0;
}

// 0x1956
void Interpreter::understand(const std::string &line) {
    _state.flags[flag::kUnderstood] = false;
    _typed = findWords(line, _words);
    if (_typed.unknown)
        value(variable::kUnknownWord) = uint8_t(_typed.unknown);
    _state.flags[flag::kTyped] = !_typed.texts.empty();
}

// 0x5109
void Interpreter::playSound(uint8_t number, uint8_t doneFlag) {
    stopSound();
    _state.flags[doneFlag] = false;
    const std::shared_ptr<const Sound> sound = _library.sound(number);
    if (!sound || !_library.loaded(ResourceType::kSound, number))
        return _state.fail("Sound " + std::to_string(number) + " is played, but isn't loaded.");
    _sounding = true;
    _soundDone = doneFlag;
    _player.start(sound);
    if (_state.flags[flag::kSound])
        _host.playSound(sound);
}

void Interpreter::stopSound() {
    if (!_sounding)
        return;
    _host.stopSound();
    endSound();
}

void Interpreter::endSound() {
    _sounding = false;
    _state.flags[_soundDone] = true;
}

// A tick of the game's is three of the sound's.
void Interpreter::stepSound() {
    if (value(variable::kQuieter) != _quieter)
        _host.setQuieter(_quieter = value(variable::kQuieter));
    if (!_sounding)
        return;
    SoundPorts unheard;
    for (int i = 0; i < kSoundTicksPerSecond / kTicksPerSecond; ++i)
        _player.step(_quieter, unheard);
    if (!_player.playing())
        endSound();
    else if (!_state.flags[flag::kSound])
        stopSound();
}

uint8_t Interpreter::variable(int number) const {
    return number >= 0 && size_t(number) < _state.variables.size() ? _state.variables[size_t(number)] : uint8_t(0);
}

std::string Interpreter::string(int number) const {
    return number >= 0 && size_t(number) < _state.strings.size() ? _state.strings[size_t(number)] : std::string();
}

std::string Interpreter::commonMessage(int number) const {
    const std::shared_ptr<const Script> main = _library.script(kMainScript);
    if (!main || number < 1 || size_t(number) > main->logic.messages.size())
        return {};
    return main->logic.messages[size_t(number) - 1];
}

std::string Interpreter::word(int number) const {
    return number >= 1 && size_t(number) <= _typed.texts.size() ? _typed.texts[size_t(number) - 1] : std::string();
}

std::string Interpreter::itemName(int number) const {
    return number >= 0 && size_t(number) < _objects.items.size() ? _objects.items[size_t(number)].name : std::string();
}

} // namespace reluva::agi
