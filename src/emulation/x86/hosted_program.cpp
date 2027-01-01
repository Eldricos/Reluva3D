// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/hosted_program.h"

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kWmClose = 0x10;

uint64_t ticks() {
    using namespace std::chrono;
    return uint64_t(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
}

int buttonOf(MouseButton button) {
    return button == MouseButton::kLeft     ? 0
           : button == MouseButton::kRight  ? 1
           : button == MouseButton::kMiddle ? 2
                                            : -1;
}

} // namespace

HostedProgram::HostedProgram() : HostedProgram(Options()) {
}

HostedProgram::HostedProgram(Options options) : _options(std::move(options)) {
}

HostedProgram::~HostedProgram() {
    if (_options.closeWait.count() > 0) {
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _closing = true;
            if (_process)
                _process->closeSuspension(); // a paused program would never take the close
        }
        const auto giveUp = std::chrono::steady_clock::now() + _options.closeWait;
        std::unique_lock<std::mutex> lock(_mutex);
        _frameReady.wait_until(lock, giveUp, [this] { return _finished || !_process; });
    }
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
        if (_process) {
            // It took the close for itself and went on.
            _forced = _options.closeWait.count() > 0;
            stop();
        }
    }
    if (_thread.joinable())
        _thread.join();
}

void HostedProgram::stop() {
    _cpu->requestStop();
    _process->closeSuspension(); // a paused program would never stop
    if (_options.closeWait.count() > 0)
        _process->requestExit(); // for a thread waiting for a message
}

HostedProgram::Hosting::~Hosting() {
    if (!_owner)
        return;
    HostedProgram &h = *_owner;
    {
        std::lock_guard<std::mutex> lock(h._mutex);
        h._process->closeSuspension();
        h._exited = h._process->exited.has_value();
        h._process = _before;
        if (h._process)
            h._process->setSpeed(h._speed); // changed while the other ran
        h._cpu = _cpuBefore;
        h._joysticks = _joysticksBefore;
        // Stopped while the one after it ran: this one stops too.
        if (h._stopping && h._process)
            h.stop();
    }
    h._frameReady.notify_all(); // a close waited for is over
}

void HostedProgram::start(std::function<Error()> body) {
    _thread = std::thread([this, body = std::move(body)] {
        const Error e = body();
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _process = nullptr;
            _finished = true;
            _ended = !e || _exited;
            if (e && !_ended && !_stopping)
                _error = e.message;
        }
        _frameReady.notify_all();
    });
}

HostedProgram::Hosting HostedProgram::host(Win32Process &process, Cpu &cpu, DirectX *directX, Joysticks *joysticks) {
    process.output = [this](const std::string &text) {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_output.size() < (1u << 20))
            _output += text + (text.empty() || text.back() != '\n' ? "\n" : "");
    };
    if (directX)
        directX->presented = [this](const DirectX::Frame &f) { presented(f); };
    process.idle = [this] {
        drain();
        if (afterIdle)
            afterIdle();
    };
    process.beforeSuspension = [this] { drain(); };
    std::lock_guard<std::mutex> lock(_mutex);
    Hosting hosting(this, _process, _cpu, _joysticks);
    process.setSpeed(_speed);
    _process = &process;
    _cpu = &cpu;
    _joysticks = joysticks;
    if (_stopping)
        stop();
    return hosting;
}

void HostedProgram::presented(const DirectX::Frame &f) {
    if (_options.pace) {
        _options.pace();
    } else if (_options.framesPerSecond) {
        // A late frame doesn't make the next ones hurry. A game whose pace
        // is its frames' keeps to the speed by the cap's.
        double speed = 1;
        {
            std::lock_guard<std::mutex> lock(_mutex);
            speed = _speed;
        }
        const FrameRate rate = speed == 1
                                   ? FrameRate::whole(_options.framesPerSecond)
                                   : FrameRate{uint32_t(std::lround(_options.framesPerSecond * speed * 100)), 100};
        if (const uint64_t wait = _pacer.wait(ticks(), rate))
            std::this_thread::sleep_for(std::chrono::nanoseconds(wait));
        _pacer.submitted(ticks(), rate);
    }
    show({f.pixels, f.width, f.height, f.x, f.y, f.scene, f.scale, f.fine, f.drawn, f.gamma, f.looked});
}

void HostedProgram::show(Frame frame) {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _frame = std::move(frame);
        ++_frameNumber;
    }
    _frameReady.notify_all();
    drain();
}

bool HostedProgram::forced() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _forced;
}

void HostedProgram::input(const Event &event) {
    std::lock_guard<std::mutex> lock(_mutex);
    _events.push_back(event);
}

bool HostedProgram::frame(Frame &out) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_frameNumber == _frameTaken)
        return false;
    _frameTaken = _frameNumber;
    out = _frame;
    return true;
}

bool HostedProgram::waitForFrame(std::chrono::milliseconds most) {
    std::unique_lock<std::mutex> lock(_mutex);
    return _frameReady.wait_for(lock, most, [this] { return _frameNumber != _frameTaken || _finished; });
}

uint64_t HostedProgram::framesShown() {
    std::lock_guard<std::mutex> lock(_mutex);
    return _frameNumber;
}

bool HostedProgram::finished(bool &ended, std::string &error) {
    std::lock_guard<std::mutex> lock(_mutex);
    ended = _ended;
    error = _error;
    return _finished;
}

std::string HostedProgram::takeOutput() {
    std::lock_guard<std::mutex> lock(_mutex);
    std::string out;
    out.swap(_output);
    return out;
}

void HostedProgram::setSpeed(double rate) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (rate == _speed)
        return;
    _speed = rate;
    if (_process)
        _process->setSpeed(rate);
}

bool HostedProgram::pause(bool suspend) {
    std::shared_ptr<PauseGate> gate;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_process && !_finished && !_stopping)
            gate = _process->suspensionHandle();
    }
    if (!gate)
        return !suspend;
    if (suspend)
        return gate->suspend(std::chrono::milliseconds(500));
    gate->resume();
    return true;
}

void HostedProgram::releaseHeld() {
    Win32Process &p = *_process;
    for (const auto &[vk, scan] : _heldKeys)
        p.key(vk, scan, false);
    _heldKeys.clear();
    for (size_t i = 0; i < _heldButtons.size(); ++i)
        if (_heldButtons[i])
            p.mouseButton(int(i), false);
    _heldButtons.fill(false);
    _pendingX = _pendingY = 0;
    if (_joysticks) {
        _pad = Joysticks::State();
        _joysticks->set(0, _pad);
    }
}

void HostedProgram::moveTo(const Event &ev, int left, int top) {
    Win32Process &p = *_process;
    const bool moved = _options.pointer == Pointer::kMoved ||
                       (_options.pointer == Pointer::kAtFrame && _options.pointerShown && !_options.pointerShown());
    if (!moved) {
        p.mouseMoveTo(left + ev.mouseX, top + ev.mouseY);
        return;
    }
    if (ev.type != EventType::kMouseMove)
        return;
    // Whole pixels, the fractions kept for later.
    _pendingX += ev.moveX;
    _pendingY += ev.moveY;
    const int dx = int(std::trunc(_pendingX));
    const int dy = int(std::trunc(_pendingY));
    _pendingX -= float(dx);
    _pendingY -= float(dy);
    if (dx || dy)
        p.mouseMoveTo(p.cursorX + dx, p.cursorY + dy);
}

void HostedProgram::drain() {
    std::deque<Event> events;
    bool close = false;
    int frameX = 0;
    int frameY = 0;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        events.swap(_events);
        close = _closing && !_closeSent;
        frameX = _frame.x;
        frameY = _frame.y;
    }
    if (!_process)
        return;
    Win32Process &p = *_process;
    if (close) {
        _closeSent = true;
        p.postMessage(p.mainWindow(), kWmClose, 0, 0);
    }
    if (beforeInput)
        beforeInput();
    if (events.empty())
        return;
    int left = frameX;
    int top = frameY;
    if (_options.pointer == Pointer::kInWindow) {
        left = top = 0;
        if (const auto area = p.clientArea(p.mainWindow())) {
            left = (*area)[0];
            top = (*area)[1];
        }
    }
    for (const Event &ev : events) {
        switch (ev.type) {
        case EventType::kFocusLost:
        case EventType::kFocusGained:
            if (_options.releaseOnFocus)
                releaseHeld();
            break;
        case EventType::kMouseMove:
            moveTo(ev, left, top);
            break;
        case EventType::kMouseDown:
        case EventType::kMouseUp: {
            moveTo(ev, left, top); // where it was pressed, as the pointer is there
            const int button = buttonOf(ev.button);
            if (button >= 0) {
                _heldButtons[size_t(button)] = ev.type == EventType::kMouseDown;
                p.mouseButton(button, ev.type == EventType::kMouseDown);
            }
            break;
        }
        case EventType::kMouseWheel:
            p.mouseWheel(ev.wheelY * 120); // Windows' WHEEL_DELTA a notch
            break;
        case EventType::kKeyDown:
        case EventType::kKeyUp: {
            uint32_t vk = 0;
            uint32_t scan = 0;
            if (windowsKey(ev.key, vk, scan)) {
                if (ev.type == EventType::kKeyDown)
                    _heldKeys[vk] = scan;
                else
                    _heldKeys.erase(vk);
                p.key(vk, scan, ev.type == EventType::kKeyDown);
            }
            break;
        }
        case EventType::kJoyAxis:
            if (!_joysticks)
                break;
            if (ev.joyAxis >= 0 && ev.joyAxis < int(_pad.axes.size()))
                _pad.axes[size_t(ev.joyAxis)] = uint16_t(std::clamp(ev.joyValue, -32768, 32767) + 32768);
            _joysticks->set(0, _pad);
            break;
        case EventType::kJoyButtonDown:
        case EventType::kJoyButtonUp:
            if (!_joysticks)
                break;
            if (ev.joyButton >= 0 && ev.joyButton < 32) {
                const uint32_t bit = 1u << ev.joyButton;
                _pad.buttons = ev.type == EventType::kJoyButtonDown ? _pad.buttons | bit : _pad.buttons & ~bit;
            }
            _joysticks->set(0, _pad);
            break;
        case EventType::kJoyHat: {
            if (!_joysticks)
                break;
            // Hundredths of a degree clockwise from ahead, a diagonal between.
            const bool up = ev.joyHat & joyhat::kUp;
            const bool right = ev.joyHat & joyhat::kRight;
            const bool down = ev.joyHat & joyhat::kDown;
            const bool left = ev.joyHat & joyhat::kLeft;
            _pad.pov = up && right     ? 4500
                       : down && right ? 13500
                       : down && left  ? 22500
                       : up && left    ? 31500
                       : up            ? 0
                       : right         ? 9000
                       : down          ? 18000
                       : left          ? 27000
                                       : Joysticks::kPovCentred;
            _joysticks->set(0, _pad);
            break;
        }
        case EventType::kJoyRemoved: // let go: centred, nothing held
            if (!_joysticks)
                break;
            _pad = Joysticks::State();
            _joysticks->set(0, _pad);
            break;
        default:
            break;
        }
    }
}

} // namespace reluva::x86
