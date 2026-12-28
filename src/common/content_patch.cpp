// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_patch.h"

#include "common/archive.h"

#include <algorithm>
#include <charconv>
#include <cstdio>

namespace reluva {

namespace {

bool hexDigit(char c, uint8_t &out) {
    if (c >= '0' && c <= '9')
        out = uint8_t(c - '0');
    else if (c >= 'a' && c <= 'f')
        out = uint8_t(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F')
        out = uint8_t(c - 'A' + 10);
    else
        return false;
    return true;
}

bool hexBytes(std::string_view text, std::vector<uint8_t> &out) {
    if (text.size() % 2)
        return false;
    out.clear();
    for (size_t i = 0; i < text.size(); i += 2) {
        uint8_t high = 0;
        uint8_t low = 0;
        if (!hexDigit(text[i], high) || !hexDigit(text[i + 1], low))
            return false;
        out.push_back(uint8_t(high << 4 | low));
    }
    return true;
}

// The line's words, split at spaces and tabs.
std::vector<std::string_view> words(std::string_view line) {
    std::vector<std::string_view> out;
    size_t at = 0;
    while (at < line.size()) {
        const size_t start = line.find_first_not_of(" \t", at);
        if (start == std::string_view::npos)
            break;
        const size_t end = std::min(line.find_first_of(" \t", start), line.size());
        out.push_back(line.substr(start, end - start));
        at = end;
    }
    return out;
}

std::string hex(uint32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "0x%08x", static_cast<unsigned>(value));
    return text;
}

} // namespace

std::string contentPatchTarget(std::string_view name) {
    const std::string key = normalizeArchiveName(name);
    if (!key.ends_with(kContentPatchSuffix))
        return {};
    return key.substr(0, key.size() - kContentPatchSuffix.size());
}

Error parseContentCodePatch(std::span<const uint8_t> text, ContentCodePatch &out) {
    if (text.size() > kContentPatchFileBytes)
        return Error::fail("A patch is at most " + std::to_string(kContentPatchFileBytes) + " bytes");
    const std::string_view all(reinterpret_cast<const char *>(text.data()), text.size());
    ContentCodePatch next;
    bool header = false;
    size_t number = 0;
    for (size_t at = 0; at < all.size();) {
        size_t end = all.find('\n', at);
        if (end == std::string_view::npos)
            end = all.size();
        std::string_view line = all.substr(at, end - at);
        at = end + 1;
        ++number;
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        line = line.substr(0, line.find('#'));
        const auto parts = words(line);
        if (parts.empty())
            continue;
        const auto bad = [&](const std::string &why) {
            return Error::fail("Line " + std::to_string(number) + " of the patch: " + why);
        };
        if (!header) {
            if (parts.size() != 2 || parts[0] != "reluva-patch" || parts[1] != "1")
                return bad("a patch starts with \"reluva-patch 1\"");
            header = true;
            continue;
        }
        if (parts[0] == "program") {
            if (parts.size() != 2 || !next.program.empty() || parts[1].size() != 64 ||
                parts[1].find_first_not_of("0123456789abcdef") != std::string_view::npos)
                return bad("\"program\" names the program's SHA-256 once, in lower-case hex");
            next.program = parts[1];
            continue;
        }
        ContentPatchEdit edit;
        const auto &address = parts[0];
        if (parts.size() != 3 || address.size() > 8 ||
            std::from_chars(address.data(), address.data() + address.size(), edit.address, 16).ptr !=
                address.data() + address.size())
            return bad("an edit is an address and the bytes before and after, in hex");
        if (!hexBytes(parts[1], edit.before) || !hexBytes(parts[2], edit.after) ||
            edit.before.size() != edit.after.size())
            return bad("an edit's bytes before and after are as many, in pairs of hex digits");
        if (edit.before.size() > kContentPatchEditBytes || uint64_t(edit.address) + edit.before.size() > 0x100000000ull)
            return bad("an edit changes at most " + std::to_string(kContentPatchEditBytes) + " bytes, below 4 GiB");
        next.edits.push_back(std::move(edit));
    }
    if (!header)
        return Error::fail("A patch starts with \"reluva-patch 1\"");
    if (next.program.empty())
        return Error::fail("A patch names its program's SHA-256 (\"program\")");
    if (next.edits.empty())
        return Error::fail("A patch changes something");
    auto sorted = next.edits;
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.address < b.address; });
    for (size_t i = 1; i < sorted.size(); ++i)
        if (uint64_t(sorted[i - 1].address) + sorted[i - 1].before.size() > sorted[i].address)
            return Error::fail("The patch's edits at " + hex(sorted[i - 1].address) + " and " + hex(sorted[i].address) +
                               " overlap");
    out = std::move(next);
    return Error::success();
}

Error applyContentCodePatch(const ContentCodePatch &patch, std::string_view programDigest,
                            const ContentPatchMemory &memory) {
    if (patch.program != programDigest)
        return Error::fail("The patch was made for another version of the program");
    for (const ContentPatchEdit &edit : patch.edits) {
        std::vector<uint8_t> found;
        if (!memory.read(edit.address, edit.before.size(), found))
            return Error::fail("The patch changes " + hex(edit.address) + ", outside the program's memory");
        if (found != edit.before)
            return Error::fail("The program at " + hex(edit.address) + " isn't what the patch was made for");
    }
    for (const ContentPatchEdit &edit : patch.edits)
        memory.write(edit.address, edit.after);
    return Error::success();
}

} // namespace reluva
