// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/menus/mission_menu.h"

#include <algorithm>

namespace reluva::jedi {

namespace {

// The buttons.
constexpr int kAbort = 310;
constexpr int kNext = 320;
constexpr int kReturn = 330;
constexpr int kConfigure = 340;
constexpr int kQuit = 350;
constexpr int kDone = 500;
constexpr int kCalibrate = 510;
constexpr int kCancel = 550;

// The rows of the settings' menu.
enum Row : size_t {
    kScreenSize,
    kGraphicDetail,
    kShipDetail,
    kGamma,
    kMouseSensitivity,
    kJoystick,
    kStatusDisplay,
    kSuperShield,
    kSoundVolume,
    kMusicVolume,
    kCutSceneSoundVolume,
    kCutSceneMusicVolume,
};

// The first of the rows' own pictures, each where its row is; and the frame
// around the one chosen.
constexpr size_t kFirstRow = 5;
constexpr size_t kFrame = 51;

// A row's values: a picture for each, all in one place.
struct RowPictures {
    size_t first;
    int count;
};

constexpr RowPictures kSwitch = {36, 2};
constexpr RowPictures kLevel = {41, 10};

// By Row.
constexpr RowPictures kRowPictures[] = {
    {17, GameSettings::kMaxScreenSize + 1},
    {38, GameSettings::kMaxGraphicDetail + 1},
    {32, GameSettings::kMaxShipDetail + 1},
    {27, GameSettings::kMaxGamma + 1},
    kLevel,
    kSwitch,
    kSwitch,
    kSwitch,
    kLevel,
    kLevel,
    kLevel,
    kLevel,
};

// A volume's picture, and the volume of a picture (0x920ee, 0x910dd).
///@{
constexpr int kLoudest = kLevel.count - 1;
int levelOf(int volume) {
    return (volume * kLoudest + GameSettings::kMaxVolume / 2) / GameSettings::kMaxVolume;
}
int volumeOf(int level) {
    return (level * GameSettings::kMaxVolume + kLoudest / 2) / kLoudest;
}
///@}

// The joystick's instructions: the middle, the upper left, the lower right.
constexpr size_t kSteps[] = {3, 2, 4};

} // namespace

// 0x925eb
MissionMenu::MissionMenu(MenuScreen &screen, bool goalsReached) : Menu(screen, MenuPictures::kEscape, nullptr) {
    _buttons = {{.number = kAbort, .up = 2, .down = 1, .shown = !goalsReached},
                {.number = kNext, .up = 4, .down = 3, .shown = goalsReached},
                {.number = kReturn, .up = 6, .down = 5},
                {.number = kConfigure, .up = 8, .down = 7},
                {.number = kQuit, .up = 10, .down = 9}};
}

// 0x19c94
MissionWish MissionMenu::ask(GameSettings &settings, bool &changed) {
    const auto sure = [this](Question::About about) { return Question(_screen, about, nullptr).ask(); };
    while (!_screen.left()) {
        switch (run()) {
        case kAbort:
            if (sure(Question::About::kAbortMission))
                return MissionWish::kAbort;
            break;
        case kNext:
            if (sure(Question::About::kNextMission))
                return MissionWish::kFinish;
            break;
        case kConfigure:
            changed |= ConfigurationMenu(_screen, settings).change();
            break;
        case kQuit:
            if (sure(Question::About::kQuitMission))
                return MissionWish::kQuit;
            break;
        case kReturn:
            return MissionWish::kPlay;
        default:
            break;
        }
    }
    return MissionWish::kQuit;
}

// 0x920ee
ConfigurationMenu::ConfigurationMenu(MenuScreen &screen, GameSettings &settings)
    : Menu(screen, MenuPictures::kConfiguration, nullptr), _settings(settings) {
    static_assert(std::size(kRowPictures) == kRows);
    _buttons = {{.number = kDone, .up = 2, .down = 1}, {.number = kCalibrate, .up = 4, .down = 3}};
    _values = {GameSettings::kMaxScreenSize - settings.screenSize,
               GameSettings::kMaxGraphicDetail - settings.graphicDetail,
               GameSettings::kMaxShipDetail - settings.shipDetail,
               settings.gamma,
               settings.mouseSensitivity,
               settings.joystick ? 1 : 0,
               settings.statusDisplay ? 1 : 0,
               settings.superShield ? 1 : 0,
               levelOf(settings.soundVolume),
               levelOf(settings.musicVolume),
               levelOf(settings.cutSceneSoundVolume),
               levelOf(settings.cutSceneMusicVolume)};
}

bool ConfigurationMenu::change() {
    while (run() == kCalibrate) {
        _settings.joystick = JoystickMenu(_screen).calibrate();
        _values[kJoystick] = _settings.joystick ? 1 : 0;
        _changed = true;
        _row = 0;
    }
    return _changed;
}

// 0x91518
void ConfigurationMenu::draw(Canvas &canvas) const {
    Menu::draw(canvas);
    for (size_t i = 0; i < kRows; ++i) {
        const Delta &row = pictures()[kFirstRow + i];
        const Delta &value = pictures()[kRowPictures[i].first + size_t(_values[i])];
        canvas.draw(row);
        canvas.draw(value, row.left + 1 - value.left, row.top + 1 - value.top);
        if (i == _row) {
            const Delta &frame = pictures()[kFrame];
            canvas.draw(frame, row.left - frame.left, row.top - frame.top);
        }
    }
}

// 0x910dd
void ConfigurationMenu::apply() {
    _changed = true;
    const int value = _values[_row];
    switch (_row) {
    case kScreenSize:
        _settings.screenSize = GameSettings::kMaxScreenSize - value;
        break;
    case kGraphicDetail:
        _settings.graphicDetail = GameSettings::kMaxGraphicDetail - value;
        break;
    case kShipDetail:
        _settings.shipDetail = GameSettings::kMaxShipDetail - value;
        break;
    case kGamma:
        _settings.gamma = value;
        break;
    case kMouseSensitivity:
        _settings.mouseSensitivity = value;
        break;
    case kJoystick:
        _settings.joystick = value != 0;
        break;
    case kStatusDisplay:
        _settings.statusDisplay = value != 0;
        break;
    case kSuperShield:
        _settings.superShield = value != 0;
        break;
    case kSoundVolume:
        _settings.soundVolume = volumeOf(value);
        break;
    case kMusicVolume:
        _settings.musicVolume = volumeOf(value);
        break;
    case kCutSceneSoundVolume:
        _settings.cutSceneSoundVolume = volumeOf(value);
        break;
    default:
        _settings.cutSceneMusicVolume = volumeOf(value);
        break;
    }
}

// 0x90ca5
bool ConfigurationMenu::pressKey(uint32_t key, uint16_t /*mods*/) {
    if (key == key::kUp || key == key::kDown) {
        _row = (_row + (key == key::kUp ? kRows - 1 : 1)) % kRows;
        return true;
    }
    if (key != key::kLeft && key != key::kRight)
        return false;
    _values[_row] = std::clamp(_values[_row] + (key == key::kLeft ? -1 : 1), 0, kRowPictures[_row].count - 1);
    apply();
    return true;
}

// 0x90e91. The setting changes once the mouse is let go.
void ConfigurationMenu::pressMouse(int x, int y) {
    _isSliding = false;
    for (size_t i = 0; i < kRows; ++i) {
        if (isInside(pictures()[kFirstRow + i], x, y)) {
            _row = i;
            _isSliding = true;
            dragMouse(x);
        }
    }
}

void ConfigurationMenu::dragMouse(int x) {
    if (!_isSliding)
        return;
    const Delta &row = pictures()[kFirstRow + _row];
    const int count = kRowPictures[_row].count;
    _values[_row] = std::clamp((x - row.left) * count / std::max(row.right - row.left, 1), 0, count - 1);
}

void ConfigurationMenu::releaseMouse() {
    if (_isSliding)
        apply();
}

// 0x9240b
JoystickMenu::JoystickMenu(MenuScreen &screen) : Menu(screen, MenuPictures::kJoystick, nullptr) {
    _buttons = {{.number = kCancel, .up = 10, .down = 9}};
}

void JoystickMenu::draw(Canvas &canvas) const {
    Menu::draw(canvas);
    if (_step < std::size(kSteps))
        canvas.draw(pictures()[kSteps[_step]]);
}

// HOTKEYS.MSG has no keys for this menu's button.
bool JoystickMenu::pressKey(uint32_t key, uint16_t /*mods*/) {
    if (key == key::kSpace)
        pressJoystick();
    else if (key == key::kEscape)
        pressBriefly(button(kCancel));
    else
        return false;
    return true;
}

void JoystickMenu::pressJoystick() {
    if (++_step == std::size(kSteps))
        end(1);
}

} // namespace reluva::jedi
