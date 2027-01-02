// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/real_machine.h"

#include "audio/opl_chip.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace reluva::dos {

namespace {

using x86::Cpu16;
using x86::FarPointer;

// The BIOS's own code in its ROM, at F000h: 16h's wait and the timer's
// handler, and an IRET for the vectors with nothing at them.
constexpr uint16_t kRom = 0xf000;
constexpr uint16_t kKeyboard = 0xf000;
constexpr uint16_t kKeyboardWait = 0xf00a; // its HLT
constexpr uint16_t kTimer = 0xf010;
constexpr uint16_t kMouse = 0xf020;
// The memory drivers' segment, in DOS's own memory: EMS's device header,
// whose name programs look for at the 67h vector's segment, its entry,
// and XMS's.
constexpr uint16_t kDrivers = 0x00c0;
constexpr uint16_t kEmsEntry = 0x0020;
constexpr uint16_t kXmsEntry = 0x0030;
constexpr uint16_t kNothing = 0xff53; // where the AT's dummy IRET is *(inferred)*
constexpr uint16_t kModel = 0xfffe;
constexpr uint8_t kAt = 0xfc; // the model byte of an AT and of most clones after it *(published)*
constexpr uint8_t kPcjr = 0xfd;
// The Tandy 1000's: a PC's model byte, and 21h at F000:C000h, which
// programs look for to tell it from a PC *(published)*.
constexpr uint8_t kPc = 0xff;
constexpr uint16_t kTandyMark = 0xc000;
// On the PCjr and the Tandy, the top 32K below 640K are the video's
// pages 6 and 7, so DOS has 608K *(guessed)*.
constexpr uint16_t kTandyMemoryEnd = 0x9800;
// The natives' own segment, below the ROM's code and above its fonts' at F000:A000h.
constexpr uint16_t kNativeSegment = 0xf800;
// DOS's data and the first block programs get: about where DOS 5's
// kernel, buffers and COMMAND.COM leave the first free paragraph *(guessed)*.
constexpr Kernel::Settings kKernel{0x0080, 0x0800, 0xa000};

bool tandy(const RealMachine::Settings &s) {
    return s.video != RealMachine::Video::kVga;
}
// The sound kept at most: 4 seconds' stereo frames.
constexpr size_t kKeptSound = size_t(RealMachine::kSoundRate) * 2 * 4;

void setVector(Cpu16 &cpu, uint8_t vector, FarPointer to) {
    std::vector<uint8_t> &m = cpu.memory();
    m[vector * 4u] = uint8_t(to);
    m[vector * 4u + 1] = uint8_t(to >> 8);
    m[vector * 4u + 2] = uint8_t(to >> 16);
    m[vector * 4u + 3] = uint8_t(to >> 24);
}

// 16h's caller: its handler waits for a key by sending the ROM's code,
// which called it with PUSHF and CALL FAR, to its HLT, and then back.
class KeyboardCaller : public RealCaller {
public:
    using RealCaller::RealCaller;
    bool retry() override {
        Cpu16 &c = cpu();
        c.write16(x86::farPointer(c.segment(Cpu16::SS), c.get16(Cpu16::SP)), kKeyboardWait);
        return true;
    }
};

} // namespace

RealMachine::RealMachine(const Settings &settings)
    : _settings(settings), _drives{settings.drives, {}, settings.writes},
      _cpu(kExtended + settings.xmsKiB * 1024 + kVgaBytes),
      _board(pc::Board::Settings{settings.instructionsPerSecond, settings.start, 1024 + 64 + settings.xmsKiB,
                                 settings.speedLimit}),
      _kernel(_dos, _files,
              tandy(settings) ? Kernel::Settings{kKernel.dataSegment, kKernel.firstBlock, kTandyMemoryEnd} : kKernel),
      // With an XMS driver, 15h's 88h gives none: HIMEM has it all *(published)*.
      // The PCjr and the Tandy are 8088s: no memory past 1 MB.
      _bios(Bios::Settings{tandy(settings)   ? 640u
                           : settings.xmsKiB ? 1024u
                                             : 1024u + 64,
                           settings.start}),
      _vga(_board.scheduler, pc::Vga::Settings{kExtended + settings.xmsKiB * 1024, kVgaBytes}),
      _speaker(_board.scheduler, _board.pit) {
    _drives.serve(_files);
    _dos.clock = [this] { return _board.cmos.now(); };
    _dos.key = [this](Caller &c, uint16_t &key, bool take) { return _bios.nextKey(c, key, take); };
    _dos.flushKeys = [this](Caller &c) { _bios.flushKeys(c); };
    _dos.screen = [this](std::string_view text) {
        RealCaller caller(_cpu);
        _bios.write(caller, text);
    };
    _dos.driveKind = [this](char drive) {
        return _settings.drives.contains(drive) ? Interrupt21::Drive::kLocal : Interrupt21::Drive::kNone;
    };
    // From the BIOS's ticks since midnight, as DOS works them out.
    _dos.hundredths = [this] {
        uint32_t ticks = 0;
        std::memcpy(&ticks, _cpu.memory().data() + 0x46c, 4);
        return uint32_t(uint64_t(ticks) * 8640000 / 0x1800b0);
    };
    _mouse.setRealProgram(true);
    if (_settings.joysticks > 0) {
        _gamePort = std::make_unique<pc::GamePort>(_board.scheduler);
        _gamePort->map(_board.bus);
        _gamePort->connect(true, _settings.joysticks > 1);
        _bios.attachGamePort(_gamePort.get());
    }
}

RealMachine::~RealMachine() = default;

void RealMachine::writeRom(uint16_t offset, std::initializer_list<uint8_t> bytes) {
    std::copy(bytes.begin(), bytes.end(), _cpu.memory().begin() + (uint32_t(kRom) << 4) + offset);
}

Error RealMachine::load() {
    _cpu.setRealMode(kNativeSegment);
    _board.attach(_cpu);
    _bios.attach(&_board.bus);
    placeVideo();
    // Address line 20 as the 8042 sets it; off, as an AT's BIOS leaves it
    // at the start, so a program that wraps past 1 MB (EXEPACK's) does.
    _board.keyboard.onA20 = [this](bool on) { _cpu.setA20(on); };
    _board.bus.out(0x64, 0xd1, 1);
    _board.bus.out(0x60, 0xdd, 1);
    placeBios();
    _kernel.start(_cpu);
    placeMemoryDrivers();
    if (_settings.dpmi) {
        _dpmi = std::make_unique<Dpmi16>(_cpu, _kernel, _xms.get());
        _dpmi->onUnsupported = [this](uint16_t ax) {
            if (onUnsupported)
                onUnsupported(0x31, ax);
        };
        _dpmi->start();
        _kernel.onEnd = [this](uint16_t psp) { _dpmi->end(psp); };
    }
    placeSoundBlaster();
    placeUltraSound();
    std::vector<std::string> environment = _settings.environment;
    if (_soundBlaster && std::none_of(environment.begin(), environment.end(),
                                      [](const std::string &s) { return text::toUpper(s.substr(0, 8)) == "BLASTER="; }))
        environment.push_back("BLASTER=" + _soundBlaster->blaster());
    if (_ultrasound)
        _ultrasound->addEnvironment(environment, _settings.ultradir);
    const std::string tail = _settings.arguments.empty() ? std::string() : " " + _settings.arguments;
    Error e = _kernel.load(_cpu, text::toUpper(_settings.program), tail, environment);
    _loaded = !e;
    return e;
}

// The vector table as the BIOS leaves it: an IRET for each vector, then
// the BIOS's natives at its own, with the ROM's code for 08h and 16h.
void RealMachine::placeBios() {
    RealCaller start(_cpu);
    _bios.start(start);
    writeRom(kNothing, {0xcf});
    writeRom(kModel, {_settings.video == Video::kPcjr ? kPcjr : _settings.video == Video::kTandy ? kPc : kAt});
    if (_settings.video == Video::kTandy)
        writeRom(kTandyMark, {0x21});
    if (tandy(_settings)) { // the BIOS's memory below the video's pages, in KiB
        _cpu.memory()[0x413] = uint8_t(kTandyMemoryEnd / 64);
        _cpu.memory()[0x414] = uint8_t(kTandyMemoryEnd / 64 >> 8);
    }
    for (int v = 0; v < 256; ++v)
        setVector(_cpu, uint8_t(v), x86::farPointer(kRom, kNothing));
    const auto serve = [this](uint8_t vector) {
        return [this, vector](Cpu16 &c) {
            RealCaller caller(c);
            if (!_bios.serve(caller, vector, true)) {
                if (onUnsupported)
                    onUnsupported(vector, c.get16(Cpu16::AX));
                // 13h's error, invalid function *(published)*; the others' callers look at nothing.
                if (vector == 0x13) {
                    c.set16(Cpu16::AX, uint16_t((c.get16(Cpu16::AX) & 0x00ff) | 0x0100));
                    c.flags |= Cpu16::CF;
                }
            }
            return uint16_t(0);
        };
    };
    char name[24];
    for (const uint8_t v : {0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14,
                            0x15, 0x17, 0x1a, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77}) {
        std::snprintf(name, sizeof name, "BIOS: %02Xh", v);
        setVector(_cpu, v, _cpu.addInterruptNative(name, serve(v)));
    }
    // 33h: PUSHF and CALL FAR to its native, then IRET; not an IRET at
    // the vector's first byte, which programs take for no driver *(published)*.
    const FarPointer mouse = _cpu.addInterruptNative("mouse driver", [this](Cpu16 &c) {
        RealCaller caller(c);
        _mouse.serve(caller, true);
        return uint16_t(0);
    });
    writeRom(kMouse,
             {0x9c, 0x9a, uint8_t(mouse), uint8_t(mouse >> 8), uint8_t(mouse >> 16), uint8_t(mouse >> 24), 0xcf});
    setVector(_cpu, 0x33, x86::farPointer(kRom, kMouse));

    // 16h: STI; PUSHF and CALL FAR to its native; RETF 2, its flags its
    // results; or, the native wanting a key, HLT and again.
    const FarPointer keyboard = _cpu.addInterruptNative("BIOS: 16h", [this](Cpu16 &c) {
        KeyboardCaller caller(c);
        if (!_bios.serve(caller, 0x16, true) && onUnsupported)
            onUnsupported(0x16, c.get16(Cpu16::AX));
        return uint16_t(0);
    });
    writeRom(kKeyboard, {0xfb, 0x9c, 0x9a, uint8_t(keyboard), uint8_t(keyboard >> 8), uint8_t(keyboard >> 16),
                         uint8_t(keyboard >> 24), 0xca, 0x02, 0x00, 0xf4, 0xeb, 0xf4});
    setVector(_cpu, 0x16, x86::farPointer(kRom, kKeyboard));

    // 08h: the tick counted, 1Ch the program's, then the end of interrupt,
    // so 1Ch's handler runs with IRQ 0 in service, as the AT's BIOS has it
    // *(inferred)*.
    const FarPointer tick = _cpu.addInterruptNative("BIOS: 08h", [this](Cpu16 &c) {
        RealCaller caller(c);
        _bios.tick(caller);
        return uint16_t(0);
    });
    writeRom(kTimer, {0x9c, 0x9a, uint8_t(tick), uint8_t(tick >> 8), uint8_t(tick >> 16), uint8_t(tick >> 24), 0xcd,
                      0x1c, 0x50, 0xb0, 0x20, 0xe6, 0x20, 0x58, 0xcf});
    setVector(_cpu, 0x08, x86::farPointer(kRom, kTimer));
}

void RealMachine::placeVideo() {
    std::vector<uint8_t> &memory = _cpu.memory();
    if (tandy(_settings)) {
        _tandy = std::make_unique<pc::TandyVideo>(_board.scheduler,
                                                  pc::TandyVideo::Settings{_settings.video == Video::kPcjr, 0x80000});
        _tandy->attach(std::span<uint8_t>(memory.data(), memory.size()));
        _tandy->map(_board.bus);
        _bios.attachTandy(_tandy.get());
        // The window at B8000h is the processor's page, wherever 3DFh puts it.
        _cpu.setDeviceMemory(
            pc::TandyVideo::kWindow, pc::TandyVideo::kWindowBytes,
            [this](uint32_t offset) { return _cpu.memory()[_tandy->windowAddress(offset)]; },
            [this](uint32_t offset, uint8_t value) { _cpu.memory()[_tandy->windowAddress(offset)] = value; });
        _chip = std::make_unique<pc::Sn76489>(_board.scheduler);
        _chip->map(_board.bus);
        return;
    }
    _vga.attach(std::span<uint8_t>(memory.data(), memory.size()));
    _vga.map(_board.bus);
    _bios.attachVga(&_vga);
    // Planar, the window at A0000h is the planes', reached through the latches.
    _vga.onPlanar = [this](bool planar) {
        if (!planar) {
            _cpu.setDeviceMemory(0, 0, nullptr, nullptr);
            return;
        }
        _cpu.setDeviceMemory(
            0xa0000, pc::Vga::kPlaneBytes, [this](uint32_t offset) { return _vga.planarLoad(offset); },
            [this](uint32_t offset, uint8_t value) { _vga.planarStore(offset, value); });
    };
}

void RealMachine::placeMemoryDrivers() {
    std::vector<uint8_t> &m = _cpu.memory();
    const uint32_t drivers = uint32_t(kDrivers) << 4;
    const auto write = [&](uint16_t offset, std::initializer_list<uint8_t> bytes) {
        std::copy(bytes.begin(), bytes.end(), m.begin() + drivers + offset);
    };
    const auto farCall = [](FarPointer to) {
        return std::array<uint8_t, 5>{0x9a, uint8_t(to), uint8_t(to >> 8), uint8_t(to >> 16), uint8_t(to >> 24)};
    };
    if (_settings.emsKiB) {
        _ems = std::make_unique<Ems>(Ems::Settings{_settings.emsKiB / 16});
        // A character device's header: no next, its name EMMXXXX0 *(published)*.
        write(0, {0xff, 0xff, 0xff, 0xff, 0x00, 0xc0, 0, 0, 0, 0, 'E', 'M', 'M', 'X', 'X', 'X', 'X', '0'});
        const FarPointer native = _cpu.addInterruptNative("EMS", [this](Cpu16 &c) {
            RealCaller caller(c);
            _ems->interrupt(caller);
            return uint16_t(0);
        });
        const std::array<uint8_t, 5> call = farCall(native);
        write(kEmsEntry, {0x9c, call[0], call[1], call[2], call[3], call[4], 0xcf}); // PUSHF; CALL FAR; IRET
        setVector(_cpu, 0x67, x86::farPointer(kDrivers, kEmsEntry));
    }
    if (_settings.xmsKiB == 0)
        return;
    _xms = std::make_unique<Xms>(Xms::Settings{kExtended, _settings.xmsKiB * 1024});
    // A20 through the 8042, as HIMEM does it on an AT.
    _xms->setA20 = [this](bool on) {
        _board.bus.out(0x64, 0xd1, 1);
        _board.bus.out(0x60, on ? 0xdf : 0xdd, 1);
    };
    _xms->a20 = [this] { return _board.keyboard.a20(); };
    const FarPointer native = _cpu.addNative("XMS", [this](Cpu16 &c) {
        RealCaller caller(c);
        _xms->call(caller);
        return uint16_t(0);
    });
    // The entry as XMS 3.0 has it, a short jump and three NOPs first, for
    // a program that hooks the driver to patch *(published)*.
    const std::array<uint8_t, 5> call = farCall(native);
    write(kXmsEntry, {0xeb, 0x03, 0x90, 0x90, 0x90, call[0], call[1], call[2], call[3], call[4], 0xcb});
    setVector(_cpu, 0x2f, _cpu.addInterruptNative("XMS: multiplex", [](Cpu16 &c) {
        RealCaller caller(c);
        Xms::multiplex(caller, x86::farPointer(kDrivers, kXmsEntry));
        return uint16_t(0);
    }));
}

void RealMachine::placeSoundBlaster() {
    if (!_settings.soundBlaster)
        return;
    _soundBlaster = std::make_unique<pc::SoundBlaster>(_board.scheduler, _board.dma, *_settings.soundBlaster);
    _soundBlaster->map(_board.bus);
    _soundBlaster->onIrq = [this](int irq, bool high) { _board.pics.setIrq(irq, high); };
    _opl = std::make_unique<audio::OPLChip>(_soundBlaster->hasOpl3() ? audio::OPLChip::kOPL3 : audio::OPLChip::kOPL2);
    const uint16_t base = _settings.soundBlaster->base;
    if (_soundBlaster->hasOpl3())
        _board.placeOpl(*_opl, base);
    _board.placeOpl(*_opl, base + 8, 2);
    _board.placeOpl(*_opl, 0x388);
}

void RealMachine::placeUltraSound() {
    if (!_settings.ultrasound)
        return;
    _ultrasound = std::make_unique<pc::UltraSound>(_board.scheduler, _board.dma, *_settings.ultrasound);
    _ultrasound->map(_board.bus);
    _ultrasound->onIrq = [this](int irq, bool high) { _board.pics.setIrq(irq, high); };
}

Error RealMachine::run(uint64_t cycles) {
    pc::Board &board = _board;
    const uint64_t until = board.now() + cycles;
    while (!ended()) {
        const uint64_t now = board.now();
        if (now >= until)
            break;
        // The mouse driver calls the program's handler from its
        // interrupt, between two of the program's instructions, with its
        // registers and the program's put back after.
        if (const std::optional<Mouse::Event> event = _mouse.takeEvent()) {
            const std::array<uint32_t, 8> saved = _cpu.reg;
            for (const auto &[r, v] : {std::pair{Cpu16::AX, event->condition},
                                       {Cpu16::BX, event->buttons},
                                       {Cpu16::CX, event->x},
                                       {Cpu16::DX, event->y},
                                       {Cpu16::SI, event->mickeysX},
                                       {Cpu16::DI, event->mickeysY}})
                _cpu.set16(r, v);
            uint32_t result = 0;
            const Error e = _cpu.call(x86::farPointer(event->selector, uint16_t(event->offset)), {}, result);
            _cpu.reg = saved;
            if (e)
                return e;
            _cpu.wake();
        }
        x86::Cpu::RunEnd end = x86::Cpu::RunEnd::kSlice;
        if (Error e = board.run(until - now, end))
            return e;
        if (end != x86::Cpu::RunEnd::kYield)
            break;
    }
    makeSound();
    return {};
}

void RealMachine::makeSound() {
    _speaker.produce(_speakerMade);
    // The chip's frames are the speaker's just made: both count from the
    // machine's start, at the same rate, to now.
    if (_chip) {
        std::vector<int16_t> chip;
        _chip->produce(chip);
        const size_t from = _speakerMade.size() - std::min(chip.size(), _speakerMade.size());
        for (size_t i = 0; from + i < _speakerMade.size(); ++i)
            _speakerMade[from + i] =
                int16_t(std::clamp<int32_t>(_speakerMade[from + i] + int32_t(chip[i]), -32768, 32767));
    }
    if (_soundBlaster) {
        std::vector<int16_t> dsp;
        _soundBlaster->produce(dsp);
        const size_t frames = dsp.size() / 2;
        std::vector<int16_t> fm(frames * 2);
        _opl->render(fm.data(), frames, kSoundRate);
        const auto [left, right] = _soundBlaster->fmGain();
        for (size_t i = 0; i < frames * 2; ++i)
            _cardMade.push_back(int16_t(
                std::clamp<int32_t>(dsp[i] + int32_t((int64_t(fm[i]) * (i & 1 ? right : left)) >> 12), -32768, 32767)));
    }
    if (_ultrasound)
        _ultrasound->produce(_ultrasoundMade);
    // Each counts its frames from its own start: what one has made past
    // the others' waits for the next time.
    size_t frames = _speakerMade.size();
    if (_soundBlaster)
        frames = std::min(frames, _cardMade.size() / 2);
    if (_ultrasound)
        frames = std::min(frames, _ultrasoundMade.size() / 2);
    for (size_t i = 0; i < frames; ++i)
        for (size_t side = 0; side < 2; ++side) {
            const int32_t card = _soundBlaster ? _cardMade[i * 2 + side] : 0;
            const int32_t gus = _ultrasound ? _ultrasoundMade[i * 2 + side] : 0;
            _sound.push_back(int16_t(std::clamp<int32_t>(card + gus + _speakerMade[i], -32768, 32767)));
        }
    _speakerMade.erase(_speakerMade.begin(), _speakerMade.begin() + std::ptrdiff_t(frames));
    if (_soundBlaster)
        _cardMade.erase(_cardMade.begin(), _cardMade.begin() + std::ptrdiff_t(frames * 2));
    if (_ultrasound)
        _ultrasoundMade.erase(_ultrasoundMade.begin(), _ultrasoundMade.begin() + std::ptrdiff_t(frames * 2));
    if (_sound.size() > kKeptSound)
        _sound.erase(_sound.begin(), _sound.end() - std::ptrdiff_t(kKeptSound));
}

void RealMachine::takeSound(std::vector<int16_t> &out) {
    out.insert(out.end(), _sound.begin(), _sound.end());
    _sound.clear();
}

namespace {

// What restore() takes: a 16-bit machine's, of this layout.
constexpr std::string_view kStateKind = "dos real-mode machine";
constexpr uint32_t kStateVersion = 1;

} // namespace

std::string RealMachine::whyNotSaved() const {
    if (!_loaded)
        return "the program isn't loaded";
    if (ended())
        return "the program has ended";
    return {};
}

// The settings the machine's layout and devices come from; the drives'
// folders and the pace may change between a save and its restore.
std::string RealMachine::shape() const {
    std::string s = _settings.program + " " + _settings.arguments;
    for (const auto &[letter, folder] : _settings.drives)
        s += std::string(" ") + letter + ":";
    s += "; video " + std::to_string(int(_settings.video));
    if (const auto &sb = _settings.soundBlaster)
        s += "; sound blaster " + std::to_string(int(sb->model)) + " " + std::to_string(sb->base) + " " +
             std::to_string(sb->irq) + " " + std::to_string(sb->dma) + " " + std::to_string(sb->highDma);
    if (const auto &gus = _settings.ultrasound)
        s += "; ultrasound " + std::to_string(gus->base) + " " + std::to_string(gus->irq) + " " +
             std::to_string(gus->dma) + " " + std::to_string(gus->memoryKiB);
    s += "; joysticks " + std::to_string(_settings.joysticks) + "; xms " + std::to_string(_settings.xmsKiB) + "; ems " +
         std::to_string(_settings.emsKiB) + "; dpmi " + std::to_string(int(_settings.dpmi));
    return s;
}

Error RealMachine::save(std::vector<uint8_t> &out) {
    if (const std::string why = whyNotSaved(); !why.empty())
        return Error::fail("The machine can't be saved now: " + why + ".");
    SavedState s = SavedState::saving();
    sync(s);
    if (Error e = s.error())
        return Error::fail("The machine couldn't be saved: " + e.message + ".");
    out = SavedState::seal(kStateKind, kStateVersion, s.take());
    return Error::success();
}

Error RealMachine::restore(std::span<const uint8_t> file) {
    if (!_loaded)
        return Error::fail("The machine to restore into isn't loaded.");
    std::span<const uint8_t> contents;
    if (Error e = SavedState::unseal(file, kStateKind, kStateVersion, contents))
        return Error::fail("The saved machine can't be used: " + e.message + ".");
    SavedState s = SavedState::loading(contents);
    sync(s);
    if (!s.error() && s.remaining())
        s.fail("it has more than the machine");
    if (Error e = s.error())
        return Error::fail("The saved machine can't be used: " + e.message + ".");
    return Error::success();
}

void RealMachine::sync(SavedState &s) {
    s.part("dos real-mode machine");
    std::string made = shape();
    s.io(made);
    if (s.isLoading() && made != shape()) {
        s.fail("it was made with other settings");
        return;
    }
    _board.sync(s);
    _cpu.sync(s);
    _files.sync(s);
    _dos.sync(s);
    _kernel.sync(s);
    _bios.sync(s);
    _vga.sync(s);
    _mouse.sync(s);
    _speaker.sync(s);
    if (_opl)
        _opl->sync(s);
    if (_soundBlaster)
        _soundBlaster->sync(s);
    if (_ultrasound)
        _ultrasound->sync(s);
    if (_gamePort)
        _gamePort->sync(s);
    if (_tandy)
        _tandy->sync(s);
    if (_chip)
        _chip->sync(s);
    if (_xms)
        _xms->sync(s);
    if (_ems)
        _ems->sync(s);
    if (_dpmi)
        _dpmi->sync(s);
    s.part("dos real-mode machine's own");
    s.io(_ultrasoundMade);
    s.io(_speakerMade);
    s.io(_cardMade);
    s.io(_sound);
}

} // namespace reluva::dos
