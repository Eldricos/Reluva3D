// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/exe_image.h"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace reluva::newworlds {

namespace {

uint16_t rd16(const std::vector<uint8_t> &d, size_t o) {
    return o + 2 <= d.size() ? uint16_t(d[o] | d[o + 1] << 8) : 0;
}
uint32_t rd32(const std::vector<uint8_t> &d, size_t o) {
    return uint32_t(rd16(d, o)) | uint32_t(rd16(d, o + 2)) << 16;
}

constexpr uint32_t kCodeFlag = 0x20; // IMAGE_SCN_CNT_CODE
constexpr uint32_t kMaxImage = 64u << 20;

void appendUtf8(std::string &out, uint32_t c) {
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xc0 | c >> 6);
        out += char(0x80 | (c & 0x3f));
    } else {
        out += char(0xe0 | c >> 12);
        out += char(0x80 | (c >> 6 & 0x3f));
        out += char(0x80 | (c & 0x3f));
    }
}

bool printable(uint32_t c) {
    return (c >= 0x20 && c < 0x7f) || c == '\n' || c == '\r' || c == '\t' || (c >= 0xa0 && c <= 0xff);
}

} // namespace

Error ExeImage::load(const std::filesystem::path &path) {
    _sections.clear();
    _image.clear();
    _resources = 0;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Error::fail("Cannot open " + path.string());
    const std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return load(file, path.filename().string());
}

Error ExeImage::load(const std::vector<uint8_t> &file, const std::string &name) {
    _sections.clear();
    _image.clear();
    _resources = 0;
    const std::string where = name + ": ";
    if (file.size() < 0x40 || file[0] != 'M' || file[1] != 'Z')
        return Error::fail(where + "not an executable");
    const uint32_t pe = rd32(file, 0x3c);
    if (pe + 24 > file.size() || rd32(file, pe) != 0x4550 || rd16(file, pe + 4) != 0x14c)
        return Error::fail(where + "not a 32-bit x86 Windows executable");
    const uint16_t count = rd16(file, pe + 6);
    const uint16_t optSize = rd16(file, pe + 20);
    const size_t opt = pe + 24;
    if (rd16(file, opt) != 0x10b)
        return Error::fail(where + "not a PE32 image");
    _base = rd32(file, opt + 28);
    const uint32_t imageSize = rd32(file, opt + 56);
    if (imageSize == 0 || imageSize > kMaxImage)
        return Error::fail(where + "image size out of range");
    _image.assign(imageSize, 0);
    const uint32_t headers = std::min<uint32_t>(rd32(file, opt + 60), uint32_t(file.size()));
    std::copy_n(file.begin(), std::min<size_t>(headers, imageSize), _image.begin());

    size_t s = opt + optSize;
    for (uint16_t i = 0; i < count; ++i, s += 40) {
        if (s + 40 > file.size())
            return Error::fail(where + "section table cut short");
        Section sec;
        sec.name.assign(reinterpret_cast<const char *>(file.data() + s),
                        strnlen(reinterpret_cast<const char *>(file.data() + s), 8));
        const uint32_t vsize = rd32(file, s + 8);
        const uint32_t rva = rd32(file, s + 12);
        const uint32_t rawSize = rd32(file, s + 16);
        const uint32_t rawPtr = rd32(file, s + 20);
        const uint32_t flags = rd32(file, s + 36);
        if (rva > imageSize)
            return Error::fail(where + "section " + sec.name + " outside the image");
        sec.va = _base + rva;
        sec.size = std::min(std::max(vsize, rawSize), imageSize - rva);
        sec.fileSize = std::min({rawSize, sec.size, rawPtr < file.size() ? uint32_t(file.size() - rawPtr) : 0u});
        std::copy_n(file.begin() + rawPtr, sec.fileSize, _image.begin() + rva);
        sec.code = (flags & kCodeFlag) != 0;
        _sections.push_back(std::move(sec));
    }
    // The optional header's data directories: the third is the resources'.
    if (rd32(file, opt + 92) > 2 && opt + 96 + 2 * 8 + 8 <= file.size())
        if (const uint32_t rva = rd32(file, opt + 96 + 2 * 8); rva && rva < imageSize)
            _resources = _base + rva;
    return Error::success();
}

// The resource tree: type, id, language directories, each 16 bytes and then
// 8-byte entries (named ones first; a set top bit in the second word points
// at another directory), the leaves (address, size) of the data.
std::vector<uint8_t> ExeImage::resource(uint32_t type, uint32_t id) const {
    if (!_resources)
        return {};
    auto find = [&](uint32_t dir, uint32_t key, bool any) -> uint32_t {
        const uint32_t named = u16(dir + 12);
        const uint32_t ids = u16(dir + 14);
        for (uint32_t i = 0; i < named + ids && i < 4096; ++i) {
            const uint32_t e = dir + 16 + 8 * i;
            if (any || (i >= named && u32(e) == key))
                return u32(e + 4);
        }
        return 0;
    };
    uint32_t at = find(_resources, type, false);
    if (!(at & 0x80000000u))
        return {};
    at = find(_resources + (at & 0x7fffffffu), id, false);
    if (!(at & 0x80000000u))
        return {};
    at = find(_resources + (at & 0x7fffffffu), 0, true);
    if (!at || (at & 0x80000000u))
        return {};
    const uint32_t leaf = _resources + at;
    const uint32_t va = _base + u32(leaf);
    const uint32_t size = u32(leaf + 4);
    if (!mapped(va) || available(va) < size)
        return {};
    return std::vector<uint8_t>(data(va), data(va) + size);
}

const ExeImage::Section *ExeImage::section(const std::string &name) const {
    for (const Section &s : _sections)
        if (s.name == name)
            return &s;
    return nullptr;
}

bool ExeImage::inCode(uint32_t va) const {
    for (const Section &s : _sections)
        if (s.code && va >= s.va && va - s.va < s.size)
            return true;
    return false;
}

float ExeImage::f32(uint32_t va) const {
    const uint32_t bits = u32(va);
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

std::string ExeImage::cstr(uint32_t va, size_t max) const {
    std::string out;
    for (size_t i = 0; i < max && mapped(va + uint32_t(i)); ++i) {
        const uint8_t c = u8(va + uint32_t(i));
        if (c == 0)
            break;
        appendUtf8(out, c);
    }
    return out;
}

std::string ExeImage::wstr(uint32_t va, size_t max) const {
    std::string out;
    for (size_t i = 0; i < max && mapped(va + uint32_t(2 * i)); ++i) {
        const uint16_t c = u16(va + uint32_t(2 * i));
        if (c == 0)
            break;
        appendUtf8(out, c);
    }
    return out;
}

bool ExeImage::looksLikeCstr(uint32_t va, size_t minLen) const {
    size_t n = 0;
    for (; mapped(va + uint32_t(n)); ++n) {
        const uint8_t c = u8(va + uint32_t(n));
        if (c == 0)
            break;
        if (!printable(c))
            return false;
    }
    return n >= minLen && mapped(va + uint32_t(n));
}

bool ExeImage::looksLikeWstr(uint32_t va, size_t minLen) const {
    size_t n = 0;
    for (; mapped(va + uint32_t(2 * n)); ++n) {
        const uint16_t c = u16(va + uint32_t(2 * n));
        if (c == 0)
            break;
        if (c > 0xff || !printable(c))
            return false;
    }
    return n >= minLen && mapped(va + uint32_t(2 * n));
}

} // namespace reluva::newworlds
