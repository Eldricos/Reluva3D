// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// KERNEL's tasks, modules and strings, as Microsoft documents them, and
// WIN87EM's start-up.

#include "emulation/x86/win16.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint16_t kWindowsVersion = 0x0a03; // 3.10, the major number first
constexpr uint16_t kDosVersion = 0x0500;     // 5.0
constexpr uint32_t kPspSize = 0x100;
constexpr uint16_t kEnvironmentField = 0x2c;
constexpr uint16_t kCommandLine = 0x80; // its length, and then itself
constexpr uint16_t kFileNotFound = 2;
constexpr uint16_t kSelectorShift = 3;
constexpr const char *kWindowsFolder = "C:\\WINDOWS";
constexpr const char *kSystemFolder = "C:\\WINDOWS\\SYSTEM";

// As much of a string as fits, NUL and all; its length without the NUL.
uint16_t copyString(Cpu16 &cpu, FarPointer to, uint32_t room, std::string_view s) {
    if (!room || !to)
        return 0;
    const size_t length = std::min<size_t>(s.size(), room - 1);
    if (uint8_t *at = cpu.at(to, uint32_t(length + 1))) {
        std::copy_n(s.begin(), length, at);
        at[length] = 0;
        return uint16_t(length);
    }
    return 0;
}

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
    _files.mapPath = [this](const std::string &path, bool forWriting) {
        return mapPath ? mapPath(path, forWriting) : std::nullopt;
    };
    _files.listedFolders = [this](const std::string &path) {
        if (listedFolders)
            return listedFolders(path);
        const auto host = mapPath ? mapPath(path, false) : std::nullopt;
        return host ? std::vector<std::filesystem::path>{*host} : std::vector<std::filesystem::path>{};
    };
    provideTasks();
    provideModules();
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
    _files.setCurrent(_path.substr(0, _path.rfind('\\') + 1));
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
    provide("KERNEL", 3, "GetVersion", {}, result(uint32_t(kDosVersion) << 16 | kWindowsVersion));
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

std::string Win16Process::moduleName(uint16_t handle) {
    if (const auto native = _nativeModules.find(handle); native != _nativeModules.end())
        return native->second;
    const NeLoader::Module *m = handle ? _loader.moduleOf(handle) : _program;
    return m ? m->name : "";
}

// A module's instance, or an error below 32.
uint16_t Win16Process::loadLibrary(const std::string &path) {
    const std::string name = moduleOfPath(path);
    if (_loader.gives(name)) {
        for (const auto &[handle, module] : _nativeModules)
            if (module == name)
                return handle;
        const uint16_t handle = _memory.allocate(1);
        if (handle)
            _nativeModules[handle] = name;
        return handle;
    }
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
