// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/machine.h"

#include "audio/general_midi.h"
#include "audio/midi.h"
#include "audio/opl_chip.h"
#include "common/le.h"
#include "emulation/x86/cdaudio.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>

namespace reluva::dos {

namespace {

namespace stdfs = std::filesystem;
using x86::Cpu;

// DOS's own memory below the program's: the environment, then the PSP,
// then what DPMI's 0100h gives out.
constexpr uint32_t kInDos = 0xfff0; // DOS's busy flag, a byte
constexpr uint32_t kEnvironment = 0x10000;
constexpr uint32_t kEnvironmentBytes = 0x800;
constexpr uint32_t kPsp = kEnvironment + kEnvironmentBytes;
constexpr uint32_t kConventional = kPsp + 0x100;
// The sound takeSound() keeps at most: 4 seconds' stereo frames.
constexpr size_t kKeptSound = size_t(Machine::kSoundRate) * 2 * 4;
// The program's objects, above the high memory area.
constexpr uint32_t kImage = 0x110000;
constexpr uint32_t kPage = 0x1000;

uint32_t pageUp(uint64_t v) {
    return uint32_t((v + kPage - 1) & ~uint64_t(kPage - 1));
}

std::string upper(std::string s) {
    for (char &c : s)
        c = char(std::toupper(uint8_t(c)));
    return s;
}

// A whole DOS path's names after its drive ("C:\\GAME\\A.DAT": GAME, A.DAT).
std::vector<std::string> components(const std::string &path) {
    std::vector<std::string> parts;
    for (size_t at = 3; at < path.size();) {
        const size_t end = std::min(path.find('\\', at), path.size());
        if (end > at)
            parts.push_back(path.substr(at, end - at));
        at = end + 1;
    }
    return parts;
}

// A host path under `root` for DOS's `parts`, each matched without case, as
// DOS's names are; the parts not there yet are kept as they're asked.
stdfs::path resolve(const stdfs::path &root, const std::vector<std::string> &parts) {
    stdfs::path at = root;
    for (const std::string &part : parts) {
        stdfs::path next = at / part;
        std::error_code e;
        if (!stdfs::exists(next, e) && stdfs::is_directory(at, e))
            for (const stdfs::directory_entry &entry : stdfs::directory_iterator(at, e))
                if (upper(entry.path().filename().string()) == part) {
                    next = entry.path();
                    break;
                }
        at = next;
    }
    return at;
}

} // namespace

Machine::Machine(const Settings &settings)
    : _settings(settings), _cpu(std::make_unique<Cpu>(settings.memoryBytes)),
      _board(pc::Board::Settings{settings.instructionsPerSecond, settings.start, settings.memoryBytes >> 10,
                                 settings.speedLimit}),
      _bios(Bios::Settings{settings.memoryBytes >> 10, settings.start}),
      _vga(_board.scheduler, pc::Vga::Settings{vgaAddress(), kVgaBytes}), _mscdex(settings.cdDrives) {
    _files.mapPath = [this](const std::string &path, bool forWriting) { return mapPath(path, forWriting); };
    _files.listedFolders = [this](const std::string &path) { return listedFolders(path); };
    _dos.clock = [this] { return _board.cmos.now(); };
    _mscdex.clock = [this] { return _board.scheduler.now(); };
    _dos.screen = [this](std::string_view text) { _bios.write(*_cpu, text); };
    _dos.driveKind = [this](char drive) {
        if (!_settings.drives.contains(drive))
            return Interrupt21::Drive::kNone;
        return _settings.cdDrives.find(drive) == std::string::npos ? Interrupt21::Drive::kLocal
                                                                   : Interrupt21::Drive::kCd;
    };
    // From the BIOS's count of the timer's ticks since midnight, so the
    // hundredths move on at each tick, as on DOS.
    _dos.hundredths = [this] {
        uint32_t ticks = 0;
        std::memcpy(&ticks, _cpu->memory().data() + 0x46c, 4);
        return uint32_t(uint64_t(ticks) * 8640000 / 0x1800b0);
    };
    if (_settings.joysticks > 0) {
        _gamePort = std::make_unique<pc::GamePort>(_board.scheduler);
        _gamePort->map(_board.bus);
        _gamePort->connect(true, _settings.joysticks > 1);
        _bios.attachGamePort(_gamePort.get());
    }
}

Machine::~Machine() = default;

std::optional<stdfs::path> Machine::mapPath(const std::string &path, bool forWriting) const {
    if (path.size() < 3 || path[1] != ':' || !_settings.drives.contains(path[0]))
        return std::nullopt;
    const std::vector<std::string> parts = components(path);
    const stdfs::path own = resolve(_settings.drives.at(path[0]), parts);
    if (_settings.writes.empty())
        return own;
    // What the program writes is kept apart, a file copied there before
    // it's first changed, so the game's own files stay as they were.
    const stdfs::path kept = resolve(_settings.writes / std::string(1, path[0]), parts);
    std::error_code e;
    if (stdfs::exists(kept, e))
        return kept;
    if (!forWriting)
        return own;
    stdfs::create_directories(kept.parent_path(), e);
    if (stdfs::is_regular_file(own, e))
        stdfs::copy_file(own, kept, e);
    return kept;
}

std::vector<stdfs::path> Machine::listedFolders(const std::string &path) const {
    std::vector<stdfs::path> out;
    if (const std::optional<stdfs::path> own = mapPath(path, false))
        out.push_back(*own);
    if (!_settings.writes.empty() && path.size() >= 3) {
        const std::vector<std::string> parts = components(path);
        const stdfs::path kept = resolve(_settings.writes / std::string(1, path[0]), parts);
        std::error_code e;
        if (stdfs::is_directory(kept, e) && (out.empty() || kept != out.front()))
            out.push_back(kept);
    }
    return out;
}

Error Machine::load() {
    const std::optional<stdfs::path> file = mapPath(upper(_settings.program), false);
    if (!file)
        return Error::fail("the program's drive isn't there: " + _settings.program);
    std::ifstream in(*file, std::ios::binary);
    if (!in)
        return Error::fail("can't open " + file->string());
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    LeImage image;
    if (Error e = parseLe(bytes, image))
        return e;

    // Each object on a page of its own, one after another: a flat program
    // takes them wherever they're put, by its fixups.
    LeLoadOptions options;
    uint32_t at = kImage;
    for (const LeImage::Object &o : image.objects) {
        options.addresses.push_back(at);
        at = pageUp(uint64_t(at) + std::max<uint32_t>(o.size, 1));
    }
    if (at >= vgaAddress())
        return Error::fail("the program doesn't fit in the machine's memory");
    std::vector<LeLoadedObject> loaded;
    if (Error e = loadLe(bytes, image, options, loaded))
        return e;
    x86::Memory &memory = _cpu->memory();
    for (const LeLoadedObject &o : loaded) {
        std::copy(o.bytes.begin(), o.bytes.end(), memory.begin() + o.address);
        _cpu->noteWrite(o.address, uint32_t(o.bytes.size()));
    }
    _objects = options.addresses;

    _dpmi.emplace(_dos, _bios,
                  Dpmi::Settings{.conventionalStart = kConventional, .extendedStart = at, .extendedEnd = vgaAddress()});
    _board.attach(*_cpu, _dpmi->hooks({}));
    _bios.attach(&_board.bus);
    _vga.attach(std::span<uint8_t>(memory.data(), memory.size()));
    _vga.map(_board.bus);
    _bios.attachVga(&_vga);
    placeSoundBlaster();
    placeMpu401();
    _dpmi->resident = [this](Cpu &cpu, uint8_t vector, bool real) { return residentInterrupt(cpu, vector, real); };
    _dpmi->start(*_cpu);
    _mscdex.start(*_cpu);
    std::error_code folderError;
    for (const auto &[drive, image] : _settings.discs)
        if (!stdfs::is_directory(image, folderError))
            if (Error e = _mscdex.insertImage(drive, image))
                return e;
    for (const auto &[drive, label] : _settings.labels) {
        if (_mscdex.hasDisc(drive) || !_settings.drives.contains(drive))
            continue;
        // Its size, near enough: its files' sectors.
        uint64_t sectors = 0;
        std::error_code e;
        for (const stdfs::directory_entry &f : stdfs::recursive_directory_iterator(_settings.drives.at(drive), e))
            if (f.is_regular_file(e))
                sectors += (f.file_size(e) + 2047) / 2048;
        _mscdex.insertVolume(drive, label, uint32_t(std::min<uint64_t>(sectors + 32, 0xffffffffu)));
    }
    // A folder for a disc's audio: a cue sheet's tracks or ripped ones, after the drive's own data.
    for (const auto &[drive, folder] : _settings.discs) {
        if (!stdfs::is_directory(folder, folderError))
            continue;
        if (!_mscdex.hasDisc(drive))
            _mscdex.insertVolume(drive, "CD", 32);
        const x86::CdAudio::Disc disc = x86::CdAudio::discIn(folder);
        std::vector<Mscdex::AudioTrack> tracks;
        for (int t = 2; t <= disc.tracks; ++t) {
            const uint32_t ms = disc.lengthMs ? disc.lengthMs(t) : 0;
            if (!ms)
                continue;
            tracks.push_back({uint32_t(uint64_t(ms) * 75 / 1000), [load = disc.load, t] { return load(t); }});
        }
        _mscdex.addAudioTracks(drive, std::move(tracks));
    }
    _cpu->onFault = [this](Cpu &c, const Cpu::Fault &f) { return _dpmi->exception(c, f); };

    const std::string program = upper(_settings.program);
    _files.setCurrent(program.substr(0, program.rfind('\\') + 1));
    if (image.eipObject == 0 || image.eipObject > _objects.size() || image.espObject == 0 ||
        image.espObject > _objects.size())
        return Error::fail("the program has no start or no stack");
    startProcess(_objects[image.eipObject - 1] + image.eip, _objects[image.espObject - 1] + image.esp);
    return {};
}

// The PSP and environment as DOS/4GW gives them to a program: ES the
// PSP's selector, its environment word a selector too *(published)*.
void Machine::startProcess(uint32_t eip, uint32_t esp) {
    x86::Memory &memory = _cpu->memory();
    uint32_t e = kEnvironment;
    std::vector<std::string> strings = _settings.environment;
    // Where the card is, as its setup put it in AUTOEXEC.BAT.
    if (_soundBlaster && std::none_of(strings.begin(), strings.end(),
                                      [](const std::string &s) { return upper(s.substr(0, 8)) == "BLASTER="; }))
        strings.push_back("BLASTER=" + _soundBlaster->blaster(_mpu401 ? _mpu401->settings().base : 0));
    for (const std::string &s : strings)
        if (e + s.size() + 1 < kEnvironment + kEnvironmentBytes - 0x100) {
            std::memcpy(memory.data() + e, s.data(), s.size());
            e += uint32_t(s.size());
            memory[e++] = 0;
        }
    memory[e++] = 0;
    memory[e++] = 1; // one string after: the program's path
    memory[e++] = 0;
    const std::string program = upper(_settings.program);
    std::memcpy(memory.data() + e, program.data(), program.size());
    memory[e + program.size()] = 0;

    const uint16_t environment = _dpmi->allocate(kEnvironment, kEnvironmentBytes - 1);
    const uint16_t psp = _dpmi->allocate(kPsp, 0xff);
    uint8_t *p = memory.data() + kPsp;
    p[0] = 0xcd; // INT 20h
    p[1] = 0x20;
    p[2] = 0x00; // the top of memory, A000h
    p[3] = 0xa0;
    p[0x2c] = uint8_t(environment);
    p[0x2d] = uint8_t(environment >> 8);
    const std::string tail = _settings.arguments.empty() ? std::string() : " " + _settings.arguments;
    const size_t length = std::min<size_t>(tail.size(), 126);
    p[0x80] = uint8_t(length);
    std::memcpy(p + 0x81, tail.data(), length);
    p[0x81 + length] = 0x0d;
    _dos.setDta(psp, kPsp, 0x80);

    Cpu &cpu = *_cpu;
    cpu.setSegment(Cpu::kEs, psp, kPsp);
    cpu.eip = eip;
    cpu.reg[Cpu::ESP] = esp;
    cpu.eflags |= Cpu::IF;
}

bool Machine::residentInterrupt(Cpu &cpu, uint8_t vector, bool real) {
    if (observe)
        observe(cpu, vector, real);
    if (vector == 0x2f && _mscdex.interrupt(cpu, real))
        return true;
    if (vector == 0x33)
        return _mouse.interrupt(cpu, real);
    // DOS/4G's own check that it's there: AL not 0 *(published)*.
    if (vector == 0x21 && !real && (cpu.reg[Cpu::EAX] & 0xffff) == 0xff00 && (cpu.reg[Cpu::EDX] & 0xffff) == 0x0078) {
        cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffffff00u) | 0xff;
        return true;
    }
    // DOS's busy flag, InDOS: never set, as DOS's functions are over by the time a handler runs.
    if (vector == 0x21 && (cpu.reg[Cpu::EAX] >> 8 & 0xff) == 0x34) {
        if (real)
            cpu.setSegment(Cpu::kEs, uint16_t(kInDos >> 4), kInDos & ~0xfu);
        else
            cpu.setSegment(Cpu::kEs, Dpmi::kData, 0);
        cpu.reg[Cpu::EBX] = real ? (cpu.reg[Cpu::EBX] & 0xffff0000u) | (kInDos & 0xf) : kInDos;
        return true;
    }
    return resident && resident(cpu, vector, real);
}

Error Machine::run(uint64_t cycles) {
    Cpu::RunEnd end = Cpu::RunEnd::kSlice;
    const uint64_t until = _board.now() + cycles;
    while (!ended()) {
        const uint64_t now = _board.now();
        if (now >= until)
            break;
        // The mouse driver calls the program's handler from its interrupt,
        // between two of the program's instructions.
        if (const std::optional<Mouse::Event> event = _mouse.takeEvent();
            event && !_dpmi->call(*_cpu, event->selector, event->offset))
            _mouse.keep(*event);
        else if (event) {
            Cpu &cpu = *_cpu;
            cpu.reg[Cpu::EAX] = event->condition;
            cpu.reg[Cpu::EBX] = event->buttons;
            cpu.reg[Cpu::ECX] = event->x;
            cpu.reg[Cpu::EDX] = event->y;
            cpu.reg[Cpu::ESI] = event->mickeysX;
            cpu.reg[Cpu::EDI] = event->mickeysY;
        }
        if (Error e = _board.run(until - now, end))
            return e;
        if (end != Cpu::RunEnd::kYield)
            break;
    }
    makeSound();
    return {};
}

void Machine::placeSoundBlaster() {
    if (!_settings.soundBlaster)
        return;
    _soundBlaster = std::make_unique<pc::SoundBlaster>(_board.scheduler, _board.dma, *_settings.soundBlaster);
    _soundBlaster->map(_board.bus);
    _soundBlaster->onIrq = [this](int irq, bool high) { _board.pics.setIrq(irq, high); };
    // Its FM chip at the base (the Pro's two banks at +0 and +2), at +8
    // for one bank, and at 388h, the AdLib's.
    _opl = std::make_unique<audio::OPLChip>(_soundBlaster->hasOpl3() ? audio::OPLChip::kOPL3 : audio::OPLChip::kOPL2);
    const uint16_t base = _settings.soundBlaster->base;
    if (_soundBlaster->hasOpl3())
        _board.placeOpl(*_opl, base);
    _board.placeOpl(*_opl, base + 8, 2);
    _board.placeOpl(*_opl, 0x388);
}

void Machine::placeMpu401() {
    if (!_settings.mpu401)
        return;
    _mpu401 = std::make_unique<pc::Mpu401>(_board.scheduler, *_settings.mpu401);
    _mpu401->map(_board.bus);
    _mpu401->onMessage = [this](uint64_t cycle, uint32_t message) { _midiEvents.push_back({cycle, message, {}}); };
    _mpu401->onExclusive = [this](uint64_t cycle, std::vector<uint8_t> message) {
        _midiEvents.push_back({cycle, 0, std::move(message)});
    };
    _midi = std::make_unique<audio::GeneralMidiSynth>(_settings.midiInstruments ? _settings.midiInstruments
                                                                                : audio::generalMidi());
}

void Machine::makeSound() {
    if (!_soundBlaster && !_mpu401 && _settings.discs.empty())
        return;
    std::vector<int16_t> dsp;
    size_t frames = 0;
    if (_soundBlaster) {
        _soundBlaster->produce(dsp);
        frames = dsp.size() / 2;
    } else {
        const uint64_t due = _board.scheduler.now() * kSoundRate / pc::kClockRate;
        frames = due > _soundFrames ? size_t(due - _soundFrames) : 0;
    }
    if (!frames)
        return;
    std::vector<int32_t> mix(frames * 2);
    if (_soundBlaster) {
        std::vector<int16_t> fm(frames * 2);
        _opl->render(fm.data(), frames, kSoundRate);
        const auto [left, right] = _soundBlaster->fmGain();
        for (size_t i = 0; i < frames * 2; ++i)
            mix[i] = dsp[i] + int32_t((int64_t(fm[i]) * (i & 1 ? right : left)) >> 12);
    }
    if (_mpu401)
        addMidi(mix, frames);
    // A disc's audio, as the drive's line out into the card's: at full scale *(guessed)*.
    _mscdex.addAudio(_soundFrames, mix.data(), frames);
    _soundFrames += frames;
    for (const int32_t s : mix)
        _sound.push_back(int16_t(std::clamp(s, -32768, 32767)));
    if (_sound.size() > kKeptSound)
        _sound.erase(_sound.begin(), _sound.end() - std::ptrdiff_t(kKeptSound));
}

// The synthesizer is given each message at the frame its cycle falls in,
// so the same program plays the same music. It's mixed at full scale, as
// a synthesizer's line out into the card's *(guessed)*.
void Machine::addMidi(std::vector<int32_t> &mix, size_t frames) {
    if (_midiEvents.empty() && _midi->voices() == 0)
        return;
    std::vector<int16_t> part;
    size_t done = 0;
    const auto renderTo = [&](size_t to) {
        if (to <= done)
            return;
        part.resize((to - done) * 2);
        _midi->read(part.data(), int(to - done), kSoundRate);
        for (size_t i = 0; i < part.size(); ++i)
            mix[done * 2 + i] += part[i];
        done = to;
    };
    size_t sent = 0;
    for (; sent < _midiEvents.size(); ++sent) {
        MidiEvent &e = _midiEvents[sent];
        const uint64_t frame = e.cycle * kSoundRate / pc::kClockRate;
        // One made later than its sound, by a frame's rounding, waits.
        if (frame >= _soundFrames + frames)
            break;
        renderTo(frame > _soundFrames ? size_t(frame - _soundFrames) : 0);
        if (e.exclusive.empty())
            _midi->send(e.message);
        else
            _midi->sendExclusive(std::move(e.exclusive));
    }
    _midiEvents.erase(_midiEvents.begin(), _midiEvents.begin() + std::ptrdiff_t(sent));
    renderTo(frames);
}

void Machine::takeSound(std::vector<int16_t> &out) {
    out.insert(out.end(), _sound.begin(), _sound.end());
    _sound.clear();
}

} // namespace reluva::dos
