// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the stand-ins for Visual C++'s C runtimes share: MSVCRT.dll's
// (msvcrt.cpp), and MSVCR70.dll's and MSVCR71.dll's (msvcr7*.cpp).

#include "emulation/x86/win32.h"

#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace reluva::x86 {

constexpr uint32_t kCrtFileSize = 32; // sizeof(FILE)
constexpr uint32_t kCrtEof = 0xffffffffu;

/** The C runtime's errno values that are given here. */
///@{
constexpr uint32_t kErrnoNoEntry = 2;
constexpr uint32_t kErrnoBadFile = 9;
constexpr uint32_t kErrnoExists = 17;
constexpr uint32_t kErrnoInvalid = 22;
constexpr uint32_t kErrnoRange = 34;
///@}

struct CrtExceptions;

/** One C runtime's own state, shared by its functions: each DLL has its own, as on Windows. */
struct CrtState {
    CrtState(Win32Process &process, std::string name) : p(process), c(process.cpu()), dll(std::move(name)) {}
    Win32Process &p;
    Cpu &c;
    std::string dll;
    uint32_t iob = 0;                     // stdin, stdout, stderr: three FILEs
    std::map<uint32_t, uint32_t> handles; // FILE address -> the process's file handle
    std::map<uint32_t, int> ungot;        // FILE address -> a character ungetc put back
    std::set<uint32_t> text;              // FILEs opened in text mode
    uint32_t holdrand = 1;                // rand's seed, as Visual C++ keeps it
    uint32_t strtokNext = 0;
    uint32_t tm = 0;
    uint32_t ctimeText = 0;
    uint32_t fmode = 0;
    uint32_t commode = 0;
    uint32_t adjustFdiv = 0;
    uint32_t acmdln = 0;
    uint32_t errnoAt = 0;
    uint32_t argv = 0;
    uint32_t envp = 0;
    uint32_t exceptionVftable = 0;
    std::shared_ptr<CrtExceptions> exceptions; // crt_exceptions.h
    // A runtime with files by number (_open): the number a FILE's _file
    // (+16) holds for its handle, as stdio.h's _fileno macro reads it
    // there, and its end when the FILE is closed. Without, _file holds the
    // handle.
    std::function<uint32_t(uint32_t handle, bool isText)> numbered;
    std::function<void(uint32_t handle)> unnumbered;

    /** At least a byte of the process's memory, zeroed. */
    uint32_t alloc(uint32_t n) { return p.memory().alloc(std::max(n, 1u)); }
    void setErrno(uint32_t e) { c.write32(errnoAt, e); }

    /** The length of the NUL-terminated string at `a`, without reading past memory's end (0 if it isn't in memory). */
    size_t length(uint32_t a) const;
    std::string str(uint32_t a) const { return std::string(reading(a), length(a)); }
    /** The memory at `a`, to read. */
    const char *reading(uint32_t a) const { return reinterpret_cast<const char *>(c.bytes() + a); }
    /** The `n` bytes at `a`, to write: noted (Cpu::noteWrite). */
    char *writing(uint32_t a, size_t n) { return reinterpret_cast<char *>(c.toWrite(a, uint32_t(n))); }
    /** The first `n` characters of the string at `from` (n as length() has it, or fewer), and a NUL, to `to`, if they fit. */
    void copyText(uint32_t to, uint32_t from, size_t n);

    // Files (FILE)
    // A FILE is 32 bytes in the program's memory; the ones it opens are
    // backed by the process's file handles. stdout and stderr go to the
    // process's output, stdin is empty. A file opened in text mode (no
    // 'b') has CR-LF line ends, read as LF and written from LF, as on
    // Windows; Ctrl-Z isn't taken as the end.

    bool isStd(uint32_t file) const { return file >= iob && file < iob + 3 * kCrtFileSize; }
    /** fopen's FILE, or 0. */
    uint32_t open(const std::string &path, std::string mode);
    /**
     * A FILE for a file the process has open already.
     * @param number Its number, if it has one (_fdopen's); else one is made (numbered).
     */
    uint32_t adopt(uint32_t handle, const std::string &mode, bool isText, uint32_t number = kCrtEof);
    /** fclose's result. */
    uint32_t close(uint32_t file);
    /** Writes to a FILE; false if it can't be. */
    bool output(uint32_t file, std::string what);
    /** The host's file behind a FILE; null for the standard ones and for none. */
    std::FILE *hostFile(uint32_t file);
    /**
     * Keeps a FILE's _flag (+12) as Visual C++'s stdio.h reads it, for feof
     * and ferror expanded inline: _IOEOF (0x10) at the end, _IOERR (0x20).
     */
    void keepFlags(uint32_t file, std::FILE *f);
    /**
     * The next character of a file the program opened, with what ungetc
     * put back and text mode's CR-LF read as LF; EOF at the end.
     */
    int getChar(uint32_t file, std::FILE *f);

    /** Where a file named by the program is on the host. */
    std::optional<std::filesystem::path> host(const std::string &name, bool writing) const;
    /** The structures _stat's kind fill: _stat, _stati64 and _stat64. */
    enum class Stat { kPlain, kSize64, kTime64 };
    /** Fills one for a file on the host, `name` being the program's for it. */
    void writeStat(uint32_t out, const std::filesystem::path &path, const std::string &name, Stat kind);
    /** Fills the struct tm (nine ints) at `out`. */
    void writeTm(uint32_t out, const std::tm &from);
};

/**
 * Provides what every Visual C++ C runtime has, as `dll`'s: all of
 * MSVCRT.dll's stand-in.
 */
std::shared_ptr<CrtState> addCrt(Win32Process &process, const std::string &dll);

/** A double argument on the stack, from its first 4-byte slot. */
double argDouble(const Cpu &c, int slot);
/** Stores a double. */
void writeDouble(Cpu &c, uint32_t at, double v);
/** The "C" locale's lower case. */
constexpr int lowerAscii(int ch) {
    return ch >= 'A' && ch <= 'Z' ? ch + 32 : ch;
}

} // namespace reluva::x86
