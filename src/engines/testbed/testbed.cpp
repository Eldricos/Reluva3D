// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Testbed: a built-in "game" that exercises the System interface (palette
// graphics, input, timing, audio) so the backend can be checked without any
// game data. Esc returns to the launcher, Space toggles a test tone, C
// switches between the system's pointer and a cursor of the game's own
// (System::setMouseCursor).

#include "graphics/cursor.h"
#include "engines/engine.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>

namespace reluva {

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr double kPi = 3.14159265358979323846;

class TestbedEngine : public Engine {
public:
    explicit TestbedEngine(System &system) : _sys(system) {}

    Error run() override {
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8))
            return err;
        _sys.setWindowTitle("Reluva - Testbed (Esc: back, Space: tone, C: cursor, F1: report, F2: reset)");
        _screen.create(kWidth, kHeight, PixelFormat::kCLUT8);

        const int rate = _sys.audioRate();
        _sys.setJoystickEventPlayers(2);
        // Audio failing is not fatal for the testbed; it just stays silent.
        const Error audioError = _sys.startAudio([this, rate](int16_t *out, int frames) {
            _audioFrames.fetch_add(uint64_t(frames), std::memory_order_relaxed);
            const bool on = _toneOn.load();
            for (int i = 0; i < frames; ++i) {
                int16_t s = 0;
                if (on) {
                    s = static_cast<int16_t>(std::sin(_phase) * 6000);
                    _phase += 2 * kPi * 440.0 / rate;
                    if (_phase > 2 * kPi)
                        _phase -= 2 * kPi;
                }
                out[i * 2] = s;
                out[i * 2 + 1] = s;
            }
        });

        const uint64_t start = _sys.getMillis();
        _audioRate = audioError ? 0 : rate;
        resetDiagnostics();
        _sys.setPauseHandshake([this](bool paused) {
            if (paused && !_paused) {
                _paused = true;
                _pauseWall = Clock::now();
                _pauseGame = _sys.getMillis();
                _pauseAudio = _audioFrames.load(std::memory_order_relaxed);
                ++_pauseCount;
            } else if (!paused && _paused) {
                _paused = false;
                _pauseWallMs += std::chrono::duration<double, std::milli>(Clock::now() - _pauseWall).count();
                _pauseGameMs += _sys.getMillis() - _pauseGame;
                _pauseAudioFrames += _audioFrames.load(std::memory_order_relaxed) - _pauseAudio;
            }
            return true;
        });
        bool running = true;
        while (running) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                observeEvent(ev);
                switch (ev.type) {
                case EventType::kQuit:
                case EventType::kReturnToLauncher:
                    running = false;
                    break;
                case EventType::kKeyDown:
                    if (ev.key == key::kEscape)
                        running = false;
                    else if (ev.key == key::kSpace && !ev.repeat)
                        _toneOn = !_toneOn;
                    else if (ev.key == 'c' && !ev.repeat)
                        toggleCursor();
                    else if (ev.key == key::kF1 && !ev.repeat)
                        reportDiagnostics();
                    else if (ev.key == key::kF2 && !ev.repeat)
                        resetDiagnostics();
                    break;
                case EventType::kMouseMove:
                    _mouseX = ev.mouseX;
                    _mouseY = ev.mouseY;
                    break;
                default:
                    break;
                }
            }

            if (!running)
                break;
            const uint64_t t = _sys.getMillis() - start;
            drawFrame(t);
            _sys.updateScreen(_screen);
            recordFrame();
            sampleControllers();
            _sys.delayMillis(1); // vsync paces the loop; this just yields
        }

        _sys.setPauseHandshake({});
        _sys.stopAudio();
        reportDiagnostics();
        return Error::success();
    }

private:
    using Clock = std::chrono::steady_clock;

    void resetDiagnostics() {
        _wallStart = Clock::now();
        _lastFrame = _wallStart;
        _gameStart = _sys.getMillis();
        _audioStart = _audioFrames.load(std::memory_order_relaxed);
        _frames = _intervals = _focusLost = _focusGained = _removed = _repeats = 0;
        _intervalSum = _longest = 0;
        _shortest = 0;
        _fast = _normal = _slow = _stall = 0;
        _keyDown = _keyUp = _mouseDown = _mouseUp = 0;
        _lastGameFrame = _gameStart;
        _largestClockGap = 0;
        _pauseCount = 0;
        _pauseWallMs = 0;
        _pauseGameMs = _pauseAudioFrames = 0;
        _controllers = {};
        _nextSample = _wallStart;
    }

    void recordFrame() {
        const auto now = Clock::now();
        const auto gameNow = _sys.getMillis();
        if (_frames != 0) {
            const double ms = std::chrono::duration<double, std::milli>(now - _lastFrame).count();
            _shortest = _intervals == 0 ? ms : std::min(_shortest, ms);
            _longest = std::max(_longest, ms);
            _intervalSum += ms;
            if (ms < 8)
                ++_fast;
            else if (ms < 25)
                ++_normal;
            else if (ms < 100)
                ++_slow;
            else
                ++_stall;
            const double gameMs = double(gameNow - _lastGameFrame);
            _largestClockGap = std::max(_largestClockGap, ms - gameMs);
            ++_intervals;
        }
        _lastFrame = now;
        _lastGameFrame = gameNow;
        ++_frames;
    }

    struct ControllerHistory {
        bool connected = false;
        bool ready = false;
        uint64_t instance = 0;
        unsigned changes = 0;
        unsigned readyChanges = 0;
        unsigned samples = 0;
        std::array<float, 7> minimum{};
        std::array<float, 7> maximum{};
    };

    void sampleControllers() {
        const auto now = Clock::now();
        if (now < _nextSample)
            return;
        _nextSample = now + std::chrono::milliseconds(100);
        for (int player = 0; player < 2; ++player) {
            GamepadState pad;
            const bool connected = _sys.readGamepad(player, pad);
            auto &history = _controllers[player];
            const uint64_t instance = connected ? pad.deviceInstance : 0;
            const bool ready = connected && pad.inputReady;
            if (connected != history.connected || instance != history.instance) {
                ++history.changes;
                history.samples = 0;
                std::fprintf(stderr, "Testbed: player=%d connection=%d instance=%llu\\n", player + 1,
                             int(connected), static_cast<unsigned long long>(instance));
            }
            if (ready != history.ready) {
                ++history.readyChanges;
                std::fprintf(stderr, "Testbed: player=%d ready=%d\\n", player + 1, int(ready));
            }
            history.connected = connected;
            history.instance = instance;
            history.ready = ready;
            if (!ready)
                continue;
            std::array<float, 7> axes{pad.axes[0], pad.axes[1], pad.axes[2], pad.axes[3],
                                      pad.axes[4], pad.axes[5], pad.clutch};
            if (!std::all_of(axes.begin(), axes.end(), [](float value) { return std::isfinite(value); }))
                continue;
            for (size_t i = 0; i < axes.size(); ++i) {
                history.minimum[i] = history.samples == 0 ? axes[i] : std::min(history.minimum[i], axes[i]);
                history.maximum[i] = history.samples == 0 ? axes[i] : std::max(history.maximum[i], axes[i]);
            }
            ++history.samples;
        }
    }

    void observeEvent(const Event &ev) {
        switch (ev.type) {
        case EventType::kKeyDown:
            ++_keyDown;
            if (ev.repeat)
                ++_repeats;
            _heldKeys.insert(ev.key);
            break;
        case EventType::kKeyUp:
            ++_keyUp;
            _heldKeys.erase(ev.key);
            break;
        case EventType::kMouseDown:
            ++_mouseDown;
            _heldMouse.insert(ev.button);
            break;
        case EventType::kMouseUp:
            ++_mouseUp;
            _heldMouse.erase(ev.button);
            break;
        case EventType::kFocusLost:
            ++_focusLost;
            _heldKeys.clear();
            _heldMouse.clear();
            break;
        case EventType::kFocusGained:
            ++_focusGained;
            _heldKeys.clear();
            _heldMouse.clear();
            break;
        case EventType::kJoyRemoved:
            ++_removed;
            break;
        default:
            break;
        }
    }

    void reportDiagnostics() {
        const double wall = std::chrono::duration<double>(Clock::now() - _wallStart).count();
        const double game = double(_sys.getMillis() - _gameStart) / 1000;
        const auto audio = _audioFrames.load(std::memory_order_relaxed) - _audioStart;
        const double fps = _intervalSum > 0 ? 1000 * double(_intervals) / _intervalSum : 0;
        std::fprintf(stderr,
                     "Testbed: wall=%.3fs game=%.3fs frames=%llu fps=%.2f interval_ms min=%.3f max=%.3f "
                     "audio_frames=%llu audio_rate=%d\\n",
                     wall, game, static_cast<unsigned long long>(_frames), fps, _shortest, _longest,
                     static_cast<unsigned long long>(audio), _audioRate);
        std::fprintf(stderr, "Testbed: focus_lost=%u focus_gained=%u repeats=%u held_keys=%zu held_mouse=%zu removed=%u\\n",
                     _focusLost, _focusGained, _repeats, _heldKeys.size(), _heldMouse.size(), _removed);
        std::fprintf(stderr,
                     "Testbed: intervals_lt8=%u intervals_8_25=%u intervals_25_100=%u intervals_ge100=%u "
                     "largest_wall_game_gap_ms=%.3f\\n",
                     _fast, _normal, _slow, _stall, _largestClockGap);
        std::fprintf(stderr, "Testbed: key_down=%u key_up=%u mouse_down=%u mouse_up=%u\\n", _keyDown, _keyUp,
                     _mouseDown, _mouseUp);
        std::fprintf(stderr,
                     "Testbed: pause_requests=%u completed_wall_ms=%.3f game_ms=%llu audio_frames=%llu pending=%d\\n",
                     _pauseCount, _pauseWallMs, static_cast<unsigned long long>(_pauseGameMs),
                     static_cast<unsigned long long>(_pauseAudioFrames), int(_paused));
        for (int player = 0; player < 2; ++player) {
            const auto &history = _controllers[player];
            std::fprintf(stderr, "Testbed: player=%d connection_changes=%u readiness_changes=%u ready_samples=%u\\n",
                         player + 1, history.changes, history.readyChanges, history.samples);
            if (history.samples != 0) {
                for (size_t i = 0; i < history.minimum.size(); ++i)
                    std::fprintf(stderr, "Testbed: player=%d axis=%zu min=%.3f max=%.3f\\n", player + 1, i,
                                 history.minimum[i], history.maximum[i]);
            }
            GamepadState pad;
            if (!_sys.readGamepad(player, pad)) {
                std::fprintf(stderr, "Testbed: player=%d disconnected\\n", player + 1);
                continue;
            }
            std::fprintf(stderr,
                         "Testbed: player=%d instance=%llu ready=%d wheel=%d force=%d buttons=%08x "
                         "axes=%.3f,%.3f,%.3f,%.3f,%.3f,%.3f clutch=%.3f pedals=%d shifter=%d\\n",
                         player + 1, static_cast<unsigned long long>(pad.deviceInstance), int(pad.inputReady),
                         int(pad.wheel), int(pad.forceFeedback), unsigned(pad.buttons), pad.axes[0], pad.axes[1],
                         pad.axes[2], pad.axes[3], pad.axes[4], pad.axes[5], pad.clutch, int(pad.pedals.connected),
                         int(pad.shifter.connected));
            reportAuxiliary(player, "pedals", pad.pedals);
            reportAuxiliary(player, "shifter", pad.shifter);
        }
    }

    static void reportAuxiliary(int player, const char *role, const AuxiliaryInputState &aux) {
        if (!aux.connected)
            return;
        std::fprintf(stderr, "Testbed: player=%d role=%s instance=%llu ready=%d buttons=%08x axes=", player + 1,
                     role, static_cast<unsigned long long>(aux.deviceInstance), int(aux.inputReady),
                     unsigned(aux.buttons));
        for (int i = 0; i < std::clamp(aux.axisCount, 0, 32); ++i)
            std::fprintf(stderr, "%s%.3f", i == 0 ? "" : ",", aux.axes[i]);
        std::fprintf(stderr, "\\n");
    }

    // Switches between the system's pointer and the testbed's own: an arrow
    // in two colours, drawn here, with its hotspot at its tip.
    void toggleCursor() {
        _customCursor = !_customCursor;
        if (!_customCursor) {
            _sys.setMouseCursor(nullptr);
            return;
        }
        static const char *const kArrow[] = {
            "X.........", "XX........", "XOX.......", "XOOX......", "XOOOX.....", "XOOOOX....",
            "XOOOOOX...", "XOOOOOOX..", "XOOOOOOOX.", "XOOOOOXXXX", "XOOXOOX...", "XOX.XOOX..",
            "XX..XOOX..", "X....XOOX.", ".....XOOX.", "......XX..",
        };
        constexpr int kW = 10;
        constexpr int kH = 16;
        uint8_t pixels[kW * kH];
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                pixels[y * kW + x] = kArrow[y][x] == 'X' ? 1 : kArrow[y][x] == 'O' ? 2 : 0;
        uint8_t palette[768] = {};
        palette[3] = 20, palette[4] = 20, palette[5] = 60;   // 1: the outline, dark blue
        palette[6] = 255, palette[7] = 200, palette[8] = 40; // 2: the inside, amber
        const Cursor c = cursor::fromIndexed(pixels, kW, kH, kW, palette, 0, 0, 0);
        _sys.setMouseCursor(&c);
    }

    void drawFrame(uint64_t t) {
        // Static plasma pattern in indices 0-254; animation comes purely from
        // palette cycling, the way many games of the era did it.
        if (_plasma.pixels.empty()) {
            _plasma.create(kWidth, kHeight, PixelFormat::kCLUT8);
            for (int y = 0; y < kHeight; ++y) {
                uint8_t *row = _plasma.row(y);
                for (int x = 0; x < kWidth; ++x) {
                    double v = std::sin(x / 16.0) + std::sin(y / 8.0) + std::sin((x + y) / 16.0) +
                               std::sin(std::hypot(x - 160, y - 100) / 8.0);
                    row[x] = static_cast<uint8_t>((v + 4) / 8 * 254);
                }
            }
        }
        _screen.pixels = _plasma.pixels;

        Color pal[256];
        const double shift = t / 1000.0;
        for (int i = 0; i < 255; ++i) {
            double a = i / 254.0 * 2 * kPi + shift;
            pal[i].r = static_cast<uint8_t>(127 + 127 * std::sin(a));
            pal[i].g = static_cast<uint8_t>(127 + 127 * std::sin(a + 2 * kPi / 3));
            pal[i].b = static_cast<uint8_t>(127 + 127 * std::sin(a + 4 * kPi / 3));
        }
        pal[255] = {255, 255, 255};
        _sys.setPalette(pal, 0, 256);

        // Crosshair at the mouse in colour 255, to verify coordinate mapping.
        for (int d = -4; d <= 4; ++d) {
            putPixel(_mouseX + d, _mouseY, 255);
            putPixel(_mouseX, _mouseY + d, 255);
        }
    }

    void putPixel(int x, int y, uint8_t c) {
        if (x >= 0 && y >= 0 && x < kWidth && y < kHeight)
            _screen.row(y)[x] = c;
    }

    System &_sys;
    Surface _screen;
    Surface _plasma;
    int _mouseX = kWidth / 2;
    int _mouseY = kHeight / 2;
    bool _customCursor = false;
    std::atomic<bool> _toneOn{false};
    Clock::time_point _wallStart, _lastFrame;
    uint64_t _gameStart = 0, _audioStart = 0, _frames = 0, _intervals = 0;
    std::atomic<uint64_t> _audioFrames{0};
    int _audioRate = 0;
    double _intervalSum = 0, _shortest = 0, _longest = 0;
    unsigned _focusLost = 0, _focusGained = 0, _removed = 0, _repeats = 0;
    unsigned _fast = 0, _normal = 0, _slow = 0, _stall = 0;
    unsigned _keyDown = 0, _keyUp = 0, _mouseDown = 0, _mouseUp = 0;
    uint64_t _lastGameFrame = 0;
    double _largestClockGap = 0;
    std::array<ControllerHistory, 2> _controllers{};
    Clock::time_point _nextSample, _pauseWall;
    uint64_t _pauseGame = 0, _pauseAudio = 0, _pauseGameMs = 0, _pauseAudioFrames = 0;
    double _pauseWallMs = 0;
    unsigned _pauseCount = 0;
    bool _paused = false;
    std::set<uint32_t> _heldKeys;
    std::set<MouseButton> _heldMouse;
    double _phase = 0; // audio thread only
};

class TestbedMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "testbed"; }
    const char *name() const override { return "Testbed"; }

    // The testbed needs no files; the launcher starts it directly.
    std::vector<DetectedGame> detect(const std::filesystem::path &) const override { return {}; }

    GameplayCapabilities gameplayCapabilities(const std::string &) const override {
        GameplayCapabilities caps;
        caps.manualPause = true;
        caps.minimumSafeFps = 15;
        caps.maximumSafeFps = 360; // diagnostic, wall-clock animation only
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &) const override {
        return std::make_unique<TestbedEngine>(system);
    }
};

} // namespace

const MetaEngine &testbedMetaEngine() {
    static const TestbedMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
