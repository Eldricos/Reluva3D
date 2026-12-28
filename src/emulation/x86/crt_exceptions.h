// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/crt.h"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

/**
 * One Visual C++ C runtime's exception handling: C++'s throw and catch, the
 * __try blocks of C, and longjmp, by the tables the compiler writes into
 * the program (docs/common/x86/exceptions.md).
 */
struct CrtExceptions {
    explicit CrtExceptions(CrtState &state) : s(state), p(state.p), c(state.c) {}
    CrtState &s;
    Win32Process &p;
    Cpu &c;
    uint32_t terminateHandler = 0; // set_terminate's

    /** _except_handler3: a frame of __try blocks is asked, or unwound. */
    uint32_t structuredHandler(uint32_t record, uint32_t frame, uint32_t context);
    /** __CxxFrameHandler: the same for a C++ function's frame, by its table (FuncInfo). */
    uint32_t cppHandler(uint32_t record, uint32_t frame, uint32_t context, uint32_t info);
    /**
     * From a native: throws the object as its caller, `popBytes` of
     * arguments popped. `info` is its ThrowInfo; both 0 throw again what's
     * being handled.
     * @param below How much of the stack below the native's to keep: the
     * object's, if the native made it there.
     */
    void throwObject(uint32_t object, uint32_t info, uint32_t popBytes, uint32_t below = 0);
    /** Ends the program by its terminate handler. */
    void terminate(const std::string &why);

    /**
     * Provides the rest, each by `provide`: _local_unwind2, setjmp,
     * longjmp, _set_se_translator and their like.
     */
    void addMore(const std::function<void(const std::string &name, Cpu::Native fn)> &provide);

    /** Whether an exception was thrown and hasn't reached its catch yet. */
    bool uncaught() const;

private:
    // An exception a catch block is handling.
    struct Handled {
        uint32_t guard = 0; // the frame on the chain while it does
        uint32_t frame = 0; // its function's
        uint32_t stack = 0; // that function's ESP, kept in its frame
        uint32_t record = 0;
        uint32_t object = 0; // 0 if it isn't C++'s
        uint32_t info = 0;   // its ThrowInfo
        // The function's table, and the block's states in it.
        uint32_t table = 0;
        uint32_t first = 0;
        uint32_t last = 0;
    };
    // A C++ function asked about an exception.
    struct Asked {
        uint32_t record;
        uint32_t frame;
        uint32_t context;
        uint32_t table;
        // What to unwind to: the frame, or the guard of the catch block the
        // try block is in, which goes on being run.
        uint32_t chain;
        // The states of that catch block, or all.
        int32_t first;
        int32_t last;
    };
    // What a thread has of its own.
    struct Thread {
        std::vector<Handled> handled; // the innermost last
        int thrown = 0;
        uint32_t translator = 0; // _set_se_translator's
    };
    std::map<uint32_t, Thread> _threads; // by FS's base
    uint32_t _catchGuard = 0;
    uint32_t _catchEnd = 0;
    uint32_t _finallyGuard = 0;

    void addOwn();
    void callBlock(uint32_t block, uint32_t ebp);
    void unwindTries(uint32_t frame, uint32_t level);
    void unwindObjects(uint32_t frame, uint32_t info, uint32_t state);
    std::optional<uint32_t> matching(uint32_t throwInfo, uint32_t handler) const;
    void copyObject(uint32_t object, uint32_t type, uint32_t handler, uint32_t ebp);
    void enterCatch(const Asked &asked, uint32_t tryBlock, uint32_t handler, uint32_t type);
    void findCatch(Asked asked);
    void leaveCatch(uint32_t passing);
    uint32_t keepJump(bool extended);
    void jump();
};

} // namespace reluva::x86
