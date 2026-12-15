// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WINMM's multimedia file functions (mmio), as Microsoft documents them:
// files opened for reading, with RIFF chunks found and left. A program's own
// I/O procedure and memory files aren't stood in for: opening one fails.

#include "emulation/x86/win32.h"

#include <cstdio>
#include <string>

namespace reluva::x86 {

namespace {

constexpr uint32_t kMmioReadWrite = 0x3; // MMIO_WRITE | MMIO_READWRITE
constexpr uint32_t kMmioCreate = 0x1000;
constexpr uint32_t kMmioDelete = 0x200;
constexpr uint32_t kMmioParse = 0x100;
constexpr uint32_t kFindChunk = 0x10;
constexpr uint32_t kFindRiff = 0x20;
constexpr uint32_t kFindList = 0x40;
constexpr uint32_t kErrFileNotFound = 257;  // MMIOERR_FILENOTFOUND
constexpr uint32_t kErrCannotSeek = 263;    // MMIOERR_CANNOTSEEK
constexpr uint32_t kErrChunkNotFound = 265; // MMIOERR_CHUNKNOTFOUND
constexpr uint32_t kErrUnbuffered = 266;    // MMIOERR_UNBUFFERED: what it can't do here
constexpr uint32_t kMmioInfoSize = 72;
constexpr uint32_t kRiff = 0x46464952; // "RIFF"
constexpr uint32_t kList = 0x5453494c; // "LIST"

} // namespace

void Win32Process::addMmioStandIns() {
    const char *w = "WINMM.dll";
    // mmioOpenA(name, MMIOINFO *, flags): an MMIOINFO's error at 12. Only
    // reading; a program's I/O procedure (at 4 and 8) or buffer (at 24) is
    // refused.
    stdcall(w, "mmioOpenA", 3, [this](Cpu &c) {
        const uint32_t info = c.arg(1) && c.valid(c.arg(1), kMmioInfoSize) ? c.arg(1) : 0;
        const auto fail = [&](uint32_t error) {
            if (info)
                c.write32(info + 12, error);
            return 0u;
        };
        if (info && (c.read32(info + 4) || c.read32(info + 8) || c.read32(info + 24)))
            return fail(kErrUnbuffered);
        if (!c.arg(0) || (c.arg(2) & (kMmioReadWrite | kMmioCreate | kMmioDelete | kMmioParse)))
            return fail(kErrUnbuffered);
        const uint32_t h = openFile(c.string(c.arg(0)), "rb");
        if (!h)
            return fail(kErrFileNotFound);
        if (info)
            c.write32(info + 12, 0);
        return h;
    });
    stdcall(w, "mmioClose", 2, [this](Cpu &c) { return closeFile(c.arg(0)) ? 0u : kErrFileNotFound; });
    stdcall(w, "mmioRead", 3, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        if (!f || !c.valid(c.arg(1), c.arg(2)))
            return 0xffffffffu;
        const size_t n = std::fread(c.memory().data() + c.arg(1), 1, c.arg(2), f->file);
        if (fileRead && n)
            fileRead(uint32_t(n));
        return uint32_t(n);
    });
    // mmioSeek(handle, offset, SEEK_SET 0, SEEK_CUR 1 or SEEK_END 2): where
    // it is after, or -1.
    stdcall(w, "mmioSeek", 3, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        static const int kWhence[3] = {SEEK_SET, SEEK_CUR, SEEK_END};
        if (!f || c.arg(2) > 2 || std::fseek(f->file, int32_t(c.arg(1)), kWhence[c.arg(2)]) != 0)
            return 0xffffffffu;
        return uint32_t(std::ftell(f->file));
    });
    // mmioDescend(handle, MMCKINFO *chunk, const MMCKINFO *parent, flags):
    // MMCKINFO is the id, size, form type, where the data starts, and flags.
    // From where the file is, it reads chunks until one is what the flags
    // ask for (any, without them), within the parent's data; the file is
    // then at the chunk's data, past a RIFF's or LIST's form type.
    stdcall(w, "mmioDescend", 4, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        const uint32_t chunk = c.arg(1);
        const uint32_t parent = c.arg(2) && c.valid(c.arg(2), 20) ? c.arg(2) : 0;
        const uint32_t flags = c.arg(3);
        if (!f || !chunk || !c.valid(chunk, 20))
            return kErrChunkNotFound;
        const long end = parent ? long(c.read32(parent + 12)) + long(c.read32(parent + 4)) : -1;
        const uint32_t wantedId = c.read32(chunk);
        const uint32_t wantedType = c.read32(chunk + 8);
        while (true) {
            const long at = std::ftell(f->file);
            if (end >= 0 && at + 8 > end)
                return kErrChunkNotFound;
            uint32_t header[3] = {};
            if (std::fread(header, 4, 2, f->file) != 2)
                return kErrChunkNotFound;
            const bool form = header[0] == kRiff || header[0] == kList;
            if (form && std::fread(&header[2], 4, 1, f->file) != 1)
                return kErrChunkNotFound;
            // A form type of 0 is any: Wheel of Fortune 2003 looks for its
            // movies' RIFF with "AVI " in the id instead (0x430b5b).
            const bool type = wantedType == 0 || header[2] == wantedType;
            bool found = true;
            if (flags & kFindRiff)
                found = header[0] == kRiff && type;
            else if (flags & kFindList)
                found = header[0] == kList && type;
            else if (flags & kFindChunk)
                found = header[0] == wantedId;
            if (found) {
                c.write32(chunk, header[0]);
                c.write32(chunk + 4, header[1]);
                c.write32(chunk + 8, form ? header[2] : 0);
                c.write32(chunk + 12, uint32_t(at + 8));
                c.write32(chunk + 16, 0);
                return 0u;
            }
            if (std::fseek(f->file, at + 8 + long(header[1] + (header[1] & 1)), SEEK_SET) != 0)
                return kErrChunkNotFound;
        }
    });
    // mmioAscend(handle, MMCKINFO *chunk, flags): to past the chunk's data,
    // and its pad byte.
    stdcall(w, "mmioAscend", 3, [this](Cpu &c) {
        OpenFile *f = file(c.arg(0));
        const uint32_t chunk = c.arg(1);
        if (!f || !chunk || !c.valid(chunk, 20))
            return kErrCannotSeek;
        const uint32_t size = c.read32(chunk + 4);
        const long past = long(c.read32(chunk + 12)) + long(size + (size & 1));
        return std::fseek(f->file, past, SEEK_SET) == 0 ? 0u : kErrCannotSeek;
    });
}

} // namespace reluva::x86
