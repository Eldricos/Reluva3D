// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/symbols.h"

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

#include <cstdio>
#include <cstring>

namespace reluva::tool {

namespace {

const char *fileName(const char *path) {
    const char *slash = std::strrchr(path, '\\');
    return slash ? slash + 1 : path;
}

// Clang names a lambda by its source's whole path.
void dropFolders(char *function) {
    constexpr const char *kBefore = "lambda at ";
    for (char *at = function; (at = std::strstr(at, kBefore)) != nullptr;) {
        at += std::strlen(kBefore);
        char *name = at;
        for (char *c = at; *c && *c != '\''; ++c)
            if (*c == '\\' || *c == '/')
                name = c + 1;
        std::memmove(at, name, std::strlen(name) + 1);
    }
}

} // namespace

Place placeOf(const void *address, bool returned) {
    static const bool started = [] {
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS);
        return SymInitialize(GetCurrentProcess(), nullptr, TRUE) != FALSE;
    }();
    Place p;
    const auto at = reinterpret_cast<DWORD64>(address);
    HMODULE module = nullptr;
    char path[MAX_PATH] = "";
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<const char *>(address), &module))
        return p;
    GetModuleFileNameA(module, path, sizeof path);
    std::snprintf(p.module, sizeof p.module, "%s", fileName(path));
    p.offset = at - reinterpret_cast<DWORD64>(module);
    if (!started)
        return p;
    const DWORD64 in = at - (returned ? 1 : 0);
    alignas(SYMBOL_INFO) char room[sizeof(SYMBOL_INFO) + sizeof p.function] = {};
    auto *symbol = reinterpret_cast<SYMBOL_INFO *>(room);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = sizeof p.function;
    DWORD64 past = 0;
    if (SymFromAddr(GetCurrentProcess(), in, &past, symbol)) {
        std::snprintf(p.function, sizeof p.function, "%s", symbol->Name);
        dropFolders(p.function);
        p.past = past + (at - in);
    }
    IMAGEHLP_LINE64 line{};
    line.SizeOfStruct = sizeof line;
    DWORD column = 0;
    if (SymGetLineFromAddr64(GetCurrentProcess(), in, &column, &line)) {
        std::snprintf(p.file, sizeof p.file, "%s", fileName(line.FileName));
        p.line = line.LineNumber;
    }
    return p;
}

} // namespace reluva::tool

#endif
