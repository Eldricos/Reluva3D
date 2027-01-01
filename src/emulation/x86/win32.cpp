// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/win32.h"

#include "common/text.h"
#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/windows_version.h"

#include <algorithm>
#include <map>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// "kernel32.dll" from "KERNEL32", "kernel32.DLL"...
std::string dllKey(const std::string &name) {
    std::string s = lower(name);
    if (s.find('.') == std::string::npos)
        s += ".dll";
    return s;
}

uint64_t steadyUs() {
    return uint64_t(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

constexpr uint32_t kKernel32Handle = 0x7ff00000;
constexpr uint32_t kExeHandle = 0x00400000;
constexpr uint32_t kStdHandles = 0x100; // stdin, stdout, stderr: 0x100 to 0x102
constexpr uint32_t kInvalidHandle = 0xffffffffu;

} // namespace

// Arena.

Arena::Arena(Cpu &cpu, uint32_t start, uint32_t end) : _cpu(cpu) {
    if (end > start)
        addFree(start, end - start);
}

int Arena::bucket(uint32_t size) {
    int b = 0;
    while (b < 32 && (uint64_t(1) << (b + 1)) <= size)
        ++b;
    return b;
}

void Arena::addFree(uint32_t start, uint32_t size) {
    _free[start] = size;
    _bySize[bucket(size)].insert(start);
}

void Arena::removeFree(std::map<uint32_t, uint32_t>::iterator it) {
    _bySize[bucket(it->second)].erase(it->first);
    _free.erase(it);
}

void Arena::release(uint32_t start, uint32_t size) {
    auto next = _free.lower_bound(start);
    if (next != _free.end() && start + size == next->first) {
        size += next->second;
        auto gone = next++;
        removeFree(gone);
    }
    if (next != _free.begin()) {
        auto prev = std::prev(next);
        if (prev->first + prev->second == start) {
            const uint32_t at = prev->first;
            const uint32_t joined = prev->second + size;
            removeFree(prev);
            addFree(at, joined);
            return;
        }
    }
    addFree(start, size);
}

uint32_t Arena::alloc(uint32_t size, uint32_t align) {
    if (!size)
        size = 1;
    if (size > UINT32_MAX - 15)
        return 0;
    size = (size + 15) & ~15u;
    if (align < 16)
        align = 16;
    auto fits = [&](uint32_t start, uint32_t length) {
        const uint32_t aligned = (start + align - 1) & ~(align - 1);
        return !(aligned < start || uint64_t(aligned - start) + size > length);
    };
    // The first fit (the lowest start that holds it), as walking _free in
    // order finds it: the first of each bucket whose sizes all hold it, and
    // the blocks of the buckets that may, in order up to that.
    const uint64_t surely = uint64_t(size) + align - 1;
    uint32_t best = 0;
    bool found = false;
    for (int b = 32; b >= 0 && (uint64_t(1) << b) >= surely; --b)
        if (!_bySize[b].empty() && (!found || *_bySize[b].begin() < best))
            best = *_bySize[b].begin(), found = true;
    for (int b = bucket(size); b <= 32 && (uint64_t(1) << b) < surely; ++b)
        for (uint32_t start : _bySize[b]) {
            if (found && start >= best)
                break;
            if (fits(start, _free.at(start))) {
                best = start, found = true;
                break;
            }
        }
    if (found) {
        auto it = _free.find(best);
        const uint32_t start = it->first;
        const uint32_t length = it->second;
        const uint32_t aligned = (start + align - 1) & ~(align - 1);
        removeFree(it);
        if (aligned > start)
            addFree(start, aligned - start);
        if (aligned - start + size < length)
            addFree(aligned + size, length - (aligned - start) - size);
        _used[aligned] = size;
        zeroPages(_cpu.memory().data() + aligned, size);
        _cpu.noteWrite(aligned, size);
        return aligned;
    }
    return 0;
}

bool Arena::claim(uint32_t address, uint32_t size) {
    size = (size + 15) & ~15u;
    auto it = _free.upper_bound(address);
    if (it == _free.begin())
        return false;
    --it;
    const uint32_t start = it->first;
    const uint32_t length = it->second;
    if (uint64_t(address) + size > uint64_t(start) + length)
        return false;
    removeFree(it);
    if (address > start)
        addFree(start, address - start);
    if (address + size < start + length)
        addFree(address + size, start + length - address - size);
    _used[address] = size;
    zeroPages(_cpu.memory().data() + address, size);
    _cpu.noteWrite(address, size);
    return true;
}

void Arena::free(uint32_t address) {
    auto it = _used.find(address);
    if (it == _used.end())
        return;
    const uint32_t size = it->second;
    _used.erase(it);
    release(address, size);
}

uint32_t Arena::size(uint32_t address) const {
    auto it = _used.find(address);
    return it == _used.end() ? 0 : it->second;
}

bool Arena::freeBlock(uint32_t address, uint32_t &start, uint32_t &size) const {
    auto it = _free.upper_bound(address);
    if (it == _free.begin())
        return false;
    --it;
    if (address - it->first >= it->second)
        return false;
    start = it->first;
    size = it->second;
    return true;
}

uint32_t Arena::freeBytes() const {
    uint32_t n = 0;
    for (const auto &[start, size] : _free)
        n += size;
    return n;
}

// The process.

uint32_t Win32Process::Module::exportAddress(const std::string &function) const {
    for (const PeImage::Export &e : image.exports)
        if (e.name == function && e.forwarder.empty())
            return base + e.rva;
    return 0;
}

Win32Process::Win32Process(Cpu &cpu, std::string exeName, bool loadsExe, bool stackAtTop)
    : _cpu(cpu), _exeName(std::move(exeName)), _loadsExe(loadsExe) {
    _arena = std::make_unique<Arena>(cpu, 0x10000, cpu.nativeBase() & ~0xfffu);
    _startUs = steadyUs();
    cpu.osSavesSse = true; // XP's, the default answers'

    milliseconds = [this] { return uint32_t(elapsedGuestMillis()); };

    // The thread: its stack, and its information block (which FS points
    // at): the exception handler chain's head, the stack's bounds, its own
    // address and the process's block's.
    uint32_t stack = 0;
    if (stackAtTop) {
        // At the top of memory, below the native functions, so the bottom
        // is free for images: an EXE without relocations must be at
        // 0x400000.
        const uint32_t top = (cpu.nativeBase() & ~0xffffu) - 0x10000;
        stack = top - kStackSize;
        _tib = stack - 2 * Cpu::kPageSize;
        _peb = stack - Cpu::kPageSize;
        _arena->claim(_tib, 2 * Cpu::kPageSize + kStackSize);
    } else {
        // With an EXE to load, not where programs (which can't be relocated)
        // ask to be loaded: 0x400000 and the few megabytes after it.
        const bool reserved = loadsExe && _arena->claim(0x400000, 0xc00000);
        stack = _arena->alloc(kStackSize, 0x10000);
        if (reserved)
            _arena->free(0x400000);
        _tib = _arena->alloc(Cpu::kPageSize, Cpu::kPageSize);
        _peb = _arena->alloc(Cpu::kPageSize, Cpu::kPageSize);
    }
    _stackTop = stack + kStackSize;
    cpu.write32(_tib + 0x00, 0xffffffffu);
    cpu.write32(_tib + 0x04, _stackTop);
    cpu.write32(_tib + 0x08, stack);
    cpu.write32(_tib + 0x18, _tib);
    cpu.write32(_tib + 0x20, 0x100); // process id
    cpu.write32(_tib + 0x24, 0x104); // thread id
    cpu.write32(_tib + 0x30, _peb);
    cpu.write32(_peb + 0x08, kExeHandle);
    cpu.fsBase = _tib;
    cpu.setStack(_stackTop - 16);

    // Room for setProgram's quoted path where that's how the program is
    // started; otherwise just the name (the layout the records have).
    const uint32_t commandSize = stackAtTop ? 1024 : uint32_t(_exeName.size()) + 1;
    _commandLine = _arena->alloc(commandSize);
    cpu.writeString(_commandLine, _exeName, commandSize);
    _environment = _arena->alloc(16); // empty: two NULs
    _environmentW = _arena->alloc(16);
    _threadReturn = cpu.addNative("thread returned", [this](Cpu &) {
        threadEnd();
        return 0u;
    });
    addStandIns();
}

// The program's end, for most hosts: one place for every game's counts.
Win32Process::~Win32Process() {
    if (_cpu.counting())
        std::fputs(_cpu.countsReport(_exeName, 20,
                                     [this](uint32_t address) {
                                         const Module *m = moduleContaining(address);
                                         if (!m)
                                             return std::string();
                                         char buf[24];
                                         std::snprintf(buf, sizeof buf, "+%x", address - m->base);
                                         return m->name + buf;
                                     })
                       .c_str(),
                   stderr);
}

// Threads.

uint32_t Win32Process::startThread(uint32_t start, uint32_t arg) {
    // Its stack, and a thread information block like the main one's.
    const uint32_t tib = _arena->alloc(Cpu::kPageSize + kThreadStackSize, Cpu::kPageSize);
    const uint32_t stack = tib + Cpu::kPageSize;
    const uint32_t top = stack + kThreadStackSize;
    const uint32_t id = 0x104 + 4 * uint32_t(_turnThreads.size() + 1);
    _cpu.write32(tib + 0x00, 0xffffffffu); // no exception handlers yet
    _cpu.write32(tib + 0x04, top);
    _cpu.write32(tib + 0x08, stack);
    _cpu.write32(tib + 0x18, tib);
    _cpu.write32(tib + 0x20, 0x100);
    _cpu.write32(tib + 0x24, id);
    _cpu.write32(tib + 0x30, _peb);
    TurnThread t;
    t.handle = 0x7fc00000u + id;
    t.context.eip = start;
    t.context.fsBase = tib;
    t.context.reg[Cpu::ESP] = top - 16 - 8;
    _cpu.write32(top - 16 - 8, _threadReturn); // its function returns to the end of the thread
    _cpu.write32(top - 16 - 4, arg);
    if (_loader.tlsCallbacks || _loader.threadNotifications) {
        // It starts at a native that tells the modules, in the thread,
        // and returns into its function.
        if (!_threadStarts)
            _threadStarts = _cpu.addNative("thread starts", [this](Cpu &c) {
                if (Error e = notifyTurnThread(2)) // DLL_THREAD_ATTACH
                    c.abort(e.message);
                return 0u;
            });
        t.context.eip = _threadStarts;
        t.context.reg[Cpu::ESP] = top - 16 - 12;
        _cpu.write32(top - 16 - 12, start);
    }
    // With no room for its blocks it still runs: what reads them faults, naming where.
    if (_loader.staticTls)
        giveTlsBlocks(tib);
    t.context.fpu.control = 0x027f;
    t.wakeAt = milliseconds();
    _turnThreads.push_back(t);
    return t.handle;
}

void Win32Process::runThreads() {
    if (_current >= 0)
        return;
    for (size_t i = 0; i < _turnThreads.size(); ++i) {
        if (_turnThreads[i].finished || int32_t(milliseconds() - _turnThreads[i].wakeAt) < 0)
            continue;
        const Cpu::Context main = _cpu.context();
        const uint32_t mainError = _lastError;
        if (_loader.perThreadLastError)
            _lastError = _turnThreads[i].lastError;
        _current = int(i);
        _cpu.setContext(_turnThreads[i].context);
        const Error e = _cpu.resume();
        _turnThreads[i].context = _cpu.context();
        _current = -1;
        _cpu.setContext(main);
        if (_loader.perThreadLastError) {
            _turnThreads[i].lastError = _lastError;
            _lastError = mainError;
        }
        if (e) {
            _turnThreads[i].finished = true;
            if (output)
                output("A thread failed: " + e.message + "\n");
        }
    }
}

void Win32Process::threadSleep(uint32_t ms) {
    if (_turnNotifying > 0) // a call from the thread's start or end, which can't stop part way
        return;
    _turnThreads[size_t(_current)].wakeAt = milliseconds() + ms;
    _cpu.yield();
}

void Win32Process::threadEnd() {
    if ((_loader.tlsCallbacks || _loader.threadNotifications) && !_turnThreads[size_t(_current)].detached) {
        _turnThreads[size_t(_current)].detached = true;
        if (Error e = notifyTurnThread(3)) // DLL_THREAD_DETACH
            _cpu.abort(e.message);
    }
    _turnThreads[size_t(_current)].finished = true;
    _cpu.yield();
}

size_t Win32Process::threadsRunning() const {
    return size_t(
        std::count_if(_turnThreads.begin(), _turnThreads.end(), [](const TurnThread &t) { return !t.finished; }));
}

const Win32Process::Module *Win32Process::module(const std::string &name) const {
    for (const auto &m : _modules)
        if (dllKey(m->name) == dllKey(name))
            return m.get();
    return nullptr;
}

const Win32Process::Module *Win32Process::moduleAt(uint32_t base) const {
    for (const auto &m : _modules)
        if (m->base == base)
            return m.get();
    return nullptr;
}

const Win32Process::Module *Win32Process::moduleContaining(uint32_t address) const {
    for (const auto &m : _modules)
        if (address >= m->base && address - m->base < m->size)
            return m.get();
    return nullptr;
}

uint32_t Win32Process::exeBase() const {
    for (const auto &m : _modules)
        if (!(m->image.characteristics & 0x2000)) // IMAGE_FILE_DLL
            return m->base;
    return kExeHandle;
}

const Win32Process::Module *Win32Process::loadFromDisk(const std::string &name) {
    if (!mapPath)
        return nullptr;
    std::string path = name;
    if (path.find('\\') == std::string::npos && path.find(':') == std::string::npos)
        path = _programFolder + path;
    else
        path = fullPath(path);
    if (path.find('.', path.rfind('\\') + 1) == std::string::npos) // no extension: .DLL is meant
        path += ".dll";
    const std::string folder = path.substr(0, path.rfind('\\') + 1);
    const std::string fileName = path.substr(folder.size());
    // The file of a module loaded already is that module, as Windows has
    // it: UT2003's Core.dll loads "C:\System\Engine", which the program
    // imports, by its path.
    if (const Module *loaded = module(fileName); loaded && lower(loaded->folder) == lower(folder))
        return loaded;
    std::vector<uint8_t> bytes;
    if (!readGuestFile(path, bytes))
        return nullptr;
    const Module *m = nullptr;
    const Error loaded = loadModule(fileName, bytes, m, true, folder);
    Error e = loaded || !m ? Error::success() : attachModule(*m, true);
    if (loaded || !m)
        return nullptr;
    if (e) {
        if (output)
            output("LoadLibraryA: " + e.message + "\n");
        return nullptr;
    }
    return m;
}

bool Win32Process::readGuestFile(const std::string &path, std::vector<uint8_t> &bytes) const {
    const auto file = mapPath ? mapPath(path, false) : std::nullopt;
    if (!file)
        return false;
    std::FILE *f = std::fopen(file->string().c_str(), "rb");
    if (!f)
        return false;
    bytes.clear();
    uint8_t buffer[65536];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;)
        bytes.insert(bytes.end(), buffer, buffer + n);
    std::fclose(f);
    return true;
}

Error Win32Process::loadProgram(const std::string &path, const Module *&out) {
    out = nullptr;
    if (!mapPath)
        return Error::fail("No files to load " + path + " from");
    if (!_loadsExe)
        return Error::fail("This process wasn't made to load a program (loadsExe)");
    const std::string whole = fullPath(path);
    const size_t slash = whole.rfind('\\');
    const std::string folder = whole.substr(0, slash + 1);
    const std::string exeName = whole.substr(slash + 1);
    std::vector<uint8_t> exeFile;
    if (!readGuestFile(whole, exeFile))
        return Error::fail("No " + whole);
    PeImage exeImage;
    if (Error e = parsePe(exeFile, exeImage))
        return Error::fail(exeName + ": " + e.message);
    setProgram(exeName, folder);
    // Its place first, so a DLL asking for it is moved, as Windows maps
    // the program before its DLLs.
    setProgramArea(uint32_t(exeImage.imageBase), exeImage.imageSize);

    std::vector<const Module *> order;
    std::vector<std::string> placing; // the chain being loaded, for a loop
    std::function<Error(const PeImage &)> needs;
    const auto place = [&](const std::string &dll) -> Error {
        const std::string key = dllKey(dll);
        if (module(dll) || providesAny(dll))
            return Error::success();
        if (std::find(placing.begin(), placing.end(), key) != placing.end())
            return Error::fail("The DLLs import from each other in a loop, through " + dll);
        std::vector<uint8_t> file;
        if (!readGuestFile(folder + dll, file))
            return Error::success(); // left to load()'s binding
        PeImage image;
        if (Error e = parsePe(file, image))
            return Error::fail(dll + ": " + e.message);
        placing.push_back(key);
        if (Error e = needs(image))
            return e;
        placing.pop_back();
        const Module *m = nullptr;
        if (Error e = loadModule(dll, file, m, false, folder))
            return Error::fail(dll + ": " + e.message);
        order.push_back(m);
        return Error::success();
    };
    needs = [&](const PeImage &image) -> Error {
        for (const PeImage::ImportedDll &dll : image.imports)
            if (Error e = place(dll.name))
                return e;
        return Error::success();
    };
    if (Error e = needs(exeImage))
        return e;
    // The program's mapped before any DLL starts, as Windows has it, so a
    // DllMain finds its module.
    const Module *exe = nullptr;
    if (Error e = loadModule(exeName, exeFile, exe, false, folder))
        return e;
    for (const Module *m : order)
        if (Error e = attach(*m))
            return Error::fail(m->name + ": " + e.message);
    out = exe;
    return Error::success();
}

uint32_t Win32Process::moduleHandle(const std::string &name) const {
    if (const Module *m = module(name))
        return m->base;
    // A DLL stood in for: one with something provided. Each gets a handle
    // of its own, in the order first asked for; KERNEL32's is the first.
    const std::string key = dllKey(name);
    if (key == "kernel32.dll")
        return kKernel32Handle;
    auto known = std::find(_standInDlls.begin(), _standInDlls.end(), key);
    if (known != _standInDlls.end())
        return kKernel32Handle + 0x1000 * uint32_t(1 + (known - _standInDlls.begin()));
    if (!providesAny(key))
        return 0;
    _standInDlls.push_back(key);
    return kKernel32Handle + 0x1000 * uint32_t(_standInDlls.size());
}

void Win32Process::setProgram(const std::string &exeName, const std::string &folder) {
    _exeName = exeName;
    _programFolder = folder;
    setCurrentFolder(folder);
    // Quoted, as Windows' shell starts programs.
    const std::string line = "\"" + folder + exeName + "\"";
    uint32_t size = _arena->size(_commandLine);
    if (line.size() + 1 > size) {
        _arena->free(_commandLine);
        size = uint32_t(line.size()) + 1;
        _commandLine = _arena->alloc(size);
    }
    _cpu.writeString(_commandLine, line, size);
}

void Win32Process::setProgramArea(uint32_t base, uint32_t size) {
    _programArea = base & ~(Cpu::kPageSize - 1);
    _programAreaSize = (base + size - _programArea + Cpu::kPageSize - 1) & ~(Cpu::kPageSize - 1);
}

void Win32Process::timeStampFromClock() {
    // The time stamp counter of a processor at _cpuMhz (1 GHz unless
    // setCpuProfile gives another), going by the process's clock: programs
    // measure the processor's speed with it across a Sleep (LEGO Alpha
    // Team's DDCaps::CalcProcSpeed), which counting instructions would make
    // nearly nothing. Within a millisecond it moves on by the instructions
    // run, up to the next millisecond's reading. The clock is read here, so
    // setCpuProfile may come before or after.
    _cpu.timeStamp = [this] {
        const uint64_t perMs = uint64_t(_cpuMhz) * 1000;
        const uint64_t at = uint64_t(milliseconds()) * perMs;
        if (at > _timeStampAt)
            _timeStampAt = at;
        else
            _timeStampAt = std::min(_timeStampAt + 1 + (_cpu.executed() - _timeStampExecuted), at + perMs - 1);
        _timeStampExecuted = _cpu.executed();
        return _timeStampAt;
    };
}

void Win32Process::setCpuProfile(const CpuProfile *profile, uint32_t mhz) {
    _cpu.cpuProfile = profile;
    _cpuMhz = mhz ? mhz : profile ? profile->mhz : 1000;
    if (!profile)
        return;
    // As Windows NT keeps it (docs/common/x86/cpu-profiles.md): the
    // registry is the process's own, not its memory.
    const std::string key = "HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    std::vector<uint8_t> clock(4);
    for (int i = 0; i < 4; ++i)
        clock[i] = uint8_t(_cpuMhz >> (8 * i));
    setRegistryValue(key, "~MHz", 4, std::move(clock)); // REG_DWORD
    setRegistryString(key, "VendorIdentifier", profile->vendor());
    setRegistryString(key, "Identifier", profile->identifier());
    if (const std::string name = profile->nameString(); !name.empty())
        setRegistryString(key, "ProcessorNameString", name);
}

void Win32Process::setWindowsVersion(const WindowsVersion *version) {
    if (version == _windowsVersion)
        return;
    removeSystemDefaults();
    _windowsVersion = version;
    _variables.clear();
    _variablesMade = false;
    installSystemDefaults();
    if (version)
        addEnvironmentCalls();
    // The loader of NT 4.0's time had TLS_MINIMUM_AVAILABLE's 64 indexes alone (windows.md).
    Loader loader = !version ? Loader{} : version->nt() ? ntLoader() : windows9xLoader();
    if (version && version->nt() && version->major < 5)
        loader.tlsIndexes = 64;
    setLoader(loader);
    // Windows 95 never saves the SSE registers; NT 4.0 does from Service
    // Pack 5 (Microsoft's KB 229351), and the one offered is SP6.
    _cpu.osSavesSse = !version || version->nt() || version->minor > 0;
    offerMemoryCalls();
    for (const std::function<void()> &update : _windowsFollowers)
        update();
}

uint32_t Win32Process::versionInfo(Cpu &c, uint32_t info, bool wide) {
    // Only the structures' own sizes are valid, OSVERSIONINFOEX's where the
    // version has it. The error is GetVersionExW's without a version, as
    // Microsoft's pages don't name one.
    const WindowsVersion &v = *_windowsVersion;
    const uint32_t base = wide ? 276 : 148;
    const uint32_t size = c.valid(info, 4) ? c.read32(info) : 0;
    if ((size != base && (size != base + 8 || !v.extended)) || !c.valid(info, size)) {
        _lastError = 122; // ERROR_INSUFFICIENT_BUFFER
        return 0;
    }
    c.write32(info + 4, v.major);
    c.write32(info + 8, v.minor);
    c.write32(info + 12, v.buildNumber());
    c.write32(info + 16, v.platform);
    for (uint32_t i = 20; i < base; ++i)
        c.write8(info + i, 0);
    if (wide)
        writeWide(c, info + 20, v.servicePack, 128);
    else
        c.writeString(info + 20, v.servicePack, 128);
    if (size > base) {
        c.write16(info + base, v.servicePackMajor);
        c.write16(info + base + 2, v.servicePackMinor);
        c.write16(info + base + 4, v.suites);
        c.write8(info + base + 6, v.productType);
        c.write8(info + base + 7, 0);
    }
    return 1;
}

uint32_t Win32Process::provide(const std::string &dll, const std::string &function, Cpu::Native fn) {
    const std::string key = dllKey(dll) + "!" + function;
    return _provided[key] = _cpu.addNative(dll + "!" + function, std::move(fn));
}

void Win32Process::provideWhenImported(const std::string &dll, const std::string &function, Cpu::Native fn) {
    _whenImported[dllKey(dll) + "!" + function] = std::move(fn);
}

void Win32Process::setCommandLine(const std::string &line) {
    uint32_t size = _arena->size(_commandLine);
    if (line.size() + 1 > size) {
        _arena->free(_commandLine);
        size = uint32_t(line.size()) + 1;
        _commandLine = _arena->alloc(size);
    }
    _cpu.writeString(_commandLine, line, size);
}

uint32_t Win32Process::addHandle(std::shared_ptr<KernelObject> object) {
    const uint32_t h = _nextHandle;
    _nextHandle += 4;
    _handles[h] = std::move(object);
    return h;
}

bool Win32Process::closeHandle(uint32_t handle) {
    return _handles.erase(handle) > 0;
}

void Win32Process::provideStdcall(const std::string &dll, const std::string &function, int args,
                                  std::function<uint32_t(Cpu &)> fn) {
    stdcall(dll.c_str(), function.c_str(), args, std::move(fn));
}

void Win32Process::provideCdecl(const std::string &dll, const std::string &function,
                                std::function<uint32_t(Cpu &)> fn) {
    provide(dll, function, [fn = std::move(fn)](Cpu &c) {
        c.reg[Cpu::EAX] = fn(c);
        return 0u;
    });
}

void Win32Process::provideData(const std::string &dll, const std::string &name, uint32_t address) {
    _provided[dllKey(dll) + "!" + name] = address;
}

void Win32Process::provideSame(const std::string &dll, const std::string &otherName,
                               const std::set<std::string> &except) {
    const std::string from = dllKey(dll) + "!";
    const auto all = _provided;
    for (const auto &[key, address] : all)
        if (key.compare(0, from.size(), from) == 0 && !except.count(key.substr(from.size())))
            provideData(otherName, key.substr(from.size()), address);
}

bool Win32Process::provides(const std::string &dll, const std::string &name) const {
    return _provided.count(dllKey(dll) + "!" + name) != 0;
}

bool Win32Process::importable(const std::string &dll, const std::string &name) const {
    const std::string key = dllKey(dll) + "!" + name;
    return _provided.count(key) != 0 || _whenImported.count(key) != 0;
}

bool Win32Process::providesAny(const std::string &dll) const {
    const std::string key = dllKey(dll) + "!";
    auto it = _provided.lower_bound(key);
    if (it != _provided.end() && it->first.compare(0, key.size(), key) == 0)
        return true;
    if (!_loader.fullLookup)
        return false;
    auto lazy = _whenImported.lower_bound(key);
    return lazy != _whenImported.end() && lazy->first.compare(0, key.size(), key) == 0;
}

uint32_t Win32Process::provided(const std::string &dll, const std::string &name) const {
    auto it = _provided.find(dllKey(dll) + "!" + name);
    return it == _provided.end() ? 0 : it->second;
}

void Win32Process::stdcall(const char *dll, const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
    const uint32_t pop = uint32_t(args) * 4;
    provide(dll, name, [fn = std::move(fn), pop](Cpu &c) {
        c.reg[Cpu::EAX] = fn(c);
        return pop;
    });
}

std::optional<uint32_t> Win32Process::resolveExport(const std::string &dll, const std::string &function,
                                                    uint32_t ordinal, std::vector<std::string> &chain) {
    const std::string name = function.empty() ? "#" + std::to_string(ordinal) : function;
    const std::string key = dllKey(dll) + "!" + name;
    if (std::find(chain.begin(), chain.end(), key) != chain.end())
        return std::nullopt;
    chain.push_back(key);
    if (auto it = _provided.find(key); it != _provided.end())
        return it->second;
    if (const Module *m = module(dll))
        for (const PeImage::Export &e : m->image.exports)
            if (function.empty() ? e.ordinal == ordinal : e.name == function) {
                if (e.forwarder.empty())
                    return m->base + e.rva;
                if (_loader.fullLookup)
                    return forwarded(e.forwarder, chain);
            }
    if (auto it = _whenImported.find(key); it != _whenImported.end())
        return provide(dll, name, it->second);
    return std::nullopt;
}

std::optional<uint32_t> Win32Process::forwarded(const std::string &forwarder, std::vector<std::string> &chain) {
    // The PE format's "MYDLL.expfunc" or "MYDLL.#27": the DLL's name has no
    // extension, and a function's name no dot.
    const size_t dot = forwarder.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == forwarder.size())
        return std::nullopt;
    const std::string dll = forwarder.substr(0, dot);
    const std::string function = forwarder.substr(dot + 1);
    if (function[0] != '#')
        return resolveExport(dll, function, 0, chain);
    uint32_t ordinal = 0;
    for (size_t i = 1; i < function.size(); ++i) {
        if (function[i] < '0' || function[i] > '9' || ordinal > 0xffff)
            return std::nullopt;
        ordinal = ordinal * 10 + uint32_t(function[i] - '0');
    }
    if (function.size() == 1 || ordinal > 0xffff)
        return std::nullopt;
    return resolveExport(dll, std::string(), ordinal, chain);
}

uint32_t Win32Process::bind(const std::string &dll, const std::string &function, uint32_t ordinal) {
    std::vector<std::string> chain;
    if (const std::optional<uint32_t> address = resolveExport(dll, function, ordinal, chain))
        return *address;
    const std::string name = function.empty() ? "#" + std::to_string(ordinal) : function;
    _missing.push_back(dll + "!" + name);
    const std::string message = "call to " + dll + "!" + name + ", which isn't stood in for";
    const uint32_t address = _cpu.addNative(dll + "!" + name, [message](Cpu &c) {
        c.abort(message);
        return 0u;
    });
    _provided[dllKey(dll) + "!" + name] = address;
    _stubs.insert(address);
    return address;
}

uint32_t Win32Process::procAddress(uint32_t handle, uint32_t name) {
    const bool byOrdinal = name < 0x10000;
    const std::string function = byOrdinal ? std::string() : _cpu.string(name);
    std::vector<std::string> chain;
    std::optional<uint32_t> address;
    if (handle >= kKernel32Handle && (handle - kKernel32Handle) % 0x1000 == 0 &&
        (handle - kKernel32Handle) / 0x1000 <= _standInDlls.size()) {
        const uint32_t i = (handle - kKernel32Handle) / 0x1000;
        address = resolveExport(i == 0 ? "kernel32.dll" : _standInDlls[i - 1], function, name, chain);
    } else if (const Module *m = moduleAt(handle)) {
        for (const PeImage::Export &e : m->image.exports)
            if (byOrdinal ? e.ordinal == name : e.name == function) {
                if (e.forwarder.empty())
                    address = m->base + e.rva;
                else
                    address = forwarded(e.forwarder, chain);
                break;
            }
    }
    if (address && *address && !_stubs.count(*address))
        return *address;
    _lastError = 127; // ERROR_PROC_NOT_FOUND
    if (output)
        output("GetProcAddress found no " + (byOrdinal ? "#" + std::to_string(name) : function) + "\n");
    return 0;
}

Error Win32Process::load(const std::string &name, const std::vector<uint8_t> &file, const Module *&out) {
    return loadModule(name, file, out, false);
}

Error Win32Process::loadModule(const std::string &name, const std::vector<uint8_t> &file, const Module *&out,
                               bool dynamic, const std::string &folder) {
    out = nullptr;
    auto m = std::make_unique<Module>();
    m->name = name;
    m->folder = folder;
    if (Error e = parsePe(file, m->image); e)
        return e;
    const PeImage &pe = m->image;
    if (pe.machine != 0x14c || pe.pe32Plus)
        return Error::fail(name + " isn't a 32-bit x86 image");
    const uint32_t size = (pe.imageSize + Cpu::kPageSize - 1) & ~(Cpu::kPageSize - 1);
    // Windows loads the program before its DLLs, at its base. A DLL loaded
    // here first that asks for the same place (JK.EXE's SMACKW32.DLL, both
    // at 0x400000) is moved, as the program may not be relocatable.
    const bool isDll = (pe.characteristics & 0x2000) != 0;
    const bool programsPlace = _loadsExe && isDll && !module(_exeName) &&
                               pe.imageBase < uint64_t(_programArea) + _programAreaSize &&
                               pe.imageBase + uint64_t(size) > _programArea;
    uint32_t base = 0;
    if (!programsPlace && pe.imageBase + uint64_t(size) <= _cpu.nativeBase() &&
        _arena->claim(uint32_t(pe.imageBase), size))
        base = uint32_t(pe.imageBase);
    else if (pe.relocationCount || !(pe.characteristics & 1)) {
        const bool kept = programsPlace && _arena->claim(_programArea, _programAreaSize);
        base = _arena->alloc(size, 0x10000);
        if (kept)
            _arena->free(_programArea);
    }
    if (!base)
        return Error::fail("No room for " + name + " (" + std::to_string(size) + " bytes)");
    m->base = base;
    m->size = size;

    uint8_t *image = _cpu.memory().data() + base;
    std::memcpy(image, file.data(), std::min<size_t>({file.size(), pe.headersSize, size}));
    for (const PeImage::Section &s : pe.sections) {
        // Zero-filled sections (.bss) have no data in the file, whatever
        // their raw size says (Watcom's linker gives one).
        if (s.virtualAddress >= size || s.rawOffset >= file.size() || s.rawOffset == 0 || (s.characteristics & 0x80))
            continue;
        const uint32_t room = size - s.virtualAddress;
        const size_t n = std::min<size_t>({s.rawSize, s.virtualSize ? std::max(s.virtualSize, s.rawSize) : s.rawSize,
                                           room, file.size() - s.rawOffset});
        std::memcpy(image + s.virtualAddress, file.data() + s.rawOffset, n);
    }
    const uint32_t delta = base - uint32_t(pe.imageBase);
    if (delta)
        for (uint32_t rva : pe.relocations)
            if (rva + 4 <= size) {
                uint32_t v;
                std::memcpy(&v, image + rva, 4);
                v += delta;
                std::memcpy(image + rva, &v, 4);
            }
    for (const PeImage::ImportedDll &dll : pe.imports)
        for (const PeImage::Import &f : dll.functions)
            if (f.iatRva + 4 <= size)
                _cpu.write32(base + f.iatRva, bind(dll.name, f.name, f.ordinal));
    m->entry = pe.entryPoint ? base + pe.entryPoint : 0;
    if (Error e = setUpTls(*m, dynamic); e) {
        _arena->free(base);
        return e;
    }
    _modules.push_back(std::move(m));
    out = _modules.back().get();
    if (moduleLoaded)
        moduleLoaded(*out);
    return Error::success();
}

uint64_t Win32Process::elapsedGuestMillis() const {
    return elapsedGuestMicros() / 1000;
}

uint64_t Win32Process::elapsedGuestMicros() const {
    return _guestClock.time(_speed.time(steadyUs())) - _startUs;
}

void Win32Process::setSpeed(double rate) {
    if (rate != _speed.rate())
        _speed.setRate(steadyUs(), rate);
}

void Win32Process::useFineCounter() {
    microseconds = [this] { return elapsedGuestMicros(); };
}

void Win32Process::suspensionCheckpoint() {
    if (_pauseGate->requested() && beforeSuspension)
        beforeSuspension();
    _pauseGate->checkpoint([this] { _guestClock.suspend(_speed.time(steadyUs())); },
                           [this] { _guestClock.resume(_speed.time(steadyUs())); });
}

Error Win32Process::start(const Module &exe, uint32_t &exitCode) {
    exitCode = 0;
    if (!exe.entry)
        return Error::fail(exe.name + " has no entry point");
    _cpu.setSlice(10000, [this](Cpu &) {
        suspensionCheckpoint();
        return true;
    });
    sizeMainStack(exe);
    Error e = processStarts(exe);
    if (!e)
        e = _cpu.call(exe.entry, {}, exitCode);
    _cpu.setSlice(0, nullptr);
    closeSuspension();
    if (e)
        return Error::fail(exe.name + ": " + e.message);
    return Error::success();
}

Error Win32Process::attach(const Module &m) {
    return attachModule(m, false);
}

Error Win32Process::attachModule(const Module &m, bool dynamic) {
    if (!enterLoader())
        return Error::fail(m.name + "'s start-up didn't run: the process is ending");
    const LoaderHeld held(*this);
    if (Error callbacks = tlsCallbacks(m, 1 /* DLL_PROCESS_ATTACH */))
        return Error::fail(m.name + "'s start-up failed: " + callbacks.message);
    if (!m.entry) {
        noteAttached(m, false);
        return Error::success();
    }
    // lpvReserved: null for LoadLibrary's loads, else not (any value: what isn't is unpublished).
    const uint32_t reserved = _loader.staticLoadReserved && !dynamic ? 1 : 0;
    uint32_t result = 0;
    if (Error call = _cpu.call(m.entry, {m.base, 1 /* DLL_PROCESS_ATTACH */, reserved}, result); call)
        return Error::fail(m.name + "'s start-up failed: " + call.message);
    if (!result)
        return Error::fail(m.name + "'s start-up refused to load");
    noteAttached(m, true);
    return Error::success();
}

Error Win32Process::processStarts(const Module &exe) {
    if (!enterLoader())
        return Error::fail(exe.name + "'s start-up didn't run: the process is ending");
    const LoaderHeld held(*this);
    Error e = tlsCallbacks(exe, 1); // DLL_PROCESS_ATTACH
    noteAttached(exe, false);
    return e;
}

// KERNEL32's stand-ins.

void Win32Process::addStandIns() {
    Cpu &c = _cpu;
    const char *k = "KERNEL32.dll";
    auto say = [this](const std::string &s) {
        if (output)
            output(s);
    };

    // The version: Windows XP (NT 5.1, build 2600), so a C runtime of the
    // time uses the system's heap rather than its own; or the one
    // setWindowsVersion gave.
    stdcall(k, "GetVersion", 0, [this](Cpu &) { return _windowsVersion ? _windowsVersion->packed : 0x0a280105u; });
    stdcall(k, "GetVersionExA", 1, [this](Cpu &c) {
        const uint32_t p = c.arg(0);
        if (_windowsVersion)
            return versionInfo(c, p, false);
        if (!c.valid(p, 148) || c.read32(p) < 148)
            return 0u;
        c.write32(p + 4, 5);
        c.write32(p + 8, 1);
        c.write32(p + 12, 2600);
        c.write32(p + 16, 2); // VER_PLATFORM_WIN32_NT
        c.write8(p + 20, 0);
        return 1u;
    });

    const auto interlockedAdd = [](Cpu &cpu, uint32_t amount) {
        const uint32_t address = cpu.arg(0);
        const uint32_t result = cpu.read32(address) + amount;
        cpu.write32(address, result);
        return result;
    };
    stdcall(k, "InterlockedIncrement", 1, [interlockedAdd](Cpu &cpu) { return interlockedAdd(cpu, 1); });
    stdcall(k, "InterlockedDecrement", 1, [interlockedAdd](Cpu &cpu) { return interlockedAdd(cpu, uint32_t(-1)); });
    // InterlockedExchange(target, value): the value it held.
    stdcall(k, "InterlockedExchange", 2, [](Cpu &cpu) {
        const uint32_t was = cpu.read32(cpu.arg(0));
        cpu.write32(cpu.arg(0), cpu.arg(1));
        return was;
    });

    // The heap, and pages.
    stdcall(k, "HeapCreate", 3, [this](Cpu &) { return _heapHandle += 0x10; });
    stdcall(k, "HeapDestroy", 1, [](Cpu &) { return 1u; });
    stdcall(k, "GetProcessHeap", 0, [](Cpu &) { return 0x7ffe0000u; });
    stdcall(k, "HeapAlloc", 3, [this](Cpu &c) { return _arena->alloc(std::max(c.arg(2), 1u)); });
    stdcall(k, "HeapFree", 3, [this](Cpu &c) {
        _arena->free(c.arg(2));
        return 1u;
    });
    stdcall(k, "HeapSize", 3, [this](Cpu &c) {
        const uint32_t n = _arena->size(c.arg(2));
        return n ? n : 0xffffffffu;
    });
    stdcall(k, "HeapReAlloc", 4, [this](Cpu &c) {
        const uint32_t flags = c.arg(1);
        const uint32_t old = c.arg(2);
        const uint32_t size = std::max(c.arg(3), 1u);
        const uint32_t oldSize = _arena->size(old);
        if (!oldSize)
            return 0u;
        if (size <= oldSize)
            return old;
        if (flags & 0x10) // HEAP_REALLOC_IN_PLACE_ONLY
            return 0u;
        const uint32_t p = _arena->alloc(size);
        if (!p)
            return 0u;
        std::memmove(c.memory().data() + p, c.memory().data() + old, oldSize);
        _arena->free(old);
        return p;
    });
    const auto allocMemory = [this](Cpu &c) {
        const uint32_t address = _arena->alloc(std::max(c.arg(1), 1u));
        if (!address)
            _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
        return address;
    };
    const auto freeMemory = [this](Cpu &c) {
        const uint32_t address = c.arg(0);
        if (address && !_arena->size(address)) {
            _lastError = 6; // ERROR_INVALID_HANDLE
            return address;
        }
        _arena->free(address);
        return 0u;
    };
    const auto resizeMemory = [this](Cpu &c) {
        const uint32_t address = c.arg(0);
        const uint32_t oldSize = _arena->size(address);
        if (!oldSize) {
            _lastError = 6; // ERROR_INVALID_HANDLE
            return 0u;
        }
        const uint32_t size = c.arg(1);
        const uint32_t flags = c.arg(2);
        if ((flags & 0x80) || size <= oldSize)
            return address;
        if (!(flags & 2)) {
            _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
            return 0u;
        }
        const uint32_t replacement = _arena->alloc(size);
        if (replacement) {
            std::memcpy(c.memory().data() + replacement, c.memory().data() + address, oldSize);
            _arena->free(address);
        }
        return replacement;
    };
    stdcall(k, "LocalAlloc", 2, allocMemory);
    stdcall(k, "LocalFree", 1, freeMemory);
    stdcall(k, "LocalReAlloc", 3, resizeMemory);
    stdcall(k, "GlobalAlloc", 2, allocMemory);
    stdcall(k, "GlobalFree", 1, freeMemory);
    stdcall(k, "GlobalLock", 1, [this](Cpu &c) { return _arena->size(c.arg(0)) ? c.arg(0) : 0u; });
    stdcall(k, "GlobalSize", 1, [this](Cpu &c) { return _arena->size(c.arg(0)); });
    stdcall(k, "GlobalHandle", 1, [this](Cpu &c) { return _arena->size(c.arg(0)) ? c.arg(0) : 0u; });
    stdcall(k, "GlobalUnlock", 1, [this](Cpu &) {
        _lastError = 0;
        return 0u;
    });
    // VirtualAlloc(address, size, type, protection): anywhere, or at an
    // address asked for if nothing's there (else ERROR_INVALID_ADDRESS, and
    // the program tries elsewhere). Committing pages of a block reserved
    // before gives them back as they are.
    stdcall(k, "VirtualAlloc", 4, [this](Cpu &c) {
        if (_memoryProfile)
            return reserveOrCommit(c);
        const uint32_t size = (c.arg(1) + 0xfff) & ~0xfffu;
        if (!c.arg(0)) {
            const uint32_t a = _arena->alloc(size, 0x10000);
            if (a)
                _virtualBlocks[a] = size;
            else
                _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
            return a;
        }
        const uint32_t address = c.arg(0) & ~0xfffu;
        auto it = _virtualBlocks.upper_bound(address);
        if (it != _virtualBlocks.begin()) {
            --it;
            if (address >= it->first && address + size <= it->first + it->second)
                return address;
        }
        const uint32_t base = address & ~0xffffu;
        const uint32_t whole = (address + size - base + 0xfff) & ~0xfffu;
        if (!_arena->claim(base, whole)) {
            _lastError = 487; // ERROR_INVALID_ADDRESS
            return 0u;
        }
        _virtualBlocks[base] = whole;
        return base; // a reservation starts on the 64 KB boundary below
    });
    stdcall(k, "VirtualFree", 3, [this](Cpu &c) {
        if (_memoryProfile)
            return decommitOrRelease(c);
        if (c.arg(2) & 0x8000) { // MEM_RELEASE
            _arena->free(c.arg(0));
            _virtualBlocks.erase(c.arg(0));
        }
        return 1u;
    });
    // VirtualQuery(address, MEMORY_BASIC_INFORMATION*, size): the region
    // round an address: a block VirtualAlloc gave, a module's image, a page
    // of the process's other memory (committed), or free.
    auto virtualQuery = [this](Cpu &c, uint32_t address, uint32_t info, uint32_t size) -> uint32_t {
        if (_memoryProfile)
            return queryRegion(c, address, info, size);
        constexpr uint32_t kInfoSize = 28;
        if (size < kInfoSize || !c.valid(info, kInfoSize))
            return 0u;
        uint32_t base = address & ~0xfffu;
        uint32_t allocation = base;
        uint32_t regionSize = 0x1000;
        uint32_t state = 0x1000; // MEM_COMMIT
        uint32_t type = 0x20000; // MEM_PRIVATE
        uint32_t protect = 4;    // PAGE_READWRITE
        auto it = _virtualBlocks.upper_bound(address);
        bool found = false;
        if (it != _virtualBlocks.begin()) {
            --it;
            if (address < it->first + it->second) {
                allocation = it->first;
                regionSize = it->first + it->second - base;
                found = true;
            }
        }
        if (!found)
            for (const Module *m : modules())
                if (address >= m->base && address < m->base + m->size) {
                    allocation = m->base;
                    regionSize = m->base + m->size - base;
                    type = 0x1000000; // MEM_IMAGE
                    found = true;
                    break;
                }
        if (!found && !c.valid(base, 1)) {
            state = 0x10000; // MEM_FREE
            type = 0;
            protect = 1; // PAGE_NOACCESS
            allocation = 0;
        }
        const uint32_t fields[7] = {base, allocation, state == 0x10000 ? 0 : protect, regionSize, state, protect, type};
        for (uint32_t i = 0; i < 7; ++i)
            c.write32(info + 4 * i, fields[i]);
        return kInfoSize;
    };
    stdcall(k, "VirtualQuery", 3, [virtualQuery](Cpu &c) { return virtualQuery(c, c.arg(0), c.arg(1), c.arg(2)); });
    stdcall(k, "VirtualQueryEx", 4, [virtualQuery](Cpu &c) { return virtualQuery(c, c.arg(1), c.arg(2), c.arg(3)); });
    // Every page stays in memory anyway.
    stdcall(k, "VirtualLock", 2, [](Cpu &) { return 1u; });
    // Page protection isn't kept (every page is readable and writable).
    stdcall(k, "VirtualProtect", 4, [](Cpu &c) {
        if (c.arg(3))
            c.write32(c.arg(3), 4); // PAGE_READWRITE
        return 1u;
    });
    stdcall(k, "IsBadReadPtr", 2, [](Cpu &c) { return c.arg(1) && !c.valid(c.arg(0), c.arg(1)) ? 1u : 0u; });
    stdcall(k, "IsBadWritePtr", 2, [](Cpu &c) { return c.arg(1) && !c.valid(c.arg(0), c.arg(1)) ? 1u : 0u; });
    stdcall(k, "IsBadCodePtr", 1, [](Cpu &c) { return c.valid(c.arg(0), 1) ? 0u : 1u; });

    stdcall(k, "lstrcmpA", 2, [](Cpu &c) { return uint32_t(c.string(c.arg(0)).compare(c.string(c.arg(1)))); });
    stdcall(k, "lstrcmpiA", 2, [](Cpu &c) {
        return uint32_t(text::toLower(c.string(c.arg(0))).compare(text::toLower(c.string(c.arg(1)))));
    });
    stdcall(k, "lstrcpyA", 2, [](Cpu &c) {
        if (!c.valid(c.arg(1), 1))
            return 0u;
        const std::string text = c.string(c.arg(1));
        return c.writeString(c.arg(0), text, uint32_t(text.size() + 1)) ? c.arg(0) : 0u;
    });
    stdcall(k, "lstrcatA", 2, [](Cpu &c) {
        if (!c.valid(c.arg(0), 1) || !c.valid(c.arg(1), 1))
            return 0u;
        const std::string text = c.string(c.arg(0)) + c.string(c.arg(1));
        return c.writeString(c.arg(0), text, uint32_t(text.size() + 1)) ? c.arg(0) : 0u;
    });
    stdcall(k, "lstrcpynA", 3, [](Cpu &c) {
        const uint32_t capacity = c.arg(2);
        if (int32_t(capacity) <= 0 || !c.valid(c.arg(1), 1))
            return 0u;
        return c.writeString(c.arg(0), c.string(c.arg(1), capacity - 1), capacity) ? c.arg(0) : 0u;
    });
    stdcall(k, "lstrlenA", 1, [](Cpu &c) { return c.arg(0) ? uint32_t(c.string(c.arg(0)).size()) : 0u; });
    // The process: its command line, environment, start-up details. Without
    // a Windows version the environment is empty, and every block is the
    // same one; under one, it's the version's (win32_profile.cpp), each
    // block made afresh, as FreeEnvironmentStrings frees it.
    stdcall(k, "GetCommandLineA", 0, [this](Cpu &) { return _commandLine; });
    stdcall(k, "GetEnvironmentStrings", 0,
            [this](Cpu &) { return _windowsVersion ? environmentBlock(false) : _environment; });
    stdcall(k, "GetEnvironmentStringsA", 0,
            [this](Cpu &) { return _windowsVersion ? environmentBlock(false) : _environment; });
    stdcall(k, "GetEnvironmentStringsW", 0,
            [this](Cpu &) { return _windowsVersion ? environmentBlock(true) : _environmentW; });
    const auto freeBlock = [this](Cpu &c) {
        if (_environmentBlocks.erase(c.arg(0)))
            _arena->free(c.arg(0));
        return 1u;
    };
    stdcall(k, "FreeEnvironmentStringsA", 1, freeBlock);
    stdcall(k, "FreeEnvironmentStringsW", 1, freeBlock);
    // GetEnvironmentVariableA(name, out, room): the length written, or the
    // room needed with the NUL.
    stdcall(k, "GetEnvironmentVariableA", 3, [this](Cpu &c) {
        const std::optional<std::string> value =
            _windowsVersion && c.arg(0) ? variable(c.string(c.arg(0), 32767)) : std::nullopt;
        if (!value) {
            _lastError = 203; // ERROR_ENVVAR_NOT_FOUND
            return 0u;
        }
        if (c.arg(2) <= value->size() || !c.writeString(c.arg(1), *value, c.arg(2)))
            return uint32_t(value->size()) + 1;
        return uint32_t(value->size());
    });
    stdcall(k, "GetStartupInfoA", 1, [](Cpu &c) {
        const uint32_t p = c.arg(0);
        if (c.valid(p, 68)) {
            std::memset(c.memory().data() + p, 0, 68);
            c.write32(p, 68);
        }
        return 0u;
    });
    stdcall(k, "GetModuleHandleA", 1,
            [this](Cpu &c) { return c.arg(0) ? moduleHandle(c.string(c.arg(0))) : exeBase(); });
    stdcall(k, "GetModuleFileNameA", 3, [this](Cpu &c) {
        std::string name = _exeName;
        for (const auto &m : _modules)
            if (m->base == c.arg(0))
                name = m->name;
        const std::string path = _programFolder + name;
        const uint32_t size = c.arg(2);
        if (!c.writeString(c.arg(1), path, size))
            return 0u;
        return uint32_t(std::min<size_t>(path.size(), size - 1));
    });
    stdcall(k, "GetProcAddress", 2, [this](Cpu &c) -> uint32_t {
        const uint32_t handle = c.arg(0);
        const uint32_t name = c.arg(1);
        if (_loader.fullLookup)
            return procAddress(handle, name);
        const bool byOrdinal = name < 0x10000;
        const std::string function = byOrdinal ? std::string() : c.string(name);
        if (handle >= kKernel32Handle && handle <= kKernel32Handle + 0x1000 * uint32_t(_standInDlls.size()) &&
            (handle - kKernel32Handle) % 0x1000 == 0 && !byOrdinal) {
            const uint32_t i = (handle - kKernel32Handle) / 0x1000;
            const std::string dll = i == 0 ? "kernel32.dll" : _standInDlls[i - 1];
            auto it = _provided.find(dll + "!" + function);
            if (it == _provided.end())
                _lastError = 127; // ERROR_PROC_NOT_FOUND
            return it == _provided.end() ? 0u : it->second;
        }
        for (const auto &m : _modules)
            if (m->base == handle)
                for (const PeImage::Export &e : m->image.exports)
                    if ((byOrdinal ? e.ordinal == name : e.name == function) && e.forwarder.empty())
                        return m->base + e.rva;
        _lastError = 127; // ERROR_PROC_NOT_FOUND
        if (output)
            output("GetProcAddress found no " + (byOrdinal ? "#" + std::to_string(name) : function) + "\n");
        return 0u;
    });
    // LoadLibraryA: a module loaded or stood in for already, or else one
    // in the program's folder (or where the name says), loaded and started.
    stdcall(k, "LoadLibraryA", 1, [this](Cpu &c) {
        const std::string name = c.string(c.arg(0));
        if (const uint32_t h = moduleHandle(name))
            return h;
        if (const Module *m = loadFromDisk(name))
            return m->base;
        _lastError = 126; // ERROR_MOD_NOT_FOUND
        return 0u;
    });
    stdcall(k, "FreeLibrary", 1, [](Cpu &) { return 1u; });
    // DisableThreadLibraryCalls: under the loader's notifications, it
    // fails for a module with static TLS and a handle that's none.
    stdcall(k, "DisableThreadLibraryCalls", 1, [this](Cpu &c) {
        if (!_loader.threadNotifications)
            return 1u;
        const uint32_t handle = c.arg(0);
        const Module *m = moduleAt(handle);
        if (!m) {
            const uint32_t i = (handle - kKernel32Handle) / 0x1000;
            return handle >= kKernel32Handle && (handle - kKernel32Handle) % 0x1000 == 0 && i <= _standInDlls.size()
                       ? 1u
                       : 0u;
        }
        for (const TlsModule &t : _tlsModules)
            if (t.module == m)
                return 0u;
        _threadCallsOff.insert(handle);
        return 1u;
    });
    stdcall(k, "GetCurrentProcess", 0, [](Cpu &) { return 0xffffffffu; });
    stdcall(k, "GetCurrentProcessId", 0, [](Cpu &) { return 0x100u; });
    // OpenProcess(access, inherit, id): the program's own process is the
    // only one there is.
    // CreateProcessA(...): a program the engine can run (runProgram), else
    // not found. GetExitCodeProcess: the program's own process is still
    // running; one it started runs first.
    stdcall(k, "CreateProcessA", 10, [this](Cpu &c) { return createProcess(c, false); });
    stdcall(k, "GetExitCodeProcess", 2, [this](Cpu &c) {
        bool known = false;
        const uint32_t code = childExitCode(c.arg(0), known);
        if (known && c.valid(c.arg(1), 4)) {
            c.write32(c.arg(1), code);
            return 1u;
        }
        if (c.arg(0) != 0xffffffffu || !c.valid(c.arg(1), 4)) {
            _lastError = 6; // ERROR_INVALID_HANDLE
            return 0u;
        }
        c.write32(c.arg(1), 259); // STILL_ACTIVE
        return 1u;
    });
    stdcall(k, "OpenProcess", 3, [this](Cpu &c) {
        if (c.arg(2) == 0x100)
            return 0xffffffffu; // GetCurrentProcess's handle
        _lastError = 87;        // ERROR_INVALID_PARAMETER
        return 0u;
    });
    stdcall(k, "GetCurrentThreadId", 0, [](Cpu &) { return 0x104u; });
    stdcall(k, "GetLastError", 0, [this](Cpu &) { return _lastError; });
    stdcall(k, "SetLastError", 1, [this](Cpu &c) {
        _lastError = c.arg(0);
        return 0u;
    });
    stdcall(k, "SetHandleCount", 1, [](Cpu &c) { return c.arg(0); });
    stdcall(k, "SetUnhandledExceptionFilter", 1, [this](Cpu &c) {
        const uint32_t old = _exceptionFilter;
        _exceptionFilter = c.arg(0);
        return old;
    });
    // Called by a C runtime's start-up for what the program didn't handle:
    // the program's own filter may say to go on, else it's the end.
    stdcall(k, "UnhandledExceptionFilter", 1, [this](Cpu &c) {
        constexpr uint32_t kGoOn = 0xffffffffu; // EXCEPTION_CONTINUE_EXECUTION
        const uint32_t pointers = c.arg(0);
        const uint32_t record = c.read32(pointers);
        Exception e{c.read32(record), c.read32(record + 4), {}, {}};
        for (uint32_t i = 0; i < std::min(c.read32(record + 16), 15u); ++i)
            e.parameters.push_back(c.read32(record + 20 + 4 * i));
        uint32_t answer = 0;
        if (_exceptionFilter && !c.call(_exceptionFilter, {pointers}, answer) && answer == kGoOn)
            return kGoOn;
        c.abort(describeException(e) + ", which it doesn't handle");
        return 1u; // EXCEPTION_EXECUTE_HANDLER
    });
    stdcall(k, "SetConsoleCtrlHandler", 2, [](Cpu &) { return 1u; });
    stdcall(k, "ExitProcess", 1, [this](Cpu &c) {
        exited = c.arg(0);
        c.abort("the program ended the process (exit code " + std::to_string(c.arg(0)) + ")");
        return 0u;
    });
    stdcall(k, "TerminateProcess", 2, [this](Cpu &c) {
        if (endChild(c.arg(0), c.arg(1)))
            return 1u;
        exited = c.arg(1);
        c.abort("the program ended the process (exit code " + std::to_string(c.arg(1)) + ")");
        return 0u;
    });
    provide(k, "RaiseException", [this](Cpu &c) { // (code, flags, how many parameters, them)
        Exception e{c.arg(0), c.arg(1) & 1, {}, {}};
        for (uint32_t i = 0; c.arg(3) && i < std::min(c.arg(2), 15u); ++i)
            e.parameters.push_back(c.read32(c.arg(3) + 4 * i));
        return raiseFromNative(e, 16);
    });
    stdcall(k, "RtlUnwind", 4, [this](Cpu &c) { // (frame, unused, record, result)
        const uint32_t frame = c.arg(0);
        const uint32_t result = c.arg(3);
        unwindTo(frame, c.arg(2));
        if (frame)
            c.leaveTo(frame);
        return result;
    });
    stdcall(k, "OutputDebugStringA", 1, [say](Cpu &c) {
        say(c.string(c.arg(0)));
        return 0u;
    });
    stdcall(k, "GetTickCount", 0, [this](Cpu &) { return milliseconds(); });
    stdcall("WINMM.dll", "timeGetTime", 0, [this](Cpu &) { return milliseconds(); });

    // Files: the standard handles, whose output is passed on, and WriteFile
    // to a file openFile opened; win32_files.cpp has the rest.
    stdcall(k, "GetStdHandle", 1, [](Cpu &c) {
        const int32_t which = int32_t(c.arg(0));
        return which >= -12 && which <= -10 ? kStdHandles + uint32_t(-10 - which) : kInvalidHandle;
    });
    stdcall(k, "SetStdHandle", 2, [](Cpu &) { return 1u; });
    // The standard handles are characters; a file opened is on a disk. A C
    // runtime asks, and closes a handle of no known type at once.
    stdcall(k, "GetFileType", 1, [this](Cpu &c) {
        if (c.arg(0) >= kStdHandles && c.arg(0) <= kStdHandles + 2)
            return 2u;                   // FILE_TYPE_CHAR
        return file(c.arg(0)) ? 1u : 0u; // FILE_TYPE_DISK
    });
    stdcall(k, "WriteFile", 5, [this, say](Cpu &c) {
        const uint32_t handle = c.arg(0);
        const uint32_t buffer = c.arg(1);
        const uint32_t size = c.arg(2);
        const uint32_t written = c.arg(3);
        if (!c.valid(buffer, size))
            return 0u;
        if (handle == kStdHandles + 1 || handle == kStdHandles + 2)
            say(std::string(reinterpret_cast<const char *>(c.memory().data() + buffer), size));
        else if (OpenFile *f = file(handle))
            if (std::fwrite(c.memory().data() + buffer, 1, size, f->file) != size)
                return 0u;
        if (written)
            c.write32(written, size);
        return 1u;
    });
    addFileStandIns();
    addSystemStandIns();
    addResourceStandIns();
    addDialogStandIns();
    addUserStandIns();
    addRegistryStandIns();
    addGdiStandIns();
    addMidiStandIns();
    addMmioStandIns();

    // Text: code page 1252, mapped to Unicode's first 256 characters (the
    // C runtime's locale tables are built from these; the "C" locale only
    // looks at ASCII).
    stdcall(k, "GetACP", 0, [](Cpu &) { return 1252u; });
    stdcall(k, "GetOEMCP", 0, [](Cpu &) { return 437u; });
    stdcall(k, "IsValidCodePage", 1, [](Cpu &c) { return c.arg(0) == 1252 || c.arg(0) == 437 ? 1u : 0u; });
    stdcall(k, "GetCPInfo", 2, [](Cpu &c) {
        const uint32_t p = c.arg(1);
        if (!c.valid(p, 20))
            return 0u;
        std::memset(c.memory().data() + p, 0, 20);
        c.write32(p, 1);      // MaxCharSize
        c.write8(p + 4, '?'); // DefaultChar
        return 1u;
    });
    auto ctype = [](uint32_t ch) -> uint16_t {
        if (ch > 0x7f)
            return 0;
        const int i = int(ch);
        uint16_t t = 0;
        if (std::isupper(i))
            t |= 0x1 | 0x100;
        if (std::islower(i))
            t |= 0x2 | 0x100;
        if (std::isdigit(i))
            t |= 0x4;
        if (std::isspace(i))
            t |= 0x8;
        if (std::ispunct(i))
            t |= 0x10;
        if (std::iscntrl(i))
            t |= 0x20;
        if (i == ' ' || i == '\t')
            t |= 0x40;
        if (std::isxdigit(i))
            t |= 0x80;
        return t;
    };
    // GetStringTypeA(locale, type, text, length, out), GetStringTypeW(type, text, length, out)
    stdcall(k, "GetStringTypeA", 5, [ctype](Cpu &c) {
        if (c.arg(1) != 1) // CT_CTYPE1 only
            return 0u;
        int32_t n = int32_t(c.arg(3));
        if (n < 0)
            n = int32_t(c.string(c.arg(2)).size()) + 1;
        for (int32_t i = 0; i < n; ++i)
            c.write16(c.arg(4) + 2 * uint32_t(i), ctype(c.read8(c.arg(2) + uint32_t(i))));
        return 1u;
    });
    stdcall(k, "GetStringTypeW", 4, [ctype](Cpu &c) {
        if (c.arg(0) != 1)
            return 0u;
        int32_t n = int32_t(c.arg(2));
        if (n < 0)
            for (n = 0; c.read16(c.arg(1) + 2 * uint32_t(n)); ++n)
                ;
        for (int32_t i = 0; i < n; ++i)
            c.write16(c.arg(3) + 2 * uint32_t(i), ctype(c.read16(c.arg(1) + 2 * uint32_t(i))));
        return 1u;
    });
    stdcall(k, "CompareStringA", 6, [](Cpu &c) {
        const auto read = [&c](uint32_t address, uint32_t count) -> std::optional<std::string> {
            if (int32_t(count) == -1)
                return c.valid(address, 1) ? std::optional(c.string(address)) : std::nullopt;
            if (int32_t(count) <= 0 || !c.valid(address, count))
                return std::nullopt;
            return std::string(reinterpret_cast<const char *>(c.memory().data() + address), count);
        };
        auto first = read(c.arg(2), c.arg(3));
        auto second = read(c.arg(4), c.arg(5));
        if (!first || !second)
            return 0u;
        if (c.arg(1) & 1) {
            for (std::string *value : {&*first, &*second})
                for (char &ch : *value)
                    if (ch >= 'A' && ch <= 'Z')
                        ch = char(ch - 'A' + 'a');
        }
        const int order = first->compare(*second);
        return order < 0 ? 1u : (order > 0 ? 3u : 2u);
    });
    // LCMapString(locale, flags, source, length, out, outLength): case only.
    auto mapCase = [](uint32_t flags, uint32_t ch) -> uint32_t {
        if (ch > 0x7f)
            return ch;
        if (flags & 0x100)
            return uint32_t(std::tolower(int(ch)));
        if (flags & 0x200)
            return uint32_t(std::toupper(int(ch)));
        return ch;
    };
    stdcall(k, "LCMapStringA", 6, [mapCase](Cpu &c) {
        int32_t n = int32_t(c.arg(3));
        if (n < 0)
            n = int32_t(c.string(c.arg(2)).size()) + 1;
        const uint32_t room = c.arg(5);
        if (!room)
            return uint32_t(n);
        if (uint32_t(n) > room)
            return 0u;
        for (int32_t i = 0; i < n; ++i)
            c.write8(c.arg(4) + uint32_t(i), uint8_t(mapCase(c.arg(1), c.read8(c.arg(2) + uint32_t(i)))));
        return uint32_t(n);
    });
    stdcall(k, "LCMapStringW", 6, [mapCase](Cpu &c) {
        int32_t n = int32_t(c.arg(3));
        if (n < 0) {
            for (n = 0; c.read16(c.arg(2) + 2 * uint32_t(n)); ++n)
                ;
            ++n;
        }
        const uint32_t room = c.arg(5);
        if (!room)
            return uint32_t(n);
        if (uint32_t(n) > room)
            return 0u;
        for (int32_t i = 0; i < n; ++i)
            c.write16(c.arg(4) + 2 * uint32_t(i), uint16_t(mapCase(c.arg(1), c.read16(c.arg(2) + 2 * uint32_t(i)))));
        return uint32_t(n);
    });
    // CompareStringA(locale, flags, text1, length1, text2, length2), and
    // CompareStringW: CSTR_LESS_THAN (1), CSTR_EQUAL (2) or
    // CSTR_GREATER_THAN (3); 0 for a missing string. A negative length
    // reads to the NUL. Compared character by character, not by Windows'
    // word sort: the locale is ignored, and so are the flags but
    // NORM_IGNORECASE.
    auto compareStrings = [this](Cpu &c, uint32_t unit) {
        const uint32_t texts[2] = {c.arg(2), c.arg(4)};
        const int32_t lengths[2] = {int32_t(c.arg(3)), int32_t(c.arg(5))};
        if (!texts[0] || !texts[1]) {
            _lastError = 87; // ERROR_INVALID_PARAMETER
            return 0u;
        }
        const bool ignoreCase = c.arg(1) & 1;
        std::vector<uint32_t> units[2];
        for (int s = 0; s < 2; ++s)
            for (uint32_t i = 0; lengths[s] < 0 ? i < (1u << 20) : i < uint32_t(lengths[s]); ++i) {
                const uint32_t at = texts[s] + i * unit;
                uint32_t ch = unit == 1 ? c.read8(at) : c.read16(at);
                if (lengths[s] < 0 && !ch)
                    break;
                // Latin-1's lower-case letters, but for the division sign.
                if (ignoreCase && ((ch >= 'a' && ch <= 'z') || (ch >= 0xe0 && ch <= 0xfe && ch != 0xf7)))
                    ch -= 0x20;
                units[s].push_back(ch);
            }
        const int order = units[0] < units[1] ? -1 : units[1] < units[0] ? 1 : 0;
        return uint32_t(2 + order);
    };
    stdcall(k, "CompareStringA", 6, [compareStrings](Cpu &c) { return compareStrings(c, 1); });
    stdcall(k, "CompareStringW", 6, [compareStrings](Cpu &c) { return compareStrings(c, 2); });
    // MultiByteToWideChar(codePage, flags, text, length, out, outLength)
    stdcall(k, "MultiByteToWideChar", 6, [](Cpu &c) {
        int32_t n = int32_t(c.arg(3));
        if (n < 0)
            n = int32_t(c.string(c.arg(2)).size()) + 1;
        const uint32_t room = c.arg(5);
        if (!room)
            return uint32_t(n);
        if (uint32_t(n) > room)
            return 0u;
        for (int32_t i = 0; i < n; ++i)
            c.write16(c.arg(4) + 2 * uint32_t(i), c.read8(c.arg(2) + uint32_t(i)));
        return uint32_t(n);
    });
    // WideCharToMultiByte(codePage, flags, text, length, out, outLength, default, usedDefault)
    stdcall(k, "WideCharToMultiByte", 8, [](Cpu &c) {
        int32_t n = int32_t(c.arg(3));
        if (n < 0) {
            for (n = 0; c.read16(c.arg(2) + 2 * uint32_t(n)); ++n)
                ;
            ++n;
        }
        const uint32_t room = c.arg(5);
        bool usedDefault = false;
        if (room) {
            if (uint32_t(n) > room)
                return 0u;
            for (int32_t i = 0; i < n; ++i) {
                uint16_t ch = c.read16(c.arg(2) + 2 * uint32_t(i));
                if (ch > 0xff) {
                    ch = c.arg(6) ? c.read8(c.arg(6)) : '?';
                    usedDefault = true;
                }
                c.write8(c.arg(4) + uint32_t(i), uint8_t(ch));
            }
        }
        if (c.arg(7))
            c.write32(c.arg(7), usedDefault ? 1 : 0);
        return uint32_t(n);
    });
    addVersionStandIns();
    (void)c;
}

} // namespace reluva::x86
