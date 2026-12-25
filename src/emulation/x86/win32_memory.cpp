// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Memory under a profile (docs/common/x86/windows.md#memory-under-a-profile):
// GlobalMemoryStatus and GlobalMemoryStatusEx by the profile's memory,
// VirtualAlloc's pages reserved or committed as VirtualQuery then tells,
// and stacks as large as the program asks. Without a profile none of it is
// reached, and the stand-ins answer as the engine tests' records have it.

#include "emulation/x86/memory_profile.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"

#include <algorithm>
#include <string>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorNotEnoughMemory = 8;
constexpr uint32_t kErrorBadLength = 24;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorInvalidAddress = 487;
constexpr uint32_t kErrorNoAccess = 998;

constexpr uint32_t kMemCommit = 0x1000;
constexpr uint32_t kMemReserve = 0x2000;
constexpr uint32_t kMemDecommit = 0x4000;
constexpr uint32_t kMemRelease = 0x8000;
constexpr uint32_t kMemFree = 0x10000;
constexpr uint32_t kMemPrivate = 0x20000;
constexpr uint32_t kMemReset = 0x80000;
constexpr uint32_t kMemImage = 0x1000000;
constexpr uint32_t kPageNoAccess = 1;
constexpr uint32_t kPageReadWrite = 4;
constexpr uint32_t kStackIsReservation = 0x10000; // STACK_SIZE_PARAM_IS_A_RESERVATION
constexpr uint16_t kLargeAddressAware = 0x20;     // IMAGE_FILE_LARGE_ADDRESS_AWARE
constexpr uint16_t kImageDll = 0x2000;

constexpr uint32_t kPage = Cpu::kPageSize;
constexpr uint32_t kGranularity = 0x10000; // GetSystemInfo's dwAllocationGranularity
// GetSystemInfo's lpMinimumApplicationAddress: the first 64 KB is never given.
constexpr uint32_t kLowest = 0x10000;
// One past NT's lpMaximumApplicationAddress, 0x7FFEFFFF: 2 GB less 128 KB in all.
constexpr uint32_t kNtEnd = 0x7fff0000;
// 95 to Me give a program 4 MB to 2 GB.
constexpr uint32_t k9xStart = 0x400000;
constexpr uint32_t k9xEnd = 0x80000000;
// The most a main thread's stack is made, whatever the EXE asks, so the rest has room.
constexpr uint64_t kMostMainStack = 256u << 20;

// The system's own share of the memory, and the least it leaves free (guessed).
uint64_t systemShare(uint64_t ram) {
    return ram / 4;
}
uint64_t leastFree(uint64_t ram) {
    return ram / 16;
}

uint64_t roundUp(uint64_t v, uint64_t to) {
    return (v + to - 1) / to * to;
}

// MEMORYSTATUS's SIZE_T is 32 bits: what doesn't fit is -1.
uint32_t clip(uint64_t v) {
    return v > 0xffffffffu ? 0xffffffffu : uint32_t(v);
}

// Over 2 GB and under 4 GB, the memory reads as 2 GB to a program that
// isn't large-address aware (Microsoft's GlobalMemoryStatus page).
uint32_t physical(uint64_t v, bool largeAware) {
    if (!largeAware && v > (2ull << 30) && v < (4ull << 30))
        return 0x80000000u;
    return clip(v);
}

void write64(Cpu &c, uint32_t at, uint64_t v) {
    c.write32(at, uint32_t(v));
    c.write32(at + 4, uint32_t(v >> 32));
}

} // namespace

void Win32Process::setMemoryProfile(const MemoryProfile *profile) {
    _memoryProfile = profile;
    offerMemoryCalls();
}

// GlobalMemoryStatusEx came with Windows 2000 *(inferred)*; with no
// version, Reluva's answers are XP's, which has it.
void Win32Process::offerMemoryCalls() {
    const WindowsVersion *v = _windowsVersion;
    const bool offers = _memoryProfile && (!v || (v->nt() && v->major >= 5));
    const char *k = "KERNEL32.dll";
    if (offers && !_offersMemoryStatusEx && !provides(k, "GlobalMemoryStatusEx")) {
        provideWhenImported(k, "GlobalMemoryStatusEx", [this](Cpu &c) {
            c.reg[Cpu::EAX] = memoryStatusEx(c);
            return 4u;
        });
        _offersMemoryStatusEx = true;
    } else if (!offers && _offersMemoryStatusEx) {
        _whenImported.erase("kernel32.dll!GlobalMemoryStatusEx");
        _offersMemoryStatusEx = false;
    }
}

const Win32Process::Module *Win32Process::exeModule() const {
    for (const auto &m : _modules)
        if (!(m->image.characteristics & kImageDll))
            return m.get();
    return nullptr;
}

uint32_t Win32Process::addressSpaceEnd() const {
    return _windowsVersion && !_windowsVersion->nt() ? k9xEnd : kNtEnd;
}

Win32Process::MemoryStatus Win32Process::memoryStatus() const {
    const MemoryProfile &profile = *_memoryProfile;
    const uint64_t ram = profile.ram();
    // What the process has committed: what the arena gave, but the pages
    // only reserved.
    const uint64_t arena = (_cpu.nativeBase() & ~(kPage - 1)) - kLowest;
    const uint64_t given = arena - _arena->freeBytes();
    const uint64_t reserved = uint64_t(_reservedPages) * kPage;
    const uint64_t inUse = systemShare(ram) + (given > reserved ? given - reserved : 0);
    MemoryStatus s;
    s.totalPhys = ram;
    s.availPhys = inUse + leastFree(ram) <= ram ? ram - inUse : leastFree(ram);
    s.totalPageFile = ram + profile.pageFile();
    s.availPageFile = s.totalPageFile > inUse ? s.totalPageFile - inUse : 0;
    s.totalVirtual = addressSpaceEnd() - (_windowsVersion && !_windowsVersion->nt() ? k9xStart : kLowest);
    s.availVirtual = std::min<uint64_t>(_arena->freeBytes(), s.totalVirtual);
    s.load = uint32_t((ram - s.availPhys) * 100 / ram);
    return s;
}

void Win32Process::writeMemoryStatus(Cpu &c, uint32_t status) const {
    const MemoryStatus s = memoryStatus();
    const Module *exe = exeModule();
    const bool largeAware = exe && (exe->image.characteristics & kLargeAddressAware);
    c.write32(status, 32);
    c.write32(status + 4, s.load);
    c.write32(status + 8, physical(s.totalPhys, largeAware));
    c.write32(status + 12, physical(s.availPhys, largeAware));
    c.write32(status + 16, clip(s.totalPageFile));
    c.write32(status + 20, clip(s.availPageFile));
    c.write32(status + 24, clip(s.totalVirtual));
    c.write32(status + 28, clip(s.availVirtual));
}

uint32_t Win32Process::memoryStatusEx(Cpu &c) {
    const uint32_t out = c.arg(0);
    if (!c.valid(out, 64) || c.read32(out) != 64) {
        _lastError = kErrorInvalidParameter;
        return 0;
    }
    const MemoryStatus s = memoryStatus();
    c.write32(out + 4, s.load);
    write64(c, out + 8, s.totalPhys);
    write64(c, out + 16, s.availPhys);
    write64(c, out + 24, s.totalPageFile);
    write64(c, out + 32, s.availPageFile);
    write64(c, out + 40, s.totalVirtual);
    write64(c, out + 48, s.availVirtual);
    write64(c, out + 56, 0); // ullAvailExtendedVirtual: always 0
    return 1;
}

// VirtualAlloc(address, size, type, protection), as Microsoft's page has
// it: a reservation of free pages, rounded to 64 KB where it's placed; a
// commit of pages all reserved before, those committed already kept as
// they are; or both at once. Reserved pages are zero, and stay readable
// and writable, as no page's protection is kept.
uint32_t Win32Process::reserveOrCommit(Cpu &c) {
    const uint32_t address = c.arg(0);
    const uint32_t size = c.arg(1);
    const uint32_t type = c.arg(2);
    const uint32_t protect = c.arg(3);
    const uint32_t end = addressSpaceEnd();
    auto fail = [this](uint32_t error) {
        _lastError = error;
        return 0u;
    };
    auto inReservation = [this](uint32_t first, uint64_t last) {
        auto it = _reservations.upper_bound(first);
        if (it == _reservations.begin())
            return _reservations.end();
        --it;
        return last <= uint64_t(it->first) + it->second.size ? it : _reservations.end();
    };
    auto commit = [this](Reservation &r, uint32_t start, uint32_t from, uint64_t to, uint32_t protection) {
        for (uint32_t page = (from - start) / kPage; page < (to - start) / kPage; ++page) {
            if (!r.pages[page])
                --_reservedPages;
            r.pages[page] = protection;
        }
    };
    auto reserve = [this](uint32_t start, uint32_t bytes, uint32_t protection) -> Reservation & {
        Reservation &r = _reservations[start];
        r.size = bytes;
        r.protect = protection;
        r.pages.assign(bytes / kPage, 0);
        _reservedPages += bytes / kPage;
        return r;
    };
    if (!size || !protect)
        return fail(kErrorInvalidParameter);
    const uint32_t first = address & ~(kPage - 1);
    const uint64_t last = roundUp(uint64_t(address) + size, kPage);
    if (type & kMemReset) { // the pages' contents may be lost: here they're kept
        if (!address || inReservation(first, last) == _reservations.end())
            return fail(kErrorInvalidAddress);
        return first;
    }
    if (!(type & (kMemCommit | kMemReserve)))
        return fail(kErrorInvalidParameter);
    if (!address) {
        // Anywhere: committing alone with no address reserves too.
        const uint64_t bytes = roundUp(size, kPage);
        if (bytes > end - kLowest)
            return fail(kErrorNotEnoughMemory);
        const uint32_t at = _arena->alloc(uint32_t(bytes), kGranularity);
        if (!at || at + bytes > end) {
            _arena->free(at);
            return fail(kErrorNotEnoughMemory);
        }
        Reservation &r = reserve(at, uint32_t(bytes), protect);
        if (type & kMemCommit)
            commit(r, at, at, at + bytes, protect);
        return at;
    }
    if (address < kLowest || last > end)
        return fail(kErrorInvalidParameter);
    if (type & kMemReserve) {
        const uint32_t base = address & ~(kGranularity - 1);
        const auto bytes = uint32_t(last - base);
        if (!_arena->claim(base, bytes))
            return fail(kErrorInvalidAddress);
        Reservation &r = reserve(base, bytes, protect);
        if (type & kMemCommit)
            commit(r, base, base, last, protect);
        return base;
    }
    auto it = inReservation(first, last);
    if (it == _reservations.end())
        return fail(kErrorInvalidAddress);
    commit(it->second, it->first, first, last, protect);
    return first;
}

// VirtualFree(address, size, type): MEM_DECOMMIT gives pages back to being
// reserved, and zero; MEM_RELEASE frees a whole reservation, from its
// start with a size of 0.
uint32_t Win32Process::decommitOrRelease(Cpu &c) {
    const uint32_t address = c.arg(0);
    const uint32_t size = c.arg(1);
    const uint32_t type = c.arg(2);
    auto fail = [this](uint32_t error) {
        _lastError = error;
        return 0u;
    };
    if (!(type & kMemDecommit) == !(type & kMemRelease))
        return fail(kErrorInvalidParameter);
    auto it = _reservations.upper_bound(address);
    if (it == _reservations.begin())
        return fail(kErrorInvalidAddress);
    --it;
    const uint32_t start = it->first;
    Reservation &r = it->second;
    if (address - start >= r.size)
        return fail(kErrorInvalidAddress);
    if (type & kMemRelease) {
        if (size || address != start)
            return fail(kErrorInvalidParameter);
        _reservedPages -= uint32_t(std::count(r.pages.begin(), r.pages.end(), 0u));
        _arena->free(start);
        _reservations.erase(it);
        return 1;
    }
    // A size of 0 from the start: the whole reservation.
    if (!size && address != start)
        return fail(kErrorInvalidParameter);
    const uint32_t first = address & ~(kPage - 1);
    const uint64_t last = size ? roundUp(uint64_t(address) + size, kPage) : uint64_t(start) + r.size;
    if (last > uint64_t(start) + r.size)
        return fail(kErrorInvalidParameter);
    // Each run of committed pages zeroed at once, so a large one goes back to the host.
    uint32_t run = 0;
    auto zero = [&](uint32_t to) {
        if (run && run < to) {
            zeroPages(c.memory().data() + run, to - run);
            c.noteWrite(run, to - run);
        }
        run = 0;
    };
    for (uint32_t page = first; page < last; page += kPage) {
        uint32_t &p = r.pages[(page - start) / kPage];
        if (p) {
            if (!run)
                run = page;
            p = 0;
            ++_reservedPages;
        } else {
            zero(page);
        }
    }
    zero(uint32_t(last));
    return 1;
}

// VirtualQuery(address, MEMORY_BASIC_INFORMATION*, size): the run of pages
// from the address's alike, as Microsoft's page has it, within a
// reservation; a module's image; the free run it's in, the first 64 KB and
// what's past the emulated memory being free; else a page of the process's
// other memory (its heap, stacks and blocks), committed. Past the address
// space it fails.
uint32_t Win32Process::queryRegion(Cpu &c, uint32_t address, uint32_t info, uint32_t size) {
    constexpr uint32_t kInfoSize = 28;
    if (size < kInfoSize) {
        _lastError = kErrorBadLength;
        return 0;
    }
    if (!c.valid(info, kInfoSize)) {
        _lastError = kErrorNoAccess;
        return 0;
    }
    const uint32_t end = addressSpaceEnd();
    if (address >= end) {
        _lastError = kErrorInvalidParameter;
        return 0;
    }
    const uint32_t page = address & ~(kPage - 1);
    // BaseAddress, AllocationBase, AllocationProtect, RegionSize, State, Protect, Type
    uint32_t fields[7] = {page, page, kPageReadWrite, kPage, kMemCommit, kPageReadWrite, kMemPrivate};
    auto markFree = [&](uint32_t regionEnd) {
        fields[1] = fields[2] = fields[6] = 0;
        fields[3] = regionEnd - page;
        fields[4] = kMemFree;
        fields[5] = kPageNoAccess;
    };
    auto reservation = _reservations.upper_bound(address);
    const Module *module = moduleContaining(address);
    uint32_t freeStart = 0;
    uint32_t freeSize = 0;
    if (reservation != _reservations.begin() &&
        address - std::prev(reservation)->first < std::prev(reservation)->second.size) {
        const uint32_t start = std::prev(reservation)->first;
        const Reservation &r = std::prev(reservation)->second;
        const size_t i = (page - start) / kPage;
        size_t j = i;
        while (j < r.pages.size() && r.pages[j] == r.pages[i])
            ++j;
        fields[1] = start;
        fields[2] = r.protect;
        fields[3] = uint32_t(j - i) * kPage;
        fields[4] = r.pages[i] ? kMemCommit : kMemReserve;
        fields[5] = r.pages[i];
    } else if (module) {
        fields[1] = module->base;
        fields[3] = module->base + module->size - page;
        fields[6] = kMemImage;
    } else if (page < kLowest) {
        markFree(kLowest);
    } else if (_arena->freeBlock(page, freeStart, freeSize) && freeStart <= page &&
               page + kPage <= freeStart + freeSize) {
        markFree(std::min((freeStart + freeSize) & ~(kPage - 1), end));
    } else if (!c.valid(page, 1)) {
        markFree(end);
    }
    for (uint32_t i = 0; i < 7; ++i)
        c.write32(info + 4 * i, fields[i]);
    return kInfoSize;
}

// CreateThread's stack, by Microsoft's "Thread Stack Size": the EXE's
// reserve, unless the size asked is as large or larger, rounded up to 1 MB
// then; or, with STACK_SIZE_PARAM_IS_A_RESERVATION, the size asked, rounded
// up to 64 KB, but under 2000 and earlier, taken to lack the flag (guessed).
uint32_t Win32Process::threadStackSize(uint32_t asked, uint32_t flags) const {
    const Module *exe = exeModule();
    const uint64_t header = exe && exe->image.stackReserve ? exe->image.stackReserve : kThreadStackSize;
    uint64_t reserve = std::clamp<uint64_t>(roundUp(header, kGranularity), kGranularity, kMostMainStack);
    const WindowsVersion *v = _windowsVersion;
    const bool takesReservation = !v || (v->nt() && (v->major > 5 || (v->major == 5 && v->minor >= 1)));
    if ((flags & kStackIsReservation) && takesReservation && asked)
        reserve = roundUp(asked, kGranularity);
    else if (asked >= reserve)
        reserve = roundUp(asked, 1u << 20);
    // Past the address space there's no room, and creating the thread fails.
    return uint32_t(std::min<uint64_t>(reserve, kProfileMemorySize));
}

// The main thread's stack, which the constructor made before the EXE was
// known: made again as large as its header asks, rounded up to 64 KB, up
// to 256 MB, if nothing is on it yet.
void Win32Process::sizeMainStack(const Module &exe) {
    if (!_memoryProfile || !exe.image.stackReserve)
        return;
    const uint64_t asked =
        std::clamp<uint64_t>(roundUp(exe.image.stackReserve, kGranularity), kGranularity, kMostMainStack);
    const uint32_t bottom = _cpu.read32(_tib + 8);
    if (asked == _stackTop - bottom || _cpu.reg[Cpu::ESP] != _stackTop - 16)
        return;
    const uint32_t stack = _arena->alloc(uint32_t(asked), kGranularity);
    if (!stack)
        return;
    // Stacks made at the top come in one block with the thread's blocks, which stay.
    if (_arena->size(bottom) == kStackSize)
        _arena->free(bottom);
    _stackTop = stack + uint32_t(asked);
    _cpu.write32(_tib + 0x04, _stackTop);
    _cpu.write32(_tib + 0x08, stack);
    _cpu.setStack(_stackTop - 16);
}

} // namespace reluva::x86
