// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/dpmi16.h"

#include "emulation/dos/kernel.h"
#include "emulation/dos/xms.h"

#include <algorithm>
#include <cstring>
#include <tuple>
#include <string>

namespace reluva::dos {

namespace {

using x86::Cpu16;
using x86::farPointer;

constexpr uint16_t kVersion = 0x005a; // 0.90
constexpr uint8_t kProcessor = 3;     // a 386
// The 8259As' bases, as 0400h gives them, and their vectors.
constexpr uint8_t kMasterBase = 0x08;
constexpr uint8_t kSlaveBase = 0x70;
// The host's half of the paragraphs 1687h asks for: real mode's stack in
// the first 4K, protected mode's in the second *(guessed)*.
constexpr uint16_t kRealStackTop = 0x1000;
constexpr uint16_t kPmStackBytes = 0x1000;
constexpr uint16_t kStackRoom = 0x100; // below a stack in use, for what its code pushed
constexpr size_t kDepth = 32;          // switches under way, past which the program has gone wrong
constexpr uint32_t kResultFlags =
    Cpu16::CF | Cpu16::PF | Cpu16::AF | Cpu16::ZF | Cpu16::SF | Cpu16::OF; // what a service gives back

// DPMI's error codes *(published)*.
constexpr uint16_t kUnsupported = 0x8001;
constexpr uint16_t kNoDescriptor = 0x8011;
constexpr uint16_t kNoLinearMemory = 0x8013;
constexpr uint16_t kNoCallback = 0x8015;
constexpr uint16_t kBadValue = 0x8021;
constexpr uint16_t kBadSelector = 0x8022;
constexpr uint16_t kDpmiBadHandle = 0x8023;
constexpr uint16_t kBadCallback = 0x8024;
constexpr uint16_t kDosNoMemory = 0x0008;
constexpr uint16_t kDosBadBlock = 0x0009;

// The 0300h structure: EDI, ESI, EBP, a reserved doubleword, EBX, EDX,
// ECX, EAX, the flags, ES, DS, FS, GS, IP, CS, SP, SS *(published)*.
constexpr int kOrder[] = {Cpu16::DI, Cpu16::SI, Cpu16::BP, -1, Cpu16::BX, Cpu16::DX, Cpu16::CX, Cpu16::AX};
constexpr int kStructureSegments[] = {Cpu16::ES, Cpu16::DS, Cpu16::FS, Cpu16::GS};
constexpr uint32_t kFlagsAt = 0x20;
constexpr uint32_t kSegmentsAt = 0x22;
constexpr uint32_t kIpAt = 0x2a;
constexpr uint32_t kCsAt = 0x2c;
constexpr uint32_t kSpAt = 0x2e;
constexpr uint32_t kSsAt = 0x30;

bool isIrq(uint8_t vector) {
    return (vector >= kMasterBase && vector < kMasterBase + 8) || (vector >= kSlaveBase && vector < kSlaveBase + 8);
}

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
uint32_t read32(const Cpu16 &cpu, uint32_t at) {
    return read16(cpu, at) | uint32_t(read16(cpu, at + 2)) << 16;
}
void write32(Cpu16 &cpu, uint32_t at, uint32_t v) {
    write16(cpu, at, uint16_t(v));
    write16(cpu, at + 2, uint16_t(v >> 16));
}

uint32_t pair(const Cpu16 &cpu, int high, int low) {
    return uint32_t(cpu.get16(high)) << 16 | cpu.get16(low);
}
void setPair(Cpu16 &cpu, int high, int low, uint32_t v) {
    cpu.set16(high, uint16_t(v >> 16));
    cpu.set16(low, uint16_t(v));
}

// A descriptor's 8 bytes, as 000Bh gives them, from what the processor
// keeps: present, privilege 3, code readable or data, the limit in pages
// past 1 MB *(published)*.
std::array<uint8_t, 8> bytesOf(const Cpu16::Descriptor &d) {
    const bool pages = d.limit > 0xfffff;
    const uint32_t limit = pages ? d.limit >> 12 : d.limit;
    const uint8_t access = uint8_t((d.present ? 0x80 : 0) | 0x70 | (d.code ? 0x0a : (d.writable ? 0x02 : 0)) | 0x01);
    return {uint8_t(limit),
            uint8_t(limit >> 8),
            uint8_t(d.base),
            uint8_t(d.base >> 8),
            uint8_t(d.base >> 16),
            access,
            uint8_t((limit >> 16 & 0x0f) | (pages ? 0x80 : 0)),
            uint8_t(d.base >> 24)};
}

} // namespace

Dpmi16::Dpmi16(Cpu16 &cpu, Kernel &kernel, Xms *xms) : _cpu(cpu), _kernel(kernel), _xms(xms) {
}

void Dpmi16::start() {
    const auto offset = [](x86::FarPointer p) { return uint16_t(p); };
    _entry = offset(_cpu.addNative("DPMI: entry", [this](Cpu16 &) {
        enter();
        return uint16_t(0);
    }));
    _downReturn = offset(_cpu.addNative("DPMI: back from real mode", [this](Cpu16 &) {
        downReturned();
        return uint16_t(0);
    }));
    _upReturn = offset(_cpu.addNative("DPMI: back to real mode", [this](Cpu16 &) {
        upReturned();
        return uint16_t(0);
    }));
    _exceptionReturn = offset(_cpu.addNative("DPMI: after an exception", [this](Cpu16 &c) {
        // The handler's RETF has taken the host's return: the error code, IP,
        // CS, FLAGS, SP and SS are left *(published)*.
        const auto at = [&](int i) {
            return c.read16(farPointer(c.segment(Cpu16::SS), uint16_t(c.get16(Cpu16::SP) + i * 2)));
        };
        const uint16_t ip = at(1);
        const uint16_t cs = at(2);
        const uint16_t flags = at(3);
        const uint16_t sp = at(4);
        const uint16_t ss = at(5);
        if (!c.setSegment(Cpu16::SS, ss) || !c.setSegment(Cpu16::CS, cs))
            c.abort("an exception's handler gave back a selector that stands for nothing");
        c.set16(Cpu16::SP, sp);
        c.flags = (c.flags & 0xffff0000u) | flags | 0x2;
        c.ip = ip;
        c.transfer();
        return uint16_t(0);
    }));
    // The raw switches (0306h): AX the new DS, CX ES, DX SS, BX SP, SI CS and DI IP *(published)*.
    const auto raw = [this](bool real) {
        return [this, real](Cpu16 &c) {
            const uint16_t ds = c.get16(Cpu16::AX);
            const uint16_t es = c.get16(Cpu16::CX);
            const uint16_t ss = c.get16(Cpu16::DX);
            c.switchMode(real);
            if (!c.setSegment(Cpu16::DS, ds) || !c.setSegment(Cpu16::ES, es) || !c.setSegment(Cpu16::SS, ss) ||
                !c.setSegment(Cpu16::CS, c.get16(Cpu16::SI)))
                c.abort("a raw switch to a segment that stands for nothing");
            c.setSegment(Cpu16::FS, 0);
            c.setSegment(Cpu16::GS, 0);
            c.set16(Cpu16::SP, c.get16(Cpu16::BX));
            c.ip = c.get16(Cpu16::DI);
            c.transfer();
            return uint16_t(0);
        };
    };
    _rawToProtected = offset(_cpu.addNative("DPMI: raw switch to protected mode", raw(false)));
    _rawToReal = offset(_cpu.addNative("DPMI: raw switch to real mode", raw(true)));
    // 0305h's: nothing to keep, as each switch keeps the whole state.
    _saveState = offset(_cpu.addNative("DPMI: save state", [](Cpu16 &) { return uint16_t(0); }));
    for (size_t i = 0; i < _callbacks.size(); ++i)
        _callbackAt[i] = offset(_cpu.addNative("DPMI: callback", [this, i](Cpu16 &) {
            callback(int(i));
            return uint16_t(0);
        }));
    for (int v = 0; v < 256; ++v) {
        _defaults[size_t(v)] = offset(_cpu.addNative("DPMI: default handler", [this, v](Cpu16 &) {
            defaultHandler(uint8_t(v));
            return uint16_t(0);
        }));
        _vectors[size_t(v)] = {0, _defaults[size_t(v)]};
    }
    // 2Fh's 1687h, the others to the handler that was there.
    _chained = read32(_cpu, 0x2f * 4);
    const x86::FarPointer multiplex = _cpu.addInterruptNative("DPMI: multiplex", [this](Cpu16 &c) {
        if (c.get16(Cpu16::AX) != 0x1687) {
            c.setSegment(Cpu16::CS, uint16_t(_chained >> 16));
            c.ip = uint16_t(_chained);
            c.transfer();
            return uint16_t(0);
        }
        c.set16(Cpu16::AX, 0);
        c.set16(Cpu16::BX, 0); // 32-bit programs not supported
        c.reg[Cpu16::CX] = (c.reg[Cpu16::CX] & 0xffffff00u) | kProcessor;
        c.set16(Cpu16::DX, kVersion);
        c.set16(Cpu16::SI, kPrivateParagraphs);
        c.setSegment(Cpu16::ES, c.nativeCode());
        c.set16(Cpu16::DI, _entry);
        return uint16_t(0);
    });
    write32(_cpu, 0x2f * 4, multiplex);
    _cpu.setProtectedExceptions(true);
    _cpu.interrupt = [this](Cpu16 &, uint8_t vector) { return interrupt(vector); };
}

Dpmi16::State Dpmi16::save() const {
    State s;
    s.reg = _cpu.reg;
    s.flags = _cpu.flags;
    for (size_t i = 0; i < s.seg.size(); ++i)
        s.seg[i] = _cpu.segment(int(i));
    s.ip = _cpu.ip;
    return s;
}

// In the mode the state was saved in, which the caller has switched to.
void Dpmi16::restore(const State &s) {
    _cpu.reg = s.reg;
    _cpu.flags = s.flags;
    for (const int i : {Cpu16::ES, Cpu16::DS, Cpu16::FS, Cpu16::GS})
        if (!_cpu.setSegment(i, s.seg[size_t(i)]))
            _cpu.setSegment(i, 0);
    if (!_cpu.setSegment(Cpu16::SS, s.seg[Cpu16::SS]) || !_cpu.setSegment(Cpu16::CS, s.seg[Cpu16::CS]))
        _cpu.abort("the host's switch back to a segment that stands for nothing");
    _cpu.ip = s.ip;
}

uint32_t Dpmi16::linearOf(uint16_t selector, uint16_t offset) const {
    return _cpu.descriptor(selector).base + offset;
}

// A software interrupt reflected to real mode gets real segments for
// selectors whose base is one, so DOS's and the BIOS's services find
// buffers in DOS memory; the others 0 *(guessed)*.
uint16_t Dpmi16::realOf(uint16_t selector) const {
    if (!(selector & ~3))
        return 0;
    const Cpu16::Descriptor &d = _cpu.descriptor(selector);
    return d.present && d.base % 16 == 0 && d.base < 0x10fff0 ? uint16_t(d.base >> 4) : 0;
}

uint16_t Dpmi16::newSelector(const Cpu16::Descriptor &d, uint32_t count) {
    const uint16_t first = _cpu.allocateSelectors(count);
    for (uint32_t i = 0; first && i < count; ++i) {
        const auto s = uint16_t(first + i * 8);
        _cpu.setDescriptor(s, d);
        if (_client)
            _client->selectors.insert(s);
    }
    return first;
}

uint16_t Dpmi16::dataSelector(uint16_t segment) {
    const auto it = _client->realSegments.find(segment);
    if (it != _client->realSegments.end())
        return it->second;
    const uint16_t s = newSelector({uint32_t(segment) << 4, 0xffff, true, false, true});
    if (s)
        _client->realSegments[segment] = s;
    return s;
}

bool Dpmi16::clientSelector(uint16_t selector) const {
    return _client && _client->selectors.contains(uint16_t(selector | 7));
}

bool Dpmi16::hooked(uint8_t vector) const {
    return _vectors[vector].selector != 0;
}

std::pair<uint16_t, uint16_t> Dpmi16::realStack() const {
    uint16_t sp = kRealStackTop;
    for (const Frame &f : _frames) {
        if (f.realSp)
            sp = std::min(sp, f.realSp);
        if (f.kind == Kind::kCallback || f.kind == Kind::kUp)
            if (f.saved.seg[Cpu16::SS] == _client->hostSegment)
                sp = std::min(sp, uint16_t(f.saved.reg[Cpu16::SP]));
    }
    if (sp < kRealStackTop)
        sp = uint16_t(std::max<int>(sp - kStackRoom, kStackRoom));
    return {_client->hostSegment, sp};
}

uint16_t Dpmi16::pmStackTop() const {
    uint16_t sp = kPmStackBytes;
    if (_cpu.segment(Cpu16::SS) == _client->pmStack && !_cpu.realMode())
        sp = std::min(sp, _cpu.get16(Cpu16::SP));
    for (const Frame &f : _frames) {
        if (f.pmSp)
            sp = std::min(sp, f.pmSp);
        if (f.kind != Kind::kCallback && f.kind != Kind::kUp && f.saved.seg[Cpu16::SS] == _client->pmStack)
            sp = std::min(sp, uint16_t(f.saved.reg[Cpu16::SP]));
    }
    if (sp < kPmStackBytes)
        sp = uint16_t(std::max<int>(sp - kStackRoom, kStackRoom));
    return sp;
}

// The processor's interrupts, in either mode, while there's a client.
bool Dpmi16::interrupt(uint8_t vector) {
    if (!_client)
        return false;
    if (_cpu.realMode())
        return fromReal(vector);
    if (_cpu.takingException())
        return exception(vector);
    if (vector == 0x31) {
        function();
        return true;
    }
    if (vector == 0x2f && _cpu.get16(Cpu16::AX) == 0x1686) { // in protected mode
        _cpu.set16(Cpu16::AX, 0);
        return true;
    }
    if (hooked(vector)) {
        gate(_vectors[vector]);
        return true;
    }
    reflect(vector, save(), !_cpu.takingExternal() && !isIrq(vector));
    return true;
}

// Real mode's hardware interrupts, and 1Ch, 23h and 24h, go to a handler
// the program has in protected mode *(published)*; the rest to real
// mode's own.
bool Dpmi16::fromReal(uint8_t vector) {
    const bool hardware = _cpu.takingExternal() && isIrq(vector);
    if (!hooked(vector) || !(hardware || vector == 0x1c || vector == 0x23 || vector == 0x24) ||
        _frames.size() >= kDepth)
        return false;
    up(Kind::kUp, save(), _vectors[vector], 0);
    return true;
}

// FLAGS, CS and IP on the stack, as an interrupt gate pushes them, IF and TF cleared.
void Dpmi16::gate(Vector to) {
    const auto sp = uint16_t(_cpu.get16(Cpu16::SP) - 6);
    const uint16_t ss = _cpu.segment(Cpu16::SS);
    _cpu.write16(farPointer(ss, uint16_t(sp + 4)), uint16_t(_cpu.flags));
    _cpu.write16(farPointer(ss, uint16_t(sp + 2)), _cpu.segment(Cpu16::CS));
    _cpu.write16(farPointer(ss, sp), uint16_t(_cpu.ip));
    _cpu.set16(Cpu16::SP, sp);
    _cpu.flags &= ~(Cpu16::IF | Cpu16::TF);
    if (!_cpu.setSegment(Cpu16::CS, to.selector))
        _cpu.abort("an interrupt's handler in a segment that stands for nothing");
    _cpu.ip = to.offset;
}

// An exception to the program's handler (0203h), on the host's stack with
// DPMI's frame for a 16-bit one: its return to the host, the error code,
// IP, CS, FLAGS, SP and SS *(published)*. With none, the run ends with it.
bool Dpmi16::exception(uint8_t vector) {
    if (vector >= _exceptions.size() || !_exceptions[vector].selector)
        return false;
    const State was = save();
    const uint16_t sp = pmStackTop();
    _cpu.setSegment(Cpu16::SS, _client->pmStack);
    const std::array<uint16_t, 8> frame = {_exceptionReturn,
                                           _cpu.nativeCode(),
                                           0,
                                           uint16_t(was.ip),
                                           was.seg[Cpu16::CS],
                                           uint16_t(was.flags),
                                           uint16_t(was.reg[Cpu16::SP]),
                                           was.seg[Cpu16::SS]};
    const auto top = uint16_t(sp - frame.size() * 2);
    for (size_t i = 0; i < frame.size(); ++i)
        _cpu.write16(farPointer(_client->pmStack, uint16_t(top + i * 2)), frame[i]);
    _cpu.set16(Cpu16::SP, top);
    _cpu.flags &= ~(Cpu16::IF | Cpu16::TF);
    if (!_cpu.setSegment(Cpu16::CS, _exceptions[vector].selector))
        return false;
    _cpu.ip = _exceptions[vector].offset;
    return true;
}

// An interrupt run by real mode's handler: the program's registers, its
// selectors as real segments where they can be.
void Dpmi16::reflect(uint8_t vector, const State &pm, bool results) {
    State rm = pm;
    for (const int s : kStructureSegments)
        rm.seg[size_t(s)] = realOf(pm.seg[size_t(s)]);
    const uint32_t entry = read32(_cpu, uint32_t(vector) * 4);
    down(results ? Kind::kReflect : Kind::kReflectHardware, pm, rm, uint16_t(entry >> 16), uint16_t(entry), true, 0, 0,
         0, 0);
}

// To real mode at `cs`:`ip`, with `rm`'s registers, flags and segments
// (but CS, SS and SP), on SS:SP or the host's stack if that's 0, `words`
// of protected mode's stack copied to it, and a far return, or an
// interrupt's, to the host.
void Dpmi16::down(Kind kind, const State &pm, const State &rm, uint16_t cs, uint16_t ip, bool interruptFrame,
                  uint16_t words, uint32_t structure, uint16_t ss, uint16_t sp) {
    if (_frames.size() >= kDepth) {
        _cpu.abort("DPMI's switches to real mode nested too deep");
        return;
    }
    bool hostStack = false;
    if (ss == 0 && sp == 0) {
        std::tie(ss, sp) = realStack();
        hostStack = true;
    }
    const uint32_t from = linearOf(pm.seg[Cpu16::SS], uint16_t(pm.reg[Cpu16::SP]));
    sp = uint16_t(sp - words * 2);
    for (uint32_t i = 0; i < words; ++i)
        write16(_cpu, uint32_t(ss) * 16 + uint16_t(sp + i * 2), read16(_cpu, from + i * 2));
    const auto push = [&](uint16_t v) {
        sp = uint16_t(sp - 2);
        write16(_cpu, uint32_t(ss) * 16 + sp, v);
    };
    if (interruptFrame)
        push(uint16_t(rm.flags));
    push(_cpu.nativeCode(true));
    push(_downReturn);
    _cpu.switchMode(true);
    Frame f{kind, pm, structure, hostStack ? sp : uint16_t(0), 0};
    _frames.push_back(f);
    _cpu.reg = rm.reg;
    _cpu.flags = interruptFrame ? rm.flags & ~(Cpu16::IF | Cpu16::TF) : rm.flags;
    for (const int s : kStructureSegments)
        _cpu.setSegment(s, rm.seg[size_t(s)]);
    _cpu.setSegment(Cpu16::SS, ss);
    _cpu.set16(Cpu16::SP, sp);
    _cpu.setSegment(Cpu16::CS, cs);
    _cpu.ip = ip;
}

void Dpmi16::downReturned() {
    if (_frames.empty() || _frames.back().kind == Kind::kCallback || _frames.back().kind == Kind::kUp) {
        _cpu.abort("a return to protected mode the host didn't make");
        return;
    }
    const Frame f = _frames.back();
    _frames.pop_back();
    const State rm = save();
    _cpu.switchMode(false);
    restore(f.saved);
    if (f.kind == Kind::kReflect) {
        for (size_t r = 0; r < rm.reg.size(); ++r)
            if (r != Cpu16::SP)
                _cpu.reg[r] = rm.reg[r];
        _cpu.flags = (_cpu.flags & ~kResultFlags) | (rm.flags & kResultFlags);
    } else if (f.kind == Kind::kStructure) {
        writeRealStructure(f.structure, rm);
    }
    _cpu.transfer();
}

// Real mode's registers, flags and segments into a structure, but its CS:IP and SS:SP.
void Dpmi16::writeRealStructure(uint32_t at, const State &rm) {
    for (uint32_t i = 0; i < 8; ++i)
        if (kOrder[i] >= 0)
            write32(_cpu, at + i * 4, rm.reg[size_t(kOrder[i])]);
    write16(_cpu, at + kFlagsAt, uint16_t(rm.flags));
    for (uint32_t i = 0; i < 4; ++i)
        write16(_cpu, at + kSegmentsAt + i * 2, rm.seg[size_t(kStructureSegments[i])]);
}

Dpmi16::State Dpmi16::readRealStructure(uint32_t at) const {
    State rm;
    for (uint32_t i = 0; i < 8; ++i)
        if (kOrder[i] >= 0)
            rm.reg[size_t(kOrder[i])] = read32(_cpu, at + i * 4);
    rm.flags = read16(_cpu, at + kFlagsAt) | 0x2;
    for (uint32_t i = 0; i < 4; ++i)
        rm.seg[size_t(kStructureSegments[i])] = read16(_cpu, at + kSegmentsAt + i * 2);
    rm.ip = read16(_cpu, at + kIpAt);
    rm.seg[Cpu16::CS] = read16(_cpu, at + kCsAt);
    rm.reg[Cpu16::SP] = read16(_cpu, at + kSpAt);
    rm.seg[Cpu16::SS] = read16(_cpu, at + kSsAt);
    return rm;
}

// To a protected-mode handler from real mode, `rm` where real mode goes
// on: on the host's stack, IF clear, an interrupt's return to the host.
void Dpmi16::up(Kind kind, const State &rm, Vector to, uint32_t structure) {
    const uint16_t sp = pmStackTop();
    _cpu.switchMode(false);
    _cpu.setSegment(Cpu16::SS, _client->pmStack);
    const auto top = uint16_t(sp - 6);
    _cpu.write16(farPointer(_client->pmStack, uint16_t(top + 4)), uint16_t(rm.flags));
    _cpu.write16(farPointer(_client->pmStack, uint16_t(top + 2)), _cpu.nativeCode());
    _cpu.write16(farPointer(_client->pmStack, top), _upReturn);
    _cpu.set16(Cpu16::SP, top);
    _frames.push_back({kind, rm, structure, 0, top});
    for (const int s : {Cpu16::ES, Cpu16::DS, Cpu16::FS, Cpu16::GS})
        _cpu.setSegment(s, 0);
    _cpu.flags &= ~(Cpu16::IF | Cpu16::TF);
    if (!_cpu.setSegment(Cpu16::CS, to.selector))
        _cpu.abort("a handler in a segment that stands for nothing");
    _cpu.ip = to.offset;
}

void Dpmi16::upReturned() {
    if (_frames.empty() || (_frames.back().kind != Kind::kCallback && _frames.back().kind != Kind::kUp)) {
        _cpu.abort("a return to real mode the host didn't make");
        return;
    }
    const Frame f = _frames.back();
    _frames.pop_back();
    _cpu.switchMode(true);
    // A callback's real mode goes on as its structure says; an interrupt's as it was.
    restore(f.kind == Kind::kCallback ? readRealStructure(f.structure) : f.saved);
    _cpu.transfer();
}

// 1687h's entry, called far from real mode with AX bit 0 for a 32-bit
// program and ES the paragraphs asked for: back in protected mode, CS, DS
// and SS selectors for the caller's segments, ES its PSP's, and the PSP's
// environment a selector too *(published)*.
void Dpmi16::enter() {
    if ((_cpu.get16(Cpu16::AX) & 1) || _client) {
        _cpu.flags |= Cpu16::CF;
        _cpu.set16(Cpu16::AX, kUnsupported);
        return;
    }
    const uint16_t ss = _cpu.segment(Cpu16::SS);
    const uint16_t sp = _cpu.get16(Cpu16::SP);
    const uint16_t ip = read16(_cpu, uint32_t(ss) * 16 + sp);
    const uint16_t cs = read16(_cpu, uint32_t(ss) * 16 + uint16_t(sp + 2));
    const uint16_t ds = _cpu.segment(Cpu16::DS);
    _client = Client{};
    _client->psp = _kernel.psp();
    _client->hostSegment = _cpu.segment(Cpu16::ES);
    _client->pmStack =
        newSelector({uint32_t(_client->hostSegment) * 16 + kRealStackTop, kPmStackBytes - 1u, true, false, true});
    _client->realStack = newSelector({0, 0xffff, true, false, true});
    const uint16_t code = newSelector({uint32_t(cs) << 4, 0xffff, true, true, false});
    _client->codeSegments[cs] = code;
    const uint16_t data = dataSelector(ds);
    const uint16_t stack = dataSelector(ss);
    const uint16_t psp = newSelector({uint32_t(_client->psp) << 4, 0xff, true, false, true});
    const uint32_t environment = uint32_t(_client->psp) * 16 + 0x2c;
    if (const uint16_t e = read16(_cpu, environment))
        write16(_cpu, environment, dataSelector(e));
    if (!code || !data || !stack || !psp || !_client->pmStack || !_client->realStack) {
        _client.reset();
        _cpu.flags |= Cpu16::CF;
        _cpu.set16(Cpu16::AX, kNoDescriptor);
        return;
    }
    _vectors.fill({});
    for (size_t v = 0; v < _vectors.size(); ++v)
        _vectors[v] = {0, _defaults[v]};
    _exceptions.fill({});
    _callbacks.fill({});
    _virtualIf = true;
    _cpu.switchMode(false);
    _cpu.setSegment(Cpu16::CS, code);
    _cpu.setSegment(Cpu16::DS, data);
    _cpu.setSegment(Cpu16::SS, stack);
    _cpu.setSegment(Cpu16::ES, psp);
    _cpu.setSegment(Cpu16::FS, 0);
    _cpu.setSegment(Cpu16::GS, 0);
    _cpu.set16(Cpu16::SP, uint16_t(sp + 4));
    _cpu.ip = ip;
    _cpu.flags &= ~Cpu16::CF;
    _cpu.transfer();
}

void Dpmi16::end(uint16_t psp) {
    if (!_client || psp != _client->psp)
        return;
    for (const uint16_t s : _client->selectors)
        _cpu.freeSelectors(s);
    if (_xms)
        for (const uint16_t h : _client->linear)
            _xms->freeBlock(h);
    _client.reset();
    _frames.clear();
    _callbacks.fill({});
    _exceptions.fill({});
    for (size_t v = 0; v < _vectors.size(); ++v)
        _vectors[v] = {0, _defaults[v]};
}

// A callback's address reached in real mode: its procedure called in
// protected mode with real mode's registers in its structure, DS:SI real
// mode's stack and ES:DI the structure *(published)*.
void Dpmi16::callback(int index) {
    const Callback &c = _callbacks[size_t(index)];
    if (!_client || !c.used) {
        _cpu.abort("a call to a DPMI callback that has been freed");
        return;
    }
    const State rm = save();
    const uint32_t structure = linearOf(c.structure.selector, c.structure.offset);
    writeRealStructure(structure, rm);
    write16(_cpu, structure + kIpAt, uint16_t(rm.ip));
    write16(_cpu, structure + kCsAt, rm.seg[Cpu16::CS]);
    write16(_cpu, structure + kSpAt, uint16_t(rm.reg[Cpu16::SP]));
    write16(_cpu, structure + kSsAt, rm.seg[Cpu16::SS]);
    up(Kind::kCallback, rm, c.procedure, structure);
    _cpu.setDescriptor(_client->realStack, {uint32_t(rm.seg[Cpu16::SS]) << 4, 0xffff, true, false, true});
    _cpu.setSegment(Cpu16::DS, _client->realStack);
    _cpu.set16(Cpu16::SI, uint16_t(rm.reg[Cpu16::SP]));
    _cpu.setSegment(Cpu16::ES, c.structure.selector);
    _cpu.set16(Cpu16::DI, c.structure.offset);
    _cpu.transfer();
}

// A vector's handler before the program's, which its own chains to with
// the interrupt's frame on the stack: real mode's handler, or 31h's.
void Dpmi16::defaultHandler(uint8_t vector) {
    if (!_client) {
        _cpu.abort("a DPMI handler called with no client");
        return;
    }
    const uint16_t ss = _cpu.segment(Cpu16::SS);
    const uint16_t sp = _cpu.get16(Cpu16::SP);
    const uint16_t ip = _cpu.read16(farPointer(ss, sp));
    const uint16_t cs = _cpu.read16(farPointer(ss, uint16_t(sp + 2)));
    const uint16_t flags = _cpu.read16(farPointer(ss, uint16_t(sp + 4)));
    _cpu.set16(Cpu16::SP, uint16_t(sp + 6));
    if (vector == 0x31) { // back where the handler's IRET would go first, as a call to real mode saves it
        _cpu.flags = (_cpu.flags & 0xffff0000u) | flags | 0x2;
        _cpu.setSegment(Cpu16::CS, cs);
        _cpu.ip = ip;
        function();
        _cpu.transfer();
        return;
    }
    State pm = save();
    pm.seg[Cpu16::CS] = cs;
    pm.ip = ip;
    pm.flags = (pm.flags & 0xffff0000u) | flags;
    reflect(vector, pm, !isIrq(vector));
    _cpu.transfer();
}

void Dpmi16::fail(uint16_t code) {
    _cpu.set16(Cpu16::AX, code);
    _cpu.flags |= Cpu16::CF;
}

// Interrupt 31h, its registers 16 bits wide.
void Dpmi16::function() {
    const uint16_t ax = _cpu.get16(Cpu16::AX);
    _cpu.flags &= ~Cpu16::CF;
    bool known = true;
    switch (ax >> 8) {
    case 0x00:
        known = descriptors(ax);
        break;
    case 0x01:
        known = dosMemory(ax);
        break;
    case 0x02:
        known = vectors(ax);
        break;
    case 0x03:
        known = realCalls(ax);
        break;
    case 0x04:
        if (ax != 0x0400) {
            known = false;
            break;
        }
        _cpu.set16(Cpu16::AX, kVersion);
        _cpu.set16(Cpu16::BX, 0x0002); // a 16-bit host, interrupts reflected to real mode, no virtual memory
        _cpu.reg[Cpu16::CX] = (_cpu.reg[Cpu16::CX] & 0xffffff00u) | kProcessor;
        _cpu.set16(Cpu16::DX, uint16_t(kMasterBase << 8 | kSlaveBase));
        break;
    case 0x05:
    case 0x06:
    case 0x07:
    case 0x08:
        known = memory(ax);
        break;
    case 0x09: { // virtual interrupts: the processor's IF
        const bool was = _cpu.flags & Cpu16::IF;
        if (ax == 0x0900)
            _cpu.flags &= ~Cpu16::IF;
        else if (ax == 0x0901)
            _cpu.flags |= Cpu16::IF;
        else if (ax != 0x0902) {
            known = false;
            break;
        }
        _cpu.reg[Cpu16::AX] = (_cpu.reg[Cpu16::AX] & 0xffffff00u) | (was ? 1 : 0);
        break;
    }
    default:
        known = false;
    }
    if (!known) {
        if (onUnsupported)
            onUnsupported(ax);
        fail(kUnsupported);
    }
}

bool Dpmi16::descriptors(uint16_t ax) {
    const uint16_t bx = _cpu.get16(Cpu16::BX);
    const auto needs = [&]() -> bool {
        if (clientSelector(bx))
            return true;
        fail(kBadSelector);
        return false;
    };
    Cpu16::Descriptor d = _cpu.descriptor(bx);
    switch (ax) {
    case 0x0000: { // CX descriptors, data with base and limit 0
        const uint16_t count = _cpu.get16(Cpu16::CX);
        const uint16_t first = count ? newSelector({0, 0, true, false, true}, count) : 0;
        if (!first)
            fail(kNoDescriptor);
        else
            _cpu.set16(Cpu16::AX, first);
        return true;
    }
    case 0x0001:
        if (needs()) {
            _client->selectors.erase(uint16_t(bx | 7));
            std::erase_if(_client->realSegments, [&](const auto &s) { return s.second == (bx | 7); });
            _cpu.freeSelectors(bx);
        }
        return true;
    case 0x0002:
        if (const uint16_t s = dataSelector(bx))
            _cpu.set16(Cpu16::AX, s);
        else
            fail(kNoDescriptor);
        return true;
    case 0x0003:
        _cpu.set16(Cpu16::AX, 8);
        return true;
    case 0x0006:
        if (needs())
            setPair(_cpu, Cpu16::CX, Cpu16::DX, d.base);
        return true;
    case 0x0007:
        if (needs()) {
            d.base = pair(_cpu, Cpu16::CX, Cpu16::DX);
            _cpu.setDescriptor(bx, d);
        }
        return true;
    case 0x0008:
        if (needs()) {
            const uint32_t limit = pair(_cpu, Cpu16::CX, Cpu16::DX);
            if (limit > 0xfffff && (limit & 0xfff) != 0xfff) { // past 1 MB it's in pages
                fail(kBadValue);
                return true;
            }
            d.limit = limit;
            _cpu.setDescriptor(bx, d);
        }
        return true;
    case 0x0009:
        if (needs()) {
            // CL the access byte, CH's top bits granularity and size *(published)*:
            // code may not be 32-bit, which the processor doesn't run.
            const uint8_t cl = uint8_t(_cpu.get16(Cpu16::CX));
            const uint8_t ch = uint8_t(_cpu.get16(Cpu16::CX) >> 8);
            if (!(cl & 0x10) || ((cl >> 5) & 3) != 3 || ((cl & 0x08) && (ch & 0x40))) {
                fail(kBadValue);
                return true;
            }
            d.present = cl & 0x80;
            d.code = cl & 0x08;
            d.writable = !d.code && (cl & 0x02);
            _cpu.setDescriptor(bx, d);
        }
        return true;
    case 0x000a: // a data alias
        if (needs()) {
            d.code = false;
            d.writable = true;
            if (const uint16_t s = newSelector(d))
                _cpu.set16(Cpu16::AX, s);
            else
                fail(kNoDescriptor);
        }
        return true;
    case 0x000b: // its 8 bytes at ES:DI
        if (needs()) {
            const std::array<uint8_t, 8> bytes = bytesOf(d);
            for (uint16_t i = 0; i < 8; ++i)
                _cpu.write8(farPointer(_cpu.segment(Cpu16::ES), uint16_t(_cpu.get16(Cpu16::DI) + i)), bytes[i]);
        }
        return true;
    case 0x000c:
        if (needs()) {
            std::array<uint8_t, 8> b{};
            for (uint16_t i = 0; i < 8; ++i)
                b[i] = _cpu.read8(farPointer(_cpu.segment(Cpu16::ES), uint16_t(_cpu.get16(Cpu16::DI) + i)));
            uint32_t limit = b[0] | b[1] << 8 | uint32_t(b[6] & 0x0f) << 16;
            if (b[6] & 0x80)
                limit = limit << 12 | 0xfff;
            if (!(b[5] & 0x10) || ((b[5] >> 5) & 3) != 3 || ((b[5] & 0x08) && (b[6] & 0x40))) {
                fail(kBadValue);
                return true;
            }
            _cpu.setDescriptor(bx, {uint32_t(b[2] | b[3] << 8 | b[4] << 16 | b[7] << 24), limit, bool(b[5] & 0x80),
                                    bool(b[5] & 0x08), !(b[5] & 0x08) && (b[5] & 0x02)});
        }
        return true;
    case 0x000d: { // one of the first 16, by its number
        const size_t index = bx >> 3;
        if (!(bx & 4) || index >= 16 || _cpu.descriptor(bx).present) {
            fail(index < 16 ? kNoDescriptor : kBadSelector);
            return true;
        }
        _cpu.setDescriptor(bx, {0, 0, true, false, true});
        _client->selectors.insert(uint16_t(bx | 7));
        return true;
    }
    default:
        return false;
    }
}

// DOS's memory from the kernel's blocks: a selector for each 64K of one *(published)*.
bool Dpmi16::dosMemory(uint16_t ax) {
    const uint16_t bx = _cpu.get16(Cpu16::BX);
    const uint16_t dx = _cpu.get16(Cpu16::DX);
    const auto selectors = [](uint32_t paragraphs) { return std::max<uint32_t>(1, (paragraphs + 0xfff) / 0x1000); };
    const auto describe = [&](uint16_t first, uint16_t segment, uint32_t paragraphs) {
        for (uint32_t i = 0; i < selectors(paragraphs); ++i) {
            const uint32_t left = paragraphs - std::min(paragraphs, i * 0x1000);
            _cpu.setDescriptor(uint16_t(first + i * 8),
                               {(uint32_t(segment) + i * 0x1000) << 4,
                                std::max<uint32_t>(1, std::min<uint32_t>(left, 0x1000)) * 16 - 1, true, false, true});
        }
    };
    switch (ax) {
    case 0x0100: {
        uint16_t largest = 0;
        const uint16_t segment = bx ? _kernel.allocate(_cpu, bx, _client->psp, largest) : 0;
        if (!segment) {
            fail(kDosNoMemory);
            _cpu.set16(Cpu16::BX, largest);
            return true;
        }
        const uint16_t first = newSelector({}, selectors(bx));
        if (!first) {
            (void)_kernel.release(_cpu, segment);
            fail(kNoDescriptor);
            _cpu.set16(Cpu16::BX, 0);
            return true;
        }
        describe(first, segment, bx);
        _client->dosBlocks[first] = segment;
        _cpu.set16(Cpu16::AX, segment);
        _cpu.set16(Cpu16::DX, first);
        return true;
    }
    case 0x0101:
    case 0x0102: {
        const auto it = _client->dosBlocks.find(uint16_t(dx | 7));
        if (it == _client->dosBlocks.end()) {
            fail(kDosBadBlock);
            return true;
        }
        const uint16_t segment = it->second;
        uint32_t paragraphs = 0;
        for (uint32_t i = 0; i < 16; ++i) { // its selectors' sizes, together
            const Cpu16::Descriptor &d = _cpu.descriptor(uint16_t(it->first + i * 8));
            if (!clientSelector(uint16_t(it->first + i * 8)) || d.base != (uint32_t(segment) + i * 0x1000) << 4)
                break;
            paragraphs += (d.limit + 1) / 16;
        }
        if (ax == 0x0101) {
            if (const int error = _kernel.release(_cpu, segment)) {
                fail(uint16_t(error));
                return true;
            }
            for (uint32_t i = 0; i < selectors(paragraphs); ++i) {
                _client->selectors.erase(uint16_t(it->first + i * 8));
                _cpu.freeSelectors(uint16_t(it->first + i * 8));
            }
            _client->dosBlocks.erase(it);
            return true;
        }
        if (selectors(bx) > selectors(paragraphs)) { // more selectors than it has: refused *(guessed)*
            fail(kDosNoMemory);
            _cpu.set16(Cpu16::BX, uint16_t(paragraphs));
            return true;
        }
        uint16_t most = 0;
        if (const int error = _kernel.resize(_cpu, segment, bx, most)) {
            fail(uint16_t(error));
            _cpu.set16(Cpu16::BX, most);
            return true;
        }
        describe(it->first, segment, bx);
        return true;
    }
    default:
        return false;
    }
}

bool Dpmi16::vectors(uint16_t ax) {
    const auto number = uint8_t(_cpu.get16(Cpu16::BX));
    const uint16_t cx = _cpu.get16(Cpu16::CX);
    const uint16_t dx = _cpu.get16(Cpu16::DX);
    const auto hostOr = [&](Vector v) {
        _cpu.set16(Cpu16::CX, v.selector ? v.selector : _cpu.nativeCode());
        _cpu.set16(Cpu16::DX, v.offset);
    };
    switch (ax) {
    case 0x0200: // real mode's, in the table at 0
        _cpu.set16(Cpu16::CX, read16(_cpu, number * 4u + 2));
        _cpu.set16(Cpu16::DX, read16(_cpu, number * 4u));
        return true;
    case 0x0201:
        write16(_cpu, number * 4u, dx);
        write16(_cpu, number * 4u + 2, cx);
        return true;
    case 0x0202:
    case 0x0203:
        if (number >= _exceptions.size()) {
            fail(kBadValue);
            return true;
        }
        if (ax == 0x0202) {
            hostOr(_exceptions[number].selector ? _exceptions[number] : Vector{0, _defaults[number]});
            return true;
        }
        if (!(cx & ~3) || !_cpu.descriptor(cx).present) {
            fail(kBadSelector);
            return true;
        }
        _exceptions[number] = cx == _cpu.nativeCode() ? Vector{} : Vector{cx, dx};
        return true;
    case 0x0204:
        hostOr(_vectors[number]);
        return true;
    case 0x0205:
        if (!(cx & ~3) || !_cpu.descriptor(cx).present) {
            fail(kBadSelector);
            return true;
        }
        _vectors[number] = cx == _cpu.nativeCode() ? Vector{0, _defaults[number]} : Vector{cx, dx};
        return true;
    default:
        return false;
    }
}

bool Dpmi16::realCalls(uint16_t ax) {
    const uint32_t at = linearOf(_cpu.segment(Cpu16::ES), _cpu.get16(Cpu16::DI));
    switch (ax) {
    case 0x0300:   // an interrupt by real mode's vector
    case 0x0301:   // a far call
    case 0x0302: { // a call with an interrupt's frame
        State rm = readRealStructure(at);
        uint16_t cs = rm.seg[Cpu16::CS];
        uint16_t ip = uint16_t(rm.ip);
        if (ax == 0x0300) {
            const uint32_t entry = read32(_cpu, uint32_t(uint8_t(_cpu.get16(Cpu16::BX))) * 4);
            cs = uint16_t(entry >> 16);
            ip = uint16_t(entry);
        }
        State pm = save();
        pm.flags &= ~Cpu16::CF;
        down(Kind::kStructure, pm, rm, cs, ip, ax != 0x0301, _cpu.get16(Cpu16::CX), at, rm.seg[Cpu16::SS],
             uint16_t(rm.reg[Cpu16::SP]));
        return true;
    }
    case 0x0303: { // DS:SI the procedure, ES:DI its structure; CX:DX the address
        for (size_t i = 0; i < _callbacks.size(); ++i) {
            if (_callbacks[i].used)
                continue;
            _callbacks[i] = {true,
                             {_cpu.segment(Cpu16::DS), _cpu.get16(Cpu16::SI)},
                             {_cpu.segment(Cpu16::ES), _cpu.get16(Cpu16::DI)}};
            _cpu.set16(Cpu16::CX, _cpu.nativeCode(true));
            _cpu.set16(Cpu16::DX, _callbackAt[i]);
            return true;
        }
        fail(kNoCallback);
        return true;
    }
    case 0x0304: {
        const uint16_t segment = _cpu.nativeCode(true);
        const auto it = std::find(_callbackAt.begin(), _callbackAt.end(), _cpu.get16(Cpu16::DX));
        const auto i = size_t(it - _callbackAt.begin());
        if (_cpu.get16(Cpu16::CX) != segment || it == _callbackAt.end() || !_callbacks[i].used)
            fail(kBadCallback);
        else
            _callbacks[i] = {};
        return true;
    }
    case 0x0305:   // nothing to save: BX:CX real mode's routine, SI:DI protected mode's
    case 0x0306: { // the raw switches: BX:CX to protected mode, SI:DI to real mode
        const bool raw = ax == 0x0306;
        _cpu.set16(Cpu16::BX, _cpu.nativeCode(true));
        _cpu.set16(Cpu16::CX, raw ? _rawToProtected : _saveState);
        _cpu.set16(Cpu16::SI, _cpu.nativeCode());
        _cpu.set16(Cpu16::DI, raw ? _rawToReal : _saveState);
        if (!raw)
            _cpu.set16(Cpu16::AX, 0);
        return true;
    }
    default:
        return false;
    }
}

// Memory past 1 MB from the XMS driver's blocks; locking does nothing, as
// nothing is paged.
bool Dpmi16::memory(uint16_t ax) {
    switch (ax) {
    case 0x0500: { // 48 bytes at ES:DI: the largest block, then pages; -1 for what isn't known
        const uint32_t largest = _xms ? _xms->largestKiB() * 1024 : 0;
        const uint32_t free = _xms ? _xms->freeKiB() / 4 : 0;
        const uint32_t total = _xms ? _xms->totalKiB() / 4 : 0;
        const std::array<uint32_t, 12> fields = {
            largest, largest / 4096, largest / 4096, total, free, free, total, free, 0, ~0u, ~0u, ~0u};
        for (uint16_t i = 0; i < fields.size(); ++i)
            _cpu.write32(farPointer(_cpu.segment(Cpu16::ES), uint16_t(_cpu.get16(Cpu16::DI) + i * 4)), fields[i]);
        return true;
    }
    case 0x0501: { // BX:CX bytes; BX:CX its address, SI:DI its handle
        const uint32_t bytes = pair(_cpu, Cpu16::BX, Cpu16::CX);
        const uint16_t handle = _xms && bytes ? _xms->allocateBlock((bytes + 1023) / 1024) : 0;
        if (!handle) {
            fail(kNoLinearMemory);
            return true;
        }
        _client->linear.insert(handle);
        setPair(_cpu, Cpu16::BX, Cpu16::CX, _xms->blockAddress(handle));
        setPair(_cpu, Cpu16::SI, Cpu16::DI, handle);
        return true;
    }
    case 0x0502: {
        const auto handle = uint16_t(pair(_cpu, Cpu16::SI, Cpu16::DI));
        if (!_client->linear.contains(handle) || !_xms->freeBlock(handle)) {
            fail(kDpmiBadHandle);
            return true;
        }
        _client->linear.erase(handle);
        return true;
    }
    case 0x0503: { // a new block, the old one's bytes copied, and the old freed
        const auto handle = uint16_t(pair(_cpu, Cpu16::SI, Cpu16::DI));
        const uint32_t bytes = pair(_cpu, Cpu16::BX, Cpu16::CX);
        if (!_client->linear.contains(handle)) {
            fail(kDpmiBadHandle);
            return true;
        }
        const uint16_t to = bytes ? _xms->allocateBlock((bytes + 1023) / 1024) : 0;
        if (!to) {
            fail(kNoLinearMemory);
            return true;
        }
        const uint32_t from = _xms->blockAddress(handle);
        const uint32_t into = _xms->blockAddress(to);
        std::vector<uint8_t> &m = _cpu.memory();
        const uint32_t n = std::min<uint32_t>(bytes, uint32_t(m.size()) - std::max(from, into));
        std::memmove(m.data() + into, m.data() + from, n);
        _xms->freeBlock(handle);
        _client->linear.erase(handle);
        _client->linear.insert(to);
        setPair(_cpu, Cpu16::BX, Cpu16::CX, into);
        setPair(_cpu, Cpu16::SI, Cpu16::DI, to);
        return true;
    }
    case 0x0600:
    case 0x0601:
    case 0x0602:
    case 0x0603:
        return true;
    case 0x0604:
        setPair(_cpu, Cpu16::BX, Cpu16::CX, 4096);
        return true;
    case 0x0702: // pages that may be paged out, and that are no longer needed
    case 0x0703:
        return true;
    case 0x0800: // a physical address's linear one: the same, as nothing is paged
        return true;
    default:
        return false;
    }
}

namespace {

template<typename V>
void syncVector(SavedState &s, V &v) {
    s.io(v.selector);
    s.io(v.offset);
}

} // namespace

void Dpmi16::sync(SavedState &s) {
    s.part("dpmi16");
    bool client = _client.has_value();
    s.io(client);
    if (s.isLoading())
        _client = client ? std::optional<Client>(Client{}) : std::nullopt;
    if (_client) {
        Client &c = *_client;
        s.io(c.psp);
        s.io(c.hostSegment);
        s.io(c.pmStack);
        s.io(c.realStack);
        s.io(c.selectors);
        s.io(c.realSegments);
        s.io(c.codeSegments);
        s.io(c.linear);
        s.io(c.dosBlocks);
    }
    uint64_t frames = _frames.size();
    s.io(frames);
    if (s.isLoading())
        _frames.assign(size_t(std::min<uint64_t>(frames, 4096)), Frame{});
    for (Frame &f : _frames) {
        s.io(f.kind);
        s.io(f.saved.reg);
        s.io(f.saved.flags);
        s.io(f.saved.seg);
        s.io(f.saved.ip);
        s.io(f.structure);
        s.io(f.realSp);
        s.io(f.pmSp);
    }
    for (Vector &v : _vectors)
        syncVector(s, v);
    for (Vector &v : _exceptions)
        syncVector(s, v);
    for (Callback &c : _callbacks) {
        s.io(c.used);
        syncVector(s, c.procedure);
        syncVector(s, c.structure);
    }
    s.io(_chained);
    s.io(_virtualIf);
}

} // namespace reluva::dos
