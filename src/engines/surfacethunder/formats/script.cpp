// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/formats/script.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr uint32_t kScriptMark = 0x2498affe;
constexpr size_t kScriptHeader = 0x18;
constexpr size_t kLabelWords = 20;

constexpr uint32_t kLayoutMark = 0x277af7c5;
constexpr size_t kLayoutHeader = 0x14;
constexpr size_t kLayoutNode = 47;
constexpr size_t kLayoutName = 19;
constexpr size_t kLayoutTail = 51;
constexpr uint32_t kMaxNodes = 100000;

std::string fixedText(const uint8_t *p, size_t n) {
    const char *c = reinterpret_cast<const char *>(p);
    return std::string(c, strnlen(c, n));
}

} // namespace

Error parseScript(const std::vector<uint8_t> &bytes, Script &out) {
    out = {};
    if (bytes.size() < kScriptHeader || readLE32(bytes.data()) != kScriptMark || readLE32(bytes.data() + 4) != 2)
        return Error::fail("not a .gle script");
    const uint32_t nodes = readLE32(bytes.data() + 0xc);
    const uint32_t labels = readLE32(bytes.data() + 0x10);
    if (nodes > kMaxNodes || labels > kLabelWords)
        return Error::fail(std::to_string(nodes) + " nodes, " + std::to_string(labels) + " labels: not a script");
    size_t at = kScriptHeader;
    for (uint32_t i = 0; i < nodes; ++i) {
        const void *end = std::memchr(bytes.data() + at, 0, bytes.size() - at);
        if (!end)
            return Error::fail("node " + std::to_string(i) + " runs past the end");
        Script::Node node;
        const size_t nameEnd = size_t(static_cast<const uint8_t *>(end) - bytes.data());
        node.command.assign(reinterpret_cast<const char *>(bytes.data() + at), nameEnd - at);
        at = nameEnd + 1;
        if (bytes.size() - at < 16)
            return Error::fail("node " + std::to_string(i) + " runs past the end");
        const uint8_t *v = bytes.data() + at;
        node.argument = int32_t(readLE32(v));
        node.second = int32_t(readLE32(v + 4));
        node.next = {int32_t(readLE32(v + 8)), int32_t(readLE32(v + 12))};
        at += 16;
        out.nodes.push_back(std::move(node));
    }
    // The labels' words, all 20 of them whenever there's one.
    if (labels > 0) {
        if (bytes.size() - at < 4 * kLabelWords)
            return Error::fail("its labels are cut short");
        for (uint32_t i = 0; i < labels; ++i)
            out.labels.push_back(int32_t(readLE32(bytes.data() + at + 4 * i)));
        at += 4 * kLabelWords;
    }
    if (at != bytes.size())
        return Error::fail(std::to_string(bytes.size() - at) + " bytes after its nodes");
    return Error::success();
}

Error parseScriptLayout(const std::vector<uint8_t> &bytes, Script &out) {
    out = {};
    if (bytes.size() < kLayoutHeader || readLE32(bytes.data()) != kLayoutMark || readLE32(bytes.data() + 4) != 2)
        return Error::fail("not a .slg script");
    const uint32_t nodes = readLE32(bytes.data() + 8);
    if (nodes > kMaxNodes || (bytes.size() - kLayoutHeader) / kLayoutNode < nodes)
        return Error::fail(std::to_string(nodes) + " nodes: past its end");
    size_t at = kLayoutHeader;
    for (uint32_t i = 0; i < nodes; ++i, at += kLayoutNode) {
        const uint8_t *p = bytes.data() + at;
        Script::Node node;
        node.place = std::array<uint32_t, 2>{readLE32(p), readLE32(p + 4)};
        node.command = fixedText(p + 8, kLayoutName);
        const uint8_t *v = p + 8 + kLayoutName;
        node.argument = int32_t(readLE32(v));
        node.second = int32_t(readLE32(v + 4));
        node.next = {int32_t(readLE32(v + 8)), int32_t(readLE32(v + 12))};
        node.back = int32_t(readLE32(v + 16));
        out.nodes.push_back(std::move(node));
    }
    if (bytes.size() - at != kLayoutTail)
        return Error::fail(std::to_string(bytes.size() - at) + " bytes after its nodes, not " +
                           std::to_string(kLayoutTail));
    // A word, a length and that much text, in a field of its own.
    const uint8_t length = bytes[at + 4];
    out.note = fixedText(bytes.data() + at + 5, std::min<size_t>(length, kLayoutTail - 5));
    return Error::success();
}

} // namespace reluva::surfacethunder
