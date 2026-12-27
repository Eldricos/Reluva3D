// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/kernel.h"

#include "common/text.h"
#include "emulation/x86/cpu16.h"

#include <algorithm>
#include <fstream>
#include <iterator>

namespace reluva::dos {

namespace {

using x86::Cpu16;
using x86::farPointer;
using x86::FarPointer;

// DOS's errors that are the kernel's alone.
constexpr int kArenaTrashed = 7;
constexpr int kNotEnoughMemory = 8;
constexpr int kInvalidBlock = 9;
constexpr int kBadFormat = 11;

constexpr uint16_t kDosOwner = 8;      // a block's owner while DOS makes a process
constexpr uint16_t kLeastResident = 6; // 31h keeps at least the PSP's paragraphs *(published)*

uint16_t read16(const Cpu16 &cpu, uint32_t at) {
    const std::vector<uint8_t> &m = cpu.memory();
    return at + 1 < m.size() ? uint16_t(m[at] | m[at + 1] << 8) : 0;
}

void write16(Cpu16 &cpu, uint32_t at, uint16_t v) {
    std::vector<uint8_t> &m = cpu.memory();
    if (at + 1 < m.size()) {
        m[at] = uint8_t(v);
        m[at + 1] = uint8_t(v >> 8);
    }
}

uint32_t linear(uint16_t segment, uint16_t offset = 0) {
    return (uint32_t(segment) << 4) + offset;
}

// A memory control block, as DOS keeps one a paragraph before its block
// *(published)*: 'M', or 'Z' for the last; its owner's PSP, 0 if free;
// its size in paragraphs; from DOS 4, its owner's name.
struct Block {
    uint16_t at = 0; // the control block's segment
    uint8_t mark = 0;
    uint16_t owner = 0;
    uint16_t size = 0;
};

Block readBlock(const Cpu16 &cpu, uint16_t at) {
    const uint32_t l = linear(at);
    return {at, l < cpu.memory().size() ? cpu.memory()[l] : uint8_t(0), read16(cpu, l + 1), read16(cpu, l + 3)};
}

void writeBlock(Cpu16 &cpu, const Block &b) {
    cpu.memory()[linear(b.at)] = b.mark;
    write16(cpu, linear(b.at) + 1, b.owner);
    write16(cpu, linear(b.at) + 3, b.size);
}

bool valid(const Block &b) {
    return b.mark == 'M' || b.mark == 'Z';
}

// Takes the free blocks after `b` into it.
void absorbFree(Cpu16 &cpu, Block &b) {
    while (b.mark == 'M') {
        const Block next = readBlock(cpu, uint16_t(b.at + b.size + 1));
        if (!valid(next) || next.owner)
            break;
        b.size = uint16_t(b.size + next.size + 1);
        b.mark = next.mark;
    }
    writeBlock(cpu, b);
}

// Cuts `b` to `paragraphs`, the rest a free block after it.
void cut(Cpu16 &cpu, Block &b, uint16_t paragraphs) {
    if (b.size <= paragraphs)
        return;
    writeBlock(cpu, {uint16_t(b.at + paragraphs + 1), b.mark, 0, uint16_t(b.size - paragraphs - 1)});
    b.mark = 'M';
    b.size = paragraphs;
    writeBlock(cpu, b);
}

// The program's name for its blocks, as DOS 4 on keeps it: its file's, to the dot.
void nameBlock(Cpu16 &cpu, uint16_t block, const std::string &path) {
    std::string name = path.substr(path.find_last_of("\\:") + 1);
    name = text::toUpper(name.substr(0, std::min<size_t>(name.find('.'), 8)));
    uint8_t *at = cpu.memory().data() + linear(uint16_t(block - 1)) + 8;
    std::fill_n(at, 8, 0);
    std::copy(name.begin(), name.end(), at);
}

// An FCB's drive, name and extension from a word of the command tail, as
// DOS fills the PSP's two *(published)*: AL's answer is FFh for a drive
// that isn't there.
void parseFcb(uint8_t *fcb, const std::string &word) {
    std::fill_n(fcb, 12, ' ');
    fcb[0] = 0;
    std::string w = text::toUpper(word);
    if (w.size() >= 2 && w[1] == ':') {
        fcb[0] = uint8_t(w[0] - 'A' + 1);
        w = w.substr(2);
    }
    const size_t dot = w.find('.');
    const auto fill = [&](std::string_view part, uint8_t *to, size_t room) {
        for (size_t i = 0; i < room && i < part.size(); ++i) {
            if (part[i] == '*') {
                std::fill(to + i, to + room, '?');
                return;
            }
            to[i] = uint8_t(part[i]);
        }
    };
    fill(std::string_view(w).substr(0, dot), fcb + 1, 8);
    if (dot != std::string::npos)
        fill(std::string_view(w).substr(dot + 1), fcb + 9, 3);
}

// The 16-bit processor as interrupt 21h's caller, in real mode.
class RealCaller : public Caller {
public:
    explicit RealCaller(Cpu16 &cpu) : _cpu(cpu) {}
    uint32_t &reg(int r) override { return _cpu.reg[size_t(r)]; }
    uint32_t &flags() override { return _cpu.flags; }
    std::span<uint8_t> memory() override { return _cpu.memory(); }
    uint16_t segment(int s) const override { return _cpu.segment(s); }
    uint32_t base(int s) const override { return linear(_cpu.segment(s)); }
    void setSegment(int s, uint16_t value, uint32_t) override { _cpu.setSegment(s, value); }

private:
    Cpu16 &_cpu;
};

void setVector(Cpu16 &cpu, uint8_t vector, FarPointer to) {
    write16(cpu, vector * 4u, uint16_t(to));
    write16(cpu, vector * 4u + 2, uint16_t(to >> 16));
}

FarPointer vectorOf(const Cpu16 &cpu, uint8_t vector) {
    return uint32_t(read16(cpu, vector * 4u + 2)) << 16 | read16(cpu, vector * 4u);
}

std::string stringAt(const Cpu16 &cpu, uint32_t at) {
    std::string s;
    const std::vector<uint8_t> &m = cpu.memory();
    for (; at < m.size() && m[at] && s.size() < 128; ++at)
        s += char(m[at]);
    return s;
}

} // namespace

Kernel::Kernel(Interrupt21 &dos, Files &files, const Settings &settings)
    : _dos(dos), _files(files), _settings(settings) {
}

void Kernel::start(Cpu16 &cpu) {
    // A run's end: CLI; HLT; JMP back to the HLT.
    static constexpr uint8_t kEnd[] = {0xfa, 0xf4, 0xeb, 0xfd};
    std::copy(std::begin(kEnd), std::end(kEnd), cpu.memory().begin() + linear(_settings.dataSegment));
    const auto handler = [&](uint8_t vector, const char *name, Cpu16::Native function) {
        setVector(cpu, vector, cpu.addInterruptNative(name, std::move(function)));
    };
    const auto nothing = [](Cpu16 &) { return uint16_t(0); };
    handler(0x20, "DOS: end", [this](Cpu16 &c) {
        terminate(c, 0, false, 0);
        return uint16_t(0);
    });
    handler(0x21, "DOS", [this](Cpu16 &c) {
        function(c);
        return uint16_t(0);
    });
    handler(0x22, "DOS: end's address", nothing);
    handler(0x23, "DOS: Ctrl+Break", nothing); // ignored: the program goes on
    handler(0x24, "DOS: critical error", [](Cpu16 &c) {
        c.set16(Cpu16::AX, uint16_t((c.get16(Cpu16::AX) & 0xff00) | 3)); // fail the call *(published)*
        return uint16_t(0);
    });
    handler(0x27, "DOS: stay resident", [this](Cpu16 &c) {
        terminate(c, 0, true, uint16_t((uint32_t(c.get16(Cpu16::DX)) + 15) / 16));
        return uint16_t(0);
    });
    handler(0x28, "DOS: idle", nothing);
    handler(0x2f, "DOS: multiplex", nothing); // nothing resident answers: AX as it was
    writeBlock(cpu, {_settings.firstBlock, 'Z', 0, uint16_t(_settings.memoryTop - _settings.firstBlock - 1)});
}

// Memory.

uint16_t Kernel::allocate(Cpu16 &cpu, uint16_t paragraphs, uint16_t owner, uint16_t &largest) const {
    largest = 0;
    for (uint16_t at = _settings.firstBlock;;) {
        Block b = readBlock(cpu, at);
        if (!valid(b))
            return 0;
        if (!b.owner) {
            absorbFree(cpu, b);
            if (b.size >= paragraphs) { // the first that fits, DOS's own strategy
                cut(cpu, b, paragraphs);
                b.owner = owner;
                writeBlock(cpu, b);
                return uint16_t(b.at + 1);
            }
            largest = std::max(largest, b.size);
        }
        if (b.mark == 'Z')
            return 0;
        at = uint16_t(at + b.size + 1);
    }
}

int Kernel::release(Cpu16 &cpu, uint16_t segment) {
    Block b = readBlock(cpu, uint16_t(segment - 1));
    if (!valid(b))
        return kInvalidBlock;
    b.owner = 0;
    writeBlock(cpu, b);
    return 0;
}

int Kernel::resize(Cpu16 &cpu, uint16_t segment, uint16_t paragraphs, uint16_t &most) {
    Block b = readBlock(cpu, uint16_t(segment - 1));
    if (!valid(b))
        return kInvalidBlock;
    uint32_t room = b.size;
    for (Block next = b; next.mark == 'M';) {
        next = readBlock(cpu, uint16_t(next.at + next.size + 1));
        if (!valid(next))
            return kArenaTrashed;
        if (next.owner)
            break;
        room += next.size + 1u;
    }
    if (paragraphs > room) {
        most = uint16_t(std::min<uint32_t>(room, 0xffff));
        return kNotEnoughMemory;
    }
    if (paragraphs > b.size)
        absorbFree(cpu, b);
    cut(cpu, b, paragraphs);
    return 0;
}

// Programs.

int Kernel::readProgram(const std::string &path, RealProgram &program) const {
    const auto host = _files.hostPath(path, false);
    std::error_code ec;
    if (!host || !std::filesystem::is_regular_file(*host, ec))
        return kFileNotFound;
    std::ifstream in(*host, std::ios::binary);
    const std::vector<uint8_t> file{std::istreambuf_iterator<char>(in), {}};
    return readRealProgram(file, program) ? kBadFormat : 0;
}

std::vector<std::string> Kernel::environmentAt(const Cpu16 &cpu, uint16_t segment) const {
    std::vector<std::string> strings;
    const std::vector<uint8_t> &m = cpu.memory();
    for (uint32_t at = linear(segment); at < m.size() && m[at] && at < linear(segment) + 0x8000;) {
        strings.push_back(stringAt(cpu, at));
        at += uint32_t(strings.back().size() + 1);
    }
    return strings;
}

// As DOS 5 makes a process *(published)*: the environment's block, then
// the program's, the largest there is cut to what its header asks; the
// PSP at its start and the image a paragraph after.
int Kernel::makeProcess(Cpu16 &cpu, const std::string &path, const RealProgram &program,
                        const std::vector<std::string> &environment, const std::string &tail, uint16_t parent,
                        uint32_t endsAt, Loaded &loaded) {
    std::string strings;
    for (const std::string &s : environment)
        strings += s + '\0';
    strings += '\0';
    strings += std::string("\x01\x00", 2) + path + '\0';
    uint16_t largest = 0;
    const uint16_t environmentSegment = allocate(cpu, uint16_t((strings.size() + 15) / 16), kDosOwner, largest);
    if (!environmentSegment)
        return kNotEnoughMemory;
    std::copy(strings.begin(), strings.end(), cpu.memory().begin() + linear(environmentSegment));

    allocate(cpu, 0xffff, 0, largest);
    const uint32_t image = program.paragraphs();
    const uint32_t least = 0x10 + image + (program.com ? 1 : program.minimum);
    if (largest < least) {
        release(cpu, environmentSegment);
        return kNotEnoughMemory;
    }
    const uint16_t psp = allocate(cpu, largest, kDosOwner, largest);
    if (!program.com) {
        uint16_t most = 0;
        resize(cpu, psp, uint16_t(std::min<uint32_t>(0x10 + image + program.maximum, 0xffff)), most);
    }
    for (const uint16_t block : {environmentSegment, psp}) {
        Block b = readBlock(cpu, uint16_t(block - 1));
        b.owner = psp;
        writeBlock(cpu, b);
        nameBlock(cpu, block, path);
    }
    const uint16_t size = readBlock(cpu, uint16_t(psp - 1)).size;

    // The PSP's fields *(published)*.
    uint8_t *p = cpu.memory().data() + linear(psp);
    std::fill_n(p, 0x100, 0);
    p[0] = 0xcd; // INT 20h
    p[1] = 0x20;
    write16(cpu, linear(psp, 0x02), uint16_t(psp + size)); // the segment after its memory
    write16(cpu, linear(psp, 0x0a), uint16_t(endsAt));
    write16(cpu, linear(psp, 0x0c), uint16_t(endsAt >> 16));
    for (const auto [vector, at] : {std::pair<uint8_t, uint16_t>{0x23, 0x0e}, {0x24, 0x12}}) {
        const FarPointer v = vectorOf(cpu, vector);
        write16(cpu, linear(psp, at), uint16_t(v));
        write16(cpu, linear(psp, uint16_t(at + 2)), uint16_t(v >> 16));
    }
    write16(cpu, linear(psp, 0x16), parent ? parent : psp); // the first's parent is its own, as COMMAND.COM's
    static constexpr uint8_t kHandles[] = {1, 1, 1, 0, 2};  // CON thrice, AUX, PRN
    std::fill_n(p + 0x18, 20, 0xff);
    std::copy(std::begin(kHandles), std::end(kHandles), p + 0x18);
    write16(cpu, linear(psp, 0x2c), environmentSegment);
    write16(cpu, linear(psp, 0x32), 20);
    write16(cpu, linear(psp, 0x34), 0x18);
    write16(cpu, linear(psp, 0x36), psp);
    std::fill_n(p + 0x38, 4, 0xff);
    p[0x40] = _dos.versionMajor;
    p[0x41] = _dos.versionMinor;
    p[0x50] = 0xcd; // INT 21h; RETF
    p[0x51] = 0x21;
    p[0x52] = 0xcb;
    std::vector<std::string> words;
    for (size_t at = 0; at < tail.size() && words.size() < 2;) {
        const size_t start = tail.find_first_not_of(" \t", at);
        if (start == std::string::npos)
            break;
        const size_t end = std::min(tail.find_first_of(" \t", start), tail.size());
        if (tail[start] != '/')
            words.push_back(tail.substr(start, end - start));
        at = end;
    }
    parseFcb(p + 0x5c, words.size() > 0 ? words[0] : "");
    parseFcb(p + 0x6c, words.size() > 1 ? words[1] : "");
    const size_t length = std::min<size_t>(tail.size(), 126);
    p[0x80] = uint8_t(length);
    std::copy_n(tail.begin(), length, p + 0x81);
    p[0x81 + length] = 0x0d;

    loaded.psp = psp;
    const auto load = uint16_t(psp + 0x10);
    program.place(cpu.memory(), load, program.com ? 0 : load);
    if (program.com) {
        loaded.cs = loaded.ss = psp;
        loaded.ip = 0x100;
        loaded.sp = size >= 0x1000 ? 0xfffe : uint16_t(size * 16 - 2);
        write16(cpu, linear(psp, loaded.sp), 0); // RET goes to the PSP's INT 20h
    } else {
        loaded.cs = uint16_t(load + program.cs);
        loaded.ip = program.ip;
        loaded.ss = uint16_t(load + program.ss);
        loaded.sp = program.sp;
    }
    return 0;
}

Error Kernel::load(Cpu16 &cpu, const std::string &program, const std::string &tail,
                   const std::vector<std::string> &environment) {
    const std::string path = _files.fullPath(program);
    RealProgram image;
    if (const int e = readProgram(path, image))
        return Error::fail("DOS's error " + std::to_string(e) + " loading " + path);
    Loaded l;
    if (const int e = makeProcess(cpu, path, image, environment, tail, 0, vectorOf(cpu, 0x22), l))
        return Error::fail("DOS's error " + std::to_string(e) + " loading " + path);
    _psp = l.psp;
    _dos.setDta(l.psp, linear(l.psp), 0x80);
    cpu.setSegment(Cpu16::CS, l.cs);
    cpu.ip = l.ip;
    cpu.setSegment(Cpu16::SS, l.ss);
    cpu.set16(Cpu16::SP, l.sp);
    cpu.setSegment(Cpu16::DS, l.psp);
    cpu.setSegment(Cpu16::ES, l.psp);
    cpu.set16(Cpu16::AX, 0); // both FCBs' drives there
    cpu.flags = 0x202;
    return Error::success();
}

// Interrupt 21h.

void Kernel::fail(Cpu16 &cpu, int error) {
    cpu.set16(Cpu16::AX, uint16_t(error));
    cpu.flags |= Cpu16::CF;
}

void Kernel::function(Cpu16 &cpu) {
    const auto ah = uint8_t(cpu.get16(Cpu16::AX) >> 8);
    const auto al = uint8_t(cpu.get16(Cpu16::AX));
    const auto succeed = [&] { cpu.flags &= ~Cpu16::CF; };
    switch (ah) {
    case 0x00:
        terminate(cpu, 0, false, 0);
        return;
    case 0x4c:
        terminate(cpu, al, false, 0);
        return;
    case 0x31:
        terminate(cpu, al, true, cpu.get16(Cpu16::DX));
        return;
    case 0x25:
        setVector(cpu, al, farPointer(cpu.segment(Cpu16::DS), cpu.get16(Cpu16::DX)));
        return;
    case 0x35: {
        const FarPointer v = vectorOf(cpu, al);
        cpu.setSegment(Cpu16::ES, uint16_t(v >> 16));
        cpu.set16(Cpu16::BX, uint16_t(v));
        return;
    }
    case 0x48: {
        uint16_t largest = 0;
        const uint16_t segment = allocate(cpu, cpu.get16(Cpu16::BX), _psp, largest);
        if (!segment) {
            fail(cpu, kNotEnoughMemory);
            cpu.set16(Cpu16::BX, largest);
            return;
        }
        cpu.set16(Cpu16::AX, segment);
        succeed();
        return;
    }
    case 0x49:
        if (const int e = release(cpu, cpu.segment(Cpu16::ES)))
            fail(cpu, e);
        else
            succeed();
        return;
    case 0x4a: {
        uint16_t most = 0;
        if (const int e = resize(cpu, cpu.segment(Cpu16::ES), cpu.get16(Cpu16::BX), most)) {
            fail(cpu, e);
            cpu.set16(Cpu16::BX, most);
        } else {
            succeed();
        }
        return;
    }
    case 0x4b:
        if (al == 0x00) {
            exec(cpu);
        } else if (al == 0x03) {
            overlay(cpu);
        } else { // loading without running, for debuggers
            if (_dos.onUnsupported)
                _dos.onUnsupported(ah, al);
            fail(cpu, kInvalidFunction);
        }
        return;
    case 0x50:
        _psp = cpu.get16(Cpu16::BX);
        return;
    case 0x51:
    case 0x62:
        cpu.set16(Cpu16::BX, _psp);
        return;
    case 0x58: // the allocation strategy, and upper memory, of which there's none
        if (al == 0x00) {
            cpu.set16(Cpu16::AX, _strategy);
        } else if (al == 0x01) {
            _strategy = cpu.get16(Cpu16::BX);
        } else if (al == 0x02) {
            cpu.set16(Cpu16::AX, uint16_t(cpu.get16(Cpu16::AX) & 0xff00));
        } else if (al != 0x03 || cpu.get16(Cpu16::BX)) {
            fail(cpu, kInvalidFunction);
            return;
        }
        succeed();
        return;
    default: {
        RealCaller caller(cpu);
        _dos.serve(caller, 0x21, true);
        return;
    }
    }
}

void Kernel::exec(Cpu16 &cpu) {
    const std::string path = _files.fullPath(stringAt(cpu, linear(cpu.segment(Cpu16::DS), cpu.get16(Cpu16::DX))));
    const uint32_t block = linear(cpu.segment(Cpu16::ES), cpu.get16(Cpu16::BX));
    RealProgram program;
    if (const int e = readProgram(path, program)) {
        fail(cpu, e);
        return;
    }
    const uint16_t environment = read16(cpu, block);
    const uint32_t tailAt = linear(read16(cpu, block + 4), read16(cpu, block + 2));
    std::string tail;
    for (uint32_t i = 0; i < std::min<uint32_t>(cpu.memory()[tailAt], 126); ++i)
        tail += char(cpu.memory()[tailAt + 1 + i]);
    // Where the parent goes on: past its INT 21h, from the frame the call left.
    const uint32_t frame = linear(cpu.segment(Cpu16::SS), cpu.get16(Cpu16::SP));
    const uint32_t endsAt = uint32_t(read16(cpu, frame + 2)) << 16 | read16(cpu, frame);
    Loaded l;
    const std::vector<std::string> strings =
        environmentAt(cpu, environment ? environment : read16(cpu, linear(_psp, 0x2c)));
    if (const int e = makeProcess(cpu, path, program, strings, tail, _psp, endsAt, l)) {
        fail(cpu, e);
        return;
    }
    // The parent's stack, for its child's end, as DOS keeps it *(published)*.
    write16(cpu, linear(_psp, 0x2e), cpu.get16(Cpu16::SP));
    write16(cpu, linear(_psp, 0x30), cpu.segment(Cpu16::SS));
    _children.push_back({l.psp, _files.handles(), _dos.dta()});
    _psp = l.psp;
    _dos.setDta(l.psp, linear(l.psp), 0x80);
    // The child's start, as the frame its handler returns through.
    cpu.setSegment(Cpu16::SS, l.ss);
    const auto sp = uint16_t(l.sp - 6);
    cpu.set16(Cpu16::SP, sp);
    write16(cpu, linear(l.ss, sp), l.ip);
    write16(cpu, linear(l.ss, uint16_t(sp + 2)), l.cs);
    write16(cpu, linear(l.ss, uint16_t(sp + 4)), 0x202);
    cpu.setSegment(Cpu16::DS, l.psp);
    cpu.setSegment(Cpu16::ES, l.psp);
    cpu.set16(Cpu16::AX, 0);
    cpu.flags = 0x202;
}

void Kernel::overlay(Cpu16 &cpu) {
    const std::string path = _files.fullPath(stringAt(cpu, linear(cpu.segment(Cpu16::DS), cpu.get16(Cpu16::DX))));
    const uint32_t block = linear(cpu.segment(Cpu16::ES), cpu.get16(Cpu16::BX));
    RealProgram program;
    if (const int e = readProgram(path, program)) {
        fail(cpu, e);
        return;
    }
    // A COM file's bytes whole, an MZ's image relocated by the block's factor.
    if (!program.place(cpu.memory(), read16(cpu, block), program.com ? 0 : read16(cpu, block + 2))) {
        fail(cpu, kNotEnoughMemory);
        return;
    }
    cpu.flags &= ~Cpu16::CF;
}

void Kernel::terminate(Cpu16 &cpu, uint8_t code, bool keep, uint16_t keepParagraphs) {
    uint16_t most = 0;
    if (keep)
        resize(cpu, _psp, std::max(keepParagraphs, kLeastResident), most);
    const uint32_t frame = linear(cpu.segment(Cpu16::SS), cpu.get16(Cpu16::SP));
    if (_children.empty()) {
        _exitCode = code;
        _resident = keep;
        _files.closeAll();
        // The handler returns to DOS's end of a run, which halts.
        write16(cpu, frame, 0);
        write16(cpu, frame + 2, _settings.dataSegment);
        cpu.yield();
        return;
    }
    const Child child = _children.back();
    _children.pop_back();
    const uint32_t p = linear(child.psp);
    const uint16_t parent = read16(cpu, p + 0x16);
    // Its handlers for 22h to 24h back as they were when it started *(published)*.
    for (const auto [vector, at] : {std::pair<uint8_t, uint16_t>{0x22, 0x0a}, {0x23, 0x0e}, {0x24, 0x12}})
        setVector(cpu, vector, uint32_t(read16(cpu, p + at + 2u)) << 16 | read16(cpu, p + at));
    if (!keep) {
        for (uint16_t at = _settings.firstBlock;;) {
            Block b = readBlock(cpu, at);
            if (!valid(b))
                break;
            if (b.owner == child.psp) {
                b.owner = 0;
                writeBlock(cpu, b);
            }
            if (b.mark == 'Z')
                break;
            at = uint16_t(at + b.size + 1);
        }
        for (const int handle : _files.handles())
            if (std::ranges::find(child.handles, handle) == child.handles.end())
                _files.close(handle);
    }
    _dos.setChildReturn(uint16_t((keep ? 0x300 : 0) | code));
    _psp = parent;
    _dos.setDta(child.dta.selector, child.dta.base, child.dta.offset);
    // Back on the parent's stack at its EXEC, to its child's end address.
    cpu.setSegment(Cpu16::SS, read16(cpu, linear(parent, 0x30)));
    cpu.set16(Cpu16::SP, read16(cpu, linear(parent, 0x2e)));
    const uint32_t parentFrame = linear(cpu.segment(Cpu16::SS), cpu.get16(Cpu16::SP));
    write16(cpu, parentFrame, read16(cpu, p + 0x0a));
    write16(cpu, parentFrame + 2, read16(cpu, p + 0x0c));
    cpu.setSegment(Cpu16::DS, parent);
    cpu.setSegment(Cpu16::ES, parent);
    cpu.flags &= ~Cpu16::CF;
}

} // namespace reluva::dos
