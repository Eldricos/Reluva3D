// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/play_page.h"

#include "audio/mixer.h"
#include "common/log.h"
#include "engines/gamepp/scene/draw.h"
#include "engines/gamepp/scene/paint.h"

#include <memory>
#include <optional>

namespace reluva::gamepp {

namespace {

constexpr int kFrameW = 640;
constexpr int kFrameH = 480;
constexpr uint32_t kFrameMillis = 16;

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

bool PlayPage::handle(const Event &event) {
    switch (event.type) {
    case EventType::kQuit:
    case EventType::kReturnToLauncher:
        return false;
    case EventType::kMouseMove:
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        if (!_turning)
            _game.moveMouse(float(event.mouseX) / (kFrameW - 1), float(event.mouseY) / (kFrameH - 1));
        else if (event.type == EventType::kMouseMove)
            _game.pushMouse(event.moveX, event.moveY);
        const bool down = event.type == EventType::kMouseDown;
        if (event.type == EventType::kMouseMove)
            break;
        if (event.button == MouseButton::kLeft)
            _game.pressMouse(NativeGame::Button::kLeft, down);
        else if (event.button == MouseButton::kMiddle)
            _game.pressMouse(NativeGame::Button::kMiddle, down);
        else if (event.button == MouseButton::kRight) {
            _game.pressMouse(NativeGame::Button::kRight, down);
            // It turns the camera while it's held, for as far as the mouse goes.
            _turning = down;
            _system.setRelativeMouse(down);
        }
        break;
    }
    case EventType::kMouseWheel:
        _game.turnWheel(event.wheelY);
        break;
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        const bool down = event.type == EventType::kKeyDown;
        if (const auto key = virtualKey(event.key); key && !event.repeat)
            _game.pressKey(*key, down,
                           {(event.mods & keymod::kShift) != 0, (event.mods & keymod::kCtrl) != 0,
                            (event.mods & keymod::kAlt) != 0});
        // Windows types these too.
        if (down && (event.key == key::kBackspace || event.key == key::kReturn || event.key == key::kEscape))
            _game.type(uint8_t(event.key));
        break;
    }
    case EventType::kTextInput:
        for (const char *c = event.text; *c; ++c)
            if (static_cast<unsigned char>(*c) < 0x80)
                _game.type(uint8_t(*c));
        break;
    default:
        break;
    }
    return true;
}

Error PlayPage::run() {
    if (Error err = _files.open(_folder))
        return err;
    if (Error err = _game.start(_saves))
        return err;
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
        _game.run(uint32_t(now - before));
        before = now;
        const std::vector<SceneView> views = _game.scene().views();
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
    _game.setMixer(nullptr);
    if (!silent)
        _system.stopAudio();
    _system.setRelativeMouse(false);
    _system.setTextInput(false);
    _system.setMouseCursorVisible(true);
    return failed;
}

} // namespace reluva::gamepp
