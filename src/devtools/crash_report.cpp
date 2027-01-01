// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/crash_report.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// After windows.h, whose types it uses.
#include <dbghelp.h>

#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

namespace reluva::tool {

namespace {

constexpr DWORD kVisualCppThrow = 0xe06d7363; // the code Visual C++'s exceptions are raised with
constexpr DWORD kMostFrames = 48;

struct Stack {
    void *frames[kMostFrames];
    USHORT count = 0;
    void take() { count = CaptureStackBackTrace(1, kMostFrames, frames, nullptr); }
};

// The last C++ exception a thread threw: by the time the program is
// stopped for one that nothing caught, the exception may be out of reach.
struct Thrown {
    Stack stack;
    char type[200];
    char what[300];
};
thread_local Thrown lastThrown;

struct Report {
    const char *reason;
    DWORD code = 0;
    const void *address = nullptr;
    const Thrown *thrown = nullptr;
    Stack stack;
    DWORD thread = 0;
};

#if defined(_MSC_VER) && defined(_WIN64)
// What a throw passes along with the exception (its parameters are a mark,
// the object, this and the module's start), as far as it's read here. Places
// are from the module's start, where the 32-bit layout has pointers
// (docs/common/x86/exceptions.md).
struct ThrowInfo {
    uint32_t attributes;
    int32_t destructor;
    int32_t forwardCompatible;
    int32_t types; // a count, then the places of that many CatchableType
};
struct CatchableType {
    uint32_t properties;
    int32_t type;   // a TypeDescriptor
    int32_t offset; // of this type within the object
};
struct TypeDescriptor {
    const void *table;
    void *spare;
    char name[1]; // as the compiler writes it, after a dot
};

void describe(const EXCEPTION_RECORD &e, Thrown &to) {
    if (e.NumberParameters < 4 || !e.ExceptionInformation[2] || !e.ExceptionInformation[3])
        return; // thrown again, by `throw;`
    const auto *object = reinterpret_cast<const char *>(e.ExceptionInformation[1]);
    const auto *module = reinterpret_cast<const char *>(e.ExceptionInformation[3]);
    const auto *info = reinterpret_cast<const ThrowInfo *>(e.ExceptionInformation[2]);
    const auto *types = reinterpret_cast<const int32_t *>(module + info->types);
    for (int32_t i = 0; i < types[0]; ++i) {
        const auto *caught = reinterpret_cast<const CatchableType *>(module + types[1 + i]);
        const auto *type = reinterpret_cast<const TypeDescriptor *>(module + caught->type);
        if (i == 0)
            std::snprintf(to.type, sizeof to.type, "%s", type->name);
        if (std::strcmp(type->name, ".?AVexception@std@@") == 0)
            std::snprintf(to.what, sizeof to.what, "%s",
                          reinterpret_cast<const std::exception *>(object + caught->offset)->what());
    }
}
#else
void describe(const EXCEPTION_RECORD &, Thrown &) {
}
#endif

LONG CALLBACK noteThrow(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode == kVisualCppThrow) {
        lastThrown.type[0] = lastThrown.what[0] = 0;
        describe(*e->ExceptionRecord, lastThrown);
        lastThrown.stack.take();
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void print(const Stack &stack) {
    for (USHORT i = 0; i < stack.count; ++i) {
        const auto at = reinterpret_cast<DWORD64>(stack.frames[i]);
        HMODULE module = nullptr;
        char path[MAX_PATH] = "";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<const char *>(stack.frames[i]), &module))
            GetModuleFileNameA(module, path, sizeof path);
        // Only the file's name: its folder may have the user's.
        const char *slash = std::strrchr(path, '\\');
        const char *name = slash ? slash + 1 : path;
        alignas(SYMBOL_INFO) char room[sizeof(SYMBOL_INFO) + 400] = {};
        auto *symbol = reinterpret_cast<SYMBOL_INFO *>(room);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 400;
        DWORD64 past = 0;
        if (!module) {
            std::fprintf(stderr, "  0x%llx, in no module: code written as it ran\n",
                         static_cast<unsigned long long>(at));
            continue;
        }
        std::fprintf(stderr, "  %s+0x%llx", name,
                     static_cast<unsigned long long>(at - reinterpret_cast<DWORD64>(module)));
        if (SymFromAddr(GetCurrentProcess(), at, &past, symbol))
            std::fprintf(stderr, "  %s+0x%llx", symbol->Name, static_cast<unsigned long long>(past));
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof line;
        DWORD column = 0;
        // A call returns to the instruction after it, which may be of the next line.
        if (SymGetLineFromAddr64(GetCurrentProcess(), at - 1, &column, &line)) {
            const char *folder = std::strrchr(line.FileName, '\\');
            std::fprintf(stderr, "  (%s:%lu)", folder ? folder + 1 : line.FileName, line.LineNumber);
        }
        std::fputc('\n', stderr);
    }
}

DWORD WINAPI writeReport(void *from) {
    const Report &r = *static_cast<const Report *>(from);
    std::fprintf(stderr, "\nReluva stopped: %s", r.reason);
    if (r.code)
        std::fprintf(stderr, " (0x%08lx at %p)", r.code, r.address);
    std::fprintf(stderr, ", on thread %lu\n", r.thread);
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    std::fprintf(stderr, "where it stopped:\n");
    print(r.stack);
    if (r.thrown && r.thrown->stack.count) {
        std::fprintf(stderr, "the last C++ exception on that thread: %s \"%s\", thrown at:\n", r.thrown->type,
                     r.thrown->what);
        print(r.thrown->stack);
    }
    std::fflush(stderr);
    return 0;
}

// Written by a thread of its own, as the one that crashed may have run out
// of stack. Only the first crash is, not one while writing it.
void report(Report &r) {
    static std::atomic<bool> reported{false};
    if (reported.exchange(true))
        return;
    r.thread = GetCurrentThreadId();
    r.thrown = &lastThrown;
    r.stack.take();
    constexpr DWORD kMostMilliseconds = 20000; // it can't finish if the crash was while a library loaded
    if (HANDLE writer = CreateThread(nullptr, 0, writeReport, &r, 0, nullptr)) {
        WaitForSingleObject(writer, kMostMilliseconds);
        CloseHandle(writer);
    }
}

LONG WINAPI onException(EXCEPTION_POINTERS *e) {
    Report r;
    r.code = e->ExceptionRecord->ExceptionCode;
    r.address = e->ExceptionRecord->ExceptionAddress;
    r.reason = r.code == kVisualCppThrow                 ? "a C++ exception nothing caught"
               : r.code == EXCEPTION_ACCESS_VIOLATION    ? "a memory access it may not make"
               : r.code == EXCEPTION_STACK_OVERFLOW      ? "out of stack"
               : r.code == EXCEPTION_ILLEGAL_INSTRUCTION ? "an instruction this processor doesn't have"
                                                         : "an exception nothing handled";
    report(r);
    return EXCEPTION_CONTINUE_SEARCH; // Windows records it, and ends the program
}

void onAbort(int) {
    Report r;
    r.reason = "it ended itself (abort)";
    report(r);
}

void onInvalidParameter(const wchar_t *, const wchar_t *, const wchar_t *, unsigned, uintptr_t) {
    Report r;
    r.reason = "the C library was given something it can't take";
    report(r);
    std::abort();
}

} // namespace

void reportCrashes() {
    AddVectoredExceptionHandler(1, noteThrow);
    SetUnhandledExceptionFilter(onException);
    std::signal(SIGABRT, onAbort);
    _set_invalid_parameter_handler(onInvalidParameter);
}

} // namespace reluva::tool

#else

namespace reluva::tool {

void reportCrashes() {
}

} // namespace reluva::tool

#endif
