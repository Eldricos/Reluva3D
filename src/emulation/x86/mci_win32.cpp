// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MCI for 32-bit programs: WINMM's functions, with the CD and movies.

#include "emulation/x86/cdaudio.h"
#include "emulation/x86/mci.h"
#include "emulation/x86/mci_device.h"
#include "emulation/x86/win32.h"

#include <utility>

namespace reluva::x86 {

using namespace mci;

namespace {

// A CdAudio's one device. It keeps the disc's state itself.
class CdDevice : public Device {
public:
    CdDevice(CdAudio &cd, Cpu &cpu) : _cd(cd), _cpu(cpu) { _cd.open(); }
    ~CdDevice() override { _cd.close(); }
    CdDevice(const CdDevice &) = delete;
    CdDevice &operator=(const CdDevice &) = delete;
    uint32_t type() const override { return kCdAudio; }
    uint32_t mode() override { return _cd.mode(); }
    uint32_t command(uint32_t message, uint32_t flags, uint32_t parameters) override {
        if (message != kGetDevCaps)
            return _cd.command(_cpu, message, flags, parameters);
        if (!(flags & kItem) || !_cpu.valid(parameters, 12))
            return kErrMissingParameter;
        const uint32_t item = _cpu.read32(parameters + 8);
        if (item < 1 || item > 9)
            return kErrUnsupported;
        // It has audio, is a CD's, ejects and plays.
        _cpu.write32(parameters + 4, item == 4 ? kCdAudio : item == 2 || item == 7 || item == 8 ? 1 : 0);
        return 0;
    }

private:
    CdAudio &_cd;
    Cpu &_cpu;
};

} // namespace

class Mci::Host : public mci::Host {
public:
    Host(Win32Process &process, const Options &options)
        : _process(process), _cpu(process.cpu()), _cd(options.cdAudio), _waveAudio(options.waveAudio),
          _sequencer(options.sequencer) {}

    bool valid(uint32_t at, uint32_t size) const override { return _cpu.valid(at, size); }
    uint32_t read32(uint32_t at) const override { return _cpu.read32(at); }
    void write8(uint32_t at, uint8_t v) override { _cpu.write8(at, v); }
    void write32(uint32_t at, uint32_t v) override { _cpu.write32(at, v); }
    std::string string(uint32_t at) const override { return _cpu.string(at); }
    bool writeString(uint32_t at, std::string_view text, uint32_t size) override {
        return _cpu.writeString(at, text, size);
    }
    uint32_t allocate(uint32_t size) override { return _process.memory().alloc(size); }
    void free(uint32_t at) override { _process.memory().free(at); }
    uint32_t milliseconds() const override { return _process.milliseconds(); }
    void post(uint32_t window, uint32_t message, uint32_t word, uint32_t data) override {
        _process.postMessage(window, message, word, data);
    }
    std::optional<std::filesystem::path> find(const std::string &file) const override {
        return _process.mapPath ? _process.mapPath(_process.fullPath(file), false) : std::nullopt;
    }
    void wait(const std::function<bool()> &until) override { _process.wait(until, 0xffffffff); }
    // The first starts a thread that shows and tells, where there can be one.
    void deviceOpened() override {
        if (_working || !_process.hostThreads() || !_process.currentThread())
            return;
        _working = true;
        _process.createThread(
            [this] {
                while (_process.wait([this] { return state->due(); }, 0xffffffff) && !_process.ending())
                    state->update();
                return 0u;
            },
            false, "MCI");
    }
    bool offers(uint32_t type) const override {
        return type == kDigitalVideo || (type == kCdAudio && _cd) || (type == kWaveAudio && _waveAudio) ||
               (type == kSequencer && _sequencer);
    }
    std::shared_ptr<Device> openCd() override { return std::make_shared<CdDevice>(*_cd, _cpu); }
    uint32_t openMovie(const OpenRequest &request, std::vector<uint8_t> &&bytes,
                       std::shared_ptr<Device> &out) override {
        return mci::openMovie(*this, _process, sound, request, std::move(bytes), out);
    }

    State *state = nullptr; // the devices it's for
    Sound sound;

private:
    Win32Process &_process;
    Cpu &_cpu;
    CdAudio *_cd;
    bool _waveAudio;
    bool _sequencer;
    bool _working = false;
};

Mci::Mci(Win32Process &process, Options options) : _host(std::make_unique<Host>(process, options)) {
    _host->sound = {options.mixer,
                    std::move(options.makeSynth),
                    options.midiMixer,
                    std::move(options.instruments),
                    orOwnLines(std::move(options.lines)),
                    options.mp3};
    _state = std::make_unique<State>(*_host, _host->sound);
    State *s = _state.get();
    _host->state = s;
    _host->sound.lines->onChange([s](SoundLines::Line, bool) { s->volumeChanged(); });
    const auto add = [&process](const char *name, int arguments, std::function<uint32_t(Cpu &)> function) {
        process.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    add("mciSendCommandA", 4, [s](Cpu &c) { return s->command(c.arg(0), c.arg(1), c.arg(2), c.arg(3)); });
    // mciSendStringA(command, answer, its size, the window to notify)
    add("mciSendStringA", 4, [s](Cpu &c) {
        const uint32_t size = c.arg(1) && c.valid(c.arg(1), c.arg(2)) ? c.arg(2) : 0;
        if (size)
            c.write8(c.arg(1), 0);
        return s->string(c.arg(0) ? c.string(c.arg(0)) : std::string(), c.arg(1), size, c.arg(3));
    });
    // mciExecute(command): a message box says what went wrong.
    add("mciExecute", 1, [s, &process](Cpu &c) {
        const uint32_t error = s->string(c.string(c.arg(0)), 0, 0, 0);
        const char *text = errorText(error);
        if (error && text && process.messageBox)
            process.messageBox("MCI", c.string(c.arg(0)) + "\n" + text);
        return uint32_t(!error);
    });
    add("mciGetErrorStringA", 3, [](Cpu &c) {
        const char *text = errorText(c.arg(0) & 0xffff);
        return text && c.arg(2) && c.writeString(c.arg(1), text, c.arg(2)) ? 1u : 0u;
    });
    add("mciGetDeviceIDA", 1, [s](Cpu &c) { return s->numberOf(c.string(c.arg(0))); });
    const uint32_t defaultProc = process.standIn("USER32.dll", "DefWindowProcA");
    add(kMovieWindowProc, 4, [s, defaultProc](Cpu &c) {
        constexpr uint32_t kPaint = 0xf; // WM_PAINT
        const uint32_t window = c.arg(0);
        const uint32_t message = c.arg(1);
        uint32_t result = 0;
        if (Error e = c.call(defaultProc, {window, message, c.arg(2), c.arg(3)}, result))
            c.abort(e.message);
        if (message == kPaint)
            s->uncovered(window);
        return result;
    });
}

Mci::~Mci() = default;

void Mci::update() {
    _state->update();
}

} // namespace reluva::x86
