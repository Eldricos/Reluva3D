// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// MSVCR70.dll's and MSVCR71.dll's parts beyond MSVCRT.dll's of Visual C++
// 6's time, which Windows XP's MSVCRT.dll has too
// (msvcr7.cpp, msvcr7_text.cpp, msvcr7_files.cpp).

#include "emulation/x86/crt.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

/** What the version 7 runtimes keep beyond CrtState. */
struct Crt7 {
    explicit Crt7(std::shared_ptr<CrtState> state) : s(std::move(state)), p(s->p), c(s->c) {}
    std::shared_ptr<CrtState> s;
    Win32Process &p;
    Cpu &c;

    uint32_t argc = 0; // the address of __argc, and so on
    uint32_t argvAt = 0;
    uint32_t wargvAt = 0;
    uint32_t wcmdln = 0;
    uint32_t environAt = 0;
    uint32_t wtokNext = 0; // wcstok's place
    uint32_t text = 0;     // for the strings functions give back
    uint32_t wideText = 0;
    uint32_t newHandler = 0;
    uint32_t newMode = 0;
    uint32_t purecallHandler = 0;
    uint32_t unexpectedHandler = 0;
    std::map<std::string, uint32_t> variables; // the environment's, as given by _putenv
    std::map<uint32_t, uint32_t> undecorated;  // type_info -> its name(), once asked for

    /** A file opened by number (_open). */
    struct Descriptor {
        uint32_t handle = 0; // the process's; 0 for the standard three
        bool isText = false;
        bool appends = false;
    };
    std::map<uint32_t, Descriptor> descriptors;
    /** addFileTable's, each file's entry in turn; 0 without it. */
    uint32_t fileTable = 0;

    using Function = std::function<uint32_t(Cpu &)>;
    void provideCdecl(const char *name, Function fn) { p.provideCdecl(s->dll, name, std::move(fn)); }
    /** A cdecl function whose result is a double, on the FPU stack. */
    void real(const char *name, std::function<double(Cpu &)> fn);
    /** A cdecl function whose result is 64 bits, in EDX:EAX. */
    void large(const char *name, std::function<uint64_t(Cpu &)> fn);
    /** A member function: `this` in ECX, its `args` popped by it. */
    void thiscall(const char *name, int args, std::function<uint32_t(Cpu &, uint32_t self)> fn);
    void data(const char *name, uint32_t address) { p.provideData(s->dll, name, address); }
    /** The same function under another name. */
    void alias(const char *name, const char *of) { data(name, p.provided(s->dll, of)); }
    /** Calls one of the process's stand-ins; `missing` if there's none. */
    uint32_t system(const char *dll, const char *name, const std::vector<uint32_t> &args, uint32_t missing);
    /** Calls the program back; its failure ends the run. */
    uint32_t callBack(uint32_t function, const std::vector<uint32_t> &args);

    /** The program's arguments, by the command line; fills __argc, __argv and their like. */
    void readArguments();

    /** The parts, each in its file. */
    ///@{
    void addProcess();
    void addClasses();
    void addMaths();
    void addText();
    void addWideText();
    void addFiles();
    void addTime();
    ///@}

    /**
     * MSVCRT.dll 7.0's `__pioinfo` and `__badioinfo`, after addFiles(). Of
     * a file's entry only whether it's text is kept, all that msvcirt.dll
     * reads of it.
     */
    void addFileTable();
    /** Writes what's in the table for a file by its number, once that changes. */
    void updateFileTable(uint32_t number);
};

/** Where a cdecl function's arguments after the first `fixed` are. */
inline uint32_t argsAfter(const Cpu &c, int fixed) {
    return c.reg[Cpu::ESP] + 4 + 4 * uint32_t(fixed);
}

} // namespace reluva::x86
