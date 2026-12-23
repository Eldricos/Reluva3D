// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/pause_clock.h"
#include "emulation/x86/pause_gate.h"

#include "common/pe.h"
#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "graphics/cursor_file.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace reluva::x86 {

class Gdi;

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

private:
    friend class Gdi; // the drawing it does is with the process's device contexts and windows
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
    ~Win32Process();
    /** GDI32's objects and device contexts (gdi.h). */
    Gdi &gdi() { return *_gdi; }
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
     */
    Error attach(const Module &module);
    /**
     * Runs an EXE's entry point (its C runtime's start-up, which calls
     * WinMain), returning what it returns; fails if it faults, or ends the
     * process (exitCode then holds the code it gave).
     */
    Error start(const Module &exe, uint32_t &exitCode);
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
    /** Whether something is supplied for dll!name already. */
    bool provides(const std::string &dll, const std::string &name) const;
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
    /** What a program's Open or Save dialog (comdlg32) asks the player for. */
    struct FileRequest {
        bool save = false;
        std::string title; // the dialog's, empty for the system's own
        /** Its filter's pairs: a name and its patterns ("Pictures", "*.bmp;*.dib"). */
        std::vector<std::pair<std::string, std::string>> filters;
        std::string name; // the name it suggests, empty for none
    };
    /**
     * Shows the player a dialog for a program's GetOpenFileNameA or
     * GetSaveFileNameA, and waits: the host file picked, or nothing
     * (cancelled). Unset, every such dialog is cancelled. The file's folder
     * is then the program's drive X:.
     */
    std::function<std::optional<std::filesystem::path>(const FileRequest &request)> chooseFile;
    /**
     * Asks the player whether to open a web page a program wants opened
     * (ShellExecuteA), and opens it if so; true if it was. Unset, none is.
     */
    std::function<bool(const std::string &url)> openUrl;

    /**
     * The date and time the program is given, in seconds since 1970 (UTC);
     * the system's clock and time zone if unset. Set, its local time is
     * UTC too, so a run is the same in any time zone.
     */
    std::function<int64_t()> dateTime;
    /** The date and time now, by dateTime or the system's clock: universal, or local. */
    std::tm dateTimeNow(bool local) const;
    /** Seconds since 1970 (UTC) now, by dateTime or the system's clock. */
    int64_t dateTimeSeconds() const;
    /** The minutes local time is behind UTC (TIME_ZONE_INFORMATION's Bias): 0 with dateTime set. */
    int32_t timeZoneBias() const;
    /** Default elapsed virtual time, excluding cooperative suspension. Worker only. */
    uint64_t elapsedGuestMillis() const;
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
     * Has RDTSC read a 1 GHz processor's count by the process's clock
     * (milliseconds), not the instructions run (Cpu::timeStamp's default).
     */
    void timeStampFromClock();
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
    };
    /**
     * A thread running `body` (which calls into the emulated code), with a
     * stack and information block of its own; suspended if asked. Threads
     * that have finished give back their memory here.
     * @param name For logs.
     */
    std::shared_ptr<Thread> createThread(std::function<uint32_t()> body, bool suspended, std::string name);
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
    // Nonzero: the time every file gives (a FILETIME), rather than the
    // host's, for runs that must be the same each time.
    uint64_t fixedFileTime = 0;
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
    /**
     * Windows' pointer as it shows now: the cursor last set, at this moment
     * of its animation (milliseconds()). Null while it's hidden
     * (ShowCursor's count below 0), set to none, or one whose picture
     * isn't had: a program's own cursor resource, or a file that can't be
     * read. Windows' standard cursors are all Reluva's own arrow.
     */
    const Cursor *pointer();
    /**
     * The small icon a window's caption shows: its class's (RegisterClassA's
     * hIcon), from the program's resources, at 16 by 16. Null for none, or
     * one of Windows' own (LoadIconA with no instance), whose pictures
     * aren't had.
     */
    const Cursor *windowIcon(Cpu &c, uint32_t window);
    /**
     * Puts the program's window away, for its minimize button (SC_MINIMIZE
     * on a top-level window); the player brings it back by the system's
     * own means, then restored(). Unset, the button does nothing.
     */
    std::function<void()> minimize;
    /**
     * Tells the program its minimized windows are back (WM_ACTIVATEAPP,
     * WM_ACTIVATE, WM_SIZE and WM_SETFOCUS, as Windows does) and paints
     * them; nothing if none is minimized. Call it when the player's window
     * comes back into view.
     */
    void restored();
    /** A window the program made. */
    struct Window {
        std::string className;
        std::string title;
        uint32_t proc = 0; // its window procedure
        uint32_t style = 0;
        uint32_t exStyle = 0;
        // The whole window: on the screen, or a child's (WS_CHILD) in its
        // parent's client area, as Windows keeps them.
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        bool visible = false;
        uint32_t classStyle = 0; // its class's (CS_DBLCLKS: it gets double clicks)
        uint32_t parent = 0;
        uint32_t instance = 0;
        uint32_t userData = 0;  // GWL_USERDATA's
        uint32_t controlId = 0; // a child's (CreateWindowExA's menu argument), a dialog item's
        uint32_t checkState = 0;
        uint32_t thread = 0x104; // the thread that made it, which gets its messages
        // List and combo box state.
        std::vector<std::string> items;    // a list box's or combo box's
        int selection = -1;                // which item is chosen, -1 none
        std::map<int32_t, uint32_t> longs; // SetWindowLongA's other indices
        /** A scroll bar's range and place, as SetScrollRange and SetScrollPos set them. */
        struct ScrollBar {
            int min = 0;
            int max = 100;
            int pos = 0;
        };
        std::array<ScrollBar, 2> scroll{}; // SB_HORZ's, SB_VERT's
        std::array<int, 4> restored{};     // its place before its caption's button maximized it
    };
    /** The window with that handle, or null. */
    const Window *window(uint32_t handle) const;
    /** Whether the guest control has keyboard focus. */
    bool hasFocus(uint32_t handle) const { return handle != 0 && handle == _focusWindow; }
    /** A window's client area on the screen: left, top, width, height; nothing if there's no such window. */
    std::optional<std::array<int, 4>> clientArea(uint32_t handle) const;
    /** The whole window on the screen: left, top, width, height; nothing if there's no such window. */
    std::optional<std::array<int, 4>> windowArea(uint32_t handle) const;
    /** Whether a window is shown: it and every parent it has visible. */
    bool shown(uint32_t handle) const;
    /**
     * A window's scroll bar on the screen, when it has one (WS_HSCROLL,
     * WS_VSCROLL): left, top, width, height.
     * @param bar 0 the horizontal one, 1 the vertical.
     */
    std::optional<std::array<int, 4>> scrollBarArea(uint32_t handle, int bar) const;
    /**
     * A captioned window's caption bar on the screen, inside its border:
     * left, top, width, height (a pixel short of the caption, which ends in
     * the face's colour). Nothing for a window without a caption.
     */
    std::optional<std::array<int, 4>> captionArea(uint32_t handle) const;
    /**
     * One of a caption's buttons on the screen, at its right, when the
     * window has it: with a system menu (WS_SYSMENU) close, and with
     * WS_MINIMIZEBOX or WS_MAXIMIZEBOX both the others.
     * @param button 0 close, 1 maximize (or restore), 2 minimize.
     */
    std::optional<std::array<int, 4>> captionButtonArea(uint32_t handle, int button) const;
    /**
     * Where a scroll bar's thumb starts, from the bar's own start (past
     * its arrow), as its position puts it; -1 if there's no room for one
     * or its range is empty. The thumb is a square, as long as the bar is
     * wide.
     */
    int scrollThumb(uint32_t handle, int bar) const;
    /**
     * The window at a point on the screen, as WindowFromPoint finds it:
     * the top one shown there (made last), then its child shown and
     * enabled there, and so on down; 0 if none.
     */
    uint32_t windowAt(int x, int y) const;
    /**
     * Moves and sizes a window as SetWindowPos does: WM_MOVE and WM_SIZE
     * where they changed, and, shown, it and what it uncovered painted.
     */
    void moveWindow(uint32_t handle, int x, int y, int width, int height);
    /** The first window the program made that's still there; 0 if none. */
    uint32_t mainWindow() const;
    /** The windows there are, as handles, the oldest first. */
    std::vector<uint32_t> windows() const;
    /** Queues a message as PostMessageA does: how the engine passes input on. */
    void postMessage(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam);
    /** Calls a window's procedure as SendMessageA does; 0 if there's no such window. */
    uint32_t sendMessage(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam);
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
    /** Whether a window paint or a queued repaint still needs to finish. */
    bool windowPaintPending() const;
    // Schedule the first paint when the host draws the window through GDI.
    bool paintOnShow = false;
    /**
     * The program's windows shown as on Windows' own desktop, Reluva
     * drawing what Windows draws (docs/common/x86/windows.md): their
     * frames, captions and scroll bars, the standard controls and the
     * desktop behind them painted onto the screen (Gdi::screen); the mouse
     * given to the window under it, after WM_NCHITTEST and WM_SETCURSOR, the
     * keys and the wheel to the focus; and timers going off on the system
     * clock's ticks. For a program whose own windows are what's seen (LEGO
     * Loco's), not one whose windows the engine draws. Set before the
     * program starts.
     */
    bool drawWindows = false;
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
     * rectangle): WM_MOUSEMOVE, with the buttons held, to the window that
     * has captured the mouse, else the window under the pointer (the main
     * window if there's none), in its client coordinates. A disabled
     * window gets nothing.
     */
    void mouseMoveTo(int x, int y);

    /** Whether the guest has set clipping bounds for the pointer. */
    bool cursorClipped() const { return _clip.has_value(); }
    /**
     * A mouse button (0 left, 1 right, 2 middle) pressed or released where
     * the pointer is, to the window mouseMoveTo's would go to; a second
     * press soon after, near the first, is a double click for a window
     * whose class asks for them.
     */
    void mouseButton(int button, bool down);
    /** The wheel turned, in WHEEL_DELTA units (120 a notch; forward positive). */
    void mouseWheel(int delta);
    /**
     * A key pressed or released: its virtual-key code and its scan code,
     * to the window with the focus (the main window if none has it).
     */
    void key(uint32_t virtualKey, uint32_t scanCode, bool down);
    /** The same input as raw devices see it (DirectInput listens). */
    struct RawInput {
        /** What happened: the pointer moved, a button, the wheel, or a key. */
        enum class Kind { kMotion, kButton, kWheel, kKey } kind;
        // Motion: dx, dy; Button: button, down; Wheel: delta; Key: scan code, down
        int a = 0;
        int b = 0;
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
        int bits = 0; // 8, 16, 24 or 32 per pixel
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

    // COM (ole32).

    // Makes the object CoCreateInstance asks for (its class and interface as
    // "{xxxxxxxx-...}"), writing its address to `out`; returns the HRESULT.
    // Without it, no class is registered.
    std::function<uint32_t(const std::string &clsid, const std::string &iid, uint32_t out)> createComObject;

private:
    friend class Gdi; // the drawing it does is with the process's device contexts and windows
    Cpu &_cpu;
    std::unique_ptr<Arena> _arena;
    std::vector<std::unique_ptr<Module>> _modules;
    // "dll!function" (lower-case dll) -> native address
    std::map<std::string, uint32_t> _provided;
    std::vector<std::string> _missing;
    uint32_t _stackTop = 0;
    uint32_t _tib = 0;
    uint32_t _peb = 0;
    struct TurnThread {
        uint32_t handle = 0;
        Cpu::Context context;
        uint32_t wakeAt = 0; // in milliseconds()
        bool finished = false;
    };
    std::vector<TurnThread> _turnThreads;
    int _current = -1;          // the thread running (-1: the main one)
    uint32_t _threadReturn = 0; // where a thread's function returns to: a native that ends it
    std::string _exeName;
    bool _loadsExe = false;
    std::string _programFolder = "C:\\STVEF\\";
    uint32_t _commandLine = 0;
    uint32_t _environment = 0;
    uint32_t _environmentW = 0;
    uint32_t _lastError = 0;
    uint32_t _heapHandle = 0x7ffe0000; // HeapCreate's handles: never dereferenced
    uint32_t _exceptionFilter = 0;
    uint64_t _startMs = 0;
    PauseClock _guestClock;
    std::shared_ptr<PauseGate> _pauseGate = std::make_shared<PauseGate>();
    void addStandIns();
    void addFileStandIns();
    void addSystemStandIns();
    void addResourceStandIns();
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
    };
    // CreateCompatibleBitmap's and CreateDIBSection's.
    struct GdiBitmapObject {
        GdiBitmap bitmap;
        uint32_t block = 0; // its pixels' memory, freed with it
        // An 8-bit one's colours (COLORREFs), shared with its pixelOf and colorOf.
        std::shared_ptr<std::vector<uint32_t>> colors;
        bool dibSection = false;
    };
    // CreateSolidBrush's and CreatePen's, as handles (addHandle).
    struct SolidBrush : KernelObject {
        explicit SolidBrush(uint32_t rgb) : color(rgb) {}
        uint32_t color;
    };
    struct Pen : KernelObject {
        Pen(uint32_t penStyle, uint32_t penWidth, uint32_t rgb) : style(penStyle), width(penWidth), color(rgb) {}
        uint32_t style;
        uint32_t width;
        uint32_t color;
    };
    // Whether a handle is a brush: a solid one, or a stock one.
    bool isBrush(uint32_t handle) const;
    // The COLORREF a brush paints with: a solid brush's or a stock one's,
    // or, where `systemColors`, a system colour's index + 1 (FillRect's);
    // none for the null brush or what isn't a brush.
    std::optional<uint32_t> brushColor(uint32_t brush, bool systemColors) const;
    // Fills a rectangle of a device context's bitmap (left, top, right,
    // bottom, in logical units) with a COLORREF, or inverts it (none),
    // within its clipping rectangle; then tells windowDrawn.
    bool fillRect(Cpu &c, uint32_t dc, int left, int top, int right, int bottom, std::optional<uint32_t> color);
    // CreateRectRgn's rectangles: left, top, right, bottom.
    std::map<uint32_t, std::array<int, 4>> _regions;
    struct GdiFont {
        int height = 16; // its cell's, in pixels
        int weight = 400;
        std::string face;
    };
    std::map<uint32_t, DeviceContext> _deviceContexts;
    std::map<uint32_t, GdiFont> _fonts;
    std::map<uint32_t, GdiBitmapObject> _bitmaps;
    // CreatePalette's PALETTEENTRYs: red in the low byte, the flags in the high.
    std::map<uint32_t, std::vector<uint32_t>> _palettes;
    // A bitmap of 8, 16, 24 or 32 bits: in `memory`, or in a block of its own.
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
    void addLocaleStandIns();
    void addIniStandIns();
    void addWindowStandIns();
    void addControlStandIns();
    void addShellStandIns();
    // An edit control's and a list box's state past its window's, with
    // drawWindows (win32_controls.cpp).
    struct Control {
        std::vector<uint32_t> itemData; // a list box's
        // An edit control's: the selection, in characters (the caret at
        // its end), the most it takes, its font.
        int selStart = 0;
        int selEnd = 0;
        uint32_t limit = 30000; // Windows 98's for a single line
        uint32_t font = 0;
    };
    // An edit control's work (win32_controls.cpp): its text changed by a key
    // or a message, repainted.
    std::optional<uint32_t> editMessage(uint32_t h, uint32_t message, uint32_t wp, uint32_t lp);
    void editReplace(uint32_t h, const std::string &with);
    void paintEdit(uint32_t h);
    std::map<uint32_t, Control> _controls;
    // A drawn dialog's result once EndDialog is called, by its window.
    std::map<uint32_t, uint32_t> _dialogResults;
    /**
     * Makes a dialog from its template in a module's resources (an id, or a
     * name's address), its items as child windows of the standard
     * controls, drawn; WM_INITDIALOG is sent.
     */
    uint32_t createDrawnDialog(Cpu &c, uint32_t instance, uint32_t name, uint32_t parent, uint32_t proc,
                               uint32_t param);
    // A scroll bar held down (DefWindowProcA's, on WM_NCLBUTTONDOWN): it's
    // told SB_ENDSCROLL when the button's let go; a thumb being dragged
    // also SB_THUMBTRACK as it moves and SB_THUMBPOSITION at the end; an
    // arrow or the track held, its request again and again.
    struct ScrollHold {
        uint32_t window = 0;
        int bar = 0;
        bool thumb = false;
        int grab = 0;         // where on the thumb it was taken
        int pos = 0;          // where the thumb's been dragged to
        uint32_t request = 0; // an arrow's or the track's (SB_LINEUP...)
        uint64_t nextMs = 0;  // when it's repeated, in milliseconds()
    };
    std::optional<ScrollHold> _scrollHold;
    void scrollDrag();
    void scrollRelease();
    // The part of a window's scroll bar at a point on the screen: its
    // request (SB_LINEUP to SB_PAGEDOWN), kScrollThumb, or -1 off it.
    int scrollPart(uint32_t handle, int bar, int x, int y) const;
    bool scrollRepeatDue() const;
    void repeatScroll();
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
    };
    std::vector<std::shared_ptr<SentMessage>> _sent;
    // SendMessageA from the program: on the window's own thread, the sender
    // waiting, when that's another thread that's still running.
    uint32_t sendAcrossThreads(uint32_t window, uint32_t message, uint32_t wParam, uint32_t lParam);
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
    // SetTimer's, by window and id: WM_TIMER is posted when one is due and
    // the thread looks for a message.
    struct WindowTimer {
        uint32_t interval;
        uint32_t deadline; // in milliseconds()
        uint32_t callback;
    };
    std::map<std::pair<uint32_t, uint32_t>, WindowTimer> _windowTimers;
    // Whether a timer of a window of `thread` (or the thread's own) is due.
    bool timerDue(uint32_t thread) const;
    // When a timer due at `deadline` goes off: then, or, with drawWindows,
    // the system clock's next tick.
    uint32_t timerFires(uint32_t deadline) const;
    // Gives a window the focus as SetFocus does: WM_KILLFOCUS to the one
    // that had it, WM_SETFOCUS to it. The one before.
    uint32_t setFocus(uint32_t h);
    // A window just hidden that holds the focus, or whose child does, gives
    // it up as Windows does: a child to its parent, a top-level window to
    // its owner or the main window, the one Windows activates instead.
    void moveFocusFrom(uint32_t hidden);
    // Moves the mouse's capture to h (0 releases it) and returns the window
    // that held it; that window gets WM_CAPTURECHANGED, as on Windows.
    uint32_t setCapture(uint32_t h);
    // With drawWindows: where the mouse's messages go, and the point in its
    // client area.
    uint32_t mouseTarget(int &x, int &y) const;
    // WM_NCHITTEST and WM_SETCURSOR to `window` before the mouse's
    // `message`: the hit-test code.
    uint32_t hitTest(uint32_t window, uint32_t message);
    // With drawWindows: a window just shown painted (its frame now, its
    // client area by WM_PAINT), and its children shown.
    void paintShown(uint32_t handle);
    // With drawWindows: the desktop and each window shown over part of
    // `area` (on the screen) painted again, which a window hidden or
    // destroyed no longer covers.
    void uncover(const std::array<int, 4> &area);
    std::unique_ptr<Gdi> _gdi;
    uint32_t _dialogError = 0; // CommDlgExtendedError's
    // LoadCursorFromFileA's files, by handle; their pictures, read when
    // first shown (empty if they can't be).
    std::vector<std::filesystem::path> _fileCursors;
    std::map<uint32_t, CursorFile> _cursorPictures;
    std::map<uint32_t, uint32_t> _iconModules; // LoadIconA's handles: the instance each came from
    std::map<uint32_t, Cursor> _iconPictures;  // their pictures as read, empty if they can't be
    Cursor readIcon(Cpu &c, uint32_t instance, uint32_t id) const;
    Cursor _arrow; // Reluva's own, made when first shown
    struct RegistryKey {
        std::string path; // as first given
        std::vector<std::pair<std::string, std::pair<uint32_t, std::vector<uint8_t>>>> values;
    };
    std::map<std::string, RegistryKey> _registry; // by lower-case path
    std::map<uint32_t, std::string> _openKeys;    // handle -> lower-case path
    uint32_t _nextKey = 0x3000;
    uint32_t _nextEvent = 0;
    uint64_t _slept = 0;
    // RDTSC's last reading, and the instructions then
    uint64_t _timeStampAt = 0;
    uint64_t _timeStampExecuted = 0;
    struct Event {
        bool manualReset = false;
        bool set = false;
        bool tracked = false;
    };
    std::map<uint32_t, Event> _events;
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
    uint32_t moduleHandle(const std::string &name) const;
    // A DLL from the program's files, loaded and started (LoadLibraryA's).
    const Module *loadFromDisk(const std::string &name);
    mutable std::vector<std::string> _standInDlls; // lower-case names, by handle
    std::map<uint32_t, uint32_t> _virtualBlocks;   // VirtualAlloc's: start -> size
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
    };
    std::map<uint32_t, PendingRead> _pendingReads;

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
};

} // namespace reluva::x86
