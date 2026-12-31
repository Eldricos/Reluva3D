// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"

#include <array>
#include <chrono>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::legochess {

namespace {

constexpr const char *kProgram = "Lego Chess.exe";
constexpr const char *kRegistryKey = "HKEY_CURRENT_USER\\Software\\LEGO Chess"; // 0x455a80, 0x409d23
constexpr const char *kCdLabel = "LEGOCHESS";                                   // its CD check's (0x404cd0)
constexpr uint32_t kFixedDrive = 3;                                             // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;                                                // DRIVE_CDROM
constexpr uint32_t kRegBinary = 3;                                              // REG_BINARY
constexpr int64_t kNetworkEveryMs = 20;
constexpr uint32_t kMemory = 512u << 20;
// When a text field's caret last came or went, by timeGetSystemTime: each
// 200 ms while the program shows a field (0x445af0).
constexpr uint32_t kCaretTurned = 0x4823d4;
constexpr uint32_t kCaretMs = 200;
// Where the program sets it: mov [0x4823d4], esi.
constexpr uint32_t kCaretCode = 0x445bec;
constexpr std::array<uint8_t, 6> kCaretBytes = {0x89, 0x35, 0xd4, 0x23, 0x48, 0x00};

// Windows 98 Second Edition, 4.10.2222. On NT the program passes over its
// DirectX plug-in (0x450e45).
void provideWindows98(x86::Win32Process &process) {
    process.provideStdcall("KERNEL32.dll", "GetVersion", 0, [](x86::Cpu &) { return 0xc0000a04u; });
    process.provideStdcall("KERNEL32.dll", "GetVersionExA", 1, [](x86::Cpu &c) {
        const uint32_t p = c.arg(0);
        if (!c.valid(p, 148) || c.read32(p) < 148)
            return 0u;
        c.write32(p + 4, 4);
        c.write32(p + 8, 10);
        c.write32(p + 12, 0x040a08ae); // the build, with the version above it
        c.write32(p + 16, 1);          // VER_PLATFORM_WIN32_WINDOWS
        c.writeString(p + 20, " A ", 128);
        return 1u;
    });
}

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, const PlaySettings &settings,
                         audio::Mixer *music, std::shared_ptr<const audio::MidiInstruments> instruments)
    : _dir(std::move(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(kMemory);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    _process->useHostThreads(); // MIDI streams need them
    _process->setProgram(kProgram, "C:\\");
    _process->timeStampFromClock();
    _process->paintOnShow = true;
    _process->screenWidth = settings.width;
    _process->screenHeight = settings.height;
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    // Its CD check only looks at all on a PC with a drive A:, so that's
    // the CD's. An import puts the CD's films in the game's folder.
    _process->addDrive({'A', _dir, {}, kCdDrive, kCdLabel, 0x4c434845});
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678});
    for (auto &[name, data] : videoValues(settings))
        _process->setRegistryValue(kRegistryKey, name, kRegBinary, std::move(data));
    x86::MediaLibraries::Machine machine;
    machine.midiMixer = music;
    machine.midiInstruments = std::move(instruments);
    if (settings.renderer == Renderer::kGlide)
        machine.voodoo.emplace();
    _media = std::make_unique<x86::MediaLibraries>(*_process, machine);
    // Checked with these alone; what it would choose among them all isn't known.
    _media->directX().formats = x86::DirectX::Formats::kPlain;
    _process->useEraGdi(); // the certificates' printing calls it
    x86::Win32Process::Printer printer;
    printer.printed = [this](const std::string &, int, const std::vector<uint32_t> &pixels, int width, int height) {
        if (printed)
            printed(pixels, width, height);
    };
    _process->usePrinter(std::move(printer));
    provideWindows98(*_process);
    // The network answered between the program's own calls to DirectPlay
    // too, so that one busy loading isn't taken for lost by the other.
    _process->onSlice = [this](x86::Cpu &) {
        const int64_t now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count();
        int64_t last = _networkAt.load();
        if (now - last >= kNetworkEveryMs && _networkAt.compare_exchange_strong(last, now))
            directPlay().update();
    };
}

Error GameProcess::load() {
    const auto path = fs::findFile(_dir, kProgram);
    if (!path)
        return Error::fail(std::string("No ") + kProgram + " in " + _dir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    if (Error e = _process->load(kProgram, file, _exe))
        return Error::fail(std::string(kProgram) + ": " + e.message);
    _isKnown = _cpu->valid(kCaretCode, kCaretBytes.size());
    for (size_t i = 0; _isKnown && i < kCaretBytes.size(); ++i)
        _isKnown = _cpu->read8(uint32_t(kCaretCode + i)) == kCaretBytes[i];
    return Error::success();
}

bool GameProcess::typing() const {
    if (!_isKnown)
        return true;
    const uint32_t turned = _cpu->read32(kCaretTurned);
    // Twice its time, as it's only turned when a frame is drawn.
    return turned != 0 && _process->milliseconds() - turned < 2 * kCaretMs;
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

void GameProcess::input(const Event &event) {
    const auto moveTo = [this, &event] {
        if (event.mouseX == _mouseX && event.mouseY == _mouseY) {
            if (event.moveX != 0 || event.moveY != 0)
                _process->mouseMoveTo(_process->cursorX + int(event.moveX), _process->cursorY + int(event.moveY));
            return;
        }
        _mouseX = event.mouseX;
        _mouseY = event.mouseY;
        int left = 0;
        int top = 0;
        if (const auto area = _process->clientArea(_process->mainWindow())) {
            left = (*area)[0];
            top = (*area)[1];
        }
        _process->mouseMoveTo(left + event.mouseX, top + event.mouseY);
    };
    switch (event.type) {
    case EventType::kMouseMove:
        moveTo();
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        moveTo();
        const int button = event.button == MouseButton::kLeft     ? 0
                           : event.button == MouseButton::kRight  ? 1
                           : event.button == MouseButton::kMiddle ? 2
                                                                  : -1;
        if (button >= 0)
            _process->mouseButton(button, event.type == EventType::kMouseDown);
        break;
    }
    case EventType::kMouseWheel:
        _process->mouseWheel(event.wheelY * 120); // Windows' WHEEL_DELTA a notch
        break;
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        uint32_t vk = 0;
        uint32_t scan = 0;
        if (x86::windowsKey(event.key, vk, scan))
            _process->key(vk, scan, event.type == EventType::kKeyDown);
        break;
    }
    default:
        break;
    }
}

} // namespace reluva::legochess
