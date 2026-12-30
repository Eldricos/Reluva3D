// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/host.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/system.h"
#include "emulation/x86/content_patch.h"
#include "emulation/x86/win16.h"
#include "emulation/x86/win16_gdi.h"
#include "emulation/x86/win16_multimedia.h"
#include "emulation/x86/win16_user.h"
#include "engines/simant/controls.h"
#include "engines/simant/game_folders.h"
#include "engines/simant/help.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <vector>

namespace reluva::simant {

namespace {

constexpr uint32_t kMemory = 16 << 20;
// How often input is looked for and the screen shown while the program runs.
constexpr uint64_t kLookEveryMs = 5;
constexpr uint64_t kShowEveryMs = 15;
// The window is shown again after this long even if nothing in it changed.
constexpr uint64_t kShowAgainMs = 100;
// Asking for the time this often in one millisecond is waiting for it to pass.
constexpr int kAsksWhileWaiting = 64;

/** The computer the game runs on. */
class Host {
public:
    Host(System &system, const HostOptions &options)
        : _sys(system), _options(options), _folders(options.game, options.saves, options.content.layers),
          _gdi(_process, options.width, options.height), _controls(options.settings) {
        _help.setWords(options.helpWords);
        if (options.codePage) {
            _gdi.codePage = *options.codePage;
            _user.typedCodePage = options.codePage;
        }
    }

    Error run() {
        if (Error e = load())
            return e;
        // With a translation, letters come typed, by the player's own layout.
        if (_user.typedCodePage)
            _sys.setTextInput(true);
        const Error e = _process.run();
        if (_user.typedCodePage)
            _sys.setTextInput(false);
        _sys.setMouseCursor(nullptr);
        _sys.setMouseCursorVisible(true);
        return _left ? Error::success() : e;
    }

    // The program loaded and patched, ready to run.
    Error load() {
        const auto file = fs::findFile(_options.game, kProgram);
        std::vector<uint8_t> program;
        if (!file || !readFile(*file, program))
            return Error::fail(std::string(kProgram) + " is missing from the game's folder.");
        if (Error e = _sys.initGraphics(_options.width, _options.height, PixelFormat::kCLUT8))
            return e;
        connect();
        const std::vector<uint8_t> bytes = program;
        if (!_options.program.empty())
            program = _options.program;
        if (Error e = _process.load(std::move(program), std::string(kGameFolder) + "\\" + kProgram))
            return e;
        // Its code is only ever the release's, as a mod's patches change it.
        if (Error e = x86::applyContentPatches(_cpu, *_process.program(), "simantw.exe", bytes,
                                               _options.content.patches, nullptr))
            return e;
        return Error::success();
    }

    /** Its byte at a patch's address (`segment` << 16 | offset), once loaded. */
    Error loadedByte(uint32_t address, uint8_t &out) {
        const x86::NeLoader::Module *program = _process.program();
        const uint32_t number = address >> 16;
        if (!program || number == 0 || number > program->selectors.size())
            return Error::fail("No segment " + std::to_string(number) + " in " + kProgram);
        const uint8_t *at = _cpu.at(x86::farPointer(program->selectors[number - 1], uint16_t(address)), 1);
        if (!at)
            return Error::fail("Past the end of segment " + std::to_string(number));
        out = *at;
        return Error::success();
    }

private:
    void connect() {
        _process.mapPath = [this](const std::string &path, bool forWriting) {
            auto found = _folders.find(hostName(path), forWriting);
            if (found && !forWriting && _options.opened)
                _options.opened(*found);
            return found;
        };
        _process.listedFolders = [this](const std::string &path) { return _folders.list(hostName(path)); };
        _started = _sys.getMillis();
        _user.clock = [this] { return uint32_t(_sys.getMillis() - _started); };
        _user.pump = [this](bool wait, int milliseconds) { pump(wait, milliseconds); };
        _user.showCursor = [this](const std::optional<Cursor> &cursor) {
            _cursor = cursor;
            showPointer();
        };
        _user.moveCursor = [this](Point to) {
            _pointer = to;
            _drawnPointer = true;
            showPointer();
        };
        _user.help = [this](const std::string &path, uint16_t command, uint32_t number) {
            return showHelp(path, command, number);
        };
        _controls.key = [this](uint8_t key, uint8_t scan, bool down, bool inShortcut) {
            _user.key(key, scan, down, inShortcut);
        };
        _controls.button = [this](int button, bool down) { _user.mouseButton(button, down); };
        if (_options.mixer)
            _multimedia = std::make_unique<x86::Win16Multimedia>(_process, _user, *_options.mixer, _options.makeSynth);
    }

    // A path the program names, in UTF-8: a name typed with a translation
    // is in its code page.
    std::string hostName(const std::string &path) const {
        return _options.codePage ? text::codePageToUtf8(path, *_options.codePage) : path;
    }

    // Called whenever the program asks for a message or the time, which may
    // be thousands of times a second.
    void pump(bool wait, int milliseconds) {
        const uint64_t from = _sys.getMillis();
        if (!wait) {
            if (from != _askedAt) {
                _askedAt = from;
                _asks = 0;
            } else if (++_asks > kAsksWhileWaiting) {
                _sys.delayMillis(1);
            }
            if (from - _lookedAt >= kLookEveryMs)
                look();
            return;
        }
        do {
            if (look())
                return;
            _sys.delayMillis(1);
        } while (!_cpu.isStopping() && (milliseconds < 0 || _sys.getMillis() - from < uint64_t(milliseconds)));
    }

    // True if there was input for the program.
    bool look() {
        _lookedAt = _sys.getMillis();
        _input = false;
        Event event;
        while (_sys.pollEvent(event))
            take(event);
        GamepadState pad;
        const bool hasPad = _sys.readGamepad(pad);
        _controls.update(hasPad ? &pad : nullptr, _user.takesKeys(), _lookedAt);
        show();
        return _input;
    }

    void take(const Event &event) {
        _input = true;
        switch (event.type) {
        case EventType::kQuit:
        case EventType::kReturnToLauncher:
            leave(event);
            return;
        case EventType::kFocusLost:
            _controls.release();
            return;
        case EventType::kTextInput:
            _user.typed(event.text);
            return;
        case EventType::kMouseMove:
        case EventType::kMouseDown:
        case EventType::kMouseUp:
            // A button is pressed where the program put the pointer, until the mouse moves.
            if (event.type == EventType::kMouseMove || !_drawnPointer) {
                _pointer = Point(std::clamp(event.mouseX, 0, _options.width - 1),
                                 std::clamp(event.mouseY, 0, _options.height - 1));
                _user.mouseMove(_pointer);
            }
            if (event.type == EventType::kMouseMove) {
                if (_drawnPointer) {
                    _drawnPointer = false;
                    showPointer();
                }
                return;
            }
            break;
        default:
            break;
        }
        _controls.event(event, _user.takesKeys(), _lookedAt);
    }

    // True if the player does leave.
    bool leave(const Event &event) {
        if (_options.confirmQuit && !_options.confirmQuit(event.type == EventType::kReturnToLauncher))
            return false;
        _left = true;
        _cpu.abort("The player left");
        return true;
    }

    // The program waits meanwhile. False if there's no such help.
    bool showHelp(const std::string &path, uint16_t command, uint32_t number) {
        if (command == Help::kQuit)
            return true; // it closes with the player
        const auto file = _folders.find(_process.fullPath(path), false);
        const Error error = file ? _help.open(*file, command, number) : Error::fail(path + " is missing.");
        if (error) {
            _sys.showError("SimAnt's help can't be shown", error.message);
            return false;
        }
        _controls.release();
        Surface game;
        game.create(_options.width, _options.height, PixelFormat::kRGBA32);
        for (int y = 0; y < game.h; ++y)
            for (int x = 0; x < game.w; ++x) {
                const uint32_t color = _gdi.palette().colors()[_gdi.screen().row(y)[x]];
                uint8_t *p = game.row(y) + size_t(x) * 4;
                p[0] = uint8_t(color);
                p[1] = uint8_t(color >> 8);
                p[2] = uint8_t(color >> 16);
                p[3] = 255;
            }
        if (const Error e = _sys.initGraphics(_options.width, _options.height, PixelFormat::kRGBA32)) {
            _cpu.abort(e.message);
            return false;
        }
        _sys.setMouseCursor(nullptr);
        _sys.setMouseCursorVisible(true);
        _pointer = _help.read(_sys, game, _pointer, [this](const Event &event) { return leave(event); });
        if (_user.typedCodePage)
            _sys.setTextInput(true); // the help's viewer turns it off
        if (const Error e = _sys.initGraphics(_options.width, _options.height, PixelFormat::kCLUT8)) {
            _cpu.abort(e.message);
            return false;
        }
        _shownAt.reset(); // the palette is to be set again
        _drawnPointer = false;
        showPointer();
        _user.mouseMove(_pointer);
        return true;
    }

    // The system's pointer, but where the program has moved it (the arrow
    // keys do) there's one drawn in the picture: the system's stays put.
    void showPointer() {
        _sys.setMouseCursor(_cursor && !_cursor->empty() ? &*_cursor : nullptr);
        _sys.setMouseCursorVisible(_cursor && !_drawnPointer);
        _changed = true;
    }

    void show() {
        const uint64_t now = _sys.getMillis();
        if (_shownAt && now - *_shownAt < kShowEveryMs)
            return;
        const Surface &screen = _gdi.screen();
        const auto &colors = _gdi.palette().colors();
        if (!_shownAt || colors != _colors) {
            _colors = colors;
            std::array<Color, 256> palette;
            for (size_t i = 0; i < palette.size(); ++i)
                palette[i] = {uint8_t(colors[i]), uint8_t(colors[i] >> 8), uint8_t(colors[i] >> 16)};
            _sys.setPalette(palette.data(), 0, int(palette.size()));
            _changed = true;
        }
        const auto width = size_t(_options.width);
        _shown.resize(width * size_t(_options.height));
        for (int y = 0; y < _options.height; ++y) {
            uint8_t *row = &_shown[size_t(y) * width];
            if (std::memcmp(row, screen.row(y), width) != 0) {
                std::memcpy(row, screen.row(y), width);
                _changed = true;
            }
        }
        if (!_changed && now - *_shownAt < kShowAgainMs)
            return;
        _changed = false;
        _shownAt = now;
        if (!_drawnPointer) {
            _sys.updateScreen(screen);
            return;
        }
        Surface picture;
        picture.create(_options.width, _options.height, PixelFormat::kCLUT8);
        for (int y = 0; y < _options.height; ++y)
            std::memcpy(picture.row(y), screen.row(y), width);
        drawPointer(picture);
        _sys.updateScreen(picture);
    }

    void drawPointer(Surface &picture) const {
        if (!_cursor)
            return;
        // Windows' arrow, where the program has none of its own.
        static constexpr std::array<const char *, 12> kArrow = {"#",        "##",     "#.#",     "#..#",
                                                                "#...#",    "#....#", "#.....#", "#......#",
                                                                "#...####", "#.##.#", "##  #.#", "#    ##"};
        constexpr uint8_t kBlack = 0; // Windows' own, always in these slots
        constexpr uint8_t kWhite = 255;
        const auto plot = [&](int x, int y, uint8_t color) {
            if (x >= 0 && y >= 0 && x < picture.w && y < picture.h)
                picture.row(y)[x] = color;
        };
        if (_cursor->empty()) {
            for (int y = 0; y < int(kArrow.size()); ++y)
                for (int x = 0; kArrow[size_t(y)][x]; ++x)
                    if (const char c = kArrow[size_t(y)][x]; c != ' ')
                        plot(_pointer.x + x, _pointer.y + y, c == '#' ? kBlack : kWhite);
            return;
        }
        for (int y = 0; y < _cursor->h; ++y)
            for (int x = 0; x < _cursor->w; ++x)
                if (const uint8_t *p = _cursor->pixel(x, y); p[3] >= 128)
                    plot(_pointer.x + x - _cursor->hotX, _pointer.y + y - _cursor->hotY,
                         _gdi.palette().nearest(uint32_t(p[0] | p[1] << 8 | p[2] << 16)));
    }

    System &_sys;
    const HostOptions &_options;
    GameFolders _folders;
    x86::Cpu16 _cpu{kMemory};
    x86::Win16Process _process{_cpu};
    x86::Win16Gdi _gdi;
    x86::Win16User _user{_process, _gdi};
    std::unique_ptr<x86::Win16Multimedia> _multimedia;
    Controls _controls;
    Help _help;

    uint64_t _started = 0;
    uint64_t _askedAt = 0;
    int _asks = 0;
    uint64_t _lookedAt = 0;
    bool _input = false;
    bool _left = false;

    std::optional<uint64_t> _shownAt;
    bool _changed = true;
    std::vector<uint8_t> _shown;
    std::array<uint32_t, 256> _colors{};
    std::optional<Cursor> _cursor = Cursor{}; // empty: the usual arrow
    Point _pointer;
    bool _drawnPointer = false;
};

} // namespace

Error runGame(System &system, const HostOptions &options) {
    return std::make_unique<Host>(system, options)->run();
}

Error loadedByte(System &system, const HostOptions &options, uint32_t address, uint8_t &out) {
    const auto host = std::make_unique<Host>(system, options);
    if (Error e = host->load())
        return e;
    return host->loadedByte(address, out);
}

} // namespace reluva::simant
