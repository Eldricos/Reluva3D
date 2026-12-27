// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/machine.h"

#include "audio/general_midi.h"
#include "audio/midi.h"
#include "audio/opl_chip.h"
#include "common/le.h"
#include "emulation/x86/cdaudio.h"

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
    if (imageBytes(image) >= vgaAddress() - kImage)
        return Error::fail("the program doesn't fit in the machine's memory");
    _process = Process{};
    _process.program = upper(_settings.program);
    _process.tail = _settings.arguments.empty() ? std::string() : " " + _settings.arguments;
    if (Error e = place(bytes, image, kImage))
        return e;
    const uint32_t at = kImage + imageBytes(image);
    x86::Memory &memory = _cpu->memory();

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
    const std::string &program = _process.program;
    _files.setCurrent(program.substr(0, program.rfind('\\') + 1));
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

// Each object on a page of its own, one after another from `at`: a flat
// program takes them wherever they're put, by its fixups.
Error Machine::place(const std::vector<uint8_t> &bytes, const LeImage &image, uint32_t at) {
    LeLoadOptions options;
    for (const LeImage::Object &o : image.objects) {
        options.addresses.push_back(at);
        _process.sizes.push_back(o.size);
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
void Machine::startProcess(uint32_t eip, uint32_t esp, uint32_t environmentAt, uint32_t pspAt) {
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
}

// EXEC as DOS/4GW has it: a bound or stubbed 32-bit program, or the
// extender itself with the program first in its tail, run as a child
// that its parent waits for *(published)*.
int Machine::exec(Cpu &cpu, const Interrupt21::Exec &e) {
    std::vector<uint8_t> bytes;
    LeImage image;
    const auto read = [&](const std::string &path) {
        const std::optional<stdfs::path> file = mapPath(path, false);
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
