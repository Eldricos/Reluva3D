// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Testbed: a built-in "game" that exercises the System interface (palette
// graphics, input, timing, audio) so the backend can be checked without any
// game data. Esc returns to the launcher, Space toggles a test tone, C
// switches between the system's pointer and a cursor of the game's own
// (System::setMouseCursor), D shows a DOS game's parts (dos_screen.h).

#include "common/maths.h"
#include "common/save_replace.h"
#include "engines/testbed/diagnostics.h"
#include "engines/testbed/dos_screen.h"
#include "graphics/cga.h"
#include "graphics/cursor.h"
#include "engines/engine.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace reluva {

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr double kPi = 3.14159265358979323846;

class TestbedEngine : public Engine {
public:
    TestbedEngine(System &system, const std::filesystem::path &savePath) : _sys(system), _savePath(savePath) {}

    ~TestbedEngine() override { cleanup(); }

    Error run() override {
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8))
            return err;
        _sys.setWindowTitle(
            "Reluva - Testbed (Esc: back, Space: tone, C: cursor, D: DOS screen, F1: report, F2: reset, "
            "F3: export)");
        _screen.create(kWidth, kHeight, PixelFormat::kCLUT8);

        const int rate = _sys.audioRate();
        _cleanupNeeded = true;
        _sys.setJoystickEventPlayers(2);
        // Audio failing is not fatal for the testbed; it just stays silent.
        const Error audioError = _sys.startAudio([this, rate](int16_t *out, int frames) {
            if (frames <= 0)
                return;
            if (_dosScreen.load()) {
                _speaker.read(out, frames, rate);
                return;
            }
            const bool on = _toneOn.load() && rate > 0;
            for (int i = 0; i < frames; ++i) {
                int16_t s = 0;
                if (on) {
                    s = static_cast<int16_t>(maths::sin(_phase) * 6000);
                    _phase += 2 * kPi * 440.0 / rate;
                    if (_phase > 2 * kPi)
                        _phase -= 2 * kPi;
                }
                out[i * 2] = s;
                out[i * 2 + 1] = s;
            }
            _audioFrames.fetch_add(uint64_t(frames), std::memory_order_relaxed);
            _audioCallbacks.fetch_add(1, std::memory_order_relaxed);
            if (on)
                _toneFrames.fetch_add(uint64_t(frames), std::memory_order_relaxed);
        });

        const uint64_t start = _sys.getMillis();
        _audioRate = audioError ? 0 : rate;
        resetDiagnostics();
        _sys.setPauseHandshake([this](bool paused) {
            const double wall = std::chrono::duration<double, std::milli>(Clock::now() - _wallStart).count();
            _pause.observe(paused, wall, _sys.getMillis(), _audioFrames.load(std::memory_order_relaxed));
            return true;
        });
        bool running = true;
        while (running) {
            Event ev;
            while (running && _sys.pollEvent(ev)) {
                observeEvent(ev);
                switch (ev.type) {
                case EventType::kQuit:
                case EventType::kReturnToLauncher:
                    running = false;
                    break;
                case EventType::kKeyDown:
                    if (ev.key == key::kEscape)
                        running = false;
                    else if (ev.key == key::kSpace && !ev.repeat && _dosScreen)
                        _speaker.play(testbed::dosTune());
                    else if (ev.key == key::kSpace && !ev.repeat)
                        _toneOn = !_toneOn;
                    else if (ev.key == 'c' && !ev.repeat)
                        toggleCursor();
                    else if (ev.key == 'd' && !ev.repeat) {
                        if (Error err = toggleDosScreen())
                            return err;
                    } else if (ev.key == key::kF1 && !ev.repeat)
                        reportDiagnostics();
                    else if (ev.key == (key::kF1 + 1) && !ev.repeat)
                        resetDiagnostics();
                    else if (ev.key == key::kF1 + 2 && !ev.repeat)
                        reportDiagnostics(true);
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
            const uint64_t t = testbed::elapsedCounter(_sys.getMillis(), start);
            drawFrame(t);
            _sys.updateScreen(_screen);
            recordFrame();
            sampleControllers();
            _sys.delayMillis(1); // vsync paces the loop; this just yields
        }

        _sys.setPauseHandshake({});
        _sys.stopAudio();
        _audioStopped = true;
        reportDiagnostics();
        cleanup();
        return Error::success();
    }

private:
    using Clock = std::chrono::steady_clock;

    Error toggleDosScreen() {
        _speaker.stop();
        _dosScreen = !_dosScreen;
        if (_dosScreen)
            _sys.setScreenShape(cga::kShapeWidth, cga::kShapeHeight);
        else
            _sys.setScreenShape(0, 0);
        return _sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8);
    }

    void cleanup() {
        if (!_cleanupNeeded)
            return;
        _sys.setPauseHandshake({});
        if (!_audioStopped)
            _sys.stopAudio();
        _sys.setJoystickEventPlayers(1);
        _sys.setMouseCursor(nullptr);
        _cleanupNeeded = false;
    }

    void resetDiagnostics() {
        _wallStart = Clock::now();
        _lastFrame = _wallStart;
        _gameStart = _sys.getMillis();
        _audioStart = _audioFrames.load(std::memory_order_relaxed);
        _callbackStart = _audioCallbacks.load(std::memory_order_relaxed);
        _toneStart = _toneFrames.load(std::memory_order_relaxed);
        _frames = _focusLost = _focusGained = _removed = _repeats = 0;
        _frameHistory = {};
        _keys.resetCounts();
        _mouse.resetCounts();
        _lastGameFrame = _gameStart;
        _largestClockGap = 0;
        _clockRegressions = 0;
        _pause = {};
        _controllers = {};
        _nextSample = _wallStart;
    }

    void recordFrame() {
        const auto now = Clock::now();
        const auto gameNow = _sys.getMillis();
        if (_frames != 0) {
            const double ms = std::chrono::duration<double, std::milli>(now - _lastFrame).count();
            _frameHistory.observe(ms);
            if (gameNow < _lastGameFrame)
                ++_clockRegressions;
            const double gameMs = double(testbed::elapsedCounter(gameNow, _lastGameFrame));
            _largestClockGap = std::max(_largestClockGap, ms - gameMs);
        }
        _lastFrame = now;
        _lastGameFrame = gameNow;
        ++_frames;
    }

    void sampleControllers() {
        const auto now = Clock::now();
        if (now < _nextSample)
            return;
        _nextSample = now + std::chrono::milliseconds(100);
        for (int player = 0; player < 2; ++player) {
            GamepadState pad;
            const bool connected = _sys.joystickEventSample(player, pad);
            const std::array<float, 7> axes{pad.axes[0], pad.axes[1], pad.axes[2], pad.axes[3],
                                            pad.axes[4], pad.axes[5], pad.clutch};
            observeController(player, 0, connected, pad.inputReady, pad.deviceInstance, axes);
            const AuxiliaryInputState *auxiliary[] = {&pad.pedals, &pad.shifter};
            for (int role = 0; role < 2; ++role) {
                const auto &aux = *auxiliary[role];
                observeController(
                    player, role + 1, connected && aux.connected, aux.inputReady, aux.deviceInstance,
                    std::span<const float>(std::data(aux.axes), size_t(std::clamp(aux.axisCount, 0, 32))));
            }
        }
    }

    void observeController(int player, int role, bool connected, bool ready, uint64_t instance,
                           std::span<const float> axes) {
        auto &history = _controllers[player][role];
        const auto changes = history.changes;
        const auto readiness = history.readyChanges;
        history.observe(connected, ready, instance, axes);
        if (changes != history.changes || readiness != history.readyChanges)
            std::fprintf(stderr, "Testbed: player=%d role=%d connected=%d instance=%llu ready=%d\n", player + 1, role,
                         int(history.connected), static_cast<unsigned long long>(history.instance), int(history.ready));
    }

    void observeEvent(const Event &ev) {
        switch (ev.type) {
        case EventType::kKeyDown:
            if (ev.repeat)
                ++_repeats;
            _keys.down(ev.key);
            break;
        case EventType::kKeyUp:
            _keys.up(ev.key);
            break;
        case EventType::kMouseDown:
            _mouse.down(ev.button);
            break;
        case EventType::kMouseUp:
            _mouse.up(ev.button);
            break;
        case EventType::kFocusLost:
            ++_focusLost;
            _keys.clear();
            _mouse.clear();
            break;
        case EventType::kFocusGained:
            ++_focusGained;
            _keys.clear();
            _mouse.clear();
            break;
        case EventType::kJoyRemoved:
            ++_removed;
            break;
        default:
            break;
        }
    }

    void reportDiagnostics(bool exportFile = false) {
        std::string report;
        bool complete = true;
        auto append = [&report, &complete](const char *format, auto... args) {
            char line[1024];
            const int length = std::snprintf(line, sizeof(line), format, args...);
            if (length >= 0 && size_t(length) < sizeof(line))
                report.append(line, size_t(length));
            else
                complete = false;
        };
        const double wall = std::chrono::duration<double>(Clock::now() - _wallStart).count();
        const double game = double(testbed::elapsedCounter(_sys.getMillis(), _gameStart)) / 1000;
        const auto audio = testbed::elapsedCounter(_audioFrames.load(std::memory_order_relaxed), _audioStart);
        const double fps = _frameHistory.fps();
        append("Testbed: report_begin version=1\n");
        append("Testbed: wall=%.3fs game=%.3fs frames=%llu fps=%.2f interval_ms min=%.3f max=%.3f "
               "audio_frames=%llu audio_rate=%d\n",
               wall, game, static_cast<unsigned long long>(_frames), fps, _frameHistory.minimum, _frameHistory.maximum,
               static_cast<unsigned long long>(audio), _audioRate);
        append("Testbed: focus_lost=%u focus_gained=%u repeats=%u held_keys=%zu held_mouse=%zu removed=%u\n",
               _focusLost, _focusGained, _repeats, _keys.held.size(), _mouse.held.size(), _removed);
        append("Testbed: intervals_lt8=%llu intervals_8_25=%llu intervals_25_100=%llu intervals_ge100=%llu "
               "largest_wall_game_gap_ms=%.3f rejected_intervals=%llu\n",
               static_cast<unsigned long long>(_frameHistory.buckets[0]),
               static_cast<unsigned long long>(_frameHistory.buckets[1]),
               static_cast<unsigned long long>(_frameHistory.buckets[2]),
               static_cast<unsigned long long>(_frameHistory.buckets[3]), _largestClockGap,
               static_cast<unsigned long long>(_frameHistory.rejected));
        append("Testbed: key_down=%u key_up=%u mouse_down=%u mouse_up=%u\n", _keys.downs, _keys.ups, _mouse.downs,
               _mouse.ups);
        append("Testbed: key_duplicate_down=%u key_unmatched_up=%u key_cleared=%u "
               "mouse_duplicate_down=%u mouse_unmatched_up=%u mouse_cleared=%u\n",
               _keys.duplicateDowns, _keys.unmatchedUps, _keys.cleared, _mouse.duplicateDowns, _mouse.unmatchedUps,
               _mouse.cleared);
        append("Testbed: audio_callbacks=%llu tone_frames=%llu tone_enabled=%d\n",
               static_cast<unsigned long long>(
                   testbed::elapsedCounter(_audioCallbacks.load(std::memory_order_relaxed), _callbackStart)),
               static_cast<unsigned long long>(
                   testbed::elapsedCounter(_toneFrames.load(std::memory_order_relaxed), _toneStart)),
               int(_toneOn.load()));
        append(
            "Testbed: pause_requests=%u completed=%u completed_wall_ms=%.3f game_ms=%llu audio_frames=%llu pending=%d\n",
            _pause.requests, _pause.completed, _pause.wallMs, static_cast<unsigned long long>(_pause.gameMs),
            static_cast<unsigned long long>(_pause.audioFrames), int(_pause.pending));
        append("Testbed: clock_regressions=%u pause_invalid_intervals=%u\n", _clockRegressions,
               _pause.invalidIntervals);
        for (int player = 0; player < 2; ++player) {
            for (int role = 0; role < 3; ++role) {
                const auto &history = _controllers[player][role];
                append("Testbed: player=%d role=%d connection_changes=%u readiness_changes=%u ready_samples=%u "
                       "suppressed=%u rejected=%u\n",
                       player + 1, role, history.changes, history.readyChanges, history.samples, history.suppressed,
                       history.rejected);
                if (history.samples != 0) {
                    for (size_t i = 0; i < history.axisCount; ++i)
                        append("Testbed: player=%d role=%d axis=%zu min=%.3f max=%.3f\n", player + 1, role, i,
                               history.minimum[i], history.maximum[i]);
                }
            }
            GamepadState pad;
            if (!_sys.joystickEventSample(player, pad)) {
                append("Testbed: player=%d disconnected\n", player + 1);
                continue;
            }
            append("Testbed: player=%d instance=%llu ready=%d wheel=%d force=%d buttons=%08x "
                   "axes=%.3f,%.3f,%.3f,%.3f,%.3f,%.3f clutch=%.3f pedals=%d shifter=%d\n",
                   player + 1, static_cast<unsigned long long>(pad.deviceInstance), int(pad.inputReady), int(pad.wheel),
                   int(pad.forceFeedback), unsigned(pad.buttons), pad.axes[0], pad.axes[1], pad.axes[2], pad.axes[3],
                   pad.axes[4], pad.axes[5], pad.clutch, int(pad.pedals.connected), int(pad.shifter.connected));
            reportAuxiliary(append, player, "pedals", pad.pedals);
            reportAuxiliary(append, player, "shifter", pad.shifter);
        }
        if (!complete) {
            std::fprintf(stderr, "Testbed: diagnostic report formatting failed\n");
            return;
        }
        append("Testbed: report_end\n");
        std::fwrite(report.data(), 1, report.size(), stderr);
        if (exportFile) {
            if (!testbed::exportReport(_savePath, report))
                std::fprintf(stderr, "Testbed: diagnostic export failed\n");
            else
                std::fprintf(stderr, "Testbed: diagnostic export saved as testbed-diagnostics.txt\n");
        }
    }

    static void reportAuxiliary(auto &append, int player, const char *role, const AuxiliaryInputState &aux) {
        if (!aux.connected)
            return;
        append("Testbed: player=%d role=%s instance=%llu ready=%d buttons=%08x axes=", player + 1, role,
               static_cast<unsigned long long>(aux.deviceInstance), int(aux.inputReady), unsigned(aux.buttons));
        for (int i = 0; i < std::clamp(aux.axisCount, 0, 32); ++i)
            append("%s%.3f", i == 0 ? "" : ",", aux.axes[i]);
        append("\n");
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
        if (_dosScreen) {
            testbed::drawDosScreen(_screen);
            _sys.setPalette(cga::kColors.data(), 0, int(cga::kColors.size()));
            drawCrosshair(15);
            return;
        }
        // Static plasma pattern in indices 0-254; animation comes purely from
        // palette cycling, the way many games of the era did it.
        if (_plasma.pixels.empty()) {
            _plasma.create(kWidth, kHeight, PixelFormat::kCLUT8);
            for (int y = 0; y < kHeight; ++y) {
                uint8_t *row = _plasma.row(y);
                for (int x = 0; x < kWidth; ++x) {
                    double v = maths::sin(x / 16.0) + maths::sin(y / 8.0) + maths::sin((x + y) / 16.0) +
                               maths::sin(maths::hypot(x - 160, y - 100) / 8.0);
                    row[x] = static_cast<uint8_t>((v + 4) / 8 * 254);
                }
            }
        }
        _screen.pixels = _plasma.pixels;

        Color pal[256];
        const double shift = t / 1000.0;
        for (int i = 0; i < 255; ++i) {
            double a = i / 254.0 * 2 * kPi + shift;
            pal[i].r = static_cast<uint8_t>(127 + 127 * maths::sin(a));
            pal[i].g = static_cast<uint8_t>(127 + 127 * maths::sin(a + 2 * kPi / 3));
            pal[i].b = static_cast<uint8_t>(127 + 127 * maths::sin(a + 4 * kPi / 3));
        }
        pal[255] = {255, 255, 255};
        _sys.setPalette(pal, 0, 256);

        drawCrosshair(255);
    }

    // At the mouse, to verify coordinate mapping.
    void drawCrosshair(uint8_t color) {
        for (int d = -4; d <= 4; ++d) {
            putPixel(_mouseX + d, _mouseY, color);
            putPixel(_mouseX, _mouseY + d, color);
        }
    }

    void putPixel(int x, int y, uint8_t c) {
        if (x >= 0 && y >= 0 && x < kWidth && y < kHeight)
            _screen.row(y)[x] = c;
    }

    System &_sys;
    std::filesystem::path _savePath;
    bool _cleanupNeeded = false;
    bool _audioStopped = false;
    Surface _screen;
    Surface _plasma;
    int _mouseX = kWidth / 2;
    int _mouseY = kHeight / 2;
    bool _customCursor = false;
    std::atomic<bool> _toneOn{false};
    std::atomic<bool> _dosScreen{false};
    audio::PCSpeaker _speaker;
    Clock::time_point _wallStart;
    Clock::time_point _lastFrame;
    uint64_t _gameStart = 0;
    uint64_t _audioStart = 0;
    uint64_t _frames = 0;
    std::atomic<uint64_t> _audioFrames{0};
    std::atomic<uint64_t> _audioCallbacks{0};
    std::atomic<uint64_t> _toneFrames{0};
    uint64_t _callbackStart = 0;
    uint64_t _toneStart = 0;
    int _audioRate = 0;
    testbed::FrameHistory _frameHistory;
    unsigned _focusLost = 0;
    unsigned _focusGained = 0;
    unsigned _removed = 0;
    unsigned _repeats = 0;
    uint64_t _lastGameFrame = 0;
    double _largestClockGap = 0;
    unsigned _clockRegressions = 0;
    std::array<std::array<testbed::ControllerHistory, 3>, 2> _controllers{};
    Clock::time_point _nextSample;
    testbed::PauseHistory _pause;
    testbed::HeldHistory<uint32_t> _keys;
    testbed::HeldHistory<MouseButton> _mouse;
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
        caps.joystickEventMode = JoystickEventMode::kNormalized;
        caps.joystickEventPlayers = 2;
        // It shows both players' controllers, pedals and shifters for checking them.
        caps.localPlayers = 2;
        caps.drivingControls = true;
        caps.minimumSafeFps = 15;
        caps.maximumSafeFps = 360; // diagnostic, wall-clock animation only
        caps.resumeRestriction = "The test bed has no saved games.";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TestbedEngine>(system, target.savePath);
    }
};

} // namespace

const MetaEngine &testbedMetaEngine() {
    static const TestbedMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
