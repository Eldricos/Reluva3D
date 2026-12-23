// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/game_icon.h"

#include "common/fs.h"
#include "common/ne.h"
#include "image/icon.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <span>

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
void consider(const Bytes &b, size_t p, size_t n, image::Image &best) {
    if (!n || n > 1024 * 1024 || !fits(b, p, n))
        return;
    image::Icon icon;
    if (!image::decodeIcon(std::span(b).subspan(p, n), icon) && icon.picture.w * icon.picture.h > best.w * best.h)
        best = std::move(icon.picture);
}
// The first usable icon group's largest picture, as peIcon has it.
bool neIcon(const Bytes &b, image::Image &out) {
    NeImage ne;
    if (parseNe(b, ne))
        return false;
    for (const NeImage::Resource &group : ne.resources) {
        if (!group.type.is(kResourceGroupIcon))
            continue;
        for (const uint16_t id : image::readIconGroup(neResourceData(b, group)))
            if (const NeImage::Resource *icon = ne.find(kResourceIcon, id))
                consider(b, icon->offset, icon->size, out);
        if (out.w)
            return true;
    }
    return false;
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

bool decodeGameIcon(const std::filesystem::path &file, image::Image &out) {
    out = {};
    const auto b = read(file);
    if (b.empty())
        return false;
    if (u16(b, 0) == 0x5a4d)
        return peIcon(b, out) || neIcon(b, out);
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
    consider(b, 0, b.size(), out);
    return out.w != 0;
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
