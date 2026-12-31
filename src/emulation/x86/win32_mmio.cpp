// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WINMM's multimedia file I/O (mmio), as Microsoft documents it: files of
// RIFF chunks read by name, with the buffer a program may read straight
// from (mmioGetInfo, mmioAdvance, mmioSetInfo). Files are only read. A
// program may install an I/O procedure of its own, which then answers for
// the files inside those of its type ("game.pak+title.bmp").

#include "emulation/x86/win32.h"

#include <cstddef>
#include <cstdio>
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

constexpr uint32_t kError = 0xffffffffu; // a read's, or a seek's

// What an I/O procedure is asked (MMIOM_).
constexpr uint32_t kAskRead = 0;
constexpr uint32_t kAskSeek = 2;
constexpr uint32_t kAskOpen = 3;
constexpr uint32_t kAskClose = 4;

// MMIOINFO's fields, by offset.
constexpr uint32_t kInfoType = 4;
constexpr uint32_t kInfoProcedure = 8;
constexpr uint32_t kInfoError = 12;
constexpr uint32_t kInfoBufferSize = 20;
constexpr uint32_t kInfoBuffer = 24;
constexpr uint32_t kInfoNext = 28;
constexpr uint32_t kInfoEndRead = 32;
constexpr uint32_t kInfoEndWrite = 36;
constexpr uint32_t kInfoBufferOffset = 40;
constexpr uint32_t kInfoDiskOffset = 44;
constexpr uint32_t kInfoHandle = 68; // after three words of the procedure's and two reserved
constexpr uint32_t kInfoSize = 72;

// One open file: the process's handle, or the procedure that answers for it
// and the MMIOINFO it's given each time, in the program's memory; the place
// reads go on from; and the buffer in the program's memory, if it has one.
struct MmioFile {
    uint32_t file = 0;
    uint32_t procedure = 0;
    uint32_t info = 0;
    uint32_t at = 0; // where the procedure's next read is from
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

// The type of file a name like "game.pak+title.bmp" asks the procedure of:
// its extension in capitals, padded with spaces, as a FOURCC; 0 for others.
uint32_t typeOf(const std::string &name) {
    const size_t plus = name.rfind('+');
    const size_t dot = plus == std::string::npos ? plus : name.rfind('.', plus);
    if (dot == std::string::npos || plus - dot - 1 > 4)
        return 0;
    uint32_t type = 0;
    for (size_t i = 0; i < 4; ++i) {
        const char letter = dot + 1 + i < plus ? name[dot + 1 + i] : ' ';
        type |= uint32_t(uint8_t(letter >= 'a' && letter <= 'z' ? letter - 'a' + 'A' : letter)) << (8 * i);
    }
    return type;
}

} // namespace

struct Win32Process::Mmio {
    std::map<uint32_t, MmioFile> files;
    uint32_t nextHandle = 0x6d6d0000;
    struct Procedure {
        uint32_t type = 0;
        uint32_t address = 0;
    };
    std::vector<Procedure> procedures; // the last installed first asked

    MmioFile *find(uint32_t handle) {
        const auto it = files.find(handle);
        return it == files.end() ? nullptr : &it->second;
    }
    uint32_t procedureOf(uint32_t type) const {
        for (auto it = procedures.rbegin(); type && it != procedures.rend(); ++it)
            if (it->type == type)
                return it->address;
        return 0;
    }
    static uint32_t ask(Cpu &c, const MmioFile &m, uint32_t message, uint32_t first, uint32_t second) {
        uint32_t result = 0;
        if (const Error e = c.call(m.procedure, {m.info, message, first, second}, result))
            c.abort("mmio procedure: " + e.message);
        return result;
    }
};

void Win32Process::addMmioStandIns() {
    const char *w = "WINMM.dll";
    _mmio = std::make_shared<Mmio>();
    const auto find = [this](uint32_t handle) { return _mmio->find(handle); };
    // The next read from `at` on; false if there's no reading there.
    const auto moveTo = [this](Cpu &c, MmioFile &m, uint32_t at) {
        if (m.procedure) {
            if (m.at != at)
                m.at = Mmio::ask(c, m, kAskSeek, at, SEEK_SET);
            return m.at == at;
        }
        OpenFile *f = file(m.file);
        return f && std::fseek(f->file, long(at), SEEK_SET) == 0;
    };
    const auto readOn = [this](Cpu &c, MmioFile &m, uint32_t to, uint32_t size) -> uint32_t {
        if (m.procedure) {
            const uint32_t n = size ? Mmio::ask(c, m, kAskRead, to, size) : 0;
            m.at += n <= size ? n : 0;
            return n <= size ? n : 0; // more is an error's -1
        }
        std::vector<uint8_t> bytes(size);
        const uint32_t n = uint32_t(std::fread(bytes.data(), 1, size, file(m.file)->file));
        put(c, to, bytes.data(), n);
        return n;
    };
    // The buffer filled from `at` on; false if the file can't be read there.
    const auto fill = [moveTo, readOn](Cpu &c, MmioFile &m, uint32_t at) {
        if (!moveTo(c, m, at))
            return false;
        m.bufferOffset = at;
        m.next = 0;
        m.filled = m.buffer ? readOn(c, m, m.buffer, m.bufferSize) : 0;
        return true;
    };
    // Reads `size` bytes from the place reads go on from; how many there were.
    const auto read = [moveTo, readOn, fill](Cpu &c, MmioFile &m, uint32_t to, uint32_t size) -> uint32_t {
        if (!moveTo(c, m, m.place()))
            return 0;
        const uint32_t n = readOn(c, m, to, size);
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

    // mmioOpenA(name, info, flags): only reading; MMIO_ALLOCBUF gives a
    // buffer. An installed procedure is given the whole name.
    stdcall(w, "mmioOpenA", 3, [this, fill](Cpu &c) {
        const uint32_t info = c.arg(1);
        const uint32_t flags = c.arg(2);
        uint32_t h = 0;
        const std::string name = c.arg(0) ? c.string(c.arg(0)) : std::string();
        MmioFile m;
        uint32_t error = kCannotOpen;
        const uint32_t asked = info && c.valid(info, kInfoSize) ? c.read32(info + kInfoType) : 0;
        const uint32_t type = asked ? asked : typeOf(name);
        if (const uint32_t procedure = _mmio->procedureOf(type)) {
            // Taken now: another thread may open a file while the procedure runs.
            h = _mmio->nextHandle++;
            m.procedure = procedure;
            m.info = _arena->alloc(kInfoSize);
            for (uint32_t i = 0; i < kInfoSize; i += 4)
                c.write32(m.info + i, 0);
            c.write32(m.info, flags);
            c.write32(m.info + kInfoType, type);
            c.write32(m.info + kInfoProcedure, procedure);
            c.write32(m.info + kInfoHandle, h);
            error = Mmio::ask(c, m, kAskOpen, c.arg(0), 0);
            if (error) {
                _arena->free(m.info);
                m.info = 0;
            }
        } else {
            m.file = name.empty() ? 0 : openFile(name, "rb");
        }
        if (!m.file && !m.info) {
            if (info && c.valid(info, kInfoSize))
                c.write32(info + kInfoError, error);
            return 0u;
        }
        if (flags & kAllocBuffer) {
            const uint32_t size = info && c.valid(info, kInfoSize) ? c.read32(info + kInfoBufferSize) : 0;
            m.bufferSize = size ? size : kDefaultBuffer;
            m.buffer = _arena->alloc(m.bufferSize);
        }
        fill(c, m, 0);
        if (!h)
            h = _mmio->nextHandle++;
        _mmio->files[h] = m;
        return h;
    });
    stdcall(w, "mmioClose", 2, [this](Cpu &c) {
        auto it = _mmio->files.find(c.arg(0));
        if (it == _mmio->files.end())
            return kInvalidHandle;
        const MmioFile m = it->second;
        _mmio->files.erase(it);
        uint32_t result = 0;
        if (m.procedure) {
            result = Mmio::ask(c, m, kAskClose, c.arg(1), 0);
            _arena->free(m.info);
        } else {
            closeFile(m.file);
        }
        if (m.buffer)
            _arena->free(m.buffer);
        return result;
    });
    stdcall(w, "mmioRead", 3, [find, read](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        if (!m || !c.valid(c.arg(1), c.arg(2)))
            return kError;
        return read(c, *m, c.arg(1), c.arg(2));
    });
    // mmioSeek(handle, offset, origin): SEEK_SET, SEEK_CUR or SEEK_END; the new place.
    stdcall(w, "mmioSeek", 3, [this, find, fill](Cpu &c) -> uint32_t {
        MmioFile *m = find(c.arg(0));
        if (m && m->procedure && c.arg(2) == 2) { // only it knows where the end is
            m->at = Mmio::ask(c, *m, kAskSeek, c.arg(1), SEEK_END);
            return m->at != kError && fill(c, *m, m->at) ? m->place() : kError;
        }
        OpenFile *f = m ? file(m->file) : nullptr;
        if (!f && (!m || !m->procedure))
            return kError;
        int64_t base = 0;
        if (c.arg(2) == 1) {
            base = m->place();
        } else if (c.arg(2) == 2) {
            std::fseek(f->file, 0, SEEK_END);
            base = std::ftell(f->file);
        }
        const int64_t at = base + int32_t(c.arg(1));
        if (at < 0 || !fill(c, *m, uint32_t(at)))
            return kError;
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
            const bool wanted = (flags & kFindRiff)    ? header[0] == kRiff && header[2] == wantedType
                                : (flags & kFindList)  ? header[0] == kList && header[2] == wantedType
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

void Win32Process::addMmioProcedures() {
    const char *w = "WINMM.dll";
    // mmioInstallIOProcA(type, procedure, flags): installed, or by its type
    // removed or found (neither flag); its address, or 0.
    addMissing(w, "mmioInstallIOProcA", 3, [this](Cpu &c) {
        constexpr uint32_t kInstall = 0x10000; // MMIO_INSTALLPROC
        constexpr uint32_t kRemove = 0x20000;  // MMIO_REMOVEPROC
        const uint32_t type = c.arg(0);
        const uint32_t address = c.arg(1);
        auto &all = _mmio->procedures;
        if (c.arg(2) & kInstall) {
            if (address)
                all.push_back({type, address});
            return address;
        }
        const uint32_t found = _mmio->procedureOf(type);
        if (c.arg(2) & kRemove)
            for (size_t i = all.size(); i-- > 0;)
                if (all[i].type == type) {
                    all.erase(all.begin() + std::ptrdiff_t(i));
                    break;
                }
        return found;
    });
    // A message of the program's own to its procedure.
    addMissing(w, "mmioSendMessage", 4, [this](Cpu &c) {
        const MmioFile *m = _mmio->find(c.arg(0));
        return m && m->procedure ? Mmio::ask(c, *m, c.arg(1), c.arg(2), c.arg(3)) : 0u;
    });
}

} // namespace reluva::x86
