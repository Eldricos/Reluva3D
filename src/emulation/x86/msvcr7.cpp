// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Visual C++ .NET 2002's and 2003's runtimes have beyond MSVCRT.dll's
// stand-in: the process, C++'s classes and type information, and maths.

#include "common/maths.h"
#include "emulation/x86/crt7.h"
#include "emulation/x86/crt_exceptions.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/windows_version.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>

namespace reluva::x86 {

namespace {

// _osplatform, _osver, _winmajor, _winminor and _winver: the version's,
// or Windows XP's without one. On 95 to Me, _osver is the build alone.
std::array<uint32_t, 5> runtimeVersion(const WindowsVersion *version) {
    if (!version)
        return {2, 2600, 5, 1, 0x501};
    return {version->platform, version->build, version->major, version->minor, version->major << 8 | version->minor};
}

} // namespace

void Crt7::real(const char *name, std::function<double(Cpu &)> fn) {
    p.provide(s->dll, name, [fn = std::move(fn)](Cpu &cpu) {
        cpu.fpuPush(fn(cpu));
        return 0u;
    });
}

void Crt7::large(const char *name, std::function<uint64_t(Cpu &)> fn) {
    p.provide(s->dll, name, [fn = std::move(fn)](Cpu &cpu) {
        const uint64_t v = fn(cpu);
        cpu.reg[Cpu::EAX] = uint32_t(v);
        cpu.reg[Cpu::EDX] = uint32_t(v >> 32);
        return 0u;
    });
}

void Crt7::thiscall(const char *name, int args, std::function<uint32_t(Cpu &, uint32_t self)> fn) {
    const uint32_t pop = uint32_t(args) * 4;
    p.provide(s->dll, name, [fn = std::move(fn), pop](Cpu &cpu) {
        cpu.reg[Cpu::EAX] = fn(cpu, cpu.reg[Cpu::ECX]);
        return pop;
    });
}

uint32_t Crt7::callBack(uint32_t function, const std::vector<uint32_t> &args) {
    uint32_t result = 0;
    if (Error e = c.call(function, args, result))
        c.abort(e.message);
    return result;
}

uint32_t Crt7::system(const char *dll, const char *name, const std::vector<uint32_t> &args, uint32_t missing) {
    const uint32_t function = p.provided(dll, name);
    return function ? callBack(function, args) : missing;
}

namespace {

// A command line's arguments, by the rules Microsoft gives ("Parsing C
// Command-Line Arguments"): the program's name ends at the closing quote or
// the first blank; after it, backslashes only escape before a quote.
std::vector<std::string> parseArguments(const std::string &line) {
    const auto blank = [](char ch) { return ch == ' ' || ch == '\t'; };
    std::vector<std::string> out(1);
    size_t i = 0;
    bool quoted = false;
    for (; i < line.size() && (quoted || !blank(line[i])); ++i) {
        if (line[i] == '"')
            quoted = !quoted;
        else
            out[0] += line[i];
    }
    while (true) {
        while (i < line.size() && blank(line[i]))
            ++i;
        if (i >= line.size())
            return out;
        std::string argument;
        quoted = false;
        while (i < line.size() && (quoted || !blank(line[i]))) {
            size_t slashes = 0;
            for (; i < line.size() && line[i] == '\\'; ++i)
                ++slashes;
            if (i >= line.size() || line[i] != '"') {
                argument.append(slashes, '\\');
                if (i < line.size() && !(blank(line[i]) && !quoted))
                    argument += line[i++];
                continue;
            }
            argument.append(slashes / 2, '\\');
            if (slashes % 2)
                argument += '"';
            else if (quoted && i + 1 < line.size() && line[i + 1] == '"')
                argument += line[++i]; // two together, within quotes: one
            else
                quoted = !quoted;
            ++i;
        }
        out.push_back(argument);
    }
}

} // namespace

void Crt7::readArguments() {
    if (c.read32(argvAt))
        return;
    const std::string line = c.string(p.commandLineAddress(), 0x8000);
    const std::vector<std::string> arguments = parseArguments(line);
    const uint32_t count = uint32_t(arguments.size());
    const uint32_t narrow = s->alloc(4 * count + 4);
    const uint32_t wide = s->alloc(4 * count + 4);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t size = uint32_t(arguments[i].size() + 1);
        c.write32(narrow + 4 * i, s->alloc(size));
        c.writeString(c.read32(narrow + 4 * i), arguments[i], size);
        c.write32(wide + 4 * i, s->alloc(2 * size));
        for (uint32_t k = 0; k + 1 < size; ++k)
            c.write16(c.read32(wide + 4 * i) + 2 * k, uint8_t(arguments[i][k]));
    }
    const uint32_t wideLine = s->alloc(uint32_t(2 * line.size() + 2));
    for (uint32_t k = 0; k < line.size(); ++k)
        c.write16(wideLine + 2 * k, uint8_t(line[k]));
    c.write32(argc, count);
    c.write32(argvAt, narrow);
    c.write32(wargvAt, wide);
    c.write32(wcmdln, wideLine);
    c.write32(s->acmdln, p.commandLineAddress()); // it moves as an engine sets it
}

void Crt7::addProcess() {
    // Variables, each with the function that gives its address.
    const auto variable = [this](const char *name, uint32_t address) {
        data(name, address);
        provideCdecl(("__p_" + std::string(name)).c_str(), [address](Cpu &) { return address; });
    };
    const auto constant = [this, &variable](const char *name, uint32_t value) {
        const uint32_t at = s->alloc(4);
        c.write32(at, value);
        variable(name, at);
        return at;
    };
    argc = s->alloc(4);
    argvAt = s->alloc(4);
    wargvAt = s->alloc(4);
    wcmdln = s->alloc(4);
    environAt = s->alloc(4);
    text = s->alloc(1024);
    wideText = s->alloc(1024);
    c.write32(environAt, s->envp);
    variable("__argc", argc);
    variable("__argv", argvAt);
    variable("__wargv", wargvAt);
    variable("__initenv", environAt);
    variable("_environ", environAt);
    variable("_wcmdln", wcmdln);
    variable("_acmdln", s->acmdln);
    data("_fmode", s->fmode);
    data("_commode", s->commode);
    provideCdecl("__p__iob", [this](Cpu &) { return s->iob; });
    constant("_pgmptr", c.read32(s->argv));
    // The version setWindowsVersion gives, before or after, or else
    // Windows XP's, as GetVersionExA gives it.
    const std::array<uint32_t, 5> version = runtimeVersion(p.windowsVersion());
    const std::array<uint32_t, 5> versionAt = {constant("_osplatform", version[0]), constant("_osver", version[1]),
                                               constant("_winmajor", version[2]), constant("_winminor", version[3]),
                                               constant("_winver", version[4])};
    p.followWindowsVersion([&p = p, &c = c, versionAt] {
        const std::array<uint32_t, 5> now = runtimeVersion(p.windowsVersion());
        for (size_t i = 0; i < now.size(); ++i)
            c.write32(versionAt[i], now[i]);
    });
    const uint32_t huge = s->alloc(8);
    writeDouble(c, huge, std::numeric_limits<double>::infinity());
    data("_HUGE", huge);
    const uint32_t doserrno = s->alloc(4);
    provideCdecl("__doserrno", [doserrno](Cpu &) { return doserrno; });

    provideCdecl("__getmainargs", [this](Cpu &cpu) {
        readArguments();
        cpu.write32(cpu.arg(0), cpu.read32(argc));
        cpu.write32(cpu.arg(1), cpu.read32(argvAt));
        cpu.write32(cpu.arg(2), s->envp);
        return 0u;
    });
    provideCdecl("__wgetmainargs", [this](Cpu &cpu) {
        readArguments();
        cpu.write32(cpu.arg(0), cpu.read32(argc));
        cpu.write32(cpu.arg(1), cpu.read32(wargvAt));
        cpu.write32(cpu.arg(2), s->envp);
        return 0u;
    });

    // Ending. As with MSVCRT's, what atexit was given isn't run.
    const auto nothing = [](Cpu &) { return 0u; };
    provideCdecl("_cexit", nothing);
    provideCdecl("_c_exit", nothing);
    provideCdecl("_amsg_exit", [this](Cpu &cpu) {
        p.exited = 255;
        cpu.abort("the C runtime ended the program with error " + std::to_string(cpu.arg(0)));
        return 0u;
    });
    provideCdecl("_assert", [this](Cpu &cpu) { // (expression, file, line)
        cpu.abort("assertion failed: " + s->str(cpu.arg(0)) + ", " + s->str(cpu.arg(1)) + " line " +
                  std::to_string(cpu.arg(2)));
        return 0u;
    });
    provideCdecl("__security_error_handler", [](Cpu &cpu) {
        cpu.abort("the program found its stack overwritten (__security_error_handler)");
        return 0u;
    });
    alias("__CppXcptFilter", "_XcptFilter");
    provideCdecl("__uncaught_exception", [this](Cpu &) { return uint32_t(s->exceptions->uncaught()); });

    // Handlers of the program's: each call sets one and gives the last.
    const auto keeps = [this](const char *name, uint32_t Crt7::*handler) {
        provideCdecl(name, [this, handler](Cpu &cpu) { return std::exchange(this->*handler, cpu.arg(0)); });
    };
    keeps("?set_unexpected@@YAP6AXXZP6AXXZ@Z", &Crt7::unexpectedHandler);
    keeps("?_set_new_handler@@YAP6AHI@ZP6AHI@Z@Z", &Crt7::newHandler);
    keeps("?_set_new_mode@@YAHH@Z", &Crt7::newMode);
    keeps("_set_purecall_handler", &Crt7::purecallHandler);
    provideCdecl("?_query_new_handler@@YAP6AHI@ZXZ", [this](Cpu &) { return newHandler; });
    provideCdecl("?_query_new_mode@@YAHXZ", [this](Cpu &) { return newMode; });
    provideCdecl("_callnewh", [this](Cpu &cpu) {
        const uint32_t size = cpu.arg(0);
        return newHandler ? callBack(newHandler, {size}) : 0u;
    });
    provideCdecl("_purecall", [this](Cpu &cpu) {
        if (purecallHandler)
            callBack(purecallHandler, {});
        cpu.abort("a pure virtual function was called");
        return 0u;
    });

    alias("??_U@YAPAXI@Z", "??2@YAPAXI@Z"); // operator new[]
    alias("??_V@YAXPAX@Z", "??3@YAXPAX@Z"); // operator delete[]
    provideCdecl("_get_heap_handle", [this](Cpu &) { return system("KERNEL32.dll", "GetProcessHeap", {}, 0); });
    provideCdecl("_heapchk", [](Cpu &) { return uint32_t(-2); }); // _HEAPOK
    provideCdecl("_heapmin", nothing);
    provideCdecl("_resetstkoflw", nothing);
    provideCdecl("_set_error_mode", nothing);
    provideCdecl("_set_SSE2_enable", nothing); // the processor hasn't got it
    provideCdecl("_lock", nothing);
    provideCdecl("_unlock", nothing);
    provideCdecl("signal", nothing); // the last handler: SIG_DFL
    provideCdecl("_getpid", [this](Cpu &) { return system("KERNEL32.dll", "GetCurrentProcessId", {}, 0x100); });
    provideCdecl("_sleep", [this](Cpu &cpu) {
        system("KERNEL32.dll", "Sleep", {cpu.arg(0)}, 0);
        return 0u;
    });

    // Aligned blocks: the block's own start is kept in the word before.
    provideCdecl("_aligned_malloc", [this](Cpu &cpu) -> uint32_t {
        const uint32_t size = cpu.arg(0);
        const uint32_t align = std::max(cpu.arg(1), 4u);
        if ((align & (align - 1)) || size > 0x7fffffff || align > 0x10000)
            return 0;
        const uint32_t block = s->alloc(size + align + 4);
        if (!block)
            return 0;
        const uint32_t at = (block + 4 + align - 1) & ~(align - 1);
        cpu.write32(at - 4, block);
        return at;
    });
    provideCdecl("_aligned_free", [this](Cpu &cpu) {
        if (cpu.arg(0))
            p.memory().free(cpu.read32(cpu.arg(0) - 4));
        return 0u;
    });

    // Threads: the host's where the engine has them (useHostThreads), else
    // in turns with the main one, as MSVCRT's.
    constexpr uint32_t kSuspended = 4;
    provideCdecl("_beginthreadex", [this](Cpu &cpu) { // (security, stack, start, arg, flags, id*)
        std::vector<uint32_t> args(6);
        for (int i = 0; i < 6; ++i)
            args[size_t(i)] = cpu.arg(i);
        if (p.provides("KERNEL32.dll", "CreateThread"))
            return system("KERNEL32.dll", "CreateThread", args, 0);
        if (args[4] & kSuspended) {
            cpu.abort("a thread was started suspended, which needs host threads");
            return 0u;
        }
        return p.startThread(args[2], args[3]);
    });
    provideCdecl("_endthreadex", [this](Cpu &cpu) {
        const uint32_t code = cpu.arg(0);
        if (p.provides("KERNEL32.dll", "ExitThread"))
            return system("KERNEL32.dll", "ExitThread", {code}, 0);
        if (p.inThread())
            p.threadEnd();
        else
            cpu.abort("the program ended its main thread (_endthreadex)");
        return 0u;
    });
    provideCdecl("_beginthread", [this](Cpu &cpu) { // (start, stack, arg)
        const uint32_t start = cpu.arg(0);
        const uint32_t arg = cpu.arg(2);
        return p.provides("KERNEL32.dll", "CreateThread")
                   ? system("KERNEL32.dll", "CreateThread", {0, 0, start, arg, 0, 0}, 0)
                   : p.startThread(start, arg);
    });
}

// C++'s classes, and type information.

namespace {

// Visual C++'s run-time type information, which its compiler (and clang,
// for the same target) writes into the program:
// - before a vftable, its locator: signature, the vftable's offset in the
//   whole object, the offset of a constructor displacement, the type's
//   descriptor and its hierarchy;
// - a hierarchy: signature, attributes, how many bases, their array (the
//   class itself first, each base followed by its own);
// - a base: its type's descriptor, how many bases it has itself, where it
//   is (offset; a virtual one's table's offset, or -1, and place in that),
//   attributes.
struct Base {
    uint32_t descriptor = 0;
    uint32_t contained = 0;
    uint32_t address = 0;
    bool hidden = false; // not reached by public bases alone
};

constexpr uint32_t kNoTable = 0xffffffffu; // no virtual base

struct WholeObject {
    uint32_t address = 0;
    uint32_t descriptor = 0;
    std::vector<Base> bases;
};

std::optional<WholeObject> wholeObject(const Cpu &c, uint32_t object) {
    if (!c.valid(object, 4) || !c.valid(c.read32(object) - 4, 4))
        return std::nullopt;
    const uint32_t locator = c.read32(c.read32(object) - 4);
    if (!c.valid(locator, 20) || c.read32(locator))
        return std::nullopt;
    WholeObject whole;
    whole.address = object - c.read32(locator + 4);
    if (const uint32_t displacement = c.read32(locator + 8))
        whole.address -= c.read32(object - displacement);
    whole.descriptor = c.read32(locator + 12);
    const uint32_t hierarchy = c.read32(locator + 16);
    if (!c.valid(hierarchy, 16))
        return std::nullopt;
    const uint32_t count = c.read32(hierarchy + 8);
    const uint32_t array = c.read32(hierarchy + 12);
    if (count > 0x10000 || !c.valid(array, 4 * count))
        return std::nullopt;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t at = c.read32(array + 4 * i);
        if (!c.valid(at, 24))
            return std::nullopt;
        Base base;
        base.descriptor = c.read32(at);
        base.contained = c.read32(at + 4);
        base.address = whole.address + c.read32(at + 8);
        if (const uint32_t table = c.read32(at + 12); table != 0xffffffffu) {
            const uint32_t virtualBases = whole.address + table;
            base.address += table + c.read32(c.read32(virtualBases) + c.read32(at + 16));
        }
        base.hidden = c.read32(at + 20) & 1;
        whole.bases.push_back(base);
    }
    return whole;
}

// The same type: descriptors of one class differ between modules, their
// names don't.
bool sameType(const Cpu &c, uint32_t a, uint32_t b) {
    return a == b || c.string(a + 8, 4096) == c.string(b + 8, 4096);
}

// dynamic_cast's result; 0 if there's no such base, or more than one.
uint32_t castTo(const Cpu &c, const WholeObject &whole, uint32_t from, uint32_t sourceType, uint32_t targetType) {
    std::set<uint32_t> down;
    std::set<uint32_t> across;
    bool sourceOpen = false; // a public base of the whole object
    for (size_t i = 0; i < whole.bases.size(); ++i) {
        const Base &base = whole.bases[i];
        if (base.address == from && !base.hidden && sameType(c, base.descriptor, sourceType))
            sourceOpen = true;
        if (!sameType(c, base.descriptor, targetType))
            continue;
        if (!base.hidden)
            across.insert(base.address);
        const size_t end = std::min(whole.bases.size(), i + 1 + base.contained);
        for (size_t k = i; k < end; ++k)
            if (whole.bases[k].address == from && (!whole.bases[k].hidden || base.hidden) &&
                sameType(c, whole.bases[k].descriptor, sourceType))
                down.insert(base.address);
    }
    if (down.size() == 1)
        return *down.begin();
    return down.empty() && sourceOpen && across.size() == 1 ? *across.begin() : 0;
}

// A descriptor's name as name() gives it: ".?AVInner@Outer@@" as "class
// Outer::Inner". Templates and other types keep their decoration.
std::string undecorated(const std::string &raw) {
    static constexpr std::pair<std::string_view, std::string_view> kKinds[] = {
        {".?AV", "class "}, {".?AU", "struct "}, {".?AT", "union "}, {".?AW4", "enum "}};
    for (const auto &[prefix, kind] : kKinds) {
        if (raw.rfind(prefix, 0) != 0 || raw.size() < prefix.size() + 3 || raw.substr(raw.size() - 2) != "@@")
            continue;
        std::string name;
        std::string part;
        for (const char ch : raw.substr(prefix.size(), raw.size() - prefix.size() - 1)) {
            if (ch == '?' || (ch == '@' && part.empty()))
                return raw;
            if (ch != '@') {
                part += ch;
                continue;
            }
            name = name.empty() ? part : part + "::" + name;
            part.clear();
        }
        return std::string(kind) + name;
    }
    return raw;
}

} // namespace

void Crt7::addClasses() {
    // bad_cast, bad_typeid and __non_rtti_object: laid out as exception,
    // and with its methods; each has a vftable of its own.
    const auto copyMessage = [this](uint32_t self, uint32_t vftable, uint32_t message) {
        c.write32(self, vftable);
        uint32_t copy = 0;
        if (message) {
            const uint32_t size = uint32_t(s->length(message) + 1);
            copy = s->alloc(size);
            c.writeString(copy, s->str(message), size);
        }
        c.write32(self + 4, copy);
        c.write32(self + 8, copy ? 1 : 0);
        return self;
    };
    const auto assign = [this, copyMessage](uint32_t self, uint32_t from) {
        if (self == from)
            return self;
        if (c.read32(self + 8))
            p.memory().free(c.read32(self + 4));
        return copyMessage(self, c.read32(self), c.read32(from + 4));
    };
    thiscall("??4exception@@QAEAAV0@ABV0@@Z", 1,
             [assign](Cpu &cpu, uint32_t self) { return assign(self, cpu.arg(0)); });
    for (const std::string name : {"bad_cast", "bad_typeid", "__non_rtti_object"}) {
        const uint32_t vftable = s->alloc(8);
        c.write32(vftable, c.read32(s->exceptionVftable));
        c.write32(vftable + 4, c.read32(s->exceptionVftable + 4));
        data(("??_7" + name + "@@6B@").c_str(), vftable);
        thiscall(("??0" + name + "@@QAE@PBD@Z").c_str(), 1,
                 [copyMessage, vftable](Cpu &cpu, uint32_t self) { return copyMessage(self, vftable, cpu.arg(0)); });
        thiscall(("??0" + name + "@@QAE@ABV0@@Z").c_str(), 1, [copyMessage, vftable](Cpu &cpu, uint32_t self) {
            return copyMessage(self, vftable, cpu.read32(cpu.arg(0) + 4));
        });
        thiscall(("??4" + name + "@@QAEAAV0@ABV0@@Z").c_str(), 1,
                 [assign](Cpu &cpu, uint32_t self) { return assign(self, cpu.arg(0)); });
        alias(("??1" + name + "@@UAE@XZ").c_str(), "??1exception@@UAE@XZ");
    }
    const uint32_t badCast = p.provided(s->dll, "??_7bad_cast@@6B@");
    thiscall("??0bad_cast@@QAE@ABQBD@Z", 1, [copyMessage, badCast](Cpu &cpu, uint32_t self) {
        return copyMessage(self, badCast, cpu.read32(cpu.arg(0)));
    });

    // The ThrowInfo of a class derived from exception: attributes, the
    // destructor, nothing, and the types it's caught as, each a
    // CatchableType: qualities, descriptor, where in the object, size, copy
    // constructor.
    const auto throwInfo = [this](const std::vector<std::string> &names) {
        const auto words = [this](const std::vector<uint32_t> &v) {
            const uint32_t at = s->alloc(uint32_t(4 * v.size()));
            for (uint32_t i = 0; i < v.size(); ++i)
                c.write32(at + 4 * i, v[i]);
            return at;
        };
        std::vector<uint32_t> types{uint32_t(names.size())};
        for (const std::string &name : names) {
            const std::string decorated = ".?AV" + name + "@@";
            const uint32_t descriptor = s->alloc(uint32_t(9 + decorated.size()));
            c.write32(descriptor, 0);
            c.write32(descriptor + 4, 0);
            c.writeString(descriptor + 8, decorated, uint32_t(decorated.size() + 1));
            types.push_back(
                words({0, descriptor, 0, kNoTable, 0, 12, p.provided(s->dll, "??0" + name + "@@QAE@ABV0@@Z")}));
        }
        return words({0, p.provided(s->dll, "??1" + names[0] + "@@UAE@XZ"), 0, words(types)});
    };
    // Throws one, on the stack, from a native.
    const auto throwNew = [this, copyMessage](const char *name, uint32_t info, const char *message) {
        constexpr uint32_t kSize = 12;
        const uint32_t object = c.reg[Cpu::ESP] - kSize;
        const uint32_t kept = s->alloc(uint32_t(std::strlen(message) + 1));
        c.writeString(kept, message, uint32_t(std::strlen(message) + 1));
        copyMessage(object, p.provided(s->dll, "??_7" + std::string(name) + "@@6B@"), kept);
        p.memory().free(kept);
        s->exceptions->throwObject(object, info, 0, kSize);
    };
    const uint32_t throwCast = throwInfo({"bad_cast", "exception"});
    const uint32_t throwTypeid = throwInfo({"bad_typeid", "exception"});
    const uint32_t throwNoTypes = throwInfo({"__non_rtti_object", "bad_typeid", "exception"});

    // __RTDynamicCast(object, its vftable's offset, from type, to type, whether to a reference)
    provideCdecl("__RTDynamicCast", [throwNew, throwCast, throwNoTypes](Cpu &cpu) -> uint32_t {
        const uint32_t object = cpu.arg(0);
        if (!object)
            return 0;
        const std::optional<WholeObject> whole = wholeObject(cpu, object);
        if (!whole) {
            throwNew("__non_rtti_object", throwNoTypes, "dynamic_cast of an object without type information");
            return 0;
        }
        const uint32_t result = castTo(cpu, *whole, object - cpu.arg(1), cpu.arg(2), cpu.arg(3));
        if (!result && cpu.arg(4))
            throwNew("bad_cast", throwCast, "dynamic_cast to a reference of another type");
        return result;
    });
    provideCdecl("__RTtypeid", [throwNew, throwTypeid, throwNoTypes](Cpu &cpu) -> uint32_t {
        const std::optional<WholeObject> whole = wholeObject(cpu, cpu.arg(0));
        if (!cpu.arg(0))
            throwNew("bad_typeid", throwTypeid, "typeid of a null pointer");
        else if (!whole)
            throwNew("__non_rtti_object", throwNoTypes, "typeid of an object without type information");
        return whole ? whole->descriptor : 0;
    });
    provideCdecl("__RTCastToVoid", [](Cpu &cpu) -> uint32_t {
        const std::optional<WholeObject> whole = wholeObject(cpu, cpu.arg(0));
        return whole ? whole->address : 0;
    });
    // type_info: a descriptor. Its vftable, a word for name()'s result, the
    // decorated name.
    thiscall("?raw_name@type_info@@QBEPBDXZ", 0, [](Cpu &, uint32_t self) { return self + 8; });
    thiscall("?name@type_info@@QBEPBDXZ", 0, [this](Cpu &cpu, uint32_t self) {
        uint32_t &kept = undecorated[self];
        if (!kept) {
            const std::string name = x86::undecorated(cpu.string(self + 8, 4096));
            kept = s->alloc(uint32_t(name.size() + 1));
            cpu.writeString(kept, name, uint32_t(name.size() + 1));
        }
        return kept;
    });
    thiscall("??8type_info@@QBEHABV0@@Z", 1,
             [](Cpu &cpu, uint32_t self) { return uint32_t(sameType(cpu, self, cpu.arg(0))); });
    thiscall("??9type_info@@QBEHABV0@@Z", 1,
             [](Cpu &cpu, uint32_t self) { return uint32_t(!sameType(cpu, self, cpu.arg(0))); });
    thiscall("?before@type_info@@QBEHABV1@@Z", 1, [](Cpu &cpu, uint32_t self) {
        return uint32_t(cpu.string(self + 8, 4096) < cpu.string(cpu.arg(0) + 8, 4096));
    });
}

void Crt7::addMaths() {
    const auto of1 = [this](const char *name, double (*fn)(double)) {
        real(name, [fn](Cpu &cpu) { return fn(argDouble(cpu, 0)); });
    };
    of1("acos", [](double x) { return maths::acos(x); });
    of1("asin", [](double x) { return maths::asin(x); });
    of1("cosh", [](double x) { return maths::cosh(x); });
    of1("sinh", [](double x) { return maths::sinh(x); });
    of1("tanh", [](double x) { return maths::tanh(x); });
    of1("log10", [](double x) { return maths::log10(x); });
    of1("_logb", [](double x) { return std::logb(x); });
    of1("_chgsign", [](double x) { return -x; });
    const auto of2 = [this](const char *name, double (*fn)(double, double)) {
        real(name, [fn](Cpu &cpu) { return fn(argDouble(cpu, 0), argDouble(cpu, 2)); });
    };
    of2("_hypot", [](double x, double y) { return maths::hypot(x, y); });
    of2("_copysign", [](double x, double y) { return std::copysign(x, y); });
    of2("_nextafter", [](double x, double y) { return std::nextafter(x, y); });
    // On the FPU stack.
    const auto onStack = [this](const char *name, double (*fn)(double)) {
        p.provide(s->dll, name, [fn](Cpu &cpu) {
            cpu.fpuPush(fn(cpu.fpuPop()));
            return 0u;
        });
    };
    onStack("_CIcosh", [](double x) { return maths::cosh(x); });
    onStack("_CIsinh", [](double x) { return maths::sinh(x); });
    onStack("_CItanh", [](double x) { return maths::tanh(x); });
    real("ldexp", [](Cpu &cpu) { return std::ldexp(argDouble(cpu, 0), int32_t(cpu.arg(2))); });
    alias("_scalb", "ldexp");
    real("frexp", [](Cpu &cpu) {
        int exponent = 0;
        const double fraction = std::frexp(argDouble(cpu, 0), &exponent);
        cpu.write32(cpu.arg(2), uint32_t(exponent));
        return fraction;
    });
    provideCdecl("_isnan", [](Cpu &cpu) { return std::isnan(argDouble(cpu, 0)) ? 1u : 0u; });
    provideCdecl("_finite", [](Cpu &cpu) { return std::isfinite(argDouble(cpu, 0)) ? 1u : 0u; });
    provideCdecl("_fpclass", [](Cpu &cpu) { // float.h's _FPCLASS_ bits
        const double x = argDouble(cpu, 0);
        const bool negative = std::signbit(x);
        switch (std::fpclassify(x)) {
        case FP_NAN:
            return 0x2u;
        case FP_INFINITE:
            return negative ? 0x4u : 0x200u;
        case FP_NORMAL:
            return negative ? 0x8u : 0x100u;
        case FP_SUBNORMAL:
            return negative ? 0x10u : 0x80u;
        default:
            return negative ? 0x20u : 0x40u;
        }
    });
    alias("_control87", "_controlfp");
    provideCdecl("_fpreset", [](Cpu &cpu) {
        cpu.fpu = {};
        cpu.fpu.control = 0x027f; // Visual C++'s: 53 bits, nothing raised
        return 0u;
    });
    const auto noExceptions = [](Cpu &) { return 0u; };
    provideCdecl("_clearfp", noExceptions);
    provideCdecl("_statusfp", noExceptions);

    const auto divide = [](Cpu &cpu) { // div_t, both words in registers
        const int64_t a = int32_t(cpu.arg(0));
        const int64_t b = int32_t(cpu.arg(1));
        if (!b) {
            cpu.abort("division by zero (div)");
            return uint64_t(0);
        }
        return uint64_t(uint32_t(a % b)) << 32 | uint32_t(a / b);
    };
    large("div", divide);
    large("ldiv", divide);
    const auto rotate = [](uint32_t v, uint32_t by) { return by & 31 ? v << (by & 31) | v >> (32 - (by & 31)) : v; };
    for (const char *name : {"_rotl", "_lrotl"})
        provideCdecl(name, [rotate](Cpu &cpu) { return rotate(cpu.arg(0), cpu.arg(1)); });
    for (const char *name : {"_rotr", "_lrotr"})
        provideCdecl(name, [rotate](Cpu &cpu) { return rotate(cpu.arg(0), 0u - cpu.arg(1)); });
}

namespace {

void addVersion7(Win32Process &process, const char *dll) {
    // Its functions keep it, and go with the process.
    const auto crt = std::make_shared<Crt7>(addCrt(process, dll));
    const std::shared_ptr<CrtState> &state = crt->s;
    state->exceptions->addMore(
        [&](const std::string &name, Cpu::Native fn) { process.provide(dll, name, std::move(fn)); });
    process.provideData(dll, "_longjmpex", process.provided(dll, "longjmp"));
    crt->addProcess();
    crt->addClasses();
    crt->addMaths();
    crt->addText();
    crt->addWideText();
    crt->addFiles();
    crt->addTime();
    process.provideCdecl(dll, "_set_sbh_threshold", [crt](Cpu &) { return 0u; });
}

} // namespace

void addMsvcr70(Win32Process &process) {
    addVersion7(process, "MSVCR70.dll");
}

void addMsvcr71(Win32Process &process) {
    addVersion7(process, "MSVCR71.dll");
}

} // namespace reluva::x86
