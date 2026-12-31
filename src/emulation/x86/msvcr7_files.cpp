// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MSVCR70.dll's and MSVCR71.dll's files (and Windows XP's MSVCRT.dll's), by
// FILE and by number, folders, the environment, and time with its 64-bit
// forms.

#include "emulation/x86/crt7.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/wide_text.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace reluva::x86 {

namespace {

constexpr const char *kKernel = "KERNEL32.dll";

// fcntl.h's flags.
constexpr uint32_t kWriting = 3; // _O_WRONLY or _O_RDWR
constexpr uint32_t kAppend = 0x8;
constexpr uint32_t kCreate = 0x100;
constexpr uint32_t kTruncate = 0x200;
constexpr uint32_t kExclusive = 0x400;
constexpr uint32_t kBinary = 0x8000;

// The table of open files, as msvcirt.dll 7.0.2600.0 reads it (0x402949,
// 0x405d29): pointers to runs of 32 entries, each of 36 bytes with its
// flags in the fifth.
constexpr uint32_t kTableRuns = 64;
constexpr uint32_t kTableRun = 32;
constexpr uint32_t kTableEntry = 36;
constexpr uint32_t kTableFlags = 4;
constexpr uint8_t kTableText = 0x80;

int64_t timeAt(const Cpu &c, uint32_t at, bool wide) {
    const uint32_t low = c.read32(at);
    return wide ? int64_t(uint64_t(c.read32(at + 4)) << 32 | low) : int64_t(int32_t(low));
}

std::tm tmAt(const Cpu &c, uint32_t at) {
    std::tm tm{};
    int *const fields[9] = {&tm.tm_sec,  &tm.tm_min,  &tm.tm_hour, &tm.tm_mday, &tm.tm_mon,
                            &tm.tm_year, &tm.tm_wday, &tm.tm_yday, &tm.tm_isdst};
    for (uint32_t i = 0; i < 9; ++i)
        *fields[i] = int32_t(c.read32(at + 4 * i));
    return tm;
}

// mktime in UTC, a fixed date's zone (Win32Process::fixedDate): fields out
// of their ranges carry over, and are put within them.
std::time_t utcOf(const Win32Process &p, std::tm &tm) {
    using namespace std::chrono;
    const int years = tm.tm_mon >= 0 ? tm.tm_mon / 12 : -((11 - tm.tm_mon) / 12);
    const auto first = year(1900 + tm.tm_year + years) / month(unsigned(tm.tm_mon - 12 * years) + 1) / 1;
    const auto at =
        sys_days(first) + days(tm.tm_mday - 1) + hours(tm.tm_hour) + minutes(tm.tm_min) + seconds(tm.tm_sec);
    const std::time_t t = std::time_t(at.time_since_epoch().count());
    tm = p.localTime(t);
    return t;
}

// strftime, whose '#' flag of Visual C++'s is left out.
std::string timeText(std::string format, const std::tm &tm) {
    for (size_t at = format.find('%'); at != std::string::npos && at + 1 < format.size(); at = format.find('%', at + 2))
        if (format[at + 1] == '#')
            format.erase(at + 1, 1);
    std::array<char, 1024> out{};
    return format.empty() ? "" : std::string(out.data(), std::strftime(out.data(), out.size(), format.c_str(), &tm));
}

} // namespace

void Crt7::addFileTable() {
    fileTable = s->alloc(kTableRuns * kTableRun * kTableEntry);
    const uint32_t runs = s->alloc(4 * kTableRuns);
    for (uint32_t i = 0; i < kTableRuns; ++i)
        c.write32(runs + 4 * i, fileTable + i * kTableRun * kTableEntry);
    data("__pioinfo", runs);
    data("__badioinfo", s->alloc(kTableEntry)); // for a file of no number
    for (const auto &[number, d] : descriptors)
        updateFileTable(number);
}

void Crt7::updateFileTable(uint32_t number) {
    if (!fileTable || number >= kTableRuns * kTableRun)
        return;
    const auto found = descriptors.find(number);
    const bool isText = found != descriptors.end() && found->second.isText;
    c.write8(fileTable + number * kTableEntry + kTableFlags, isText ? kTableText : 0);
}

void Crt7::addFiles() {
    // FILEs.
    alias("getc", "fgetc");
    alias("putc", "fputc");
    alias("_filbuf", "fgetc"); // stdio.h's macros call these, no FILE having a buffer
    alias("_flsbuf", "fputc");
    provideCdecl("__iob_func", [this](Cpu &) { return s->iob; });
    provideCdecl("putchar", [this](Cpu &cpu) {
        s->output(s->iob + kCrtFileSize, std::string(1, char(cpu.arg(0))));
        return cpu.arg(0) & 0xff;
    });
    provideCdecl("puts", [this](Cpu &cpu) {
        s->output(s->iob + kCrtFileSize, s->str(cpu.arg(0)) + "\n");
        return 0u;
    });
    provideCdecl("vprintf", [this](Cpu &cpu) {
        const std::string out = formatWideArguments(p, s->str(cpu.arg(0)), cpu.arg(1), false);
        s->output(s->iob + kCrtFileSize, out);
        return uint32_t(out.size());
    });
    provideCdecl("perror", [this](Cpu &cpu) {
        const uint32_t message = callBack(p.provided(s->dll, "strerror"), {cpu.read32(s->errnoAt)});
        const std::string before = s->str(cpu.arg(0));
        s->output(s->iob + 2 * kCrtFileSize, (before.empty() ? "" : before + ": ") + s->str(message) + "\n");
        return 0u;
    });
    for (const char *name : {"getchar", "_getch", "_kbhit"})
        provideCdecl(name,
                     [end = std::strcmp(name, "_kbhit") != 0](Cpu &) { return end ? kCrtEof : 0u; }); // no console
    provideCdecl("_fsopen", [this](Cpu &cpu) { return s->open(s->str(cpu.arg(0)), s->str(cpu.arg(1))); });
    provideCdecl("_wfopen",
                 [this](Cpu &cpu) { return s->open(wideString(cpu, cpu.arg(0)), wideString(cpu, cpu.arg(1))); });
    provideCdecl("freopen", [this](Cpu &cpu) -> uint32_t { // (path, mode, FILE*)
        const uint32_t file = cpu.arg(2);
        if (s->isStd(file))
            return file; // the process's output stays where it goes
        const uint32_t opened = s->open(s->str(cpu.arg(0)), s->str(cpu.arg(1)));
        const auto old = s->handles.find(file);
        if (old != s->handles.end())
            p.closeFile(old->second);
        s->ungot.erase(file);
        s->text.erase(file);
        if (!opened) {
            s->handles.erase(file);
            return 0;
        }
        // The new one's place is taken by the program's.
        for (uint32_t at = 0; at < kCrtFileSize; at += 4)
            cpu.write32(file + at, cpu.read32(opened + at));
        s->handles[file] = s->handles[opened];
        s->handles.erase(opened);
        if (s->text.erase(opened))
            s->text.insert(file);
        p.memory().free(opened);
        return file;
    });
    provideCdecl("rewind", [this](Cpu &cpu) {
        callBack(p.provided(s->dll, "fseek"), {cpu.arg(0), 0, 0});
        return 0u;
    });
    provideCdecl("clearerr", [this](Cpu &cpu) {
        if (std::FILE *f = s->hostFile(cpu.arg(0))) {
            std::clearerr(f);
            s->keepFlags(cpu.arg(0), f);
        }
        return 0u;
    });
    provideCdecl("setbuf", [](Cpu &) { return 0u; });
    provideCdecl("_flushall", [this](Cpu &) {
        for (const auto &[file, handle] : s->handles)
            if (std::FILE *f = s->hostFile(file))
                std::fflush(f);
        return uint32_t(s->handles.size() + 3);
    });
    provideCdecl("_fcloseall", [this](Cpu &) {
        const uint32_t count = uint32_t(s->handles.size());
        while (!s->handles.empty())
            s->close(s->handles.begin()->first);
        return count;
    });
    // An fpos_t is 64 bits.
    provideCdecl("fgetpos", [this](Cpu &cpu) {
        const uint32_t at = callBack(p.provided(s->dll, "ftell"), {cpu.arg(0)});
        if (at == kCrtEof)
            return 1u;
        cpu.write32(cpu.arg(1), at);
        cpu.write32(cpu.arg(1) + 4, 0);
        return 0u;
    });
    provideCdecl("fsetpos", [this](Cpu &cpu) {
        return callBack(p.provided(s->dll, "fseek"), {cpu.arg(0), cpu.read32(cpu.arg(1)), 0}) ? 1u : 0u;
    });
    provideCdecl("fscanf", [this](Cpu &cpu) {
        constexpr size_t kMost = 4096; // more than any one call's items take
        const uint32_t file = cpu.arg(0);
        std::FILE *f = s->hostFile(file);
        if (!f)
            return kCrtEof;
        std::string from;
        const bool ungot = s->ungot.count(file) != 0;
        std::vector<long> places; // after each character
        const long start = std::ftell(f);
        while (from.size() < kMost) {
            const int ch = s->getChar(file, f);
            if (ch == EOF)
                break;
            from.push_back(char(ch));
            places.push_back(std::ftell(f));
        }
        size_t used = 0;
        const int stored = scanFormat(cpu, from, s->str(cpu.arg(1)), argsAfter(cpu, 2), &used);
        if (used < from.size()) {
            std::fseek(f, used ? places[used - 1] : start, SEEK_SET);
            if (!used && ungot)
                s->ungot[file] = uint8_t(from[0]);
        }
        s->keepFlags(file, f);
        return uint32_t(stored);
    });
    // Text as UTF-16, in the file as bytes.
    provideCdecl("fputws", [this](Cpu &cpu) {
        return s->output(cpu.arg(1), wideString(cpu, cpu.arg(0), 0x100000)) ? 0u : kCrtEof;
    });
    provideCdecl("fgetws", [this](Cpu &cpu) -> uint32_t {
        Scratch scratch(p);
        const uint32_t size = cpu.arg(1);
        const uint32_t line = int32_t(size) > 0 ? scratch.block(size) : 0;
        if (!line || !callBack(p.provided(s->dll, "fgets"), {line, size, cpu.arg(2)}))
            return 0;
        writeWide(cpu, cpu.arg(0), s->str(line), size);
        return cpu.arg(0);
    });
    provideCdecl("fwprintf", [this](Cpu &cpu) {
        const std::string out = formatWideArguments(p, wideString(cpu, cpu.arg(1)), argsAfter(cpu, 2), true);
        return s->output(cpu.arg(0), out) ? uint32_t(out.size()) : kCrtEof;
    });
    provideCdecl("wprintf", [this](Cpu &cpu) {
        const std::string out = formatWideArguments(p, wideString(cpu, cpu.arg(0)), argsAfter(cpu, 1), true);
        s->output(s->iob + kCrtFileSize, out);
        return uint32_t(out.size());
    });

    // Files by number: 0 to 2 the standard ones, then the lowest free.
    for (uint32_t i = 0; i < 3; ++i)
        descriptors[i] = {0, true, false};
    const auto number = [this](const Descriptor &d) {
        uint32_t at = 3;
        while (descriptors.count(at))
            ++at;
        descriptors[at] = d;
        updateFileTable(at);
        return at;
    };
    const auto hostOf = [this](uint32_t at) -> std::FILE * {
        const auto found = descriptors.find(at);
        Win32Process::OpenFile *f = found == descriptors.end() ? nullptr : p.file(found->second.handle);
        if (!f)
            s->setErrno(kErrnoBadFile);
        return f ? f->file : nullptr;
    };
    const auto open = [this, number](const std::string &path, uint32_t flags) {
        std::error_code ec;
        const auto there = s->host(path, false);
        const bool exists = there && std::filesystem::is_regular_file(*there, ec);
        if (exists && (flags & kCreate) && (flags & kExclusive)) {
            s->setErrno(kErrnoExists);
            return kCrtEof;
        }
        if (!exists && !(flags & kCreate)) {
            s->setErrno(kErrnoNoEntry);
            return kCrtEof;
        }
        const bool fresh = !exists || (flags & kTruncate);
        const uint32_t handle = p.openFile(path, fresh ? "w+b" : flags & kWriting ? "r+b" : "rb");
        if (!handle) {
            s->setErrno(13); // EACCES
            return kCrtEof;
        }
        return number({handle, !(flags & kBinary), (flags & kAppend) != 0});
    };
    for (const char *name : {"_open", "_sopen"})
        provideCdecl(name, [this, open](Cpu &cpu) { return open(s->str(cpu.arg(0)), cpu.arg(1)); });
    provideCdecl("_wopen", [open](Cpu &cpu) { return open(wideString(cpu, cpu.arg(0)), cpu.arg(1)); });
    provideCdecl("_creat",
                 [this, open](Cpu &cpu) { return open(s->str(cpu.arg(0)), kCreate | kTruncate | 2 | kBinary); });
    provideCdecl("_close", [this](Cpu &cpu) {
        const auto found = descriptors.find(cpu.arg(0));
        if (found == descriptors.end()) {
            s->setErrno(kErrnoBadFile);
            return kCrtEof;
        }
        p.closeFile(found->second.handle);
        descriptors.erase(found);
        updateFileTable(cpu.arg(0));
        return 0u;
    });
    provideCdecl("_read", [this, hostOf](Cpu &cpu) { // (number, buffer, count)
        std::FILE *f = cpu.arg(0) ? hostOf(cpu.arg(0)) : nullptr;
        if (!f || !cpu.valid(cpu.arg(1), cpu.arg(2)))
            return cpu.arg(0) ? kCrtEof : 0u;
        std::fseek(f, 0, SEEK_CUR); // between writing and reading
        const uint32_t count = cpu.arg(2);
        if (!descriptors[cpu.arg(0)].isText)
            return uint32_t(std::fread(s->writing(cpu.arg(1), count), 1, count, f));
        uint32_t n = 0;
        for (int ch; n < count && (ch = std::fgetc(f)) != EOF; ++n) {
            if (ch == '\r') {
                const int next = std::fgetc(f);
                if (next == '\n')
                    ch = next;
                else if (next != EOF)
                    std::ungetc(next, f);
            }
            cpu.write8(cpu.arg(1) + n, uint8_t(ch));
        }
        return n;
    });
    provideCdecl("_write", [this, hostOf](Cpu &cpu) {
        const uint32_t count = cpu.arg(2);
        if (!cpu.valid(cpu.arg(1), count))
            return kCrtEof;
        std::string out(s->reading(cpu.arg(1)), count);
        if (cpu.arg(0) < 3 && !descriptors[cpu.arg(0)].handle)
            return s->output(s->iob + kCrtFileSize * cpu.arg(0), out) ? count : kCrtEof;
        std::FILE *f = hostOf(cpu.arg(0));
        if (!f)
            return kCrtEof;
        const Descriptor &d = descriptors[cpu.arg(0)];
        if (d.isText)
            for (size_t at = out.find('\n'); at != std::string::npos; at = out.find('\n', at + 2))
                out.insert(at, 1, '\r');
        std::fseek(f, 0, d.appends ? SEEK_END : SEEK_CUR);
        const bool whole = std::fwrite(out.data(), 1, out.size(), f) == out.size();
        std::fflush(f);
        return whole ? count : kCrtEof;
    });
    const auto seek = [hostOf](Cpu &cpu, int64_t to, uint32_t from) -> int64_t {
        static constexpr int kFrom[3] = {SEEK_SET, SEEK_CUR, SEEK_END};
        std::FILE *f = hostOf(cpu.arg(0));
        return f && from < 3 && std::fseek(f, long(to), kFrom[from]) == 0 ? std::ftell(f) : -1;
    };
    provideCdecl("_lseek", [seek](Cpu &cpu) { return uint32_t(seek(cpu, int32_t(cpu.arg(1)), cpu.arg(2))); });
    large("_lseeki64", [seek](Cpu &cpu) {
        return uint64_t(seek(cpu, int64_t(uint64_t(cpu.arg(2)) << 32 | cpu.arg(1)), cpu.arg(3)));
    });
    provideCdecl("_tell", [seek](Cpu &cpu) { return uint32_t(seek(cpu, 0, 1)); });
    large("_telli64", [seek](Cpu &cpu) { return uint64_t(seek(cpu, 0, 1)); });
    const auto length = [hostOf](uint32_t at) -> int64_t {
        std::FILE *f = hostOf(at);
        if (!f)
            return -1;
        const long place = std::ftell(f);
        std::fseek(f, 0, SEEK_END);
        const long end = std::ftell(f);
        std::fseek(f, place, SEEK_SET);
        return end;
    };
    provideCdecl("_filelength", [length](Cpu &cpu) { return uint32_t(length(cpu.arg(0))); });
    large("_filelengthi64", [length](Cpu &cpu) { return uint64_t(length(cpu.arg(0))); });
    provideCdecl("_eof", [seek, length](Cpu &cpu) {
        const int64_t end = length(cpu.arg(0));
        return end < 0 ? kCrtEof : seek(cpu, 0, 1) >= end ? 1u : 0u;
    });
    provideCdecl("_commit", [hostOf](Cpu &cpu) {
        std::FILE *f = hostOf(cpu.arg(0));
        return f && std::fflush(f) == 0 ? 0u : kCrtEof;
    });
    provideCdecl("_isatty", [](Cpu &cpu) { return cpu.arg(0) < 3 ? 0x40u : 0u; });
    provideCdecl("_setmode", [this](Cpu &cpu) {
        const auto found = descriptors.find(cpu.arg(0));
        if (found == descriptors.end())
            return kCrtEof;
        const bool before = std::exchange(found->second.isText, !(cpu.arg(1) & kBinary));
        updateFileTable(cpu.arg(0));
        for (const auto &[file, handle] : s->handles)
            if (handle == found->second.handle) {
                if (found->second.isText)
                    s->text.insert(file);
                else
                    s->text.erase(file);
            }
        return before ? 0x4000u : kBinary;
    });
    // Between the three kinds: a number, a FILE, and the process's handle.
    provideCdecl("_fileno", [this, number](Cpu &cpu) {
        const uint32_t file = cpu.arg(0);
        if (s->isStd(file))
            return (file - s->iob) / kCrtFileSize;
        const auto handle = s->handles.find(file);
        if (handle == s->handles.end())
            return kCrtEof;
        for (const auto &[at, d] : descriptors)
            if (d.handle == handle->second)
                return at;
        return number({handle->second, s->text.count(file) != 0, false});
    });
    provideCdecl("_fdopen", [this](Cpu &cpu) {
        const auto found = descriptors.find(cpu.arg(0));
        if (found == descriptors.end() || !found->second.handle)
            return 0u;
        const std::string mode = s->str(cpu.arg(1));
        return s->adopt(found->second.handle, mode, mode.find('b') == std::string::npos);
    });
    provideCdecl("fclose", [this](Cpu &cpu) {
        // The number of its file goes with it.
        const auto handle = s->handles.find(cpu.arg(0));
        for (auto it = descriptors.begin(); handle != s->handles.end() && it != descriptors.end(); ++it)
            if (it->second.handle == handle->second) {
                const uint32_t number = it->first;
                descriptors.erase(it);
                updateFileTable(number);
                break;
            }
        return s->close(cpu.arg(0));
    });
    provideCdecl("_get_osfhandle", [this](Cpu &cpu) {
        const auto found = descriptors.find(cpu.arg(0));
        return found == descriptors.end() ? kCrtEof : found->second.handle;
    });
    provideCdecl("_open_osfhandle", [number](Cpu &cpu) {
        return number({cpu.arg(0), (cpu.arg(1) & 0x4000) != 0, (cpu.arg(1) & kAppend) != 0});
    });

    // Files by name.
    using Stat = CrtState::Stat;
    const auto stat = [this](Cpu &cpu, const std::string &name, Stat kind) {
        const auto path = s->host(name, false);
        std::error_code ec;
        if (!path || !std::filesystem::exists(*path, ec)) {
            s->setErrno(kErrnoNoEntry);
            return kCrtEof;
        }
        s->writeStat(cpu.arg(1), *path, name, kind);
        return 0u;
    };
    const auto statOpen = [this, stat, hostOf](Cpu &cpu, Stat kind) {
        std::FILE *f = hostOf(cpu.arg(0));
        if (!f)
            return kCrtEof;
        std::fflush(f); // for its size
        return stat(cpu, p.file(descriptors[cpu.arg(0)].handle)->windowsPath, kind);
    };
    static constexpr std::pair<const char *, Stat> kStats[] = {
        {"", Stat::kPlain}, {"i64", Stat::kSize64}, {"64", Stat::kTime64}};
    for (const auto &[suffix, kind] : kStats) {
        provideCdecl(("_stat" + std::string(suffix)).c_str(),
                     [this, stat, of = kind](Cpu &cpu) { return stat(cpu, s->str(cpu.arg(0)), of); });
        provideCdecl(("_wstat" + std::string(suffix)).c_str(),
                     [stat, of = kind](Cpu &cpu) { return stat(cpu, wideString(cpu, cpu.arg(0)), of); });
        provideCdecl(("_fstat" + std::string(suffix)).c_str(),
                     [statOpen, of = kind](Cpu &cpu) { return statOpen(cpu, of); });
    }
    // A function of KERNEL32's given one or two paths, which gives 0 if it fails.
    const auto through = [this](const char *name, const char *function, int paths, bool wide) {
        provideCdecl(name, [this, function, paths, wide](Cpu &cpu) {
            Scratch scratch(p);
            std::vector<uint32_t> args;
            for (int i = 0; i < paths; ++i)
                args.push_back(wide ? scratch.text(wideString(cpu, cpu.arg(i))) : cpu.arg(i));
            if (std::strcmp(function, "CreateDirectoryA") == 0)
                args.push_back(0); // the security
            if (system(kKernel, function, args, 0))
                return 0u;
            s->setErrno(kErrnoNoEntry);
            return kCrtEof;
        });
    };
    through("_mkdir", "CreateDirectoryA", 1, false);
    through("_wmkdir", "CreateDirectoryA", 1, true);
    through("_rmdir", "RemoveDirectoryA", 1, false);
    through("_wrmdir", "RemoveDirectoryA", 1, true);
    through("rename", "MoveFileA", 2, false);
    through("_wrename", "MoveFileA", 2, true);
    alias("_unlink", "remove");
    provideCdecl("_chmod", [this](Cpu &cpu) {
        std::error_code ec;
        const auto path = s->host(s->str(cpu.arg(0)), false);
        return path && std::filesystem::exists(*path, ec) ? 0u : kCrtEof;
    });
    // The rest's UTF-16 forms, by their narrow ones: how many paths are
    // turned, and how many arguments follow.
    struct Wide {
        const char *name;
        const char *narrow;
        int more;
    };
    static constexpr Wide kWide[] = {
        {"_waccess", "_access", 1}, {"_wremove", "remove", 0}, {"_wunlink", "remove", 0}, {"_wchdir", "_chdir", 0}};
    for (const Wide &w : kWide)
        provideCdecl(w.name, [this, w](Cpu &cpu) {
            Scratch scratch(p);
            std::vector<uint32_t> args{scratch.text(wideString(cpu, cpu.arg(0)))};
            for (int i = 1; i <= w.more; ++i)
                args.push_back(cpu.arg(i));
            return callBack(p.provided(s->dll, w.narrow), args);
        });
    // _fullpath(buffer, path, size); without a buffer, one is allocated.
    const auto fullPath = [this](Cpu &cpu, bool wide) -> uint32_t {
        const std::string name = wide ? wideString(cpu, cpu.arg(1)) : s->str(cpu.arg(1));
        const std::string full = p.fullPath(name.empty() ? "." : name);
        const uint32_t size = cpu.arg(0) ? cpu.arg(2) : uint32_t(full.size() + 1);
        if (full.size() >= size)
            return 0;
        const uint32_t to = cpu.arg(0) ? cpu.arg(0) : s->alloc(size * (wide ? 2 : 1));
        if (wide)
            writeWide(cpu, to, full, size);
        else
            cpu.writeString(to, full, size);
        return to;
    };
    provideCdecl("_fullpath", [fullPath](Cpu &cpu) { return fullPath(cpu, false); });
    provideCdecl("_wfullpath", [fullPath](Cpu &cpu) { return fullPath(cpu, true); });
    provideCdecl("_wgetcwd", [this](Cpu &cpu) -> uint32_t {
        std::string folder = p.currentFolder();
        if (folder.size() > 3)
            folder.pop_back();
        const uint32_t size = std::max(cpu.arg(1), cpu.arg(0) ? 0u : uint32_t(folder.size() + 1));
        if (folder.size() >= size)
            return 0;
        const uint32_t to = cpu.arg(0) ? cpu.arg(0) : s->alloc(2 * size);
        writeWide(cpu, to, folder, size);
        return to;
    });
    provideCdecl("_wsplitpath", [this](Cpu &cpu) {
        Scratch scratch(p);
        std::vector<uint32_t> args{scratch.text(wideString(cpu, cpu.arg(0)))};
        for (int i = 1; i < 5; ++i)
            args.push_back(cpu.arg(i) ? scratch.block(260) : 0);
        callBack(p.provided(s->dll, "_splitpath"), args);
        for (int i = 1; i < 5; ++i)
            if (args[size_t(i)]) {
                const std::string part = s->str(args[size_t(i)]);
                writeWide(cpu, cpu.arg(i), part, uint32_t(part.size() + 1));
            }
        return 0u;
    });
    provideCdecl("_wmakepath", [this](Cpu &cpu) {
        Scratch scratch(p);
        std::vector<uint32_t> args{scratch.block(1024)};
        for (int i = 1; i < 5; ++i)
            args.push_back(cpu.arg(i) ? scratch.text(wideString(cpu, cpu.arg(i))) : 0);
        callBack(p.provided(s->dll, "_makepath"), args);
        const std::string path = s->str(args[0]);
        writeWide(cpu, cpu.arg(0), path, uint32_t(path.size() + 1));
        return 0u;
    });
    provideCdecl("_getdrive", [this](Cpu &) {
        return uint32_t(std::toupper(static_cast<unsigned char>(p.currentFolder()[0])) - 'A' + 1);
    });

    // Searches: KERNEL32's, their results as io.h's _finddata_t and its
    // like have them.
    struct Find {
        const char *suffix;
        uint32_t timeSize;
        uint32_t firstTime;
        uint32_t size;
        uint32_t name;
    };
    static constexpr Find kFinds[] = {{"", 4, 4, 16, 20}, {"i64", 4, 4, 16, 24}, {"64", 8, 8, 32, 40}};
    const auto fill = [this](uint32_t found, uint32_t out, const Find &shape, bool wide) {
        constexpr uint32_t kNormal = 0x80; // Windows's attribute, 0 here
        c.write32(out, c.read32(found) & ~kNormal);
        // Created, last read, last written: from 1601 by 100 ns to 1970's seconds.
        for (uint32_t i = 0; i < 3; ++i) {
            const uint64_t t = uint64_t(c.read32(found + 8 + 8 * i)) << 32 | c.read32(found + 4 + 8 * i);
            const int64_t seconds = int64_t(t / 10000000) - 11644473600;
            c.write32(out + shape.firstTime + shape.timeSize * i, uint32_t(seconds));
            if (shape.timeSize == 8)
                c.write32(out + shape.firstTime + 8 * i + 4, uint32_t(uint64_t(seconds) >> 32));
        }
        c.write32(out + shape.size, c.read32(found + 32));
        if (*shape.suffix)
            c.write32(out + shape.size + 4, c.read32(found + 28));
        const std::string name = c.string(found + 44, 260);
        if (wide)
            writeWide(c, out + shape.name, name, 260);
        else
            c.writeString(out + shape.name, name, 260);
    };
    for (const Find &shape : kFinds)
        for (const bool wide : {false, true}) {
            const std::string start = wide ? "_w" : "_";
            provideCdecl((start + "findfirst" + shape.suffix).c_str(), [this, fill, shape, wide](Cpu &cpu) {
                Scratch scratch(p);
                const uint32_t found = scratch.block(320);
                const uint32_t pattern = wide ? scratch.text(wideString(cpu, cpu.arg(0))) : cpu.arg(0);
                const uint32_t search = system(kKernel, "FindFirstFileA", {pattern, found}, kCrtEof);
                if (search == kCrtEof)
                    s->setErrno(kErrnoNoEntry);
                else
                    fill(found, cpu.arg(1), shape, wide);
                return search;
            });
            provideCdecl((start + "findnext" + shape.suffix).c_str(), [this, fill, shape, wide](Cpu &cpu) {
                Scratch scratch(p);
                const uint32_t found = scratch.block(320);
                if (!system(kKernel, "FindNextFileA", {cpu.arg(0), found}, 0)) {
                    s->setErrno(kErrnoNoEntry);
                    return kCrtEof;
                }
                fill(found, cpu.arg(1), shape, wide);
                return 0u;
            });
        }
    provideCdecl("_findclose",
                 [this](Cpu &cpu) { return system(kKernel, "FindClose", {cpu.arg(0)}, 0) ? 0u : kCrtEof; });

    // The environment: what the program puts there, over the process's.
    const auto variable = [this](const std::string &name) -> std::optional<std::string> {
        std::string key = name;
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char ch) { return char(std::toupper(ch)); });
        if (const auto own = variables.find(key); own != variables.end())
            return own->second ? std::optional(s->str(own->second)) : std::nullopt;
        Scratch scratch(p);
        constexpr uint32_t kSize = 1024;
        const uint32_t value = scratch.block(kSize);
        const uint32_t size = system(kKernel, "GetEnvironmentVariableA", {scratch.text(name), value, kSize}, 0);
        return size && size < kSize ? std::optional(s->str(value)) : std::nullopt;
    };
    provideCdecl("getenv", [this, variable](Cpu &cpu) -> uint32_t {
        const std::optional<std::string> value = variable(s->str(cpu.arg(0)));
        if (!value)
            return 0;
        cpu.writeString(text, *value, 1024);
        return text;
    });
    provideCdecl("_wgetenv", [this, variable](Cpu &cpu) -> uint32_t {
        const std::optional<std::string> value = variable(wideString(cpu, cpu.arg(0)));
        if (!value)
            return 0;
        writeWide(cpu, wideText, *value, 512);
        return wideText;
    });
    provideCdecl("_putenv", [this](Cpu &cpu) { // "NAME=value", or "NAME=" to remove it
        const std::string line = s->str(cpu.arg(0));
        const size_t equals = line.find('=');
        if (equals == std::string::npos || !equals)
            return kCrtEof;
        std::string key = line.substr(0, equals);
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char ch) { return char(std::toupper(ch)); });
        const std::string value = line.substr(equals + 1);
        uint32_t &kept = variables[key];
        if (kept)
            p.memory().free(kept);
        kept = value.empty() ? 0 : s->alloc(uint32_t(value.size() + 1));
        if (kept)
            cpu.writeString(kept, value, uint32_t(value.size() + 1));
        return 0u;
    });
}

void Crt7::addTime() {
    // Of local time, east of Greenwich being negative here.
    const std::time_t now = std::time(nullptr);
    std::tm greenwich = *std::gmtime(&now);
    greenwich.tm_isdst = 0;
    const uint32_t zone = s->alloc(4);
    c.write32(zone, p.fixedDate ? 0 : uint32_t(int32_t(std::difftime(std::mktime(&greenwich), now))));
    data("_timezone", zone);
    provideCdecl("__p__timezone", [zone](Cpu &) { return zone; });
    const uint32_t daylightAt = s->alloc(4);
    data("_daylight", daylightAt);
    provideCdecl("__p__daylight", [daylightAt](Cpu &) { return daylightAt; });
    provideCdecl("_tzset", [](Cpu &) { return 0u; });

    large("_time64", [this](Cpu &cpu) {
        const uint64_t t = uint64_t(p.date());
        if (cpu.arg(0)) {
            cpu.write32(cpu.arg(0), uint32_t(t));
            cpu.write32(cpu.arg(0) + 4, uint32_t(t >> 32));
        }
        return t;
    });
    real("difftime", [](Cpu &cpu) { return double(int32_t(cpu.arg(0))) - double(int32_t(cpu.arg(1))); });
    const auto broken = [this](Cpu &cpu, bool wide, bool local) -> uint32_t {
        const std::time_t t = std::time_t(timeAt(cpu, cpu.arg(0), wide));
        if (t < 0)
            return 0;
        s->writeTm(s->tm, local ? p.localTime(t) : *std::gmtime(&t));
        return s->tm;
    };
    provideCdecl("gmtime", [broken](Cpu &cpu) { return broken(cpu, false, false); });
    provideCdecl("_gmtime64", [broken](Cpu &cpu) { return broken(cpu, true, false); });
    provideCdecl("_localtime64", [broken](Cpu &cpu) { return broken(cpu, true, true); });
    const auto make = [this](Cpu &cpu) {
        std::tm tm = tmAt(cpu, cpu.arg(0));
        const std::time_t t = p.fixedDate ? utcOf(p, tm) : std::mktime(&tm);
        if (t != -1)
            s->writeTm(cpu.arg(0), tm);
        return uint64_t(int64_t(t));
    };
    provideCdecl("mktime", [make](Cpu &cpu) { return uint32_t(make(cpu)); });
    large("_mktime64", make);
    const auto written = [this](const std::tm &tm) {
        c.writeString(s->ctimeText, timeText("%a %b %d %H:%M:%S %Y\n", tm), 32);
        return s->ctimeText;
    };
    provideCdecl("asctime", [written](Cpu &cpu) { return written(tmAt(cpu, cpu.arg(0))); });
    provideCdecl("_ctime64", [this, written](Cpu &cpu) -> uint32_t {
        const std::time_t t = std::time_t(timeAt(cpu, cpu.arg(0), true));
        return t < 0 ? 0 : written(p.localTime(t));
    });
    provideCdecl("strftime", [this](Cpu &cpu) { // (to, size, format, tm)
        const std::string out = timeText(s->str(cpu.arg(2)), tmAt(cpu, cpu.arg(3)));
        if (out.size() >= cpu.arg(1))
            return 0u;
        cpu.writeString(cpu.arg(0), out, cpu.arg(1));
        return uint32_t(out.size());
    });
    provideCdecl("wcsftime", [](Cpu &cpu) {
        const std::string out = timeText(wideString(cpu, cpu.arg(2)), tmAt(cpu, cpu.arg(3)));
        return out.size() < cpu.arg(1) && writeWide(cpu, cpu.arg(0), out, cpu.arg(1)) ? uint32_t(out.size()) : 0u;
    });
    for (const auto &[name, format] : {std::pair{"_strdate", "%m/%d/%y"}, {"_strtime", "%H:%M:%S"}})
        provideCdecl(name, [this, of = format](Cpu &cpu) {
            cpu.writeString(cpu.arg(0), timeText(of, p.localTime(p.date())), 9);
            return cpu.arg(0);
        });
    // struct _timeb: the time, milliseconds, minutes west, whether summer time.
    const auto stamp = [this, zone](Cpu &cpu, uint32_t timeSize) {
        const auto since = std::chrono::system_clock::now().time_since_epoch();
        const uint64_t ms = p.fixedDate
                                ? uint64_t(p.fixedDate) * 1000 + p.milliseconds()
                                : uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(since).count());
        const uint32_t out = cpu.arg(0);
        cpu.write32(out, uint32_t(ms / 1000));
        if (timeSize == 8)
            cpu.write32(out + 4, uint32_t(ms / 1000 >> 32));
        cpu.write16(out + timeSize, uint16_t(ms % 1000));
        cpu.write16(out + timeSize + 2, uint16_t(int32_t(cpu.read32(zone)) / 60));
        cpu.write16(out + timeSize + 4, 0);
        return 0u;
    };
    provideCdecl("_ftime", [stamp](Cpu &cpu) { return stamp(cpu, 4); });
    provideCdecl("_ftime64", [stamp](Cpu &cpu) { return stamp(cpu, 8); });
}

} // namespace reluva::x86
