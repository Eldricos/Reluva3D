// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WINMM's multimedia file I/O (mmio), as Microsoft documents it: files of
// RIFF chunks read by name, with the buffer a program may read straight
// from (mmioGetInfo, mmioAdvance, mmioSetInfo). Files are only read.

#include "emulation/x86/win32.h"

#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kCannotOpen = 257;    // MMIOERR_CANNOTOPEN
constexpr uint32_t kChunkNotFound = 265; // MMIOERR_CHUNKNOTFOUND
constexpr uint32_t kCannotRead = 259;    // MMIOERR_CANNOTREAD
constexpr uint32_t kCannotSeek = 261;    // MMIOERR_CANNOTSEEK
constexpr uint32_t kInvalidHandle = 5;   // MMSYSERR_INVALHANDLE
constexpr uint32_t kAllocBuffer = 0x10000;
constexpr uint32_t kFindChunk = 0x10;
constexpr uint32_t kFindRiff = 0x20;
constexpr uint32_t kFindList = 0x40;
constexpr uint32_t kRiff = 0x46464952; // "RIFF"
constexpr uint32_t kList = 0x5453494c; // "LIST"
constexpr uint32_t kDefaultBuffer = 8192;

// MMIOINFO's fields, by offset.
constexpr uint32_t kInfoBufferSize = 20;
constexpr uint32_t kInfoBuffer = 24;
constexpr uint32_t kInfoNext = 28;
constexpr uint32_t kInfoEndRead = 32;
constexpr uint32_t kInfoEndWrite = 36;
constexpr uint32_t kInfoBufferOffset = 40;
constexpr uint32_t kInfoDiskOffset = 44;
constexpr uint32_t kInfoHandle = 64;
constexpr uint32_t kInfoSize = 72;

// One open file: the process's handle, the place reads go on from, and the
// buffer in the program's memory, if it has one.
struct MmioFile {
    uint32_t file = 0;
    uint32_t buffer = 0;
    uint32_t bufferSize = 0;
    uint32_t bufferOffset = 0; // the file's offset of the buffer's first byte
    uint32_t filled = 0;       // bytes read into the buffer
    uint32_t next = 0;         // the buffer's next byte to be read, from its start
    uint32_t place() const { return bufferOffset + next; }
};

// Bytes into the program's memory (a native may write it directly).
void put(Cpu &c, uint32_t to, const uint8_t *bytes, uint32_t size) {
    if (size && c.valid(to, size))
        std::memcpy(&c.memory()[to], bytes, size);
}

} // namespace

void Win32Process::addMmioStandIns() {
    const char *w = "WINMM.dll";
    auto files = std::make_shared<std::map<uint32_t, MmioFile>>();
    auto nextHandle = std::make_shared<uint32_t>(0x6d6d0000);
    const auto find = [files](uint32_t handle) -> MmioFile * {
        auto it = files->find(handle);
        return it == files->end() ? nullptr : &it->second;
    };
    // The buffer filled from `at` on; false if the file can't be read there.
    const auto fill = [this](Cpu &c, MmioFile &m, uint32_t at) {
        OpenFile *f = file(m.file);
        if (!f || std::fseek(f->file, long(at), SEEK_SET) != 0)
            return false;
        m.bufferOffset = at;
        m.next = 0;
        m.filled = 0;
        if (m.buffer) {
            std::vector<uint8_t> bytes(m.bufferSize);
            m.filled = uint32_t(std::fread(bytes.data(), 1, bytes.size(), f->file));
            put(c, m.buffer, bytes.data(), m.filled);
        }
        return true;
    };
    // Reads `size` bytes from the place reads go on from; how many there were.
    const auto read = [this, fill](Cpu &c, MmioFile &m, uint32_t to, uint32_t size) -> uint32_t {
        OpenFile *f = file(m.file);
        if (!f || std::fseek(f->file, long(m.place()), SEEK_SET) != 0)
            return 0;
        std::vector<uint8_t> bytes(size);
        const uint32_t n = uint32_t(std::fread(bytes.data(), 1, size, f->file));
        put(c, to, bytes.data(), n);
        if (fileRead && n)
            fileRead(n);
        fill(c, m, m.place() + n);
        return n;
    };
    // MMIOINFO from the file, and back.
    const auto putInfo = [](Cpu &c, const MmioFile &m, uint32_t handle, uint32_t info) {
        c.write32(info + kInfoBufferSize, m.bufferSize);
        c.write32(info + kInfoBuffer, m.buffer);
        c.write32(info + kInfoNext, m.buffer + m.next);
        c.write32(info + kInfoEndRead, m.buffer + m.filled);
        c.write32(info + kInfoEndWrite, m.buffer + m.bufferSize);
        c.write32(info + kInfoBufferOffset, m.bufferOffset);
        c.write32(info + kInfoDiskOffset, m.bufferOffset + m.filled);
        c.write32(info + kInfoHandle, handle);
    };

    // mmioOpenA(name, info, flags): only reading; MMIO_ALLOCBUF gives a buffer.
    stdcall(w, "mmioOpenA", 3, [this, files, nextHandle, fill](Cpu &c) {
        const uint32_t info = c.arg(1);
        const uint32_t flags = c.arg(2);
        const uint32_t handle = c.arg(0) ? openFile(c.string(c.arg(0)), "rb") : 0;
        if (!handle) {
            if (info && c.valid(info, kInfoSize))
                c.write32(info + 12, kCannotOpen); // wErrorRet
            return 0u;
        }
        MmioFile m;
        m.file = handle;
        if (flags & kAllocBuffer) {
            const uint32_t asked = info && c.valid(info, kInfoSize) ? c.read32(info + kInfoBufferSize) : 0;
            m.bufferSize = asked ? asked : kDefaultBuffer;
            m.buffer = _arena->alloc(m.bufferSize);
        }
        fill(c, m, 0);
        const uint32_t h = (*nextHandle)++;
        (*files)[h] = m;
        return h;
    });
    stdcall(w, "mmioClose", 2, [this, files](Cpu &c) {
        auto it = files->find(c.arg(0));
        if (it == files->end())
            return kInvalidHandle;
        closeFile(it->second.file);
        if (it->second.buffer)
            _arena->free(it->second.buffer);
        files->erase(it);
        return 0u;
    });
    stdcall(w, "mmioRead", 3, [find, read](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        if (!m || !c.valid(c.arg(1), c.arg(2)))
            return 0xffffffffu;
        return read(c, *m, c.arg(1), c.arg(2));
    });
    // mmioSeek(handle, offset, origin): SEEK_SET, SEEK_CUR or SEEK_END; the new place.
    stdcall(w, "mmioSeek", 3, [this, find, fill](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        OpenFile *f = m ? file(m->file) : nullptr;
        if (!f)
            return 0xffffffffu;
        int64_t base = 0;
        if (c.arg(2) == 1) {
            base = m->place();
        } else if (c.arg(2) == 2) {
            std::fseek(f->file, 0, SEEK_END);
            base = std::ftell(f->file);
        }
        const int64_t at = base + int32_t(c.arg(1));
        if (at < 0 || !fill(c, *m, uint32_t(at)))
            return 0xffffffffu;
        return uint32_t(at);
    });
    // mmioDescend(handle, chunk, parent, flags): into the next chunk, or the
    // next of the id (or RIFF or LIST form) asked, within the parent.
    stdcall(w, "mmioDescend", 4, [find, read](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        const uint32_t chunk = c.arg(1);
        const uint32_t parent = c.arg(2);
        const uint32_t flags = c.arg(3);
        if (!m || !c.valid(chunk, 20))
            return kInvalidHandle;
        const uint32_t end = parent && c.valid(parent, 20) ? c.read32(parent + 12) + c.read32(parent + 4) : 0xffffffffu;
        const uint32_t wantedId = c.read32(chunk);
        const uint32_t wantedType = c.read32(chunk + 8);
        for (;;) {
            const uint32_t start = m->place();
            if (start + 8 > end)
                return kChunkNotFound;
            uint32_t header[3] = {};
            const uint32_t scratch = c.reg[Cpu::ESP] - 64; // below the stack's top, for the header
            if (read(c, *m, scratch, 8) != 8)
                return kChunkNotFound;
            header[0] = c.read32(scratch);
            header[1] = c.read32(scratch + 4);
            const bool form = header[0] == kRiff || header[0] == kList;
            if (form) {
                if (read(c, *m, scratch, 4) != 4)
                    return kChunkNotFound;
                header[2] = c.read32(scratch);
            }
            // A form type of 0 is any: Wheel of Fortune 2003 looks for its
            // movies' RIFF with "AVI " in the id instead (0x430b5b).
            const bool type = wantedType == 0 || header[2] == wantedType;
            const bool wanted = (flags & kFindRiff)    ? header[0] == kRiff && type
                                : (flags & kFindList)  ? header[0] == kList && type
                                : (flags & kFindChunk) ? header[0] == wantedId
                                                       : true;
            if (wanted) {
                c.write32(chunk, header[0]);
                c.write32(chunk + 4, header[1]);
                c.write32(chunk + 8, form ? header[2] : 0);
                c.write32(chunk + 12, start + 8);
                c.write32(chunk + 16, 0);
                return 0u;
            }
            // Past it, its size even.
            const uint32_t after = start + 8 + header[1] + (header[1] & 1);
            m->next = 0;
            m->bufferOffset = after;
            m->filled = 0;
        }
    });
    // mmioAscend(handle, chunk, flags): to just past the chunk, its size even.
    stdcall(w, "mmioAscend", 3, [find, fill](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        if (!m || !c.valid(c.arg(1), 20))
            return kInvalidHandle;
        const uint32_t size = c.read32(c.arg(1) + 4);
        return fill(c, *m, c.read32(c.arg(1) + 12) + size + (size & 1)) ? 0u : kCannotSeek;
    });
    // mmioGetInfo(handle, info, flags), and mmioSetInfo(handle, info, flags)
    // taking back how far the program read the buffer.
    stdcall(w, "mmioGetInfo", 3, [find, putInfo](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        if (!m || !c.valid(c.arg(1), kInfoSize))
            return kInvalidHandle;
        for (uint32_t i = 0; i < kInfoSize; i += 4)
            c.write32(c.arg(1) + i, 0);
        putInfo(c, *m, c.arg(0), c.arg(1));
        return 0u;
    });
    stdcall(w, "mmioSetInfo", 3, [find](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        if (!m || !c.valid(c.arg(1), kInfoSize))
            return kInvalidHandle;
        const uint32_t next = c.read32(c.arg(1) + kInfoNext);
        if (m->buffer && next >= m->buffer && next <= m->buffer + m->filled)
            m->next = next - m->buffer;
        return 0u;
    });
    // mmioAdvance(handle, info, flags): the buffer read on from where the
    // program got to (its pchNext); only MMIO_READ.
    stdcall(w, "mmioAdvance", 3, [find, fill, putInfo](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        if (!m || !m->buffer)
            return kInvalidHandle;
        const uint32_t info = c.arg(1);
        if (info && c.valid(info, kInfoSize)) {
            const uint32_t next = c.read32(info + kInfoNext);
            if (next >= m->buffer && next <= m->buffer + m->filled)
                m->next = next - m->buffer;
        }
        if (!fill(c, *m, m->place()))
            return kCannotRead;
        if (info && c.valid(info, kInfoSize))
            putInfo(c, *m, c.arg(0), info);
        return 0u;
    });
}

} // namespace reluva::x86
