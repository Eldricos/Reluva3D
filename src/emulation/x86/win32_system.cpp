// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// KERNEL32's system information, timing, synchronisation and date and time
// text, as Microsoft documents them. The program's threads take turns,
// giving way only at Sleep, so critical sections have nothing to guard,
// and a wait on an event finds it signalled unless it's tracked
// (Win32Process::trackEvent). Host threads (win32_threads.cpp) put
// stand-ins of their own in place of these.

#include "common/text.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorBufferOverflow = 111;
constexpr uint32_t kErrorInsufficientBuffer = 122;
constexpr uint32_t kEventHandles = 0x7fd00000;

struct SystemTime { // SYSTEMTIME
    int year;
    int month;
    int dayOfWeek;
    int day;
    int hour;
    int minute;
    int second;
};

SystemTime now() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return {tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_wday, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec};
}

SystemTime readSystemTime(Cpu &c, uint32_t p) {
    return {c.read16(p),     c.read16(p + 2),  c.read16(p + 4), c.read16(p + 6),
            c.read16(p + 8), c.read16(p + 10), c.read16(p + 12)};
}

const char *const kDays[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
const char *const kMonths[] = {"January", "February", "March",     "April",   "May",      "June",
                               "July",    "August",   "September", "October", "November", "December"};

// A date or time picture (English (United States)'s names): d dd ddd dddd,
// M MM MMM MMMM, y yy yyyy, h hh H HH, m mm, s ss, t tt, and text in
// single quotes.
std::string formatPicture(const std::string &picture, const SystemTime &t) {
    std::string out;
    auto number = [&](int v, int width) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "%0*d", width, v);
        out += buf;
    };
    for (size_t i = 0; i < picture.size();) {
        const char ch = picture[i];
        if (ch == '\'') {
            size_t end = picture.find('\'', i + 1);
            if (end == std::string::npos)
                end = picture.size();
            out += picture.substr(i + 1, end - i - 1);
            i = end + 1;
            continue;
        }
        size_t n = 1;
        while (i + n < picture.size() && picture[i + n] == ch)
            ++n;
        const int count = int(n);
        const int hour12 = t.hour % 12 == 0 ? 12 : t.hour % 12;
        switch (ch) {
        case 'd':
            if (count <= 2)
                number(t.day, count);
            else
                out += count == 3 ? std::string(kDays[t.dayOfWeek % 7], 3) : kDays[t.dayOfWeek % 7];
            break;
        case 'M':
            if (count <= 2)
                number(t.month, count);
            else
                out += count == 3 ? std::string(kMonths[(t.month + 11) % 12], 3) : kMonths[(t.month + 11) % 12];
            break;
        case 'y':
            if (count <= 2)
                number(t.year % 100, count);
            else
                number(t.year, 4);
            break;
        case 'h':
            number(hour12, std::min(count, 2));
            break;
        case 'H':
            number(t.hour, std::min(count, 2));
            break;
        case 'm':
            number(t.minute, std::min(count, 2));
            break;
        case 's':
            number(t.second, std::min(count, 2));
            break;
        case 't':
            out += count == 1 ? (t.hour < 12 ? "A" : "P") : (t.hour < 12 ? "AM" : "PM");
            break;
        default:
            out.append(n, ch);
            break;
        }
        i += n;
    }
    return out;
}

// The host's local time against UTC, in seconds (daylight saving as now).
int64_t localOffset() {
    const std::time_t t = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &t);
#else
    gmtime_r(&t, &utc);
#endif
    utc.tm_isdst = -1;
    return int64_t(t) - int64_t(std::mktime(&utc));
}

// SYSTEMTIME's eight words: year, month, day of the week (0 Sunday), day,
// hour, minute, second, milliseconds.
void writeSystemTime(Cpu &c, uint32_t p, const std::tm &t, int milliseconds) {
    const int fields[8] = {t.tm_year + 1900, t.tm_mon + 1, t.tm_wday, t.tm_mday,
                           t.tm_hour,        t.tm_min,     t.tm_sec,  milliseconds};
    for (uint32_t i = 0; i < 8; ++i)
        c.write16(p + 2 * i, uint16_t(fields[i]));
}

// FILETIME's 100 ns units since 1601, from and to the Unix epoch.
constexpr uint64_t kUnixEpochTicks = 116444736000000000ull;

} // namespace

void Win32Process::addSystemStandIns() {
    const char *k = "KERNEL32.dll";
    // SHGetSpecialFolderLocation(window, folder, list*) and
    // SHGetPathFromIDListA(list, path): the special folders as Windows XP
    // lays them out on C:, the list a block holding the folder's number.
    const auto specialFolder = [](uint32_t folder) -> std::string_view {
        switch (folder) {
        case 0x00:
            return "C:\\Documents and Settings\\User\\Desktop"; // CSIDL_DESKTOP
        case 0x05:
            return "C:\\Documents and Settings\\User\\My Documents"; // CSIDL_PERSONAL
        case 0x1a:
            return "C:\\Documents and Settings\\User\\Application Data"; // CSIDL_APPDATA
        case 0x19:
            return "C:\\Documents and Settings\\All Users\\Desktop"; // CSIDL_COMMON_DESKTOPDIRECTORY
        case 0x23:
            return "C:\\Documents and Settings\\All Users\\Application Data"; // CSIDL_COMMON_APPDATA
        case 0x26:
            return "C:\\Program Files"; // CSIDL_PROGRAM_FILES
        case 0x2e:
            return "C:\\Documents and Settings\\All Users\\Documents"; // CSIDL_COMMON_DOCUMENTS
        default:
            return {};
        }
    };
    constexpr uint32_t kListMark = 0x4c444953; // "SIDL"
    stdcall("SHELL32.dll", "SHGetSpecialFolderLocation", 3, [this, specialFolder](Cpu &c) {
        const uint32_t folder = c.arg(1) & 0xff;
        if (specialFolder(folder).empty() || !c.valid(c.arg(2), 4))
            return 0x80004005u; // E_FAIL
        const uint32_t list = _arena->alloc(8);
        c.write32(list, kListMark);
        c.write32(list + 4, folder);
        c.write32(c.arg(2), list);
        return 0u;
    });
    stdcall("SHELL32.dll", "SHGetPathFromIDListA", 2, [specialFolder](Cpu &c) {
        if (!c.valid(c.arg(0), 8) || c.read32(c.arg(0)) != kListMark)
            return 0u;
        const std::string_view path = specialFolder(c.read32(c.arg(0) + 4));
        return !path.empty() && c.writeString(c.arg(1), std::string(path), 260) ? 1u : 0u;
    });
    constexpr uint32_t kEnglishUs = 0x0409;
    stdcall(k, "IsValidLocale", 2, [](Cpu &thread) { return thread.arg(0) == kEnglishUs ? 1u : 0u; });
    stdcall(k, "GetSystemDefaultLangID", 0, [](Cpu &) { return kEnglishUs; });
    stdcall(k, "GetUserDefaultLCID", 0, [](Cpu &) { return kEnglishUs; });
    // EnumSystemLocalesA(procedure, flags): the one locale there is, by its
    // number in hex, as the C runtime's setlocale looks for its own.
    stdcall(k, "EnumSystemLocalesA", 2, [this](Cpu &c) {
        if (!c.arg(0))
            return 0u;
        const uint32_t name = _arena->alloc(16);
        c.writeString(name, "00000409", 16);
        uint32_t ignored = 0;
        if (Error error = c.call(c.arg(0), {name}, ignored))
            c.abort(error.message);
        _arena->free(name);
        return 1u;
    });
    // FatalAppExitA(action, text): the run ends, saying why.
    stdcall(k, "FatalAppExitA", 2, [](Cpu &c) {
        c.abort("FatalAppExitA: " + (c.arg(1) ? c.string(c.arg(1)) : std::string()));
        return 0u;
    });
    // SHGetMalloc(IMalloc**): the shell's allocator, an IMalloc whose blocks
    // come from the process's memory; one for the process.
    stdcall("SHELL32.dll", "SHGetMalloc", 1, [this](Cpu &c) {
        if (!c.valid(c.arg(0), 4))
            return 0x80070057u; // E_INVALIDARG
        if (!_shellMalloc) {
            using Method = std::pair<const char *, Cpu::Native>;
            const Method methods[] = {
                {"QueryInterface",
                 [](Cpu &t) { // E_NOINTERFACE, but for what is this
                     if (t.valid(t.arg(2), 4))
                         t.write32(t.arg(2), 0);
                     t.reg[Cpu::EAX] = 0x80004002u;
                     return 12u;
                 }},
                {"AddRef",
                 [](Cpu &t) {
                     t.reg[Cpu::EAX] = 1;
                     return 4u;
                 }},
                {"Release",
                 [](Cpu &t) {
                     t.reg[Cpu::EAX] = 1;
                     return 4u;
                 }},
                {"Alloc",
                 [this](Cpu &t) {
                     t.reg[Cpu::EAX] = _arena->alloc(std::max(1u, t.arg(1)));
                     return 8u;
                 }},
                {"Realloc",
                 [this](Cpu &t) {
                     const uint32_t was = t.arg(1);
                     const uint32_t size = t.arg(2);
                     uint32_t now = size ? _arena->alloc(size) : 0;
                     if (was && now) {
                         const uint32_t keep = std::min(size, _arena->size(was));
                         std::memmove(t.memory().data() + now, t.memory().data() + was, keep);
                         t.noteWrite(now, keep);
                     }
                     if (was && (now || !size))
                         _arena->free(was);
                     t.reg[Cpu::EAX] = now;
                     return 12u;
                 }},
                {"Free",
                 [this](Cpu &t) {
                     _arena->free(t.arg(1));
                     t.reg[Cpu::EAX] = 0;
                     return 8u;
                 }},
                {"GetSize",
                 [this](Cpu &t) {
                     const uint32_t size = _arena->size(t.arg(1));
                     t.reg[Cpu::EAX] = size ? size : 0xffffffffu;
                     return 8u;
                 }},
                {"DidAlloc",
                 [this](Cpu &t) {
                     t.reg[Cpu::EAX] = _arena->size(t.arg(1)) ? 1u : 0u;
                     return 8u;
                 }},
                {"HeapMinimize",
                 [](Cpu &t) {
                     t.reg[Cpu::EAX] = 0;
                     return 4u;
                 }},
            };
            const uint32_t vtable = _arena->alloc(4 * uint32_t(std::size(methods)));
            for (uint32_t i = 0; i < std::size(methods); ++i)
                c.write32(vtable + 4 * i,
                          _cpu.addNative(std::string("SHELL32.dll!IMalloc::") + methods[i].first, methods[i].second));
            _shellMalloc = _arena->alloc(4);
            c.write32(_shellMalloc, vtable);
        }
        c.write32(c.arg(0), _shellMalloc);
        return 0u;
    });
    // ShellExecuteA: there's nothing to open things with, SE_ERR_NOASSOC.
    stdcall("SHELL32.dll", "ShellExecuteA", 6, [](Cpu &) { return 31u; });
    // ExtractIconA(instance, file, index): the icons are only numbers here.
    stdcall("SHELL32.dll", "ExtractIconA", 3, [](Cpu &) { return 0u; });
    // The input method: there's none, so text comes as keys.
    stdcall("IMM32.dll", "ImmIsIME", 1, [](Cpu &) { return 0u; });
    stdcall("IMM32.dll", "ImmGetContext", 1, [](Cpu &) { return 0u; });
    stdcall("IMM32.dll", "ImmReleaseContext", 2, [](Cpu &) { return 1u; });
    stdcall("IMM32.dll", "ImmGetOpenStatus", 1, [](Cpu &) { return 0u; });
    stdcall("IMM32.dll", "ImmGetDefaultIMEWnd", 1, [](Cpu &) { return 0u; });
    stdcall("IMM32.dll", "ImmAssociateContext", 2, [](Cpu &) { return 0u; });
    // The print spooler: there are no printers.
    const char *spooler = "WINSPOOL.DRV";
    stdcall(spooler, "EnumPrintersA", 7, [](Cpu &c) {
        for (const uint32_t p : {c.arg(5), c.arg(6)})
            if (c.valid(p, 4))
                c.write32(p, 0);
        return 1u;
    });
    stdcall(spooler, "OpenPrinterA", 3, [this](Cpu &) {
        setLastError(1801); // ERROR_INVALID_PRINTER_NAME
        return 0u;
    });
    for (const auto &[function, arguments] :
         {std::pair{"GetPrinterA", 5}, {"ClosePrinter", 1}, {"EnumJobsA", 8}, {"SetJobA", 5}})
        stdcall(spooler, function, arguments, [](Cpu &) { return 0u; });
    const auto localeInfo = [this](Cpu &thread, bool wide) {
        const uint32_t type = thread.arg(1) & 0xffff;
        std::string_view value;
        const uint32_t locale = thread.arg(0);
        if (locale != kEnglishUs && locale != 0x400 && locale != 0x800) {
            setLastError(87); // ERROR_INVALID_PARAMETER
            return 0u;
        }
        if (type >= 0x2a && type <= 0x37) {
            const bool abbreviated = type >= 0x31;
            const auto name = std::string_view(kDays[(type - (abbreviated ? 0x31 : 0x2a) + 1) % 7]);
            value = abbreviated ? name.substr(0, 3) : name;
        } else if (type >= 0x38 && type <= 0x4f) {
            const bool abbreviated = type >= 0x44;
            const auto name = std::string_view(kMonths[type - (abbreviated ? 0x44 : 0x38)]);
            value = abbreviated ? name.substr(0, 3) : name;
        } else
            switch (type) {
            case 0x1:
                value = "0409";
                break; // LOCALE_ILANGUAGE
            case 0xb:
                value = "437";
                break; // LOCALE_IDEFAULTCODEPAGE
            case 0xe:
                value = ".";
                break; // LOCALE_SDECIMAL
            case 0xf:
                value = ",";
                break; // LOCALE_STHOUSAND
            case 0x10:
                value = "3;0";
                break; // LOCALE_SGROUPING
            case 0x14:
                value = "$";
                break; // LOCALE_SCURRENCY
            case 0x15:
                value = "USD";
                break; // LOCALE_SINTLSYMBOL
            case 0x16:
                value = ".";
                break; // LOCALE_SMONDECIMALSEP
            case 0x17:
                value = ",";
                break; // LOCALE_SMONTHOUSANDSEP
            case 0x18:
                value = "3;0";
                break; // LOCALE_SMONGROUPING
            case 0x19:
            case 0x1a:
                value = "2";
                break; // Currency decimal places.
            case 0x1b:
            case 0x1c:
                value = "0";
                break; // Currency formats.
            case 0x1f:
                value = "M/d/yy";
                break; // LOCALE_SSHORTDATE
            case 0x20:
                value = "dddd, MMMM d, yyyy";
                break; // LOCALE_SLONGDATE
            case 0x28:
                value = "AM";
                break; // LOCALE_S1159
            case 0x29:
                value = "PM";
                break; // LOCALE_S2359
            case 0x50:
                value = "";
                break; // LOCALE_SPOSITIVESIGN
            case 0x51:
                value = "-";
                break; // LOCALE_SNEGATIVESIGN
            case 0x1001:
                value = "English";
                break; // LOCALE_SENGLANGUAGE
            case 0x1002:
                value = "United States";
                break; // LOCALE_SENGCOUNTRY
            case 0x1003:
                value = "h:mm:ss tt";
                break; // LOCALE_STIMEFORMAT
            case 0x1004:
                value = "1252";
                break; // LOCALE_IDEFAULTANSICODEPAGE
            default:
                setLastError(1004); // ERROR_INVALID_FLAGS
                return 0u;
            }
        const uint32_t length = uint32_t(value.size() + 1);
        const uint32_t out = thread.arg(2);
        if (!thread.arg(3))
            return length;
        if (!out || thread.arg(3) < length || !thread.valid(out, length * (wide ? 2u : 1u)))
            return 0u;
        if (!wide)
            return thread.writeString(out, value, length) ? length : 0u;
        for (uint32_t i = 0; i + 1 < length; ++i)
            thread.write16(out + i * 2, uint8_t(value[i]));
        thread.write16(out + (length - 1) * 2, 0);
        return length;
    };
    stdcall(k, "GetLocaleInfoA", 4, [localeInfo](Cpu &thread) { return localeInfo(thread, false); });
    stdcall(k, "GetLocaleInfoW", 4, [localeInfo](Cpu &thread) { return localeInfo(thread, true); });
    stdcall(k, "GetLocalTime", 1, [](Cpu &c) {
        const uint32_t address = c.arg(0);
        if (c.valid(address, 16)) {
            const SystemTime time = x86::now();
            const uint16_t fields[] = {
                uint16_t(time.year), uint16_t(time.month),  uint16_t(time.dayOfWeek), uint16_t(time.day),
                uint16_t(time.hour), uint16_t(time.minute), uint16_t(time.second),    0};
            for (uint32_t i = 0; i < 8; ++i)
                c.write16(address + i * 2, fields[i]);
        }
        return 0u;
    });

    // A Pentium II-class single processor, 4 KB pages.
    stdcall(k, "GetSystemInfo", 1, [](Cpu &c) {
        const uint32_t p = c.arg(0);
        if (!c.valid(p, 36))
            return 0u;
        std::memset(c.memory().data() + p, 0, 36);
        c.write32(p + 4, 4096);        // dwPageSize
        c.write32(p + 8, 0x10000);     // lpMinimumApplicationAddress
        c.write32(p + 12, 0x7ffeffff); // lpMaximumApplicationAddress
        c.write32(p + 16, 1);          // dwActiveProcessorMask
        c.write32(p + 20, 1);          // dwNumberOfProcessors
        c.write32(p + 24, 586);        // dwProcessorType: PROCESSOR_INTEL_PENTIUM
        c.write32(p + 28, 0x10000);    // dwAllocationGranularity
        c.write16(p + 32, 6);          // wProcessorLevel
        return 0u;
    });
    // 256 MB of memory, as much free as the process's memory has.
    stdcall(k, "GlobalMemoryStatus", 1, [this](Cpu &c) {
        const uint32_t p = c.arg(0);
        if (!c.valid(p, 32))
            return 0u;
        const uint32_t total = 256u << 20;
        const uint32_t free = std::min(memory().freeBytes(), total);
        c.write32(p, 32);
        c.write32(p + 4, uint32_t(100 - uint64_t(free) * 100 / total)); // dwMemoryLoad
        c.write32(p + 8, total);
        c.write32(p + 12, free);
        c.write32(p + 16, 2 * total); // the page file
        c.write32(p + 20, 2 * total - (total - free));
        c.write32(p + 24, 0x7ffe0000); // the address space
        c.write32(p + 28, free);
        return 0u;
    });
    // GetProfileStringA(section, key, default, buffer, size): WIN.INI,
    // which holds nothing here, so a key reads as its default, trailing
    // spaces taken off, cut to fit; the keys of a section (no key asked)
    // are none.
    stdcall(k, "GetProfileStringA", 5, [](Cpu &c) {
        const uint32_t buffer = c.arg(3);
        const uint32_t size = c.arg(4);
        if (!size || !c.valid(buffer, size))
            return 0u;
        if (!c.arg(1)) {
            c.write8(buffer, 0);
            if (size > 1)
                c.write8(buffer + 1, 0);
            return 0u;
        }
        std::string text = c.arg(2) ? c.string(c.arg(2)) : "";
        while (!text.empty() && text.back() == ' ')
            text.pop_back();
        if (text.size() >= size)
            text.resize(size - 1);
        c.writeString(buffer, text, uint32_t(text.size() + 1));
        return uint32_t(text.size());
    });
    stdcall(k, "GetComputerNameA", 2, [this](Cpu &c) {
        static const std::string kName = "RELUVA";
        const uint32_t buffer = c.arg(0);
        const uint32_t size = c.arg(1);
        if (!c.valid(size, 4))
            return 0u;
        if (c.read32(size) < kName.size() + 1 || !c.valid(buffer, uint32_t(kName.size() + 1))) {
            c.write32(size, uint32_t(kName.size() + 1));
            setLastError(kErrorBufferOverflow);
            return 0u;
        }
        c.writeString(buffer, kName, uint32_t(kName.size() + 1));
        c.write32(size, uint32_t(kName.size()));
        return 1u;
    });
    // a × b ÷ c with a 64-bit product, rounded half away from zero; -1 if c
    // is 0 or the result doesn't fit.
    stdcall(k, "MulDiv", 3, [](Cpu &c) {
        const int64_t a = int32_t(c.arg(0));
        const int64_t b = int32_t(c.arg(1));
        const int64_t d = int32_t(c.arg(2));
        if (d == 0)
            return 0xffffffffu;
        const int64_t p = a * b;
        const int64_t half = (d < 0 ? -d : d) / 2;
        const int64_t q = ((p < 0) != (d < 0) ? p - (p < 0 ? half : -half) : p + (p < 0 ? -half : half)) / d;
        return q > INT32_MAX || q < INT32_MIN ? 0xffffffffu : uint32_t(int32_t(q));
    });

    // Timing: the performance counter counts microseconds (at the
    // milliseconds' resolution).
    stdcall(k, "QueryPerformanceFrequency", 1, [](Cpu &c) {
        if (!c.valid(c.arg(0), 8))
            return 0u;
        c.write32(c.arg(0), 1000000);
        c.write32(c.arg(0) + 4, 0);
        return 1u;
    });
    stdcall(k, "QueryPerformanceCounter", 1, [this](Cpu &c) {
        if (!c.valid(c.arg(0), 8))
            return 0u;
        const uint64_t us = uint64_t(milliseconds()) * 1000;
        c.write32(c.arg(0), uint32_t(us));
        c.write32(c.arg(0) + 4, uint32_t(us >> 32));
        return 1u;
    });
    // Sleep: a thread gives way for that long; the main thread lets the
    // threads that are due have their turn.
    stdcall(k, "Sleep", 1, [this](Cpu &c) {
        if (inThread()) {
            threadSleep(c.arg(0));
        } else {
            _slept += c.arg(0);
            runThreads();
        }
        return 0u;
    });

    // Synchronisation, for threads that take turns.
    stdcall(k, "InitializeCriticalSection", 1, [](Cpu &c) {
        if (c.valid(c.arg(0), 24))
            std::memset(c.memory().data() + c.arg(0), 0, 24);
        return 0u;
    });
    for (const char *name : {"EnterCriticalSection", "LeaveCriticalSection", "DeleteCriticalSection"})
        stdcall(k, name, 1, [](Cpu &) { return 0u; });
    // CreateEventA(attributes, manual reset, initially set, name).
    stdcall(k, "CreateEventA", 4, [this](Cpu &c) {
        const uint32_t handle = kEventHandles + _nextEvent++;
        _events[handle] = {c.arg(1) != 0, c.arg(2) != 0, false};
        return handle;
    });
    stdcall(k, "SetEvent", 1, [this](Cpu &c) {
        setEvent(c.arg(0));
        return 1u;
    });
    stdcall(k, "ResetEvent", 1, [this](Cpu &c) {
        if (auto it = _events.find(c.arg(0)); it != _events.end())
            it->second.set = false;
        return 1u;
    });
    stdcall(k, "WaitForSingleObject", 2, [this](Cpu &c) {
        auto it = _events.find(c.arg(0));
        if (it == _events.end() || !it->second.tracked)
            return 0u; // WAIT_OBJECT_0
        if (!it->second.set)
            return 0x102u; // WAIT_TIMEOUT
        if (!it->second.manualReset)
            it->second.set = false;
        return 0u;
    });

    // The time: the host's clock and time zone. FILETIMEs are UTC.
    stdcall(k, "GetLocalTime", 1, [](Cpu &c) {
        const std::time_t t = std::time(nullptr);
        std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        if (c.valid(c.arg(0), 16))
            writeSystemTime(c, c.arg(0), tm, 0);
        return 0u;
    });
    stdcall(k, "GetSystemTime", 1, [](Cpu &c) {
        const std::time_t t = std::time(nullptr);
        std::tm tm{};
#ifdef _WIN32
        gmtime_s(&tm, &t);
#else
        gmtime_r(&t, &tm);
#endif
        if (c.valid(c.arg(0), 16))
            writeSystemTime(c, c.arg(0), tm, 0);
        return 0u;
    });
    // GetTimeZoneInformation(TIME_ZONE_INFORMATION*): the bias (UTC less
    // local, in minutes) and no names or changes; TIME_ZONE_ID_UNKNOWN.
    stdcall(k, "GetTimeZoneInformation", 1, [](Cpu &c) {
        if (!c.valid(c.arg(0), 172))
            return 0xffffffffu;
        std::memset(c.memory().data() + c.arg(0), 0, 172);
        c.write32(c.arg(0), uint32_t(int32_t(-localOffset() / 60)));
        return 0u;
    });
    stdcall(k, "FileTimeToLocalFileTime", 2, [](Cpu &c) {
        if (!c.valid(c.arg(0), 8) || !c.valid(c.arg(1), 8))
            return 0u;
        const uint64_t utc = uint64_t(c.read32(c.arg(0) + 4)) << 32 | c.read32(c.arg(0));
        const uint64_t local = utc + uint64_t(localOffset() * 10000000);
        c.write32(c.arg(1), uint32_t(local));
        c.write32(c.arg(1) + 4, uint32_t(local >> 32));
        return 1u;
    });
    // FileTimeToSystemTime(FILETIME*, SYSTEMTIME*), by the civil calendar.
    stdcall(k, "FileTimeToSystemTime", 2, [](Cpu &c) {
        if (!c.valid(c.arg(0), 8) || !c.valid(c.arg(1), 16))
            return 0u;
        const uint64_t ticks = uint64_t(c.read32(c.arg(0) + 4)) << 32 | c.read32(c.arg(0));
        if (ticks < kUnixEpochTicks) {
            std::memset(c.memory().data() + c.arg(1), 0, 16);
            c.write16(c.arg(1), 1601);
            c.write16(c.arg(1) + 2, 1);
            c.write16(c.arg(1) + 6, 1);
            return 1u;
        }
        const uint64_t ms = (ticks - kUnixEpochTicks) / 10000;
        const std::time_t t = std::time_t(ms / 1000);
        std::tm tm{};
#ifdef _WIN32
        gmtime_s(&tm, &t);
#else
        gmtime_r(&t, &tm);
#endif
        writeSystemTime(c, c.arg(1), tm, int(ms % 1000));
        return 1u;
    });

    // The environment stays empty: a variable set is accepted, not kept.
    stdcall(k, "SetEnvironmentVariableA", 2, [](Cpu &) { return 1u; });
    // lstrcpyA(to, from)
    auto copyString = [](Cpu &c) {
        for (uint32_t i = 0; i < (1u << 20); ++i) {
            const uint8_t ch = c.read8(c.arg(1) + i);
            c.write8(c.arg(0) + i, ch);
            if (!ch)
                break;
        }
        return c.arg(0);
    };
    stdcall(k, "lstrcpyA", 2, copyString);

    // No console can be made; what's written to one goes to `output`.
    stdcall(k, "AllocConsole", 0, [](Cpu &) { return 0u; });
    stdcall(k, "FreeConsole", 0, [](Cpu &) { return 1u; });
    stdcall(k, "FlushConsoleInputBuffer", 1, [](Cpu &) { return 1u; });
    stdcall(k, "SetConsoleTitleA", 1, [](Cpu &) { return 1u; });
    for (const char *name : {"SetConsoleTextAttribute", "SetConsoleCursorInfo", "SetConsoleCursorPosition"})
        stdcall(k, name, 2, [](Cpu &) { return 1u; });
    stdcall(k, "GetConsoleScreenBufferInfo", 2, [](Cpu &) { return 0u; });
    stdcall(k, "FillConsoleOutputCharacterA", 5, [](Cpu &c) {
        if (c.arg(4) && c.valid(c.arg(4), 4))
            c.write32(c.arg(4), c.arg(2));
        return 1u;
    });
    // WriteConsoleA(console, text, count, written out, reserved)
    stdcall(k, "WriteConsoleA", 5, [this](Cpu &c) {
        const uint32_t count = std::min(c.arg(2), 1u << 16);
        if (!c.valid(c.arg(1), count))
            return 0u;
        if (output)
            output(std::string(reinterpret_cast<const char *>(c.memory().data() + c.arg(1)), count));
        if (c.arg(3) && c.valid(c.arg(3), 4))
            c.write32(c.arg(3), count);
        return 1u;
    });

    // GetDateFormatA and GetTimeFormatA (locale, flags, time or 0 for now,
    // picture or 0 for the default, buffer, its size): the characters
    // written with the terminator, or with a size of 0 those needed.
    auto formatted = [this](Cpu &c, const std::string &text) {
        const uint32_t buffer = c.arg(4);
        const uint32_t size = c.arg(5);
        const uint32_t n = uint32_t(text.size() + 1);
        if (size == 0)
            return n;
        if (size < n || !c.valid(buffer, n)) {
            setLastError(kErrorInsufficientBuffer);
            return 0u;
        }
        c.writeString(buffer, text, n);
        return n;
    };
    stdcall(k, "GetDateFormatA", 6, [formatted](Cpu &c) {
        const SystemTime t =
            c.arg(2) ? readSystemTime(c, c.arg(2)) : x86::now(); // (not Win32Process::now, the threads' clock)
        const std::string picture = c.arg(3)         ? c.string(c.arg(3))
                                    : (c.arg(1) & 2) ? "dddd, MMMM dd, yyyy" // DATE_LONGDATE
                                                     : "M/d/yyyy";
        return formatted(c, formatPicture(picture, t));
    });
    stdcall(k, "GetTimeFormatA", 6, [formatted](Cpu &c) {
        const SystemTime t = c.arg(2) ? readSystemTime(c, c.arg(2)) : x86::now();
        const uint32_t flags = c.arg(1);
        std::string picture;
        if (c.arg(3)) {
            picture = c.string(c.arg(3));
        } else {
            picture = flags & 8 ? "H" : "h";             // TIME_FORCE24HOURFORMAT
            if (!(flags & 1))                            // TIME_NOMINUTESORSECONDS
                picture += flags & 2 ? ":mm" : ":mm:ss"; // TIME_NOSECONDS
            if (!(flags & 4) && !(flags & 8))            // TIME_NOTIMEMARKER
                picture += " tt";
        }
        return formatted(c, formatPicture(picture, t));
    });

    // No other program can be run. WinExec(command, show) and
    // LoadModule(name, parameters) say so as Windows does when the file
    // isn't there: ERROR_FILE_NOT_FOUND, which is below 32, so a failure.
    // Jedi Knight's "control joy.cpl", to calibrate a joystick, ends here.
    auto cannotRun = [this](const std::string &what) {
        if (output)
            output("not run (no other program can be): " + what + "\n");
        _lastError = kErrorFileNotFound;
        return kErrorFileNotFound;
    };
    stdcall(k, "WinExec", 2, [cannotRun](Cpu &c) { return cannotRun(c.string(c.arg(0))); });
    stdcall(k, "LoadModule", 2, [cannotRun](Cpu &c) { return cannotRun(c.string(c.arg(0))); });
    // A breakpoint for a debugger, which there isn't: the run ends there.
    stdcall(k, "DebugBreak", 0, [](Cpu &c) {
        c.abort("the program called DebugBreak");
        return 0u;
    });

    // Code page 1252 has no double-byte characters.
    stdcall(k, "IsDBCSLeadByte", 1, [](Cpu &) { return 0u; });

    // The global atom table: strings by number from 0xc000, matched
    // ignoring case and counted, so an atom goes when each add has been
    // deleted; "#123" names the integer atom 123, which needs no table.
    struct Atom {
        std::string name;
        uint32_t count = 0;
    };
    auto atoms = std::make_shared<std::map<uint32_t, Atom>>();
    auto atomOf = [atoms](Cpu &c, uint32_t name, bool add) -> uint32_t {
        if (name < 0x10000)
            return name >= 1 && name < 0xc000 ? name : 0u;
        const std::string text = c.string(name);
        if (text.size() > 1 && text[0] == '#') {
            const unsigned long n = std::strtoul(text.c_str() + 1, nullptr, 10);
            return n >= 1 && n < 0xc000 ? uint32_t(n) : 0u;
        }
        if (text.empty() || text.size() > 255)
            return 0u;
        auto lower = [](std::string s) {
            for (char &ch : s)
                ch = char(std::tolower(uint8_t(ch)));
            return s;
        };
        for (auto &[atom, entry] : *atoms)
            if (lower(entry.name) == lower(text)) {
                entry.count += add ? 1 : 0;
                return atom;
            }
        if (!add)
            return 0u;
        uint32_t atom = 0xc000;
        while (atoms->count(atom))
            ++atom;
        if (atom > 0xffff)
            return 0u;
        (*atoms)[atom] = {text, 1};
        return atom;
    };
    stdcall(k, "GlobalAddAtomA", 1, [atomOf](Cpu &c) { return atomOf(c, c.arg(0), true); });
    stdcall(k, "GlobalFindAtomA", 1, [this, atomOf](Cpu &c) {
        const uint32_t atom = atomOf(c, c.arg(0), false);
        if (!atom)
            _lastError = kErrorFileNotFound;
        return atom;
    });
    stdcall(k, "GlobalDeleteAtom", 1, [atoms](Cpu &c) {
        const auto it = atoms->find(c.arg(0) & 0xffff);
        if (it != atoms->end() && --it->second.count == 0)
            atoms->erase(it);
        return 0u;
    });

    // FormatMessageA(flags, source, id, language, buffer, size, arguments):
    // a system error's text, or a format string of the caller's, with
    // inserts left as they are (as FORMAT_MESSAGE_IGNORE_INSERTS gives),
    // into the buffer or, with FORMAT_MESSAGE_ALLOCATE_BUFFER, a block
    // LocalFree takes back. A module's message table isn't read.
    stdcall(k, "FormatMessageA", 7, [this](Cpu &c) {
        constexpr uint32_t kAllocateBuffer = 0x100;
        constexpr uint32_t kFromString = 0x400;
        constexpr uint32_t kFromSystem = 0x1000;
        const uint32_t flags = c.arg(0);
        std::string text;
        if (flags & kFromString) {
            text = c.string(c.arg(1));
        } else if (flags & kFromSystem) {
            switch (c.arg(2)) {
            case 0:
                text = "The operation completed successfully.";
                break;
            case 2:
                text = "The system cannot find the file specified.";
                break;
            case 3:
                text = "The system cannot find the path specified.";
                break;
            case 5:
                text = "Access is denied.";
                break;
            case 8:
                text = "Not enough storage is available to process this command.";
                break;
            default:
                _lastError = 317; // ERROR_MR_MID_NOT_FOUND
                return 0u;
            }
            text += "\r\n";
        } else {
            _lastError = 317;
            return 0u;
        }
        uint32_t to = c.arg(4);
        if (flags & kAllocateBuffer) {
            const uint32_t block = _arena->alloc(std::max<uint32_t>(uint32_t(text.size() + 1), c.arg(5)));
            if (!block || !c.valid(to, 4)) {
                _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
                return 0u;
            }
            c.write32(to, block);
            to = block;
        } else if (text.size() >= c.arg(5)) {
            _lastError = kErrorInsufficientBuffer;
            return 0u;
        }
        c.writeString(to, text, uint32_t(text.size() + 1));
        return uint32_t(text.size());
    });

    // FileTimeToDosDateTime(FILETIME*, date*, time*): MS-DOS's packed date
    // (years from 1980, month, day) and time (hours, minutes, seconds / 2),
    // for 1980 to 2107 only.
    stdcall(k, "FileTimeToDosDateTime", 3, [](Cpu &c) {
        if (!c.valid(c.arg(0), 8) || !c.valid(c.arg(1), 2) || !c.valid(c.arg(2), 2))
            return 0u;
        const uint64_t ticks = uint64_t(c.read32(c.arg(0) + 4)) << 32 | c.read32(c.arg(0));
        if (ticks < kUnixEpochTicks)
            return 0u;
        const std::time_t t = std::time_t((ticks - kUnixEpochTicks) / 10000000);
        std::tm tm{};
#ifdef _WIN32
        gmtime_s(&tm, &t);
#else
        gmtime_r(&t, &tm);
#endif
        const int year = tm.tm_year + 1900 - 1980;
        if (year < 0 || year > 127)
            return 0u;
        c.write16(c.arg(1), uint16_t(year << 9 | (tm.tm_mon + 1) << 5 | tm.tm_mday));
        c.write16(c.arg(2), uint16_t(tm.tm_hour << 11 | tm.tm_min << 5 | tm.tm_sec / 2));
        return 1u;
    });

    // GetPrivateProfileStringA(section, key, default, buffer, size, file):
    // an INI file of the program's, read through mapPath (a name without
    // a folder is in the Windows folder, as on Windows). With no section,
    // the sections' names; with no key, the section's keys; each NUL
    // ended, with a NUL after the last. A key that isn't there reads as
    // its default, trailing spaces taken off.
    stdcall(k, "GetPrivateProfileStringA", 6, [this](Cpu &c) {
        const uint32_t buffer = c.arg(3);
        const uint32_t size = c.arg(4);
        if (!size || !c.valid(buffer, size))
            return 0u;
        std::string name = c.arg(5) ? c.string(c.arg(5)) : "win.ini";
        if (name.find_first_of("\\/:") == std::string::npos)
            name = "C:\\WINDOWS\\" + name;
        std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> sections;
        if (const auto host = mapPath ? mapPath(fullPath(name), false) : std::nullopt)
            if (std::FILE *f = std::fopen(host->string().c_str(), "rb")) {
                char line[1024];
                auto trim = [](std::string s) {
                    while (!s.empty() && std::isspace(uint8_t(s.back())))
                        s.pop_back();
                    size_t i = 0;
                    while (i < s.size() && std::isspace(uint8_t(s[i])))
                        ++i;
                    return s.substr(i);
                };
                while (std::fgets(line, sizeof line, f)) {
                    const std::string text = trim(line);
                    if (text.size() > 1 && text.front() == '[' && text.find(']') != std::string::npos)
                        sections.push_back({trim(text.substr(1, text.find(']') - 1)), {}});
                    else if (!sections.empty() && text.find('=') != std::string::npos && text[0] != ';')
                        sections.back().second.emplace_back(trim(text.substr(0, text.find('='))),
                                                            trim(text.substr(text.find('=') + 1)));
                }
                std::fclose(f);
            }
        auto same = [](const std::string &a, const std::string &b) {
            return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                       return std::tolower(uint8_t(x)) == std::tolower(uint8_t(y));
                   });
        };
        // A list of names: each NUL ended, a NUL after; cut to fit, the
        // count then being size - 2.
        auto writeList = [&](const std::vector<std::string> &names) {
            std::string out;
            for (const std::string &n : names)
                out += n + '\0';
            if (out.size() + 1 > size) {
                out.resize(size >= 2 ? size - 2 : 0);
                out += '\0';
                std::memcpy(c.memory().data() + buffer, out.data(), out.size());
                if (size >= 2)
                    c.write8(buffer + size - 1, 0);
                return size >= 2 ? size - 2 : 0u;
            }
            std::memcpy(c.memory().data() + buffer, out.data(), out.size());
            c.write8(buffer + uint32_t(out.size()), 0);
            return uint32_t(out.empty() ? 0 : out.size());
        };
        if (!c.arg(0)) {
            std::vector<std::string> names;
            for (const auto &s : sections)
                names.push_back(s.first);
            return writeList(names);
        }
        const std::string section = c.string(c.arg(0));
        const auto found =
            std::find_if(sections.begin(), sections.end(), [&](const auto &s) { return same(s.first, section); });
        if (!c.arg(1)) {
            std::vector<std::string> names;
            if (found != sections.end())
                for (const auto &kv : found->second)
                    names.push_back(kv.first);
            return writeList(names);
        }
        const std::string key = c.string(c.arg(1));
        std::optional<std::string> value;
        if (found != sections.end())
            for (const auto &kv : found->second)
                if (same(kv.first, key)) {
                    value = kv.second;
                    break;
                }
        std::string text = value ? *value : c.arg(2) ? c.string(c.arg(2)) : "";
        if (!value)
            while (!text.empty() && text.back() == ' ')
                text.pop_back();
        if (text.size() >= size)
            text.resize(size - 1);
        c.writeString(buffer, text, uint32_t(text.size() + 1));
        return uint32_t(text.size());
    });
    // WritePrivateProfileStringA(section, key, value, file): the key set in
    // the section, both made if they aren't there; with no value, the key
    // taken out; with no key, the section. The file is found as
    // GetPrivateProfileStringA finds it, and written where mapPath writes;
    // the rest of it is kept as it was.
    stdcall(k, "WritePrivateProfileStringA", 4, [this](Cpu &c) {
        if (!c.arg(0) || !mapPath)
            return 0u;
        std::string name = c.arg(3) ? c.string(c.arg(3)) : "win.ini";
        if (name.find_first_of("\\/:") == std::string::npos)
            name = "C:\\WINDOWS\\" + name;
        name = fullPath(name);
        std::vector<std::string> lines;
        if (const auto host = mapPath(name, false))
            if (std::FILE *f = std::fopen(host->string().c_str(), "rb")) {
                char line[1024];
                while (std::fgets(line, sizeof line, f)) {
                    std::string text = line;
                    while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
                        text.pop_back();
                    lines.push_back(text);
                }
                std::fclose(f);
            }
        auto trimmed = [](const std::string &t) {
            const size_t a = t.find_first_not_of(" \t");
            const size_t b = t.find_last_not_of(" \t");
            return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
        };
        auto sectionOf = [&](const std::string &line) -> std::optional<std::string> {
            const std::string t = trimmed(line);
            if (t.size() < 2 || t.front() != '[' || t.find(']') == std::string::npos)
                return std::nullopt;
            return text::toLower(trimmed(t.substr(1, t.find(']') - 1)));
        };
        const std::string section = c.string(c.arg(0));
        // The section's heading, and the line after its last.
        size_t start = lines.size();
        for (size_t i = 0; i < lines.size(); ++i)
            if (sectionOf(lines[i]) == text::toLower(section)) {
                start = i;
                break;
            }
        size_t end = start == lines.size() ? start : start + 1;
        while (end < lines.size() && !sectionOf(lines[end]))
            ++end;
        if (!c.arg(1)) {
            if (start < lines.size())
                lines.erase(lines.begin() + std::ptrdiff_t(start), lines.begin() + std::ptrdiff_t(end));
        } else {
            const std::string key = c.string(c.arg(1));
            if (start == lines.size()) {
                if (!c.arg(2))
                    return 1u;
                lines.push_back("[" + section + "]");
                start = lines.size() - 1;
                end = lines.size();
            }
            size_t at = end;
            for (size_t i = start + 1; i < end; ++i) {
                const size_t eq = lines[i].find('=');
                if (eq != std::string::npos && text::toLower(trimmed(lines[i].substr(0, eq))) == text::toLower(key)) {
                    at = i;
                    break;
                }
            }
            if (!c.arg(2)) {
                if (at < end)
                    lines.erase(lines.begin() + std::ptrdiff_t(at));
            } else if (at < end) {
                lines[at] = key + "=" + c.string(c.arg(2));
            } else {
                // After the section's last key, before the blank lines ending it.
                while (at > start + 1 && trimmed(lines[at - 1]).empty())
                    --at;
                lines.insert(lines.begin() + std::ptrdiff_t(at), key + "=" + c.string(c.arg(2)));
            }
        }
        const auto host = mapPath(name, true);
        if (!host)
            return 0u;
        std::FILE *f = std::fopen(host->string().c_str(), "wb");
        if (!f)
            return 0u;
        for (const std::string &line : lines)
            std::fprintf(f, "%s\r\n", line.c_str());
        return std::fclose(f) == 0 ? 1u : 0u;
    });
}

void Win32Process::trackEvent(uint32_t handle) {
    if (auto it = _events.find(handle); it != _events.end())
        it->second.tracked = true;
}

bool Win32Process::setEvent(uint32_t handle) {
    if (auto it = _events.find(handle); it != _events.end()) {
        it->second.set = true;
        return true;
    }
    return setHostEvent(handle);
}

} // namespace reluva::x86
