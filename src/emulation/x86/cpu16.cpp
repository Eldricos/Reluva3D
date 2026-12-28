// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/cpu16.h"

#include "emulation/x86/coprocessor.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kSelectors = 0x4000; // both tables': 8192 each
constexpr uint32_t kLocalTable = 0x2000;
constexpr uint32_t kFirstFree = kLocalTable + 0x10; // a null pointer with a little added is no selector's
constexpr uint32_t kResultFlags = Cpu16::CF | Cpu16::PF | Cpu16::AF | Cpu16::ZF | Cpu16::SF | Cpu16::OF;

uint32_t maskOf(int size) {
    return size == 4 ? 0xffffffffu : size == 2 ? 0xffffu : 0xffu;
}
uint32_t signOf(int size) {
    return size == 4 ? 0x80000000u : size == 2 ? 0x8000u : 0x80u;
}
int32_t extended(uint32_t v, int size) {
    return size == 4 ? int32_t(v) : size == 2 ? int32_t(int16_t(v)) : int32_t(int8_t(v));
}
std::string hex(uint32_t v, int digits) {
    char text[16];
    std::snprintf(text, sizeof text, "%0*x", digits, v);
    return text;
}

} // namespace

Cpu16::Cpu16(uint32_t memorySize)
    : _memory(memorySize), _descriptors(kSelectors), _x87(std::make_unique<Coprocessor>()) {
    _nativeSelector = allocateSelectors();
    _natives.push_back({"return", nullptr});
    // With no memory behind it: a program that looks at a native's code faults.
    setDescriptor(_nativeSelector,
                  {.base = memorySize, .limit = 0xffff, .present = true, .code = true, .writable = false});
}

Cpu16::~Cpu16() = default;

// Memory.

uint16_t Cpu16::allocateSelectors(uint32_t count) {
    // One allocated is marked by a limit until it's given something to stand for.
    if (count == 1 && !_freed.empty()) {
        const uint16_t selector = _freed.back();
        _freed.pop_back();
        _descriptors[indexOf(selector)].limit = 1;
        return selector;
    }
    uint32_t run = 0;
    for (uint32_t i = kFirstFree; count && i < kSelectors; ++i) {
        const Descriptor &d = _descriptors[i];
        run = d.present || d.limit ? 0 : run + 1;
        if (run == count) {
            const uint32_t first = i + 1 - count;
            for (uint32_t k = first; k <= i; ++k)
                _descriptors[k].limit = 1;
            const auto selector = uint16_t((first - kLocalTable) << 3 | 7);
            std::erase_if(_freed, [&](uint16_t s) { return s >= selector && s < selector + count * 8; });
            return selector;
        }
    }
    return 0;
}

void Cpu16::setDescriptor(uint16_t selector, const Descriptor &descriptor) {
    if (!(selector & ~3))
        return;
    _descriptors[indexOf(selector)] = descriptor;
    if (_real) // the segment registers hold paragraphs, not selectors
        return;
    for (Segment &s : _segments)
        if ((s.selector & ~3) == (selector & ~3))
            s.d = descriptor;
}

void Cpu16::freeSelectors(uint16_t first, uint32_t count) {
    for (uint32_t i = 0; i < count && indexOf(first) + i < kSelectors; ++i) {
        const auto selector = uint16_t(first + i * 8);
        const Descriptor &d = descriptor(selector);
        if (indexOf(selector) >= kFirstFree && (d.present || d.limit))
            _freed.push_back(uint16_t(selector | 7));
        setDescriptor(selector, {});
        for (Segment &s : _segments)
            if ((s.selector & ~3) == (selector & ~3))
                s.selector = 0;
    }
}

const uint8_t *Cpu16::at(FarPointer address, uint32_t size) const {
    const Descriptor d = lookup(uint16_t(address >> 16));
    const uint32_t offset = address & 0xffff;
    const uint32_t linear = (d.base + offset) & _a20Mask;
    if (!d.present || !size || uint64_t(offset) + size > uint64_t(d.limit) + 1 ||
        uint64_t(linear) + size > _memory.size())
        return nullptr;
    return &_memory[linear];
}

uint8_t *Cpu16::at(FarPointer address, uint32_t size) {
    return const_cast<uint8_t *>(std::as_const(*this).at(address, size));
}

uint8_t Cpu16::read8(FarPointer a) const {
    const uint8_t *p = at(a, 1);
    return p ? *p : 0;
}
uint16_t Cpu16::read16(FarPointer a) const {
    const uint8_t *p = at(a, 2);
    return p ? uint16_t(p[0] | p[1] << 8) : 0;
}
uint32_t Cpu16::read32(FarPointer a) const {
    const uint8_t *p = at(a, 4);
    return p ? uint32_t(p[0] | p[1] << 8 | p[2] << 16) | uint32_t(p[3]) << 24 : 0;
}
void Cpu16::write8(FarPointer a, uint8_t v) {
    if (uint8_t *p = at(a, 1))
        *p = v;
}
void Cpu16::write16(FarPointer a, uint16_t v) {
    if (uint8_t *p = at(a, 2)) {
        p[0] = uint8_t(v);
        p[1] = uint8_t(v >> 8);
    }
}
void Cpu16::write32(FarPointer a, uint32_t v) {
    if (uint8_t *p = at(a, 4))
        for (int i = 0; i < 4; ++i)
            p[i] = uint8_t(v >> (8 * i));
}

std::string Cpu16::string(FarPointer address, size_t max) const {
    std::string text;
    for (; text.size() < max; ++address) {
        const uint8_t *p = at(address, 1);
        if (!p || !*p)
            break;
        text.push_back(char(*p));
        if ((address & 0xffff) == 0xffff)
            break;
    }
    return text;
}

// Faults.

void Cpu16::fault(const std::string &message) {
    throw Fault{message};
}

void Cpu16::exception(uint8_t vector, const std::string &message) {
    throw Fault{message, vector};
}

Cpu16::Descriptor Cpu16::lookup(uint16_t selector) const {
    if (_real)
        return {.base = uint32_t(selector) << 4, .limit = 0xffff, .present = true, .code = true, .writable = true};
    return descriptor(selector);
}

std::string Cpu16::where() const {
    return hex(_startSegment, 4) + ":" + hex(_start, 4);
}

uint8_t *Cpu16::access(int segment, uint32_t offset, uint32_t size, bool write) {
    return &_memory[linearOf(segment, offset, size, write)];
}

uint32_t Cpu16::linearOf(int segment, uint32_t offset, uint32_t size, bool write) const {
    const Segment &s = _segments[size_t(segment)];
    if (!s.d.present)
        fault("a null selector used");
    // With A20 off, an access that crosses 1 MB isn't brought round in its
    // middle: FFFF:000F's word is the only one, and no program does it.
    const uint32_t linear = (s.d.base + offset) & _a20Mask;
    if (uint64_t(offset) + size > uint64_t(s.d.limit) + 1 || uint64_t(linear) + size > _memory.size())
        fault("bad memory " + hex(s.selector, 4) + ":" + hex(offset, 4) + ", past " + hex(s.d.limit, 4));
    if (write && !s.d.writable)
        fault("a write to " + hex(s.selector, 4) + ":" + hex(offset, 4) + ", which can't be written");
    return linear;
}

// A word's bytes go to the device one by one, low first, as the bus
// carries them to an 8-bit card.
uint32_t Cpu16::load(int segment, uint32_t offset, int size) {
    const uint32_t linear = linearOf(segment, offset, uint32_t(size), false);
    uint32_t v = 0;
    for (int i = 0; i < size; ++i) {
        const uint32_t at = linear + uint32_t(i);
        v |= uint32_t(device(at) ? _deviceLoad(at - _deviceStart) : _memory[at]) << (8 * i);
    }
    return v;
}

void Cpu16::store(int segment, uint32_t offset, uint32_t value, int size) {
    const uint32_t linear = linearOf(segment, offset, uint32_t(size), true);
    for (int i = 0; i < size; ++i) {
        const uint32_t at = linear + uint32_t(i);
        if (device(at))
            _deviceStore(at - _deviceStart, uint8_t(value >> (8 * i)));
        else
            _memory[at] = uint8_t(value >> (8 * i));
    }
}

void Cpu16::setDeviceMemory(uint32_t start, uint32_t bytes, std::function<uint8_t(uint32_t)> load,
                            std::function<void(uint32_t, uint8_t)> store) {
    _deviceStart = start;
    _deviceBytes = bytes;
    _deviceLoad = std::move(load);
    _deviceStore = std::move(store);
}

uint32_t Cpu16::fetch(int size) {
    const uint32_t v = load(CS, ip, size);
    ip = (ip + uint32_t(size)) & 0xffff;
    return v;
}

uint32_t Cpu16::fetchSigned8(int size) {
    return uint32_t(extended(fetch(1), 1)) & maskOf(size);
}

// Registers.

uint32_t Cpu16::getReg(int r, int size) const {
    if (size == 1)
        return r < 4 ? reg[size_t(r)] & 0xff : reg[size_t(r - 4)] >> 8 & 0xff;
    return reg[size_t(r)] & maskOf(size);
}

void Cpu16::setReg(int r, uint32_t v, int size) {
    if (size == 1) {
        const int shift = r < 4 ? 0 : 8;
        uint32_t &whole = reg[size_t(r & 3)];
        whole = (whole & ~(0xffu << shift)) | (v & 0xff) << shift;
    } else if (size == 2) {
        set16(r, uint16_t(v));
    } else {
        reg[size_t(r)] = v;
    }
}

void Cpu16::push(uint32_t v, int size) {
    const auto sp = uint16_t(reg[SP] - uint32_t(size));
    store(SS, sp, v, size);
    set16(SP, sp);
}

uint32_t Cpu16::pop(int size) {
    const uint32_t v = load(SS, get16(SP), size);
    set16(SP, uint16_t(reg[SP] + uint32_t(size)));
    return v;
}

// With a 32-bit operand it takes 4 bytes, of which 2 are written.
void Cpu16::pushSegment(int s) {
    const auto sp = uint16_t(reg[SP] - uint32_t(_operandSize));
    store(SS, sp, segment(s), 2);
    set16(SP, sp);
}

void Cpu16::popSegment(int s) {
    loadSegment(s, uint16_t(load(SS, get16(SP), 2)));
    set16(SP, uint16_t(reg[SP] + uint32_t(_operandSize)));
}

void Cpu16::loadSegment(int s, uint16_t selector) {
    if (_real) {
        _segments[size_t(s)] = {selector, lookup(selector)};
        if (s == SS)
            _heldAt = _executed;
        return;
    }
    if (s == SS)
        _heldAt = _executed;
    if (!(selector & ~3)) {
        if (s == SS || s == CS)
            fault("a null selector loaded for the stack or code");
        _segments[size_t(s)] = {selector, {}};
        return;
    }
    const Descriptor &d = descriptor(selector);
    if (!d.present)
        fault("selector " + hex(selector, 4) + " loaded, which stands for nothing");
    if ((s == SS && !d.writable) || (s == CS && !d.code))
        fault("selector " + hex(selector, 4) + " loaded for what it can't be used for");
    _segments[size_t(s)] = {selector, d};
}

bool Cpu16::setSegment(int s, uint16_t selector) {
    try {
        loadSegment(s, selector);
    } catch (const Fault &) {
        return false;
    }
    return true;
}

// Operands.

void Cpu16::decodeModrm() {
    _modrm = uint8_t(fetch(1));
    const int mod = _modrm >> 6;
    const int rm = _modrm & 7;
    _regField = _modrm >> 3 & 7;
    _rm = {};
    if (mod == 3) {
        _rm.reg = rm;
        return;
    }
    _rm.memory = true;
    uint32_t offset = 0;
    bool stack = false; // by BP or SP: in the stack's segment
    if (_addressSize == 2) {
        static constexpr std::array<std::array<int, 2>, 8> kParts = {
            {{BX, SI}, {BX, DI}, {BP, SI}, {BP, DI}, {SI, -1}, {DI, -1}, {BP, -1}, {BX, -1}}};
        if (mod == 0 && rm == 6) {
            offset = fetch(2);
        } else {
            const std::array<int, 2> &parts = kParts[size_t(rm)];
            offset = get16(parts[0]) + (parts[1] >= 0 ? get16(parts[1]) : 0u);
            stack = parts[0] == BP;
            offset += mod == 1 ? fetchSigned8(4) : mod == 2 ? fetch(2) : 0;
        }
        offset &= 0xffff;
    } else {
        int base = rm;
        if (rm == 4) {
            const uint32_t sib = fetch(1);
            const auto index = int(sib >> 3 & 7);
            base = int(sib & 7);
            if (index != 4)
                offset = reg[size_t(index)] << (sib >> 6);
        }
        if (mod == 0 && base == 5) {
            offset += fetch(4);
        } else {
            offset += reg[size_t(base)];
            stack = base == BP || base == SP;
            offset += mod == 1 ? fetchSigned8(4) : mod == 2 ? fetch(4) : 0;
        }
    }
    _rm.offset = offset;
    _rm.segment = _override >= 0 ? _override : stack ? SS : DS;
}

void Cpu16::storeRm(uint32_t v, int size) {
    if (_rm.memory)
        store(_rm.segment, _rm.offset, v, size);
    else
        setReg(_rm.reg, v, size);
}

// Of an operand of two parts, which comes round at 64 KB between them.
uint32_t Cpu16::secondOffset() const {
    const uint32_t next = _rm.offset + uint32_t(_operandSize);
    return _addressSize == 2 ? next & 0xffff : next;
}

void Cpu16::needMemory() const {
    if (!_rm.memory)
        exception(6, "an invalid instruction");
}

// Arithmetic.

void Cpu16::setResultFlags(uint32_t r, int size) {
    setFlag(ZF, !(r & maskOf(size)));
    setFlag(SF, r & signOf(size));
    setFlag(PF, !(std::popcount(r & 0xff) & 1));
}

// What a program may change of FLAGS. IF is one, where hardware would only
// ignore it: CLI, PUSHF and POPF then go together as programs expect.
void Cpu16::setFlagsRegister(uint32_t v, int size) {
    // In real mode IOPL is the program's too: a 386 is told from a 286 so.
    const uint32_t changes = (kResultFlags | TF | IF | DF | NT | AC | (_real ? 0x3000u : 0)) & maskOf(size);
    flags = (flags & ~changes) | (v & changes) | 2;
}

// ADD, OR, ADC, SBB, AND, SUB, XOR, CMP.
uint32_t Cpu16::alu(int op, uint32_t a, uint32_t b, int size) {
    const uint32_t mask = maskOf(size);
    const uint32_t sign = signOf(size);
    a &= mask;
    b &= mask;
    const uint32_t carry = (op == 2 || op == 3) && flag(CF) ? 1 : 0;
    uint32_t r = 0;
    switch (op) {
    case 0:
    case 2: {
        const uint64_t sum = uint64_t(a) + b + carry;
        r = uint32_t(sum) & mask;
        setFlag(CF, sum > mask);
        setFlag(OF, (a ^ r) & (b ^ r) & sign);
        setFlag(AF, (a ^ b ^ r) & 0x10);
        break;
    }
    case 3:
    case 5:
    case 7:
        r = (a - b - carry) & mask;
        setFlag(CF, uint64_t(b) + carry > a);
        setFlag(OF, (a ^ b) & (a ^ r) & sign);
        setFlag(AF, (a ^ b ^ r) & 0x10);
        break;
    default:
        r = op == 1 ? a | b : op == 4 ? a & b : a ^ b;
        setFlag(CF | OF | AF, false);
        break;
    }
    setResultFlags(r, size);
    return r;
}

uint32_t Cpu16::incDec(uint32_t v, int change, int size) {
    const bool carry = flag(CF);
    const uint32_t r = alu(change > 0 ? 0 : 5, v, 1, size);
    setFlag(CF, carry);
    return r;
}

// ROL, ROR, RCL, RCR, SHL, SHR, SHL again, SAR.
uint32_t Cpu16::shift(int op, uint32_t v, uint32_t count, int size) {
    const auto bits = uint32_t(size * 8);
    const uint32_t mask = maskOf(size);
    const uint32_t sign = signOf(size);
    v &= mask;
    count &= 31;
    if (!count)
        return v;
    uint32_t r = v;
    switch (op) {
    case 0:
    case 1: {
        const uint32_t n = count % bits;
        if (n)
            r = (op == 0 ? v << n | v >> (bits - n) : v >> n | v << (bits - n)) & mask;
        setFlag(CF, op == 0 ? r & 1 : r & sign);
        setFlag(OF, op == 0 ? ((r & sign) != 0) != ((r & 1) != 0) : ((r ^ r << 1) & sign) != 0);
        return r;
    }
    case 2:
    case 3:
        for (uint32_t n = count % (bits + 1); n; --n) {
            const uint32_t in = flag(CF) ? 1 : 0;
            if (op == 2) {
                setFlag(CF, r & sign);
                r = (r << 1 | in) & mask;
            } else {
                setFlag(CF, r & 1);
                r = r >> 1 | (in ? sign : 0);
            }
        }
        setFlag(OF, op == 2 ? ((r & sign) != 0) != flag(CF) : ((r ^ r << 1) & sign) != 0);
        return r;
    case 5:
        r = uint32_t(uint64_t(v) >> count);
        setFlag(CF, uint64_t(v) >> (count - 1) & 1);
        setFlag(OF, count == 1 && v & sign);
        break;
    case 7: {
        const auto wide = int64_t(extended(v, size));
        r = uint32_t(wide >> count) & mask;
        setFlag(CF, wide >> (count - 1) & 1);
        setFlag(OF, false);
        break;
    }
    default: {
        const uint64_t wide = uint64_t(v) << count;
        r = uint32_t(wide) & mask;
        setFlag(CF, wide >> bits & 1);
        setFlag(OF, ((r & sign) != 0) != flag(CF));
        break;
    }
    }
    setFlag(AF, false);
    setResultFlags(r, size);
    return r;
}

// SHLD, SHRD. A count past a word's 16 bits isn't defined; what the
// processors do is go on into the second word again.
uint32_t Cpu16::doubleShift(bool left, uint32_t v, uint32_t in, uint32_t count, int size) {
    const uint32_t bits = uint32_t(size) * 8;
    const uint32_t mask = maskOf(size);
    v &= mask;
    in &= mask;
    count &= 31;
    if (!count)
        return v;
    uint32_t r = 0;
    if (left) {
        const uint64_t wide = size == 4 ? uint64_t(v) << 32 | in : uint64_t(v) << 32 | uint64_t(in) << 16 | v;
        const uint32_t top = size == 4 ? 64 : 48;
        r = uint32_t(wide >> (top - bits - count)) & mask;
        setFlag(CF, wide >> (top - count) & 1);
    } else {
        const uint64_t wide = size == 4 ? uint64_t(in) << 32 | v : uint64_t(v) << 32 | uint64_t(in) << 16 | v;
        r = uint32_t(wide >> count) & mask;
        setFlag(CF, wide >> (count - 1) & 1);
    }
    setFlag(OF, (r ^ v) & signOf(size));
    setFlag(AF, false);
    setResultFlags(r, size);
    return r;
}

uint32_t Cpu16::signedMultiply(uint32_t a, uint32_t b, int size) {
    const int64_t product = int64_t(extended(a, size)) * extended(b, size);
    const uint32_t r = uint32_t(uint64_t(product)) & maskOf(size);
    setFlag(CF | OF, product != extended(r, size));
    return r;
}

bool Cpu16::condition(int cc) const {
    bool met = false;
    switch (cc >> 1) {
    case 0:
        met = flag(OF);
        break;
    case 1:
        met = flag(CF);
        break;
    case 2:
        met = flag(ZF);
        break;
    case 3:
        met = flag(CF | ZF);
        break;
    case 4:
        met = flag(SF);
        break;
    case 5:
        met = flag(PF);
        break;
    case 6:
        met = flag(SF) != flag(OF);
        break;
    default:
        met = flag(ZF) || flag(SF) != flag(OF);
        break;
    }
    return met != bool(cc & 1);
}

// TEST, TEST again, NOT, NEG, MUL, IMUL, DIV, IDIV.
void Cpu16::group3(int size) {
    const uint32_t v = loadRm(size);
    const uint32_t mask = maskOf(size);
    const int bits = size * 8;
    // The accumulator and what's above it, as one number: AX, DX:AX or EDX:EAX.
    const auto accumulator = [&] {
        return size == 1 ? uint64_t(get16(AX)) : uint64_t(getReg(DX, size)) << bits | getReg(AX, size);
    };
    const auto setHalves = [&](uint32_t low, uint32_t high) {
        setReg(AX, low, size);
        setReg(size == 1 ? 4 : DX, high, size); // AH's number is 4
    };
    switch (_regField) {
    case 0:
    case 1:
        alu(4, v, fetch(size), size);
        return;
    case 2:
        storeRm(~v, size);
        return;
    case 3:
        storeRm(alu(5, 0, v, size), size);
        return;
    case 4: {
        const uint64_t product = uint64_t(getReg(AX, size)) * v;
        const auto high = uint32_t(product >> bits) & mask;
        setHalves(uint32_t(product), high);
        setFlag(CF | OF, high != 0);
        return;
    }
    case 5: {
        const int64_t product = int64_t(extended(getReg(AX, size), size)) * extended(v, size);
        setHalves(uint32_t(uint64_t(product)), uint32_t(uint64_t(product) >> bits));
        setFlag(CF | OF, product != extended(uint32_t(uint64_t(product)), size));
        return;
    }
    case 6: {
        const uint64_t n = accumulator();
        if (!v || n / v > mask)
            exception(0, "a division by zero, or whose result is too large");
        setHalves(uint32_t(n / v), uint32_t(n % v));
        return;
    }
    default: {
        const uint64_t n = accumulator();
        const int64_t dividend = size == 1 ? int16_t(n) : size == 2 ? int32_t(uint32_t(n)) : int64_t(n);
        const int64_t divisor = extended(v, size);
        if (!divisor || (dividend == INT64_MIN && divisor == -1))
            exception(0, "a division by zero, or whose result is too large");
        const int64_t q = dividend / divisor;
        if (q != extended(uint32_t(uint64_t(q)) & mask, size))
            exception(0, "a division by zero, or whose result is too large");
        setHalves(uint32_t(uint64_t(q)), uint32_t(uint64_t(dividend % divisor)));
        return;
    }
    }
}

// DAA, DAS, AAA, AAS.
void Cpu16::decimal(uint8_t op) {
    uint32_t al = getReg(AX, 1);
    const bool lowPast = (al & 15) > 9 || flag(AF);
    if (op == 0x27 || op == 0x2f) {
        const bool highPast = al > 0x99 || flag(CF);
        const uint32_t change = (lowPast ? 6 : 0) + (highPast ? 0x60 : 0);
        // Taking 6 from less than 6 borrows by itself.
        const bool borrowed = op == 0x2f && lowPast && al < 6;
        al = (op == 0x27 ? al + change : al - change) & 0xff;
        setReg(AX, al, 1);
        setFlag(CF, highPast || borrowed);
        setFlag(AF, lowPast);
        setResultFlags(al, 1);
        return;
    }
    if (lowPast)
        set16(AX, uint16_t(op == 0x37 ? get16(AX) + 0x106 : get16(AX) - 0x106));
    setFlag(CF | AF, lowPast);
    setReg(AX, getReg(AX, 1) & 15, 1);
}

// BT, BTS, BTR, BTC. A bit from a register reaches past the operand.
void Cpu16::bitTest(int op, uint32_t bit, int size, bool fromRegister) {
    const int bits = size * 8;
    if (_rm.memory && fromRegister) {
        const int32_t words = extended(bit, size) >> (size == 2 ? 4 : 5);
        _rm.offset += uint32_t(words * size);
        if (_addressSize == 2)
            _rm.offset &= 0xffff;
    }
    const uint32_t v = loadRm(size);
    const uint32_t one = 1u << (bit & uint32_t(bits - 1));
    setFlag(CF, v & one);
    if (op)
        storeRm(op == 1 ? v | one : op == 2 ? v & ~one : v ^ one, size);
}

// Control.

// To an offset in CS: past 64 KB it comes round again, but for a 32-bit jump.
void Cpu16::jump(uint32_t to) {
    if (_operandSize == 2)
        to &= 0xffff;
    if (to > _segments[CS].d.limit)
        fault("a jump to " + hex(segment(CS), 4) + ":" + hex(to, 4) + ", past the segment's end");
    ip = to;
}

void Cpu16::farJump(uint16_t selector, uint32_t offset) {
    loadSegment(CS, selector);
    jump(offset);
}

void Cpu16::farCall(uint16_t selector, uint32_t offset) {
    const Descriptor d = lookup(selector);
    if ((!_real && !(selector & ~3)) || !d.present || !d.code)
        fault("a call to " + hex(selector, 4) + ":" + hex(offset, 4) + ", which isn't code");
    push(segment(CS), _operandSize);
    push(ip, _operandSize);
    farJump(selector, offset);
}

void Cpu16::farReturn(uint32_t extra) {
    const uint32_t offset = pop(_operandSize);
    farJump(uint16_t(pop(_operandSize)), offset);
    set16(SP, uint16_t(reg[SP] + extra));
}

void Cpu16::interruptBy(uint8_t number) {
    enterInterrupt(number);
    endIfAborted();
}

// In real mode as Intel's SDM vol. 3, 20.1.4, has it: FLAGS, CS and IP on
// the stack, IF, TF and AC cleared, CS:IP from the vector table at 0.
void Cpu16::enterInterrupt(uint8_t vector) {
    if (interrupt && interrupt(*this, vector))
        return;
    if (!_real)
        fault("interrupt " + hex(vector, 2) + ", which nobody answers");
    const uint32_t entry = uint32_t(vector) * 4;
    const auto offset = uint16_t(_memory[entry] | _memory[entry + 1] << 8);
    const auto segment = uint16_t(_memory[entry + 2] | _memory[entry + 3] << 8);
    push(flags & 0xffff, 2);
    push(this->segment(CS), 2);
    push(ip, 2);
    flags &= ~(IF | TF | AC);
    loadSegment(CS, segment);
    ip = offset;
}

// INC, DEC, and CALL, CALL FAR, JMP, JMP FAR, PUSH.
void Cpu16::group5() {
    const int size = _operandSize;
    switch (_regField) {
    case 0:
    case 1:
        storeRm(incDec(loadRm(size), _regField ? -1 : 1, size), size);
        return;
    case 2: {
        const uint32_t to = loadRm(size);
        push(ip, size);
        jump(to);
        return;
    }
    case 4:
        jump(loadRm(size));
        return;
    case 3:
    case 5: {
        needMemory();
        const uint32_t offset = loadRm(size);
        const auto selector = uint16_t(load(_rm.segment, secondOffset(), 2));
        _regField == 3 ? farCall(selector, offset) : farJump(selector, offset);
        return;
    }
    case 6:
        push(loadRm(size), size);
        return;
    default:
        exception(6, "an invalid instruction");
    }
}

void Cpu16::enter() {
    const uint32_t room = fetch(2);
    const uint32_t level = fetch(1) & 31;
    const int size = _operandSize;
    push(reg[BP], size);
    const uint32_t frame = size == 4 ? reg[SP] : get16(SP);
    uint16_t bp = get16(BP);
    for (uint32_t i = 1; i < level; ++i) {
        bp = uint16_t(bp - size);
        push(load(SS, bp, size), size);
    }
    if (level)
        push(frame, size);
    setReg(BP, frame, size);
    set16(SP, uint16_t(reg[SP] - room));
}

// LES, LDS, LSS, LFS, LGS.
void Cpu16::loadFar(int segment) {
    decodeModrm();
    needMemory();
    const uint32_t offset = loadRm(_operandSize);
    loadSegment(segment, uint16_t(load(_rm.segment, secondOffset(), 2)));
    setReg(_regField, offset, _operandSize);
}

void Cpu16::stringStep(uint8_t op, int size) {
    const auto index = [&](int r) { return getReg(r, _addressSize); };
    const auto advance = [&](int r) {
        setReg(r, index(r) + (flag(DF) ? uint32_t(-size) : uint32_t(size)), _addressSize);
    };
    switch (op & 0xfe) {
    case 0x6c: // INS
        if (!portIn)
            fault("a read of port " + hex(get16(DX), 4));
        store(ES, index(DI), portIn(*this, get16(DX), size), size);
        advance(DI);
        return;
    case 0x6e: // OUTS
        if (!portOut)
            fault("a write to port " + hex(get16(DX), 4));
        portOut(*this, get16(DX), load(stringSegment(), index(SI), size), size);
        advance(SI);
        return;
    case 0xa4: // MOVS
        store(ES, index(DI), load(stringSegment(), index(SI), size), size);
        advance(SI);
        advance(DI);
        return;
    case 0xa6: { // CMPS
        const uint32_t v = load(stringSegment(), index(SI), size);
        alu(7, v, load(ES, index(DI), size), size);
        advance(SI);
        advance(DI);
        return;
    }
    case 0xaa: // STOS
        store(ES, index(DI), getReg(AX, size), size);
        advance(DI);
        return;
    case 0xac: // LODS
        setReg(AX, load(stringSegment(), index(SI), size), size);
        advance(SI);
        return;
    default: // SCAS
        alu(7, getReg(AX, size), load(ES, index(DI), size), size);
        advance(DI);
        return;
    }
}

void Cpu16::stringOp(uint8_t op) {
    const int size = op & 1 ? _operandSize : 1;
    if (!_repeat) {
        stringStep(op, size);
        return;
    }
    const bool compares = (op & 0xfe) == 0xa6 || (op & 0xfe) == 0xae;
    while (getReg(CX, _addressSize)) {
        stringStep(op, size);
        setReg(CX, getReg(CX, _addressSize) - 1, _addressSize);
        if (compares && flag(ZF) != (_repeat == 0xf3))
            break;
    }
}

void Cpu16::x87(uint8_t op) {
    decodeModrm();
    if (!_rm.memory) {
        // FCMOV and FCOMI came with the Pentium Pro.
        if (((op == 0xda || op == 0xdb) && _modrm != 0xe9 && !(op == 0xdb && _regField == 4)) ||
            (op == 0xdf && _regField >= 5))
            fault("an invalid x87 instruction");
        uint16_t ax = get16(AX);
        if (Error e = _x87->run(op, _modrm, ax))
            fault(e.message);
        set16(AX, ax);
        return;
    }
    const Coprocessor::Access a = Coprocessor::access(op, _regField, _operandSize);
    if (!a.size)
        fault("an invalid x87 instruction");
    if (Error e = _x87->runOnMemory(op, _regField, _operandSize, access(_rm.segment, _rm.offset, a.size, a.writes)))
        fault(e.message);
}

// The instructions after a 0x0f byte.
void Cpu16::twoByte() {
    const auto op = uint8_t(fetch(1));
    const int size = _operandSize;
    if (op >= 0x80 && op < 0x90) { // Jcc
        const uint32_t by = fetch(size);
        if (condition(op & 15))
            jump(ip + by);
        return;
    }
    if (op >= 0x90 && op < 0xa0) { // SETcc
        decodeModrm();
        storeRm(condition(op & 15) ? 1 : 0, 1);
        return;
    }
    if (op >= 0xc8) { // BSWAP
        if (op >= 0xd0)
            exception(6, "an instruction that isn't known, 0f " + hex(op, 2));
        uint32_t &r = reg[op & 7];
        if (size == 2) // not defined; what processors do
            r &= 0xffff0000u;
        else
            r = r << 24 | (r & 0xff00) << 8 | (r >> 8 & 0xff00) | r >> 24;
        return;
    }
    switch (op) {
    case 0x00: { // VERR, VERW
        if (_real)
            exception(6, "a protected mode instruction in real mode");
        decodeModrm();
        const auto selector = uint16_t(loadRm(2));
        const Descriptor &d = descriptor(selector);
        if (_regField != 4 && _regField != 5)
            fault("an instruction for the system alone");
        setFlag(ZF, selector & ~3 && d.present && (_regField == 4 || d.writable));
        return;
    }
    case 0x01: // SMSW: protected mode, with a coprocessor
        decodeModrm();
        if (_regField != 4)
            fault("an instruction for the system alone");
        storeRm(_real ? 0x32 : 0x33, 2);
        return;
    case 0x02:   // LAR
    case 0x03: { // LSL
        if (_real)
            exception(6, "a protected mode instruction in real mode");
        decodeModrm();
        const auto selector = uint16_t(loadRm(2));
        const Descriptor &d = descriptor(selector);
        setFlag(ZF, selector & ~3 && d.present);
        if (!flag(ZF))
            return;
        // The rights: present, for programs, code or data that's been used, what may be done.
        const uint32_t rights = 0xf100u | (d.code ? 0xa00u : 0) | (d.writable ? 0x200u : 0);
        setReg(_regField, op == 0x02 ? rights : d.limit, size);
        return;
    }
    case 0xa0:
        pushSegment(FS);
        return;
    case 0xa1:
    case 0xa9:
        popSegment(op == 0xa1 ? FS : GS);
        return;
    case 0xa8:
        pushSegment(GS);
        return;
    case 0xa3:
    case 0xab:
    case 0xb3:
    case 0xbb:
        decodeModrm();
        bitTest(op >> 3 & 3, getReg(_regField, size), size, true);
        return;
    case 0xba:
        decodeModrm();
        if (_regField < 4)
            exception(6, "an invalid instruction");
        bitTest(_regField & 3, fetch(1), size, false);
        return;
    case 0xa4:
    case 0xa5:
    case 0xac:
    case 0xad: {
        decodeModrm();
        const uint32_t count = op & 1 ? getReg(CX, 1) : fetch(1);
        storeRm(doubleShift(op < 0xa8, loadRm(size), getReg(_regField, size), count, size), size);
        return;
    }
    case 0xaf:
        decodeModrm();
        setReg(_regField, signedMultiply(getReg(_regField, size), loadRm(size), size), size);
        return;
    case 0xb0:
    case 0xb1: { // CMPXCHG
        decodeModrm();
        const int width = op & 1 ? size : 1;
        const uint32_t v = loadRm(width);
        alu(7, getReg(AX, width), v, width);
        // Memory is written either way.
        storeRm(flag(ZF) ? getReg(_regField, width) : v, width);
        if (!flag(ZF))
            setReg(AX, v, width);
        return;
    }
    case 0xb2:
        loadFar(SS);
        return;
    case 0xb4:
        loadFar(FS);
        return;
    case 0xb5:
        loadFar(GS);
        return;
    case 0xb6:
    case 0xb7:
        decodeModrm();
        setReg(_regField, loadRm(op & 1 ? 2 : 1), size);
        return;
    case 0xbe:
    case 0xbf: {
        decodeModrm();
        const int from = op & 1 ? 2 : 1;
        setReg(_regField, uint32_t(extended(loadRm(from), from)), size);
        return;
    }
    case 0xbc:
    case 0xbd: { // BSF, BSR
        decodeModrm();
        const uint32_t v = loadRm(size);
        setFlag(ZF, !v);
        if (v)
            setReg(_regField, uint32_t(op & 1 ? 31 - std::countl_zero(v) : std::countr_zero(v)), size);
        return;
    }
    case 0xc0:
    case 0xc1: { // XADD
        decodeModrm();
        const int width = op & 1 ? size : 1;
        const uint32_t v = loadRm(width);
        const uint32_t sum = alu(0, v, getReg(_regField, width), width);
        setReg(_regField, v, width);
        storeRm(sum, width);
        return;
    }
    default:
        exception(6, "an instruction that isn't known, 0f " + hex(op, 2));
    }
}

void Cpu16::execute() {
    _operandSize = 2;
    _addressSize = 2;
    _override = -1;
    _repeat = 0;
    uint8_t op = 0;
    for (int length = 0;; ++length) {
        if (length == 15)
            fault("an instruction of nothing but prefixes");
        op = uint8_t(fetch(1));
        if (op == 0x26 || op == 0x2e || op == 0x36 || op == 0x3e)
            _override = op >> 3 & 3;
        else if (op == 0x64 || op == 0x65)
            _override = op == 0x64 ? FS : GS;
        else if (op == 0x66)
            _operandSize = 4;
        else if (op == 0x67)
            _addressSize = 4;
        else if (op == 0xf2 || op == 0xf3)
            _repeat = op;
        else if (op != 0xf0) // LOCK
            break;
    }
    const int size = op & 1 ? _operandSize : 1; // for the opcodes that come in pairs

    if (op < 0x40 && (op & 7) < 6) { // the eight ALU operations, in six forms
        const int operation = op >> 3;
        const int form = op & 7;
        if (form >= 4) {
            const uint32_t r = alu(operation, getReg(AX, size), fetch(size), size);
            if (operation != 7)
                setReg(AX, r, size);
            return;
        }
        decodeModrm();
        const uint32_t rm = loadRm(size);
        const uint32_t r = getReg(_regField, size);
        const uint32_t result = form < 2 ? alu(operation, rm, r, size) : alu(operation, r, rm, size);
        if (operation == 7)
            return;
        if (form < 2)
            storeRm(result, size);
        else
            setReg(_regField, result, size);
        return;
    }
    if (op >= 0x40 && op < 0x60) { // INC, DEC, PUSH, POP a register
        const int r = op & 7;
        if (op < 0x50)
            setReg(r, incDec(getReg(r, _operandSize), op < 0x48 ? 1 : -1, _operandSize), _operandSize);
        else if (op < 0x58)
            push(getReg(r, _operandSize), _operandSize);
        else
            setReg(r, pop(_operandSize), _operandSize);
        return;
    }
    if (op >= 0x70 && op < 0x80) {
        const uint32_t by = fetchSigned8(4);
        if (condition(op & 15))
            jump(ip + by);
        return;
    }
    if (op >= 0xb0 && op < 0xc0) {
        const int width = op < 0xb8 ? 1 : _operandSize;
        setReg(op & 7, fetch(width), width);
        return;
    }
    if (op >= 0xd8 && op < 0xe0) {
        x87(op);
        return;
    }

    switch (op) {
    case 0x06:
    case 0x0e:
    case 0x16:
    case 0x1e:
        pushSegment(op >> 3);
        return;
    case 0x07:
    case 0x17:
    case 0x1f:
        popSegment(op >> 3);
        return;
    case 0x0f:
        twoByte();
        return;
    case 0x27:
    case 0x2f:
    case 0x37:
    case 0x3f:
        decimal(op);
        return;
    case 0x60: {
        const uint32_t sp = reg[SP];
        for (int r = 0; r < 8; ++r)
            push(r == SP ? sp : reg[size_t(r)], _operandSize);
        return;
    }
    case 0x61:
        for (int r = 7; r >= 0; --r) {
            const uint32_t v = pop(_operandSize);
            if (r != SP)
                setReg(r, v, _operandSize);
        }
        return;
    case 0x62: { // BOUND
        decodeModrm();
        needMemory();
        const int32_t v = extended(getReg(_regField, _operandSize), _operandSize);
        if (v < extended(loadRm(_operandSize), _operandSize) ||
            v > extended(load(_rm.segment, secondOffset(), _operandSize), _operandSize))
            exception(5, "an index out of its bounds");
        return;
    }
    case 0x68:
        push(fetch(_operandSize), _operandSize);
        return;
    case 0x6a:
        push(fetchSigned8(_operandSize), _operandSize);
        return;
    case 0x69:
    case 0x6b: {
        decodeModrm();
        const uint32_t v = loadRm(_operandSize);
        const uint32_t by = op == 0x69 ? fetch(_operandSize) : fetchSigned8(_operandSize);
        setReg(_regField, signedMultiply(v, by, _operandSize), _operandSize);
        return;
    }
    case 0x80:
    case 0x81:
    case 0x82:
    case 0x83: {
        decodeModrm();
        const uint32_t by = op == 0x81 ? fetch(size) : fetchSigned8(size);
        const uint32_t r = alu(_regField, loadRm(size), by, size);
        if (_regField != 7)
            storeRm(r, size);
        return;
    }
    case 0x84:
    case 0x85:
        decodeModrm();
        alu(4, loadRm(size), getReg(_regField, size), size);
        return;
    case 0x86:
    case 0x87: {
        decodeModrm();
        const uint32_t v = loadRm(size);
        storeRm(getReg(_regField, size), size);
        setReg(_regField, v, size);
        return;
    }
    case 0x88:
    case 0x89:
        decodeModrm();
        storeRm(getReg(_regField, size), size);
        return;
    case 0x8a:
    case 0x8b:
        decodeModrm();
        setReg(_regField, loadRm(size), size);
        return;
    case 0x8c: // a register takes the selector whole, memory a word
        decodeModrm();
        if (_regField > GS)
            exception(6, "an invalid instruction");
        storeRm(segment(_regField), _rm.memory ? 2 : _operandSize);
        return;
    case 0x8e:
        decodeModrm();
        if (_regField > GS || _regField == CS)
            exception(6, "an invalid instruction");
        loadSegment(_regField, uint16_t(loadRm(2)));
        return;
    case 0x8d:
        decodeModrm();
        needMemory();
        setReg(_regField, _rm.offset, _operandSize);
        return;
    case 0x8f: {
        // An address by ESP is as it is once popped.
        const uint32_t v = pop(_operandSize);
        decodeModrm();
        storeRm(v, _operandSize);
        return;
    }
    case 0x90:
    case 0x91:
    case 0x92:
    case 0x93:
    case 0x94:
    case 0x95:
    case 0x96:
    case 0x97: {
        const uint32_t v = getReg(AX, _operandSize);
        setReg(AX, getReg(op & 7, _operandSize), _operandSize);
        setReg(op & 7, v, _operandSize);
        return;
    }
    case 0x98:
        setReg(AX, uint32_t(extended(reg[AX], _operandSize / 2)), _operandSize);
        return;
    case 0x99:
        setReg(DX, reg[AX] & signOf(_operandSize) ? 0xffffffffu : 0, _operandSize);
        return;
    case 0x9a: {
        const uint32_t offset = fetch(_operandSize);
        farCall(uint16_t(fetch(2)), offset);
        return;
    }
    case 0x9b: // WAIT
        return;
    case 0x9c:
        push(flags, _operandSize);
        return;
    case 0x9d:
        setFlagsRegister(pop(_operandSize), _operandSize);
        return;
    case 0x9e: // SAHF, LAHF
        flags = (flags & ~0xd5u) | (reg[AX] >> 8 & 0xd5);
        return;
    case 0x9f:
        setReg(4, flags, 1);
        return;
    case 0xa0:
    case 0xa1:
        setReg(AX, load(stringSegment(), fetch(_addressSize), size), size);
        return;
    case 0xa2:
    case 0xa3:
        store(stringSegment(), fetch(_addressSize), getReg(AX, size), size);
        return;
    case 0xa8:
    case 0xa9:
        alu(4, getReg(AX, size), fetch(size), size);
        return;
    case 0xa4:
    case 0xa5:
    case 0xa6:
    case 0xa7:
    case 0xaa:
    case 0xab:
    case 0xac:
    case 0xad:
    case 0xae:
    case 0xaf:
        stringOp(op);
        return;
    case 0xc0:
    case 0xc1:
    case 0xd0:
    case 0xd1:
    case 0xd2:
    case 0xd3: {
        decodeModrm();
        const uint32_t count = op < 0xd0 ? fetch(1) : op < 0xd2 ? 1 : getReg(CX, 1);
        storeRm(shift(_regField, loadRm(size), count, size), size);
        return;
    }
    case 0xc2:
    case 0xc3: {
        const uint32_t extra = op == 0xc2 ? fetch(2) : 0;
        jump(pop(_operandSize));
        set16(SP, uint16_t(reg[SP] + extra));
        return;
    }
    case 0xc4:
        loadFar(ES);
        return;
    case 0xc5:
        loadFar(DS);
        return;
    case 0xc6:
    case 0xc7: {
        decodeModrm();
        if (_regField)
            exception(6, "an invalid instruction");
        storeRm(fetch(size), size);
        return;
    }
    case 0xc8:
        enter();
        return;
    case 0xc9: {
        set16(SP, get16(BP));
        setReg(BP, pop(_operandSize), _operandSize);
        return;
    }
    case 0xca:
        farReturn(fetch(2));
        return;
    case 0xcb:
        farReturn(0);
        return;
    case 0xcc:
        interruptBy(3);
        return;
    case 0xcd:
        interruptBy(uint8_t(fetch(1)));
        return;
    case 0xce:
        if (flag(OF))
            interruptBy(4);
        return;
    case 0xcf:
        farReturn(0);
        setFlagsRegister(pop(_operandSize), _operandSize);
        return;
    case 0xd4: { // AAM
        const uint32_t base = fetch(1);
        if (!base)
            exception(0, "a division by zero, or whose result is too large");
        const uint32_t al = getReg(AX, 1);
        set16(AX, uint16_t(al / base << 8 | al % base));
        setFlag(CF | OF | AF, false);
        setResultFlags(al % base, 1);
        return;
    }
    case 0xd5: { // AAD
        const uint32_t base = fetch(1);
        const uint32_t v = (getReg(AX, 1) + getReg(4, 1) * base) & 0xff;
        set16(AX, uint16_t(v));
        setFlag(CF | OF | AF, false);
        setResultFlags(v, 1);
        return;
    }
    case 0xd6: // SALC, which Intel's manual leaves out
        setReg(AX, flag(CF) ? 0xff : 0, 1);
        return;
    case 0xd7: { // XLAT
        const uint32_t offset = (getReg(BX, _addressSize) + getReg(AX, 1)) & maskOf(_addressSize);
        setReg(AX, load(stringSegment(), offset, 1), 1);
        return;
    }
    case 0xe0:
    case 0xe1:
    case 0xe2:
    case 0xe3: { // LOOPNE, LOOPE, LOOP, JCXZ
        const uint32_t by = fetchSigned8(4);
        bool jumps = false;
        if (op == 0xe3) {
            jumps = !getReg(CX, _addressSize);
        } else {
            setReg(CX, getReg(CX, _addressSize) - 1, _addressSize);
            jumps = getReg(CX, _addressSize) && (op == 0xe2 || flag(ZF) == (op == 0xe1));
        }
        if (jumps)
            jump(ip + by);
        return;
    }
    case 0xe4:
    case 0xe5:
    case 0xec:
    case 0xed: {
        const auto port = uint16_t(op < 0xe8 ? fetch(1) : reg[DX]);
        if (!portIn)
            fault("a read of port " + hex(port, 4));
        setReg(AX, portIn(*this, port, size), size);
        return;
    }
    case 0xe6:
    case 0xe7:
    case 0xee:
    case 0xef: {
        const auto port = uint16_t(op < 0xe8 ? fetch(1) : reg[DX]);
        if (!portOut)
            fault("a write to port " + hex(port, 4));
        portOut(*this, port, getReg(AX, size), size);
        return;
    }
    case 0xe8: {
        const uint32_t by = fetch(_operandSize);
        push(ip, _operandSize);
        jump(ip + by);
        return;
    }
    case 0xe9: {
        const uint32_t by = fetch(_operandSize);
        jump(ip + by);
        return;
    }
    case 0xea: {
        const uint32_t offset = fetch(_operandSize);
        farJump(uint16_t(fetch(2)), offset);
        return;
    }
    case 0xeb: {
        const uint32_t by = fetchSigned8(4);
        jump(ip + by);
        return;
    }
    case 0xf5:
        setFlag(CF, !flag(CF));
        return;
    case 0xf6:
    case 0xf7:
        decodeModrm();
        group3(size);
        return;
    case 0xf8:
    case 0xf9:
        setFlag(CF, op & 1);
        return;
    case 0xfa:
    case 0xfb:
        if ((op & 1) && !flag(IF))
            _heldAt = _executed;
        setFlag(IF, op & 1);
        return;
    case 0xf4: // HLT: in protected mode, for the system alone
        if (!_real)
            fault("an instruction for the system alone");
        _halted = true;
        return;
    case 0x6c:
    case 0x6d:
    case 0x6e:
    case 0x6f: // INS, OUTS
        stringOp(op);
        return;
    case 0xfc:
    case 0xfd:
        setFlag(DF, op & 1);
        return;
    case 0xfe:
        decodeModrm();
        if (_regField > 1)
            exception(6, "an invalid instruction");
        storeRm(incDec(loadRm(1), _regField ? -1 : 1, 1), 1);
        return;
    case 0xff:
        decodeModrm();
        group5();
        return;
    default:
        exception(6, "an instruction that isn't known, " + hex(op, 2));
    }
}

// Native code.

FarPointer Cpu16::addNative(std::string name, Native function) {
    if (_natives.size() > 0xffff)
        return 0;
    _natives.push_back({std::move(name), std::move(function)});
    return farPointer(nativeCode(), uint16_t(_natives.size() - 1));
}

FarPointer Cpu16::addInterruptNative(std::string name, Native function) {
    const FarPointer address = addNative(std::move(name), std::move(function));
    if (!address)
        return 0;
    _natives.back().handler = true;
    if (uint8_t *code = at(address, 1))
        *code = 0xcf; // IRET
    return address;
}

const std::string *Cpu16::nativeName(FarPointer address) const {
    const size_t i = address & 0xffff;
    return uint16_t(address >> 16) == nativeCode() && i && i < _natives.size() ? &_natives[i].name : nullptr;
}

void Cpu16::setRealMode(uint16_t nativeSegment) {
    _real = true;
    _nativeSegment = nativeSegment;
    for (int s = 0; s < 6; ++s)
        _segments[size_t(s)] = {0, lookup(0)};
    flags = 0x2;
}

uint16_t Cpu16::arg16(uint16_t offset) const {
    return read16(farPointer(segment(SS), uint16_t(reg[SP] + 4 + offset))); // past the return address
}

void Cpu16::callNative() {
    if (!ip || ip >= _natives.size())
        fault("a jump into native code, where there's no function");
    // By value: the function may add others.
    const Native function = _natives[ip].function;
    const bool handler = _natives[ip].handler;
    const uint16_t arguments = function(*this);
    endIfAborted();
    _operandSize = 2;
    if (std::exchange(_transferred, false))
        return;
    if (handler) {
        const auto saved = uint32_t(load(SS, uint16_t(get16(SP) + 4), 2));
        farReturn(2);
        flags = (flags & ~(IF | TF)) | (saved & (IF | TF));
        return;
    }
    farReturn(arguments);
}

void Cpu16::endIfAborted() {
    if (!_abort.empty())
        fault(std::exchange(_abort, {}));
}

void Cpu16::abort(std::string message) {
    if (_abort.empty())
        _abort = std::move(message);
}

// Running.

void Cpu16::one() {
    _start = ip;
    _startSegment = segment(CS);
    if (_stop.load(std::memory_order_relaxed))
        fault("stopped");
    if (_executed >= _limitAt)
        fault("the instruction limit reached");
    ++_executed;
    if (_startSegment == nativeCode()) {
        callNative();
        return;
    }
    try {
        execute();
    } catch (const Fault &f) {
        if (f.vector < 0 || (!_real && !_protectedExceptions))
            throw;
        // A 386's exceptions return to the instruction that caused them.
        ip = _start;
        if (!_real) {
            _exception = true;
            const bool taken = interrupt && interrupt(*this, uint8_t(f.vector));
            _exception = false;
            if (!taken)
                throw;
            endIfAborted();
            return;
        }
        enterInterrupt(uint8_t(f.vector));
        endIfAborted();
    }
}

void Cpu16::boundary() {
    if (!_line || !flag(IF) || _executed == _heldAt)
        return;
    if (!acknowledge)
        fault("an external interrupt, with no acknowledge for its vector");
    const uint8_t vector = acknowledge(*this);
    _halted = false;
    _external = true;
    _start = ip;
    _startSegment = segment(CS);
    enterInterrupt(vector);
    _external = false;
    endIfAborted();
}

Error Cpu16::failure(const Fault &f) {
    const std::string *native = nativeName(farPointer(_startSegment, uint16_t(_start)));
    return Error::fail(f.message + " at " + where() + (native ? " (" + *native + ")" : ""));
}

Error Cpu16::step() {
    try {
        one();
    } catch (const Fault &f) {
        return failure(f);
    }
    return Error::success();
}

Error Cpu16::run() {
    try {
        while (true) {
            boundary();
            if (_halted)
                fault("HLT, with no interrupt to come");
            one();
            _yield = false;
        }
    } catch (const Fault &f) {
        _external = false;
        return failure(f);
    }
}

Error Cpu16::run(uint64_t instructions, RunEnd &end) {
    end = RunEnd::kSlice;
    _yield = false;
    _endRun = false;
    try {
        for (const uint64_t until = _executed + instructions; _executed < until;) {
            boundary();
            if (_halted) {
                end = RunEnd::kHalted;
                return Error::success();
            }
            one();
            if (_yield) {
                _yield = false;
                end = RunEnd::kYield;
                return Error::success();
            }
            if (_endRun) {
                _endRun = false;
                return Error::success();
            }
        }
    } catch (const Fault &f) {
        _external = false;
        return failure(f);
    }
    return Error::success();
}

Error Cpu16::call(FarPointer address, const std::vector<uint16_t> &arguments, uint32_t &result) {
    const std::array<uint32_t, 8> savedRegisters = reg;
    const std::array<uint16_t, 6> savedSegments = {segment(ES), segment(CS), segment(SS),
                                                   segment(DS), segment(FS), segment(GS)};
    const uint32_t savedIp = ip;
    const auto restore = [&] {
        reg = savedRegisters;
        ip = savedIp;
        for (int s = 0; s < 6; ++s)
            if (!setSegment(s, savedSegments[size_t(s)])) // freed meanwhile
                _segments[size_t(s)] = {};
    };
    Error e = Error::success();
    try {
        _start = ip;
        _startSegment = segment(CS);
        for (const uint16_t word : arguments)
            push(word, 2);
        push(nativeCode(), 2);
        push(0, 2);
        _operandSize = 2;
        farJump(uint16_t(address >> 16), address & 0xffff);
        while (ip || segment(CS) != nativeCode())
            one();
        result = uint32_t(get16(DX)) << 16 | get16(AX);
    } catch (const Fault &f) {
        e = failure(f);
    }
    // SS put back isn't the program's load of it: no interrupt is held after.
    const uint64_t held = _heldAt;
    restore();
    _heldAt = held;
    return e;
}

} // namespace reluva::x86
