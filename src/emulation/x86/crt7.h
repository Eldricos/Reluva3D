// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// MSVCR70.dll's, MSVCR71.dll's and MSVCR80.dll's parts beyond MSVCRT.dll's
// (msvcr7.cpp, msvcr7_text.cpp, msvcr7_files.cpp; MSVCR80's own in
// msvcr80.cpp).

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
    uint32_t invalidParameterHandler = 0;      // MSVCR80's; none ends the run
    uint32_t threadLocale = 2;                 // _configthreadlocale's: _DISABLE_PER_THREAD_LOCALE
    std::map<std::string, uint32_t> variables; // the environment's, as given by _putenv
    std::map<uint32_t, uint32_t> undecorated;  // type_info -> its name(), once asked for

    /** A file opened by number (_open). */
    struct Descriptor {
        uint32_t handle = 0; // the process's; 0 for the standard three
        bool isText = false;
        bool appends = false;
    };
    std::map<uint32_t, Descriptor> descriptors;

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
    /** MSVCR80's: the secure functions (_s) and the rest Visual C++ 2005 added. */
    void addSecure();
    ///@}

    /**
     * A secure function's bad parameter: errno set to `error`, and the
     * program's invalid parameter handler called, if it set one; with none
     * the run ends, as Windows' default ends the program.
     * @return `error`, for the function to give back.
     */
    uint32_t invalid(const char *function, uint32_t error);
};

/** Where a cdecl function's arguments after the first `fixed` are. */
inline uint32_t argsAfter(const Cpu &c, int fixed) {
    return c.reg[Cpu::ESP] + 4 + 4 * uint32_t(fixed);
}

} // namespace reluva::x86
