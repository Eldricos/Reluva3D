// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Odyssey's archives built in code, for its tests: a key with its BIFs, an
// ERF and a RIM, none of its data. They're laid out as the game's are when
// no gap or other order is asked for, but for an ERF's key list, which runs
// backwards so that a resource is found by its id, and a RIM's dx twin.

#include "common/bytes.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace reluva::odyssey::testing {

using Bytes = std::vector<uint8_t>;

/** A resource to put in an archive. */
struct Res {
    std::string resref;
    uint16_t type = 0;
    Bytes data;
};

/** A string's bytes. */
inline Bytes text(const std::string &s) {
    return Bytes(s.begin(), s.end());
}

/** Bytes written at `at`, `b` grown to hold them; little-endian for the numbers. */
///@{
inline void put(Bytes &b, size_t at, const char *s, size_t n) {
    if (b.size() < at + n)
        b.resize(at + n);
    std::memcpy(b.data() + at, s, n);
}

inline void put32(Bytes &b, size_t at, uint32_t v) {
    if (b.size() < at + 4)
        b.resize(at + 4);
    writeLE32(&b[at], v);
}

inline void put16(Bytes &b, size_t at, uint16_t v) {
    if (b.size() < at + 2)
        b.resize(at + 2);
    writeLE16(&b[at], v);
}
///@}

/** A resref in its 16 bytes, NULs after it. */
inline void putResRef(Bytes &b, size_t at, const std::string &resref) {
    if (b.size() < at + kResRefSize)
        b.resize(at + kResRefSize);
    std::memcpy(&b[at], resref.data(), std::min(resref.size(), kResRefSize));
}

/** Writes `b` to `path`, making its folders. */
inline void writeFile(const std::filesystem::path &path, const Bytes &b) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
}

/**
 * A BIF as the game's are: the table at 20, or `gap` bytes later, the bytes
 * after it in its order.
 */
inline Bytes makeBIF(const std::vector<Res> &res, uint32_t bifIndex, size_t gap = 0) {
    Bytes b;
    put(b, 0, "BIFFV1  ", 8);
    put32(b, 8, uint32_t(res.size()));
    put32(b, 12, 0);
    const size_t tableAt = kBIFHeaderSize + gap;
    put32(b, 16, uint32_t(tableAt));
    size_t at = tableAt + res.size() * kBIFResourceSize;
    b.resize(at);
    for (size_t i = 0; i < res.size(); ++i) {
        const size_t e = tableAt + i * kBIFResourceSize;
        put32(b, e, bifIndex << 20 | uint32_t(i));
        put32(b, e + 4, uint32_t(at));
        put32(b, e + 8, uint32_t(res[i].data.size()));
        put32(b, e + 12, res[i].type);
        b.resize(at + res[i].data.size());
        std::copy(res[i].data.begin(), res[i].data.end(), b.begin() + std::ptrdiff_t(at));
        at += res[i].data.size();
    }
    return b;
}

/**
 * A key for BIFs of those names (as stored) and resources; its BIF table at
 * 64, or `gap` bytes later.
 */
inline Bytes makeKey(const std::vector<std::pair<std::string, std::vector<Res>>> &bifs, size_t gap = 0) {
    Bytes b;
    put(b, 0, "KEY V1  ", 8);
    size_t resourceCount = 0;
    for (const auto &[name, res] : bifs)
        resourceCount += res.size();
    const size_t bifsAt = kKeyHeaderSize + gap;
    put32(b, 8, uint32_t(bifs.size()));
    put32(b, 12, uint32_t(resourceCount));
    put32(b, 16, uint32_t(bifsAt));
    put32(b, 24, 103);
    put32(b, 28, 309);
    b.resize(bifsAt);
    size_t nameAt = bifsAt + bifs.size() * kKeyBIFSize;
    for (size_t i = 0; i < bifs.size(); ++i) {
        const size_t e = bifsAt + i * kKeyBIFSize;
        put32(b, e, uint32_t(makeBIF(bifs[i].second, uint32_t(i)).size()));
        put32(b, e + 4, uint32_t(nameAt));
        put16(b, e + 8, uint16_t(bifs[i].first.size() + 1));
        put16(b, e + 10, 1);
        put(b, nameAt, bifs[i].first.c_str(), bifs[i].first.size() + 1);
        nameAt += bifs[i].first.size() + 1;
    }
    put32(b, 20, uint32_t(nameAt));
    size_t at = nameAt;
    for (size_t i = 0; i < bifs.size(); ++i)
        for (size_t j = 0; j < bifs[i].second.size(); ++j) {
            putResRef(b, at, bifs[i].second[j].resref);
            put16(b, at + 16, bifs[i].second[j].type);
            put32(b, at + 18, uint32_t(i) << 20 | uint32_t(j));
            at += kKeyResourceSize;
        }
    return b;
}

/**
 * An ERF with those resources and descriptions; its key list in the
 * resources' order but backwards, each id naming its resource. The game's
 * files have the descriptions, the key list and the resource list in that
 * order; `reversed` puts them the other way round.
 */
inline Bytes makeERF(const char *signature, const std::vector<Res> &res,
                     const std::vector<std::pair<uint32_t, std::string>> &strings = {}, bool reversed = false) {
    Bytes b(kERFHeaderSize);
    put(b, 0, signature, 4);
    put(b, 4, "V1.0", 4);
    Bytes block;
    for (const auto &[language, s] : strings) {
        const size_t at = block.size();
        put32(block, at, language);
        put32(block, at + 4, uint32_t(s.size()));
        put(block, at + 8, s.data(), s.size());
    }
    const size_t keyBytes = res.size() * kERFKeySize;
    const size_t listBytes = res.size() * kERFResourceSize;
    const size_t stringsAt = reversed ? kERFHeaderSize + listBytes + keyBytes : kERFHeaderSize;
    const size_t keysAt = reversed ? kERFHeaderSize + listBytes : kERFHeaderSize + block.size();
    const size_t resourcesAt = reversed ? kERFHeaderSize : keysAt + keyBytes;
    put32(b, 8, uint32_t(strings.size()));
    put32(b, 12, uint32_t(block.size()));
    put32(b, 16, uint32_t(res.size()));
    put32(b, 20, uint32_t(stringsAt));
    put32(b, 24, uint32_t(keysAt));
    put32(b, 28, uint32_t(resourcesAt));
    put32(b, 32, 103);
    put32(b, 36, 145);
    put32(b, 40, 0xcdcdcdcd);
    b.resize(kERFHeaderSize + block.size() + keyBytes + listBytes);
    std::copy(block.begin(), block.end(), b.begin() + std::ptrdiff_t(stringsAt));
    for (size_t i = 0; i < res.size(); ++i) {
        const size_t k = keysAt + (res.size() - 1 - i) * kERFKeySize;
        putResRef(b, k, res[i].resref);
        put32(b, k + 16, uint32_t(i));
        put16(b, k + 20, res[i].type);
    }
    for (size_t i = 0; i < res.size(); ++i) {
        put32(b, resourcesAt + i * kERFResourceSize, uint32_t(b.size()));
        put32(b, resourcesAt + i * kERFResourceSize + 4, uint32_t(res[i].data.size()));
        b.insert(b.end(), res[i].data.begin(), res[i].data.end());
    }
    return b;
}

/**
 * A RIM laid out as a module's: the table at 120, or `gap` bytes later. The
 * first resource is 8 bytes after the table, each next on the first
 * multiple of 4 at least 16 bytes after the end of the one before, and 10
 * NULs follow the last; one of no resources ends at its table. A dx twin's
 * steps of 128 aren't made, whatever `word20` says.
 */
inline Bytes makeRIM(const std::vector<Res> &res, uint32_t word20 = 0, size_t gap = 0) {
    Bytes b(kRIMHeaderSize);
    put(b, 0, "RIM V1.0", 8);
    const size_t tableAt = kRIMHeaderSize + gap;
    put32(b, 12, uint32_t(res.size()));
    put32(b, 16, uint32_t(tableAt));
    put32(b, 20, word20);
    b.resize(tableAt + res.size() * kRIMEntrySize);
    size_t at = b.size() + 8;
    for (size_t i = 0; i < res.size(); ++i) {
        const size_t e = tableAt + i * kRIMEntrySize;
        putResRef(b, e, res[i].resref);
        put32(b, e + 16, res[i].type);
        put32(b, e + 20, uint32_t(i));
        put32(b, e + 24, uint32_t(at));
        put32(b, e + 28, uint32_t(res[i].data.size()));
        b.resize(at);
        b.insert(b.end(), res[i].data.begin(), res[i].data.end());
        at = (b.size() + 16 + 3) / 4 * 4;
    }
    if (!res.empty())
        b.resize(b.size() + 10);
    return b;
}

} // namespace reluva::odyssey::testing
