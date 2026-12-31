// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// KERNEL's tasks, modules and strings, as Microsoft documents them, and
// WIN87EM's start-up.

#include "emulation/x86/win16.h"

#include "common/bytes.h"
#include "common/text.h"
#include "emulation/x86/win16_types.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint16_t kWindowsVersion = 0x0a03; // 3.10, the major number first
constexpr uint16_t kDosVersion = 0x0500;     // 5.0
// WF_PMODE, WF_CPU386, WF_ENHANCED, WF_80x87 and WF_PAGING.
constexpr uint16_t kWinFlags = 0x0001 | 0x0004 | 0x0020 | 0x0400 | 0x0800;
constexpr uint32_t kPspSize = 0x100;
constexpr uint16_t kEnvironmentField = 0x2c;
constexpr uint16_t kCommandLine = 0x80; // its length, and then itself
constexpr uint16_t kFileNotFound = 2;
constexpr uint16_t kSelectorShift = 3;
constexpr const char *kWindowsFolder = "C:\\WINDOWS";
constexpr const char *kSystemFolder = "C:\\WINDOWS\\SYSTEM";
constexpr uint16_t kLastDmaPort = 0x0f;

// `MMSYSTEM` of `C:\WINDOWS\SYSTEM\MMSYSTEM.DLL`.
std::string moduleOfPath(std::string_view path) {
    const size_t slash = path.find_last_of("\\/:");
    if (slash != std::string_view::npos)
        path.remove_prefix(slash + 1);
    return text::toUpper(path.substr(0, path.find('.')));
}

} // namespace

Win16Process::Arguments::Arguments(Cpu16 &cpu, const std::vector<uint8_t> &sizes) : _cpu(cpu) {
    uint16_t offset = 0;
    for (size_t i = sizes.size(); i-- > 0;) { // the last is on top of the stack
        _offsets[i] = offset;
        offset = uint16_t(offset + sizes[i]);
    }
}

Win16Process::Win16Process(Cpu16 &cpu) : _cpu(cpu), _memory(cpu), _loader(cpu, _memory) {
    _cpu.interrupt = [this](Cpu16 &, uint8_t number) { return dos(number); };
    _cpu.portOut = [](Cpu16 &cpu, uint16_t port, uint32_t, int) {
        // Windows runs the DMA controller, whatever a program tells it:
        // SimFarm does by a damaged instruction (6:2789).
        if (port > kLastDmaPort)
            cpu.abort("a write to port " + std::to_string(port) + " isn't supported");
    };
    provideTasks();
    provideCatch();
    provideModules();
    provideResources();
    provideStrings();
    provideMemory();
    provideLocalMemory();
    provideFiles();
    provideProfiles();
    provideMath();
    provideSpeaker();
}

Win16Process::~Win16Process() {
    _cpu.interrupt = nullptr;
    _cpu.portOut = nullptr;
}

void Win16Process::provide(std::string_view module, uint16_t ordinal, std::string_view name,
                           std::initializer_list<uint8_t> sizes, Function function) {
    uint16_t bytes = 0;
    for (const uint8_t size : sizes)
        bytes = uint16_t(bytes + size);
    _loader.addFunction(module, ordinal, name,
                        [sizes = std::vector<uint8_t>(sizes), bytes, function = std::move(function)](Cpu16 &cpu) {
                            const uint32_t result = function(Arguments(cpu, sizes));
                            cpu.set16(Cpu16::AX, uint16_t(result));
                            cpu.set16(Cpu16::DX, uint16_t(result >> 16));
                            return bytes;
                        });
}

Error Win16Process::load(std::vector<uint8_t> file, const std::string &path, const std::string &arguments) {
    if (_program)
        return Error::fail("A program is loaded already");
    _path = text::toUpper(path);
    _folder = _path.substr(0, _path.rfind('\\') + 1);
    if (Error e = _loader.load(std::move(file), _program))
        return e;
    // The program segment prefix, as much of it as programs look at.
    _psp = _memory.allocate(kPspSize);
    const uint16_t environment = makeEnvironment(_path);
    if (!_psp || !environment)
        return Error::fail("There isn't room for the program's environment");
    _cpu.write16(farPointer(_psp, kEnvironmentField), environment);
    constexpr uint32_t kRoom = kPspSize - kCommandLine - 1;
    const uint16_t length = copyString(_cpu, farPointer(_psp, kCommandLine + 1), kRoom, arguments);
    _cpu.write8(farPointer(_psp, kCommandLine), uint8_t(length));
    _found = farPointer(_psp, kCommandLine);
    return Error::success();
}

// Strings one after another, an empty one, and then DOS's own addition: a
// count of 1 and the program's path.
uint16_t Win16Process::makeEnvironment(const std::string &path) {
    std::string block = std::string("PATH=") + kWindowsFolder + '\0';
    block += '\0';
    block += '\1';
    block += '\0';
    block += path + '\0';
    const uint16_t segment = _memory.allocate(uint32_t(block.size()));
    if (segment)
        std::ranges::copy(block, _cpu.at(farPointer(segment, 0), uint32_t(block.size())));
    return segment;
}

Error Win16Process::run() {
    if (!_program)
        return Error::fail("There's no program to run");
    _exitCode.reset();
    if (Error e = _loader.enter(*_program, _psp))
        return e;
    if (Error e = _loader.initializeLibraries())
        return e;
    const Error e = _cpu.run();
    return _exitCode ? Error::success() : e;
}

// What the program's start calls first: it gets its local heap, and in
// registers what WinMain takes.
void Win16Process::initTask(Cpu16 &cpu) {
    constexpr uint16_t kShowNormal = 1;
    if (!_program)
        return;
    const uint16_t data = _program->instance;
    const auto end = uint16_t(std::min<uint32_t>(_memory.size(data), 0xfffe));
    localInit(data, _program->stackTop, end);
    const auto stackLimit = uint16_t(_program->stackTop - ((_program->image.stackSize + 1u) & ~1u));
    cpu.set16(Cpu16::AX, _psp);
    cpu.set16(Cpu16::BX, kCommandLine + 1);
    cpu.set16(Cpu16::CX, stackLimit);
    cpu.set16(Cpu16::DX, kShowNormal);
    cpu.set16(Cpu16::SI, 0); // no previous instance
    cpu.set16(Cpu16::DI, data);
    cpu.setSegment(Cpu16::ES, _psp);
}

void Win16Process::provideTasks() {
    const auto result = [](uint32_t value) { return [value](const Arguments &) { return value; }; };
    _loader.addFunction("KERNEL", 91, "InitTask", [this](Cpu16 &cpu) {
        initTask(cpu);
        return uint16_t(0);
    });
    provide("KERNEL", 30, "WaitEvent", {2}, result(1));
    provide("KERNEL", 36, "GetCurrentTask", {}, [this](const Arguments &) { return task(); });
    provide("KERNEL", 3, "GetVersion", {}, result(uint32_t(kDosVersion) << 16 | kWindowsVersion));
    provide("KERNEL", 132, "GetWinFlags", {}, result(kWinFlags));
    _loader.addValue("KERNEL", 178, "__WINFLAGS", kWinFlags);
    // Whether errors are left to the program. Reluva shows none of its own.
    provide("KERNEL", 107, "SetErrorMode", {2},
            [this](const Arguments &a) { return std::exchange(_errorMode, a.word(0)); });
    provide("KERNEL", 1, "FatalExit", {2}, [this](const Arguments &a) {
        _cpu.abort("the program ended with a fatal error, " + std::to_string(a.word(0)));
        return 0u;
    });
    provide("KERNEL", 137, "FatalAppExit", {2, 4}, [this](const Arguments &a) {
        _cpu.abort("the program ended with a fatal error: " + a.string(1));
        return 0u;
    });
    provide("KERNEL", 115, "OutputDebugString", {4}, [this](const Arguments &a) {
        if (output)
            output(a.string(0));
        return 0u;
    });
    _loader.addValue("KERNEL", 113, "__AHSHIFT", kSelectorShift);
    _loader.addValue("KERNEL", 114, "__AHINCR", 1u << kSelectorShift);
}

// Catch gives 0 and keeps where it was called from; Throw comes back there
// with another number. The nine words are Windows' own business: here, where
// to go on, the stack, and the registers functions leave as they were.
void Win16Process::provideCatch() {
    constexpr uint32_t kSize = 18;
    enum : uint32_t { kIp = 0, kCs = 2, kSp = 4, kSs = 6, kBp = 8, kSi = 10, kDi = 12, kDs = 14, kDepth = 16 };
    constexpr uint16_t kReturn = 4; // the bytes of a far return address
    _loader.addFunction("KERNEL", 55, "Catch", [](Cpu16 &cpu) {
        constexpr uint16_t kArguments = 4;
        const FarPointer to = cpu.arg32(0);
        const uint16_t sp = cpu.get16(Cpu16::SP);
        const FarPointer stack = farPointer(cpu.segment(Cpu16::SS), sp);
        if (!cpu.at(to, kSize)) {
            cpu.abort("the program gave a bad address");
            return kArguments;
        }
        cpu.write16(to + kIp, cpu.read16(stack));
        cpu.write16(to + kCs, cpu.read16(stack + 2));
        cpu.write16(to + kSp, uint16_t(sp + kReturn + kArguments));
        cpu.write16(to + kSs, cpu.segment(Cpu16::SS));
        cpu.write16(to + kBp, cpu.get16(Cpu16::BP));
        cpu.write16(to + kSi, cpu.get16(Cpu16::SI));
        cpu.write16(to + kDi, cpu.get16(Cpu16::DI));
        cpu.write16(to + kDs, cpu.segment(Cpu16::DS));
        cpu.write16(to + kDepth, uint16_t(cpu.callDepth()));
        cpu.set16(Cpu16::AX, 0);
        return kArguments;
    });
    _loader.addFunction("KERNEL", 56, "Throw", [](Cpu16 &cpu) {
        const uint16_t result = cpu.arg16(0);
        const FarPointer from = cpu.arg32(2);
        // Windows' own code between the two would have to be left halfway.
        if (!cpu.at(from, kSize) || cpu.read16(from + kDepth) != cpu.callDepth()) {
            cpu.abort("the program threw to a Catch outside the window procedure it's in, which isn't supported");
            return uint16_t(0);
        }
        // The return is from the stack as Catch's caller had it.
        const auto sp = uint16_t(cpu.read16(from + kSp) - kReturn);
        cpu.setSegment(Cpu16::SS, cpu.read16(from + kSs));
        cpu.setSegment(Cpu16::DS, cpu.read16(from + kDs));
        cpu.set16(Cpu16::SP, sp);
        cpu.set16(Cpu16::BP, cpu.read16(from + kBp));
        cpu.set16(Cpu16::SI, cpu.read16(from + kSi));
        cpu.set16(Cpu16::DI, cpu.read16(from + kDi));
        cpu.write16(farPointer(cpu.segment(Cpu16::SS), sp), cpu.read16(from + kIp));
        cpu.write16(farPointer(cpu.segment(Cpu16::SS), uint16_t(sp + 2)), cpu.read16(from + kCs));
        cpu.set16(Cpu16::AX, result);
        return uint16_t(0);
    });
}

std::string Win16Process::moduleName(uint16_t handle) {
    if (const auto native = _nativeModules.find(handle); native != _nativeModules.end())
        return native->second;
    const NeLoader::Module *m = moduleFor(handle);
    return m ? m->name : "";
}

// Of a DLL whose functions are given in C++.
uint16_t Win16Process::nativeHandle(const std::string &name) {
    for (const auto &[handle, module] : _nativeModules)
        if (module == name)
            return handle;
    const uint16_t handle = _memory.allocate(1);
    if (handle)
        _nativeModules[handle] = name;
    return handle;
}

// A module's instance, or an error below 32.
uint16_t Win16Process::loadLibrary(const std::string &path) {
    const std::string name = moduleOfPath(path);
    if (_loader.gives(name))
        return nativeHandle(name);
    NeLoader::Module *m = _loader.module(name);
    std::vector<uint8_t> file;
    if (!m) {
        if (!_loader.readLibrary || !_loader.readLibrary(name, file))
            return kFileNotFound;
        constexpr uint16_t kBadFile = 11;
        if (_loader.load(std::move(file), m) || _loader.initializeLibraries())
            return kBadFile;
    }
    return m->instance;
}

bool Win16Process::isGivenLibrary(const std::string &path) const {
    const size_t folder = path.rfind('\\') + 1;
    return path.ends_with(".DLL") && path.substr(0, folder) == std::string(kSystemFolder) + "\\" &&
           _loader.gives(moduleOfPath(path));
}

void Win16Process::provideModules() {
    // By its name, or with no segment the handle of its instance.
    provide("KERNEL", 47, "GetModuleHandle", {4}, [this](const Arguments &a) -> uint32_t {
        const std::string name = a.dword(0) >> 16 ? moduleOfPath(a.string(0)) : moduleName(a.word(0));
        if (_loader.gives(name))
            return nativeHandle(name);
        const NeLoader::Module *m = _loader.module(name);
        return m ? m->handle : 0;
    });
    provide("KERNEL", 49, "GetModuleFileName", {2, 4, 2}, [this](const Arguments &a) {
        const std::string name = moduleName(a.word(0));
        const bool own = _program && name == _program->name;
        return copyString(_cpu, a.dword(1), a.word(2), own ? _path : std::string(kSystemFolder) + "\\" + name + ".DLL");
    });
    provide("KERNEL", 50, "GetProcAddress", {2, 4}, [this](const Arguments &a) {
        const std::string module = moduleName(a.word(0));
        const uint32_t name = a.dword(1); // or an ordinal, with no segment
        return name >> 16 ? _loader.procedure(module, _cpu.string(name))
                          : _loader.procedure(module, "", uint16_t(name));
    });
    provide("KERNEL", 51, "MakeProcInstance", {4, 2},
            [this](const Arguments &a) { return _loader.makeThunk(a.dword(0), a.word(1)); });
    provide("KERNEL", 52, "FreeProcInstance", {4}, [this](const Arguments &a) {
        _loader.freeThunk(a.dword(0));
        return 0u;
    });
    provide("KERNEL", 95, "LoadLibrary", {4}, [this](const Arguments &a) { return loadLibrary(a.string(0)); });
    // Kept: another LoadLibrary of it is likely, and nothing can tell.
    provide("KERNEL", 96, "FreeLibrary", {2}, [](const Arguments &) { return 0u; });
    provide("KERNEL", 131, "GetDOSEnvironment", {},
            [this](const Arguments &) { return farPointer(_cpu.read16(farPointer(_psp, kEnvironmentField)), 0); });
    provide("KERNEL", 134, "GetWindowsDirectory", {4, 2},
            [this](const Arguments &a) { return copyString(_cpu, a.dword(0), a.word(1), kWindowsFolder); });
    provide("KERNEL", 135, "GetSystemDirectory", {4, 2},
            [this](const Arguments &a) { return copyString(_cpu, a.dword(0), a.word(1), kSystemFolder); });
}

void Win16Process::provideStrings() {
    constexpr uint32_t kMost = 0x10000;
    provide("KERNEL", 88, "lstrcpy", {4, 4}, [this](const Arguments &a) {
        copyString(_cpu, a.dword(0), kMost, a.string(1));
        return a.dword(0);
    });
    provide("KERNEL", 89, "lstrcat", {4, 4}, [this](const Arguments &a) {
        copyString(_cpu, a.dword(0), kMost, a.string(0) + a.string(1));
        return a.dword(0);
    });
    provide("KERNEL", 90, "lstrlen", {4}, [](const Arguments &a) { return uint32_t(a.string(0).size()); });
}

// The x87 is ready as it is. Success is a clear carry flag, which the C
// runtime tests.
void Win16Process::provideMath() {
    _loader.addFunction("WIN87EM", 1, "__fpMath", [](Cpu16 &cpu) {
        enum : uint16_t { kStart = 0, kReset = 1, kStop = 2, kSetErrorHandler = 3 };
        const uint16_t function = cpu.get16(Cpu16::BX);
        if (function > kSetErrorHandler)
            cpu.abort("function " + std::to_string(function) + " isn't supported");
        cpu.flags &= ~uint32_t(Cpu16::CF);
        cpu.set16(Cpu16::AX, 0);
        return uint16_t(0);
    });
}

// SOUND plays notes on the PC's speaker, which there isn't.
void Win16Process::provideSpeaker() {
    constexpr uint32_t kNoDevice = 0xffff; // S_SERDVNA
    const auto none = [](const Arguments &) { return kNoDevice; };
    provide("SOUND", 1, "OpenSound", {}, none);
    provide("SOUND", 2, "CloseSound", {}, none);
    provide("SOUND", 3, "SetVoiceQueueSize", {2, 2}, none);
    provide("SOUND", 4, "SetVoiceNote", {2, 2, 2, 2}, none);
    provide("SOUND", 9, "StartSound", {}, none);
    provide("SOUND", 10, "StopSound", {}, none);
}

} // namespace reluva::x86
