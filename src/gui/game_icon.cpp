// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/game_icon.h"
#include "common/fs.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>

namespace reluva {
namespace {
using Bytes = std::vector<uint8_t>;
constexpr size_t kMaxFile = 128 * 1024 * 1024;
bool fits(const Bytes &b, size_t p, size_t n) {
    return p <= b.size() && n <= b.size() - p;
}
uint16_t u16(const Bytes &b, size_t p) {
    return fits(b, p, 2) ? uint16_t(b[p] | (unsigned(b[p + 1]) << 8)) : 0;
}
uint32_t u32(const Bytes &b, size_t p) {
    return uint32_t(u16(b, p)) | (uint32_t(u16(b, p + 2)) << 16);
}
Bytes read(const std::filesystem::path &path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f)
        return {};
    const auto n = f.tellg();
    if (n <= 0 || n > static_cast<std::streamoff>(kMaxFile))
        return {};
    Bytes b(static_cast<size_t>(n));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char *>(b.data()), static_cast<std::streamsize>(b.size())))
        return {};
    return b;
}
bool iconBitmap(const Bytes &b, image::Image &out) {
    // PNG-compressed icon resources are common in newer executables.
    if (fits(b, 0, 24) && b[0] == 0x89 && b[1] == 'P') {
        auto be = [&](size_t p) {
            return (uint32_t(b[p]) << 24) | (uint32_t(b[p + 1]) << 16) | (uint32_t(b[p + 2]) << 8) | b[p + 3];
        };
        return be(16) <= 256 && be(20) <= 256 && !image::decode(b, out);
    }
    const size_t header = u32(b, 0);
    const unsigned w = u32(b, 4);
    const unsigned doubled = u32(b, 8);
    const unsigned depth = u16(b, 14);
    if (header < 40 || !fits(b, 0, header) || !w || w > 256 || !doubled || doubled > 512 || doubled % 2 ||
        u16(b, 12) != 1 || u32(b, 16) != 0 || (depth != 1 && depth != 4 && depth != 8 && depth != 24 && depth != 32))
        return false;
    const unsigned h = doubled / 2;
    const unsigned colors = depth <= 8 ? (u32(b, 32) ? u32(b, 32) : 1u << depth) : 0;
    if (colors > 256)
        return false;
    const size_t pixels = header + colors * 4;
    const size_t stride = ((w * depth + 31) / 32) * 4;
    const size_t maskStride = ((w + 31) / 32) * 4;
    if (!fits(b, pixels, stride * h))
        return false;
    const size_t mask = pixels + stride * h;
    const bool hasMask = fits(b, mask, maskStride * h);
    if (!hasMask && depth != 32)
        return false;
    bool alpha = false;
    if (depth == 32)
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = 0; x < w; ++x)
                alpha |= b[pixels + y * stride + x * 4 + 3] != 0;
    image::Image img;
    img.w = int(w);
    img.h = int(h);
    img.rgba.resize(size_t(w) * h * 4);
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const size_t row = pixels + (h - 1 - y) * stride;
            size_t p = row + x * (depth / 8);
            if (depth <= 8) {
                unsigned index = depth == 8   ? b[row + x]
                                 : depth == 4 ? (b[row + x / 2] >> (x % 2 ? 0 : 4)) & 15
                                              : (b[row + x / 8] >> (7 - x % 8)) & 1;
                if (index >= colors)
                    return false;
                p = header + index * 4;
            }
            auto *dst = img.pixel(int(x), int(y));
            dst[0] = b[p + 2];
            dst[1] = b[p + 1];
            dst[2] = b[p];
            dst[3] = alpha ? b[p + 3] : 255;
            if (hasMask && (b[mask + (h - 1 - y) * maskStride + x / 8] & (0x80 >> (x % 8))))
                dst[3] = 0;
        }
    out = std::move(img);
    return true;
}
void consider(const Bytes &b, size_t p, size_t n, image::Image &best) {
    if (!n || n > 1024 * 1024 || !fits(b, p, n))
        return;
    image::Image img;
    if (iconBitmap(Bytes(b.begin() + static_cast<Bytes::difference_type>(p),
                         b.begin() + static_cast<Bytes::difference_type>(p + n)),
                   img) &&
        img.w * img.h > best.w * best.h)
        best = std::move(img);
}
bool peIcon(const Bytes &b, image::Image &out) {
    if (!fits(b, 0, 64) || u16(b, 0) != 0x5a4d)
        return false;
    const size_t pe = u32(b, 60);
    if (!fits(b, pe, 24) || u32(b, pe) != 0x4550)
        return false;
    const unsigned count = u16(b, pe + 6);
    const unsigned optSize = u16(b, pe + 20);
    const size_t opt = pe + 24;
    if (!fits(b, opt, optSize))
        return false;
    const auto magic = u16(b, opt);
    const size_t dirs = magic == 0x10b ? 96 : magic == 0x20b ? 112 : 0;
    if (!dirs || optSize < dirs + 24 || u32(b, opt + dirs - 4) < 3)
        return false;
    const uint32_t rootRva = u32(b, opt + dirs + 16);
    const uint32_t rootSize = u32(b, opt + dirs + 20);
    const size_t sections = opt + optSize;
    if (!rootRva || !rootSize || !fits(b, sections, size_t(count) * 40))
        return false;
    auto offset = [&](uint32_t rva, uint32_t size) -> std::optional<size_t> {
        for (unsigned i = 0; i < count; ++i) {
            const size_t s = sections + i * 40;
            const uint32_t va = u32(b, s + 12);
            const uint32_t rawSize = u32(b, s + 16);
            const uint32_t raw = u32(b, s + 20);
            if (rva >= va && rva - va <= rawSize && size <= rawSize - (rva - va)) {
                const uint64_t p = uint64_t(raw) + rva - va;
                if (p <= b.size() && fits(b, size_t(p), size))
                    return size_t(p);
            }
        }
        return {};
    };
    const auto root = offset(rootRva, rootSize);
    if (!root)
        return false;
    auto entries = [&](uint32_t rel) {
        std::vector<std::pair<uint32_t, uint32_t>> result;
        if (rel > rootSize || rootSize - rel < 16)
            return result;
        const size_t p = *root + rel;
        const unsigned n = unsigned(u16(b, p + 12)) + u16(b, p + 14);
        if (n > 4096 || size_t(n) * 8 > rootSize - rel - 16)
            return result;
        for (unsigned i = 0; i < n; ++i)
            result.emplace_back(u32(b, p + 16 + i * 8), u32(b, p + 20 + i * 8));
        return result;
    };
    auto resources = [&](uint32_t type) {
        std::map<uint32_t, std::pair<size_t, size_t>> result;
        for (const auto &[id, dir] : entries(0)) {
            if (id != type || !(dir & 0x80000000u))
                continue;
            for (const auto &[name, langs] : entries(dir & 0x7fffffffu)) {
                if (!(langs & 0x80000000u))
                    continue;
                for (const auto &[lang, data] : entries(langs & 0x7fffffffu)) {
                    (void)lang;
                    if ((data & 0x80000000u) || data > rootSize || rootSize - data < 16)
                        continue;
                    const size_t p = *root + data;
                    const uint32_t n = u32(b, p + 4);
                    if (auto pos = offset(u32(b, p), n); pos && n) {
                        result.emplace(name, std::make_pair(*pos, size_t(n)));
                        break;
                    }
                }
            }
        }
        return result;
    };
    const auto icons = resources(3);
    // Use the first usable icon group (normally the application's main icon),
    // rather than accidentally selecting a larger document or toolbar icon.
    for (const auto &[id, group] : resources(14)) {
        (void)id;
        const auto [p, n] = group;
        if (n < 6 || u16(b, p) != 0 || u16(b, p + 2) != 1)
            continue;
        const unsigned entriesCount = u16(b, p + 4);
        if (entriesCount > (n - 6) / 14)
            continue;
        for (unsigned i = 0; i < entriesCount; ++i) {
            auto it = icons.find(u16(b, p + 6 + i * 14 + 12));
            if (it != icons.end())
                consider(b, it->second.first, it->second.second, out);
        }
        if (out.w)
            return true;
    }
    return false;
}
} // namespace

std::vector<std::string> gameIconCandidates(const std::string &engine, const std::string &game) {
    // Known executable names from the engines' detection tables. Engines
    // can override these through MetaEngine::iconCandidates.
    static const std::map<std::pair<std::string, std::string>, std::vector<std::string>> kPaths = {
        {{"age", "mm2"}, {"Midtown2.exe"}},
        {{"awe", "attwn"}, {"ac.exe"}},
        {{"awe", "motoe"}, {"motoe.exe", "ac.ico"}},
        {{"idtech3", "stvef"}, {"stvoy.exe"}},
        {{"legoisland", "legoisland"}, {"ISLE.EXE"}},
        {{"botf", "botf"}, {"trek.exe"}},
        {{"clue", "clue"}, {"Clue.exe"}},
        {{"netimmerse", "legoalphateam"}, {"LEGOATeam.exe"}},
        {{"newworlds", "newworlds"}, {"STNW.exe"}},
        {{"nfs", "nfs3"}, {"nfs3.exe"}},
        {{"nfs", "nfs2se"}, {"nfs2sen.exe", "nfs2sea.exe"}},
        {{"sith", "jk"}, {"JK.EXE"}},
        {{"sith", "mots"}, {"JKM.EXE"}},
        {{"stgenerations", "stgenerations"}, {"sgens.exe"}},
        {{"stharbinger", "ds9harbinger"}, {"DEEP.EXE", "SSE/DEEP.EXE"}},
        {{"unreal", "ds9fallen"}, {"System/DS9.exe"}},
        // An import keeps the game in YAHTZEE/, one edition's program in it.
        {{"yahtzee", "yahtzee"},
         {"YAHTZEE/YAHTZEE.EXE", "YAHTZEE/FYAHTZEE.EXE", "YAHTZEE/DYAHTZEE.EXE", "YAHTZEE.EXE", "FYAHTZEE.EXE",
          "DYAHTZEE.EXE"}},
    };
    auto it = kPaths.find({engine, game});
    return it == kPaths.end() ? std::vector<std::string>{} : it->second;
}

bool decodeGameIcon(const std::filesystem::path &file, image::Image &out) {
    out = {};
    const auto b = read(file);
    if (b.empty())
        return false;
    if (u16(b, 0) == 0x5a4d)
        return peIcon(b, out);
    if (fits(b, 0, 6) && u16(b, 0) == 0 && u16(b, 2) == 1) {
        const unsigned count = u16(b, 4);
        if (!fits(b, 6, size_t(count) * 16))
            return false;
        for (unsigned i = 0; i < count; ++i) {
            const size_t p = 6 + i * 16;
            consider(b, u32(b, p + 12), u32(b, p + 8), out);
        }
        return out.w != 0;
    }
    if (b.size() > 1024 * 1024)
        return false;
    // Only bounded PNG and icon bitmap payloads are accepted here.
    return iconBitmap(b, out);
}
bool discoverGameIcon(const std::filesystem::path &folder, const std::vector<std::string> &candidates,
                      image::Image &out) {
    for (const auto &name : candidates)
        if (auto file = fs::findFile(folder, name); file && decodeGameIcon(*file, out))
            return true;
    return false;
}
bool saveGameIcon(const std::filesystem::path &file, const image::Image &icon) {
    if (icon.w <= 0 || icon.h <= 0)
        return false;
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec)
        return false;
    const auto bytes = image::encodePng(icon);
    auto temp = file;
    temp += ".part";
    std::ofstream f(temp, std::ios::binary | std::ios::trunc);
    if (!f.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        f.close();
        std::filesystem::remove(temp, ec);
        return false;
    }
    f.close();
    if (!f) {
        std::filesystem::remove(temp, ec);
        return false;
    }
    std::filesystem::rename(temp, file, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        return false;
    }
    return true;
}
} // namespace reluva
