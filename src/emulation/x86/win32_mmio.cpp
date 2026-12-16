// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WINMM's buffered file I/O (mmio), as Microsoft documents it: a file
// read, or memory (FOURCC_MEM), walked by RIFF chunks. A file is read
// whole into a buffer in the program's memory when it's opened, so the
// direct-buffer calls (mmioGetInfo, mmioAdvance, mmioSetInfo) hand out
// that buffer; files are only read.

#include "emulation/x86/win32.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kMemory = 0x204d454d;             // FOURCC_MEM, "MEM "
constexpr uint32_t kRiff = 0x46464952;               // "RIFF"
constexpr uint32_t kList = 0x5453494c;               // "LIST"
constexpr uint32_t kCannotSeek = 264;                // MMIOERR_CANNOTSEEK
constexpr uint32_t kChunkNotFound = 265;             // MMIOERR_CHUNKNOTFOUND
constexpr uint32_t kCannotOpen = 257;                // MMIOERR_CANNOTOPEN
constexpr uint32_t kInvalidHandle = 5;               // MMSYSERR_INVALHANDLE
constexpr uint32_t kFindChunk = 0x10;                // MMIO_FINDCHUNK
constexpr uint32_t kFindRiff = 0x20;                 // MMIO_FINDRIFF
constexpr uint32_t kFindList = 0x40;                 // MMIO_FINDLIST
constexpr uint32_t kDirty = 0x10000000;              // MMIO_DIRTY
constexpr uint32_t kInfoSize = 72;                   // MMIOINFO
constexpr uint32_t kWriteModes = 0x1 | 0x2;          // MMIO_WRITE, MMIO_READWRITE
constexpr uint32_t kCreateOrDelete = 0x1000 | 0x200; // MMIO_CREATE, MMIO_DELETE

struct MmioFile : KernelObject {
    uint32_t buffer = 0; // the file's bytes, in the program's memory
    uint32_t size = 0;
    uint32_t at = 0;    // the read position
    bool owned = false; // the buffer is ours to free (not FOURCC_MEM's)
};

} // namespace

void Win32Process::addMmioStandIns() {
    const char *w = "WINMM.dll";
    auto close = [this](uint32_t handle) {
        const auto f = object<MmioFile>(handle);
        if (!f)
            return false;
        if (f->owned)
            _arena->free(f->buffer);
        return closeHandle(handle);
    };
    // mmioOpenA(name, MMIOINFO*, flags): a handle, or 0 with the error in
    // the MMIOINFO's wErrorRet.
    stdcall(w, "mmioOpenA", 3, [this](Cpu &c) {
        const uint32_t info = c.arg(1);
        const uint32_t flags = c.arg(2);
        auto fail = [&](uint32_t error) {
            if (info && c.valid(info, kInfoSize))
                c.write32(info + 12, error);
            return 0u;
        };
        if (flags & (kWriteModes | kCreateOrDelete))
            return fail(kCannotOpen);
        auto f = std::make_shared<MmioFile>();
        if (info && c.valid(info, kInfoSize) && c.read32(info + 4) == kMemory) {
            f->size = c.read32(info + 20);
            f->buffer = c.read32(info + 24);
            if (!f->size || !c.valid(f->buffer, f->size))
                return fail(kCannotOpen);
        } else {
            const std::string name = c.arg(0) ? c.string(c.arg(0)) : std::string();
            const auto path = hostPath(drivePath(name), false);
            std::ifstream in(path, std::ios::binary);
            if (fileOpened)
                fileOpened(drivePath(name), bool(in));
            if (path.empty() || !in)
                return fail(kCannotOpen);
            const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
            f->size = uint32_t(bytes.size());
            f->buffer = _arena->alloc(std::max(f->size, 1u));
            if (!f->buffer)
                return fail(kCannotOpen);
            std::memcpy(c.memory().data() + f->buffer, bytes.data(), bytes.size());
            f->owned = true;
        }
        if (info && c.valid(info, kInfoSize))
            c.write32(info + 12, 0);
        return addHandle(f);
    });
    stdcall(w, "mmioClose", 2, [close](Cpu &c) { return close(c.arg(0)) ? 0u : kInvalidHandle; });
    // mmioRead(handle, buffer, count): the bytes read, -1 on an error.
    stdcall(w, "mmioRead", 3, [this](Cpu &c) {
        const auto f = object<MmioFile>(c.arg(0));
        if (!f)
            return 0xffffffffu;
        const uint32_t n = std::min(c.arg(2), f->size - f->at);
        if (!c.valid(c.arg(1), n))
            return 0xffffffffu;
        std::memmove(c.memory().data() + c.arg(1), c.memory().data() + f->buffer + f->at, n);
        f->at += n;
        return n;
    });
    // mmioSeek(handle, offset, origin): the new position, -1 past the ends.
    stdcall(w, "mmioSeek", 3, [this](Cpu &c) {
        const auto f = object<MmioFile>(c.arg(0));
        if (!f)
            return 0xffffffffu;
        const int64_t from = c.arg(2) == 1 ? f->at : c.arg(2) == 2 ? f->size : 0; // SEEK_CUR, SEEK_END
        const int64_t to = from + int32_t(c.arg(1));
        if (to < 0 || to > f->size)
            return 0xffffffffu;
        f->at = uint32_t(to);
        return f->at;
    });
    // mmioDescend(handle, MMCKINFO*, parent MMCKINFO*, flags): into the
    // next chunk, or the first with the id (or RIFF or LIST form type)
    // asked, within the parent if one's given. MMCKINFO: ckid, cksize,
    // fccType, dwDataOffset, dwFlags. Left after the chunk's header (and a
    // RIFF or LIST chunk's form type).
    stdcall(w, "mmioDescend", 4, [this](Cpu &c) {
        const auto f = object<MmioFile>(c.arg(0));
        const uint32_t ck = c.arg(1);
        if (!f || !c.valid(ck, 20))
            return kInvalidHandle;
        const uint32_t parent = c.arg(2);
        uint32_t end = f->size;
        if (parent && c.valid(parent, 20))
            end = std::min(end, c.read32(parent + 12) + c.read32(parent + 4));
        const uint32_t flags = c.arg(3);
        const uint32_t wantId = c.read32(ck);
        const uint32_t wantType = c.read32(ck + 8);
        auto read32 = [&](uint32_t at) { return c.read32(f->buffer + at); };
        for (uint32_t at = f->at; at + 8 <= end;) {
            const uint32_t id = read32(at);
            const uint32_t size = read32(at + 4);
            const bool form = id == kRiff || id == kList;
            const uint32_t type = form && at + 12 <= end ? read32(at + 8) : 0;
            bool match = true;
            if (flags & kFindChunk)
                match = id == wantId;
            else if (flags & kFindRiff)
                match = id == kRiff && type == wantType;
            else if (flags & kFindList)
                match = id == kList && type == wantType;
            if (match) {
                c.write32(ck, id);
                c.write32(ck + 4, size);
                c.write32(ck + 8, type);
                c.write32(ck + 12, at + 8);
                c.write32(ck + 16, 0);
                f->at = std::min(f->size, at + (form ? 12 : 8));
                return 0u;
            }
            if (!flags)
                break;
            at += 8 + size + (size & 1);
        }
        return kChunkNotFound;
    });
    // mmioAscend(handle, MMCKINFO*, flags): past the chunk's end (padded
    // to an even size).
    stdcall(w, "mmioAscend", 3, [this](Cpu &c) {
        const auto f = object<MmioFile>(c.arg(0));
        const uint32_t ck = c.arg(1);
        if (!f || !c.valid(ck, 20))
            return kInvalidHandle;
        const uint32_t size = c.read32(ck + 4);
        const uint64_t end = uint64_t(c.read32(ck + 12)) + size + (size & 1);
        if (end > f->size)
            return kCannotSeek;
        f->at = uint32_t(end);
        return 0u;
    });
    // The buffer as the program reads it itself: the whole file, the next
    // byte at the read position.
    auto fillInfo = [](Cpu &c, const MmioFile &f, uint32_t info) {
        std::memset(c.memory().data() + info, 0, kInfoSize);
        c.write32(info + 20, f.size);
        c.write32(info + 24, f.buffer);
        c.write32(info + 28, f.buffer + f.at);
        c.write32(info + 32, f.buffer + f.size);
        c.write32(info + 36, f.buffer + f.size);
        c.write32(info + 44, f.size);
    };
    // mmioGetInfo(handle, MMIOINFO*, flags)
    stdcall(w, "mmioGetInfo", 3, [this, fillInfo](Cpu &c) {
        const auto f = object<MmioFile>(c.arg(0));
        if (!f || !c.valid(c.arg(1), kInfoSize))
            return kInvalidHandle;
        fillInfo(c, *f, c.arg(1));
        c.write32(c.arg(1) + 68, c.arg(0));
        return 0u;
    });
    // mmioSetInfo(handle, MMIOINFO*, flags): the program's reading taken
    // up from where its pchNext got to.
    auto takeUp = [](Cpu &c, MmioFile &f, uint32_t info) {
        const uint32_t next = c.read32(info + 28);
        if (next >= f.buffer && next <= f.buffer + f.size)
            f.at = next - f.buffer;
    };
    stdcall(w, "mmioSetInfo", 3, [this, takeUp](Cpu &c) {
        const auto f = object<MmioFile>(c.arg(0));
        if (!f || !c.valid(c.arg(1), kInfoSize))
            return kInvalidHandle;
        takeUp(c, *f, c.arg(1));
        return 0u;
    });
    // mmioAdvance(handle, MMIOINFO*, flags): the whole file is the buffer,
    // so there's nothing more to read in; past its end the program finds
    // pchNext at pchEndRead.
    stdcall(w, "mmioAdvance", 3, [this, takeUp, fillInfo](Cpu &c) {
        const auto f = object<MmioFile>(c.arg(0));
        const uint32_t info = c.arg(1);
        if (!f || !c.valid(info, kInfoSize))
            return kInvalidHandle;
        if (c.read32(info) & kDirty)
            return 258u; // MMIOERR_CANNOTWRITE
        takeUp(c, *f, info);
        fillInfo(c, *f, info);
        c.write32(info + 68, c.arg(0));
        return 0u;
    });
}

} // namespace reluva::x86
