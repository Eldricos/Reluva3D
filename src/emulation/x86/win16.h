// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu16.h"
#include "emulation/x86/ne_loader.h"
#include "emulation/x86/segment_memory.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

/**
 * A Windows 3.1 task for one 16-bit program to run in, with stand-ins for
 * the functions of Windows it calls, from the behaviour Microsoft documents
 * for them (docs/common/x86/win16.md). What comes from outside it, such as
 * files, the engine that runs it supplies through the members below.
 */
class Win16Process {
public:
    /** Takes all of `cpu`'s memory, and its interrupts; `cpu` has to outlive this. */
    explicit Win16Process(Cpu16 &cpu);
    ~Win16Process();
    Win16Process(const Win16Process &) = delete;
    Win16Process &operator=(const Win16Process &) = delete;

    /** The processor, its memory, and the programs in it. */
    ///@{
    Cpu16 &cpu() { return _cpu; }
    SegmentMemory &memory() { return _memory; }
    NeLoader &loader() { return _loader; }
    ///@}

    // Giving it functions.

    /** A Pascal function's arguments, by place from the first as declared. */
    class Arguments {
    public:
        /** Of the call `cpu` is making, each of `sizes[i]` bytes. */
        Arguments(Cpu16 &cpu, const std::vector<uint8_t> &sizes);
        /** The one at a place, 16 bits of it or all 32. */
        ///@{
        uint16_t word(size_t i) const { return _cpu.arg16(_offsets[i]); }
        uint32_t dword(size_t i) const { return _cpu.arg32(_offsets[i]); }
        ///@}
        /** The string one points to; empty if it's null. */
        std::string string(size_t i) const { return dword(i) ? _cpu.string(dword(i)) : std::string(); }

    private:
        Cpu16 &_cpu;
        std::array<uint16_t, 16> _offsets{};
    };
    /** A function's body: its result goes to DX:AX. */
    using Function = std::function<uint32_t(const Arguments &a)>;
    /**
     * Gives a Pascal function of Windows'.
     * @param sizes The sizes of its arguments in bytes, 2 or 4, as declared.
     */
    void provide(std::string_view module, uint16_t ordinal, std::string_view name, std::initializer_list<uint8_t> sizes,
                 Function function);

    // Running a program.

    /**
     * Loads a program.
     * @param path Where it is, as it's to see it, such as `C:\GAME\GAME.EXE`.
     *     Its folder is the current one.
     * @param arguments Its command line, without its own name.
     */
    Error load(std::vector<uint8_t> file, const std::string &path, const std::string &arguments = "");
    /** The program; null before load(). */
    NeLoader::Module *program() { return _program; }
    /** The program's task, the only one there is. */
    uint16_t task() const { return _psp; }
    /** Runs it until it ends (exitCode()), or fails. */
    Error run();
    /** What it ended with, once it has. */
    std::optional<uint8_t> exitCode() const { return _exitCode; }
    // Text it means for a debugger.
    std::function<void(const std::string &text)> output;

    // Files.

    // A path of the program's, whole and in capitals, as one on this
    // machine; nothing for what isn't there. For one to be written, it may
    // be a file that isn't there yet, or a copy made for it.
    std::function<std::optional<std::filesystem::path>(const std::string &path, bool forWriting)> mapPath;
    // The folders on this machine that make up one of the program's, when
    // its files are listed: what it has written may be kept apart. Without
    // it, the one mapPath gives.
    std::function<std::vector<std::filesystem::path>(const std::string &path)> listedFolders;
    /** A path of the program's made whole, from the current folder, in capitals. */
    std::string fullPath(std::string_view path) const;
    /** Makes a folder the current one, or its drive's if that's another drive; false if it isn't there. */
    bool setFolder(std::string_view path);
    /** A file or folder DOS finds. */
    struct Listed {
        std::string name; // in capitals
        bool isFolder = false;
        uint32_t size = 0;
        uint32_t written = 0; // DOS's date and time, the date high
    };
    /** Those in a path's folder that match its last part, such as `C:\GAME\*.SAV`, by name; not "." and "..". */
    std::vector<Listed> list(const std::string &path) const;
    /** The bytes of a resource, by its type's number and FindResource's name for it; none if it isn't there. */
    std::vector<uint8_t> resource(uint16_t instance, uint16_t type, FarPointer name);
    /** Settings in WIN.INI, by section and key in any case; empty if there's none. */
    std::string profileString(std::string_view section, std::string_view key) const;

    // Memory, as GlobalAlloc and LocalAlloc give it. A handle to global
    // memory is its first selector.

    /** What a block is like, as GlobalAlloc and LocalAlloc take it. */
    enum BlockFlags : uint16_t {
        kMovable = 0x0002,
        kZeroed = 0x0040,
        kModify = 0x0080,      // for the reallocating functions: change only the flags
        kDiscardable = 0x0f00, // either of these bits
    };
    /** A block of global memory; 0 if there's no room. */
    uint16_t globalAlloc(uint32_t size, uint16_t flags = kMovable);
    /** Its size; 0 for none, or one that's discarded. */
    uint32_t globalSize(uint16_t handle) const;
    /** Gives one back; false if it isn't one. */
    bool globalFree(uint16_t handle);
    /** Makes a local heap of [start, end) in a segment. */
    void localInit(uint16_t segment, uint16_t start, uint16_t end);
    /** A block of a segment's local heap, which grows for it if it can; 0 if there's no room. */
    uint16_t localAlloc(uint16_t segment, uint16_t size, uint16_t flags);
    /** Where a local block is, from its handle; 0 if it isn't one. */
    uint16_t localAddress(uint16_t segment, uint16_t handle) const;

private:
    struct GlobalBlock {
        uint16_t flags = 0;
        uint8_t locks = 0;
        bool discarded = false;
    };
    struct LocalBlock {
        uint16_t size = 0;
        uint16_t flags = 0;
        uint16_t handle = 0; // a movable one's: a word that holds where it is
        uint8_t locks = 0;
    };
    struct LocalHeap {
        uint16_t start = 0;
        uint32_t end = 0;
        std::map<uint16_t, LocalBlock> blocks; // by where they are
    };
    // What a program is going through by DOS's functions.
    struct Search {
        std::vector<Listed> found;
        size_t next = 0;
    };
    struct FileCloser {
        void operator()(std::FILE *f) const { std::fclose(f); }
    };
    struct OpenFile {
        std::unique_ptr<std::FILE, FileCloser> file;
        int access = 0; // DOS's: 0 to read, 1 to write, 2 both
    };

    // A resource the program has loaded.
    struct LoadedResource {
        const NeLoader::Module *module = nullptr;
        uint16_t number = 0; // in the module's list, from 1
        int uses = 0;        // LoadResources less FreeResources
    };

    void provideTasks();
    void provideCatch();
    void provideStrings();
    void provideModules();
    void provideResources();
    void provideMemory();
    void provideLocalMemory();
    void provideFiles();
    void provideProfiles();
    void provideMath();
    void provideSpeaker();

    void initTask(Cpu16 &cpu);
    uint16_t makeEnvironment(const std::string &path);
    uint16_t nativeHandle(const std::string &name);
    uint16_t loadLibrary(const std::string &path);
    // Whether a path is that of a DLL of Windows' whose functions are given
    // in C++: programs look for the file before they load it.
    bool isGivenLibrary(const std::string &path) const;
    std::string moduleName(uint16_t handle);
    const NeLoader::Module *moduleFor(uint16_t instance);
    NeImage::Id resourceId(FarPointer at) const;
    uint16_t findResource(uint16_t instance, const NeImage::Id &type, const NeImage::Id &id);
    uint16_t loadResource(uint16_t instance, uint16_t number);

    uint16_t globalRealloc(uint16_t handle, uint32_t size, uint16_t flags);
    LocalHeap *localHeap() { return localHeap(_cpu.segment(Cpu16::DS)); }
    LocalHeap *localHeap(uint16_t segment);
    uint16_t localPlace(uint16_t segment, LocalHeap &heap, uint16_t size);
    std::map<uint16_t, LocalBlock>::iterator localFind(uint16_t segment, LocalHeap &heap, uint16_t handle);
    uint16_t localRealloc(uint16_t handle, uint16_t size, uint16_t flags);
    void localRelease(LocalHeap &heap, std::map<uint16_t, LocalBlock>::iterator block);

    bool dos(uint8_t number);
    bool dosFunction(uint8_t function);
    void dosResult(uint32_t result, int error);
    void findFirst(const std::string &path, uint16_t attributes);
    void findNext();
    int openFile(const std::string &path, int access, bool create);
    int closeFile(int handle);
    int32_t readFile(int handle, FarPointer to, uint16_t size);
    int32_t writeFile(int handle, FarPointer from, uint16_t size);
    int64_t seekFile(int handle, int32_t offset, int from);
    std::optional<std::filesystem::path> hostPath(std::string_view path, bool forWriting) const;
    std::vector<std::string> readProfile(const std::string &file) const;
    std::string profileString(const std::string &file, std::string_view section, std::string_view key) const;
    uint32_t profileText(const std::string &file, const Arguments &a);
    bool writeProfile(const std::string &file, const std::string &section, const std::string &key,
                      std::optional<std::string> value);

    Cpu16 &_cpu;
    SegmentMemory _memory;
    NeLoader _loader;
    NeLoader::Module *_program = nullptr;
    std::string _path;
    std::string _folder; // the current one, ending in a backslash
    uint16_t _psp = 0;
    uint16_t _errorMode = 0;
    std::optional<uint8_t> _exitCode;
    std::map<uint16_t, std::string> _nativeModules; // of C++'s functions, by the handle LoadLibrary gave
    std::map<uint16_t, LoadedResource> _resources;  // by handle
    std::map<uint16_t, GlobalBlock> _globals;
    std::map<uint16_t, LocalHeap> _locals; // by segment
    std::map<int, OpenFile> _files;
    FarPointer _found = 0;            // where DOS puts what it finds
    std::array<Search, 16> _searches; // the latest, by the number put there
    uint32_t _searchCount = 0;
    std::array<FarPointer, 256> _vectors{};
};

} // namespace reluva::x86
