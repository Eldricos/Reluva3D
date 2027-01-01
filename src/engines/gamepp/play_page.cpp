// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/play_page.h"

#include "audio/mixer.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/gamepp/commands/saved_games.h"
#include "engines/gamepp/scene/draw.h"
#include "engines/gamepp/scene/paint.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>

namespace reluva::gamepp {

namespace {

constexpr int kFrameW = 640;
constexpr int kFrameH = 480;
constexpr uint32_t kFrameMillis = 16;

// A stick held right over crosses the picture in about a second and a half.
constexpr float kPushSpeed = 420;
constexpr uint32_t kLongestPush = 100; // a load isn't a long push

// Windows' numbers for the keys that don't have them already.
std::optional<uint32_t> virtualKey(uint32_t key) {
    static const std::map<uint32_t, uint32_t> kOthers = {{key::kDelete, 0x2e},
                                                         {key::kUp, 0x26},
                                                         {key::kDown, 0x28},
                                                         {key::kLeft, 0x25},
                                                         {key::kRight, 0x27},
                                                         {key::kInsert, 0x2d},
                                                         {key::kHome, 0x24},
                                                         {key::kEnd, 0x23},
                                                         {key::kPageUp, 0x21},
                                                         {key::kPageDown, 0x22},
                                                         {key::kKpPeriod, 0x6e},
                                                         {key::kKpEnter, 0x0d},
                                                         {key::kKpPlus, 0x6b},
                                                         {key::kKpMinus, 0x6d},
                                                         {key::kKpMultiply, 0x6a},
                                                         {key::kKpDivide, 0x6f},
                                                         {key::kLShift, 0x10},
                                                         {key::kRShift, 0x10},
                                                         {key::kLCtrl, 0x11},
                                                         {key::kRCtrl, 0x11},
                                                         {key::kLAlt, 0x12},
                                                         {key::kRAlt, 0x12},
                                                         {';', 0xba},
                                                         {'=', 0xbb},
                                                         {',', 0xbc},
                                                         {'-', 0xbd},
                                                         {'.', 0xbe},
                                                         {'/', 0xbf},
                                                         {'`', 0xc0},
                                                         {'[', 0xdb},
                                                         {'\\', 0xdc},
                                                         {']', 0xdd},
                                                         {'\'', 0xde}};
    if (const auto it = kOthers.find(key); it != kOthers.end())
        return it->second;
    if (key >= 'a' && key <= 'z')
        return key - 'a' + 'A';
    if (key >= key::kF1 && key < key::kF1 + 12)
        return key - key::kF1 + 0x70;
    if (key >= key::kKp0 && key < key::kKp0 + 10)
        return key - key::kKp0 + 0x60;
    if ((key >= '0' && key <= '9') || key == key::kBackspace || key == key::kTab || key == key::kReturn ||
        key == key::kEscape || key == key::kSpace)
        return key;
    return std::nullopt;
}

} // namespace

PlayPage::PlayPage(System &system, const GameTarget &target)
    : _system(system), _folder(target.path), _saves(target.savePath), _resume(target.resumeSave),
      _masterVolume(settings::volume(target.settings, settings::kMasterVolume)), _controls(target.settings) {
}

void PlayPage::act() {
    for (const Controls::Change &c : _controls.changes()) {
        if (c.isKey) {
            _game.pressKey(c.code, c.down, _with);
            continue;
        }
        const auto button = NativeGame::Button(c.code);
        _game.pressMouse(button, c.down);
        if (button == NativeGame::Button::kRight) {
            // It turns the camera while it's held, for as far as the mouse goes.
            _turning = c.down;
            _system.setRelativeMouse(c.down);
        }
    }
}

void PlayPage::pushPointer(uint32_t milliseconds) {
    const std::array<float, 2> push = _controls.push();
    if (push[0] == 0 && push[1] == 0)
        return;
    const float by = kPushSpeed * float(std::min(milliseconds, kLongestPush)) / 1000;
    if (_turning)
        return _game.pushMouse(push[0] * by, push[1] * by);
    _pointer[0] = std::clamp(_pointer[0] + push[0] * by, 0.0f, float(kFrameW - 1));
    _pointer[1] = std::clamp(_pointer[1] + push[1] * by, 0.0f, float(kFrameH - 1));
    _game.moveMouse(_pointer[0] / (kFrameW - 1), _pointer[1] / (kFrameH - 1));
}

bool PlayPage::handle(const Event &event) {
    if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
        return false;
    const bool isMouse =
        event.type == EventType::kMouseMove || event.type == EventType::kMouseDown || event.type == EventType::kMouseUp;
    if (isMouse && !_turning) {
        _pointer = {float(event.mouseX), float(event.mouseY)};
        _game.moveMouse(_pointer[0] / (kFrameW - 1), _pointer[1] / (kFrameH - 1));
    } else if (event.type == EventType::kMouseMove) {
        _game.pushMouse(event.moveX, event.moveY);
    }
    const bool isKey = event.type == EventType::kKeyDown || event.type == EventType::kKeyUp;
    if (isKey)
        _with = {(event.mods & keymod::kShift) != 0, (event.mods & keymod::kCtrl) != 0,
                 (event.mods & keymod::kAlt) != 0};
    const bool taken = _controls.event(event);
    act();
    if (event.type == EventType::kMouseWheel && !taken)
        _game.turnWheel(event.wheelY);
    if (isKey) {
        const bool down = event.type == EventType::kKeyDown;
        const auto key = virtualKey(event.key);
        if (key && !taken && !event.repeat && !_controls.isAnActions(*key))
            _game.pressKey(*key, down, _with);
        // Windows types these too.
        if (down && (event.key == key::kBackspace || event.key == key::kReturn || event.key == key::kEscape))
            _game.type(uint8_t(event.key));
    }
    if (event.type == EventType::kTextInput)
        for (const char *c = event.text; *c; ++c)
            if (static_cast<unsigned char>(*c) < 0x80)
                _game.type(uint8_t(*c));
    return true;
}

Error PlayPage::run() {
    if (Error err = _files.open(_folder))
        return err;
    if (Error err = _game.start(_saves))
        return err;
    _controls.setKeyboard(_files.keyboard());
    _game.setNetwork({[this](uint16_t port) {
                          std::unique_ptr<net::UdpSocket> socket;
                          if (Error err = _system.openUdp(port, socket))
                              log::warning("No network: %s", err.message.c_str());
                          return socket;
                      },
                      [this](const std::string &host, uint32_t &ip) { return _system.resolveHost(host, ip); }});
    if (!_resume.empty()) {
        const std::vector<SavedGameInfo> saves = savedGames(_saves);
        if (std::none_of(saves.begin(), saves.end(), [&](const SavedGameInfo &s) { return s.id == _resume; }))
            return Error::fail("There's no saved game " + _resume);
        if (Error err = _game.resume(std::stoi(_resume)))
            return err;
    }
    _game.showMovies();
    _system.setWindowTitle("Star Wars: Force Commander");

    TextureStore textures(_files);
    gfx::Renderer3D *renderer = nullptr;
    std::unique_ptr<SceneRenderer> scene;
    Surface screen;
    if (!_system.init3D(kFrameW, kFrameH, renderer)) {
        scene = std::make_unique<SceneRenderer>(*renderer, textures);
    } else {
        if (Error err = _system.initGraphics(kFrameW, kFrameH, PixelFormat::kRGBA32))
            return err;
        screen.create(kFrameW, kFrameH, PixelFormat::kRGBA32);
    }
    _system.setMouseCursorVisible(false); // the game draws its own
    _system.setTextInput(true);

    audio::Mixer mixer(_system.audioRate());
    mixer.setMasterVolume(_masterVolume);
    const Error silent = audio::startMixerOutput(_system, mixer);
    if (silent)
        log::warning("No sound: %s", silent.message.c_str());
    else
        _game.setMixer(&mixer);

    Error failed;
    uint64_t before = _system.getMillis();
    for (bool going = true; going && !_game.ended();) {
        Event event;
        while (going && _system.pollEvent(event))
            going = handle(event);
        const uint64_t now = _system.getMillis();
        std::array<GamepadState, 2> states;
        std::array<const GamepadState *, 2> pads{};
        for (int i = 0; i < int(pads.size()); ++i)
            if (_system.readGamepad(i, states[size_t(i)]))
                pads[size_t(i)] = &states[size_t(i)];
        _controls.controllers(pads);
        act();
        pushPointer(uint32_t(now - before));
        _game.run(uint32_t(now - before));
        before = now;
        _system.setFocusPauseAllowed(!_game.isBetweenPeople());
        const std::vector<SceneView> views = _game.views();
        if (scene) {
            if (failed = scene->draw(views); failed)
                break;
        } else {
            std::fill(screen.pixels.begin(), screen.pixels.end(), uint8_t(0));
            paint(screen, views, textures);
            _system.updateScreen(screen);
        }
        _system.delayMillis(kFrameMillis);
    }
    _game.leaveOthers();
    _system.setFocusPauseAllowed(true);
    _game.setMixer(nullptr);
    if (!silent)
        _system.stopAudio();
    _system.setRelativeMouse(false);
    _system.setTextInput(false);
    _system.setMouseCursorVisible(true);
    return failed;
}

} // namespace reluva::gamepp
