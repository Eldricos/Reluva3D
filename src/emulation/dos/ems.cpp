// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/ems.h"

#include <algorithm>
#include <cstring>

namespace reluva::dos {

namespace {

using x86::Cpu;

// LIM EMS 4.0's statuses, in AH *(published)*.
constexpr uint8_t kBadHandle = 0x83;
constexpr uint8_t kUndefined = 0x84;
constexpr uint8_t kNoHandles = 0x85;
constexpr uint8_t kMoreThanTotal = 0x87;
constexpr uint8_t kMoreThanFree = 0x88;
constexpr uint8_t kZeroPages = 0x89;
constexpr uint8_t kBadLogical = 0x8a;
constexpr uint8_t kBadPhysical = 0x8b;
constexpr uint8_t kAlreadySaved = 0x8d;
constexpr uint8_t kNothingSaved = 0x8e;
constexpr uint8_t kBadSubfunction = 0x8f;
constexpr uint8_t kOverlapped = 0x92;
constexpr uint8_t kPastHandle = 0x93;
constexpr uint8_t kBadOffset = 0x95;
constexpr uint8_t kTooLong = 0x96;
constexpr uint8_t kExchangeOverlaps = 0x97;
constexpr uint8_t kBadType = 0x98;
constexpr uint8_t kNotFound = 0xa0;
constexpr uint8_t kNameTaken = 0xa1;
constexpr uint8_t kWraps = 0xa2;
constexpr uint8_t kDenied = 0xa4;

constexpr uint32_t kMapBytes = Ems::kPhysicalPages * 4; // 4Eh's: each page's handle and logical page

uint16_t low(Caller &cpu, int r) {
    return uint16_t(cpu.reg(r));
}

void setLow(Caller &cpu, int r, uint16_t v) {
    cpu.reg(r) = (cpu.reg(r) & 0xffff0000u) | v;
}

void setLow8(Caller &cpu, int r, uint8_t v) {
    cpu.reg(r) = (cpu.reg(r) & 0xffffff00u) | v;
}

uint16_t get16(std::span<uint8_t> m, uint32_t at) {
    return at + 1 < m.size() ? uint16_t(m[at] | m[at + 1] << 8) : 0;
}

void put16(std::span<uint8_t> m, uint32_t at, uint16_t v) {
    if (at + 1 < m.size()) {
        m[at] = uint8_t(v);
        m[at + 1] = uint8_t(v >> 8);
    }
}

uint32_t linear(Caller &cpu, int segment, int offset) {
    return cpu.base(segment) + low(cpu, offset);
}

} // namespace

Ems::Ems(const Settings &settings)
    : _settings(settings), _store(size_t(settings.pages) * kPageBytes), _taken(settings.pages),
      _handles(size_t(settings.handles)) {
    _handles[0].used = true;
    _map.fill({-1, -1});
}

uint32_t Ems::freePages() const {
    return uint32_t(std::count(_taken.begin(), _taken.end(), false));
}

Ems::Handle *Ems::handle(uint16_t h) {
    return h < _handles.size() && _handles[h].used ? &_handles[h] : nullptr;
}

std::span<uint8_t> Ems::window(Caller &cpu, int physical) const {
    return cpu.memory().subspan((uint32_t(_settings.frame) << 4) + uint32_t(physical) * kPageBytes, kPageBytes);
}

uint8_t *Ems::storeAt(const Handle &h, uint32_t logical) {
    return _store.data() + size_t(h.pages[logical / kPageBytes]) * kPageBytes + logical % kPageBytes;
}

// The frame's pages back to the store, so it holds what the program wrote.
void Ems::flush(Caller &cpu) {
    for (int p = 0; p < kPhysicalPages; ++p)
        if (_map[size_t(p)].first >= 0) {
            const Handle &h = _handles[size_t(_map[size_t(p)].first)];
            std::memcpy(storeAt(h, uint32_t(_map[size_t(p)].second) * kPageBytes), window(cpu, p).data(), kPageBytes);
        }
}

void Ems::reload(Caller &cpu) {
    for (int p = 0; p < kPhysicalPages; ++p)
        if (_map[size_t(p)].first >= 0) {
            const Handle &h = _handles[size_t(_map[size_t(p)].first)];
            std::memcpy(window(cpu, p).data(), storeAt(h, uint32_t(_map[size_t(p)].second) * kPageBytes), kPageBytes);
            cpu.noteWrite((uint32_t(_settings.frame) << 4) + uint32_t(p) * kPageBytes, kPageBytes);
        }
}

// A logical page into a physical one; FFFFh, the physical page unmapped.
uint8_t Ems::map(Caller &cpu, int physical, uint16_t h, uint16_t logical) {
    const Handle *owner = handle(h);
    if (!owner)
        return kBadHandle;
    if (physical < 0 || physical >= kPhysicalPages)
        return kBadPhysical;
    if (logical != 0xffff && logical >= owner->pages.size())
        return kBadLogical;
    Map next = _map;
    next[size_t(physical)] = logical == 0xffff ? std::pair{-1, -1} : std::pair{int(h), int(logical)};
    setMap(cpu, next);
    return 0;
}

void Ems::setMap(Caller &cpu, const Map &map) {
    flush(cpu);
    _map = map;
    reload(cpu);
}

int Ems::allocate(uint32_t pages, uint8_t &error) {
    const auto free = std::find_if(_handles.begin() + 1, _handles.end(), [](const Handle &h) { return !h.used; });
    error = free == _handles.end()    ? kNoHandles
            : pages > _settings.pages ? kMoreThanTotal
            : pages > freePages()     ? kMoreThanFree
                                      : 0;
    if (error)
        return -1;
    *free = Handle{};
    free->used = true;
    for (uint32_t i = 0; free->pages.size() < pages; ++i)
        if (!_taken[i]) {
            _taken[i] = true;
            free->pages.push_back(i);
        }
    return int(free - _handles.begin());
}

uint8_t Ems::reallocate(uint16_t h, uint32_t pages) {
    Handle *owner = handle(h);
    if (!owner)
        return kBadHandle;
    if (pages > _settings.pages)
        return kMoreThanTotal;
    if (pages > owner->pages.size() + freePages())
        return kMoreThanFree;
    while (owner->pages.size() > pages) {
        _taken[owner->pages.back()] = false;
        owner->pages.pop_back();
    }
    for (uint32_t i = 0; owner->pages.size() < pages; ++i)
        if (!_taken[i]) {
            _taken[i] = true;
            owner->pages.push_back(i);
        }
    // A page gone from the handle is gone from the frame.
    for (std::pair<int, int> &m : _map)
        if (m.first == int(h) && size_t(m.second) >= pages)
            m = {-1, -1};
    return 0;
}

// 57h's region at DS:SI: its length, then the source's and the
// destination's type (0 conventional, 1 expanded), handle, offset, and
// segment or logical page.
uint8_t Ems::moveRegion(Caller &cpu, bool exchange) {
    const std::span<uint8_t> m = cpu.memory();
    const uint32_t at = linear(cpu, Cpu::kDs, Cpu::ESI);
    if (uint64_t(at) + 18 > m.size())
        return kBadType;
    const uint32_t length = uint32_t(get16(m, at)) | uint32_t(get16(m, at + 2)) << 16;
    if (length > 0x100000)
        return kTooLong;
    struct Side {
        uint8_t type;
        uint16_t handle;
        uint16_t offset;
        uint16_t place;
        uint32_t start = 0; // conventional: linear; expanded: from the handle's first page
    };
    Side sides[2] = {{m[at + 4], get16(m, at + 5), get16(m, at + 7), get16(m, at + 9)},
                     {m[at + 11], get16(m, at + 12), get16(m, at + 14), get16(m, at + 16)}};
    const uint32_t frame = uint32_t(_settings.frame) << 4;
    for (Side &s : sides) {
        if (s.type > 1)
            return kBadType;
        if (s.type == 0) {
            s.start = uint32_t(s.place) * 16 + s.offset;
            if (s.start + length > 0x100000)
                return kWraps;
            continue;
        }
        const Handle *h = handle(s.handle);
        if (!h)
            return kBadHandle;
        if (s.offset >= kPageBytes)
            return kBadOffset;
        s.start = uint32_t(s.place) * kPageBytes + s.offset;
        if (uint64_t(s.start) + length > uint64_t(h->pages.size()) * kPageBytes)
            return kPastHandle;
    }
    const auto overlap = [&](const Side &a, const Side &b) {
        return a.type == b.type && (a.type == 0 || a.handle == b.handle) && a.start < b.start + length &&
               b.start < a.start + length;
    };
    const bool overlapping = length && overlap(sides[0], sides[1]);
    if (overlapping && exchange)
        return kExchangeOverlaps;
    flush(cpu);
    const auto read = [&](const Side &s) {
        std::vector<uint8_t> bytes(length);
        for (uint32_t i = 0; i < length;) {
            const uint32_t n = s.type == 0 ? length : std::min(length - i, kPageBytes - (s.start + i) % kPageBytes);
            std::memcpy(bytes.data() + i,
                        s.type == 0 ? m.data() + s.start + i : storeAt(_handles[s.handle], s.start + i), n);
            i += n;
        }
        return bytes;
    };
    const auto write = [&](const Side &s, const std::vector<uint8_t> &bytes) {
        for (uint32_t i = 0; i < length;) {
            const uint32_t n = s.type == 0 ? length : std::min(length - i, kPageBytes - (s.start + i) % kPageBytes);
            std::memcpy(s.type == 0 ? m.data() + s.start + i : storeAt(_handles[s.handle], s.start + i),
                        bytes.data() + i, n);
            i += n;
        }
        if (s.type == 0)
            cpu.noteWrite(s.start, length);
    };
    const std::vector<uint8_t> source = read(sides[0]);
    if (exchange)
        write(sides[0], read(sides[1]));
    write(sides[1], source);
    // The frame is what was written to it in conventional memory, or else the store's.
    bool frameWritten = false;
    for (const Side &s : sides)
        frameWritten |= s.type == 0 && (exchange || &s == &sides[1]) && s.start < frame + 4 * kPageBytes &&
                        frame < s.start + length;
    if (frameWritten)
        flush(cpu);
    reload(cpu);
    return overlapping ? kOverlapped : 0;
}

// LIM EMS 4.0's functions *(published)*.
void Ems::interrupt(Caller &cpu) {
    const auto ah = uint8_t(cpu.reg(Cpu::EAX) >> 8);
    const auto al = uint8_t(cpu.reg(Cpu::EAX));
    const uint8_t status = function(cpu, ah, al);
    cpu.reg(Cpu::EAX) = (cpu.reg(Cpu::EAX) & 0xffff00ffu) | uint32_t(status) << 8;
}

uint8_t Ems::function(Caller &cpu, uint8_t ah, uint8_t al) {
    const std::span<uint8_t> m = cpu.memory();
    const uint16_t bx = low(cpu, Cpu::EBX);
    const uint16_t dx = low(cpu, Cpu::EDX);
    const auto unsupported = [&](uint8_t status) {
        if (onUnsupported)
            onUnsupported(uint16_t(ah << 8 | al));
        return status;
    };
    const uint32_t esdi = linear(cpu, Cpu::kEs, Cpu::EDI);
    const uint32_t dssi = linear(cpu, Cpu::kDs, Cpu::ESI);
    const uint16_t handleCount =
        uint16_t(std::count_if(_handles.begin(), _handles.end(), [](const Handle &h) { return h.used; }));
    switch (ah) {
    case 0x40: // the manager's status: working
        return 0;
    case 0x41:
        setLow(cpu, Cpu::EBX, _settings.frame);
        return 0;
    case 0x42:
        setLow(cpu, Cpu::EBX, uint16_t(freePages()));
        setLow(cpu, Cpu::EDX, uint16_t(_settings.pages));
        return 0;
    case 0x43:
    case 0x5a: { // 5Ah's standard and raw pages are the same, and may be none
        if (ah == 0x5a && al > 1)
            return unsupported(kBadSubfunction);
        if (ah == 0x43 && bx == 0)
            return kZeroPages;
        uint8_t error = 0;
        const int h = allocate(bx, error);
        if (!error)
            setLow(cpu, Cpu::EDX, uint16_t(h));
        return error;
    }
    case 0x44:
        return map(cpu, al, dx, bx);
    case 0x45: {
        Handle *h = handle(dx);
        if (!h)
            return kBadHandle;
        if (h->saved)
            return 0x86; // its map saved and not restored *(published)*
        reallocate(dx, 0);
        if (dx != 0)
            *h = Handle{};
        return 0;
    }
    case 0x46:
        setLow8(cpu, Cpu::EAX, 0x40);
        return 0;
    case 0x47:
    case 0x48: {
        Handle *h = handle(dx);
        if (!h)
            return kBadHandle;
        if (ah == 0x47) {
            if (h->saved)
                return kAlreadySaved;
            h->saved = _map;
            return 0;
        }
        if (!h->saved)
            return kNothingSaved;
        setMap(cpu, *h->saved);
        h->saved.reset();
        return 0;
    }
    case 0x4b:
        setLow(cpu, Cpu::EBX, handleCount);
        return 0;
    case 0x4c: {
        const Handle *h = handle(dx);
        if (!h)
            return kBadHandle;
        setLow(cpu, Cpu::EBX, uint16_t(h->pages.size()));
        return 0;
    }
    case 0x4d: { // each handle and its pages, at ES:DI
        uint32_t at = esdi;
        for (size_t i = 0; i < _handles.size(); ++i)
            if (_handles[i].used) {
                put16(m, at, uint16_t(i));
                put16(m, at + 2, uint16_t(_handles[i].pages.size()));
                at += 4;
            }
        setLow(cpu, Cpu::EBX, handleCount);
        return 0;
    }
    case 0x4e:   // the whole map: to ES:DI, from DS:SI, both, or its size
    case 0x4f: { // part of it: the pages at DS:SI's segments
        if (al > 3 || (ah == 0x4f && al > 2))
            return unsupported(kBadSubfunction);
        if (al == 3 || (ah == 0x4f && al == 2)) {
            setLow8(cpu, Cpu::EAX, uint8_t(ah == 0x4e ? kMapBytes : 2 + uint32_t(bx) * 6));
            return 0;
        }
        const auto save = [&](uint32_t to) {
            flush(cpu);
            for (int p = 0; p < kPhysicalPages; ++p) {
                put16(m, to + uint32_t(p) * 4, uint16_t(_map[size_t(p)].first));
                put16(m, to + uint32_t(p) * 4 + 2, uint16_t(_map[size_t(p)].second));
            }
        };
        const auto restore = [&](uint32_t from) {
            Map next;
            for (int p = 0; p < kPhysicalPages; ++p)
                next[size_t(p)] = {int16_t(get16(m, from + uint32_t(p) * 4)),
                                   int16_t(get16(m, from + uint32_t(p) * 4 + 2))};
            setMap(cpu, next);
        };
        if (ah == 0x4e) {
            if (al == 0 || al == 2)
                save(esdi);
            if (al == 1 || al == 2)
                restore(dssi);
            return 0;
        }
        // 4Fh's save: a count, then each page's segment, handle and logical page.
        if (al == 0) {
            const uint16_t count = get16(m, dssi);
            put16(m, esdi, count);
            for (uint32_t i = 0; i < count; ++i) {
                const uint16_t segment = get16(m, dssi + 2 + i * 2);
                const int p = (segment - _settings.frame) / (kPageBytes >> 4);
                if (segment < _settings.frame || p >= kPhysicalPages || (segment - _settings.frame) % (kPageBytes >> 4))
                    return kBadPhysical;
                put16(m, esdi + 2 + i * 6, segment);
                put16(m, esdi + 4 + i * 6, uint16_t(_map[size_t(p)].first));
                put16(m, esdi + 6 + i * 6, uint16_t(_map[size_t(p)].second));
            }
            return 0;
        }
        Map next = _map;
        const uint16_t count = get16(m, dssi);
        for (uint32_t i = 0; i < count; ++i) {
            const int p = (get16(m, dssi + 2 + i * 6) - _settings.frame) / int(kPageBytes >> 4);
            if (p < 0 || p >= kPhysicalPages)
                return kBadPhysical;
            next[size_t(p)] = {int16_t(get16(m, dssi + 4 + i * 6)), int16_t(get16(m, dssi + 6 + i * 6))};
        }
        setMap(cpu, next);
        return 0;
    }
    case 0x50: { // CX pages at DS:SI, each a logical page and a physical page (00h) or segment (01h)
        if (al > 1)
            return unsupported(kBadSubfunction);
        for (uint32_t i = 0; i < low(cpu, Cpu::ECX); ++i) {
            const uint16_t logical = get16(m, dssi + i * 4);
            const uint16_t place = get16(m, dssi + i * 4 + 2);
            const int physical = al == 0 ? place : (place - _settings.frame) / int(kPageBytes >> 4);
            if (al == 1 && (place < _settings.frame || (place - _settings.frame) % (kPageBytes >> 4)))
                return kBadPhysical;
            if (const uint8_t e = map(cpu, physical, dx, logical))
                return e;
        }
        return 0;
    }
    case 0x51: {
        const uint8_t e = reallocate(dx, bx);
        if (!e)
            setLow(cpu, Cpu::EBX, uint16_t(handle(dx)->pages.size()));
        return e;
    }
    case 0x52: // the handle's attribute: volatile, the only kind there is
        if (al == 0 || al == 2) {
            setLow8(cpu, Cpu::EAX, 0);
            return handle(dx) || al == 2 ? 0 : kBadHandle;
        }
        if (al == 1)
            return low(cpu, Cpu::EBX) == 0 ? 0 : 0x91; // non-volatile isn't supported *(published)*
        return unsupported(kBadSubfunction);
    case 0x53: { // the handle's name: to ES:DI, or from DS:SI
        Handle *h = handle(dx);
        if (!h)
            return kBadHandle;
        if (al == 0) {
            for (uint32_t i = 0; i < 8; ++i)
                if (esdi + i < m.size())
                    m[esdi + i] = uint8_t(h->name[i]);
            return 0;
        }
        if (al != 1)
            return unsupported(kBadSubfunction);
        std::array<char, 8> name{};
        for (uint32_t i = 0; i < 8; ++i)
            name[i] = dssi + i < m.size() ? char(m[dssi + i]) : 0;
        if (name != std::array<char, 8>{})
            for (const Handle &other : _handles)
                if (other.used && &other != h && other.name == name)
                    return kNameTaken;
        h->name = name;
        return 0;
    }
    case 0x54: // the handles' names at ES:DI, a name's handle, or how many there may be
        if (al == 0) {
            uint32_t at = esdi;
            for (size_t i = 0; i < _handles.size(); ++i)
                if (_handles[i].used) {
                    put16(m, at, uint16_t(i));
                    for (uint32_t c = 0; c < 8; ++c)
                        if (at + 2 + c < m.size())
                            m[at + 2 + c] = uint8_t(_handles[i].name[c]);
                    at += 10;
                }
            setLow8(cpu, Cpu::EAX, uint8_t(handleCount));
            return 0;
        }
        if (al == 1) {
            std::array<char, 8> name{};
            for (uint32_t i = 0; i < 8; ++i)
                name[i] = dssi + i < m.size() ? char(m[dssi + i]) : 0;
            for (size_t i = 0; i < _handles.size(); ++i)
                if (_handles[i].used && _handles[i].name == name && name != std::array<char, 8>{}) {
                    setLow(cpu, Cpu::EDX, uint16_t(i));
                    return 0;
                }
            return kNotFound;
        }
        if (al == 2) {
            setLow(cpu, Cpu::EBX, uint16_t(_handles.size()));
            return 0;
        }
        return unsupported(kBadSubfunction);
    case 0x57:
        if (al > 1)
            return unsupported(kBadSubfunction);
        return moveRegion(cpu, al == 1);
    case 0x58: // the frame's pages, at ES:DI each its segment and number; or how many
        if (al == 0)
            for (int p = 0; p < kPhysicalPages; ++p) {
                put16(m, esdi + uint32_t(p) * 4, uint16_t(_settings.frame + p * (kPageBytes >> 4)));
                put16(m, esdi + uint32_t(p) * 4 + 2, uint16_t(p));
            }
        else if (al != 1)
            return unsupported(kBadSubfunction);
        setLow(cpu, Cpu::ECX, kPhysicalPages);
        return 0;
    case 0x59: // the hardware: 16K raw pages, no alternate or DMA register sets
        if (al == 0) {
            put16(m, esdi, kPageBytes >> 4);
            put16(m, esdi + 2, 0);
            put16(m, esdi + 4, uint16_t(kMapBytes));
            put16(m, esdi + 6, 0);
            put16(m, esdi + 8, 0);
            return 0;
        }
        if (al == 1) {
            setLow(cpu, Cpu::EBX, uint16_t(freePages()));
            setLow(cpu, Cpu::EDX, uint16_t(_settings.pages));
            return 0;
        }
        return unsupported(kBadSubfunction);
    case 0x5c: // ready for a warm boot
        return 0;
    case 0x5d: // the operating system's own functions: shut to programs
        return kDenied;
    default: // 55h and 56h's jumps and calls with a new map, 5Bh's alternate sets
        return unsupported(kUndefined);
    }
}

void Ems::sync(SavedState &s) {
    s.part("ems");
    uint64_t store = _store.size();
    s.io(store);
    if (store != _store.size()) {
        s.fail("EMS of another size");
        return;
    }
    s.memory(_store.data(), _store.size());
    s.io(_taken);
    uint64_t handles = _handles.size();
    s.io(handles);
    if (s.isLoading()) {
        if (handles > 256) {
            s.fail("more EMS handles than there can be");
            return;
        }
        _handles.assign(size_t(handles), Handle{});
    }
    for (Handle &h : _handles) {
        s.io(h.used);
        s.io(h.pages);
        s.io(h.name);
        s.io(h.saved);
        if (s.isLoading())
            for (const uint32_t page : h.pages)
                if (page >= _taken.size())
                    s.fail("an EMS page past its store");
    }
    s.io(_map);
    // Each frame page maps nothing, or a page its handle holds.
    for (const auto &[handle, logical] : _map)
        if (handle >= 0 && (size_t(handle) >= _handles.size() || logical < 0 ||
                            size_t(logical) >= _handles[size_t(handle)].pages.size()))
            s.fail("an EMS frame page mapping a page no handle holds");
}

} // namespace reluva::dos
