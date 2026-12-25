// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/version_resource.h"

#include "common/text.h"

#include <algorithm>
#include <cstdio>

namespace reluva {

namespace {

// Every structure starts with wLength, wValueLength and wType, then its
// key, and puts its value and its children on 32-bit boundaries.
constexpr size_t kHeader = 6;

size_t align4(size_t at) {
    return (at + 3) & ~size_t(3);
}

uint16_t read16(std::span<const uint8_t> b, size_t at) {
    return uint16_t(b[at] | b[at + 1] << 8);
}

uint32_t read32(std::span<const uint8_t> b, size_t at) {
    return uint32_t(read16(b, at)) | uint32_t(read16(b, at + 2)) << 16;
}

struct Node {
    size_t start = 0;
    size_t end = 0; // start + wLength, cut to the parent's end
    size_t key = 0;
    size_t keyEnd = 0; // past its NUL
    size_t value = 0;
    size_t valueBytes = 0; // as wValueLength says
    bool text = false;
};

// The structure at `at`, which must end by `limit`; nothing if its header
// or its key's NUL isn't there, or it says it's shorter than its header.
std::optional<Node> readNode(std::span<const uint8_t> b, size_t at, size_t limit) {
    if (at > limit || limit - at < kHeader)
        return std::nullopt;
    const size_t length = read16(b, at);
    if (length < kHeader)
        return std::nullopt;
    Node n;
    n.start = at;
    n.end = at + std::min(length, limit - at);
    n.text = read16(b, at + 4) == 1;
    n.valueBytes = size_t(read16(b, at + 2)) * (n.text ? 2 : 1);
    n.key = at + kHeader;
    size_t p = n.key;
    for (;; p += 2) {
        if (n.end - p < 2)
            return std::nullopt;
        if (!read16(b, p))
            break;
    }
    n.keyEnd = p + 2;
    // A structure cut short in the padding after its key has its (empty) value at its end.
    n.value = std::min(align4(n.keyEnd), n.end);
    return n;
}

bool keyIs(std::span<const uint8_t> b, const Node &n, std::string_view name) {
    if ((n.keyEnd - 2 - n.key) / 2 != name.size())
        return false;
    const auto lower = [](uint32_t ch) { return ch >= 'A' && ch <= 'Z' ? ch + 0x20 : ch; };
    for (size_t i = 0; i < name.size(); ++i) {
        const uint16_t unit = read16(b, n.key + 2 * i);
        const auto ch = uint8_t(name[i]);
        if (unit != text::fromWindows1252(ch) && (ch >= 0x80 || lower(unit) != lower(ch)))
            return false;
    }
    return true;
}

// Writes the structures, each one's wLength filled in once its children are.
struct Writer {
    std::vector<uint8_t> out;
    bool tooLong = false;

    void pad() {
        while (out.size() % 4)
            out.push_back(0);
    }
    void put16(uint32_t v) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    }
    void put32(uint32_t v) {
        put16(v & 0xffff);
        put16(v >> 16);
    }
    void putText(const std::u16string &s) {
        for (char16_t unit : s)
            put16(unit);
        put16(0);
    }
    size_t begin(const std::u16string &key, size_t valueLength, uint16_t type) {
        pad();
        const size_t at = out.size();
        tooLong |= valueLength > 0xffff;
        put16(0);
        put16(uint32_t(valueLength));
        put16(type);
        putText(key);
        pad();
        return at;
    }
    // Its length runs to the last byte written, not the padding after.
    void end(size_t at) {
        const size_t length = out.size() - at;
        tooLong |= length > 0xffff;
        out[at] = uint8_t(length);
        out[at + 1] = uint8_t(length >> 8);
    }
};

std::u16string utf16(std::string_view utf8) {
    std::u16string out;
    for (size_t i = 0; i < utf8.size();) {
        const uint32_t cp = text::nextUtf8(utf8, i);
        if (cp >= 0x10000) {
            out.push_back(char16_t(0xd800 + ((cp - 0x10000) >> 10)));
            out.push_back(char16_t(0xdc00 + ((cp - 0x10000) & 0x3ff)));
        } else {
            out.push_back(char16_t(cp));
        }
    }
    return out;
}

} // namespace

std::optional<VersionValue> findVersionValue(std::span<const uint8_t> block, std::string_view subBlock) {
    std::optional<Node> node = readNode(block, 0, block.size());
    for (size_t at = 0; node && at <= subBlock.size();) {
        const size_t slash = std::min(subBlock.find('\\', at), subBlock.size());
        const std::string_view name = subBlock.substr(at, slash - at);
        at = slash + 1;
        if (name.empty())
            continue;
        std::optional<Node> found;
        for (size_t child = align4(node->value + node->valueBytes); child < node->end;) {
            const std::optional<Node> c = readNode(block, child, node->end);
            if (!c)
                break;
            if (keyIs(block, *c, name)) {
                found = c;
                break;
            }
            child = align4(c->end);
        }
        node = found;
    }
    if (!node)
        return std::nullopt;
    VersionValue v;
    v.node = uint32_t(node->start);
    v.offset = uint32_t(node->value);
    v.bytes = uint32_t(std::min(node->valueBytes, node->end - node->value));
    v.text = node->text;
    return v;
}

std::optional<FixedFileInfo> readFixedFileInfo(std::span<const uint8_t> block) {
    const std::optional<VersionValue> root = findVersionValue(block, "\\");
    if (!root || root->bytes < FixedFileInfo::kSize || read32(block, root->offset) != FixedFileInfo::kSignature)
        return std::nullopt;
    uint32_t words[13];
    for (size_t i = 0; i < 13; ++i)
        words[i] = read32(block, root->offset + 4 * i);
    return FixedFileInfo{words[0], words[1], words[2], words[3],  words[4],  words[5], words[6],
                         words[7], words[8], words[9], words[10], words[11], words[12]};
}

std::vector<uint8_t> makeVersionResource(const FixedFileInfo &fixed, uint16_t language, uint16_t codePage,
                                         const std::vector<std::pair<std::string, std::string>> &strings) {
    Writer w;
    const size_t root = w.begin(u"VS_VERSION_INFO", FixedFileInfo::kSize, 0);
    for (uint32_t v : {fixed.signature, fixed.structureVersion, fixed.fileVersionMs, fixed.fileVersionLs,
                       fixed.productVersionMs, fixed.productVersionLs, fixed.fileFlagsMask, fixed.fileFlags,
                       fixed.fileOs, fixed.fileType, fixed.fileSubtype, fixed.fileDateMs, fixed.fileDateLs})
        w.put32(v);
    const size_t stringInfo = w.begin(u"StringFileInfo", 0, 1);
    char table[9];
    std::snprintf(table, sizeof table, "%04x%04x", unsigned(language), unsigned(codePage));
    const size_t tableAt = w.begin(utf16(table), 0, 1);
    for (const auto &[name, value] : strings) {
        const std::u16string text = utf16(value);
        const size_t at = w.begin(utf16(name), text.size() + 1, 1);
        w.putText(text);
        w.end(at);
    }
    w.end(tableAt);
    w.end(stringInfo);
    const size_t varInfo = w.begin(u"VarFileInfo", 0, 1);
    const size_t var = w.begin(u"Translation", 4, 0);
    w.put32(uint32_t(language) | uint32_t(codePage) << 16);
    w.end(var);
    w.end(varInfo);
    w.end(root);
    if (w.tooLong)
        return {};
    return w.out;
}

} // namespace reluva
