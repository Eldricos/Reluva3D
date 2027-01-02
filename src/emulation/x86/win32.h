// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/pause_clock.h"
#include "common/rate_clock.h"
#include "emulation/x86/pause_gate.h"

#include "common/pe.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/display_modes.h"
#include "emulation/x86/reg_file.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace reluva {
class DiscDrive;
}

namespace reluva::ttf {
class Font;
} // namespace reluva::ttf

namespace reluva::x86 {

struct MemoryProfile;
struct WindowsVersion;

/**
 * Memory handed out from a range of the processor's: first fit, blocks
 * aligned, freed blocks joined with their neighbours. New blocks are zeroed.
 * Sizes are rounded up to 16 bytes.
 */
class Arena {
public:
    /** Hands out [start, end) of `cpu`'s memory. */
    Arena(Cpu &cpu, uint32_t start, uint32_t end);
    /**
     * A block of `size` bytes, its start a multiple of `align` (a power of
     * two; 16 at least).
     * @return Its address; 0 if there's no room.
     */
    uint32_t alloc(uint32_t size, uint32_t align = 16);
    /** Allocates exactly [address, address + size) if it's all free; false otherwise. */
    bool claim(uint32_t address, uint32_t size);
    /** Frees the block starting at `address`; nothing if there's none. */
    void free(uint32_t address);
    /** The size a block was allocated with (rounded up); 0 if `address` isn't one's start. */
    uint32_t size(uint32_t address) const;
    /** The bytes free, in all. */
    uint32_t freeBytes() const;
    /**
     * The free block `address` is in: its start and size.
     * @return False if `address` is in a block given out, or outside what the arena hands out.
     */
    bool freeBlock(uint32_t address, uint32_t &start, uint32_t &size) const;

private:
    Cpu &_cpu;
    // start -> size
    std::map<uint32_t, uint32_t> _free;
    std::map<uint32_t, uint32_t> _used;
    // The free blocks' starts again, by their size's power of two (bucket
    // b: sizes from 2^b up to 2^(b+1)), to find the first fit without
    // walking every block below it: a fit is the lowest start among the
    // blocks that hold the size whatever their alignment (the first of
    // each bucket big enough) and those of the buckets that may hold it,
    // tried in order below that.
    std::set<uint32_t> _bySize[33];
    static int bucket(uint32_t size);
    void addFree(uint32_t start, uint32_t size);
    void removeFree(std::map<uint32_t, uint32_t>::iterator it);
    void release(uint32_t start, uint32_t size);
};

/**
 * A key (events.h's codes) as Windows knows it: its virtual-key code and
 * its scan code (set 1, with 0x100 for the extended keys).
 * @return False for keys Windows has none of.
 */
bool windowsKey(uint32_t key, uint32_t &virtualKey, uint32_t &scanCode);

/**
 * Something a handle refers to (Win32Process::addHandle): a file, an
 * event, a thread...
 */
struct KernelObject {
    virtual ~KernelObject() = default;
};

/**
 * A character device the host provides (a serial port): ReadFile and
 * WriteFile on its handle come here. They run on the program's thread and
 * may wait (Win32Process::wait); each returns false (and sets `error`, a
 * Windows error code) on failure. A read given an OVERLAPPED (`overlapped`)
 * mustn't wait: it takes what there is; with nothing there, the read is left
 * pending (ERROR_IO_PENDING), its event signalled once readable() and the
 * bytes taken by GetOverlappedResult.
 */
struct DeviceObject : KernelObject {
    /** Reads up to `size` bytes to `buffer` in the process's memory, `done` the count read. */
    virtual bool read(Cpu &cpu, uint32_t buffer, uint32_t size, bool overlapped, uint32_t &done, uint32_t &error) = 0;
    /** Whether a read would find bytes now. */
    virtual bool readable() = 0;
    /** Writes `size` bytes from `buffer` in the process's memory, `done` the count written. */
    virtual bool write(Cpu &cpu, uint32_t buffer, uint32_t size, uint32_t &done, uint32_t &error) = 0;
};

/**
 * A Windows process for 32-bit programs and DLLs built for Windows 95 to
 * XP (the C runtime of Visual C++ 6 and its kind) to run in: their images
 * loaded and relocated, their imports bound, the system's functions they
 * call stood in for, from the behaviour Microsoft documents for them:
 * KERNEL32's memory, strings, files, threads and the C runtime's
 * start-up, USER32's windows and messages, the registry and COM. What
 * comes from outside the process (files, input, the clock, DirectX and
 * the like) the engine that runs it supplies, through the members below.
 */
class Win32Process {
public:
    static constexpr uint32_t kStackSize = 4u << 20;
    /** A thread's stack, but under a memory profile (setMemoryProfile()). */
    static constexpr uint32_t kThreadStackSize = 1u << 20;

    /**
     * A process in `cpu`'s memory, all of it the process's.
     * @param exeName The program the DLLs are told loaded them (its command
     *        line and module name).
     * @param loadsExe An EXE will be loaded (which can't be relocated), so
     *        the stack is kept out of where EXEs ask to go, 0x400000 and the
     *        few megabytes after it; otherwise it takes the first room there
     *        is, the layout the engine tests' records depend on (the
     *        addresses things are loaded at show in their output).
     * @param stackAtTop The stack and the thread's block at the top of
     *        memory, below the native functions, so the whole bottom is free
     *        for images (LEGO Alpha Team's layout, which its references were
     *        recorded with).
     */
    explicit Win32Process(Cpu &cpu, std::string exeName = "host.exe", bool loadsExe = false, bool stackAtTop = false);
    /** Writes the processor's counts to the log, under the program's name, if it's counting (Cpu::setCounting). */
    ~Win32Process();
    Win32Process(const Win32Process &) = delete;
    Win32Process &operator=(const Win32Process &) = delete;
    /** The processor, and the memory the process hands out. */
    ///@{
    Cpu &cpu() { return _cpu; }
    Arena &memory() { return *_arena; }
    ///@}

    /** A program or DLL loaded into the process. */
    struct Module {
        std::string name;
        uint32_t base = 0;
        uint32_t size = 0;
        uint32_t entry = 0; // the address of DllMain (its C runtime's start-up); 0 if none
        // The folder it was read from, as the program names it ("C:\\System\\");
        // empty for one given by the host (load()).
        std::string folder;
        PeImage image;
        /** The address of the function exported by that name; 0 if none (or it's forwarded). */
        uint32_t exportAddress(const std::string &name) const;
    };
    /**
     * Maps a DLL into memory (where it asks if that's free, else wherever
     * there's room, relocated) and binds its imports: functions provide()d
     * and the stand-ins first, the exports of modules already loaded next;
     * others are bound to a function that fails the run, naming them.
     * @param out The module loaded, or null if it failed.
     */
    Error load(const std::string &name, const std::vector<uint8_t> &file, const Module *&out);
    /**
     * Loads a program and every DLL it needs, as Windows starts a process:
     * the program named by `path` (a Windows path, read through mapPath),
     * then each DLL it imports and each those import, from the program's
     * folder, unless it's loaded already or something is supplied for it
     * (providesAny()). A DLL is loaded after those it imports from, and
     * the program's own place is kept clear of them (setProgramArea()); the
     * program is loaded after them, and then the DLLs are attached in their
     * order, ready for start() or run(). setProgram() is given its name and
     * folder. A DLL found nowhere is left to load()'s binding: each call
     * into it fails the run, naming it. For a process made with `loadsExe`.
     * @param out The program loaded, or null if it failed: no mapPath, a
     *        process not made with `loadsExe`, the program not found or not
     *        an image, DLLs importing from each other in a loop, or a DLL
     *        failing to load or attach.
     */
    Error loadProgram(const std::string &path, const Module *&out);
    /** Optional notification after imports are bound and before the module can run. */
    std::function<void(const Module &)> moduleLoaded;
    /** The modules loaded, in order. */
    std::vector<const Module *> modules() const {
        std::vector<const Module *> all;
        for (const auto &m : _modules)
            all.push_back(m.get());
        return all;
    }
    /**
     * Calls its DllMain for DLL_PROCESS_ATTACH: fails (saying why) if it
     * faulted or said no. A module without an entry point needs none.
     * Under a loader() with tlsCallbacks, its TLS callbacks are called
     * first, and a fault in one fails it too. Under one that tells
     * modules of threads, it holds the loader meanwhile, as start() and
     * run() do for the EXE's callbacks.
     */
    Error attach(const Module &module);
    /**
     * Runs an EXE's entry point (its C runtime's start-up, which calls
     * WinMain), returning what it returns; fails if it faults, or ends the
     * process (exitCode then holds the code it gave). Under a loader() with
     * tlsCallbacks, its TLS callbacks are called first.
     */
    Error start(const Module &exe, uint32_t &exitCode);

    /**
     * What the loader does beyond mapping a module and binding its imports,
     * and what each thread's block (FS) holds
     * (docs/common/x86/windows.md#the-threads-block-and-static-tls). Every
     * part is off in Loader{}, the default, which the engine tests'
     * records rest on. The parts are independent.
     */
    struct Loader {
        // A module's TLS directory, for those load() loads but through
        // LoadLibraryA: its index written, a block made from its template
        // for each thread, and each thread's TLS array at its block's 0x2C.
        bool staticTls = false;
        // The same for a DLL that LoadLibraryA loads, as Vista's loader does.
        bool dynamicTls = false;
        // The TLS callbacks, for the process's start and each thread's start and end.
        bool tlsCallbacks = false;
        // DllMain told of each thread's start and end, unless DisableThreadLibraryCalls stops it.
        bool threadNotifications = false;
        // DllMain's lpvReserved non-null for a DLL not loaded by LoadLibraryA.
        bool staticLoadReserved = false;
        // TlsAlloc clears the index's slot in every thread; TlsGetValue and
        // TlsSetValue use the running thread's block (FS); failures set the last error.
        bool tlsSlots = false;
        // Each thread its own last error.
        bool perThreadLastError = false;
        // GetProcAddress and LoadLibraryA find what Windows' would: a
        // stand-in given an address only once imported gets one, a
        // stand-in's ordinals are found, forwarded exports (imports too)
        // lead to their targets, and a missing import's stub isn't one.
        bool fullLookup = false;
        // How many indexes TlsAlloc gives, 64 to 1088: those from 64 in the
        // TlsExpansionSlots array at the block's 0xF94.
        uint32_t tlsIndexes = 64;
        bool operator==(const Loader &) const = default;
    };
    /** Windows NT's, as far as Microsoft documents it, with Vista's TLS for DLLs LoadLibraryA loads; 1088 indexes. */
    static Loader ntLoader();
    /** Windows 95 to Me's, as far as Microsoft documents it: static TLS, not for DLLs LoadLibraryA loads. */
    static Loader windows9xLoader();
    /**
     * Has modules loaded as `loader` says. It's for before the first is
     * loaded, as those loaded already would be wrong for it;
     * setWindowsVersion() gives its version's loader the same way.
     * @return False, changing nothing, once a module has been loaded.
     */
    bool setLoader(const Loader &loader);
    /** The loader setLoader() gave; Loader{} if none. */
    const Loader &loader() const { return _loader; }
    /** The module of that name (ignoring case, and ".dll" if it has no extension), or null. */
    const Module *module(const std::string &name) const;
    /** The module loaded at `base`, or null. */
    const Module *moduleAt(uint32_t base) const;
    /** The module an address is in, or null. */
    const Module *moduleContaining(uint32_t address) const;

    /**
     * Supplies an import (WINMM.dll's timeGetTime, say), or replaces a
     * stand-in. `dll` is matched ignoring case. Modules loaded already
     * keep what they were bound to.
     * @return Its address.
     */
    uint32_t provide(const std::string &dll, const std::string &function, Cpu::Native fn);
    /** A stdcall function of `args` 32-bit arguments returning `fn`'s result. */
    void provideStdcall(const std::string &dll, const std::string &function, int args,
                        std::function<uint32_t(Cpu &)> fn);
    /** A cdecl function returning `fn`'s result in EAX. */
    void provideCdecl(const std::string &dll, const std::string &function, std::function<uint32_t(Cpu &)> fn);
    /**
     * Supplies a data import: the importer's table gets `address` (a
     * variable's, in the process's memory) instead of a function's.
     */
    void provideData(const std::string &dll, const std::string &name, uint32_t address);
    /**
     * Stands in for more calls, which programs of Windows XP's early years
     * make: the UTF-16 forms of those there, 64-bit sizes, monitors, the
     * keyboard's layout and the like (docs/common/x86/windows.md). What's
     * supplied already is kept, and the forms go by it, so it's for after
     * addDrive(), useHostThreads() and the engine's own, and before the
     * program is loaded.
     */
    void provideXpCalls();
    /**
     * As provide(), but only once a program imports it: it takes no address
     * till then, so what an engine's tests know of addresses holds when
     * more is stood in for. provides() doesn't know of it.
     */
    void provideWhenImported(const std::string &dll, const std::string &function, Cpu::Native fn);
    /** Supplies everything supplied for `dll` so far under another DLL's name too, but for the functions `except` names. */
    void provideSame(const std::string &dll, const std::string &otherName, const std::set<std::string> &except = {});
    /** Whether something is supplied for dll!name already. */
    bool provides(const std::string &dll, const std::string &name) const;
    /** Whether an import of dll!name ("#7" by ordinal) binds to something supplied: provides(), or provideWhenImported(). */
    bool importable(const std::string &dll, const std::string &name) const;
    /**
     * Whether anything is supplied for `dll`: LoadLibrary finds it then, and
     * under a Loader's fullLookup also for what provideWhenImported() gave.
     */
    bool providesAny(const std::string &dll) const;
    /** The address supplied for dll!name (a function's or a variable's); 0 if none. */
    uint32_t provided(const std::string &dll, const std::string &name) const;
    /** The same, for a stand-in's address (for calling it from tests). */
    uint32_t standIn(const std::string &dll, const std::string &name) const { return provided(dll, name); }
    /**
     * The imports the loaded modules have that nothing stands in for
     * ("DLL!function"); calling one fails the run.
     */
    const std::vector<std::string> &missingImports() const { return _missing; }

    // What the program writes for a debugger, or to its standard output
    // and error (its C runtime's messages).
    std::function<void(const std::string &text)> output;
    // Milliseconds for timeGetTime and GetTickCount (default: since start).
    std::function<uint32_t()> milliseconds;
    // Microseconds for QueryPerformanceCounter; empty (the default), it
    // counts milliseconds() in steps of 1000 (useFineCounter()).
    std::function<uint64_t()> microseconds;
    /** Default elapsed virtual time, excluding cooperative suspension. Worker only. */
    uint64_t elapsedGuestMillis() const;
    /** elapsedGuestMillis() in microseconds. Worker only. */
    uint64_t elapsedGuestMicros() const;
    /**
     * QueryPerformanceCounter counts the microseconds of elapsedGuestMicros(),
     * as a PC's counter moved within a millisecond: for a program whose loop
     * runs many times a millisecond and takes a frame's time from the
     * counter, which would otherwise see most frames take none. Only with
     * the default milliseconds(), whose clock it is.
     */
    void useFineCounter();
    /**
     * The default clock (milliseconds, elapsedGuestMicros) runs at `rate`
     * of real time from now: the player's Game Speed. Sleeps, waits and
     * timers, which are due by that clock, follow it; a clock the host
     * gave in milliseconds' place doesn't. Any thread.
     */
    void setSpeed(double rate);
    /** Request cooperative suspension of guest execution (controller thread).
     * Only valid after the worker starts; resume or close before joining it.
     */
    bool suspendExecution(std::chrono::milliseconds timeout) { return _pauseGate->suspend(timeout); }
    /** Shared request handle, safe to retain after the process exits. */
    std::shared_ptr<PauseGate> suspensionHandle() const { return _pauseGate; }
    /** Worker callback to drain release events before acknowledging suspension. */
    std::function<void()> beforeSuspension;
    /** Release a suspension request. */
    void resumeExecution() { _pauseGate->resume(); }
    /** Permanently release suspension waits before stopping the worker. */
    void closeSuspension() { _pauseGate->close(); }
    /** Worker-only safe execution boundary. */
    void suspensionCheckpoint();
    /**
     * The milliseconds the main thread has asked to Sleep, in all. It
     * doesn't wait (the other threads run meanwhile, and it goes on), so a
     * clock that follows the instructions run can add them, as the time
     * that would have passed.
     */
    uint64_t slept() const { return _slept; }

    /**
     * Events (CreateEventA). No thread can wait on one that another sets
     * (they take turns), so an event reads as set to a wait, unless it's
     * tracked: then its state is kept, set by SetEvent or setEvent and
     * cleared by ResetEvent or, for an auto-reset event, by a wait that
     * finds it set. A tracked event that isn't set times out at once.
     * Tracked are those something here sets (A3D's wave events). With host
     * threads, events are kernel objects and keep their state; setEvent
     * then sets one (false if the handle isn't one).
     */
    ///@{
    void trackEvent(uint32_t handle);
    bool setEvent(uint32_t handle);
    ///@}
    /**
     * Calls `source` whenever a wait is about to look at an event, on the
     * thread looking: for what sets events as time passes (DirectSound's
     * notifications), to set those now due with setEvent. It must not wait.
     */
    void addEventSource(std::function<void()> source) { _eventSources.push_back(std::move(source)); }
    /**
     * Calls `source` before the message queue is looked at, and while a
     * thread waits for a message, on whichever thread looks: for stand-ins
     * to post those whose time has come (Winsock's). It must not wait.
     */
    void addMessageSource(std::function<void()> source) { _messageSources.push_back(std::move(source)); }

    /** The top of the main thread's stack, which grows down from it. */
    uint32_t stackTop() const { return _stackTop; }

    /**
     * Sets the program: its file name and folder as the program sees them
     * ("LEGOATeam.exe", "C:\\LEGO Alpha Team\\"), for its command line
     * (the path, quoted) and GetModuleFileNameA. Also makes the folder
     * current. Without it, the folder is Elite Force's ("C:\\STVEF\\").
     */
    void setProgram(const std::string &exeName, const std::string &folder);
    /**
     * Where the program will be loaded, from its header, when its DLLs are
     * loaded before it: a DLL that asks for part of that place is moved, as
     * Windows, loading the program first, would. Without it, the place kept
     * is 0x400000 and the 12 MB after it.
     */
    void setProgramArea(uint32_t base, uint32_t size);
    /**
     * Has RDTSC read the count of a processor at cpuMhz() by the process's
     * clock (milliseconds), not the instructions run (Cpu::timeStamp's
     * default).
     */
    void timeStampFromClock();
    /**
     * Has the program told it runs on `profile` (cpu_profile.h): CPUID,
     * GetSystemInfo, IsProcessorFeaturePresent and the registry's
     * `HARDWARE\DESCRIPTION\System\CentralProcessor\0` key say so, and
     * timeStampFromClock()'s count runs at its clock, or at `mhz` if that
     * isn't 0. Null keeps what they say without one, and `mhz` then sets
     * only the count's clock (0: 1000). It adds no function, takes no
     * memory and writes none of the program's, so it's for any time
     * before the program runs, once; the profile must outlive the process.
     */
    void setCpuProfile(const CpuProfile *profile, uint32_t mhz = 0);
    /** The clock timeStampFromClock()'s count runs at, in MHz: 1000 unless setCpuProfile() gave another. */
    uint32_t cpuMhz() const { return _cpuMhz; }
    /**
     * Has the program told it runs on `version` (windows_version.h):
     * GetVersion, GetVersionExA and W, VerifyVersionInfoA and W, and
     * MSVCR70's and MSVCR71's variables say so, whether those runtimes are
     * added before or after. Null gives the default's answers, Windows
     * XP's, which the engine tests' records rest on
     * (docs/common/x86/windows.md#windows-versions). It adds no function
     * and takes no memory; a version, or null after one, rewrites only
     * those variables. Before the first module is loaded it also sets the
     * loader (setLoader()): ntLoader() for NT, windows9xLoader() for 95 to
     * Me, Loader{} for null; after, the loader stays as it was. It's for
     * before the program runs; the version must outlive the process.
     */
    void setWindowsVersion(const WindowsVersion *version);
    /** The version setWindowsVersion() gave; null for the default's answers. */
    const WindowsVersion *windowsVersion() const { return _windowsVersion; }
    /**
     * Has the program told its machine has `profile`'s memory
     * (memory_profile.h, docs/common/x86/windows.md#memory-under-a-profile):
     * GlobalMemoryStatus and GlobalMemoryStatusEx report it, VirtualAlloc
     * and VirtualFree keep each page reserved or committed as VirtualQuery
     * then tells, the main thread's stack is as large as the EXE's header
     * asks and CreateThread's as its size does. Under a Windows version
     * of 2000 or later, or none, GlobalMemoryStatusEx is there once
     * imported. Null gives the default's answers, which the engine tests'
     * records rest on. It adds no function and takes no memory; it's for
     * before the program runs, the emulated memory sized by
     * memorySizeFor(), and the profile must outlive the process.
     */
    void setMemoryProfile(const MemoryProfile *profile);
    /** The profile setMemoryProfile() gave; null for the default's answers. */
    const MemoryProfile *memoryProfile() const { return _memoryProfile; }
    /**
     * Has `update` called each time setWindowsVersion() changes the
     * version, for a stand-in that keeps the version in the program's
     * memory (MSVCR71's `_osver`). It's kept by the process alone.
     */
    void followWindowsVersion(std::function<void()> update) { _windowsFollowers.push_back(std::move(update)); }
    /** The program's folder and file name, as setProgram() gave them. */
    ///@{
    const std::string &programFolder() const { return _programFolder; }
    const std::string &programName() const { return _exeName; }
    ///@}
    /** Where the command line is, as GetCommandLineA returns it. */
    uint32_t commandLineAddress() const { return _commandLine; }
    /** Replaces the command line setProgram made ("nfs3.exe -d3d"). */
    void setCommandLine(const std::string &line);

    /** The last error, for stand-ins added from outside (SetLastError). */
    ///@{
    void setLastError(uint32_t e) { _lastError = e; }
    uint32_t lastError() const { return _lastError; }
    ///@}

    // Handles.

    /**
     * Kernel objects by handle, for the stand-ins of drives and host threads
     * (below) and the engine's own (a serial port, say): a handle added,
     * its object as a T (null if it isn't one, or there's none), and the
     * handle closed (false if there was none).
     */
    ///@{
    uint32_t addHandle(std::shared_ptr<KernelObject> object);
    template<typename T>
    std::shared_ptr<T> object(uint32_t handle) const {
        auto it = _handles.find(handle);
        return it == _handles.end() ? nullptr : std::dynamic_pointer_cast<T>(it->second);
    }
    bool closeHandle(uint32_t handle);
    ///@}

    // Files.

    // Where the program's files are: a full Windows path ("C:\\GAME\\A.PAC")
    // as a path on this machine, or nothing if the program may not reach
    // it. `forWriting` asks for a file to be created or changed. Without
    // it (and without drives), the program finds no files.
    std::function<std::optional<std::filesystem::path>(const std::string &windowsPath, bool forWriting)> mapPath;
    /**
     * A path as the program gave it, made full: relative ones are taken from
     * the current folder (the program's own folder, until SetCurrentDirectory
     * or _chdir changes it).
     */
    std::string fullPath(const std::string &path) const;
    /** The same, a relative path taken from `folder`, a full one. */
    static std::string fullPathFrom(const std::string &folder, const std::string &path);
    /** The current folder, ending in a backslash; set, it is made full first. */
    ///@{
    std::string currentFolder() const { return _currentFolder; }
    void setCurrentFolder(const std::string &folder);
    ///@}
    // The drives the program sees: their letters, and the volume label of
    // the CD-ROM drive, if any ("LEGOATEN").
    std::string cdDrive = "D";
    std::string cdLabel;

    /**
     * Where a resource's data is in memory, and its bytes; 0 and 0 if it
     * isn't there. By the module's handle (0 the program's own), its type
     * and name, numbers or pointers to text; or by what FindResource gave.
     */
    ///@{
    std::pair<uint32_t, uint32_t> resource(uint32_t module, uint32_t type, uint32_t name) const;
    std::pair<uint32_t, uint32_t> resource(uint32_t handle) const;
    ///@}

    /**
     * An open file, for the stand-ins that work with files (KERNEL32's
     * handles and the C library's FILE).
     */
    struct OpenFile {
        std::FILE *file = nullptr;
        std::string windowsPath;
    };
    /**
     * Opens a file, through mapPath, for a handle; 0 if it can't be
     * (lastError set). `mode` as fopen's ("rb", "wb", "r+b", "ab").
     */
    uint32_t openFile(const std::string &windowsPath, const char *mode);
    /** The file open with that handle, or null. */
    OpenFile *file(uint32_t handle);
    /** Closes the file open with that handle; false if there's none. */
    bool closeFile(uint32_t handle);

    // The exit code the program ended itself with (exit, ExitProcess), if it
    // did; its run then ends with an error saying so.
    std::optional<uint32_t> exited;

    // Drives (win32_files.cpp).

    /**
     * Instead of mapPath, the program may see drives: each letter a folder
     * of this machine, names matched ignoring case. Files written go under
     * `writable` when it's set (the folder itself stays as it was), and are
     * read from there first. Types: 3 a fixed disk, 5 a CD-ROM. The first
     * drive added puts the stand-ins for files, folders and drives of their
     * own in place of those above, with handles (addHandle); and devices
     * (openSerialPort) and overlapped reads, which need host threads.
     */
    struct Drive {
        char letter = 'C';
        std::filesystem::path root;
        std::filesystem::path writable;
        uint32_t type = 3;
        std::string label;
        uint32_t serial = 0x12345678;
        /**
         * A disc image's files, if the drive is one: `root` is then its
         * folder(), each file read off the image as it's first opened.
         */
        std::shared_ptr<const DiscDrive> disc;
    };
    /**
     * Adds a drive, in place of any of its letter. With the first, mapPath
     * (if unset) finds files on the drives too.
     */
    void addDrive(Drive drive);
    /**
     * The host file a Windows path names on the drives: for reading, the
     * writable copy if there is one, else the drive's (empty if the drive
     * isn't there).
     */
    std::filesystem::path hostPath(const std::string &windowsPath, bool forWriting) const;
    // Exceptions (win32_exceptions.cpp).

    /** An exception as Windows describes one (EXCEPTION_RECORD). */
    struct Exception {
        uint32_t code = 0;
        uint32_t flags = 0; // 1: the program can't go on from it
        std::vector<uint32_t> parameters;
        // Where the record says it was, when that isn't the context's eip
        // (INT 3 and INT 2Dh's).
        std::optional<uint32_t> address;
    };
    /**
     * Raises an exception where the program is at `at`: its handlers are
     * asked, from the innermost, along the chain at FS:[0]. One that takes
     * it unwinds the stack to itself, so this doesn't return (Cpu::leaveTo).
     * @return True if a handler said to go on: the processor is then as the
     * handlers left it, eip included, which a native has to see to
     * (goOn()). False if none took it, with `why` saying what it was.
     */
    bool raiseException(const Exception &e, const Cpu::Context &at, std::string &why);
    /** From a native: raises an exception as from its caller, `popBytes` of arguments popped. */
    uint32_t raiseFromNative(const Exception &e, uint32_t popBytes);
    /**
     * Unwinds the stack to the handler frame at `frame` (0: all of it), as
     * RtlUnwind does: each handler before it is told, and taken off the
     * chain. `record` is the exception's in memory, 0 for none. General
     * registers are kept. Follow it with Cpu::leaveTo(frame).
     */
    void unwindTo(uint32_t frame, uint32_t record);
    /**
     * Has the program's own faults (memory out of bounds, division by zero,
     * undefined instructions, breakpoints) raised as exceptions too, for it
     * to handle, as on Windows. Without this they end the run: a fault may
     * be a mistake of Reluva's, which a handler would hide. An instruction
     * Reluva doesn't have counts as undefined.
     */
    void raiseFaults();
    // Each exception raised, whether or not it's handled: what it was, for
    // logs.
    std::function<void(const std::string &what)> exceptionRaised;
    /** What an exception was, for messages: a C++ one by its type, others by their code. */
    std::string describeException(const Exception &e) const;

    // Each file the program opens, and whether it was there.
    std::function<void(const std::string &windowsPath, bool found)> fileOpened;
    // A device the program opens by name: "COM1" to "COM9" (also as
    // "\\.\COM1"), its number given; null if there's none (the open fails
    // with ERROR_FILE_NOT_FOUND).
    std::function<std::shared_ptr<DeviceObject>(int port)> openSerialPort;

    // Host threads (win32_threads.cpp).

    /**
     * For a whole program whose threads wait on each other (events,
     * mutexes, the multimedia timer), instead of the turns below: each of
     * its threads runs on a host thread of its own, one at a time, and
     * they change over when one waits and every `slice` instructions
     * (Cpu::setSlice). useHostThreads() puts their stand-ins (threads,
     * waits, events, mutexes, critical sections, TLS, Sleep, timeSetEvent,
     * ExitProcess) in place of the others; run() then runs the program.
     */
    ///@{
    void useHostThreads();
    bool hostThreads() const { return _hostThreads; }
    ///@}
    /**
     * Runs an executable's start-up (its entry point, which never returns)
     * on the main thread until the program ends the process, with the
     * threads it starts: its exit code if it did, else why it stopped.
     */
    Error run(const Module &exe, uint32_t &exitCode);
    /** A thread of the program, on a host thread of its own. */
    struct Thread : KernelObject {
        uint32_t id = 0;
        uint32_t stackTop = 0;
        uint32_t stackSize = 0;
        uint32_t tib = 0;
        Cpu::Context context;
        std::function<uint32_t()> body; // runs on its host thread
        std::thread host;
        bool started = false;
        bool finished = false;
        // TerminateThread, ExitThread
        bool terminate = false;
        bool exitRequested = false;
        int suspendCount = 0;
        uint32_t exitCode = 259; // STILL_ACTIVE
        int priority = 0;
        // While waiting: what it waits for (nullptr: nothing), and until when
        // (ms; 0: no limit).
        std::function<bool()> waitFor;
        uint64_t waitUntil = 0;
        std::string name;
        uint64_t instructions = 0; // run on it, up to its last turn's end
        // Notified when its turn comes (one each, so a change of thread
        // wakes only the host thread whose turn it is).
        std::condition_variable turn;
        uint32_t lastError = 0; // its own while another runs (Loader::perThreadLastError)
        bool notifies = false;  // the modules are told of its start and end
    };
    /**
     * A thread running `body` (which calls into the emulated code), with a
     * stack and information block of its own; suspended if asked. Threads
     * that have finished give back their memory here.
     * @param name For logs.
     * @param notifies Whether the modules are told of its start and end
     *        (its TLS callbacks and DllMain, under a loader() that has
     *        them): for the program's threads, not those a stand-in runs.
     * @param stackSize Its stack's, in bytes; a multiple of 64 KB.
     * @return Null if there's no room for its stack and blocks.
     */
    std::shared_ptr<Thread> createThread(std::function<uint32_t()> body, bool suspended, std::string name,
                                         bool notifies = false, uint32_t stackSize = kThreadStackSize);
    /** Takes one from the thread's suspend count. */
    void resumeThread(Thread &t);
    /** The thread running, or null if none runs on a host thread. */
    Thread *currentThread() const { return _running; }
    /**
     * Each thread's state, a line each: its id, priority, whether it runs,
     * waits or is ready, the instructions run on it, and where it is. From
     * the running thread, between instructions.
     */
    std::string describeThreads() const;
    /**
     * From the running thread: waits until `ready` is true or `timeoutMs`
     * passes (0xffffffff: never), letting the others run.
     * @return False if it timed out, or if the process is ending (ending():
     *         the native function should then abort()).
     */
    bool wait(const std::function<bool()> &ready, uint32_t timeoutMs);
    /** From the running thread: lets the others run, if any can. */
    void yield();
    /**
     * From the running thread, after it may have woken another: switches
     * at once if one of higher priority can run, as Windows does.
     */
    void preempt();
    /** Milliseconds, as wait() counts them. */
    uint64_t now() const;
    /**
     * Whether the process is ending (or the running thread is being
     * terminated): native functions that waited should then abort().
     */
    bool ending() const;
    /**
     * From any thread: ends the process, as ExitProcess would; run() then
     * returns once every thread has unwound.
     */
    void requestExit() {
        _exiting = true;
        closeSuspension();
    }
    /**
     * Resets an event, then signals it as soon as `condition` holds (checked
     * whenever a thread waits on it), for overlapped I/O finishing.
     */
    void signalEventWhen(uint32_t handle, std::function<bool()> condition);
    // Instructions between thread changes.
    uint32_t slice = 20000;
    /**
     * Nonzero: the date (Unix time) the process starts at, for runs that
     * must be the same each time and on every system. Every file is dated
     * so, and the date moves on with milliseconds(), in UTC; else they are
     * the host's, in its time zone.
     */
    int64_t fixedDate = 0;
    /** A date for fixedDate: 1 November 1997, midnight UTC. */
    static constexpr int64_t kTestDate = 878342400;
    /** The date now, as Unix time: the host's, or fixedDate moved on. */
    int64_t date() const;
    /** A Unix time in the process's time zone: the host's, or UTC with fixedDate. */
    std::tm localTime(int64_t unixTime) const;
    /** Local time less UTC now, in seconds. */
    int64_t localOffset() const;
    /** When a host file was last written, as Unix time; fixedDate if set, 0 if it can't be read. */
    int64_t fileDate(const std::filesystem::path &file) const;
    // Called at each thread change, on the thread that ran (for checks by
    // the clock, such as memory written at a moment).
    std::function<void(Cpu &cpu)> onSlice;
    // Called when every thread waits, instead of sleeping a millisecond: for
    // a clock that isn't the real one (it should move that clock on).
    std::function<void()> idleTick;
    // Called with the bytes of a file read (ReadFile, or a view mapped), not
    // a device's: for a clock that isn't the real one, to add the time a
    // disk would have taken.
    std::function<void(uint32_t bytes)> fileRead;
    // Called when a thread of the program calls Sleep or SleepEx, before it
    // sleeps: for the host's own deliveries to a thread that polls so
    // (TAPI's callbacks, say).
    std::function<void(Cpu &cpu)> beforeSleep;
    // How often every thread waited at once, and for how long in all
    // (microseconds): time the processor stood idle.
    std::atomic<uint64_t> idleWaits{0};
    std::atomic<uint64_t> idleMicros{0};
    /**
     * From the running thread: the instructions run on `t` so far (its
     * turn now included; 0 for null), and on the multimedia timer's thread
     * (0 if there's none).
     */
    ///@{
    uint64_t instructionsOn(const Thread *t) const {
        return t ? t->instructions + (t == _running ? _cpu.executed() - _turnStart : 0) : 0;
    }
    uint64_t timerInstructions() const { return instructionsOn(_timerThread.get()); }
    ///@}

    // Threads that take turns.
    //
    // The program's other threads take turns with its main one: when the
    // main thread sleeps or looks for messages, each thread that's due runs
    // (Cpu::resume) until it sleeps itself or ends. A thread's Sleep is where
    // it gives way, so code shared between threads is never run by two at
    // once.

    /**
     * Starts a thread at `start` with `arg` (its first turn comes at the
     * main thread's next Sleep or look for messages).
     * @return Its handle.
     */
    uint32_t startThread(uint32_t start, uint32_t arg);
    /** Gives the threads that are due a turn each. Nothing while one runs. */
    void runThreads();
    /** Whether one of the threads startThread() started is running. */
    bool inThread() const { return _current >= 0; }
    /** For the running thread's natives: it sleeps for `ms` (giving way), or ends. */
    ///@{
    void threadSleep(uint32_t ms);
    void threadEnd();
    ///@}
    /** Threads started, and those still going. */
    ///@{
    size_t threadsStarted() const { return _turnThreads.size(); }
    size_t threadsRunning() const;
    ///@}

    // Windows and messages (USER32, GDI32).

    // The desktop the program sees.
    int screenWidth = 800;
    int screenHeight = 600;
    int screenBits = 16;
    // The modes EnumDisplaySettings lists, by bits, then width, then height:
    // the sizes every card of the time had, at each depth (provideXpCalls
    // adds the larger ones of XP's time).
    std::vector<DisplayMode> displayModes = {{640, 480, 8},  {800, 600, 8},  {1024, 768, 8},
                                             {640, 480, 16}, {800, 600, 16}, {1024, 768, 16},
                                             {640, 480, 32}, {800, 600, 32}, {1024, 768, 32}};
    /** A window the program made. */
    struct Window {
        std::string className;
        std::string title;
        // UTF-8, as a UTF-16 call gave it with characters code page 1252
        // lacks; it holds while `title` is still its 1252 form.
        std::string wideTitle;
        uint32_t proc = 0; // its window procedure
        uint32_t style = 0;
        uint32_t exStyle = 0;
        // The whole window, relative to its parent's client area for a child or to the screen otherwise.
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        bool visible = false;
        uint32_t classStyle = 0; // its class's (CS_DBLCLKS: it gets double clicks)
        uint32_t parent = 0;
        uint32_t instance = 0;
        uint32_t userData = 0;
        uint32_t controlId = 0;
        uint32_t checkState = 0;
        uint32_t thread = 0x104; // the thread that made it, which gets its messages
        // List and combo box state for dialogs answered by the host.
        std::vector<std::string> items; // a list box's or combo box's
        int selection = -1;             // which item is chosen, -1 none
    };
    /** The window with that handle, or null. */
    const Window *window(uint32_t handle) const;
    /** Whether the guest control has keyboard focus. */
    bool hasFocus(uint32_t handle) const { return handle != 0 && handle == _focusWindow; }
    /** A window's client area on the screen: left, top, width, height; nothing if there's no such window. */
    std::optional<std::array<int, 4>> clientArea(uint32_t handle) const;
    /** Moves and sizes a window (as SetWindowPos does). */
    void moveWindow(uint32_t handle, int x, int y, int width, int height);
    /** The first window the program made that's still there; 0 if none. */
    uint32_t mainWindow() const;
    /**
     * Queues a message as PostMessageA does (PostMessageW with `wide`): how
     * the engine passes input on.
     */
    void postMessage(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam, bool wide = false);
    /**
     * Calls a window's procedure as SendMessageA does (SendMessageW with
     * `wide`), its text and characters translated to the procedure's form;
     * 0 if there's no such window.
     */
    uint32_t sendMessage(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam, bool wide = false);
    /** Whether a window's procedure takes UTF-16 (IsWindowUnicode). */
    bool windowUnicode(uint32_t handle) const;
    /** A window's text in UTF-8, beyond code page 1252 where a UTF-16 call gave it so; empty for none. */
    std::string windowTitle(uint32_t handle) const;
    /**
     * Registers a window class as RegisterClassA would, its procedure at
     * `proc` (a native function, say), for the controls a DLL's stand-in
     * brings. False if there's one of that name already.
     */
    bool registerWindowClass(const std::string &name, uint32_t proc, uint32_t classStyle = 0);
    /**
     * Draws pixels (0x00rrggbb, rows top first) into a window's client area
     * at (x, y), cut to it, as a blit there would; windowDrawn is told.
     * False if the window has no client area.
     */
    bool drawIntoWindow(uint32_t window, int x, int y, int width, int height, const uint32_t *pixels);
    /** The window a device context of GetDC's or BeginPaint's draws in; 0 for any other. */
    static uint32_t windowOf(uint32_t dc) {
        return dc > kWindowDeviceContexts && dc <= kWindowDeviceContexts + 0xffff ? 0x10000 | (dc & 0xffff) : 0;
    }
    /** A character as TextOutA draws it in a device context's font: its cell, rows from the top. */
    struct Glyph {
        int width = 0;
        int height = 0;
        int descent = 0; // rows below the baseline
        std::vector<bool> set;
    };
    /** The one of a character. */
    Glyph glyph(uint32_t dc, uint32_t character);
    /** Whether a window paint or a queued repaint still needs to finish. */
    bool windowPaintPending() const;
    /**
     * Windows in UTF-16, before provideXpCalls(): a window's form is its
     * procedure's, and messages are turned between the forms
     * (docs/common/x86/windows.md#unicode-windows). Without it a UTF-16 call
     * is its narrow twin and a procedure sees narrow text.
     */
    void useUnicodeWindows() { _unicodeWindows = true; }
    // Schedule the first paint when the host draws the window through GDI.
    bool paintOnShow = false;
    /**
     * Whether a move of the pointer sends WM_SETCURSOR first, as Windows
     * does, for a program that picks its cursor there.
     */
    bool setCursorMessages = false;
    // Draws a standard window when its default procedure receives WM_PAINT.
    std::function<void(uint32_t)> paintStockWindow;
    // Reveals the area behind a window before it is hidden or destroyed.
    std::function<void(uint32_t)> revealBehindWindow;
    /** An entry in a popup menu presented by the host. */
    struct PopupMenuItem {
        std::string label;
        bool enabled;
        bool checked;
        bool separator;
    };
    // The selected entry's index, if the host presents a menu and the user chooses an item.
    std::function<std::optional<size_t>(const std::vector<PopupMenuItem> &, int, int, uint32_t)> selectPopupMenu;
    static constexpr int kComboFieldHeight = 20;
    static constexpr int kComboArrowWidth = 18;
    // The bounds are those of the closed field, in screen coordinates.
    std::function<std::optional<size_t>(const std::vector<std::string> &, const std::array<int, 4> &, size_t)>
        selectComboItem;
    // The mouse pointer, on the screen.
    int cursorX = 0;
    int cursorY = 0;
    /** Whether the program shows the mouse pointer (ShowCursor's count isn't below 0). */
    bool cursorShown() const { return _cursorShown >= 0; }
    /** The cursor SetCursor last set: 0 for none, else as LoadCursorA handed it out. */
    uint32_t cursor() const { return _cursor; }
    /** The cursor's resource number, as LoadCursorA was given it (IDC_ARROW is 32512); 0 for none. */
    static uint32_t cursorResource(uint32_t cursor);
    // Called when the program looks for a message and none is queued.
    std::function<void()> idle;
    // Input, as the engine passes it on.

    /**
     * The pointer moved to (x, y) on the screen (kept within ClipCursor's
     * rectangle): WM_MOUSEMOVE to the main window, in its client
     * coordinates, with the buttons held.
     */
    void mouseMoveTo(int x, int y);

    /** Whether the guest has set clipping bounds for the pointer. */
    bool cursorClipped() const { return _clip.has_value(); }
    /**
     * A mouse button (0 left, 1 right, 2 middle) pressed or released where
     * the pointer is; a second press soon after, near the first, is a
     * double click for a window whose class asks for them.
     */
    void mouseButton(int button, bool down);
    /** The wheel turned, in WHEEL_DELTA units (120 a notch; forward positive). */
    void mouseWheel(int delta);
    /** A key pressed or released: its virtual-key code and its scan code. */
    void key(uint32_t virtualKey, uint32_t scanCode, bool down);
    /** The same input as raw devices see it (DirectInput listens). */
    struct RawInput {
        /** What happened: the pointer moved, a button, the wheel, or a key. */
        enum class Kind { kMotion, kButton, kWheel, kKey } kind;
        // Motion: dx, dy; Button: button, down; Wheel: delta; Key: scan code
        // (0x100 for an extended key), down, and its virtual-key code
        int a = 0;
        int b = 0;
        int c = 0;
    };
    std::vector<std::function<void(const RawInput &)>> rawInput;

    // What MessageBoxA shows: by default, passed to `output`.
    std::function<void(const std::string &caption, const std::string &text)> messageBox;

    /** A dialog box the program has made, as the engine is told of it. */
    struct DialogShown {
        uint32_t window = 0;
        std::string caption;
        /** Its controls: identifier, class (Button, Edit, Static...) and text. */
        struct Control {
            uint32_t id = 0;
            std::string className;
            std::string text;
        };
        std::vector<Control> controls;
        /** The button Enter presses: the one marked default, else IDOK (1). */
        uint32_t defaultButton = 1;
        /** Made by DialogBoxParamA, which waits for its answer. */
        bool modal = false;
    };
    /**
     * Told of each dialog box made, once its procedure has set it up; for
     * a modal one, returns the button to press, 0 for its default. Unset,
     * the dialog is passed to `output` and the default pressed, as a
     * player pressing Enter would (docs/common/x86/windows.md).
     */
    std::function<uint32_t(const DialogShown &dialog)> dialogBox;

    // The registry (ADVAPI32).

    /**
     * Keys are full paths from a root ("HKEY_LOCAL_MACHINE\\Software\\..."),
     * matched ignoring case, as are values' names. Values set by the program
     * stay in memory; `registryWritten` tells the engine, to keep them if it
     * wants. Setting a value makes its key, and those above it; a string is
     * a REG_SZ with its NUL. A value read gives its type in `type`, if
     * asked, and is nothing if it isn't there.
     */
    ///@{
    void setRegistryValue(const std::string &key, const std::string &name, uint32_t type, std::vector<uint8_t> data);
    void setRegistryString(const std::string &key, const std::string &name, const std::string &text);
    std::optional<std::vector<uint8_t>> registryValue(const std::string &key, const std::string &name,
                                                      uint32_t *type = nullptr) const;
    ///@}
    std::function<void(const std::string &key, const std::string &name)> registryWritten;
    /**
     * Puts a .reg file's keys and values in the registry, and makes its
     * deletions: a key's takes all the keys under it
     * (docs/common/x86/reg-file.md). The engine isn't told of any.
     * @param asProgram Count them as the program's own, which keepRegistry() keeps.
     */
    void applyRegFile(const RegFile &file, bool asProgram = false);
    /**
     * Registers a COM server, as regsvr32 does: loads the DLL (a path in
     * the process, searched for as LoadLibraryA searches) and calls its
     * DllRegisterServer, which writes its classes into the registry.
     * CoCreateInstance finds them there once provideXpCalls() is on.
     * @return Why it couldn't, if it couldn't.
     */
    Error registerServer(const std::string &dll);
    /**
     * A TrueType font (a .ttf, or a collection's first) the program can
     * choose by its family name, as one installed on Windows, once
     * provideXpCalls() is on; AddFontResource adds the program's own.
     */
    Error addFont(std::vector<uint8_t> file);
    /** A program a program started (CreateProcess, WinExec, ShellExecute). */
    struct ProgramStart {
        std::string program;     // its full path in the process: "C:\\GAME\\GAME.EXE"
        std::string commandLine; // as it will see it
        std::string folder;      // its current folder, ending in a backslash
    };
    /**
     * Runs a program the program started, as the engine makes processes,
     * until it ends, giving its exit code. Null, the default: no other
     * program can be run, and CreateProcess, WinExec and ShellExecute say
     * the file isn't there. It's called on the program's thread when the
     * program waits for the one it started, or asks how it ended; the rest
     * are the engine's to run once the program ends (programsToRun).
     */
    std::function<Error(const ProgramStart &start, uint32_t &exitCode)> runProgram;
    /** The programs started and not run, in the order started, and not given again. */
    std::vector<ProgramStart> programsToRun();
    /**
     * Opens what ShellExecute was given that isn't a program (a web page, a
     * document); true if the engine did. Null: there's nothing to open it
     * with, as on a Windows without the application.
     */
    std::function<bool(const std::string &what)> openDocument;
    /**
     * The registry, its program's changes included, kept apart from the
     * process: for a program started from this one (setRegistry), which
     * shares the machine's registry, and for this one again after it.
     */
    struct RegistryState;
    std::shared_ptr<const RegistryState> registryState() const;
    void setRegistry(const RegistryState &state);
    /** A key and all under it, as a .reg file of `form`; no key if it isn't there. */
    RegFile registryFile(const std::string &key, RegFile::Form form = RegFile::Form::kRegedit4) const;
    /**
     * Keeps what the program writes in the registry between runs, in
     * `file` (a REGEDIT4 .reg file): read now, if it's there, as the
     * program's own, and written again each time the program changes a key
     * or a value. Only the program's changes go there: its keys and values,
     * and its deletions, not what the engine or the system's defaults put
     * (docs/common/x86/windows.md#the-registry-kept-between-runs). It's for
     * after setWindowsVersion() and the engine's own values, before the
     * program runs.
     * @return An error, keeping nothing, if the file is there but doesn't read.
     */
    Error keepRegistry(const std::filesystem::path &file);
    /**
     * The DirectX the PC has, as `HKLM\Software\Microsoft\DirectX`'s
     * Version gives it ("4.07.00.0700"), which is there only under a
     * Windows version. MediaLibraries gives it.
     */
    void setDirectXVersion(std::string version);

    // GDI's device contexts (win32_gdi.cpp).

    /**
     * A bitmap a device context draws into: pixels in the process's memory,
     * the top row's at `memory`, rows `pitch` bytes apart (negative for a
     * bitmap stored bottom up).
     */
    struct GdiBitmap {
        uint32_t memory = 0;
        int width = 0;
        int height = 0;
        int pitch = 0;
        int bits = 0;            // 8, 16, 24 or 32 per pixel; 1 and 4 too with useEraGdi()
        bool monochrome = false; // 1 bit whose colours are the context's text and background ones
        bool system = false;     // 8 bits that are slots of the display's palette
        /** A COLORREF (0x00bbggrr) as a pixel's value in the bitmap. */
        std::function<uint32_t(uint32_t colorRef)> pixelOf;
        /** A pixel's value as a COLORREF; without it, blits copy only between bitmaps of the same depth. */
        std::function<uint32_t(uint32_t pixel)> colorOf;
    };
    /**
     * A device context drawing into `bitmap`, as DirectDraw's surfaces hand
     * them out (GetDC), and its end.
     */
    ///@{
    uint32_t createDeviceContext(GdiBitmap bitmap);
    void deleteDeviceContext(uint32_t dc);
    ///@}
    /**
     * The PALETTEENTRYs last realized on a desktop of 8 bits, as animated
     * since; empty before.
     */
    const std::vector<uint32_t> &systemPalette() const { return _systemPalette; }
    /**
     * A program's drawing reaching a window through GDI: a blit (BitBlt,
     * StretchBlt, StretchDIBits) into a device context GetDC or BeginPaint
     * gave for it. The window's client area's pixels follow, 0x00rrggbb, a
     * row after another, top first; what a game windowed draws its frames
     * with.
     */
    std::function<void(uint32_t window, const uint32_t *pixels, int width, int height)> windowDrawn;
    /**
     * What the whole display shows, for a blit from the desktop's device
     * context (GetDC(0)), as a program takes a picture of the screen: its
     * pixels 0x00rrggbb, a row after another, top first, and its size. A
     * full-screen DirectDraw program's primary surface, say. Unset, or
     * false, the desktop reads as nothing.
     */
    std::function<bool(std::vector<uint32_t> &pixels, int &width, int &height)> desktopPixels;

    /**
     * GDI as games of Windows 3.1's time use it: lines and shapes, pens,
     * hatched and pattern brushes in every raster operation, bitmaps of 1
     * and 4 bits, clipping and origins for all drawing, saved contexts, and
     * on a desktop of 8 bits its shared palette. To be called before the
     * program runs; without it these calls aren't there, or do less, as
     * games made to run before it came rely on
     * (docs/common/x86/windows.md).
     */
    void useEraGdi();

    // COM (ole32).

    // Makes the object CoCreateInstance asks for (its class and interface as
    // "{xxxxxxxx-...}"), writing its address to `out`; returns the HRESULT.
    // Without it, no class is registered.
    std::function<uint32_t(const std::string &clsid, const std::string &iid, uint32_t out)> createComObject;
    // The COM interfaces stood in for: each one's name and IID (empty for
    // one never asked for by it), as ComHost::define adds them.
    std::vector<std::pair<std::string, std::string>> comInterfaces;

private:
    Cpu &_cpu;
    std::unique_ptr<Arena> _arena;
    std::vector<std::unique_ptr<Module>> _modules;
    // "dll!function" (lower-case dll) -> native address
    std::map<std::string, uint32_t> _provided;
    std::vector<std::string> _missing;
    std::map<std::string, Cpu::Native> _whenImported; // by key, as _provided
    uint32_t _stackTop = 0;
    uint32_t _tib = 0;
    uint32_t _peb = 0;
    struct TurnThread {
        uint32_t handle = 0;
        Cpu::Context context;
        uint32_t wakeAt = 0; // in milliseconds()
        bool finished = false;
        uint32_t lastError = 0; // as Thread's
        bool detached = false;  // its end told to the modules already
    };
    std::vector<TurnThread> _turnThreads;
    int _current = -1;          // the thread running (-1: the main one)
    uint32_t _threadReturn = 0; // where a thread's function returns to: a native that ends it
    std::string _exeName;
    bool _loadsExe = false;
    uint32_t _programArea = 0x400000;
    uint32_t _programAreaSize = 0xc00000;
    std::string _programFolder = "C:\\STVEF\\";
    uint32_t _commandLine = 0;
    uint32_t _environment = 0;
    uint32_t _environmentW = 0;
    uint32_t _lastError = 0;
    uint32_t _heapHandle = 0x7ffe0000; // HeapCreate's handles: never dereferenced
    uint32_t _exceptionFilter = 0;
    // AddVectoredExceptionHandler's, in the order they're asked: each its
    // handle (a block of the heap's) and its function.
    struct VectoredHandler {
        uint32_t handle = 0;
        uint32_t function = 0;
    };
    std::vector<VectoredHandler> _vectoredHandlers;
    // INT n as Windows answers it, for raiseFaults: false if not taken.
    bool softwareInterrupt(Cpu &c, uint32_t vector);
    uint32_t _searchGuard = 0; // win32_exceptions.cpp's natives, once there's been an exception
    uint32_t _unwindGuard = 0;
    uint64_t _startUs = 0;
    PauseClock _guestClock; // on _speed's time
    RateClock _speed;
    std::shared_ptr<PauseGate> _pauseGate = std::make_shared<PauseGate>();
    void addStandIns();
    // provideXpCalls' parts (win32_xp.cpp, win32_xp_user.cpp, win32_registry.cpp,
    // and for overlapped I/O and APCs win32_files.cpp and win32_threads.cpp).
    void addXpProcessCalls();
    void addXpOverlappedCalls();
    void addXpApcCalls();
    // And waitable timers, timer queues and fibers (win32_xp_threads.cpp),
    // completion ports (win32_files.cpp).
    void addXpTimerCalls();
    void addXpFiberCalls();
    void addXpActivationContextCalls();
    void addXpOleAutomationCalls();
    void addXpPictureCalls();
    void addXpComServerCalls();
    void addXpPortCalls();
    void addXpTextCalls();
    void addXpFileCalls();
    void addXpUserCalls();
    void addXpWideWindowCalls();
    void addXpWideTextCalls();
    // Keeps UTF-8 `text`, just given a window as its title, where code page 1252 lacks some of it.
    void keepWideTitle(uint32_t handle, const std::string &text);
    void addXpKeyboardCalls();
    void addXpDisplayCalls();
    void addXpRegistryCalls();
    void addXpLibraryCalls();
    // A stand-in, unless one is there already.
    void addMissing(const std::string &dll, const std::string &name, int args, std::function<uint32_t(Cpu &)> fn);
    // The same, taking an address only once a program imports it, by its
    // name or, if `ordinal` isn't 0, by that.
    void addWhenImported(const std::string &dll, const std::string &name, int args, std::function<uint32_t(Cpu &)> fn,
                         uint32_t ordinal = 0);
    // `name` as another name for the stand-in `as`, where that's there and `name` isn't.
    void addSame(const std::string &dll, const std::string &name, const std::string &as);
    // The UTF-16 twin (base + "W") of a call with narrow text (base + "A"),
    // where that's there. `shape` has a letter for each argument: 's' text
    // in, 'o' text out ('l' a list of strings), 'n' the room for it in
    // characters, '-' anything else. `whenImported`: as addWhenImported.
    void addWide(const std::string &dll, const std::string &base, const std::string &shape, bool whenImported = false);
    void askMessageSources() const;
    // Calls the program's function, or a stand-in by name (one given only
    // when imported takes its address then); a failure ends the run.
    uint32_t callGuest(uint32_t address, const std::vector<uint32_t> &args);
    uint32_t callStandIn(const std::string &dll, const std::string &name, const std::vector<uint32_t> &args);
    void addFileStandIns();
    void addSystemStandIns();
    void addResourceStandIns();
    // VERSION.dll's, taking no native address till a program imports them (win32_version.cpp).
    void addVersionStandIns();
    uint32_t findModuleResource(const Module &module, uint32_t type, uint32_t name) const;
    std::pair<uint32_t, uint32_t> resourceData(const Module &module, uint32_t handle) const;
    void addUserStandIns();
    void addRegistryStandIns();
    void addGdiStandIns();
    void addMidiStandIns();
    void addMmioStandIns();
    void addDialogStandIns();
    void addMappingLookups(const std::function<uint32_t(Cpu &)> &mapView);
    // A dialog box: its procedure (DLGPROC), and its end (EndDialog).
    struct Dialog {
        uint32_t proc = 0;
        uint32_t defaultButton = 1;
        bool ended = false;
        uint32_t result = 0;
        int baseX = 8; // pixels for 4 dialog units across, 8 down
        int baseY = 16;
    };
    std::map<uint32_t, Dialog> _dialogs;
    uint32_t _dialogProc = 0;  // the dialogs' window procedure: DefDlgProc's work
    uint32_t _controlProc = 0; // the controls': buttons, edits, lists
    // A module's resource of a type and a name (a string) or id (below
    // 0x10000): its address, and its size in `size`; 0 if there's none.
    // Makes a dialog from its template (DLGTEMPLATE or DLGTEMPLATEEX in
    // memory) and runs its WM_INITDIALOG; the window, 0 if it can't.
    uint32_t makeDialog(uint32_t dialogTemplate, uint32_t parent, uint32_t proc, uint32_t param);
    // Tells dialogBox (or `output`) of a dialog: the button it answers.
    uint32_t showDialog(uint32_t dialog, bool modal);
    struct DeviceContext {
        std::optional<GdiBitmap> target; // none: a window's, drawn nowhere
        uint32_t font = 0;
        uint32_t textColor = 0;
        uint32_t backColor = 0xffffff;
        uint32_t backMode = 2;    // OPAQUE
        bool memory = false;      // CreateCompatibleDC's, which takes bitmaps
        uint32_t bitmap = 0;      // the bitmap selected into a memory one; 0: its first
        uint32_t palette = 0;     // SelectPalette's; 0: the default
        uint32_t stretchMode = 1; // BLACKONWHITE
        uint32_t brush = 0;       // SelectObject's; 0: the white stock brush
        uint32_t textAlign = 0;   // SetTextAlign's TA_ flags
        int originX = 0;          // SetWindowOrgEx's: the logical point at the bitmap's top left
        int originY = 0;
        // SelectClipRgn's rectangle, in the bitmap's pixels: left, top, right, bottom; none: all of it.
        std::optional<std::array<int, 4>> clip;
        // What only useEraGdi()'s calls set.
        uint32_t pen = 0; // SelectObject's; 0: the black stock pen
        int penX = 0;     // MoveToEx's and LineTo's
        int penY = 0;
        uint32_t rop2 = 13;   // R2_COPYPEN
        bool winding = false; // SetPolyFillMode's
        int brushX = 0;       // SetBrushOrgEx's, in the bitmap's pixels
        int brushY = 0;
        int viewportX = 0; // SetViewportOrgEx's
        int viewportY = 0;
        bool palettesBehind = false; // SelectPalette's last argument
    };
    // CreateCompatibleBitmap's and CreateDIBSection's.
    struct GdiBitmapObject {
        GdiBitmap bitmap;
        uint32_t block = 0; // its pixels' memory, freed with it
        // One of up to 8 bits' colours (COLORREFs), shared with its pixelOf and colorOf.
        std::shared_ptr<std::vector<uint32_t>> colors;
        bool dibSection = false;
    };
    // CreateSolidBrush's and CreatePen's, as handles (addHandle).
    struct SolidBrush : KernelObject {
        explicit SolidBrush(uint32_t rgb) : color(rgb) {}
        uint32_t color;
        uint32_t style = 0; // LOGBRUSH's: BS_SOLID, or a PatternBrush's
    };
    struct PatternBrush; // win32_gdi_era.h
    // CreatePatternBrush's and CreateDIBPatternBrushPt's without
    // useEraGdi(): a bitmap's top left corner, up to 8 by 8, or 0.
    uint32_t patternBrush(const GdiBitmap &from);
    struct Pen : KernelObject {
        Pen(uint32_t penStyle, uint32_t penWidth, uint32_t rgb) : style(penStyle), width(penWidth), color(rgb) {}
        uint32_t style;
        uint32_t width;
        uint32_t color;
    };
    // Whether a handle is a brush: a solid one, a pattern's or a stock one.
    bool isBrush(uint32_t handle) const;
    // The COLORREF a brush paints with: a solid brush's or a stock one's,
    // or, where `systemColors`, a system colour's index + 1 (FillRect's);
    // none for the null brush, a pattern's or what isn't a brush.
    std::optional<uint32_t> brushColor(uint32_t brush, bool systemColors) const;
    // Fills a rectangle of a device context's bitmap (left, top, right,
    // bottom, in logical units) with a pattern, repeated from the corner of
    // the bitmap, or else a COLORREF, or inverts it (neither), within its
    // clipping rectangle; then tells windowDrawn.
    bool fillRect(Cpu &c, uint32_t dc, int left, int top, int right, int bottom, std::optional<uint32_t> color,
                  const PatternBrush *pattern = nullptr);
    // useEraGdi()'s state and drawing (win32_gdi_era.h); null without it.
    struct EraGdi;
    std::shared_ptr<EraGdi> _era;
    // CreateRectRgn's rectangles: left, top, right, bottom.
    std::map<uint32_t, std::array<int, 4>> _regions;
    struct GdiFont {
        int height = 16;   // its cell's, in pixels
        int requested = 0; // LOGFONT's height: negative the em's, positive the cell's, 0 the usual
        int weight = 400;
        uint8_t quality = 0; // LOGFONT's: 4 and 5 smooth a TrueType font's edges
        std::string face;
    };
    // TrueType text (win32_xp_fonts.cpp): null until provideXpCalls().
    struct TrueTypeFonts;
    std::shared_ptr<TrueTypeFonts> _trueType;
    // Text in a device context's font, by its width, its cell's height and
    // its baseline from the top.
    struct TextSize {
        int width = 0;
        int height = 0;
        int ascent = 0;
    };
    // `text` in code page 1252, or UTF-8 if `utf8`: the TrueType fonts
    // draw it all, the bitmap one what 1252 has.
    TextSize textSize(const DeviceContext &dc, std::string_view text, bool utf8 = false);
    // The text white on clear, its coverage in alpha; true if its edges
    // are to be smoothed, false if a pixel is ink or not.
    bool textPicture(const DeviceContext &dc, std::string_view text, Surface &out, bool utf8 = false);
    // TextOut's text at (x, y), within `clip` (left, top, right, bottom).
    void drawGdiText(Cpu &c, DeviceContext &dc, int x0, int y0, const std::string &text, bool utf8,
                     std::array<int, 4> clip);
    // ExtTextOut(dc, x, y, options, RECT*, ...) with its text given.
    uint32_t extTextOut(Cpu &c, const std::string &text, bool utf8);
    // TEXTMETRICA for a TrueType font; false for the bitmap one.
    bool trueTypeMetrics(Cpu &c, const DeviceContext &dc, uint32_t out);
    // The TrueType font a context's font is drawn in, and its size as
    // ttf::Font counts it; null for the bitmap one.
    ttf::Font *trueTypeFace(const DeviceContext &dc, float &pixels);
    void addXpFontCalls();
    void addXpProgramCalls();
    // Raw input (win32_xp_rawinput.cpp): what's registered, and the input
    // the program hasn't taken.
    struct RawInputs;
    std::shared_ptr<RawInputs> _rawInputs;
    // RIDEV_NOLEGACY: the device's window messages aren't sent.
    bool _noLegacyMouse = false;
    bool _noLegacyKeys = false;
    void addXpRawInputCalls();
    // Programs started (win32_programs.cpp).
    struct ChildProcess;
    std::vector<std::shared_ptr<ChildProcess>> _children;
    // The program a command line names, as CreateProcess finds it; none if
    // it isn't there.
    std::optional<ProgramStart> findProgram(const std::string &application, const std::string &commandLine,
                                            const std::string &folder) const;
    // Starts it: its process's handle, and its thread's in `thread`.
    uint32_t startProgram(ProgramStart start, uint32_t &thread);
    // A started program's, for a handle of its process or thread; null for any other.
    std::shared_ptr<ChildProcess> child(uint32_t handle) const;
    // Runs it now, if it hasn't run: the program waits for it.
    void finishChild(ChildProcess &p);
    // The stand-ins' bodies: CreateProcessA or W; WinExec's result; a
    // started program's exit code, run first (`known`: the handle is
    // one's); TerminateProcess on one, which then never runs; a wait for
    // one, run first (false: not one's handle).
    uint32_t createProcess(Cpu &c, bool wide);
    uint32_t winExec(const std::string &commandLine);
    uint32_t childExitCode(uint32_t handle, bool &known);
    bool endChild(uint32_t handle, uint32_t exitCode);
    bool waitForChild(uint32_t handle);
    std::map<uint32_t, DeviceContext> _deviceContexts;
    std::map<uint32_t, GdiFont> _fonts;
    std::map<uint32_t, GdiBitmapObject> _bitmaps;
    // CreatePalette's PALETTEENTRYs: red in the low byte, the flags in the high.
    std::map<uint32_t, std::vector<uint32_t>> _palettes;
    std::vector<uint32_t> _systemPalette; // systemPalette()'s
    uint32_t _realizedPalette = 0;        // the palette it's from
    // A bitmap of 1, 4, 8, 16, 24 or 32 bits: in `memory`, or in a block of its own.
    GdiBitmapObject makeBitmap(int width, int height, int bits, bool bottomUp, std::array<uint32_t, 3> masks,
                               std::vector<uint32_t> colors, uint32_t memory = 0);
    uint32_t _nextGdiObject = 0x48000;
    // A device context, made as it's first used; a window's (GetDC's)
    // draws into its client area's surface.
    DeviceContext &deviceContext(uint32_t dc);
    // GetDC's and BeginPaint's device contexts: this and the window's low
    // 16 bits.
    static constexpr uint32_t kWindowDeviceContexts = 0x30000;
    // The windows' surfaces, 32 bits a pixel, each its client area's size.
    std::map<uint32_t, GdiBitmapObject> _windowSurfaces;
    GdiBitmapObject _desktopSurface; // desktopPixels' last picture, to blit from
    // After a blit into `dc`: windowDrawn told, if it's a window's.
    void drawnOn(uint32_t dc);
    struct WindowClass {
        std::array<uint32_t, 10> fields{};
    };
    std::map<std::string, WindowClass> _classes; // by lower-case name
    uint32_t pointerWindow() const;
    void movePointerTo(int x, int y, bool physical);
    uint32_t _captureWindow = 0;
    uint32_t _focusWindow = 0;
    uint32_t _buttons = 0;                   // MK_ flags held
    std::array<uint8_t, 256> _keysDown{};    // by virtual key
    std::optional<std::array<int, 4>> _clip; // ClipCursor's: left, top, right, bottom
    uint32_t _lastClickTime = 0;
    int _lastClickButton = -1;
    int _lastClickX = 0;
    int _lastClickY = 0;
    void notify(const RawInput &r) {
        for (const auto &f : rawInput)
            f(r);
    }
    std::map<uint32_t, Window> _windows;
    uint32_t _nextWindow = 0x10010;
    struct Message {
        uint32_t window;
        uint32_t message;
        uint32_t wParam;
        uint32_t lParam;
        uint32_t thread;   // whose queue it's in: its window's thread, or the one it was posted to
        bool seen = false; // looked at by a GetMessage or PeekMessage since it came
        bool wide = false; // posted by PostMessageW: a character's in UTF-16
    };
    // Every thread's queue, each message marked with its thread's.
    std::vector<Message> _messages;
    // The running thread's id: the main thread's (0x104) when none runs on a host thread.
    uint32_t runningThreadId() const { return _running ? _running->id : 0x104u; }
    // Whether the running thread (or the one named: a wait's condition is
    // also checked while another runs) has a message queued.
    bool messageQueued() const { return messageQueued(runningThreadId()); }
    bool messageQueued(uint32_t thread) const;
    // Whether a thread has a message of a kind in the wake mask (QS_* bits)
    // that no GetMessage or PeekMessage has seen yet.
    bool newMessageQueued(uint32_t thread, uint32_t wakeMask) const;
    // A message one thread sent to a window of another's, waiting for that
    // thread to take it in a GetMessage, PeekMessage or WaitMessage.
    struct SentMessage {
        uint32_t window;
        uint32_t message;
        uint32_t wParam;
        uint32_t lParam;
        uint32_t thread; // the window's
        uint32_t result = 0;
        bool done = false;
        bool wide = false; // by SendMessageW
    };
    std::vector<std::shared_ptr<SentMessage>> _sent;
    // SendMessageA from the program: on the window's own thread, the sender
    // waiting, when that's another thread that's still running.
    uint32_t sendAcrossThreads(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam, bool wide = false);
    // Window procedures given in the UTF-16 form: a W class's, SetWindowLongW's,
    // DefWindowProcW's. A window's form is its procedure's, as Windows has it.
    std::set<uint32_t> _wideProcedures;
    bool _unicodeWindows = false;
    // GetMessage's and PeekMessage's (block), for a reader of either form.
    std::function<uint32_t(Cpu &, bool block, bool wide)> _receiveMessage;
    // Calls a window procedure for a sender of the form `wide`, the message's
    // text and characters turned to the procedure's (win32_wide_windows.cpp).
    Error callProcedure(uint32_t procedure, uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam,
                        bool wide, uint32_t &result);
    // A character message's wParam, given in the other form, in the form
    // `wide`; any other message's as it is.
    static uint32_t characterIn(uint32_t message, uint32_t wParam, bool wide);
    // Whether a message sent from another thread waits for this one.
    bool sentMessageWaiting(uint32_t thread) const;
    // Runs the window procedures of the messages sent to the running thread.
    void takeSentMessages();
    void postThreadMessage(uint32_t thread, uint32_t message, uint32_t wParam, uint32_t lParam) {
        _messages.push_back({0, message, wParam, lParam, thread});
    }
    bool _paintingWindow = false;
    int _cursorShown = 0;
    uint32_t _cursor = 0x20000 + 32512; // IDC_ARROW as LoadCursorA hands it out: the desktop's to start with
    struct RegistryKey {
        std::string path; // as first given
        std::vector<std::pair<std::string, std::pair<uint32_t, std::vector<uint8_t>>>> values;
    };
    std::map<std::string, RegistryKey> _registry; // by lower-case path
    std::map<uint32_t, std::string> _openKeys;    // handle -> lower-case path
    uint32_t _nextKey = 0x3000;
    // What the program changed in the registry, for keepRegistry: by
    // lower-case path (and name), the path (and name) as it gave them.
    using ValueKey = std::pair<std::string, std::string>;
    std::map<std::string, std::string> _programKeys;
    std::map<ValueKey, ValueKey> _programValues;
    std::map<std::string, std::string> _programDeletedKeys;
    std::map<ValueKey, ValueKey> _programDeletedValues;
    std::filesystem::path _keptRegistry; // empty: not kept
    void programMadeKey(const std::string &path);
    void programWroteValue(const std::string &path, const std::string &name);
    void programDeletedKey(const std::string &path);
    void programDeletedValue(const std::string &path, const std::string &name);
    void saveKeptRegistry() const;
    // Deletes a key and all under it.
    void eraseRegistryKey(const std::string &path);
    // The system's defaults under _windowsVersion (win32_profile.cpp): the
    // registry's values put there, and the keys they made, to be taken
    // back when the version changes.
    struct RegistryDefault {
        std::string key;
        std::string name;
        uint32_t type = 0;
        std::vector<uint8_t> data;
    };
    std::vector<RegistryDefault> _installedDefaults;
    std::vector<std::string> _defaultKeys; // lower-case paths
    std::string _directXVersion;
    std::vector<RegistryDefault> systemDefaults() const;
    void installSystemDefaults();
    void removeSystemDefaults();
    // The shell's folder for a CSIDL under _windowsVersion; empty for one it hasn't.
    std::string versionFolder(uint32_t csidl) const;
    // The environment under _windowsVersion: its variables, sorted as
    // Windows keeps them, made at their first use, so that they follow a
    // processor profile given after the version.
    std::vector<std::pair<std::string, std::string>> _variables;
    bool _variablesMade = false;
    std::set<uint32_t> _environmentBlocks; // GetEnvironmentStrings' under a version, till freed
    std::vector<std::pair<std::string, std::string>> &variables();
    std::optional<std::string> variable(const std::string &name);
    void setVariable(const std::string &name, const std::optional<std::string> &value);
    std::string expandVariables(const std::string &text);
    uint32_t environmentBlock(bool wide);
    void addEnvironmentCalls();
    uint32_t _nextEvent = 0;
    uint64_t _slept = 0;
    // RDTSC's last reading, and the instructions then
    uint64_t _timeStampAt = 0;
    uint64_t _timeStampExecuted = 0;
    uint32_t _cpuMhz = 1000; // timeStampFromClock's, read at each RDTSC
    const WindowsVersion *_windowsVersion = nullptr;
    std::vector<std::function<void()>> _windowsFollowers; // followWindowsVersion's
    // GetVersionEx's OSVERSIONINFO(EX), in either form, under _windowsVersion.
    uint32_t versionInfo(Cpu &c, uint32_t info, bool wide);
    struct Event {
        bool manualReset = false;
        bool set = false;
        bool tracked = false;
    };
    std::map<uint32_t, Event> _events;
    std::vector<std::function<void()>> _eventSources;   // addEventSource's
    std::vector<std::function<void()>> _messageSources; // addMessageSource's
    void setDueEvents() const {
        for (const auto &source : _eventSources)
            source();
    }
    std::string _currentFolder = "C:\\";
    std::map<uint32_t, OpenFile> _files;
    uint32_t _nextFile = 0x2000;
    struct Mapping {
        uint32_t file = 0; // a file handle, or 0 for memory
        uint32_t size = 0;
    };
    std::map<uint32_t, Mapping> _mappings;
    struct Search {
        std::vector<std::filesystem::directory_entry> entries;
        size_t next = 0;
    };
    std::map<uint32_t, Search> _searches;
    uint32_t bind(const std::string &dll, const std::string &function, uint32_t ordinal);
    // dll's export (`function`, or `ordinal` if that's empty), as an import
    // binds to it: what's provided, a loaded module's export (through its
    // forwarder under fullLookup), or what's provided when imported, given
    // its address now; none if there's none. `chain` holds the exports
    // followed to here, so a cycle of forwarders ends.
    std::optional<uint32_t> resolveExport(const std::string &dll, const std::string &function, uint32_t ordinal,
                                          std::vector<std::string> &chain);
    // A forwarder's target, "DLL.Function" or "DLL.#12", resolved.
    std::optional<uint32_t> forwarded(const std::string &forwarder, std::vector<std::string> &chain);
    // GetProcAddress's answer under fullLookup; `name` is a string's address, or an ordinal below 0x10000.
    uint32_t procAddress(uint32_t handle, uint32_t name);
    std::set<uint32_t> _stubs; // the missing imports' natives, which GetProcAddress doesn't give under fullLookup
    uint32_t moduleHandle(const std::string &name) const;
    // A DLL from the program's files, loaded and started (LoadLibraryA's).
    const Module *loadFromDisk(const std::string &name);
    // A file's bytes by its Windows path, through mapPath; false if there's none.
    bool readGuestFile(const std::string &path, std::vector<uint8_t> &bytes) const;
    mutable std::vector<std::string> _standInDlls; // lower-case names, by handle
    std::map<uint32_t, uint32_t> _virtualBlocks;   // VirtualAlloc's: start -> size

    // Memory under a profile (win32_memory.cpp).
    const MemoryProfile *_memoryProfile = nullptr;
    // A reservation VirtualAlloc made: the protection it was asked for, and
    // each page's, 0 for a page reserved and not committed.
    struct Reservation {
        uint32_t size = 0;
        uint32_t protect = 0;
        std::vector<uint32_t> pages;
    };
    std::map<uint32_t, Reservation> _reservations; // by start
    uint32_t _reservedPages = 0;                   // the reservations' pages not committed, in all
    bool _offersMemoryStatusEx = false;            // GlobalMemoryStatusEx is given when imported
    // The 64-bit counts GlobalMemoryStatusEx gives; GlobalMemoryStatus's from them.
    struct MemoryStatus {
        uint32_t load = 0;
        uint64_t totalPhys = 0;
        uint64_t availPhys = 0;
        uint64_t totalPageFile = 0;
        uint64_t availPageFile = 0;
        uint64_t totalVirtual = 0;
        uint64_t availVirtual = 0;
    };
    MemoryStatus memoryStatus() const;
    void writeMemoryStatus(Cpu &c, uint32_t status) const;
    uint32_t memoryStatusEx(Cpu &c);
    void offerMemoryCalls();
    uint32_t reserveOrCommit(Cpu &c);
    uint32_t decommitOrRelease(Cpu &c);
    uint32_t queryRegion(Cpu &c, uint32_t address, uint32_t info, uint32_t size);
    // The top of the address space a program reaches, one past its last byte.
    uint32_t addressSpaceEnd() const;
    // CreateThread's stack, for its size and flags, under a profile.
    uint32_t threadStackSize(uint32_t asked, uint32_t flags) const;
    // The main thread's stack, made as large as `exe`'s header asks, under a profile.
    void sizeMainStack(const Module &exe);
    const Module *exeModule() const;
    void stdcall(const char *dll, const char *name, int args, std::function<uint32_t(Cpu &)> fn);
    // The executable's base: the first module loaded that isn't a DLL.
    uint32_t exeBase() const;

    // Handles (addHandle): from 0x10000000, apart from the files' and keys'.
    std::map<uint32_t, std::shared_ptr<KernelObject>> _handles;
    uint32_t _nextHandle = 0x10000000;

    // Drives (win32_files.cpp).
    std::vector<Drive> _drives;
    void addDriveStandIns();
    // A Windows path made full ("C:\\NFS3\\GameData"): "." and ".."
    // resolved, a drive's own current folder for "D:name".
    std::string drivePath(const std::string &windowsPath) const;
    std::string driveCurrent() const; // the current folder, without its last backslash
    // Overlapped device reads left pending, by OVERLAPPED address.
    struct PendingRead {
        uint32_t handle = 0;
        uint32_t buffer = 0;
        uint32_t size = 0;
        uint32_t routine = 0; // ReadFileEx's completion routine, queued to `thread` once read
        uint32_t thread = 0;
    };
    std::map<uint32_t, PendingRead> _pendingReads;
    // Files read and written at the OVERLAPPED's offset (addXpOverlappedCalls).
    bool _overlappedFiles = false;
    bool _comServers = false; // CoCreateInstance looks in the registry for a class's DLL
    // A class's factory from the DLL the registry names for it (win32_xp_com.cpp).
    uint32_t serverClassObject(Cpu &c, uint32_t clsid, uint32_t iid, uint32_t out);
    // Whether thread `id` has a ReadFileEx whose device has bytes now.
    bool readFinishable(uint32_t id);
    // Finishes the running thread's ReadFileEx calls that can be, queuing their routines.
    void finishReads();

    // Asynchronous procedure calls, queued for each thread by its id, run
    // in its alertable waits (win32_threads.cpp).
    struct Apc {
        uint32_t routine = 0;
        std::vector<uint32_t> args; // stdcall
    };
    std::map<uint32_t, std::deque<Apc>> _apcs;
    void queueApc(uint32_t thread, uint32_t routine, std::vector<uint32_t> args);
    enum class Woken { kReady, kTimedOut, kApc };
    // wait(), but for an alertable wait also ended by an APC for the thread,
    // which it then runs with any queued since. `ready` comes first.
    Woken waitAlertable(const std::function<bool()> &ready, uint32_t timeoutMs, bool alertable);
    // Runs the running thread's APCs, in the order queued; how many.
    int runApcs();
    // WaitForSingleObject(Ex) and MsgWaitForMultipleObjects(Ex)'s waits,
    // for the XP-era calls built on them.
    std::function<uint32_t(Cpu &, uint32_t handle, uint32_t timeout, bool alertable)> _waitOne;
    std::function<uint32_t(Cpu &, uint32_t count, uint32_t handles, bool all, uint32_t timeout, uint32_t wakeMask,
                           bool alertable)>
        _messageWait;

    // CreateWaitableTimer's, signalled by the waits once due.
    struct WaitableTimer : KernelObject {
        bool manualReset = false;
        bool signaled = false;
        bool active = false; // set and not yet due, or periodic
        uint64_t due = 0;    // in now()'s milliseconds
        uint32_t period = 0; // ms; 0: once
        uint32_t routine = 0;
        uint32_t argument = 0;
        uint32_t thread = 0; // SetWaitableTimer's caller, which runs the routine
    };
    std::vector<std::weak_ptr<WaitableTimer>> _waitableTimers;
    // Signals the waitable timers due, queuing their routines. It runs
    // in the scheduler too, so calls nothing of the program's.
    void refreshTimers();
    // The system time as a FILETIME (100 ns since 1601), as GetSystemTime has it.
    uint64_t fileTimeNow() const;
    // A timer queue's timers, by the handle CreateTimerQueueTimer gave.
    struct QueueTimer {
        uint32_t queue = 0; // 0: the process's own
        uint32_t callback = 0;
        uint32_t parameter = 0;
        uint64_t due = 0;
        uint32_t period = 0;
    };
    std::map<uint32_t, QueueTimer> _queueTimers;
    uint32_t _nextQueueTimer = 0x5000;
    std::shared_ptr<Thread> _queueThread;
    uint32_t _queueRunning = 0; // the timer whose callback runs
    uint32_t _queueChanges = 0; // counted, to wake the timer queue's thread
    uint32_t runQueueTimers();

    // The completion port a handle's overlapped I/O posts to, with its key.
    struct PortLink {
        uint32_t port = 0;
        uint32_t key = 0;
    };
    std::map<uint32_t, PortLink> _ports;
    // An overlapped read or write of `handle` done: a packet to its port,
    // unless the event's low bit says not.
    void postCompletion(uint32_t handle, uint32_t overlapped);

    // Host threads (win32_threads.cpp).
    bool _hostThreads = false;
    bool setHostEvent(uint32_t handle); // an event of theirs (setEvent)
    void addThreadStandIns();
    // Hands the processor to the next thread that can run (or keeps it).
    bool schedule(std::unique_lock<std::mutex> &lock);
    void runThread(std::shared_ptr<Thread> t);
    void exitAll(std::unique_lock<std::mutex> &lock);
    uint32_t allocTib(uint32_t stackTop, uint32_t stackBottom, uint32_t id);
    std::vector<std::shared_ptr<Thread>> _threads;
    Thread *_running = nullptr;
    std::mutex _mutex;
    std::atomic<bool> _exiting{false}; // set from other threads too (requestExit)
    uint32_t _exitCode = 0;
    std::string _failure; // a thread's fault, which ends the process
    struct Timer {
        uint32_t delay = 0;
        uint32_t callback = 0;
        uint32_t user = 0;
        bool periodic = false;
        uint64_t due = 0;
    };
    std::map<uint32_t, Timer> _timers; // by timeSetEvent's id
    uint32_t _nextTimer = 1;
    std::shared_ptr<Thread> _timerThread;
    uint64_t _turnStart = 0; // instructions run when the running thread's turn began
    uint32_t runTimers();
    uint32_t _nextThreadId = 0x104;
    std::vector<bool> _tlsUsed = std::vector<bool>(64);

    // The loader (win32_tls.cpp).
    Loader _loader;
    struct TlsModule {
        const Module *module = nullptr;
        uint32_t start = 0; // the template, relocated
        uint32_t size = 0;
        uint32_t zeroFill = 0;
        uint32_t alignment = 16;
    };
    std::vector<TlsModule> _tlsModules; // by TLS index, in load order
    struct ThreadTls {
        uint32_t array = 0;           // TEB+0x2C's, a block for each TLS index
        std::vector<uint32_t> blocks; // by TLS index
        uint32_t expansion = 0;       // TEB+0xF94's, TlsAlloc's slots from 64
    };
    std::map<uint32_t, ThreadTls> _threadTls; // by thread block
    // Those told of threads' starts and ends, in the order they were
    // started: the DLLs attached, then the EXE, whose entry point isn't a DllMain.
    struct Attached {
        const Module *module = nullptr;
        bool dllMain = false;
    };
    std::vector<Attached> _attached;
    std::set<uint32_t> _threadCallsOff; // DisableThreadLibraryCalls' modules
    uint32_t _loaderOwner = 0;          // the host thread in a module's start-up or end, by id
    int _loaderDepth = 0;
    uint32_t _threadStarts = 0; // the native a turn thread starts at, to tell the modules
    // load() and attach(), `dynamic` for a DLL LoadLibraryA loads.
    Error loadModule(const std::string &name, const std::vector<uint8_t> &file, const Module *&out, bool dynamic,
                     const std::string &folder = {});
    Error attachModule(const Module &m, bool dynamic);
    // The EXE's TLS callbacks for the process's start, before its entry point.
    Error processStarts(const Module &exe);
    // A module's TLS index and each thread's block of it, as it's loaded.
    Error setUpTls(const Module &m, bool dynamic);
    // The blocks of every TLS module for a thread that hasn't them; false
    // if there's no room.
    bool giveTlsBlocks(uint32_t tib);
    void freeTls(uint32_t tib);
    // What a thread's block holds at 0x2C under the loader.
    uint32_t tlsPointer(uint32_t tib) const;
    // The address of a thread's slot for a TlsAlloc index; 0 if it has none
    // (an expansion slot not made yet, unless `make`).
    uint32_t tlsSlot(uint32_t tib, uint32_t index, bool make);
    // The live threads' blocks: the main thread's first.
    std::vector<uint32_t> threadBlocks() const;
    // A module's TLS callbacks, in the list's order, as the list is when each is called.
    Error tlsCallbacks(const Module &m, uint32_t reason);
    void noteAttached(const Module &m, bool dllMain);
    // The running thread's start (2) or end (3), told to the modules
    // attached; fails if the process is ending or the thread was ended.
    Error notifyThread(uint32_t reason);
    // The same for a thread that takes turns: a Sleep in a notification
    // returns at once, as a call can't stop part way (threadSleep).
    Error notifyTurnThread(uint32_t reason);
    int _turnNotifying = 0; // notifyTurnThread()s running
    // One host thread at a time in the modules' start-ups and ends, as
    // Windows serializes them; false if the process is ending.
    bool enterLoader();
    void leaveLoader();
    // The loader held, from a successful enterLoader() till it's gone,
    // however the calls in between end: a fault a nested call passes on,
    // or an unwind past them to a handler of the program's (RtlUnwind).
    struct LoaderHeld {
        Win32Process &process;
        explicit LoaderHeld(Win32Process &p) : process(p) {}
        ~LoaderHeld() { process.leaveLoader(); }
        LoaderHeld(const LoaderHeld &) = delete;
        LoaderHeld &operator=(const LoaderHeld &) = delete;
    };
};

} // namespace reluva::x86
