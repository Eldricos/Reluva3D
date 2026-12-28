// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/dos/interrupt21.h"

#include "common/text.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <system_error>
#include <utility>

namespace reluva::dos {

namespace {

using Cpu = x86::Cpu;

constexpr uint8_t kDos = 0x21;
constexpr uint8_t kMultiplex = 0x2f;
constexpr size_t kPathMax = 128;
constexpr size_t kSearchesKept = 256; // searches a program may still go on with; the oldest go first

// The DTA's layout for a search (DOS's own for 15h on; its first 21
// bytes are DOS's to use, here a mark and the search's id).
constexpr uint32_t kDtaMark = 0;
constexpr uint32_t kDtaId = 1;
constexpr uint32_t kDtaAttributes = 0x15;
constexpr uint32_t kDtaTime = 0x16;
constexpr uint32_t kDtaDate = 0x18;
constexpr uint32_t kDtaSize = 0x1a;
constexpr uint32_t kDtaName = 0x1e;
constexpr uint32_t kDtaLength = 0x2b;
constexpr uint8_t kMark = 'R';

uint16_t low(uint32_t v) {
    return uint16_t(v);
}

void setLow(Caller &caller, int r, uint16_t v) {
    caller.reg(r) = (caller.reg(r) & 0xffff0000u) | v;
}

void setAl(Caller &caller, uint8_t v) {
    caller.reg(Cpu::EAX) = (caller.reg(Cpu::EAX) & 0xffffff00u) | v;
}

void put16(uint8_t *at, uint16_t v) {
    at[0] = uint8_t(v);
    at[1] = uint8_t(v >> 8);
}

void put32(uint8_t *at, uint32_t v) {
    put16(at, uint16_t(v));
    put16(at + 2, uint16_t(v >> 16));
}

} // namespace

bool CpuCaller::retry() {
    if (!_retries)
        return false;
    _cpu.eip -= 2;
    _cpu.eflags |= Cpu::IF;
    return true;
}

// The console's next key, taken: its character, or an extended key's 0
// and then, at the next read, its scan code, as DOS gives them.
bool Interrupt21::consoleKey(Caller &caller, uint8_t &c) {
    if (_pendingScan) {
        c = std::exchange(_pendingScan, uint8_t(0));
        return true;
    }
    uint16_t k = 0;
    if (!key || !key(caller, k, true))
        return false;
    c = uint8_t(k);
    if (!c)
        _pendingScan = uint8_t(k >> 8);
    return true;
}

std::span<uint8_t> Interrupt21::memory(Caller &caller, int segment, uint32_t offset, uint32_t size) const {
    const uint64_t at = uint64_t(caller.base(segment)) + offset;
    if (at + size > caller.memory().size())
        return {};
    return {caller.memory().data() + at, size};
}

std::optional<std::string> Interrupt21::string(Caller &caller, int segment, uint32_t offset) const {
    std::string s;
    for (uint32_t i = 0; i < kPathMax; ++i) {
        const std::span<uint8_t> c = memory(caller, segment, offset + i, 1);
        if (c.empty())
            return std::nullopt;
        if (!c[0])
            return s;
        s += char(c[0]);
    }
    return std::nullopt;
}

void Interrupt21::writeConsole(std::string_view text) const {
    if (screen)
        screen(text);
    if (output)
        output(text);
}

void Interrupt21::fail(Caller &caller, int error) {
    _lastError = error;
    setLow(caller, Cpu::EAX, uint16_t(error));
    caller.flags() |= Cpu::CF;
}

void Interrupt21::succeed(Caller &caller) {
    caller.flags() &= ~Cpu::CF;
}

void Interrupt21::give(Caller &caller, int64_t result) {
    if (result < 0) {
        fail(caller, int(-result));
        return;
    }
    // AX for DOS; EAX whole for a count of more than 64K bytes.
    caller.reg(Cpu::EAX) = uint32_t(result);
    succeed(caller);
}

bool Interrupt21::interrupt(Cpu &cpu, uint8_t vector) {
    CpuCaller caller(cpu, true); // an INT, for console input to wait at
    return serve(caller, vector, false);
}

bool Interrupt21::realInterrupt(Cpu &cpu, uint8_t vector) {
    CpuCaller caller(cpu);
    return serve(caller, vector, true);
}

bool Interrupt21::serve(Caller &caller, uint8_t vector, bool real) {
    const bool wasReal = std::exchange(_real, real);
    const bool done = serveFunction(caller, vector);
    _real = wasReal;
    return done;
}

bool Interrupt21::serveFunction(Caller &caller, uint8_t vector) {
    if (vector == kMultiplex)
        return true; // nothing resident answers: AX as it was
    if (vector != kDos)
        return false;
    const auto ah = uint8_t(caller.reg(Cpu::EAX) >> 8);
    if (!function(caller, ah)) {
        if (onUnsupported)
            onUnsupported(ah, uint8_t(caller.reg(Cpu::EAX)));
        fail(caller, kInvalidFunction);
    }
    return true;
}

bool Interrupt21::findNext(Caller &caller, uint32_t id) {
    const auto it = _searches.find(id);
    if (it == _searches.end() || it->second.next >= it->second.found.size())
        return false;
    const Files::Found &f = it->second.found[it->second.next++];
    const uint64_t at = uint64_t(_dta.base) + _dta.offset;
    if (at + kDtaLength > caller.memory().size())
        return false;
    uint8_t *d = caller.memory().data() + at;
    d[kDtaMark] = kMark;
    put32(d + kDtaId, id);
    d[kDtaAttributes] = f.attributes;
    put16(d + kDtaTime, f.time);
    put16(d + kDtaDate, f.date);
    put32(d + kDtaSize, f.size);
    std::memset(d + kDtaName, 0, 13);
    std::memcpy(d + kDtaName, f.name.data(), std::min<size_t>(f.name.size(), 12));
    return true;
}

bool Interrupt21::function(Caller &caller, uint8_t ah) {
    const uint32_t eax = caller.reg(Cpu::EAX);
    const uint32_t ebx = caller.reg(Cpu::EBX);
    // In real mode, offsets and counts are 16 bits; the upper halves are the protected-mode caller's.
    const uint32_t mask = _real ? 0xffffu : 0xffffffffu;
    const uint32_t ecx = caller.reg(Cpu::ECX) & mask;
    const uint32_t edx = caller.reg(Cpu::EDX) & mask;
    const uint32_t esi = caller.reg(Cpu::ESI) & mask;
    const uint32_t edi = caller.reg(Cpu::EDI) & mask;
    const auto al = uint8_t(eax);
    const auto pathAt = [&](int segment, uint32_t offset) -> std::optional<std::string> {
        return string(caller, segment, offset);
    };
    switch (ah) {
    case 0x00: // the program's end, as 4Ch with 0
    case 0x4c: {
        Cpu *cpu = caller.cpu32(); // the real-mode kernel ends its own programs
        if (!cpu)
            return false;
        if (onExit && onExit(*cpu, ah == 0 ? 0 : al))
            return true;
        _exitCode = ah == 0 ? 0 : al;
        _files.closeAll();
        cpu->yield();
        return true;
    }
    case 0x4b: { // EXEC: DS:EDX the program, ES:EBX the block
        if (!caller.cpu32())
            return false;
        if (al != 0x00) { // loading without running, and overlays
            if (onUnsupported)
                onUnsupported(ah, al);
            fail(caller, kInvalidFunction);
            return true;
        }
        const auto program = pathAt(Cpu::kDs, edx);
        const std::span<uint8_t> block = memory(caller, Cpu::kEs, ebx, _real ? 6 : pharLapExec ? 12 : 8);
        if (!program || block.empty() || !exec) {
            fail(caller, !exec ? kInvalidFunction : kPathNotFound);
            return true;
        }
        // From real mode its environment is a segment and its tail a
        // 16:16 pointer *(published)*; from protected mode, as DOS/4GW
        // takes it, a selector and a 16:32 pointer, the tail's offset
        // first *(inferred)*.
        Exec e;
        e.program = *program;
        const uint16_t environment = uint16_t(block[0] | block[1] << 8);
        uint32_t tail = 0;
        bool reached = true;
        if (_real) {
            if (environment)
                e.environment = uint32_t(environment) << 4;
            tail = uint32_t(block[4] | block[5] << 8) * 16 + uint32_t(block[2] | block[3] << 8);
        } else {
            const auto dword = [&](size_t at) {
                return uint32_t(block[at] | block[at + 1] << 8 | block[at + 2] << 16) | uint32_t(block[at + 3]) << 24;
            };
            // Phar Lap's: the environment at the selector at 4 and the
            // offset at 0, the tail's at 0Ah and 6 *(from the code)*.
            const uint16_t environmentSelector = pharLapExec ? uint16_t(block[4] | block[5] << 8) : environment;
            uint32_t base = 0;
            if (environmentSelector && (reached = selectorBase && selectorBase(environmentSelector, base)))
                e.environment = base + (pharLapExec ? dword(0) : 0);
            const uint32_t offset = pharLapExec ? dword(6) : dword(2);
            const uint16_t selector =
                pharLapExec ? uint16_t(block[10] | block[11] << 8) : uint16_t(block[6] | block[7] << 8);
            reached = reached && selectorBase && selectorBase(selector, base);
            tail = base + offset;
        }
        const std::span<uint8_t> all = caller.memory();
        if (!reached || tail >= all.size()) {
            fail(caller, kInvalidFunction);
            return true;
        }
        const size_t length = std::min<size_t>({all[tail], 126, all.size() - tail - 1});
        e.tail.assign(reinterpret_cast<const char *>(all.data() + tail + 1), length);
        if (const int error = exec(*caller.cpu32(), e))
            fail(caller, error);
        return true;
    }
    case 0x02: // a character out
        writeConsole(std::string(1, char(edx)));
        setAl(caller, uint8_t(edx));
        return true;
    case 0x01: // a key, waited for: echoed (01h) or not (07h, 08h)
    case 0x07:
    case 0x08: {
        uint8_t c = 0;
        if (!consoleKey(caller, c) && caller.retry())
            return true; // again once an interrupt has come
        if (ah == 0x01 && c)
            writeConsole(std::string(1, char(c)));
        setAl(caller, c);
        return true;
    }
    case 0x06: // direct console: DL out, or FFh to read a key if one is waiting (ZF clear)
        if (uint8_t(edx) == 0xff) {
            uint8_t c = 0;
            const bool got = consoleKey(caller, c);
            setAl(caller, c);
            if (got)
                caller.flags() &= ~Cpu::ZF;
            else
                caller.flags() |= Cpu::ZF;
        } else {
            writeConsole(std::string(1, char(edx)));
            setAl(caller, uint8_t(edx));
        }
        return true;
    case 0x09: { // a string to its '$'
        std::string s;
        for (uint32_t i = 0; i < 0x10000; ++i) {
            const std::span<uint8_t> c = memory(caller, Cpu::kDs, edx + i, 1);
            if (c.empty() || c[0] == '$')
                break;
            s += char(c[0]);
        }
        writeConsole(s);
        setAl(caller, '$');
        return true;
    }
    case 0x0b: { // whether a key is waiting at the console: FFh if one is
        uint16_t k = 0;
        setAl(caller, _pendingScan || (key && key(caller, k, false)) ? 0xff : 0);
        return true;
    }
    case 0x0c: { // the keys waiting thrown away, then AL's input function
        const uint8_t al = uint8_t(caller.reg(Cpu::EAX));
        _pendingScan = 0;
        if (flushKeys)
            flushKeys(caller);
        if (al != 0x01 && al != 0x06 && al != 0x07 && al != 0x08)
            return al != 0x0a; // 0Ah's line input isn't supported; others input nothing
        caller.reg(Cpu::EAX) = (caller.reg(Cpu::EAX) & 0xffff00ffu) | uint32_t(al) << 8;
        return function(caller, al);
    }
    case 0x0d: // the disks' buffers written: they always are
        return true;
    case 0x0e: // the current drive, and how many there are
        _files.setDrive(char('A' + std::min<uint8_t>(uint8_t(edx), 25)));
        setAl(caller, 26);
        return true;
    case 0x19:
        setAl(caller, uint8_t(_files.drive() - 'A'));
        return true;
    case 0x1a: // the DTA: DS:EDX
        _dta = {caller.segment(Cpu::kDs), caller.base(Cpu::kDs), edx};
        return true;
    case 0x2f:
        caller.setSegment(Cpu::kEs, _dta.selector, _dta.base);
        caller.reg(Cpu::EBX) = _dta.offset;
        return true;
    case 0x25: { // an interrupt's handler: DS:EDX, through its gate
        Cpu *cpu = caller.cpu32();
        if (_real || !cpu)
            return false; // real mode's vectors are DPMI's 0201h, or the real-mode kernel's
        if (setVector) {
            setVector(*cpu, al, caller.segment(Cpu::kDs), edx);
        } else {
            _vectors[al] = {caller.segment(Cpu::kDs), caller.base(Cpu::kDs), edx};
            cpu->setGate(al, {caller.segment(Cpu::kDs), edx, true, false});
        }
        return true;
    }
    case 0x35:
        if (_real || !caller.cpu32())
            return false;
        if (getVector) {
            uint16_t selector = 0;
            uint32_t base = 0;
            uint32_t offset = 0;
            getVector(al, selector, base, offset);
            caller.setSegment(Cpu::kEs, selector, base);
            caller.reg(Cpu::EBX) = offset;
        } else {
            caller.setSegment(Cpu::kEs, _vectors[al].selector, _vectors[al].base);
            caller.reg(Cpu::EBX) = _vectors[al].offset;
        }
        return true;
    case 0x2a: { // the date: CX the year, DH the month, DL the day, AL the weekday (0 Sunday)
        const pc::Cmos::DateTime t = clock ? clock() : pc::Cmos::DateTime{};
        using namespace std::chrono;
        const year_month_day ymd(year(t.year), month(unsigned(t.month)), day(unsigned(t.day)));
        setAl(caller, uint8_t(weekday(sys_days(ymd)).c_encoding()));
        setLow(caller, Cpu::ECX, uint16_t(t.year));
        setLow(caller, Cpu::EDX, uint16_t(t.month << 8 | t.day));
        return true;
    }
    case 0x2c: { // the time: CH hours, CL minutes, DH seconds, DL hundredths
        if (hundredths) {
            const uint32_t h = hundredths() % 8640000;
            setLow(caller, Cpu::ECX, uint16_t((h / 360000) << 8 | (h / 6000 % 60)));
            setLow(caller, Cpu::EDX, uint16_t((h / 100 % 60) << 8 | (h % 100)));
            return true;
        }
        const pc::Cmos::DateTime t = clock ? clock() : pc::Cmos::DateTime{};
        setLow(caller, Cpu::ECX, uint16_t(t.hour << 8 | t.minute));
        setLow(caller, Cpu::EDX, uint16_t(t.second << 8));
        return true;
    }
    case 0x2b: // setting them: taken, the machine's clock unchanged
    case 0x2d:
        setAl(caller, 0);
        return true;
    case 0x30: // the version: AL major, AH minor; BH the OEM, BL:CX a serial number
        setLow(caller, Cpu::EAX, uint16_t(versionMinor << 8 | versionMajor));
        setLow(caller, Cpu::EBX, 0);
        setLow(caller, Cpu::ECX, 0);
        return true;
    case 0x37: // the switch character, '/'; DOS 5's setting it is taken and kept to none *(published)*
        if (al == 0x00) {
            setAl(caller, 0);
            caller.reg(Cpu::EDX) = (caller.reg(Cpu::EDX) & 0xffffff00u) | '/';
        } else if (al != 0x01) {
            return false;
        }
        return true;
    case 0x33: // Ctrl+Break's checking: off; the boot drive C
        if (al == 0x00)
            caller.reg(Cpu::EDX) = (edx & 0xffffff00u);
        else if (al == 0x05)
            caller.reg(Cpu::EDX) = (edx & 0xffffff00u) | 3;
        else if (al == 0x06) { // the true version: BL major, BH minor, DL's revision 0, DH's flags none *(published)*
            setLow(caller, Cpu::EBX, uint16_t(versionMinor << 8 | versionMajor));
            setLow(caller, Cpu::EDX, 0);
        } else if (al != 0x01)
            return false;
        return true;
    case 0x38: {     // the country's conventions, the United States' *(published)*: 34 bytes at DS:EDX
        if (al != 0) // setting the country: not supported
            return false;
        const std::span<uint8_t> info = memory(caller, Cpu::kDs, edx, 34);
        if (info.empty())
            return false;
        std::fill(info.begin(), info.end(), 0);
        info[0] = 0;   // the date as month, day, year
        info[2] = '$'; // the currency's symbol
        info[7] = ',';
        info[9] = '.';
        info[11] = '-';
        info[13] = ':';
        info[15] = 0; // the symbol before the amount, no space
        info[16] = 2; // the cents' digits
        info[17] = 0; // a 12-hour clock
        info[22] = ',';
        setLow(caller, Cpu::EBX, 1);
        succeed(caller);
        return true;
    }
    case 0x1c: { // DL's drive (0 the current), as 36h has it; FFh in AL if there's none
        const uint8_t number = uint8_t(edx);
        const char drive = number == 0 ? _files.drive() : char('A' + number - 1);
        if (drive > 'Z' || (driveKind ? driveKind(drive) : Drive::kLocal) == Drive::kNone) {
            setAl(caller, 0xff);
            return true;
        }
        // DS:BX, the media byte, isn't given: there's no segment of DOS's
        // to point it into. A program asking whether a drive is there,
        // as the ones seen do, doesn't read it.
        setAl(caller, 32);
        setLow(caller, Cpu::ECX, 512);
        setLow(caller, Cpu::EDX, 0xffff);
        return true;
    }
    case 0x36: // a drive's free space: 512 MB of 1 GB, in clusters of 32 sectors
        setLow(caller, Cpu::EAX, 32);
        setLow(caller, Cpu::EBX, 0x8000);
        setLow(caller, Cpu::ECX, 512);
        setLow(caller, Cpu::EDX, 0xffff);
        return true;
    case 0x39:
    case 0x3a:
    case 0x3b:
    case 0x3c:
    case 0x3d:
    case 0x41:
    case 0x43:
    case 0x4e:
    case 0x5b: {
        const auto path = pathAt(Cpu::kDs, edx);
        if (!path) {
            fail(caller, kPathNotFound);
            return true;
        }
        switch (ah) {
        case 0x39:
            give(caller, _files.makeFolder(*path));
            break;
        case 0x3a:
            give(caller, _files.removeFolder(*path));
            break;
        case 0x3b:
            if (_files.setFolder(*path))
                succeed(caller);
            else
                fail(caller, kPathNotFound);
            break;
        case 0x3c: // the attributes in CX aren't kept
            give(caller, _files.open(*path, Files::kReadWrite, true));
            break;
        case 0x3d: // AL's sharing bits aren't kept
            give(caller, _files.open(*path, al & 3, false));
            break;
        case 0x41:
            give(caller, _files.remove(*path));
            break;
        case 0x43: {
            uint8_t attributes = 0;
            const int result = _files.attributes(*path, attributes);
            if (result < 0) {
                fail(caller, -result);
            } else if (al == 0) {
                setLow(caller, Cpu::ECX, attributes);
                succeed(caller);
            } else if (al == 1) {
                succeed(caller); // setting them changes nothing on the host
            } else {
                return false;
            }
            break;
        }
        case 0x4e: { // find the first match into the DTA
            if (_searches.size() >= kSearchesKept)
                _searches.erase(_searches.begin());
            const uint32_t id = _nextSearch++;
            _searches[id] = {_files.list(*path, uint8_t(ecx)), 0};
            if (findNext(caller, id)) {
                succeed(caller);
            } else {
                _searches.erase(id);
                const std::string whole = _files.fullPath(*path);
                const auto folder = _files.hostPath(whole.substr(0, whole.rfind('\\') + 1), false);
                std::error_code ec;
                fail(caller, folder && std::filesystem::is_directory(*folder, ec) ? kNoMoreFiles : kPathNotFound);
            }
            break;
        }
        default: // 5Bh
            give(caller, _files.createNew(*path));
            break;
        }
        return true;
    }
    case 0x4f: { // the next, by the id the DTA keeps
        const uint64_t at = uint64_t(_dta.base) + _dta.offset;
        uint32_t id = 0;
        if (at + kDtaLength <= caller.memory().size() && caller.memory()[at + kDtaMark] == kMark)
            std::memcpy(&id, caller.memory().data() + at + kDtaId, 4);
        if (findNext(caller, id)) {
            succeed(caller);
        } else {
            _searches.erase(id);
            fail(caller, kNoMoreFiles);
        }
        return true;
    }
    case 0x3e:
        give(caller, low(ebx) < Files::kFirstHandle ? 0 : _files.close(low(ebx)));
        return true;
    case 0x3f: { // read ECX bytes to DS:EDX
        const uint16_t handle = low(ebx);
        if (handle < Files::kFirstHandle) { // the console's input: nothing waiting
            give(caller, handle <= 4 ? 0 : -kBadHandle);
            return true;
        }
        const std::span<uint8_t> to = memory(caller, Cpu::kDs, edx, ecx);
        give(caller, to.empty() && ecx ? -kAccessDenied : _files.read(handle, to));
        return true;
    }
    case 0x40: { // write ECX bytes from DS:EDX
        const uint16_t handle = low(ebx);
        const std::span<uint8_t> from = memory(caller, Cpu::kDs, edx, ecx);
        if (from.empty() && ecx) {
            fail(caller, kAccessDenied);
            return true;
        }
        if (handle < Files::kFirstHandle) {
            if (handle == 1 || handle == 2)
                writeConsole(std::string_view(reinterpret_cast<const char *>(from.data()), from.size()));
            give(caller, int64_t(from.size()));
            return true;
        }
        give(caller, _files.write(handle, from));
        return true;
    }
    case 0x42: { // move a file's position by CX:DX: where it is in DX:AX
        const auto offset = int32_t(uint32_t(low(ecx)) << 16 | low(edx));
        const int64_t at = _files.seek(low(ebx), al == 0 ? int64_t(uint32_t(offset)) : offset, al);
        if (at < 0) {
            fail(caller, int(-at));
            return true;
        }
        caller.reg(Cpu::EAX) = uint32_t(at) & 0xffff;
        setLow(caller, Cpu::EDX, uint16_t(uint64_t(at) >> 16));
        succeed(caller);
        return true;
    }
    case 0x44: { // IOCTL
        const uint16_t handle = low(ebx);
        switch (al) {
        case 0x00: { // what a handle is: a file on its drive, or a device
            static constexpr uint16_t kDevices[] = {0x80d3, 0x80d3, 0x80d3, 0x80c0, 0xa8c0}; // CON, AUX, PRN
            if (handle < Files::kFirstHandle) {
                setLow(caller, Cpu::EDX, kDevices[handle]);
                succeed(caller);
            } else if (_files.isNul(handle)) {
                setLow(caller, Cpu::EDX, 0x8084); // a device, NUL *(published)*
                succeed(caller);
            } else if (_files.isOpen(handle)) {
                setLow(caller, Cpu::EDX, uint16_t(_files.drive() - 'A'));
                succeed(caller);
            } else {
                fail(caller, kBadHandle);
            }
            return true;
        }
        case 0x01: // a device's information set: taken
            succeed(caller);
            return true;
        case 0x08:   // whether a drive is removable: none is
        case 0x09:   // whether it's on a network: a CD's under MSCDEX is (DX's bit 12)
        case 0x0e: { // the letter a drive was last used by: AL 0, as each has only one
            const uint8_t number = uint8_t(ebx);
            const char drive = number == 0 ? _files.drive() : char('A' + number - 1);
            const Drive kind = driveKind ? driveKind(drive) : Drive::kLocal;
            if (kind == Drive::kNone || drive > 'Z') {
                fail(caller, kInvalidDrive);
                return true;
            }
            if (al == 0x0e)
                setAl(caller, 0);
            else if (al == 0x08)
                setLow(caller, Cpu::EAX, kind == Drive::kCd ? 0 : 1);
            else
                setLow(caller, Cpu::EDX, kind == Drive::kCd ? 0x1000 : 0);
            succeed(caller);
            return true;
        }
        default:
            return false;
        }
    }
    case 0x45:
        give(caller, _files.duplicate(low(ebx)));
        return true;
    case 0x46:
        give(caller, _files.duplicateTo(low(ebx), low(ecx)));
        return true;
    case 0x60: { // TRUENAME: DS:ESI's path made whole, in capitals, to ES:EDI's 128 bytes *(published)*
        const auto path = pathAt(Cpu::kDs, esi);
        if (!path) {
            fail(caller, kPathNotFound);
            return true;
        }
        const std::string whole = text::toUpper(_files.fullPath(*path));
        const std::span<uint8_t> to = memory(caller, Cpu::kEs, edi, uint32_t(whole.size() + 1));
        if (to.empty() || whole.size() >= 128) {
            fail(caller, kPathNotFound);
            return true;
        }
        std::ranges::copy(whole, to.begin());
        to[whole.size()] = 0;
        succeed(caller);
        return true;
    }
    case 0x47: { // a drive's current folder, without its drive and first backslash, to DS:ESI
        const auto drive = char('A' + uint8_t(edx) - 1);
        std::string folder;
        const std::string &current = _files.folder();
        if ((!uint8_t(edx) || drive == current[0]) && current.size() > 3)
            folder = current.substr(3, current.size() - 4);
        const std::span<uint8_t> to = memory(caller, Cpu::kDs, esi, uint32_t(folder.size() + 1));
        if (to.empty()) {
            fail(caller, kAccessDenied);
            return true;
        }
        std::ranges::copy(folder, to.begin());
        to[folder.size()] = 0;
        setLow(caller, Cpu::EAX, 0x0100);
        succeed(caller);
        return true;
    }
    case 0x4d: // the last child's end and code, once
        setLow(caller, Cpu::EAX, _childReturn);
        _childReturn = 0;
        succeed(caller);
        return true;
    case 0x56: { // rename DS:EDX to ES:EDI
        const auto from = pathAt(Cpu::kDs, edx);
        const auto to = pathAt(Cpu::kEs, edi);
        if (!from || !to)
            fail(caller, kPathNotFound);
        else
            give(caller, _files.rename(*from, *to));
        return true;
    }
    case 0x57: { // a file's time (CX) and date (DX)
        uint16_t time = 0;
        uint16_t date = 0;
        if (al == 0) {
            const int result = _files.fileTime(low(ebx), time, date);
            if (result < 0) {
                fail(caller, -result);
                return true;
            }
            setLow(caller, Cpu::ECX, time);
            setLow(caller, Cpu::EDX, date);
            succeed(caller);
        } else if (al == 1) {
            const int result = _files.setFileTime(low(ebx), low(ecx), low(edx));
            if (result < 0)
                fail(caller, -result);
            else
                succeed(caller);
        } else {
            return false;
        }
        return true;
    }
    case 0x59: // the last error: its class, action and locus as DOS's for a file's *(guessed)*
        setLow(caller, Cpu::EAX, uint16_t(_lastError));
        setLow(caller, Cpu::EBX, 0x0d01); // class 13 (not found), action 1 (retry)
        setLow(caller, Cpu::ECX, uint16_t((caller.reg(Cpu::ECX) & 0x00ff) | 0x0200)); // locus 2 (block device)
        return true;
    case 0x68: // a file's buffers written: they always are
        give(caller, _files.isOpen(low(ebx)) ? 0 : -kBadHandle);
        return true;
    case 0x6c: { // open or make DS:ESI, by DX's actions: CX says what was done
        const auto path = pathAt(Cpu::kDs, esi);
        if (!path) {
            fail(caller, kPathNotFound);
            return true;
        }
        const uint16_t action = low(edx);
        const auto host = _files.hostPath(*path, false);
        std::error_code ec;
        const bool exists = host && std::filesystem::is_regular_file(*host, ec);
        int result = 0;
        uint16_t done = 0;
        if (exists && (action & 0x0f) == 1) {
            result = _files.open(*path, low(ebx) & 3, false);
            done = 1;
        } else if (exists && (action & 0x0f) == 2) {
            result = _files.open(*path, Files::kReadWrite, true);
            done = 3;
        } else if (!exists && (action & 0xf0) == 0x10) {
            result = _files.open(*path, Files::kReadWrite, true);
            done = 2;
        } else {
            result = exists ? -kFileExists : -kFileNotFound;
        }
        give(caller, result);
        if (result >= 0)
            setLow(caller, Cpu::ECX, done);
        return true;
    }
    default:
        return false;
    }
}

void Interrupt21::sync(SavedState &s) {
    s.part("interrupt 21h");
    s.io(_exitCode);
    s.io(_childReturn);
    s.io(_lastError);
    for (Vector &v : _vectors) {
        s.io(v.selector);
        s.io(v.base);
        s.io(v.offset);
    }
    s.io(_dta.selector);
    s.io(_dta.base);
    s.io(_dta.offset);
    uint32_t searches = uint32_t(_searches.size());
    s.io(searches);
    if (s.isLoading()) {
        _searches.clear();
        if (searches > s.remaining())
            s.fail("more searches than the state holds");
    }
    auto it = _searches.begin();
    for (uint32_t i = 0; i < searches && !s.error(); ++i) {
        uint32_t id = 0;
        Search search;
        if (!s.isLoading()) {
            id = it->first;
            search = it->second;
            ++it;
        }
        s.io(id);
        uint64_t next = search.next;
        s.io(next);
        search.next = size_t(next);
        uint32_t found = uint32_t(search.found.size());
        s.io(found);
        if (s.isLoading()) {
            if (found > s.remaining()) {
                s.fail("a search longer than the state");
                break;
            }
            search.found.assign(found, Files::Found{});
        }
        for (Files::Found &f : search.found) {
            s.io(f.name);
            s.io(f.attributes);
            s.io(f.time);
            s.io(f.date);
            s.io(f.size);
        }
        if (s.isLoading())
            _searches[id] = std::move(search);
    }
    s.io(_nextSearch);
}

} // namespace reluva::dos
