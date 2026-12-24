// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// VERSION.dll: a file's version information, read from its resources
// (RT_VERSION) as Microsoft documents them (VS_VERSIONINFO).

#include "emulation/x86/win32.h"

#include "common/pe.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorFileNotFound = 2;
constexpr uint32_t kErrorResourceTypeNotFound = 1813;
constexpr uint32_t kRtVersion = 16;

/** VS_VERSIONINFO or one of its children, all laid out alike. */
struct VersionNode {
    std::string key;
    uint32_t value = 0;
    uint32_t valueLength = 0; // in bytes, or for text in characters
    bool text = false;
    uint32_t children = 0;
    uint32_t end = 0;
};

/** The node at `at`, which goes no further than `limit`; none if it's cut short. */
std::optional<VersionNode> readNode(const Cpu &c, uint32_t at, uint32_t limit) {
    if (at + 8 > limit)
        return std::nullopt;
    VersionNode n;
    n.end = at + c.read16(at);
    n.valueLength = c.read16(at + 2);
    n.text = c.read16(at + 4) == 1;
    if (n.end < at + 8 || n.end > limit)
        return std::nullopt;
    uint32_t p = at + 6;
    for (; p + 2 <= n.end && c.read16(p); p += 2)
        n.key += char(text::toWindows1252(c.read16(p)));
    n.value = std::min((p + 2 + 3) & ~3u, n.end);
    const uint32_t unit = n.text ? 2 : 1;
    n.valueLength = std::min(n.valueLength, (n.end - n.value) / unit);
    n.children = (n.value + n.valueLength * unit + 3) & ~3u;
    return n;
}

std::optional<VersionNode> childNamed(const Cpu &c, const VersionNode &parent, const std::string &name) {
    for (uint32_t at = parent.children; at < parent.end;) {
        const auto child = readNode(c, at, parent.end);
        if (!child)
            break;
        if (text::equalsIgnoreCase(child->key, name))
            return child;
        at = (child->end + 3) & ~3u;
    }
    return std::nullopt;
}

} // namespace

void Win32Process::addVersionStandIns() {
    const char *v = "VERSION.dll";
    const auto versionOf = [this](const std::string &name) {
        std::vector<uint8_t> file;
        const auto host = mapPath ? mapPath(fullPath(name), false) : std::nullopt;
        if (!host || !readFile(*host, file)) {
            _lastError = kErrorFileNotFound;
            return std::vector<uint8_t>();
        }
        PeImage image;
        std::vector<uint8_t> version;
        if (!parsePe(file, image))
            version = findResource(image, file, kRtVersion);
        if (version.empty())
            _lastError = kErrorResourceTypeNotFound;
        return version;
    };
    // GetFileVersionInfoSizeA(file, unused*): room for the resource, and
    // for its text as VerQueryValueA gives it.
    stdcall(v, "GetFileVersionInfoSizeA", 2, [versionOf](Cpu &c) {
        if (c.arg(1) && c.valid(c.arg(1), 4))
            c.write32(c.arg(1), 0);
        return uint32_t(versionOf(c.string(c.arg(0))).size() * 2);
    });
    // GetFileVersionInfoA(file, unused, size, buffer)
    stdcall(v, "GetFileVersionInfoA", 4, [versionOf](Cpu &c) {
        const std::vector<uint8_t> version = versionOf(c.string(c.arg(0)));
        const uint32_t n = std::min(uint32_t(version.size()), c.arg(2));
        if (!n || !c.valid(c.arg(3), n))
            return 0u;
        std::memcpy(c.memory().data() + c.arg(3), version.data(), n);
        return 1u;
    });
    // VerQueryValueA(block, path, void** value, uint* length): "\" is the
    // fixed information, "\StringFileInfo\040904b0\<name>" a text. A text's
    // characters, 16 bits each, are given as ANSI in the block's second
    // half, half as far into it.
    stdcall(v, "VerQueryValueA", 4, [](Cpu &c) {
        const uint32_t block = c.arg(0);
        if (!c.valid(block, 8) || !c.valid(c.arg(2), 4))
            return 0u;
        const uint32_t size = c.read16(block);
        auto node = c.valid(block, size) ? readNode(c, block, block + size) : std::nullopt;
        const std::string path = c.string(c.arg(1));
        for (size_t at = 0; node && at < path.size();) {
            const size_t next = std::min(path.find('\\', at), path.size());
            if (next > at)
                node = childNamed(c, *node, path.substr(at, next - at));
            at = next + 1;
        }
        if (!node)
            return 0u;
        uint32_t value = node->value;
        if (node->text) {
            value = block + size + (node->value - block) / 2;
            if (!c.valid(value, node->valueLength))
                return 0u;
            for (uint32_t i = 0; i < node->valueLength; ++i)
                c.write8(value + i, text::toWindows1252(c.read16(node->value + 2 * i)));
        }
        c.write32(c.arg(2), value);
        if (c.arg(3) && c.valid(c.arg(3), 4))
            c.write32(c.arg(3), node->valueLength);
        return 1u;
    });
}

} // namespace reluva::x86
