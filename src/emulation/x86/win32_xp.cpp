// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The calls programs of Windows XP's early years make beyond those of
// Windows 95's to 98's (Win32Process::provideXpCalls), as Microsoft
// documents them: here KERNEL32's, and the shell's and other libraries'
// small ones; win32_xp_user.cpp has USER32's. A call with UTF-16 text is
// its narrow twin's stand-in, called with the text in the PC's code page, so
// both do the same whichever stand-ins the engine has put in place.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/code_page.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kInvalid = 0xffffffffu;
constexpr uint32_t kMaxPath = 260;
constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorAccessDenied = 5;
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorSharingViolation = 32;
constexpr uint32_t kErrorNotSupported = 50;
constexpr uint32_t kErrorFileExists = 80;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorInsufficientBuffer = 122;
constexpr uint32_t kErrorOldWinVersion = 1150;
constexpr uint32_t kInvalidArgument = 0x80070057u; // E_INVALIDARG
constexpr uint32_t kTicksPerMinute = 600000000;    // FILETIME's, of 100 ns
constexpr uint32_t kFindDataSize = 320;            // WIN32_FIND_DATAA
constexpr uint32_t kDirectoryAttribute = 0x10;

uint64_t read64(const Cpu &c, uint32_t address) {
    return uint64_t(c.read32(address + 4)) << 32 | c.read32(address);
}

void write64(Cpu &c, uint32_t address, uint64_t value) {
    c.write32(address, uint32_t(value));
    c.write32(address + 4, uint32_t(value >> 32));
}

// Text in either form, for the calls whose two forms are written as one.
std::string readText(const Cpu &c, uint32_t address, bool wide) {
    return wide ? wideString(c, address) : c.string(address);
}

bool writeText(Cpu &c, uint32_t address, std::string_view text, uint32_t size, bool wide) {
    return wide ? writeWide(c, address, text, size) : c.writeString(address, text, size);
}

// VerifyVersionInfo's conditions, three bits for each VER_ type.
enum Condition : uint32_t { kEqual = 1, kGreater = 2, kGreaterEqual = 3, kLess = 4, kLessEqual = 5, kAnd = 6, kOr = 7 };

bool holds(uint32_t condition, uint32_t actual, uint32_t wanted) {
    switch (condition) {
    case kEqual:
        return actual == wanted;
    case kGreater:
        return actual > wanted;
    case kGreaterEqual:
        return actual >= wanted;
    case kLess:
        return actual < wanted;
    case kLessEqual:
        return actual <= wanted;
    default:
        return false;
    }
}

// "{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}": where each byte of a GUID in
// memory has its two digits.
constexpr std::array<uint8_t, 16> kGuidDigits = {7, 5, 3, 1, 12, 10, 17, 15, 20, 22, 25, 27, 29, 31, 33, 35};
constexpr size_t kGuidLength = 38;

// An INI file's lines with a key set, or taken out where there's no value,
// or its whole section where there's no key.
std::vector<std::string> withProfileValue(text::CodePage page, std::vector<std::string> lines,
                                          const std::string &section, const std::optional<std::string> &key,
                                          const std::optional<std::string> &value) {
    const auto trim = [](std::string_view s) {
        while (!s.empty() && std::isspace(uint8_t(s.front())))
            s.remove_prefix(1);
        while (!s.empty() && std::isspace(uint8_t(s.back())))
            s.remove_suffix(1);
        return std::string(s);
    };
    const auto same = [page](std::string_view a, std::string_view b) {
        return text::toLower(page, a) == text::toLower(page, b);
    };
    const auto isSection = [&](const std::string &line) { return trim(line).starts_with('['); };
    const auto start = std::find_if(lines.begin(), lines.end(),
                                    [&](const std::string &line) { return same(trim(line), "[" + section + "]"); });
    if (start == lines.end()) {
        if (key && value) {
            lines.push_back("[" + section + "]");
            lines.push_back(*key + "=" + *value);
        }
        return lines;
    }
    auto end = std::find_if(start + 1, lines.end(), isSection);
    if (!key) {
        lines.erase(start, end);
        return lines;
    }
    const auto found = std::find_if(start + 1, end, [&](const std::string &line) {
        const size_t equals = line.find('=');
        return equals != std::string::npos && same(trim(line.substr(0, equals)), *key);
    });
    if (found != end) {
        if (value)
            *found = *key + "=" + *value;
        else
            lines.erase(found);
    } else if (value) {
        while (end != start + 1 && trim(*(end - 1)).empty())
            --end; // before the blank lines that part it from the next section
        lines.insert(end, *key + "=" + *value);
    }
    return lines;
}

} // namespace

// What the rest is written with.

void Win32Process::addMissing(const std::string &dll, const std::string &name, int args,
                              std::function<uint32_t(Cpu &)> fn) {
    if (!provides(dll, name))
        stdcall(dll.c_str(), name.c_str(), args, std::move(fn));
}

void Win32Process::addSame(const std::string &dll, const std::string &name, const std::string &as) {
    if (!provides(dll, name) && provides(dll, as))
        provideData(dll, name, provided(dll, as));
}

uint32_t Win32Process::callGuest(uint32_t address, const std::vector<uint32_t> &args) {
    uint32_t result = 0;
    if (Error error = _cpu.call(address, args, result))
        _cpu.abort(error.message);
    return result;
}

uint32_t Win32Process::callStandIn(const std::string &dll, const std::string &name, const std::vector<uint32_t> &args) {
    const uint32_t address = provided(dll, name);
    if (!address) {
        _cpu.abort("call to " + dll + "!" + name + ", which isn't stood in for");
        return 0;
    }
    return callGuest(address, args);
}

void Win32Process::addWide(const std::string &dll, const std::string &base, const std::string &shape) {
    if (!provides(dll, base + "A"))
        return;
    addMissing(dll, base + "W", int(shape.size()), [this, dll, narrow = base + "A", shape](Cpu &c) {
        Scratch scratch(*this);
        std::vector<uint32_t> args;
        for (int i = 0; i < int(shape.size()); ++i)
            args.push_back(c.arg(i));
        const size_t outAt = shape.find_first_of("ol");
        const size_t sizeAt = shape.find('n');
        const uint32_t out = outAt == std::string::npos ? 0 : args[outAt];
        uint32_t room = 0; // in characters
        for (size_t i = 0; i < shape.size(); ++i)
            if (shape[i] == 's' && args[i] >= 0x10000) // below, a resource's number or an atom
                args[i] = scratch.text(wideString(c, args[i]));
        if (out && int32_t(args[sizeAt]) > 0) {
            room = std::min(args[sizeAt], 0x10000u);
            args[sizeAt] = narrowRoom(c, room);
            args[outAt] = scratch.block(args[sizeAt] + 1);
        }
        uint32_t result = callStandIn(dll, narrow, args);
        if (!room)
            return result;
        const auto units = [&] {
            const auto *text = reinterpret_cast<const char *>(c.bytes() + args[outAt]);
            return wideUnits(c, std::string_view(text, result));
        };
        // Text that fits as two bytes a character but not as so many
        // characters is asked for again in the room there is, for the call's
        // own answer: the text cut short, or the room it needs.
        if (args[sizeAt] > room && (result > args[sizeAt] || units().size() >= room)) {
            args[sizeAt] = room;
            result = callStandIn(dll, narrow, args);
        }
        // A result above the room is what's needed, and nothing was written.
        if (result > args[sizeAt] || !c.valid(out, 2 * room))
            return result;
        const std::u16string text = units();
        const uint32_t length = uint32_t(text.size());
        for (uint32_t i = 0; i < length; ++i)
            c.write16(out + 2 * i, text[i]);
        // A list of strings ends with two NULs.
        for (uint32_t i = length; i < std::min(length + (shape.find('l') == std::string::npos ? 1 : 2), room); ++i)
            c.write16(out + 2 * i, 0);
        return length;
    });
}

void Win32Process::provideXpCalls() {
    addXpProcessCalls();
    addXpTextCalls();
    addXpFileCalls();
    addXpUserCalls();
    addXpRegistryCalls();
    addXpLibraryCalls();
    addRemoteProcedureCalls();
    addMmioProcedures();
}

// KERNEL32: the process, its memory and its threads.

void Win32Process::addXpProcessCalls() {
    const char *k = "KERNEL32.dll";
    const auto yes = [](Cpu &) { return 1u; };
    const auto no = [](Cpu &) { return 0u; };

    // FatalAppExitA(0, text): the text in a message box, then the end.
    addMissing(k, "FatalAppExitA", 2, [this](Cpu &c) {
        if (messageBox)
            messageBox("", c.string(c.arg(1)));
        exited = 3; // as abort() has it
        c.abort("the program ended itself: " + c.string(c.arg(1)));
        return 0u;
    });
    // ReadProcessMemory(process, from, to, size, read*): its own, as no
    // other process runs.
    addMissing(k, "ReadProcessMemory", 5, [this](Cpu &c) {
        constexpr uint32_t kPartialCopy = 299; // ERROR_PARTIAL_COPY
        const uint32_t size = c.arg(3);
        const bool there = c.valid(c.arg(1), size) && c.valid(c.arg(2), size);
        if (there && size)
            std::memmove(&c.memory()[c.arg(2)], &c.memory()[c.arg(1)], size);
        if (c.arg(4))
            c.write32(c.arg(4), there ? size : 0);
        if (!there)
            _lastError = kPartialCopy;
        return there ? 1u : 0u;
    });

    // The version (GetVersionExA's), with no service pack. After the 20
    // bytes both forms share, OSVERSIONINFOEXW has the service pack's name
    // (128 characters) and version, the suites, and the product
    // (VER_NT_WORKSTATION).
    addMissing(k, "GetVersionExW", 1, [this](Cpu &c) {
        constexpr uint32_t kSize = 276;
        constexpr uint32_t kExtendedSize = 284;
        const uint32_t info = c.arg(0);
        const uint32_t size = c.valid(info, 4) ? c.read32(info) : 0;
        if ((size != kSize && size != kExtendedSize) || !c.valid(info, size)) {
            _lastError = kErrorInsufficientBuffer;
            return 0u;
        }
        Scratch scratch(*this);
        const uint32_t narrow = scratch.block(148);
        c.write32(narrow, 148);
        if (!callStandIn("KERNEL32.dll", "GetVersionExA", {narrow}))
            return 0u;
        for (uint32_t i = 4; i < size; i += 4)
            c.write32(info + i, i < 20 ? c.read32(narrow + i) : 0);
        if (size == kExtendedSize)
            c.write8(info + 282, 1);
        return 1u;
    });
    // VerSetConditionMask(mask, type, condition): the mask with the
    // condition for a VER_ type (a bit), in EDX:EAX.
    addMissing(k, "VerSetConditionMask", 4, [](Cpu &c) {
        uint64_t mask = uint64_t(c.arg(1)) << 32 | c.arg(0);
        for (uint32_t type = 0; type < 8; ++type)
            if (c.arg(2) & (1u << type))
                mask = (mask & ~(uint64_t(7) << (3 * type))) | uint64_t(c.arg(3) & 7) << (3 * type);
        c.reg[Cpu::EDX] = uint32_t(mask >> 32);
        return uint32_t(mask);
    });
    // VerifyVersionInfo(OSVERSIONINFOEX*, types, mask): the major and minor
    // versions and the service pack's are compared as one number's digits,
    // each looked at only where those before it are equal.
    const auto verify = [this](Cpu &c, uint32_t servicePackAt) {
        const uint32_t info = c.arg(0);
        if (!c.valid(info, servicePackAt + 8)) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        Scratch scratch(*this);
        const uint32_t own = scratch.block(148);
        c.write32(own, 148);
        callStandIn("KERNEL32.dll", "GetVersionExA", {own});
        const uint32_t types = c.arg(1);
        const uint64_t mask = uint64_t(c.arg(3)) << 32 | c.arg(2);
        const auto condition = [&](uint32_t type) { return uint32_t(mask >> (3 * type)) & 7; };
        struct Field {
            uint32_t type; // its VER_ bit
            uint32_t actual;
            uint32_t wanted;
        };
        const Field version[] = {
            {1, c.read32(own + 4), c.read32(info + 4)},
            {0, c.read32(own + 8), c.read32(info + 8)},
            {5, 0, c.read16(info + servicePackAt)},
            {4, 0, c.read16(info + servicePackAt + 2)},
        };
        bool fits = true;
        for (const Field &field : version) {
            if (!(types & (1u << field.type)))
                continue;
            fits = holds(condition(field.type), field.actual, field.wanted);
            if (field.actual != field.wanted)
                break;
        }
        fits = fits && (!(types & 4) || holds(condition(2), c.read32(own + 12), c.read32(info + 12)));
        fits = fits && (!(types & 8) || holds(condition(3), c.read32(own + 16), c.read32(info + 16)));
        const uint32_t suites = c.read16(info + servicePackAt + 4);
        fits = fits && (!(types & 0x40) || (condition(6) == kAnd && !suites)); // no suite is installed
        fits = fits && (!(types & 0x80) || holds(condition(7), 1, c.read8(info + servicePackAt + 6)));
        if (!fits)
            _lastError = kErrorOldWinVersion;
        return fits ? 1u : 0u;
    };
    addMissing(k, "VerifyVersionInfoA", 4, [verify](Cpu &c) { return verify(c, 148); });
    addMissing(k, "VerifyVersionInfoW", 4, [verify](Cpu &c) { return verify(c, 276); });

    // The program: its command line, start-up details and modules.
    // GetCommandLineW's text is made when it's first asked for, the engine
    // having set the line by then.
    addMissing(k, "GetCommandLineW", 0, [this, wide = uint32_t(0)](Cpu &c) mutable {
        if (!wide) {
            const std::string line = c.string(callStandIn("KERNEL32.dll", "GetCommandLineA", {}));
            wide = _arena->alloc(uint32_t(2 * line.size() + 2));
            writeWide(c, wide, line, uint32_t(line.size() + 1));
        }
        return wide;
    });
    addMissing(k, "GetStartupInfoW", 1,
               [this](Cpu &c) { return callStandIn("KERNEL32.dll", "GetStartupInfoA", {c.arg(0)}); });
    addWide(k, "GetModuleHandle", "s");
    addWide(k, "GetModuleFileName", "-on");
    addWide(k, "LoadLibrary", "s");
    // LoadLibraryEx(name, 0, flags): a module only to be read, or not to be
    // started, can't be had unless it's loaded already.
    addMissing(k, "LoadLibraryExA", 3, [this](Cpu &c) {
        if (!(c.arg(2) & 0x3)) // DONT_RESOLVE_DLL_REFERENCES, LOAD_LIBRARY_AS_DATAFILE
            return callStandIn("KERNEL32.dll", "LoadLibraryA", {c.arg(0)});
        const uint32_t loaded = moduleHandle(c.string(c.arg(0)));
        if (!loaded)
            _lastError = kErrorNotSupported;
        return loaded;
    });
    addWide(k, "LoadLibraryEx", "s--");
    addWide(k, "GetEnvironmentVariable", "son");
    addWide(k, "SetEnvironmentVariable", "ss");
    addWide(k, "OutputDebugString", "s");
    addWide(k, "FindResource", "-ss");
    addWide("USER32.dll", "LoadString", "--on");
    addWide(k, "CreateProcess", "ss-----s--");
    addMissing(k, "IsDebuggerPresent", 0, no);
    // The processor is as CPUID gives it (cpu.cpp): with CMPXCHG8B and
    // RDTSC, MMX if reported, and no SSE.
    addMissing(k, "IsProcessorFeaturePresent", 1, [](Cpu &c) {
        switch (c.arg(0)) {
        case 2: // PF_COMPARE_EXCHANGE_DOUBLE
        case 8: // PF_RDTSC_INSTRUCTION_AVAILABLE
            return 1u;
        case 3: // PF_MMX_INSTRUCTIONS_AVAILABLE
            return c.reportMmx ? 1u : 0u;
        default:
            return 0u;
        }
    });
    addSame(k, "GetNativeSystemInfo", "GetSystemInfo");
    // There's nobody to hide a pointer from.
    addMissing(k, "EncodePointer", 1, [](Cpu &c) { return c.arg(0); });
    addMissing(k, "DecodePointer", 1, [](Cpu &c) { return c.arg(0); });

    // The heap: one for all, always whole.
    addMissing(k, "HeapSetInformation", 4, yes);
    addMissing(k, "HeapValidate", 3, [this](Cpu &c) { return !c.arg(2) || _arena->size(c.arg(2)) ? 1u : 0u; });
    addMissing(k, "HeapCompact", 2, [this](Cpu &) { return _arena->freeBytes(); });
    addMissing(k, "HeapLock", 1, yes);
    addMissing(k, "HeapUnlock", 1, yes);
    addMissing(k, "VirtualUnlock", 2, yes);
    addSame(k, "GlobalReAlloc", "LocalReAlloc");
    addMissing(k, "IsBadStringPtrA", 2, [](Cpu &c) { return c.arg(1) && !c.valid(c.arg(0), 1) ? 1u : 0u; });
    addMissing(k, "IsBadStringPtrW", 2, [](Cpu &c) { return c.arg(1) && !c.valid(c.arg(0), 2) ? 1u : 0u; });
    // GlobalMemoryStatusEx(MEMORYSTATUSEX*): GlobalMemoryStatus's in 64
    // bits. Its size has to be filled in.
    addMissing(k, "GlobalMemoryStatusEx", 1, [this](Cpu &c) {
        const uint32_t out = c.arg(0);
        if (!c.valid(out, 64) || c.read32(out) != 64) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        Scratch scratch(*this);
        const uint32_t status = scratch.block(32);
        callStandIn("KERNEL32.dll", "GlobalMemoryStatus", {status});
        c.write32(out + 4, c.read32(status + 4));
        for (uint32_t i = 0; i < 6; ++i)
            write64(c, out + 8 + 8 * i, c.read32(status + 8 + 4 * i));
        write64(c, out + 56, 0);
        return 1u;
    });

    // Only one thread runs at a time, so these need no lock.
    addMissing(k, "InterlockedCompareExchange", 3, [](Cpu &c) {
        const uint32_t was = c.read32(c.arg(0));
        if (was == c.arg(2))
            c.write32(c.arg(0), c.arg(1));
        return was;
    });
    addMissing(k, "InterlockedExchangeAdd", 2, [](Cpu &c) {
        const uint32_t was = c.read32(c.arg(0));
        c.write32(c.arg(0), was + c.arg(1));
        return was;
    });
    // SLIST_HEADER: the first entry, then the count (16 bits). An entry
    // starts with the next one's address.
    addMissing(k, "InitializeSListHead", 1, [](Cpu &c) {
        write64(c, c.arg(0), 0);
        return 0u;
    });
    addMissing(k, "InterlockedPushEntrySList", 2, [](Cpu &c) {
        const uint32_t first = c.read32(c.arg(0));
        c.write32(c.arg(1), first);
        c.write32(c.arg(0), c.arg(1));
        c.write16(c.arg(0) + 4, uint16_t(c.read16(c.arg(0) + 4) + 1));
        return first;
    });
    addMissing(k, "InterlockedPopEntrySList", 1, [](Cpu &c) {
        const uint32_t first = c.read32(c.arg(0));
        if (first) {
            c.write32(c.arg(0), c.read32(first));
            c.write16(c.arg(0) + 4, uint16_t(c.read16(c.arg(0) + 4) - 1));
        }
        return first;
    });
    addMissing(k, "InterlockedFlushSList", 1, [](Cpu &c) {
        const uint32_t first = c.read32(c.arg(0));
        write64(c, c.arg(0), 0);
        return first;
    });
    addMissing(k, "QueryDepthSList", 1, [](Cpu &c) { return uint32_t(c.read16(c.arg(0) + 4)); });
    // A spin count means nothing on one processor, where it's always 0.
    addMissing(k, "InitializeCriticalSectionAndSpinCount", 2, [this](Cpu &c) {
        callStandIn("KERNEL32.dll", "InitializeCriticalSection", {c.arg(0)});
        return 1u;
    });
    addMissing(k, "SetCriticalSectionSpinCount", 2, no);

    // One processor: only its bit makes a mask.
    addMissing(k, "GetProcessAffinityMask", 3, [this](Cpu &c) {
        if (!c.valid(c.arg(1), 4) || !c.valid(c.arg(2), 4)) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        c.write32(c.arg(1), 1);
        c.write32(c.arg(2), 1);
        return 1u;
    });
    const auto setAffinity = [this](Cpu &c) {
        if (c.arg(1) == 1)
            return 1u; // success, and the mask it had
        _lastError = kErrorInvalidParameter;
        return 0u;
    };
    addMissing(k, "SetProcessAffinityMask", 2, setAffinity);
    addMissing(k, "SetThreadAffinityMask", 2, setAffinity);
    addMissing(k, "SetThreadIdealProcessor", 2, [this](Cpu &c) {
        if (c.arg(1) == 0 || c.arg(1) == 32) // MAXIMUM_PROCESSORS only asks
            return 0u;
        _lastError = kErrorInvalidParameter;
        return kInvalid;
    });
    addMissing(k, "SetThreadPriorityBoost", 2, yes);
    // The priority class is kept and given back; no other program runs to
    // be put before or after.
    const auto priorityClass = std::make_shared<uint32_t>(0x20); // NORMAL_PRIORITY_CLASS
    addMissing(k, "GetPriorityClass", 1, [priorityClass](Cpu &) { return *priorityClass; });
    addMissing(k, "SetPriorityClass", 2, [priorityClass](Cpu &c) {
        *priorityClass = c.arg(1);
        return 1u;
    });
    addMissing(k, "SwitchToThread", 0, [this](Cpu &) {
        callStandIn("KERNEL32.dll", "Sleep", {0});
        return _threads.size() > 1 ? 1u : 0u;
    });
    addWide(k, "CreateEvent", "---s");
    addWide(k, "CreateMutex", "--s");
    addWide(k, "OpenMutex", "--s");
    addWide(k, "CreateSemaphore", "---s");
    // Nothing queues a call to a thread, so an alertable wait is any other.
    addMissing(k, "WaitForSingleObjectEx", 3,
               [this](Cpu &c) { return callStandIn("KERNEL32.dll", "WaitForSingleObject", {c.arg(0), c.arg(1)}); });

    // The console, of which there's none.
    addMissing(k, "GetConsoleMode", 2, [this](Cpu &) {
        _lastError = kErrorInvalidHandle;
        return 0u;
    });
    addMissing(k, "GetConsoleCP", 0, no);
    addMissing(k, "GetConsoleOutputCP", 0, no);
    addMissing(k, "WriteConsoleW", 5, [this](Cpu &c) {
        const uint32_t count = std::min(c.arg(2), 1u << 16);
        if (!c.valid(c.arg(1), 2 * count))
            return 0u;
        Scratch scratch(*this);
        const std::string text = wideString(c, c.arg(1), count);
        if (!callStandIn("KERNEL32.dll", "WriteConsoleA", {c.arg(0), scratch.text(text), uint32_t(text.size()), 0, 0}))
            return 0u;
        if (c.arg(3))
            c.write32(c.arg(3), count);
        return 1u;
    });
}

// KERNEL32: text and the locale.

void Win32Process::addXpTextCalls() {
    const char *k = "KERNEL32.dll";
    const auto locale = [this](Cpu &) { return localeId(); };
    for (const char *name : {"GetUserDefaultLCID", "GetSystemDefaultLCID", "GetThreadLocale", "GetUserDefaultLangID",
                             "GetSystemDefaultLangID", "GetUserDefaultUILanguage", "GetSystemDefaultUILanguage"})
        addMissing(k, name, 0, locale);
    // EnumSystemLocales(callback, flags): those there are (IsValidLocale),
    // until the callback says to stop.
    const auto enumLocales = [this](Cpu &c, bool wide) {
        for (const char *name : {"00000409", "00000411"}) {
            const uint32_t id = uint32_t(std::strtoul(name, nullptr, 16));
            if (!callStandIn("KERNEL32.dll", "IsValidLocale", {id, 1})) // LCID_INSTALLED
                continue;
            Scratch scratch(*this);
            const uint32_t text = wide ? scratch.block(18) : scratch.text(name);
            if (wide)
                writeWide(c, text, name, 9);
            if (!callGuest(c.arg(0), {text}))
                break;
        }
        return 1u;
    };
    addMissing(k, "EnumSystemLocalesA", 2, [enumLocales](Cpu &c) { return enumLocales(c, false); });
    addMissing(k, "EnumSystemLocalesW", 2, [enumLocales](Cpu &c) { return enumLocales(c, true); });

    // The strings are compared and copied as they are, whatever is in them.
    const auto units = [](const Cpu &c, uint32_t address) {
        std::u16string out;
        for (; c.valid(address, 2) && c.read16(address); address += 2)
            out.push_back(char16_t(c.read16(address)));
        return out;
    };
    const auto write = [](Cpu &c, uint32_t address, const std::u16string &text) {
        if (!c.valid(address, uint32_t(2 * text.size() + 2)))
            return 0u;
        for (size_t i = 0; i <= text.size(); ++i)
            c.write16(address + 2 * uint32_t(i), i < text.size() ? uint16_t(text[i]) : uint16_t(0));
        return address;
    };
    addMissing(k, "lstrlenW", 1, [units](Cpu &c) { return uint32_t(units(c, c.arg(0)).size()); });
    addMissing(k, "lstrcpyW", 2, [units, write](Cpu &c) { return write(c, c.arg(0), units(c, c.arg(1))); });
    addMissing(k, "lstrcatW", 2,
               [units, write](Cpu &c) { return write(c, c.arg(0), units(c, c.arg(0)) + units(c, c.arg(1))); });
    addMissing(k, "lstrcpynW", 3, [units, write](Cpu &c) {
        const int32_t room = int32_t(c.arg(2));
        return room > 0 ? write(c, c.arg(0), units(c, c.arg(1)).substr(0, size_t(room) - 1)) : 0u;
    });
    const auto compare = [this](Cpu &c, uint32_t flags) {
        const uint32_t order =
            callStandIn("KERNEL32.dll", "CompareStringW", {localeId(), flags, c.arg(0), kInvalid, c.arg(1), kInvalid});
        return order - 2; // CSTR_EQUAL
    };
    addMissing(k, "lstrcmpW", 2, [compare](Cpu &c) { return compare(c, 0); });
    addMissing(k, "lstrcmpiW", 2, [compare](Cpu &c) { return compare(c, 1); });

    // FormatMessageW: the text made in a buffer here, then given as asked.
    addMissing(k, "FormatMessageW", 7, [this](Cpu &c) {
        constexpr uint32_t kAllocateBuffer = 0x100;
        constexpr uint32_t kFromString = 0x400;
        constexpr uint32_t kRoom = 0x10000;
        const uint32_t flags = c.arg(0);
        Scratch scratch(*this);
        const uint32_t source = flags & kFromString ? scratch.text(wideString(c, c.arg(1))) : c.arg(1);
        const uint32_t text = scratch.block(kRoom);
        if (!callStandIn("KERNEL32.dll", "FormatMessageA",
                         {flags & ~kAllocateBuffer, source, c.arg(2), c.arg(3), text, kRoom, c.arg(6)}))
            return 0u;
        const std::string made = c.string(text, kRoom);
        const uint32_t length = uint32_t(wideUnits(c, made).size());
        uint32_t to = c.arg(4);
        if (flags & kAllocateBuffer) {
            const uint32_t block = _arena->alloc(2 * std::max(length + 1, std::min(c.arg(5), kRoom)));
            if (!block || !c.valid(to, 4)) {
                _arena->free(block);
                _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
                return 0u;
            }
            c.write32(to, block);
            to = block;
        } else if (length >= c.arg(5)) {
            _lastError = kErrorInsufficientBuffer;
            return 0u;
        }
        return writeWide(c, to, made, length + 1) ? length : 0u;
    });
}

// KERNEL32: files, folders and their times.

void Win32Process::addXpFileCalls() {
    const char *k = "KERNEL32.dll";
    addWide(k, "CreateFile", "s------");
    addWide(k, "DeleteFile", "s");
    addWide(k, "MoveFile", "ss");
    addWide(k, "CreateDirectory", "s-");
    addWide(k, "RemoveDirectory", "s");
    addWide(k, "GetFileAttributes", "s");
    addWide(k, "SetFileAttributes", "s-");
    addWide(k, "GetCurrentDirectory", "no");
    addWide(k, "SetCurrentDirectory", "s");
    addWide(k, "GetTempPath", "no");
    addWide(k, "GetShortPathName", "son");
    addSame(k, "GetSystemWindowsDirectoryA", "GetWindowsDirectoryA");
    addWide(k, "GetWindowsDirectory", "on");
    addWide(k, "GetSystemWindowsDirectory", "on");
    addWide(k, "GetSystemDirectory", "on");
    addWide(k, "GetDriveType", "s");
    addWide(k, "CreateFileMapping", "-----s");
    addWide(k, "OpenFileMapping", "--s");

    // CopyFile(from, to, fail if there), by the calls for files, so it goes
    // where the program's own writes do.
    addMissing(k, "CopyFileA", 3, [this](Cpu &c) {
        constexpr uint32_t kChunk = 0x10000;
        const auto call = [this](const char *name, const std::vector<uint32_t> &args) {
            return callStandIn("KERNEL32.dll", name, args);
        };
        // Making the copy would empty the file still to be read.
        if (samePath(c.string(c.arg(0)), c.string(c.arg(1)))) {
            _lastError = c.arg(2) ? kErrorFileExists : kErrorSharingViolation;
            return 0u;
        }
        const uint32_t from =
            call("CreateFileA", {c.arg(0), 0x80000000u, 1, 0, 3, 0, 0}); // GENERIC_READ, OPEN_EXISTING
        if (from == kInvalid)
            return 0u;
        if (c.arg(2) && call("GetFileAttributesA", {c.arg(1)}) != kInvalid) {
            call("CloseHandle", {from});
            _lastError = kErrorFileExists;
            return 0u;
        }
        const uint32_t to = call("CreateFileA", {c.arg(1), 0x40000000u, 0, 0, 2, 0, 0}); // GENERIC_WRITE, CREATE_ALWAYS
        bool copied = to != kInvalid;
        Scratch scratch(*this);
        const uint32_t buffer = scratch.block(kChunk);
        const uint32_t count = scratch.block(4);
        while (copied) {
            copied = call("ReadFile", {from, buffer, kChunk, count, 0}) != 0;
            const uint32_t bytes = c.read32(count);
            if (!copied || !bytes)
                break;
            copied = call("WriteFile", {to, buffer, bytes, count, 0}) != 0;
        }
        call("CloseHandle", {from});
        if (to != kInvalid)
            call("CloseHandle", {to});
        return copied ? 1u : 0u;
    });
    addWide(k, "CopyFile", "ss-");
    // MoveFileEx(from, to, flags): over a file there if asked. Nothing is
    // left for the next start of Windows, which only an administrator may.
    addMissing(k, "MoveFileExA", 3, [this](Cpu &c) {
        if ((c.arg(2) & 4) || !c.arg(1)) { // MOVEFILE_DELAY_UNTIL_REBOOT
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        // A file given another case, or its own name, isn't in its own way.
        const bool itself = samePath(c.string(c.arg(0)), c.string(c.arg(1)));
        const bool there = !itself && callStandIn("KERNEL32.dll", "GetFileAttributesA", {c.arg(1)}) != kInvalid;
        const bool source = callStandIn("KERNEL32.dll", "GetFileAttributesA", {c.arg(0)}) != kInvalid;
        if (there && source) {
            if (!(c.arg(2) & 1)) { // MOVEFILE_REPLACE_EXISTING
                _lastError = 183;  // ERROR_ALREADY_EXISTS
                return 0u;
            }
            callStandIn("KERNEL32.dll", "DeleteFileA", {c.arg(1)});
        }
        return callStandIn("KERNEL32.dll", "MoveFileA", {c.arg(0), c.arg(1)});
    });
    addWide(k, "MoveFileEx", "ss-");

    // WIN32_FIND_DATAW: the 44 bytes both forms share, then the name (260
    // characters) and the short one (14).
    const auto widenFound = [](Cpu &c, uint32_t narrow, uint32_t wide) {
        if (!c.valid(wide, 592))
            return;
        for (uint32_t i = 0; i < 44; i += 4)
            c.write32(wide + i, c.read32(narrow + i));
        writeWide(c, wide + 44, c.string(narrow + 44, kMaxPath), kMaxPath);
        writeWide(c, wide + 564, c.string(narrow + 304, 14), 14);
    };
    addMissing(k, "FindFirstFileW", 2, [this, widenFound](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t data = scratch.block(kFindDataSize);
        const uint32_t search =
            callStandIn("KERNEL32.dll", "FindFirstFileA", {scratch.text(wideString(c, c.arg(0))), data});
        if (search != kInvalid)
            widenFound(c, data, c.arg(1));
        return search;
    });
    addMissing(k, "FindNextFileW", 2, [this, widenFound](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t data = scratch.block(kFindDataSize);
        const uint32_t found = callStandIn("KERNEL32.dll", "FindNextFileA", {c.arg(0), data});
        if (found)
            widenFound(c, data, c.arg(1));
        return found;
    });
    // GetFileAttributesEx(name, GetFileExInfoStandard, out): a search's
    // first 36 bytes; a drive's root, which no search finds, has no times.
    addMissing(k, "GetFileAttributesExA", 3, [this](Cpu &c) {
        const std::string name = c.string(c.arg(0));
        if (c.arg(1) != 0 || !c.valid(c.arg(2), 36) || name.find_first_of("*?") != std::string::npos) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        const uint32_t attributes = callStandIn("KERNEL32.dll", "GetFileAttributesA", {c.arg(0)});
        if (attributes == kInvalid)
            return 0u;
        Scratch scratch(*this);
        const uint32_t data = scratch.block(kFindDataSize);
        const uint32_t search = callStandIn("KERNEL32.dll", "FindFirstFileA", {c.arg(0), data});
        if (search != kInvalid)
            callStandIn("KERNEL32.dll", "FindClose", {search});
        for (uint32_t i = 4; i < 36; i += 4)
            c.write32(c.arg(2) + i, c.read32(data + i));
        c.write32(c.arg(2), attributes);
        return 1u;
    });
    addWide(k, "GetFileAttributesEx", "s--");
    // The drives keep no short names, so a path is its own long one.
    addMissing(k, "GetLongPathNameA", 3, [this](Cpu &c) {
        if (callStandIn("KERNEL32.dll", "GetFileAttributesA", {c.arg(0)}) == kInvalid)
            return 0u;
        const std::string path = c.string(c.arg(0));
        if (c.arg(2) <= path.size())
            return uint32_t(path.size() + 1);
        c.writeString(c.arg(1), path, c.arg(2));
        return uint32_t(path.size());
    });
    addWide(k, "GetLongPathName", "son");
    if (provides(k, "GetFullPathNameA"))
        addMissing(k, "GetFullPathNameW", 4, [this](Cpu &c) {
            Scratch scratch(*this);
            const uint32_t name = scratch.text(wideString(c, c.arg(0)));
            const uint32_t full = scratch.block(4096);
            callStandIn("KERNEL32.dll", "GetFullPathNameA", {name, 4096, full, 0});
            const std::string path = c.string(full);
            const std::u16string units = wideUnits(c, path);
            const uint32_t length = uint32_t(units.size());
            if (length >= c.arg(1))
                return length + 1;
            writeWide(c, c.arg(2), path, c.arg(1));
            if (c.arg(3)) {
                const uint32_t file = uint32_t(units.rfind(u'\\') + 1);
                c.write32(c.arg(3), file < length ? c.arg(2) + 2 * file : 0);
            }
            return length;
        });
    // GetTempFileName(folder, prefix, number, out): folder\preNNNN.TMP, the
    // number in hexadecimal. Without one, the first of a name not there,
    // from the clock's on, and the file is made.
    addMissing(k, "GetTempFileNameA", 4, [this](Cpu &c) {
        std::string folder = c.string(c.arg(0));
        if (!folder.empty() && !text::endsWith(codePage(), folder, '\\'))
            folder += '\\';
        const std::string prefix = folder + c.string(c.arg(1), 3);
        const uint32_t given = c.arg(2) & 0xffff;
        uint32_t number = given ? given : std::max(milliseconds() & 0xffff, 1u);
        for (int tries = 0; tries < 0xffff; ++tries) {
            char tail[16];
            std::snprintf(tail, sizeof tail, "%X.TMP", number);
            if (!c.writeString(c.arg(3), prefix + tail, kMaxPath))
                return 0u;
            if (given)
                return number;
            if (callStandIn("KERNEL32.dll", "GetFileAttributesA", {c.arg(3)}) == kInvalid) {
                const uint32_t made = callStandIn("KERNEL32.dll", "CreateFileA",
                                                  {c.arg(3), 0x40000000u, 0, 0, 1, 0, 0}); // GENERIC_WRITE, CREATE_NEW
                if (made == kInvalid)
                    return 0u;
                callStandIn("KERNEL32.dll", "CloseHandle", {made});
                return number;
            }
            number = number == 0xffff ? 1 : number + 1;
        }
        return 0u;
    });
    addMissing(k, "GetTempFileNameW", 4, [this](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t name = scratch.block(kMaxPath);
        const uint32_t number =
            callStandIn("KERNEL32.dll", "GetTempFileNameA",
                        {scratch.text(wideString(c, c.arg(0))), scratch.text(wideString(c, c.arg(1))), c.arg(2), name});
        return number && writeWide(c, c.arg(3), c.string(name), kMaxPath) ? number : 0u;
    });

    // Sizes and places in 64 bits, though no file here is above 2 GB.
    addMissing(k, "GetFileSizeEx", 2, [this](Cpu &c) {
        const uint32_t size = callStandIn("KERNEL32.dll", "GetFileSize", {c.arg(0), 0});
        if (size == kInvalid || !c.valid(c.arg(1), 8))
            return 0u;
        write64(c, c.arg(1), size);
        return 1u;
    });
    // SetFilePointerEx(file, distance (64 bits), place out, method)
    addMissing(k, "SetFilePointerEx", 5, [this](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t high = scratch.block(4);
        c.write32(high, c.arg(2));
        const uint32_t place = callStandIn("KERNEL32.dll", "SetFilePointer", {c.arg(0), c.arg(1), high, c.arg(4)});
        if (place == kInvalid)
            return 0u;
        if (c.arg(3))
            write64(c, c.arg(3), place);
        return 1u;
    });
    addMissing(k, "SetFileTime", 4, [](Cpu &) { return 1u; });
    // No other program has a file open to be kept from it.
    addMissing(k, "LockFile", 5, [](Cpu &) { return 1u; });
    addMissing(k, "UnlockFile", 5, [](Cpu &) { return 1u; });

    // Times.
    addMissing(k, "SystemTimeToFileTime", 2, [this](Cpu &c) {
        const uint32_t in = c.arg(0);
        if (!c.valid(in, 16) || !c.valid(c.arg(1), 8))
            return 0u;
        const auto field = [&](uint32_t i) { return uint32_t(c.read16(in + 2 * i)); };
        const std::chrono::year_month_day date{std::chrono::year(int(field(0))), std::chrono::month(field(1)),
                                               std::chrono::day(field(3))};
        if (!date.ok() || field(0) < 1601 || field(4) > 23 || field(5) > 59 || field(6) > 59 || field(7) > 999) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        using std::chrono::sys_days;
        const sys_days epoch{std::chrono::year(1601) / 1 / 1};
        const uint64_t days = uint64_t((sys_days(date) - epoch).count());
        const uint64_t seconds = ((days * 24 + field(4)) * 60 + field(5)) * 60 + field(6);
        write64(c, c.arg(1), (seconds * 1000 + field(7)) * 10000);
        return 1u;
    });
    addMissing(k, "GetSystemTimeAsFileTime", 1, [this](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t now = scratch.block(16);
        callStandIn("KERNEL32.dll", "GetSystemTime", {now});
        callStandIn("KERNEL32.dll", "SystemTimeToFileTime", {now, c.arg(0)});
        return 0u;
    });
    addMissing(k, "LocalFileTimeToFileTime", 2, [this](Cpu &c) {
        if (!c.valid(c.arg(0), 8) || !c.valid(c.arg(1), 8))
            return 0u;
        Scratch scratch(*this);
        const uint32_t zone = scratch.block(172); // TIME_ZONE_INFORMATION, its first field the bias in minutes
        callStandIn("KERNEL32.dll", "GetTimeZoneInformation", {zone});
        const int64_t bias = int64_t(int32_t(c.read32(zone))) * kTicksPerMinute;
        write64(c, c.arg(1), read64(c, c.arg(0)) + uint64_t(bias));
        return 1u;
    });

    // Volumes.
    if (provides(k, "GetVolumeInformationA"))
        addMissing(k, "GetVolumeInformationW", 8, [this](Cpu &c) {
            Scratch scratch(*this);
            const uint32_t root = c.arg(0) ? scratch.text(wideString(c, c.arg(0))) : 0;
            const uint32_t label = scratch.block(kMaxPath);
            const uint32_t system = scratch.block(kMaxPath);
            if (!callStandIn("KERNEL32.dll", "GetVolumeInformationA",
                             {root, label, kMaxPath, c.arg(3), c.arg(4), c.arg(5), system, kMaxPath}))
                return 0u;
            if (c.arg(1))
                writeWide(c, c.arg(1), c.string(label), c.arg(2));
            if (c.arg(6))
                writeWide(c, c.arg(6), c.string(system), c.arg(7));
            return 1u;
        });
    // GetDiskFreeSpaceEx(folder, free to the caller, total, free), bytes.
    if (provides(k, "GetDiskFreeSpaceA"))
        addMissing(k, "GetDiskFreeSpaceExA", 4, [this](Cpu &c) {
            Scratch scratch(*this);
            const uint32_t root = c.arg(0) ? scratch.text(c.string(c.arg(0), 3)) : 0;
            const uint32_t counts = scratch.block(16); // sectors a cluster, bytes a sector, free clusters, all
            if (!callStandIn("KERNEL32.dll", "GetDiskFreeSpaceA", {root, counts, counts + 4, counts + 8, counts + 12}))
                return 0u;
            const uint64_t cluster = uint64_t(c.read32(counts)) * c.read32(counts + 4);
            const uint64_t free = cluster * c.read32(counts + 8);
            const uint64_t values[] = {free, cluster * c.read32(counts + 12), free};
            for (int i = 0; i < 3; ++i)
                if (c.arg(i + 1))
                    write64(c, c.arg(i + 1), values[i]);
            return 1u;
        });
    addWide(k, "GetDiskFreeSpaceEx", "s---");

    // INI files.
    addWide(k, "GetPrivateProfileString", "ssslns");
    addMissing(k, "GetPrivateProfileIntA", 4, [this](Cpu &c) {
        Scratch scratch(*this);
        const uint32_t text = scratch.block(64);
        const uint32_t length = callStandIn("KERNEL32.dll", "GetPrivateProfileStringA",
                                            {c.arg(0), c.arg(1), scratch.text(""), text, 64, c.arg(3)});
        return length ? uint32_t(std::strtol(c.string(text).c_str(), nullptr, 10)) : c.arg(2);
    });
    addWide(k, "GetPrivateProfileInt", "ss-s");
    // WritePrivateProfileString(section, key, value, file): no value takes
    // the key out, no key the section.
    addMissing(k, "WritePrivateProfileStringA", 4, [this](Cpu &c) {
        if (!c.arg(0) || !c.arg(3))
            return 0u;
        std::string name = c.string(c.arg(3));
        if (!hasFolder(name))
            name = "C:\\WINDOWS\\" + name;
        const std::string full = fullPath(name);
        const auto from = mapPath ? mapPath(full, false) : std::nullopt;
        const auto to = mapPath ? mapPath(full, true) : std::nullopt;
        std::vector<std::string> lines;
        if (from) {
            std::ifstream in(*from, std::ios::binary);
            for (std::string line; std::getline(in, line);) {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                lines.push_back(line);
            }
        }
        const auto given = [&](int i) { return c.arg(i) ? std::optional(c.string(c.arg(i))) : std::nullopt; };
        lines = withProfileValue(codePage(), std::move(lines), c.string(c.arg(0)), given(1), given(2));
        std::ofstream out;
        if (to) {
            std::error_code ignored;
            std::filesystem::create_directories(to->parent_path(), ignored);
            out.open(*to, std::ios::binary);
        }
        for (const std::string &line : lines)
            out << line << "\r\n";
        out.close();
        if (!out) {
            _lastError = kErrorAccessDenied;
            return 0u;
        }
        return 1u;
    });
    addWide(k, "WritePrivateProfileString", "ssss");
}

// The other libraries.

void Win32Process::addRemoteProcedureCalls() {
    const char *r = "RPCRT4.dll";
    // UuidCreate: random ones (version 4), the same each run on a fixed date.
    // Seeded by the first call, as the date is set after the process is made.
    addMissing(r, "UuidCreate", 1, [this, generator = std::optional<std::mt19937>()](Cpu &c) mutable {
        if (!generator)
            generator.emplace(fixedDate ? uint32_t(fixedDate)
                                        : uint32_t(std::chrono::system_clock::now().time_since_epoch().count()));
        constexpr uint32_t kInvalidArg = 87; // RPC_S_INVALID_ARG
        if (!c.valid(c.arg(0), 16))
            return kInvalidArg;
        for (uint32_t i = 0; i < 16; i += 4)
            c.write32(c.arg(0) + i, uint32_t((*generator)()));
        c.write8(c.arg(0) + 7, uint8_t(0x40 | (c.read8(c.arg(0) + 7) & 0x0f)));
        c.write8(c.arg(0) + 8, uint8_t(0x80 | (c.read8(c.arg(0) + 8) & 0x3f)));
        return 0u;
    });
    // UuidCompare(a, b, status*): -1, 0 or 1, field by field; a null pointer
    // is the UUID of zeros.
    addMissing(r, "UuidCompare", 3, [](Cpu &c) {
        const auto fields = [&c](uint32_t at) {
            std::array<uint32_t, 11> out{};
            if (at) {
                out = {c.read32(at), c.read16(at + 4), c.read16(at + 6)};
                for (uint32_t i = 0; i < 8; ++i)
                    out[3 + i] = c.read8(at + 8 + i);
            }
            return out;
        };
        const auto a = fields(c.arg(0));
        const auto b = fields(c.arg(1));
        if (c.arg(2))
            c.write32(c.arg(2), 0); // RPC_S_OK
        return a < b ? 0xffffffffu : a > b ? 1u : 0u;
    });
}

void Win32Process::addXpLibraryCalls() {
    const auto yes = [](Cpu &) { return 1u; };
    const auto no = [](Cpu &) { return 0u; };

    // SHELL32: the special folders, by SHGetFolderPathA where the drives
    // bring it, else as SHGetSpecialFolderLocation has them.
    const char *s = "SHELL32.dll";
    for (const char *dll : {s, "SHFOLDER.dll"})
        if (provides(dll, "SHGetFolderPathA"))
            addMissing(dll, "SHGetFolderPathW", 5, [this, dll](Cpu &c) {
                Scratch scratch(*this);
                const uint32_t path = scratch.block(kMaxPath);
                const uint32_t result =
                    callStandIn(dll, "SHGetFolderPathA", {c.arg(0), c.arg(1), c.arg(2), c.arg(3), path});
                if (!result)
                    writeWide(c, c.arg(4), c.string(path), kMaxPath);
                return result;
            });
    // SHGetSpecialFolderPath(window, path, folder, create)
    addMissing(s, "SHGetSpecialFolderPathA", 4, [this, s](Cpu &c) {
        if (provides(s, "SHGetFolderPathA"))
            return callStandIn(s, "SHGetFolderPathA",
                               {c.arg(0), (c.arg(2) & 0xff) | (c.arg(3) ? 0x8000u : 0u), 0, 0, c.arg(1)}) == 0
                       ? 1u
                       : 0u;
        Scratch scratch(*this);
        const uint32_t list = scratch.block(4);
        if (callStandIn(s, "SHGetSpecialFolderLocation", {c.arg(0), c.arg(2), list}))
            return 0u;
        const uint32_t found = callStandIn(s, "SHGetPathFromIDListA", {c.read32(list), c.arg(1)});
        _arena->free(c.read32(list));
        return found;
    });
    const auto widePath = [this, s](const char *narrow, std::vector<uint32_t> args, size_t at, uint32_t out) {
        Scratch scratch(*this);
        args[at] = scratch.block(kMaxPath);
        const uint32_t result = callStandIn(s, narrow, args);
        return result && writeWide(_cpu, out, _cpu.string(args[at]), kMaxPath) ? 1u : 0u;
    };
    addMissing(s, "SHGetSpecialFolderPathW", 4, [widePath](Cpu &c) {
        return widePath("SHGetSpecialFolderPathA", {c.arg(0), 0, c.arg(2), c.arg(3)}, 1, c.arg(1));
    });
    addMissing(s, "SHGetPathFromIDListW", 2,
               [widePath](Cpu &c) { return widePath("SHGetPathFromIDListA", {c.arg(0), 0}, 1, c.arg(1)); });

    // ole32: memory, and GUIDs as text.
    const char *o = "ole32.dll";
    addMissing(o, "CoTaskMemAlloc", 1, [this](Cpu &c) { return _arena->alloc(std::max(c.arg(0), 1u)); });
    addMissing(o, "CoTaskMemFree", 1, [this](Cpu &c) {
        _arena->free(c.arg(0));
        return 0u;
    });
    addMissing(o, "CoTaskMemRealloc", 2, [this](Cpu &c) {
        const uint32_t old = c.arg(0);
        const uint32_t block = c.arg(1) || !old ? _arena->alloc(std::max(c.arg(1), 1u)) : 0;
        const uint32_t kept = block ? std::min(_arena->size(old), c.arg(1)) : 0;
        for (uint32_t i = 0; i < kept; ++i)
            c.write8(block + i, c.read8(old + i));
        if (block || !c.arg(1))
            _arena->free(old);
        return block;
    });
    addMissing(o, "OleInitialize", 1, no); // S_OK
    addMissing(o, "OleUninitialize", 0, no);
    addMissing(o, "CoFreeUnusedLibraries", 0, no);
    // StringFromGUID2(guid, out, room): the characters written, the NUL's
    // among them.
    addMissing(o, "StringFromGUID2", 3, [](Cpu &c) {
        if (!c.valid(c.arg(0), 16) || c.arg(2) < kGuidLength + 1)
            return 0u;
        std::string text = "{00000000-0000-0000-0000-000000000000}";
        for (uint32_t i = 0; i < 16; ++i) {
            char digits[3];
            std::snprintf(digits, sizeof digits, "%02X", unsigned(c.read8(c.arg(0) + i)));
            text.replace(kGuidDigits[i], 2, digits);
        }
        return writeWide(c, c.arg(1), text, c.arg(2)) ? uint32_t(kGuidLength + 1) : 0u;
    });
    const auto parseGuid = [](Cpu &c) {
        constexpr uint32_t kBadClassString = 0x800401f3u; // CO_E_CLASSSTRING
        if (!c.valid(c.arg(1), 16))
            return kInvalidArgument;
        const std::string text = wideString(c, c.arg(0));
        if (text.size() != kGuidLength || text.front() != '{' || text.back() != '}')
            return kBadClassString;
        for (size_t i = 1; i + 1 < text.size(); ++i) {
            const bool dash = i == 9 || i == 14 || i == 19 || i == 24;
            if (dash ? text[i] != '-' : !std::isxdigit(uint8_t(text[i])))
                return kBadClassString;
        }
        for (uint32_t i = 0; i < 16; ++i)
            c.write8(c.arg(1) + i, uint8_t(std::strtoul(text.substr(kGuidDigits[i], 2).c_str(), nullptr, 16)));
        return 0u;
    };
    addMissing(o, "CLSIDFromString", 2, parseGuid);
    addMissing(o, "IIDFromString", 2, parseGuid);

    // ADVAPI32 and KERNEL32: who's asking. The user is the one the special
    // folders are for.
    const char *a = "ADVAPI32.dll";
    // GetUserName(out, size): the size, in and out, counts the NUL.
    const auto userName = [this](Cpu &c, bool wide) {
        constexpr std::string_view kUser = "User";
        const uint32_t room = c.valid(c.arg(1), 4) ? c.read32(c.arg(1)) : 0;
        c.write32(c.arg(1), uint32_t(kUser.size() + 1));
        if (room <= kUser.size() || !writeText(c, c.arg(0), kUser, room, wide)) {
            _lastError = kErrorInsufficientBuffer;
            return 0u;
        }
        return 1u;
    };
    addMissing(a, "GetUserNameA", 2, [userName](Cpu &c) { return userName(c, false); });
    addMissing(a, "GetUserNameW", 2, [userName](Cpu &c) { return userName(c, true); });
    addMissing("KERNEL32.dll", "GetComputerNameW", 2, [this](Cpu &c) {
        const uint32_t room = c.valid(c.arg(1), 4) ? std::min(c.read32(c.arg(1)), 0x100u) : 0;
        Scratch scratch(*this);
        const uint32_t name = scratch.block(room);
        const uint32_t got = callStandIn("KERNEL32.dll", "GetComputerNameA", {name, c.arg(1)});
        return got && writeWide(c, c.arg(0), c.string(name), room) ? 1u : 0u;
    });

    addMissing("COMCTL32.dll", "InitCommonControlsEx", 1, yes);

    // IMM32: there's no input method, so no window has a context.
    const char *i = "IMM32.dll";
    addMissing(i, "ImmGetContext", 1, no);
    addMissing(i, "ImmCreateContext", 0, no);
    addMissing(i, "ImmDestroyContext", 1, no);
    addMissing(i, "ImmReleaseContext", 2, yes);
    addMissing(i, "ImmAssociateContext", 2, no);
    addMissing(i, "ImmAssociateContextEx", 3, yes);
    addMissing(i, "ImmDisableIME", 1, yes);
    addMissing(i, "ImmGetDefaultIMEWnd", 1, no);
    addMissing(i, "ImmIsIME", 1, no);
    addMissing(i, "ImmGetOpenStatus", 1, no);
    addMissing(i, "ImmSetOpenStatus", 2, no);
    addMissing(i, "ImmNotifyIME", 4, no);
    addMissing(i, "ImmGetConversionStatus", 3, no);
    addMissing(i, "ImmSetConversionStatus", 3, no);
    addMissing(i, "ImmSetCompositionWindow", 2, no);
    addMissing(i, "ImmSetCandidateWindow", 2, no);
    addMissing(i, "ImmGetCompositionStringA", 4, no);
    addMissing(i, "ImmGetCompositionStringW", 4, no);
    addMissing(i, "ImmGetCandidateListA", 4, no);
    addMissing(i, "ImmGetCandidateListW", 4, no);

    // SHLWAPI: paths, each in both forms.
    const char *p = "SHLWAPI.dll";
    for (const bool wide : {false, true}) {
        const std::string suffix = wide ? "W" : "A";
        const auto attributes = [this, wide](Cpu &c) {
            Scratch scratch(*this);
            return callStandIn("KERNEL32.dll", "GetFileAttributesA", {scratch.text(readText(c, c.arg(0), wide))});
        };
        // Where a path's last part starts, and its extension (its end if none).
        const auto lastOf = [this](const std::string &path, const char *of) {
            size_t after = 0;
            for (; *of; ++of)
                after = std::max(after, text::lastOf(codePage(), path, *of) + 1);
            return after; // 0 if there's none
        };
        const auto fileAt = [lastOf](const std::string &path) {
            const size_t after = lastOf(path, "\\/:");
            return after == path.size() ? size_t(0) : after;
        };
        const auto extensionAt = [lastOf](const std::string &path) {
            const size_t dot = lastOf(path, ".");
            return !dot || lastOf(path, "\\ ") > dot ? path.size() : dot - 1;
        };
        // How far into the program's text, in bytes, a place in it read narrow is.
        const auto offset = [wide](const Cpu &c, const std::string &path, size_t at) {
            return wide ? uint32_t(2 * wideUnits(c, path.substr(0, at)).size()) : uint32_t(at);
        };
        addMissing(p, "PathFileExists" + suffix, 1,
                   [attributes](Cpu &c) { return attributes(c) != kInvalid ? 1u : 0u; });
        addMissing(p, "PathIsDirectory" + suffix, 1, [attributes](Cpu &c) {
            const uint32_t found = attributes(c);
            return found != kInvalid ? found & kDirectoryAttribute : 0u;
        });
        addMissing(p, "PathFindFileName" + suffix, 1, [wide, offset, fileAt](Cpu &c) {
            const std::string path = readText(c, c.arg(0), wide);
            return c.arg(0) + offset(c, path, fileAt(path));
        });
        addMissing(p, "PathFindExtension" + suffix, 1, [wide, offset, extensionAt](Cpu &c) {
            const std::string path = readText(c, c.arg(0), wide);
            return c.arg(0) + offset(c, path, extensionAt(path));
        });
        addMissing(p, "PathStripPath" + suffix, 1, [wide, fileAt](Cpu &c) {
            const std::string path = readText(c, c.arg(0), wide);
            writeText(c, c.arg(0), path.substr(fileAt(path)), uint32_t(path.size() + 1), wide);
            return 0u;
        });
        addMissing(p, "PathRemoveExtension" + suffix, 1, [wide, extensionAt](Cpu &c) {
            const std::string path = readText(c, c.arg(0), wide);
            writeText(c, c.arg(0), path.substr(0, extensionAt(path)), uint32_t(path.size() + 1), wide);
            return 0u;
        });
        // The last part and its backslash go, but a root keeps its own.
        addMissing(p, "PathRemoveFileSpec" + suffix, 1, [wide](Cpu &c) {
            const std::string path = readText(c, c.arg(0), wide);
            const size_t root = path.size() > 2 && path[1] == ':' && path[2] == '\\' ? 3
                                : path.size() > 1 && path[1] == ':'                  ? 2
                                : path.starts_with('\\')                             ? 1
                                                                                     : 0;
            const size_t slash = text::lastOf(c.codePage, path, '\\');
            const size_t end = std::max(root, slash == std::string::npos ? 0 : slash);
            if (end >= path.size())
                return 0u;
            writeText(c, c.arg(0), path.substr(0, end), uint32_t(path.size() + 1), wide);
            return 1u;
        });
        // The new end of the path; 0 if it would be too long.
        addMissing(p, "PathAddBackslash" + suffix, 1, [wide, offset](Cpu &c) {
            std::string path = readText(c, c.arg(0), wide);
            if (!path.empty() && !text::endsWith(c.codePage, path, '\\'))
                path += '\\';
            if (path.size() >= kMaxPath || !writeText(c, c.arg(0), path, uint32_t(path.size() + 1), wide))
                return 0u;
            return c.arg(0) + offset(c, path, path.size());
        });
        addMissing(p, "PathIsRelative" + suffix, 1, [wide](Cpu &c) {
            const std::string path = readText(c, c.arg(0), wide);
            return path.starts_with('\\') || (path.size() > 1 && path[1] == ':') ? 0u : 1u;
        });
        // PathAppend(path, more) and PathCombine(out, folder, file): joined
        // with one backslash, and "." and ".." worked out.
        const auto join = [this, wide](Cpu &c, uint32_t out, const std::string &folder, const std::string &file) {
            std::string path = folder;
            if (!path.empty() && !text::endsWith(codePage(), path, '\\') && !file.empty() && !file.starts_with('\\'))
                path += '\\';
            path += file;
            std::vector<std::string> parts;
            const size_t root = path.size() > 2 && path[1] == ':' && path[2] == '\\' ? 3
                                : path.starts_with('\\')                             ? 1
                                                                                     : 0;
            for (size_t at = root; at < path.size();) {
                const size_t slash = std::min(text::firstOf(codePage(), path, '\\', at), path.size());
                const std::string part = path.substr(at, slash - at);
                if (part == "..") {
                    if (!parts.empty())
                        parts.pop_back();
                } else if (part != ".") {
                    parts.push_back(part);
                }
                at = slash + 1;
            }
            std::string joined = path.substr(0, root);
            for (size_t n = 0; n < parts.size(); ++n)
                joined += (n ? "\\" : "") + parts[n];
            if (joined.size() >= kMaxPath)
                return 0u;
            return writeText(c, out, joined, kMaxPath, wide) ? out : 0u;
        };
        addMissing(p, "PathAppend" + suffix, 2, [wide, join](Cpu &c) {
            std::string more = readText(c, c.arg(1), wide);
            more.erase(0, std::min(more.find_first_not_of('\\'), more.size()));
            return join(c, c.arg(0), readText(c, c.arg(0), wide), more) ? 1u : 0u;
        });
        addMissing(p, "PathCombine" + suffix, 3, [wide, join](Cpu &c) {
            const std::string folder = c.arg(1) ? readText(c, c.arg(1), wide) : std::string();
            const std::string file = c.arg(2) ? readText(c, c.arg(2), wide) : std::string();
            if (file.size() > 1 && file[1] == ':')
                return join(c, c.arg(0), "", file);
            if (file.starts_with('\\')) // from the folder's drive
                return join(c, c.arg(0), folder.size() > 1 && folder[1] == ':' ? folder.substr(0, 2) : "", file);
            return join(c, c.arg(0), folder, file);
        });
    }
}

} // namespace reluva::x86
