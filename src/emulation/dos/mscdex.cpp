// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/mscdex.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace reluva::dos {

namespace {

using x86::Cpu;

constexpr uint32_t kSector = 2048;
constexpr uint32_t kLeadIn = 150; // the 2 seconds before a disc's first sector, in Red Book frames

// A device request's status word: done, or an error with its code *(published)*.
constexpr uint16_t kDone = 0x0100;
constexpr uint16_t kError = 0x8000;
constexpr uint16_t kUnknownCommand = 0x03;
constexpr uint16_t kNotReady = 0x02;
constexpr uint16_t kSectorNotFound = 0x08;

void setLow(Cpu &cpu, int r, uint16_t v) {
    cpu.reg[size_t(r)] = (cpu.reg[size_t(r)] & 0xffff0000u) | v;
}

uint8_t *at(Cpu &cpu, uint32_t address, uint32_t size) {
    if (uint64_t(address) + size > cpu.memory().size())
        return nullptr;
    return cpu.memory().data() + address;
}

uint16_t read16(Cpu &cpu, uint32_t address) {
    const uint8_t *p = at(cpu, address, 2);
    return p ? uint16_t(p[0] | p[1] << 8) : 0;
}

uint32_t read32(Cpu &cpu, uint32_t address) {
    return uint32_t(read16(cpu, address)) | uint32_t(read16(cpu, address + 2)) << 16;
}

void write16(Cpu &cpu, uint32_t address, uint16_t v) {
    if (uint8_t *p = at(cpu, address, 2)) {
        p[0] = uint8_t(v);
        p[1] = uint8_t(v >> 8);
    }
}

void write32(Cpu &cpu, uint32_t address, uint32_t v) {
    write16(cpu, address, uint16_t(v));
    write16(cpu, address + 2, uint16_t(v >> 16));
}

// A real-mode far pointer's linear address.
uint32_t linear(uint32_t far) {
    return (far >> 16) * 16 + (far & 0xffff);
}

// A sector as Red Book's minutes, seconds and frames, in a doubleword's
// bytes from the lowest: frame, second, minute.
uint32_t redBook(uint32_t sector) {
    const uint32_t f = sector + kLeadIn;
    return (f / 4500) << 16 | (f / 75 % 60) << 8 | (f % 75);
}

uint32_t fromRedBook(uint32_t address) {
    const uint32_t frames = (address >> 16 & 0xff) * 4500 + (address >> 8 & 0xff) * 75 + (address & 0xff);
    return frames >= kLeadIn ? frames - kLeadIn : 0;
}

} // namespace

Error Mscdex::insert(char drive, const IsoTrack &track) {
    auto disc = std::make_unique<Disc>();
    if (Error e = disc->reader.open(track))
        return e;
    uint64_t size = track.size;
    if (!size) {
        std::error_code e;
        const uint64_t file = std::filesystem::file_size(track.file, e);
        size = file > track.offset ? file - track.offset : 0;
    }
    disc->sectors = uint32_t(size / uint64_t(track.sectorSize));
    _discs[drive] = std::move(disc);
    return {};
}

// ECMA-119's volume descriptors *(published)*: the primary one's
// identifiers, sizes and version, its numbers both little- and big-endian.
void Mscdex::insertVolume(char drive, const std::string &label, uint32_t sectors) {
    auto disc = std::make_unique<Disc>();
    disc->sectors = std::max<uint32_t>(sectors, 18);
    std::vector<uint8_t> &d = disc->descriptors;
    d.assign(2 * kSector, 0);
    const auto both32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            d[at + size_t(i)] = uint8_t(v >> (8 * i));
            d[at + 7 - size_t(i)] = uint8_t(v >> (8 * i));
        }
    };
    const auto both16 = [&](size_t at, uint16_t v) {
        d[at] = d[at + 3] = uint8_t(v);
        d[at + 1] = d[at + 2] = uint8_t(v >> 8);
    };
    d[0] = 1;
    std::memcpy(d.data() + 1, "CD001", 5);
    d[6] = 1;
    std::fill(d.begin() + 8, d.begin() + 72, uint8_t(' '));
    std::memcpy(d.data() + 40, label.data(), std::min<size_t>(label.size(), 32));
    both32(80, disc->sectors);
    both16(120, 1); // the set's size and this disc's number in it
    both16(124, 1);
    both16(128, uint16_t(kSector));
    d[881] = 1;
    d[kSector] = 0xff;
    std::memcpy(d.data() + kSector + 1, "CD001", 5);
    d[kSector + 6] = 1;
    _discs[drive] = std::move(disc);
}

Error Mscdex::Disc::read(uint32_t first, uint32_t count, uint8_t *to) {
    if (uint64_t(first) + count > sectors)
        return Error::fail("past the disc's end");
    if (descriptors.empty())
        return reader.read(first, 0, to, size_t(count) * kSector);
    for (uint32_t s = first; s < first + count; ++s, to += kSector) {
        if (s == 16 || s == 17)
            std::memcpy(to, descriptors.data() + size_t(s - 16) * kSector, kSector);
        else
            std::memset(to, 0, kSector);
    }
    return {};
}

// The driver's header as a CD driver's: no next, a character device
// with IOCTL, its name, and MSCDEX's drive letter and unit count after.
void Mscdex::start(Cpu &cpu) const {
    uint8_t *p = at(cpu, _header, 22);
    if (!p)
        return;
    std::memset(p, 0, 22);
    write32(cpu, _header, 0xffffffff);
    write16(cpu, _header + 4, 0xc800);
    std::memcpy(p + 10, "MSCD001 ", 8);
    p[20] = _drives.empty() ? 0 : uint8_t(_drives[0] - 'A' + 1);
    p[21] = uint8_t(_drives.size());
}

uint16_t Mscdex::ioctlInput(Cpu &cpu, Disc *disc, uint32_t block) const {
    uint8_t *p = at(cpu, block, 11);
    if (!p)
        return kError | kUnknownCommand;
    switch (p[0]) {
    case 0x00: // the driver's header, as a far pointer
        write32(cpu, block + 1, (_header >> 4) << 16 | (_header & 0xf));
        return kDone;
    case 0x01: // the head's place
        write32(cpu, block + 2, 0);
        return kDone;
    case 0x06: // the drive's status: closed and locked, cooked and raw, Red Book addresses; or no disc
        write32(cpu, block + 1, disc ? (1u << 2 | 1u << 9) : (1u << 2 | 1u << 9 | 1u << 11));
        return kDone;
    case 0x07: // the sector's size, cooked or raw
        write16(cpu, block + 2, p[1] ? 2352 : 2048);
        return kDone;
    case 0x08:
        write32(cpu, block + 1, disc ? disc->sectors : 0);
        return kDone;
    case 0x09: // the media: unchanged
        p[1] = 1;
        return kDone;
    case 0x0a: // the disc's tracks: one, data, and where its lead-out is
        p[1] = 1;
        p[2] = 1;
        write32(cpu, block + 3, redBook(disc ? disc->sectors : 0));
        return kDone;
    case 0x0b: // a track's start and kind: the data track
        write32(cpu, block + 2, redBook(0));
        p[6] = 0x40;
        return kDone;
    case 0x0f: // the audio's status: none playing
        std::memset(p + 1, 0, 10);
        return kDone;
    default:
        if (onUnsupported)
            onUnsupported(uint16_t(0x0300 | p[0]));
        return kError | kUnknownCommand;
    }
}

// A device request at `header` *(published)*: its command at 02h, its
// status written at 03h.
void Mscdex::request(Cpu &cpu, char drive, uint32_t header) {
    const auto found = _discs.find(drive);
    Disc *disc = found == _discs.end() ? nullptr : found->second.get();
    uint8_t *p = at(cpu, header, 0x1b);
    if (!p)
        return;
    uint16_t status = kDone;
    switch (p[2]) {
    case 0x03: // IOCTL input, its block by the far pointer at 0Eh
        status = ioctlInput(cpu, disc, linear(read32(cpu, header + 0x0e)));
        break;
    case 0x0c: // IOCTL output: eject, lock, reset and the rest taken
    case 0x83: // seeking, and the audio's play, stop and resume: there's none
    case 0x84:
    case 0x85:
    case 0x88:
        break;
    case 0x80: // reading sectors, cooked
    case 0x82: {
        if (!disc) {
            status = kError | kNotReady;
            break;
        }
        const uint32_t count = read16(cpu, header + 0x12);
        uint32_t first = read32(cpu, header + 0x14);
        if (p[0x0d] == 1)
            first = fromRedBook(first);
        if (p[2] == 0x82 || count == 0)
            break;
        if (p[0x18] != 0) { // raw: not read
            status = kError | kUnknownCommand;
            break;
        }
        uint8_t *to = at(cpu, linear(read32(cpu, header + 0x0e)), count * kSector);
        if (!to || disc->read(first, count, to))
            status = kError | kSectorNotFound;
        break;
    }
    default:
        if (onUnsupported)
            onUnsupported(uint16_t(0x1510));
        status = kError | kUnknownCommand;
        break;
    }
    write16(cpu, header + 3, status);
}

bool Mscdex::interrupt(Cpu &cpu, bool real) {
    const uint16_t ax = uint16_t(cpu.reg[Cpu::EAX]);
    if ((ax >> 8) != 0x15 || _drives.empty())
        return false;
    const uint32_t mask = real ? 0xffffu : 0xffffffffu;
    const uint32_t buffer = cpu.segmentBase(Cpu::kEs) + (cpu.reg[Cpu::EBX] & mask);
    const char drive = char('A' + uint16_t(cpu.reg[Cpu::ECX]));
    const bool cd = _drives.find(drive) != std::string::npos;
    switch (ax) {
    case 0x1500: // the drives: how many, and the first, from A: as 0
        setLow(cpu, Cpu::EBX, uint16_t(_drives.size()));
        setLow(cpu, Cpu::ECX, uint16_t(_drives[0] - 'A'));
        return true;
    case 0x150b: // whether drive CX is a CD's
        setLow(cpu, Cpu::EAX, cd ? 0x5ad8 : 0);
        setLow(cpu, Cpu::EBX, 0xadad);
        return true;
    case 0x150c: // the version: 2.21
        setLow(cpu, Cpu::EBX, 0x0215);
        return true;
    case 0x150d: // the drives' numbers at ES:BX, a byte each
        for (size_t i = 0; i < _drives.size(); ++i)
            if (uint8_t *p = at(cpu, buffer + uint32_t(i), 1))
                *p = uint8_t(_drives[i] - 'A');
        return true;
    case 0x1505: { // a volume descriptor, from sector 16: its type in AX
        const auto found = _discs.find(drive);
        uint8_t *to = at(cpu, buffer, kSector);
        if (!cd) {
            cpu.eflags |= Cpu::CF;
            setLow(cpu, Cpu::EAX, 15);
        } else if (found == _discs.end() || !to || found->second->read(16 + uint16_t(cpu.reg[Cpu::EDX]), 1, to)) {
            cpu.eflags |= Cpu::CF;
            setLow(cpu, Cpu::EAX, 21);
        } else {
            cpu.eflags &= ~Cpu::CF;
            setLow(cpu, Cpu::EAX, to[0] == 1 || to[0] == 0xff ? to[0] : 0);
        }
        return true;
    }
    case 0x1510:
        if (!cd) {
            cpu.eflags |= Cpu::CF;
            setLow(cpu, Cpu::EAX, 15);
            return true;
        }
        cpu.eflags &= ~Cpu::CF;
        request(cpu, drive, buffer);
        return true;
    default:
        if (onUnsupported)
            onUnsupported(ax);
        cpu.eflags |= Cpu::CF;
        setLow(cpu, Cpu::EAX, 0x0001); // invalid function
        return true;
    }
}

} // namespace reluva::dos
