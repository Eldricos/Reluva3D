// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sparkal/host/player.h"

#include "audio/mixer.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/win32.h"
#include "common/types.h"
#include "engines/sparkal/host/game_process.h"

#include <algorithm>
#include <utility>

namespace reluva::sparkal {

namespace {

int64_t steadyMillis() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

} // namespace

Player::Player(std::filesystem::path gameDir, std::filesystem::path saveFolder, audio::Mixer *mixer, Renderer renderer,
               x86::DirectPlay::Network network, bool glideOnGpu)
    : _gameDir(std::move(gameDir)), _saveFolder(std::move(saveFolder)), _mixer(mixer), _renderer(renderer),
      _network(std::move(network)), _glideOnGpu(glideOnGpu) {
}

Player::~Player() {
    // Asked to close first, so the game ends as on Windows; stopped only if
    // it hasn't in a few seconds. Held, it couldn't: no hold after this.
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_pauseGate)
            _pauseGate->close();
        _closing = true;
        ++_closesAsked;
        _dialogAnswered.notify_all();
    }
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (std::chrono::steady_clock::now() < giveUp) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            if (_finished || !_game)
                break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        _dialogAnswered.notify_all(); // a dialog waiting is cancelled
        if (_game) {
            _game->cpu().requestStop();
            _game->process().requestExit(); // for a thread waiting for a message
        }
    }
    if (_thread.joinable())
        _thread.join();
}

void Player::start() {
    _thread = std::thread([this] { work(); });
}

void Player::askToClose() {
    std::lock_guard<std::mutex> lock(_mutex);
    ++_closesAsked;
}

void Player::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
    _events.push_back(event);
    if (event.type == EventType::kKeyDown)
        _keysDown[event.key] = event;
    else if (event.type == EventType::kKeyUp)
        _keysDown.erase(event.key);
    else if (event.type == EventType::kMouseDown)
        _buttonsDown[event.button] = event;
    else if (event.type == EventType::kMouseUp)
        _buttonsDown.erase(event.button);
}

bool Player::driving() const {
    const int64_t asked = _keysAsked;
    return asked >= 0 && steadyMillis() - asked < 500;
}

bool Player::suspend(bool hold) {
    std::shared_ptr<x86::PauseGate> gate;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        gate = _pauseGate;
        if (!gate || _finished)
            return !hold;
        if (!hold) {
            gate->resume();
            return true;
        }
        if (_inSession)
            return false;
        // Taken by the game thread before it stops (beforeSuspension).
        for (auto &[key, down] : _keysDown) {
            Event up = down;
            up.type = EventType::kKeyUp;
            _events.push_back(up);
        }
        for (auto &[button, down] : _buttonsDown) {
            Event up = down;
            up.type = EventType::kMouseUp;
            _events.push_back(up);
        }
        _keysDown.clear();
        _buttonsDown.clear();
    }
    return gate->suspend(std::chrono::milliseconds(500));
}

void Player::gamepad(int index, const GamepadState *pad) {
    if (index < 0 || index >= int(_pads.size()))
        return;
    std::lock_guard<std::mutex> lock(_mutex);
    _pads[size_t(index)].connected = pad != nullptr;
    if (pad)
        _pads[size_t(index)].state = *pad;
}

bool Player::frame(std::vector<uint32_t> &pixels, int &width, int &height) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_frameNumber == _frameTaken)
        return false;
    _frameTaken = _frameNumber;
    pixels = _frame;
    width = _width;
    height = _height;
    return true;
}

bool Player::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock<std::mutex> lock(_mutex);
    return _frameReady.wait_for(lock, most, [this] {
        return _frameNumber != _frameTaken || _finished || _dialog.has_value() || _help.has_value();
    });
}

uint64_t Player::framesShown() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _frameNumber;
}

bool Player::pointerShown() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _pointerShown;
}

Cursor Player::pointerPicture(uint64_t &changes) {
    std::lock_guard<std::mutex> lock(_mutex);
    changes = _pointerChanges;
    return _pointerPicture;
}

bool Player::finished(bool &ended, std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    ended = _ended;
    error = _error;
    return _finished;
}

std::string Player::takeOutput() {
    std::lock_guard<std::mutex> lock(_mutex);
    std::string out;
    out.swap(_output);
    return out;
}

std::optional<x86::Win32Process::FileDialog> Player::fileDialog() {
    std::lock_guard<std::mutex> lock(_mutex);
    return std::exchange(_dialog, std::nullopt);
}

void Player::answerFileDialog(std::optional<std::string> name) {
    std::lock_guard<std::mutex> lock(_mutex);
    _dialogAnswer = std::move(name);
    _dialogOpen = false;
    _dialogAnswered.notify_all();
}

std::optional<std::filesystem::path> Player::helpFile() {
    std::lock_guard<std::mutex> lock(_mutex);
    return std::exchange(_help, std::nullopt);
}

void Player::helpClosed() {
    std::lock_guard<std::mutex> lock(_mutex);
    _helpOpen = false;
    _dialogAnswered.notify_all();
}

void Player::showHelp(std::filesystem::path file) {
    std::unique_lock<std::mutex> lock(_mutex);
    _help = std::move(file);
    _helpOpen = true;
    _frameReady.notify_all();
    _dialogAnswered.wait(lock, [this] { return !_helpOpen || _closing || _stopping; });
    _helpOpen = false;
    _help.reset();
}

void Player::work() {
    GameProcess game(_gameDir, _saveFolder, {}, _renderer);
    offerPads(game); // it looks for joysticks as it starts
    game.directPlay().network = _network;
    x86::Win32Process &process = game.process();
    process.output = [this](const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    glide::Glide2Dll *glide = game.glide();
    if (glide && _glideOnGpu) {
        // On this thread, which the game's Glide calls come from.
        std::string error;
        if (!game.drawGlideOnGpu(error))
            process.output("Glide drawn in software: " + error);
    }
    gl::OpenGLDll *openGl = game.openGl();
    game.directX().presented = [this, glide, openGl](const x86::DirectX::Frame &f) {
        // While Glide's window is open the monitor shows the Voodoo board's
        // output, passed through its cable, not the Windows card's; while
        // OpenGL draws in the game's window, the window shows its frames.
        if ((glide && glide->core().pipeline().isOpen()) || (openGl && openGl->drawing())) {
            drain();
            return;
        }
        show(f.pixels, f.width, f.height, f.x, f.y);
    };
    // A 3D renderer's frame, kRGBA32, shown over the whole screen.
    auto showSurface = [this](const Surface &frame) {
        if (frame.w <= 0 || frame.h <= 0)
            return;
        // kRGBA32's bytes, R, G, B, A, to 0xAARRGGBB, opaque.
        std::vector<uint32_t> pixels(size_t(frame.w) * size_t(frame.h));
        for (int y = 0; y < frame.h; ++y) {
            const uint8_t *row = frame.pixels.data() + size_t(y) * size_t(frame.pitch);
            for (int x = 0; x < frame.w; ++x, row += 4)
                pixels[size_t(y) * size_t(frame.w) + size_t(x)] =
                    0xff000000u | uint32_t(row[0]) << 16 | uint32_t(row[1]) << 8 | row[2];
        }
        show(std::move(pixels), frame.w, frame.h, 0, 0);
    };
    if (glide) {
        glide->core().onSwap = [glide, showSurface] {
            Surface frame;
            glide->core().pipeline().present(frame);
            showSurface(frame);
        };
    }
    if (openGl) {
        openGl->onSwap = [showSurface](const gl::Framebuffer &buffers) {
            Surface frame;
            buffers.present(frame);
            showSurface(frame);
        };
    }
    // Windows' file dialog, modal: the game waits for the engine's answer,
    // Cancel if the player leaves meanwhile.
    process.fileDialog = [this](const x86::Win32Process::FileDialog &d) {
        std::unique_lock<std::mutex> lock(_mutex);
        _dialog = d;
        _dialogOpen = true;
        _dialogAnswer.reset();
        _frameReady.notify_all();
        _dialogAnswered.wait(lock, [this] { return !_dialogOpen || _closing || _stopping; });
        _dialogOpen = false;
        _dialog.reset();
        return std::exchange(_dialogAnswer, std::nullopt);
    };
    // F1's help, which Windows shows in a viewer of its own: here over the
    // game, which waits for it to close, as in full screen the game was
    // left for the viewer.
    process.help = [this, &process](const x86::Win32Process::HelpRequest &r) {
        std::filesystem::path file = process.hostPath(r.file, false);
        std::error_code ec;
        if (!file.empty() && std::filesystem::is_regular_file(file, ec))
            showHelp(std::move(file));
    };
    // The menus wait for messages: the input is taken then too, and the
    // network answered.
    process.idle = [this, &game] {
        drain();
        game.directPlay().update();
    };
    process.beforeSuspension = [this] { drain(); };
    game.cpu().nativeTrace = [this](x86::Cpu &, const std::string &name) {
        if (name.ends_with("!GetKeyState"))
            _keysAsked = steadyMillis();
    };
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = &game;
        _pauseGate = process.suspensionHandle();
        if (_stopping) {
            game.cpu().requestStop();
            process.requestExit();
        }
    }
    const audio::SoundHandle sound =
        _mixer ? _mixer->playOutput(game.directSound().output(), audio::SoundType::kEffects) : audio::kNoSound;
    Error e = game.load();
    uint32_t exitCode = 0;
    if (!e)
        e = game.run(exitCode);
    if (_mixer)
        _mixer->stop(sound);
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _game = nullptr;
        _finished = true;
        _ended = !e || process.exited.has_value();
        if (e && !_ended && !_stopping)
            _error = e.message;
    }
    _frameReady.notify_all();
}

void Player::show(std::vector<uint32_t> pixels, int width, int height, int x, int y) {
    // No more than a 60 Hz display would show, as the flips that waited
    // for its vertical blank; a late frame doesn't hurry the next.
    {
        using namespace std::chrono;
        constexpr auto kFrame = duration_cast<steady_clock::duration>(duration<double>(1.0 / 60));
        const auto now = steady_clock::now();
        if (_nextFlip > now)
            std::this_thread::sleep_until(_nextFlip);
        _nextFlip = std::max(_nextFlip, now) + kFrame;
    }
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _frame = std::move(pixels);
        _width = width;
        _height = height;
        _frameX = x;
        _frameY = y;
        ++_frameNumber;
    }
    _frameReady.notify_all();
    drain();
}

void Player::offerPads(GameProcess &game) {
    std::array<std::pair<bool, GamepadState>, x86::Joysticks::kConnectable> now;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        for (size_t i = 0; i < _pads.size(); ++i)
            now[i] = {_pads[i].connected, _pads[i].state};
    }
    x86::Joysticks &joysticks = game.joysticks();
    for (size_t i = 0; i < now.size(); ++i) {
        const auto &[connected, pad] = now[i];
        Pad &p = _pads[i];
        if (connected != p.given || (connected && pad.name != p.givenName)) {
            const x86::Joysticks::Device device = x86::Joysticks::fromGamepad(pad);
            joysticks.connect(int(i), connected ? &device : nullptr);
            p.given = connected;
            p.givenName = pad.name;
        }
        if (connected)
            joysticks.set(int(i), x86::Joysticks::stateOf(pad));
    }
}

void Player::drain() {
    std::deque<Event> events;
    bool close = false;
    int frameX = 0;
    int frameY = 0;
    GameProcess *game = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        game = _game;
        if (!game)
            return;
        events.swap(_events);
        _inSession = game->directPlay().inSession();
        _pointerShown = game->pointerShown();
        // The process keeps each picture where it is, so one not seen
        // before is a new one.
        if (const Cursor *picture = game->process().cursorPicture(); picture != _pointerSeen) {
            _pointerSeen = picture;
            _pointerPicture = picture ? *picture : Cursor{};
            ++_pointerChanges;
        }
        close = _closesSent < _closesAsked;
        _closesSent = _closesAsked;
        frameX = _frameX;
        frameY = _frameY;
    }
    x86::Win32Process &p = game->process();
    if (close)
        p.postMessage(p.mainWindow(), 0x10, 0, 0); // WM_CLOSE
    offerPads(*game);
    for (const Event &ev : events) {
        switch (ev.type) {
        case EventType::kMouseMove:
            p.mouseMoveTo(frameX + ev.mouseX, frameY + ev.mouseY);
            break;
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            const int button = ev.button == MouseButton::kLeft     ? 0
                               : ev.button == MouseButton::kRight  ? 1
                               : ev.button == MouseButton::kMiddle ? 2
                                                                   : -1;
            p.mouseMoveTo(frameX + ev.mouseX, frameY + ev.mouseY);
            if (button >= 0)
                p.mouseButton(button, ev.type == EventType::kMouseDown);
            break;
        }
        case EventType::kKeyDown:
        case EventType::kKeyUp: {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (x86::windowsKey(ev.key, vk, scan))
                p.key(vk, scan, ev.type == EventType::kKeyDown);
            break;
        }
        default:
            break;
        }
    }
}

} // namespace reluva::sparkal
