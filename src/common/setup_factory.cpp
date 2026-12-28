// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/setup_factory.h"

#include "common/bytes.h"
#include "common/dcl.h"
#include "common/fs.h"
#include "common/zip.h"

#include <algorithm>
#include <string_view>

namespace reluva {

namespace {

// After the Windows program: the mark, then how many files the installer has for itself.
constexpr uint8_t kMark[8] = {0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7};
// No file of an installer comes near this, so a damaged size can't take the memory.
constexpr uint32_t kMostBytes = 256u << 20;

/** A read position in bytes; reads past the end give 0 and are remembered. */
class Cursor {
public:
    Cursor(const std::vector<uint8_t> &data, size_t at) : _data(data), _at(at) {}

    bool failed() const { return _failed; }
    size_t at() const { return _at; }

    const uint8_t *take(size_t n) {
        if (_failed || n > _data.size() - std::min(_at, _data.size())) {
            _failed = true;
            return nullptr;
        }
        const uint8_t *p = _data.data() + _at;
        _at += n;
        return p;
    }
    void skip(size_t n) { take(n); }
    unsigned u8() {
        const uint8_t *p = take(1);
        return p ? *p : 0;
    }
    unsigned u16() {
        const uint8_t *p = take(2);
        return p ? readLE16(p) : 0;
    }
    uint32_t u32() {
        const uint8_t *p = take(4);
        return p ? readLE32(p) : 0;
    }
    std::string string() {
        const size_t n = u8();
        const uint8_t *p = take(n);
        return p ? std::string(p, p + n) : std::string();
    }

private:
    const std::vector<uint8_t> &_data;
    size_t _at;
    bool _failed = false;
};

/** Where the program's last section ends; 0 if it isn't a Windows program. */
size_t programEnd(const std::vector<uint8_t> &d) {
    if (d.size() < 0x40 || d[0] != 'M' || d[1] != 'Z')
        return 0;
    const size_t pe = readLE32(&d[0x3c]);
    if (pe > d.size() || d.size() - pe < 24 || readBE32(&d[pe]) != 0x50450000)
        return 0;
    const size_t sections = pe + 24 + readLE16(&d[pe + 20]);
    size_t end = 0;
    for (size_t i = 0; i < readLE16(&d[pe + 6]); ++i) {
        const size_t s = sections + i * 40;
        if (s + 40 > d.size())
            return 0;
        end = std::max(end, size_t(readLE32(&d[s + 20])) + readLE32(&d[s + 16]));
    }
    return end;
}

Error unpack(Cursor &in, const std::string &name, uint32_t packed, uint32_t size, uint32_t crc, bool stored,
             std::vector<uint8_t> &out) {
    const uint8_t *data = in.take(packed);
    if (!data)
        return Error::fail("The installer is cut short at " + name);
    out.clear();
    if (stored)
        out.assign(data, data + packed);
    else if (packed > 0 && !decompressDCL(data, packed, out, size))
        return Error::fail("The installer's " + name + " is damaged");
    if (crc32(out.data(), out.size()) != crc)
        return Error::fail("The installer's " + name + " doesn't match its CRC");
    return Error::success();
}

/** One of the files installed, from the installer's own list. */
struct Entry {
    std::string path;
    bool inApplication = false; // goes under %AppDir%
    uint32_t size = 0;
    uint32_t packed = 0;
    uint32_t crc = 0;
    bool stored = false;
};

/**
 * Reads the list (an MFC archive of CFileInfo objects) as far as the files
 * packed in the installer go: those left on the CD follow them.
 */
Error readList(const std::vector<uint8_t> &data, std::vector<Entry> &out) {
    constexpr std::string_view kClass = "CFileInfo";
    Cursor in(data, 0);
    const unsigned count = in.u16();
    in.skip(4); // MFC's mark for a class not met yet, and its version
    const size_t length = in.u16();
    const uint8_t *name = in.take(length);
    if (!name || std::string(name, name + length) != kClass)
        return Error::fail("The installer's list of files isn't of a kind read");
    for (unsigned i = 0; i < count; ++i) {
        if (i > 0)
            in.skip(2); // the class again
        Entry e;
        in.string(); // the author's own path
        const std::string file = in.string();
        in.string();
        in.string();
        if (!in.string().empty())
            return Error::success(); // it's on the CD
        e.size = in.u32();
        in.skip(38); // attributes, dates and a version
        std::string folder = in.string();
        in.skip(5);
        in.string(); // the Start menu's name for it
        in.skip(9);
        in.string();
        in.skip(21);
        if (in.u16() != 0)
            return Error::fail("The installer's list has conditions, which aren't read");
        e.packed = in.u32();
        e.crc = in.u32();
        e.stored = in.u8() != 0;
        in.skip(36);
        if (in.failed() || e.size > kMostBytes)
            return Error::fail("The installer's list of files is damaged");
        std::replace(folder.begin(), folder.end(), '\\', '/');
        constexpr std::string_view kApplication = "%AppDir%";
        e.inApplication = folder.rfind(kApplication, 0) == 0;
        e.path = e.inApplication ? folder.substr(kApplication.size()) + "/" + file : file;
        e.path.erase(0, e.path.find_first_not_of('/'));
        out.push_back(std::move(e));
    }
    return Error::success();
}

} // namespace

Error unpackSetupFactory(const std::vector<uint8_t> &program, std::vector<SetupFactoryFile> &out) {
    out.clear();
    const size_t end = programEnd(program);
    Cursor in(program, end);
    const uint8_t *mark = end ? in.take(sizeof kMark) : nullptr;
    if (!mark || !std::equal(kMark, kMark + sizeof kMark, mark))
        return Error::fail("Not a Setup Factory installer");
    std::vector<uint8_t> list;
    std::vector<uint8_t> data;
    const uint32_t own = in.u32();
    for (uint32_t i = 0; i < own && !in.failed(); ++i) {
        const uint8_t *raw = in.take(16);
        const std::string name = raw ? std::string(raw, std::find(raw, raw + 16, uint8_t(0))) : std::string();
        const uint32_t packed = in.u32();
        const uint32_t crc = in.u32();
        if (fs::toLower(name) != "irsetup.dat") {
            in.skip(packed);
            continue;
        }
        if (Error err = unpack(in, name, packed, kMostBytes, crc, false, list))
            return err;
    }
    std::vector<Entry> entries;
    if (Error err = readList(list, entries))
        return err;
    for (const Entry &e : entries) {
        if (Error err = unpack(in, e.path, e.packed, e.size, e.crc, e.stored, data))
            return err;
        if (data.size() != e.size)
            return Error::fail("The installer's " + e.path + " isn't the size it says");
        if (e.inApplication)
            out.push_back({e.path, data});
    }
    return Error::success();
}

} // namespace reluva
