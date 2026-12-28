// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/dos/host.h"

#include "audio/mixer.h"
#include "audio/stream.h"
#include "common/stream.h"
#include "common/system.h"
#include "emulation/dos/machine.h"
#include "emulation/pc/clock.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <array>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::dos {

namespace stdfs = std::filesystem;

namespace {

// The machine runs this long between looks at the player's input.
constexpr uint64_t kSliceCycles = pc::kClockRate / 100;
// A look that took longer was a pause, or a dialog: the machine's time
// leaves it out rather than racing to catch up.
constexpr uint64_t kPausedMs = 50;
// The sound queued to play at most, in frames: more, and the machine has
// run ahead of the output, so its newest is dropped rather than heard late.
constexpr size_t kQueuedFrames = Machine::kSoundRate / 4;
// The last lines a program wrote to the console, to say why it ended.
constexpr size_t kKeptOutput = 2000;

/** The PC the game runs on, in the window. */
class Host {
public:
    Host(System &system, const HostOptions &options) : _sys(system), _options(options), _machine(settings(options)) {}

    Error run() {
        _machine.dos().output = [this](std::string_view text) { keep(text); };
        _machine.bios().output = _machine.dos().output;
        if (Error e = _machine.load())
            return e;
        if (_options.resume)
            if (Error e = resume())
                return e;
        // The game draws its own pointer, where it has one.
        _sys.setMouseCursorVisible(false);
        if (_options.mixer && (_machine.soundBlaster() || _machine.mpu401())) {
            _sound = std::make_shared<audio::QueuingStream>(Machine::kSoundRate, true);
            _soundHandle = _options.mixer->play(_sound, audio::SoundType::kEffects);
        }
        const Error e = play();
        if (_soundHandle != audio::kNoSound)
            _options.mixer->stop(_soundHandle);
        _sys.setMouseCursorVisible(true);
        return e;
    }

private:
    static Machine::Settings settings(const HostOptions &o) {
        Machine::Settings s;
        s.instructionsPerSecond = o.instructionsPerSecond;
        s.speedLimit = o.speedLimit;
        s.memoryBytes = o.memoryBytes;
        s.drives = o.drives;
        s.cdDrives = o.cdDrives;
        s.labels = o.labels;
        s.discs = o.discs;
        s.writes = o.saves;
        s.program = o.program;
        s.arguments = o.arguments;
        s.environment = o.environment;
        s.soundBlaster = o.soundBlaster;
        s.mpu401 = o.mpu401;
        s.midiInstruments = o.midiInstruments;
        s.joysticks = o.joysticks;
        s.glide = o.glide;
        return s;
    }

    Error play() {
        while (!_left && !_machine.ended()) {
            if (Error e = _machine.run(kSliceCycles))
                return Error::fail("The game stopped: " + e.message);
            hear();
            const uint64_t from = _sys.getMillis();
            look();
            joysticks();
            if (_sys.getMillis() - from >= kPausedMs)
                _machine.board().resume();
            if (Error e = show())
                return e;
        }
        if (_left) {
            keepMachine();
            return {};
        }
        const std::optional<uint8_t> code = _machine.dos().exitCode();
        if (code && *code == 0)
            return {};
        std::string said = lastLine();
        if (!code)
            return Error::fail("The game stopped with an exception it had no handler for." +
                               (said.empty() ? std::string() : "\n\nIt said: " + said) + keepReport());
        return Error::fail("The game ended with error " + std::to_string(*code) + "." +
                           (said.empty() ? std::string() : "\n\nIt said: " + said));
    }

    // The machine as the player left it, on a machine just loaded the same way.
    Error resume() {
        std::vector<uint8_t> file;
        if (!readFile(_options.machineFile, file))
            return Error::fail("The game's PC as you left it can't be read from " + _options.machineFile.string() +
                               ". Start the game instead.");
        if (Error e = _machine.restore(file))
            return Error::fail(e.message + " Start the game instead; the PC is kept again when you next quit.");
        return {};
    }

    // Written whole to a file beside it first, so a failure leaves the one
    // kept before as it was.
    void keepMachine() {
        if (!_options.keepMachine || _options.machineFile.empty())
            return;
        std::vector<uint8_t> state;
        if (Error e = _machine.save(state)) {
            _sys.showError("Keep the Machine",
                           e.message + "\n\nContinue Game comes back to the PC as it was kept before, if it was.");
            return;
        }
        std::error_code ec;
        stdfs::create_directories(_options.machineFile.parent_path(), ec);
        stdfs::path part = _options.machineFile;
        part += ".part";
        bool written = false;
        {
            std::ofstream out(part, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char *>(state.data()), std::streamsize(state.size()));
            written = bool(out);
        }
        if (written)
            stdfs::rename(part, _options.machineFile, ec);
        if (!written || ec) {
            stdfs::remove(part, ec);
            _sys.showError("Keep the Machine",
                           "The game's PC couldn't be kept in " + _options.machineFile.string() + ".");
        }
    }

    // The machine's crash report, in the game's saves for a person to send: where it is, to say so.
    std::string keepReport() const {
        const std::string &report = _machine.crashReport();
        if (report.empty() || _options.saves.empty())
            return {};
        std::error_code e;
        std::filesystem::create_directories(_options.saves, e);
        const std::filesystem::path file = _options.saves / "crash.txt";
        std::ofstream out(file, std::ios::binary);
        out << report;
        return out ? "\n\nA report of where it stopped is in " + file.string() : std::string();
    }

    void hear() {
        _made.clear();
        _machine.takeSound(_made);
        if (_options.onSound && !_made.empty())
            _options.onSound(_made);
        if (_sound && !_made.empty() && _sound->queued() / 2 < kQueuedFrames)
            _sound->queue(_made);
    }

    // The player's first controller as the game port's sticks: its left
    // stick A, its right B; south and east A's buttons, west and north B's.
    void joysticks() {
        pc::GamePort *port = _machine.gamePort();
        if (!port)
            return;
        GamepadState pad;
        if (!_sys.readGamepad(0, pad))
            pad = GamepadState{};
        for (int axis = 0; axis < pc::GamePort::kAxes; ++axis)
            port->setAxis(axis, pad.axes[axis]);
        const auto held = [&](GamepadButton b) { return (pad.buttons >> b & 1) != 0; };
        port->setButtons(uint8_t((held(kPadSouth) ? 1 : 0) | (held(kPadEast) ? 2 : 0) |
                                 (_options.joysticks > 1 && held(kPadWest) ? 4 : 0) |
                                 (_options.joysticks > 1 && held(kPadNorth) ? 8 : 0)));
    }

    void keep(std::string_view text) {
        _output.append(text);
        if (_output.size() > kKeptOutput)
            _output.erase(0, _output.size() - kKeptOutput);
    }

    // The console's last line with something on it.
    std::string lastLine() const {
        std::string s = _output;
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' '))
            s.pop_back();
        const size_t at = s.find_last_of("\r\n");
        return at == std::string::npos ? s : s.substr(at + 1);
    }

    void look() {
        Event event;
        while (_sys.pollEvent(event))
            take(event);
    }

    void take(const Event &event) {
        switch (event.type) {
        case EventType::kQuit:
        case EventType::kReturnToLauncher:
            if ((_options.keepMachine && _machine.whyNotSaved().empty()) || !_options.confirmQuit ||
                _options.confirmQuit(event.type == EventType::kReturnToLauncher))
                _left = true;
            return;
        case EventType::kFocusLost:
            releaseAll();
            return;
        case EventType::kKeyDown:
        case EventType::kKeyUp:
            if (!event.inShortcut)
                key(event.key, event.type == EventType::kKeyDown);
            return;
        case EventType::kMouseMove:
        case EventType::kMouseDown:
        case EventType::kMouseUp:
            mouse(event);
            return;
        default:
            return;
        }
    }

    // A key as the keyboard sends it: set 1's make code, held down again
    // as the keyboard repeats it, or its break code.
    void key(uint32_t key, bool down) {
        uint32_t virtualKey = 0;
        uint32_t scan = 0;
        if (!x86::windowsKey(key, virtualKey, scan))
            return;
        if (down)
            _held.insert(scan);
        else if (!_held.erase(scan))
            return;
        send(scan, down);
    }

    void send(uint32_t scan, bool down) {
        std::array<uint8_t, 2> bytes{};
        size_t n = 0;
        if (scan & 0x100)
            bytes[n++] = 0xe0;
        bytes[n++] = uint8_t((scan & 0x7f) | (down ? 0 : 0x80));
        _machine.board().keyboard.fromKeyboard(std::span<const uint8_t>(bytes.data(), n));
    }

    void releaseAll() {
        for (const uint32_t scan : _held)
            send(scan, false);
        _held.clear();
        _buttons = 0;
        _machine.mouse().setButtons(0);
    }

    void mouse(const Event &event) {
        if (_width > 0 && _height > 0)
            _machine.mouse().move((std::clamp(event.mouseX, 0, _width - 1) + 0.5) / double(_width),
                                  (std::clamp(event.mouseY, 0, _height - 1) + 0.5) / double(_height));
        if (event.type == EventType::kMouseMove)
            return;
        const int bit = event.button == MouseButton::kLeft     ? 1
                        : event.button == MouseButton::kRight  ? 2
                        : event.button == MouseButton::kMiddle ? 4
                                                               : 0;
        _buttons = uint8_t(event.type == EventType::kMouseDown ? _buttons | bit : _buttons & ~bit);
        _machine.mouse().setButtons(_buttons);
    }

    // The monitor's picture, when it changed: its mode, its colours, its pixels.
    Error show() {
        const pc::Vga::Frame frame = _machine.frame();
        if (frame.empty())
            return {};
        const bool direct = !frame.direct.empty();
        if (frame.width != _width || frame.height != _height || direct != _direct) {
            const PixelFormat format = direct ? PixelFormat::kRGBA32 : PixelFormat::kCLUT8;
            if (Error e = _sys.initGraphics(frame.width, frame.height, format))
                return e;
            _width = frame.width;
            _height = frame.height;
            _direct = direct;
            _surface.create(_width, _height, format);
            // A driver's coordinates are 640 across in the 320-pixel modes.
            _machine.mouse().setScreen(_width == 320 ? 640 : _width, _height);
            _colours.reset();
            _pixels.clear();
        }
        if (direct) {
            if (frame.direct == _pixels)
                return {};
            _pixels = frame.direct;
            for (int y = 0; y < _height; ++y) {
                uint8_t *row = _surface.row(y);
                const uint8_t *from = _pixels.data() + size_t(y) * size_t(_width) * 3;
                for (int x = 0; x < _width; ++x) {
                    std::copy_n(from + x * 3, 3, row + x * 4);
                    row[x * 4 + 3] = 0xff;
                }
            }
            _sys.updateScreen(_surface);
            return {};
        }
        bool changed = false;
        if (!_colours || *_colours != frame.colours) {
            _colours = frame.colours;
            std::array<Color, 256> palette{};
            for (size_t i = 0; i < palette.size(); ++i)
                palette[i] = {frame.colours[i][0], frame.colours[i][1], frame.colours[i][2]};
            _sys.setPalette(palette.data(), 0, int(palette.size()));
            changed = true;
        }
        if (frame.pixels != _pixels) {
            _pixels = frame.pixels;
            changed = true;
        }
        if (!changed)
            return {};
        for (int y = 0; y < _height; ++y)
            std::memcpy(_surface.row(y), _pixels.data() + size_t(y) * size_t(_width), size_t(_width));
        _sys.updateScreen(_surface);
        return {};
    }

    System &_sys;
    const HostOptions &_options;
    Machine _machine;
    std::string _output;
    std::shared_ptr<audio::QueuingStream> _sound;
    audio::SoundHandle _soundHandle = audio::kNoSound;
    std::vector<int16_t> _made;
    std::set<uint32_t> _held; // keys down, by scan code
    uint8_t _buttons = 0;
    bool _left = false;

    int _width = 0;
    int _height = 0;
    bool _direct = false; // the screen is RGBA, for a direct-colour mode
    Surface _surface;
    std::optional<std::array<std::array<uint8_t, 3>, 256>> _colours;
    std::vector<uint8_t> _pixels;
};

} // namespace

std::filesystem::path machineFile(const std::filesystem::path &saves) {
    return saves / "machine.state";
}

bool machineFileUsable(const std::filesystem::path &file) {
    std::vector<uint8_t> bytes;
    return readFile(file, bytes) && !Machine::checkSaved(bytes);
}

Error runGame(System &system, const HostOptions &options) {
    return std::make_unique<Host>(system, options)->run();
}

} // namespace reluva::dos
