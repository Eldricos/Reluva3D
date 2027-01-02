// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/machine.h"

#include "audio/general_midi.h"
#include "audio/midi.h"
#include "audio/opl_chip.h"
#include "common/coff.h"
#include "common/p3.h"
#include "common/le.h"
#include "emulation/x86/cdaudio.h"
#include "emulation/x86/glide/glide2_x86.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <utility>
#include <cstdio>
#include <array>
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
// 52h's list of lists, and the system file table it leads to.
constexpr uint32_t kListOfLists = 0xe000;
constexpr uint32_t kFileTable = 0xe100;
constexpr int kFileTableEntries = 20;      // as many as a PSP's handles
constexpr uint32_t kFileEntryBytes = 0x3b; // DOS 4.0 to 6's *(published)*
constexpr uint32_t kEnvironment = 0x10000;
constexpr uint32_t kEnvironmentBytes = 0x800;
constexpr uint32_t kPsp = kEnvironment + kEnvironmentBytes;
constexpr uint32_t kConventional = kPsp + 0x100;
// The sound takeSound() keeps at most: 4 seconds' stereo frames.
constexpr size_t kKeptSound = size_t(Machine::kSoundRate) * 2 * 4;
// The program's objects, above the high memory area.
constexpr uint32_t kImage = 0x110000;
constexpr int kNotFound = 2; // DOS's errors for EXEC
constexpr int kNoMemory = 8;
constexpr int kBadFormat = 11;
constexpr uint16_t kCrashed = 0x00ff; // 4Dh's for a child an exception ended *(guessed)*
constexpr uint32_t kPage = 0x1000;

uint32_t pageUp(uint64_t v) {
    return uint32_t((v + kPage - 1) & ~uint64_t(kPage - 1));
}

std::string upper(std::string s) {
    for (char &c : s)
        c = char(std::toupper(uint8_t(c)));
    return s;
}

} // namespace

Machine::Machine(const Settings &settings)
    : _settings(settings), _drives{settings.drives, {}, settings.writes},
      _cpu(std::make_unique<Cpu>(settings.memoryBytes)),
      _board(pc::Board::Settings{settings.instructionsPerSecond, settings.start, settings.memoryBytes >> 10,
                                 settings.speedLimit}),
      _bios(Bios::Settings{settings.memoryBytes >> 10, settings.start}),
      _vga(_board.scheduler, pc::Vga::Settings{vgaAddress(), kVgaBytes}), _mscdex(settings.cdDrives) {
    _drives.serve(_files);
    _dos.clock = [this] { return _board.cmos.now(); };
    _dos.key = [this](Caller &c, uint16_t &key, bool take) { return _bios.nextKey(c, key, take); };
    _dos.flushKeys = [this](Caller &c) { _bios.flushKeys(c); };
    _mscdex.clock = [this] { return _board.scheduler.now(); };
    _dos.screen = [this](std::string_view text) { _bios.write(*_cpu, text); };
    _dos.driveKind = [this](char drive) {
        if (!_drives.folders.contains(drive))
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

Error Machine::load() {
    if (Error e = layOutDiscs())
        return e;
    const std::optional<stdfs::path> file = _drives.map(upper(_settings.program), false);
    if (!file)
        return Error::fail("the program's drive isn't there: " + _settings.program);
    std::ifstream in(*file, std::ios::binary);
    if (!in)
        return Error::fail("can't open " + file->string());
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    LeImage image;
    CoffImage coff;
    P3Image p3;
    const Error notLe = parseLe(bytes, image);
    const Error notP3 = notLe ? parseP3(bytes, p3) : Error::fail("");
    const bool pharLap = notLe && !notP3;
    const bool djgpp = notLe && !pharLap && !parseCoff(bytes, coff);
    if (notLe && !pharLap && !djgpp) {
        // A Phar Lap program that isn't supported says so; otherwise it's none of them.
        if (notP3.message != "not a Phar Lap program")
            return notP3;
        return Error::fail(notLe.message + ", nor a Phar Lap or DJGPP program");
    }
    if (_settings.glide && vgaAddress() < kImage + kGlideBytes)
        return Error::fail("the machine's memory is too small for the Voodoo's");
    if (!djgpp && !pharLap && imageBytes(image) >= memoryEnd() - kImage)
        return Error::fail("the program doesn't fit in the machine's memory");
    placeGlide();
    _process = Process{};
    _process.program = upper(_settings.program);
    _process.tail = _settings.arguments.empty() ? std::string() : " " + _settings.arguments;
    // A DJGPP or Phar Lap program's block is the host's, from its linear memory.
    const uint32_t at = djgpp || pharLap ? kImage : kImage + imageBytes(image);
    x86::Memory &memory = _cpu->memory();

    // Made first, as a 16-bit object's selector is the host's.
    _dpmi.emplace(_dos, _bios,
                  Dpmi::Settings{.conventionalStart = kConventional, .extendedStart = at, .extendedEnd = memoryEnd()});
    if (!djgpp && !pharLap)
        if (Error e = place(bytes, image, kImage))
            return e;
    if (Error e = placeModuleLoader())
        return e;
    _board.attach(*_cpu, _dpmi->hooks({}));
    _bios.attach(&_board.bus);
    _vga.attach(std::span<uint8_t>(memory.data(), memory.size()));
    _vga.map(_board.bus);
    // Planar, the window at A0000h is the planes', reached through the latches.
    _vga.onPlanar = [this](bool planar) {
        if (!planar) {
            _cpu->setDeviceMemory(0, 0, nullptr, nullptr);
            return;
        }
        _cpu->setDeviceMemory(
            0xa0000, pc::Vga::kPlaneBytes, [this](uint32_t offset) { return _vga.planarLoad(offset); },
            [this](uint32_t offset, uint8_t value) { _vga.planarStore(offset, value); });
    };
    _bios.attachVga(&_vga);
    placeSoundBlaster();
    placeUltraSound();
    placeMpu401();
    _dpmi->resident = [this](Cpu &cpu, uint8_t vector, bool real) { return residentInterrupt(cpu, vector, real); };
    _dpmi->start(*_cpu);
    _mscdex.start(*_cpu);
    placeNetwork();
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
    _dos.exec = [this](Cpu &cpu, const Interrupt21::Exec &e) { return exec(cpu, e); };
    _dos.onExit = [this](Cpu &cpu, uint8_t code) {
        if (_parents.empty())
            return false;
        // After DOS's handler, which may yet write its flags to the
        // caller's frame: the parent comes back at the yield.
        _ending = uint16_t(code);
        cpu.yield();
        return true;
    };
    _dpmi->onTerminate = [this](Cpu &cpu, const Dpmi::Frame &f) {
        report(cpu, f.number, f.eip, f.cs, f.esp, f.ss, f.eflags, "given back to the host's default handler");
        if (_parents.empty())
            return false;
        endChild(cpu, kCrashed);
        return true;
    };
    _cpu->onFault = [this](Cpu &c, const Cpu::Fault &f) {
        if (_dpmi->exception(c, f))
            return true;
        report(c, Dpmi::exceptionNumber(f).value_or(0), c.eip, c.sreg[Cpu::kCs], c.reg[Cpu::ESP], c.sreg[Cpu::kSs],
               c.eflags, f.message);
        if (_parents.empty())
            return false;
        endChild(c, kCrashed);
        return true;
    };

    for (const std::string &s : _settings.environment)
        _process.environment.push_back(s);
    // Where the card is, as its setup put it in AUTOEXEC.BAT.
    if (_soundBlaster && std::none_of(_process.environment.begin(), _process.environment.end(),
                                      [](const std::string &s) { return upper(s.substr(0, 8)) == "BLASTER="; }))
        _process.environment.push_back("BLASTER=" + _soundBlaster->blaster(_mpu401 ? _mpu401->settings().base : 0));
    if (_ultrasound)
        _ultrasound->addEnvironment(_process.environment, _settings.ultradir);
    const std::string &program = _process.program;
    _files.setCurrent(program.substr(0, program.rfind('\\') + 1));
    if (djgpp)
        return startCoff(bytes, coff);
    if (pharLap)
        return startP3(bytes, p3);
    if (!startsIn(image))
        return Error::fail("the program has no start or no stack");
    startProcess(_process.objects[image.eipObject - 1] + image.eip, _process.objects[image.espObject - 1] + image.esp,
                 kEnvironment, kPsp);
    return {};
}

uint32_t Machine::imageBytes(const LeImage &image) {
    uint64_t bytes = 0;
    for (const LeImage::Object &o : image.objects)
        bytes = pageUp(bytes + std::max<uint32_t>(o.size, 1));
    return uint32_t(std::min<uint64_t>(bytes, 0xffffffffu));
}

bool Machine::startsIn(const LeImage &image) const {
    const size_t n = _process.objects.size();
    return image.eipObject != 0 && image.eipObject <= n && image.espObject != 0 && image.espObject <= n;
}

// The Voodoo, made before the program is placed so that its imports find
// it: the library DOS/4GW would load from GLIDE2X.OVL, served by
// Reluva's Glide 2.
void Machine::placeGlide() {
    if (!_settings.glide || _glide)
        return;
    _glideMemory = std::make_unique<x86::Arena>(*_cpu, memoryEnd(), vgaAddress());
    _glide = std::make_unique<glide::Glide2Dll>(*_cpu, *_glideMemory, *_settings.glide);
    _glide->core().log = [this](const std::string &line) {
        if (log)
            log(line);
    };
    _glide->core().onSwap = [this] { _glideChanged = true; };
    _glide->onFrontChanged = [this] { _glideChanged = true; };
    _glide->readFile = [this](const std::string &path, std::vector<uint8_t> &bytes) {
        const std::optional<stdfs::path> file = _drives.map(_files.fullPath(path), false);
        std::ifstream in;
        if (file)
            in.open(*file, std::ios::binary);
        if (!in)
            return false;
        bytes.assign(std::istreambuf_iterator<char>(in), {});
        return true;
    };
}

// A procedure a program imports from GLIDE2X, by its name: decorated as
// stdcall's are ("_grDrawTriangle@12"), the library's own way, or as C's
// ("_grDrawTriangle"), its caller popping the arguments *(inferred)*.
// Watcom's register convention ("grDrawTriangle_") and ordinals aren't
// taken: nothing says which numbers the library gave its procedures.
std::optional<uint32_t> Machine::importGlide(const std::string &module, const std::string &name) {
    if (!_glide || upper(module) != "GLIDE2X" || name.empty())
        return std::nullopt;
    const std::map<std::string, uint32_t> &exports = _glide->exports();
    if (const auto it = exports.find(name); it != exports.end())
        return it->second;
    if (name.find('@') != std::string::npos || name.back() == '_')
        return std::nullopt;
    const std::string bare = name.front() == '_' ? name : "_" + name;
    for (const auto &[decorated, address] : exports)
        if (decorated.compare(0, bare.size() + 1, bare + "@") == 0)
            return _glide->cdeclExport(decorated);
    return std::nullopt;
}

// DOS/16M's loader, for a program that loads GLIDE2X.OVL itself through
// it (GTA's demo) rather than importing from it.
Error Machine::placeModuleLoader() {
    if (!_glide || _modules)
        return {};
    const uint32_t at = _glideMemory->alloc(ModuleLoader::kBytes, Cpu::kPageSize);
    if (!at)
        return Error::fail("there's no memory for DOS/16M's module loader");
    _modules = std::make_unique<ModuleLoader>();
    _modules->has = [](const std::string &module) { return module == "GLIDE2X"; };
    _modules->find = [this](const std::string &, const std::string &procedure) -> std::optional<uint32_t> {
        // Its own names are in capitals ("_GRBUFFERCLEAR@12").
        for (const auto &[decorated, address] : _glide->exports())
            if (upper(decorated) == upper(procedure))
                return address;
        return std::nullopt;
    };
    _modules->log = [this](const std::string &line) {
        if (log)
            log("DOS/16M: " + line);
    };
    return _modules->place(*_cpu, *_dpmi, at, Dpmi::Settings{}.hostCall);
}

pc::Vga::Frame Machine::frame() {
    // The pass-through shows the VGA's but for an open window not deactivated.
    if (!_glide || !_glide->core().sstIsOpen() || !_glide->core().active())
        return _vga.frame();
    glide::Pipeline &pipeline = _glide->core().pipeline();
    if (!_glideChanged && _glideFrame.width == pipeline.width() && _glideFrame.height == pipeline.height())
        return _glideFrame;
    _glideChanged = false;
    pipeline.present(_glidePicture);
    pc::Vga::Frame &f = _glideFrame;
    f.width = _glidePicture.w;
    f.height = _glidePicture.h;
    f.direct.resize(size_t(f.width) * size_t(f.height) * 3);
    for (int y = 0; y < f.height; ++y) {
        const uint8_t *from = _glidePicture.row(y);
        uint8_t *to = f.direct.data() + size_t(y) * size_t(f.width) * 3;
        for (int x = 0; x < f.width; ++x)
            std::copy_n(from + size_t(x) * 4, 3, to + size_t(x) * 3);
    }
    return f;
}

// Each object on a page of its own, one after another from `at`: a flat
// program takes them wherever they're put, by its fixups.
Error Machine::place(const std::vector<uint8_t> &bytes, const LeImage &image, uint32_t at) {
    LeLoadOptions options;
    options.import = [this](const std::string &module, uint32_t, const std::string &name) {
        return importGlide(module, name);
    };
    // A 32-bit object is in the flat segments. A 16-bit one (a thunk to
    // 16-bit code, as GTA's demo has) gets a segment of its own, from its
    // first byte: its code masks its offsets to the page's, so it takes
    // them from there.
    for (const LeImage::Object &o : image.objects) {
        options.addresses.push_back(at);
        _process.sizes.push_back(o.size);
        const bool bits16 = !o.is32Bit();
        const uint16_t selector =
            bits16       ? _dpmi->allocate(at, std::max<uint32_t>(o.size, 1) - 1, o.isCode() ? 0xfa : 0xf2, true)
            : o.isCode() ? Dpmi::kCode
                         : Dpmi::kData;
        if (!selector)
            return Error::fail("there's no selector for object " + std::to_string(options.addresses.size()));
        options.selectors.push_back(selector);
        options.bases.push_back(bits16 ? at : 0);
        at = pageUp(uint64_t(at) + std::max<uint32_t>(o.size, 1));
    }
    std::vector<LeLoadedObject> loaded;
    if (Error e = loadLe(bytes, image, options, loaded))
        return e;
    x86::Memory &memory = _cpu->memory();
    for (const LeLoadedObject &o : loaded) {
        if (uint64_t(o.address) + o.bytes.size() > memory.size())
            return Error::fail("the program doesn't fit in the machine's memory");
        std::copy(o.bytes.begin(), o.bytes.end(), memory.begin() + o.address);
        _cpu->noteWrite(o.address, uint32_t(o.bytes.size()));
    }
    _process.objects = options.addresses;
    return {};
}

// The PSP and environment as DOS/4GW gives them to a program: ES the
// PSP's selector, its environment word a selector too *(published)*.
Machine::Started Machine::startProcess(uint32_t eip, uint32_t esp, uint32_t environmentAt, uint32_t pspAt) {
    x86::Memory &memory = _cpu->memory();
    uint32_t e = environmentAt;
    for (const std::string &s : _process.environment)
        if (e + s.size() + 1 < environmentAt + kEnvironmentBytes - 0x100) {
            std::memcpy(memory.data() + e, s.data(), s.size());
            e += uint32_t(s.size());
            memory[e++] = 0;
        }
    memory[e++] = 0;
    memory[e++] = 1; // one string after: the program's path
    memory[e++] = 0;
    const std::string &program = _process.program;
    const size_t name = std::min<size_t>(program.size(), 0x80);
    std::memcpy(memory.data() + e, program.data(), name);
    memory[e + name] = 0;
    const auto environmentBytes = uint16_t(e + name + 1 - environmentAt);
    _process.psp = pspAt;

    const uint16_t environment = _dpmi->allocate(environmentAt, kEnvironmentBytes - 1);
    const uint16_t psp = _dpmi->allocate(pspAt, 0xff);
    uint8_t *p = memory.data() + pspAt;
    std::fill_n(p, 0x100, 0);
    p[0] = 0xcd; // INT 20h
    p[1] = 0x20;
    p[2] = 0x00; // the top of memory, A000h
    p[3] = 0xa0;
    p[0x2c] = uint8_t(environment);
    p[0x2d] = uint8_t(environment >> 8);
    const size_t length = std::min<size_t>(_process.tail.size(), 126);
    p[0x80] = uint8_t(length);
    std::memcpy(p + 0x81, _process.tail.data(), length);
    p[0x81 + length] = 0x0d;
    _dos.setDta(psp, pspAt, 0x80);

    Cpu &cpu = *_cpu;
    cpu.setSegment(Cpu::kCs, Dpmi::kCode, 0);
    for (const int s : {Cpu::kDs, Cpu::kSs, Cpu::kFs, Cpu::kGs})
        cpu.setSegment(s, Dpmi::kData, 0);
    cpu.setSegment(Cpu::kEs, psp, pspAt);
    cpu.eip = eip;
    cpu.reg[Cpu::ESP] = esp;
    cpu.eflags |= Cpu::IF;
    return {psp, environmentBytes};
}

// As DJGPP's go32 stub leaves a program, from what the program's own
// start-up reads (docs/common/dos/djgpp.md): its sections in one block of
// linear memory, at their addresses from the block's base, CS and DS over
// the block, FS the stub's information, and a transfer buffer in DOS
// memory with the stub's selectors over it.
// A CD drive with an image and no folder: its files the image's.
Error Machine::layOutDiscs() {
    const stdfs::path cache = !_settings.discCache.empty() ? _settings.discCache
                              : _settings.writes.empty()   ? stdfs::path{}
                                                           : _settings.writes / "discs";
    std::error_code e;
    for (const auto &[drive, image] : _settings.discs) {
        if (_drives.folders.contains(drive) || stdfs::is_directory(image, e) || cache.empty())
            continue;
        auto disc = std::make_shared<DiscDrive>();
        if (Error err = disc->open(image, cache / std::string(1, drive)))
            return err;
        _drives.folders[drive] = disc->folder();
        _drives.discs[drive] = std::move(disc);
    }
    return {};
}

Error Machine::startCoff(const std::vector<uint8_t> &bytes, const CoffImage &image) {
    // A page past the image for the stack the start-up has before it
    // takes its own *(guessed)*.
    const uint32_t size = pageUp(image.end()) + kPage;
    const uint32_t block = _dpmi->allocateMemory(size);
    if (!block)
        return Error::fail("the program doesn't fit in the machine's memory");
    x86::Memory &memory = _cpu->memory();
    for (const CoffImage::Section &s : image.sections)
        if (s.stored())
            std::copy_n(bytes.begin() + s.offset, s.size, memory.begin() + block + s.address);
        else
            std::fill_n(memory.begin() + block + s.address, s.size, 0);
    _cpu->noteWrite(block, size);
    _process.objects = {block};
    _process.sizes = {size};

    std::vector<uint8_t> info = image.stubInfo;
    if (info.empty()) {
        // A COFF program with no stub: its information as a stub with
        // stubedit's defaults would have it *(guessed)*.
        info.assign(CoffImage::kStubInfoBytes, 0);
        std::memcpy(info.data(), "go32stub, v 2.02", 16);
        info[0x10] = uint8_t(CoffImage::kStubInfoBytes);
        info[0x16] = 0x04; // 256 KB of stack
        info[0x21] = 0x40; // a 16 KB transfer buffer
    }
    const auto put16 = [&](size_t at, uint32_t v) {
        info[at] = uint8_t(v);
        info[at + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v);
        put16(at + 2, v >> 16);
    };
    // The transfer buffer: stubedit's bufsize, 2 KB to 63 KB *(published)*.
    const uint32_t buffer = std::clamp<uint32_t>(uint32_t(info[0x20]) | uint32_t(info[0x21]) << 8, 0x800, 0xfc00);
    const uint32_t bufferAt = _dpmi->allocateDos((buffer + 15) / 16);
    const uint32_t infoAt = _dpmi->allocateDos((CoffImage::kStubInfoBytes + 15) / 16);
    if (!bufferAt || !infoAt)
        return Error::fail("no DOS memory for the program's transfer buffer");
    const uint16_t code = _dpmi->allocate(block, size - 1, 0xfa);
    const uint16_t data = _dpmi->allocate(block, size - 1);
    // The stub's own: the program's exit copies its last instructions
    // there, 16-bit code, and runs them on a stack there.
    const uint16_t stubData = _dpmi->allocate(bufferAt, buffer - 1, 0xf2, true);
    const uint16_t stubCode = _dpmi->allocate(bufferAt, buffer - 1, 0xfa, true);
    const uint16_t infoSelector = _dpmi->allocate(infoAt, CoffImage::kStubInfoBytes - 1);
    if (!code || !data || !stubData || !stubCode || !infoSelector)
        return Error::fail("no descriptors for the program");

    const Started started = startProcess(image.entry, size, kEnvironment, kPsp);
    // The fields the start-up reads *(from the code)*: the block's handle
    // and size, the stub's selectors and the buffer's segment, the PSP's
    // selector, the environment's size.
    put32(0x18, block);
    put32(0x1c, size);
    put16(0x22, stubData);
    put16(0x24, bufferAt >> 4);
    put16(0x26, started.psp);
    put16(0x28, stubCode);
    put16(0x2a, started.environmentBytes);
    std::copy(info.begin(), info.end(), memory.begin() + infoAt);

    Cpu &cpu = *_cpu;
    cpu.setSegment(Cpu::kCs, code, block);
    for (const int s : {Cpu::kDs, Cpu::kEs, Cpu::kSs, Cpu::kGs})
        cpu.setSegment(s, data, block);
    cpu.setSegment(Cpu::kFs, infoSelector, infoAt);
    return {};
}

// As Phar Lap's extender leaves a flat program *(inferred)*: its image,
// unpacked, at the start of one block with the extra pages it asks for
// after, CS and DS over the block from 0, ES the PSP's. Its own calls go
// to PharLap.
Error Machine::startP3(const std::vector<uint8_t> &bytes, const P3Image &image) {
    std::vector<uint8_t> loaded;
    if (Error e = loadP3(bytes, image, loaded))
        return e;
    const uint64_t size = uint64_t(pageUp(image.memoryBytes)) + uint64_t(image.minimumExtra) * P3Image::kPage;
    const uint32_t block = size < memoryEnd() ? _dpmi->allocateMemory(uint32_t(size)) : 0;
    if (!block)
        return Error::fail("the program doesn't fit in the machine's memory");
    x86::Memory &memory = _cpu->memory();
    std::copy(loaded.begin(), loaded.end(), memory.begin() + block);
    std::fill_n(memory.begin() + block + loaded.size(), size_t(size) - loaded.size(), 0);
    _cpu->noteWrite(block, uint32_t(size));
    _process.objects = {block};
    _process.sizes = {uint32_t(size)};
    const uint16_t code = _dpmi->allocate(block, uint32_t(size) - 1, 0xfa);
    const uint16_t data = _dpmi->allocate(block, uint32_t(size) - 1);
    if (!code || !data)
        return Error::fail("no descriptors for the program");
    const Started started = startProcess(image.eip, image.esp, kEnvironment, kPsp);
    Cpu &cpu = *_cpu;
    cpu.setSegment(Cpu::kCs, code, block);
    for (const int s : {Cpu::kDs, Cpu::kSs, Cpu::kFs, Cpu::kGs})
        cpu.setSegment(s, data, block);
    const uint16_t environment = uint16_t(memory[kPsp + 0x2c] | memory[kPsp + 0x2d] << 8);
    _pharLap =
        std::make_unique<PharLap>(*_dpmi, PharLap::Program{code, data, started.psp, environment,
                                                           uint16_t(_dos.versionMinor << 8 | _dos.versionMajor)});
    _pharLap->onUnsupported = [this](uint8_t ah, uint8_t al) {
        if (_dos.onUnsupported)
            _dos.onUnsupported(ah, al);
    };
    _dos.pharLapExec = true;
    return _pharLap->start(cpu);
}

// EXEC as DOS/4GW has it: a bound or stubbed 32-bit program, or the
// extender itself with the program first in its tail, run as a child
// that its parent waits for *(published)*.
int Machine::exec(Cpu &cpu, const Interrupt21::Exec &e) {
    std::vector<uint8_t> bytes;
    LeImage image;
    const auto read = [&](const std::string &path) {
        const std::optional<stdfs::path> file = _drives.map(path, false);
        std::ifstream in;
        if (file)
            in.open(*file, std::ios::binary);
        if (!in)
            return kNotFound;
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return parseLe(bytes, image) ? kBadFormat : 0;
    };
    std::string program = _files.fullPath(e.program);
    std::string tail = e.tail;
    if (const int error = read(program)) {
        const std::string name = program.substr(program.rfind('\\') + 1);
        if (error != kBadFormat || (name != "DOS4GW.EXE" && name != "DOS4G.EXE"))
            return error;
        const size_t first = tail.find_first_not_of(' ');
        if (first == std::string::npos)
            return kNotFound;
        const size_t end = std::min(tail.find(' ', first), tail.size());
        std::string named = tail.substr(first, end - first);
        if (named.find('.', named.find_last_of("\\:") + 1) == std::string::npos)
            named += ".EXE";
        program = _files.fullPath(named);
        tail = tail.substr(end);
        if (const int again = read(program))
            return again;
    }

    Parent parent;
    parent.client = _dpmi->client();
    parent.dta = _dos.dta();
    parent.handles = _files.handles();
    const uint32_t at = _dpmi->allocateMemory(imageBytes(image));
    const uint32_t dos = _dpmi->allocateDos((kEnvironmentBytes + 0x100) / 16);
    if (!at || !dos) {
        _dpmi->endClient(cpu, parent.client);
        return kNoMemory;
    }
    Process child;
    child.program = program;
    child.tail = tail;
    if (e.environment) { // its strings, to the empty one
        const x86::Memory &memory = _cpu->memory();
        std::string s;
        for (uint32_t i = *e.environment; i < memory.size() && i < *e.environment + 0x8000; ++i) {
            if (memory[i]) {
                s += char(memory[i]);
                continue;
            }
            if (s.empty())
                break;
            child.environment.push_back(s);
            s.clear();
        }
    } else {
        child.environment = _process.environment;
    }
    parent.process = std::exchange(_process, std::move(child));
    if (place(bytes, image, at) || !startsIn(image)) {
        _process = std::move(parent.process);
        _dpmi->endClient(cpu, parent.client);
        return kBadFormat;
    }
    _starting = Start{_process.objects[image.eipObject - 1] + image.eip,
                      _process.objects[image.espObject - 1] + image.esp, dos};
    _parents.push_back(std::move(parent));
    // After DOS's handler, which may yet write its flags to the caller's
    // frame: the child starts at the yield, the parent's state then kept.
    cpu.yield();
    return 0;
}

void Machine::startChild() {
    const Start start = *_starting;
    _starting.reset();
    const Cpu &cpu = *_cpu;
    Parent &parent = _parents.back();
    parent.reg = cpu.reg;
    for (size_t s = 0; s < parent.sreg.size(); ++s) {
        parent.sreg[s] = cpu.sreg[s];
        parent.bases[s] = cpu.segmentBase(int(s));
    }
    parent.eip = cpu.eip;
    parent.eflags = cpu.eflags;
    parent.folder = _files.folder();
    const std::string &program = _process.program;
    _files.setCurrent(program.substr(0, program.rfind('\\') + 1));
    startProcess(start.eip, start.esp, start.dos, start.dos + kEnvironmentBytes);
}

// The child's end, as DOS's: its files closed, what the host gave it
// freed, and its parent on from its EXEC with CF clear and AX 0.
void Machine::endChild(Cpu &cpu, uint16_t returned) {
    Parent was = std::move(_parents.back());
    _parents.pop_back();
    for (const int handle : _files.handles())
        if (std::find(was.handles.begin(), was.handles.end(), handle) == was.handles.end())
            _files.close(handle);
    _dpmi->endClient(cpu, was.client);
    _process = std::move(was.process);
    _dos.setDta(was.dta.selector, was.dta.base, was.dta.offset);
    _dos.setChildReturn(returned);
    _files.setCurrent(was.folder);
    cpu.reg = was.reg;
    for (size_t s = 0; s < was.sreg.size(); ++s)
        cpu.setSegment(int(s), was.sreg[s], was.bases[s]);
    cpu.eip = was.eip;
    cpu.eflags = was.eflags & ~Cpu::CF;
    cpu.reg[Cpu::EAX] &= 0xffff0000u;
}

namespace {

// Intel's names for the exceptions *(published)*.
std::string exceptionName(uint8_t number) {
    static constexpr std::array<std::string_view, 20> kNames = {
        "divide error",
        "debug",
        "non-maskable interrupt",
        "breakpoint",
        "overflow",
        "BOUND range exceeded",
        "invalid opcode",
        "device not available",
        "double fault",
        "coprocessor segment overrun",
        "invalid TSS",
        "segment not present",
        "stack-segment fault",
        "general protection",
        "page fault",
        "reserved",
        "x87 floating-point error",
        "alignment check",
        "machine check",
        "SIMD floating-point",
    };
    return number < kNames.size() ? std::string(kNames[number]) : "exception";
}

std::string hex(uint32_t v, int digits) {
    char t[16];
    std::snprintf(t, sizeof t, "%0*X", digits, v);
    return t;
}

} // namespace

// What a person needs to see where a program failed: the exception, the
// place in the program's objects, the registers, the code and the stack.
void Machine::report(Cpu &cpu, uint8_t number, uint32_t eip, uint16_t cs, uint32_t esp, uint16_t ss, uint32_t eflags,
                     const std::string &why) {
    const auto baseOf = [&](uint16_t selector) {
        const Dpmi::Descriptor *d = _dpmi->descriptor(selector);
        return d ? d->base : 0;
    };
    const x86::Memory &memory = cpu.memory();
    const uint32_t code = baseOf(cs) + eip;
    std::string r = "Program: " + _process.program;
    for (auto parent = _parents.rbegin(); parent != _parents.rend(); ++parent)
        r += ", run by " + parent->process.program;
    r += "\nException " + hex(number, 2) + "h, " + exceptionName(number) + ": " + why + "\n";
    r += "At " + hex(cs, 4) + ":" + hex(eip, 8);
    for (size_t i = 0; i < _process.objects.size(); ++i)
        if (code >= _process.objects[i] && code - _process.objects[i] < std::max<uint32_t>(_process.sizes[i], 1))
            r += ", object " + std::to_string(i + 1) + " + " + hex(code - _process.objects[i], 8);
    r += "\n";
    static constexpr std::array<std::pair<const char *, int>, 8> kRegisters = {{{"EAX", Cpu::EAX},
                                                                                {"EBX", Cpu::EBX},
                                                                                {"ECX", Cpu::ECX},
                                                                                {"EDX", Cpu::EDX},
                                                                                {"ESI", Cpu::ESI},
                                                                                {"EDI", Cpu::EDI},
                                                                                {"EBP", Cpu::EBP},
                                                                                {"ESP", Cpu::ESP}}};
    for (size_t i = 0; i < kRegisters.size(); ++i) {
        const uint32_t v = kRegisters[i].second == Cpu::ESP ? esp : cpu.reg[size_t(kRegisters[i].second)];
        r += std::string(kRegisters[i].first) + "=" + hex(v, 8) + (i % 4 == 3 ? "\n" : " ");
    }
    r += "EFLAGS=" + hex(eflags, 8) + " CS=" + hex(cs, 4) + " DS=" + hex(cpu.sreg[Cpu::kDs], 4) +
         " ES=" + hex(cpu.sreg[Cpu::kEs], 4) + " FS=" + hex(cpu.sreg[Cpu::kFs], 4) +
         " GS=" + hex(cpu.sreg[Cpu::kGs], 4) + " SS=" + hex(ss, 4) + "\n";
    r += "Code:";
    for (uint32_t i = 0; i < 16; ++i)
        if (uint64_t(code) + i < memory.size())
            r += " " + hex(memory[code + i], 2);
    r += "\nStack:";
    const uint32_t stack = baseOf(ss) + esp;
    for (uint32_t i = 0; i < 8; ++i) {
        const uint64_t at = uint64_t(stack) + i * 4;
        if (at + 4 <= memory.size())
            r += " " +
                 hex(uint32_t(memory[at] | memory[at + 1] << 8 | memory[at + 2] << 16) | uint32_t(memory[at + 3]) << 24,
                     8);
    }
    r += "\nObjects:";
    for (size_t i = 0; i < _process.objects.size(); ++i)
        r += " " + std::to_string(i + 1) + " at " + hex(_process.objects[i], 8) + " (" + hex(_process.sizes[i], 1) +
             "h bytes)";
    _crashReport = r + "\n";
}

bool Machine::residentInterrupt(Cpu &cpu, uint8_t vector, bool real) {
    if (observe)
        observe(cpu, vector, real);
    if (vector == 0x2f && _mscdex.interrupt(cpu, real))
        return true;
    if (_ipx && vector == 0x2f && _ipx->interrupt2f(cpu))
        return true;
    if (_ipx && vector == 0x7a && real) {
        _ipx->call(cpu);
        return true;
    }
    if (vector == 0x33)
        return _mouse.interrupt(cpu, real);
    if (_modules && !real && _modules->call(cpu, *_dpmi, vector))
        return true;
    if (_pharLap && vector == 0x21 && !real && _pharLap->interrupt21(cpu))
        return true;
    // DOS/4G's own check that it's there: AL not 0 *(published)*. With the
    // module loader, GS its kernel's selector, where the program looks
    // for it *(seen, not traced)*.
    if (vector == 0x21 && !real && (cpu.reg[Cpu::EAX] & 0xffff) == 0xff00 && (cpu.reg[Cpu::EDX] & 0xffff) == 0x0078) {
        cpu.reg[Cpu::EAX] = (cpu.reg[Cpu::EAX] & 0xffffff00u) | 0xff;
        if (_modules)
            cpu.setSegment(Cpu::kGs, _modules->kernel(), _modules->kernelBase());
        return true;
    }
    // The list of lists, its system file table made up of the files open
    // now, for a program that reads an open file's size and time there
    // (DJGPP's fstat).
    if (vector == 0x21 && (cpu.reg[Cpu::EAX] >> 8 & 0xff) == 0x52) {
        writeFileTables();
        if (real)
            cpu.setSegment(Cpu::kEs, uint16_t(kListOfLists >> 4), kListOfLists & ~0xfu);
        else
            cpu.setSegment(Cpu::kEs, Dpmi::kData, 0);
        cpu.reg[Cpu::EBX] = real ? (cpu.reg[Cpu::EBX] & 0xffff0000u) | (kListOfLists & 0xf) : kListOfLists;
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

// As DOS 4.0 to 6 has them *(published)*: the list of lists' pointer to
// the first file table at 04h; a table's next one and its count, then its
// entries; and the PSP's job file table, each handle its entry's number.
// Handles 0 to 4 are the devices; the rest each its own entry.
void Machine::writeFileTables() {
    x86::Memory &memory = _cpu->memory();
    const auto put16 = [&](uint32_t at, uint32_t v) {
        memory[at] = uint8_t(v);
        memory[at + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&](uint32_t at, uint32_t v) {
        put16(at, v);
        put16(at + 2, v >> 16);
    };
    std::fill_n(memory.begin() + kListOfLists, kFileTable - kListOfLists, 0);
    put32(kListOfLists + 0x04, (kFileTable >> 4) << 16 | (kFileTable & 0xf));
    put32(kFileTable, 0xffffffffu); // the last table
    put16(kFileTable + 4, kFileTableEntries);
    const uint32_t entries = kFileTable + 6;
    std::fill_n(memory.begin() + entries, kFileTableEntries * kFileEntryBytes, 0);
    uint8_t *jft = memory.data() + _process.psp + 0x18;
    const uint16_t pspSegment = uint16_t(_process.psp >> 4);
    for (int handle = 0; handle < kFileTableEntries; ++handle) {
        const uint32_t at = entries + uint32_t(handle) * kFileEntryBytes;
        jft[handle] = 0xff;
        std::string name(11, ' ');
        uint16_t info = 0;
        if (handle < Files::kFirstHandle) {
            // The console's for 0 to 2, standard input and output; AUX's and PRN's.
            name.replace(0, 3, handle < 3 ? "CON" : handle == 3 ? "AUX" : "PRN");
            info = handle < 3 ? 0x80d3 : 0x80c0;
        } else if (const std::optional<Files::Status> s = _files.status(handle)) {
            const size_t dot = s->name.find('.');
            name.replace(0, std::min<size_t>(8, s->name.substr(0, dot).size()),
                         s->name.substr(0, std::min<size_t>(8, dot)));
            if (dot != std::string::npos)
                name.replace(8, std::min<size_t>(3, s->name.size() - dot - 1), s->name.substr(dot + 1, 3));
            info = uint16_t((s->drive - 'A') & 0x3f);
            put16(at + 0x02, uint32_t(s->access));
            put16(at + 0x0d, s->time);
            put16(at + 0x0f, s->date);
            put32(at + 0x11, s->size);
            put32(at + 0x15, s->position);
        } else {
            continue;
        }
        jft[handle] = uint8_t(handle);
        put16(at, 1);
        put16(at + 0x05, info);
        std::copy(name.begin(), name.end(), memory.begin() + at + 0x20);
        put16(at + 0x31, pspSegment);
    }
    put16(_process.psp + 0x32, kFileTableEntries);
    put32(_process.psp + 0x34, uint32_t(pspSegment) << 16 | 0x18);
}

Error Machine::run(uint64_t cycles) {
    Cpu::RunEnd end = Cpu::RunEnd::kSlice;
    const uint64_t until = _board.now() + cycles;
    while (!ended()) {
        const uint64_t now = _board.now();
        if (now >= until)
            break;
        // The mouse driver calls the program's handler from its interrupt,
        // between two of the program's instructions; IPX an ECB's ESR.
        const std::optional<Mouse::Event> event = _mouse.takeEvent();
        if (event && event->realMode)
            callRealMode(event->selector, uint16_t(event->offset), mouseRegisters(*event),
                         [&] { _mouse.keep(*event); });
        else if (event && !_dpmi->call(*_cpu, event->selector, event->offset))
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
        if (const std::optional<Ipx::Esr> esr = _ipx ? _ipx->takeEsr() : std::nullopt) {
            // AL FFh for IPX, ES:SI the ECB *(published)*.
            Dpmi::RealRegisters r;
            r.reg[Cpu::EAX] = 0xff;
            r.es = uint16_t(esr->ecb >> 4);
            r.reg[Cpu::ESI] = esr->ecb & 0xf;
            callRealMode(esr->segment, esr->offset, r, [&] { _ipx->keepEsr(*esr); });
        }
        if (Error e = _board.run(until - now, end))
            return e;
        if (_starting)
            startChild();
        if (_ending) {
            endChild(*_cpu, *_ending);
            _ending.reset();
        }
        if (end != Cpu::RunEnd::kYield)
            break;
    }
    makeSound();
    return {};
}

Dpmi::RealRegisters Machine::mouseRegisters(const Mouse::Event &event) {
    Dpmi::RealRegisters r;
    r.reg[Cpu::EAX] = event.condition;
    r.reg[Cpu::EBX] = event.buttons;
    r.reg[Cpu::ECX] = event.x;
    r.reg[Cpu::EDX] = event.y;
    r.reg[Cpu::ESI] = event.mickeysX;
    r.reg[Cpu::EDI] = event.mickeysY;
    return r;
}

// A driver's far call to a handler in real mode, through its callback: not
// yet, and `later` keeps it; real-mode code, which doesn't run, is told.
void Machine::callRealMode(uint16_t segment, uint16_t offset, const Dpmi::RealRegisters &registers,
                           const std::function<void()> &later) {
    switch (_dpmi->callReal(*_cpu, segment, offset, registers)) {
    case Dpmi::RealCall::kCalled:
        break;
    case Dpmi::RealCall::kBusy:
        later();
        break;
    case Dpmi::RealCall::kNotCallback:
        if (_dpmi->onRealCode)
            _dpmi->onRealCode(segment, offset);
        break;
    }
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

void Machine::placeUltraSound() {
    if (!_settings.ultrasound)
        return;
    _ultrasound = std::make_unique<pc::UltraSound>(_board.scheduler, _board.dma, *_settings.ultrasound);
    _ultrasound->map(_board.bus);
    _ultrasound->onIrq = [this](int irq, bool high) { _board.pics.setIrq(irq, high); };
}

// IPX and the serial ports, each on the network only when asked for: a
// machine without them is as it was. A port's base address goes in the
// BIOS's data area at 400h, and their count in the equipment word's bits
// 9-11, as the BIOS's start leaves them *(published)*.
void Machine::placeNetwork() {
    net::Sockets *net = _settings.sockets.get();
    if (!net)
        return;
    if (_settings.ipx) {
        _ipx = std::make_unique<Ipx>(_board.scheduler,
                                     Ipx::Settings{_settings.sockets, _settings.netAddress, _settings.broadcastTo});
        _ipx->start(*_cpu);
        _dpmi->realProcedure = [this](Cpu &cpu, uint16_t segment, uint16_t offset) {
            if (segment != Ipx::kEntrySegment || offset != Ipx::kEntryOffset)
                return false;
            _ipx->call(cpu);
            return true;
        };
    }
    static constexpr std::array<pc::Uart::Settings, 2> kPorts = {{{0x3f8, 4}, {0x2f8, 3}}};
    int ports = 0;
    for (size_t i = 0; i < 2; ++i) {
        bool listen = false;
        net::Address at;
        if (_settings.serial[i].empty() || !net::parseLink(*net, _settings.serial[i], _settings.netAddress, listen, at))
            continue;
        _links[i] = std::make_unique<net::StreamLink>(*net, _settings.netAddress);
        if (!_links[i]->start(listen, at)) {
            _links[i].reset();
            continue;
        }
        _uarts[i] = std::make_unique<pc::Uart>(_board.scheduler, kPorts[i]);
        pc::Uart &uart = *_uarts[i];
        net::StreamLink &link = *_links[i];
        uart.map(_board.bus);
        uart.carrier = [&link] { return link.connected(); };
        uart.receive = [&link](uint8_t *data, size_t size) {
            size_t done = 0;
            link.receive(data, size, done);
            return done;
        };
        uart.send = [&link](uint8_t byte) {
            size_t done = 0;
            link.send(&byte, 1, done); // a full buffer loses it, as a line would
        };
        uart.onIrq = [this](int irq, bool high) { _board.pics.setIrq(irq, high); };
        _cpu->write16(0x400 + uint32_t(i) * 2, kPorts[i].base);
        ++ports;
    }
    if (ports)
        _cpu->write16(0x410, uint16_t((_cpu->read16(0x410) & ~0x0e00) | ports << 9));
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
    if (!_soundBlaster && !_ultrasound && !_mpu401 && _settings.discs.empty())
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
    if (_ultrasound) {
        // Its frames count from its own start, as the DSP's do: what it
        // made past them waits for the next time.
        _ultrasound->produce(_ultrasoundMade);
        const size_t made = std::min(frames * 2, _ultrasoundMade.size());
        for (size_t i = 0; i < made; ++i)
            mix[i] += _ultrasoundMade[i];
        _ultrasoundMade.erase(_ultrasoundMade.begin(), _ultrasoundMade.begin() + std::ptrdiff_t(made));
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
        if (e.exclusive.empty()) {
            _midiSetup.note(e.message);
            _midi->send(e.message);
        } else {
            _midiSetup.noteExclusive(e.exclusive);
            _midi->sendExclusive(std::move(e.exclusive));
        }
    }
    _midiEvents.erase(_midiEvents.begin(), _midiEvents.begin() + std::ptrdiff_t(sent));
    renderTo(frames);
}

void Machine::takeSound(std::vector<int16_t> &out) {
    out.insert(out.end(), _sound.begin(), _sound.end());
    _sound.clear();
}

namespace {

// What restore() takes: a 32-bit machine's, of this layout.
constexpr std::string_view kStateKind = "dos machine";
constexpr uint32_t kStateVersion = 1;

void syncProcess(SavedState &s, std::string &program, std::string &tail, std::vector<std::string> &environment,
                 std::vector<uint32_t> &objects, std::vector<uint32_t> &sizes, uint32_t &psp) {
    s.io(program);
    s.io(tail);
    s.io(environment);
    s.io(objects);
    s.io(sizes);
    s.io(psp);
}

} // namespace

std::string Machine::whyNotSaved() const {
    if (!_dpmi)
        return "the program isn't loaded";
    if (ended())
        return "the program has ended";
    if (_ipx || _links[0] || _links[1])
        return "it's on the network";
    if (!_dpmi->canSave())
        return "a callback's procedure is running";
    // The pipeline's buffers and textures aren't saved.
    if (_glide && !_glide->calls().empty())
        return "it has used Glide";
    // Its segments and buffer aren't saved.
    if (_pharLap)
        return "it's a Phar Lap program";
    return {};
}

// The settings the machine's layout and devices come from; the drives'
// folders, the pace and the instruments may change between a save and
// its restore.
std::string Machine::shape() const {
    std::string s = _settings.program + " " + _settings.arguments + "; memory " + std::to_string(_settings.memoryBytes);
    for (const auto &[letter, folder] : _settings.drives)
        s += std::string(" ") + letter + ":";
    s += "; cd " + _settings.cdDrives;
    if (const auto &sb = _settings.soundBlaster)
        s += "; sound blaster " + std::to_string(int(sb->model)) + " " + std::to_string(sb->base) + " " +
             std::to_string(sb->irq) + " " + std::to_string(sb->dma) + " " + std::to_string(sb->highDma);
    if (const auto &gus = _settings.ultrasound)
        s += "; ultrasound " + std::to_string(gus->base) + " " + std::to_string(gus->irq) + " " +
             std::to_string(gus->dma) + " " + std::to_string(gus->memoryKiB);
    if (_settings.mpu401)
        s += "; mpu-401 " + std::to_string(_settings.mpu401->base);
    s += "; joysticks " + std::to_string(_settings.joysticks);
    if (_settings.glide)
        s += "; glide";
    return s;
}

Error Machine::save(std::vector<uint8_t> &out) {
    if (const std::string why = whyNotSaved(); !why.empty())
        return Error::fail("The machine can't be saved now: " + why + ".");
    SavedState s = SavedState::saving();
    sync(s);
    if (Error e = s.error())
        return Error::fail("The machine couldn't be saved: " + e.message + ".");
    out = SavedState::seal(kStateKind, kStateVersion, s.take());
    return Error::success();
}

Error Machine::checkSaved(std::span<const uint8_t> file) {
    std::span<const uint8_t> contents;
    return SavedState::unseal(file, kStateKind, kStateVersion, contents);
}

Error Machine::restore(std::span<const uint8_t> file) {
    if (!_dpmi)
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
    // The synthesizer is new: told again what lasts, before what waits.
    if (_midi) {
        const uint64_t at = _midiEvents.empty() ? _board.scheduler.now() : _midiEvents.front().cycle;
        std::vector<MidiEvent> setup;
        for (const std::vector<uint8_t> &x : _midiSetup.exclusives())
            setup.push_back({at, 0, x});
        for (const uint32_t m : _midiSetup.channelMessages())
            setup.push_back({at, m, {}});
        _midiEvents.insert(_midiEvents.begin(), setup.begin(), setup.end());
    }
    return Error::success();
}

void Machine::sync(SavedState &s) {
    s.part("dos machine");
    std::string made = shape();
    s.io(made);
    if (s.isLoading() && made != shape()) {
        s.fail("it was made with other settings");
        return;
    }
    _board.sync(s);
    _cpu->sync(s);
    _files.sync(s);
    _dos.sync(s);
    _bios.sync(s);
    _dpmi->sync(s);
    _vga.sync(s);
    _mscdex.sync(s);
    _mouse.sync(s);
    if (_opl)
        _opl->sync(s);
    if (_soundBlaster)
        _soundBlaster->sync(s);
    if (_ultrasound) {
        _ultrasound->sync(s);
        s.io(_ultrasoundMade);
    }
    if (_mpu401)
        _mpu401->sync(s);
    if (_gamePort)
        _gamePort->sync(s);
    s.part("dos machine's own");
    _midiSetup.sync(s);
    uint64_t events = _midiEvents.size();
    s.io(events);
    if (s.isLoading()) {
        if (events > s.remaining()) {
            s.fail("more MIDI than the state holds");
            return;
        }
        _midiEvents.assign(size_t(events), MidiEvent{});
    }
    for (MidiEvent &e : _midiEvents) {
        s.io(e.cycle);
        s.io(e.message);
        s.io(e.exclusive);
    }
    s.io(_soundFrames);
    s.io(_sound);
    syncProcess(s, _process.program, _process.tail, _process.environment, _process.objects, _process.sizes,
                _process.psp);
    uint64_t parents = _parents.size();
    s.io(parents);
    if (s.isLoading()) {
        if (parents > 64) {
            s.fail("more programs waiting than DOS can have");
            return;
        }
        _parents.assign(size_t(parents), Parent{});
    }
    for (Parent &p : _parents) {
        syncProcess(s, p.process.program, p.process.tail, p.process.environment, p.process.objects, p.process.sizes,
                    p.process.psp);
        s.io(p.reg);
        s.io(p.sreg);
        s.io(p.bases);
        s.io(p.eip);
        s.io(p.eflags);
        Dpmi::sync(s, p.client);
        s.io(p.dta.selector);
        s.io(p.dta.base);
        s.io(p.dta.offset);
        s.io(p.handles);
        s.io(p.folder);
    }
    bool starting = _starting.has_value();
    s.io(starting);
    if (s.isLoading())
        _starting = starting ? std::optional<Start>(Start{}) : std::nullopt;
    if (_starting) {
        s.io(_starting->eip);
        s.io(_starting->esp);
        s.io(_starting->dos);
    }
    s.io(_ending);
    s.io(_crashReport);
}

} // namespace reluva::dos
