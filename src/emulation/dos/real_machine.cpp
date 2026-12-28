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
constexpr uint16_t kNothing = 0xff53; // where the AT's dummy IRET is *(inferred)*
constexpr uint16_t kModel = 0xfffe;
constexpr uint8_t kAt = 0xfc; // the model byte of an AT and of most clones after it *(published)*
// The natives' own segment, below the ROM's code and above its fonts' at F000:A000h.
constexpr uint16_t kNativeSegment = 0xf800;
// DOS's data and the first block programs get: about where DOS 5's
// kernel, buffers and COMMAND.COM leave the first free paragraph *(guessed)*.
constexpr Kernel::Settings kKernel{0x0080, 0x0800, 0xa000};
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
    : _settings(settings), _drives{settings.drives, settings.writes}, _cpu(kVgaAddress + kVgaBytes),
      _board(pc::Board::Settings{settings.instructionsPerSecond, settings.start, 1024 + 64, settings.speedLimit}),
      _kernel(_dos, _files, kKernel), _bios(Bios::Settings{1024 + 64, settings.start}),
      _vga(_board.scheduler, pc::Vga::Settings{kVgaAddress, kVgaBytes}), _speaker(_board.scheduler, _board.pit) {
    _drives.serve(_files);
    _dos.clock = [this] { return _board.cmos.now(); };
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
    _vga.attach(std::span<uint8_t>(_cpu.memory().data(), _cpu.memory().size()));
    _vga.map(_board.bus);
    _bios.attachVga(&_vga);
    // The planes' window needs the processor's loads and stores (D25).
    _vga.onPlanar = [this](bool planar) {
        if (planar && !_planarTold && onUnsupported) {
            _planarTold = true;
            onUnsupported(0xff, 0);
        }
    };
    // Address line 20 as the 8042 sets it; off, as an AT's BIOS leaves it
    // at the start, so a program that wraps past 1 MB (EXEPACK's) does.
    _board.keyboard.onA20 = [this](bool on) { _cpu.setA20(on); };
    _board.bus.out(0x64, 0xd1, 1);
    _board.bus.out(0x60, 0xdd, 1);
    placeBios();
    _kernel.start(_cpu);
    placeSoundBlaster();
    std::vector<std::string> environment = _settings.environment;
    if (_soundBlaster && std::none_of(environment.begin(), environment.end(),
                                      [](const std::string &s) { return text::toUpper(s.substr(0, 8)) == "BLASTER="; }))
        environment.push_back("BLASTER=" + _soundBlaster->blaster());
    const std::string tail = _settings.arguments.empty() ? std::string() : " " + _settings.arguments;
    return _kernel.load(_cpu, text::toUpper(_settings.program), tail, environment);
}

// The vector table as the BIOS leaves it: an IRET for each vector, then
// the BIOS's natives at its own, with the ROM's code for 08h and 16h.
void RealMachine::placeBios() {
    RealCaller start(_cpu);
    _bios.start(start);
    writeRom(kNothing, {0xcf});
    writeRom(kModel, {kAt});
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
    // The two count their frames each from its own start: what one has
    // made past the other's waits for the next time.
    const size_t frames = _soundBlaster ? std::min(_speakerMade.size(), _cardMade.size() / 2) : _speakerMade.size();
    for (size_t i = 0; i < frames; ++i)
        for (size_t side = 0; side < 2; ++side) {
            const int32_t card = _soundBlaster ? _cardMade[i * 2 + side] : 0;
            _sound.push_back(int16_t(std::clamp<int32_t>(card + _speakerMade[i], -32768, 32767)));
        }
    _speakerMade.erase(_speakerMade.begin(), _speakerMade.begin() + std::ptrdiff_t(frames));
    if (_soundBlaster)
        _cardMade.erase(_cardMade.begin(), _cardMade.begin() + std::ptrdiff_t(frames * 2));
    if (_sound.size() > kKeptSound)
        _sound.erase(_sound.begin(), _sound.end() - std::ptrdiff_t(kKeptSound));
}

void RealMachine::takeSound(std::vector<int16_t> &out) {
    out.insert(out.end(), _sound.begin(), _sound.end());
    _sound.clear();
}

} // namespace reluva::dos
