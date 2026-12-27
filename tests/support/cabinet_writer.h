// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Builds Microsoft cabinets for tests, a set of them where asked, laid out
// as Microsoft's cabinet format has them. MSZIP's blocks are deflated with
// the fixed codes (RFC 1951), copying from the blocks before where they can;
// LZX's are packed by tests/support/lzx_writer.h.

#pragma once

#include "tests/support/lzx_writer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::test {

/** A file to put in a cabinet. */
struct CabFile {
    std::string name;
    std::vector<uint8_t> data;
    uint16_t attributes = 0x20;
};

/** A folder: its files, packed together. */
struct CabFolder {
    std::vector<CabFile> files;
    /**
     * 0 none, 1 MSZIP, LZX (3) with its window in bits 8 to 12 (0x1503 for
     * 2 MB), its blocks of 32,768 bytes whatever the layout says; Quantum
     * (2) is written as made-up bytes.
     */
    uint16_t compression = 1;
};

/**
 * Where a cabinet of a set ends: after `blocks` whole data blocks of
 * folder `folder`, and `bytes` of the next block's packed bytes (at most
 * all but its last), which go on in the next cabinet. `blocks` the
 * folder's count ends it with the folder.
 */
struct CabCut {
    size_t folder = 0;
    size_t blocks = 0;
    size_t bytes = 0;
};

/** How to lay the set out. */
struct CabLayout {
    size_t blockSize = 32768;
    std::vector<CabCut> cuts;
    /** Each cabinet's name, which the one before gives as its next's. */
    std::vector<std::string> names = {"one.cab", "two.cab", "three.cab", "four.cab"};
    uint16_t set = 1111;
    /** Reserved bytes in the header, each folder and each data block (flag 4). */
    uint16_t headerReserve = 0;
    uint8_t folderReserve = 0;
    uint8_t blockReserve = 0;
    bool checksums = true;
    /** How each LZX folder is packed, by its index; its window is its compression's. One past the end: the defaults. */
    std::vector<LzxOptions> lzx;
};

namespace detail {

// Bits written lowest first, as deflate packs them.
struct BitWriter {
    std::vector<uint8_t> out;
    uint32_t bits = 0;
    int count = 0;

    void put(uint32_t value, int n) {
        for (int i = 0; i < n; ++i) {
            bits |= ((value >> i) & 1) << count;
            if (++count == 8) {
                out.push_back(uint8_t(bits));
                bits = 0;
                count = 0;
            }
        }
    }
    // A Huffman code: its highest bit first.
    void code(uint32_t value, int n) {
        for (int i = n - 1; i >= 0; --i)
            put((value >> i) & 1, 1);
    }
    void flush() {
        if (count)
            out.push_back(uint8_t(bits));
        bits = 0;
        count = 0;
    }
};

inline void fixedSymbol(BitWriter &w, int symbol) {
    if (symbol < 144)
        w.code(0x30 + symbol, 8);
    else if (symbol < 256)
        w.code(0x190 + symbol - 144, 9);
    else if (symbol < 280)
        w.code(symbol - 256, 7);
    else
        w.code(0xc0 + symbol - 280, 8);
}

/** `data` deflated as one block with the fixed codes; it may copy from the `history` before it. */
inline std::vector<uint8_t> deflateFixed(const std::vector<uint8_t> &history, const std::vector<uint8_t> &data) {
    static constexpr std::array<int, 29> kLengthBase = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                                        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr std::array<int, 29> kLengthExtra = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                                         2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr std::array<int, 30> kDistBase = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                                      33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                                      1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    std::vector<uint8_t> all(history.end() - std::ptrdiff_t(std::min<size_t>(history.size(), 32768)), history.end());
    const size_t start = all.size();
    all.insert(all.end(), data.begin(), data.end());
    BitWriter w;
    w.put(1, 1); // the last block
    w.put(1, 2); // fixed codes
    std::unordered_map<uint32_t, std::vector<size_t>> seen;
    const auto key = [&](size_t at) {
        return uint32_t(all[at]) | uint32_t(all[at + 1]) << 8 | uint32_t(all[at + 2]) << 16;
    };
    for (size_t at = 0; at + 2 < start; ++at)
        seen[key(at)].push_back(at);
    for (size_t at = start; at < all.size();) {
        size_t best = 0;
        size_t from = 0;
        if (at + 2 < all.size()) {
            const auto found = seen.find(key(at));
            if (found != seen.end()) {
                const std::vector<size_t> &list = found->second;
                for (size_t k = list.size(); k-- > 0 && list.size() - k <= 16;) {
                    if (at - list[k] > 32768)
                        break;
                    size_t n = 0;
                    while (n < 258 && at + n < all.size() && all[list[k] + n] == all[at + n])
                        ++n;
                    if (n > best) {
                        best = n;
                        from = list[k];
                    }
                }
            }
        }
        const size_t step = best >= 3 ? best : 1;
        if (best >= 3) {
            int l = 28;
            while (kLengthBase[size_t(l)] > int(best))
                --l;
            fixedSymbol(w, 257 + l);
            w.put(uint32_t(int(best) - kLengthBase[size_t(l)]), kLengthExtra[size_t(l)]);
            const int distance = int(at - from);
            int d = 29;
            while (kDistBase[size_t(d)] > distance)
                --d;
            w.code(uint32_t(d), 5);
            w.put(uint32_t(distance - kDistBase[size_t(d)]), d < 4 ? 0 : d / 2 - 1);
        } else {
            fixedSymbol(w, all[at]);
        }
        for (size_t k = 0; k < step; ++k, ++at)
            if (at + 2 < all.size())
                seen[key(at)].push_back(at);
    }
    fixedSymbol(w, 256);
    w.flush();
    return w.out;
}

inline void put16(std::vector<uint8_t> &b, uint32_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}

inline void put32(std::vector<uint8_t> &b, uint32_t v) {
    put16(b, v & 0xffff);
    put16(b, v >> 16);
}

inline uint32_t cabChecksum(const uint8_t *p, size_t n, uint32_t seed) {
    uint32_t sum = seed;
    size_t i = 0;
    for (; i + 4 <= n; i += 4)
        sum ^= uint32_t(p[i]) | uint32_t(p[i + 1]) << 8 | uint32_t(p[i + 2]) << 16 | uint32_t(p[i + 3]) << 24;
    uint32_t rest = 0;
    for (; i < n; ++i)
        rest = rest << 8 | p[i];
    return sum ^ rest;
}

} // namespace detail

/** The cabinets holding `folders`, one more than `layout.cuts` has. */
inline std::vector<std::vector<uint8_t>> makeCabinets(const std::vector<CabFolder> &folders,
                                                      const CabLayout &layout = {}) {
    using detail::put16;
    using detail::put32;
    struct Block {
        std::vector<uint8_t> packed;
        size_t unpacked = 0;
        size_t start = 0; // in the folder's unpacked data
    };
    std::vector<std::vector<Block>> blocks(folders.size());
    for (size_t f = 0; f < folders.size(); ++f) {
        std::vector<uint8_t> all;
        for (const CabFile &file : folders[f].files)
            all.insert(all.end(), file.data.begin(), file.data.end());
        if ((folders[f].compression & 0x0f) == 3) {
            LzxOptions options = f < layout.lzx.size() ? layout.lzx[f] : LzxOptions{};
            options.windowBits = folders[f].compression >> 8 & 0x1f;
            const std::vector<std::vector<uint8_t>> frames = lzxFrames(all, options);
            for (size_t i = 0; i < frames.size(); ++i)
                blocks[f].push_back({frames[i], std::min<size_t>(32768, all.size() - i * 32768), i * 32768});
            continue;
        }
        for (size_t at = 0; at < all.size(); at += layout.blockSize) {
            const std::vector<uint8_t> history(all.begin(), all.begin() + std::ptrdiff_t(at));
            const std::vector<uint8_t> part(all.begin() + std::ptrdiff_t(at),
                                            all.begin() + std::ptrdiff_t(std::min(all.size(), at + layout.blockSize)));
            Block b{{}, part.size(), at};
            if (folders[f].compression == 0) {
                b.packed = part;
            } else if (folders[f].compression == 1) {
                b.packed = {'C', 'K'};
                const std::vector<uint8_t> d = detail::deflateFixed(history, part);
                b.packed.insert(b.packed.end(), d.begin(), d.end());
            } else {
                b.packed.assign(part.size() / 2 + 1, 0x5a);
            }
            blocks[f].push_back(std::move(b));
        }
    }

    // Each cabinet's pieces of blocks, in order.
    struct Piece {
        size_t folder;
        size_t block;
        size_t from;
        size_t size;
        bool cut; // the block goes on in the next cabinet
    };
    std::vector<std::vector<Piece>> cabinets(1);
    size_t cut = 0;
    for (size_t f = 0; f < folders.size(); ++f) {
        for (size_t b = 0; b <= blocks[f].size(); ++b) {
            size_t from = 0;
            while (cut < layout.cuts.size() && layout.cuts[cut].folder == f && layout.cuts[cut].blocks == b) {
                // Kept short of the block's end: some blocks pack very small.
                const size_t n =
                    b < blocks[f].size() ? std::min(layout.cuts[cut].bytes, blocks[f][b].packed.size() - 1) : 0;
                if (n)
                    cabinets.back().push_back({f, b, 0, n, true});
                from = n;
                cabinets.emplace_back();
                ++cut;
            }
            if (b < blocks[f].size())
                cabinets.back().push_back({f, b, from, blocks[f][b].packed.size() - from, false});
        }
    }

    // Which part of each folder's unpacked data each cabinet holds blocks of.
    const size_t count = cabinets.size();
    std::vector<std::vector<std::pair<size_t, size_t>>> range(
        count, std::vector<std::pair<size_t, size_t>>(folders.size(), {SIZE_MAX, 0}));
    for (size_t c = 0; c < count; ++c)
        for (const Piece &p : cabinets[c]) {
            const Block &b = blocks[p.folder][p.block];
            auto &r = range[c][p.folder];
            r.first = std::min(r.first, b.start);
            r.second = std::max(r.second, b.start + b.unpacked);
        }
    // Each cabinet's folders, by the set's index; and its file entries.
    struct Entry {
        const CabFile *file;
        size_t offset;
        size_t folder;
        uint16_t marker;
    };
    std::vector<std::vector<size_t>> folderList(count);
    for (size_t c = 0; c < count; ++c)
        for (const Piece &p : cabinets[c])
            if (folderList[c].empty() || folderList[c].back() != p.folder)
                folderList[c].push_back(p.folder);
    std::vector<std::vector<Entry>> entries(count);
    for (size_t f = 0; f < folders.size(); ++f) {
        size_t offset = 0;
        for (const CabFile &file : folders[f].files) {
            const size_t end = offset + file.data.size();
            std::vector<size_t> in;
            for (size_t c = 0; c < count; ++c) {
                const auto &r = range[c][f];
                if (r.first == SIZE_MAX)
                    continue;
                const bool overlaps = file.data.empty() ? (offset >= r.first && offset <= r.second && in.empty())
                                                        : (offset < r.second && end > r.first);
                if (overlaps)
                    in.push_back(c);
            }
            for (size_t k = 0; k < in.size(); ++k) {
                const size_t c = in[k];
                const size_t local =
                    size_t(std::find(folderList[c].begin(), folderList[c].end(), f) - folderList[c].begin());
                const uint16_t marker = in.size() == 1       ? uint16_t(local)
                                        : k == 0             ? 0xfffe
                                        : k + 1 == in.size() ? 0xfffd
                                                             : 0xffff;
                entries[c].push_back({&file, offset, f, marker});
            }
            offset = end;
        }
    }

    std::vector<std::vector<uint8_t>> out;
    for (size_t c = 0; c < count; ++c) {
        const bool previous = c > 0;
        const bool next = c + 1 < count;
        const bool reserve = layout.headerReserve || layout.folderReserve || layout.blockReserve;
        std::vector<uint8_t> head;
        if (reserve) {
            put16(head, layout.headerReserve);
            head.push_back(layout.folderReserve);
            head.push_back(layout.blockReserve);
            head.resize(head.size() + layout.headerReserve, 0xaa);
        }
        const auto text = [&](const std::string &s) {
            head.insert(head.end(), s.begin(), s.end());
            head.push_back(0);
        };
        if (previous) {
            text(layout.names[c - 1]);
            text("");
        }
        if (next) {
            text(layout.names[c + 1]);
            text("Disk");
        }
        const size_t foldersAt = 36 + head.size();
        const size_t filesAt = foldersAt + folderList[c].size() * (8u + layout.folderReserve);
        std::vector<uint8_t> files;
        for (const Entry &e : entries[c]) {
            put32(files, uint32_t(e.file->data.size()));
            put32(files, uint32_t(e.offset));
            put16(files, e.marker);
            put16(files, 0x3a21);
            put16(files, 0x6000);
            put16(files, e.file->attributes);
            files.insert(files.end(), e.file->name.begin(), e.file->name.end());
            files.push_back(0);
        }
        // The data blocks, and where each folder's first is.
        std::vector<uint8_t> data;
        std::vector<std::pair<size_t, size_t>> firstAndCount(folderList[c].size(), {SIZE_MAX, 0});
        const size_t dataAt = filesAt + files.size();
        for (const Piece &p : cabinets[c]) {
            const size_t local =
                size_t(std::find(folderList[c].begin(), folderList[c].end(), p.folder) - folderList[c].begin());
            auto &fc = firstAndCount[local];
            if (fc.first == SIZE_MAX)
                fc.first = dataAt + data.size();
            ++fc.second;
            const Block &b = blocks[p.folder][p.block];
            std::vector<uint8_t> header;
            put16(header, uint32_t(p.size));
            put16(header, p.cut ? 0 : uint32_t(b.unpacked));
            header.resize(header.size() + layout.blockReserve, 0xbb);
            const uint8_t *bytes = b.packed.data() + p.from;
            const uint32_t sum = layout.checksums ? detail::cabChecksum(header.data(), header.size(),
                                                                        detail::cabChecksum(bytes, p.size, 0))
                                                  : 0;
            put32(data, sum);
            data.insert(data.end(), header.begin(), header.end());
            data.insert(data.end(), bytes, bytes + p.size);
        }
        std::vector<uint8_t> cab;
        cab.insert(cab.end(), {'M', 'S', 'C', 'F'});
        put32(cab, 0);
        put32(cab, uint32_t(dataAt + data.size()));
        put32(cab, 0);
        put32(cab, uint32_t(filesAt));
        put32(cab, 0);
        cab.push_back(3);
        cab.push_back(1);
        put16(cab, uint32_t(folderList[c].size()));
        put16(cab, uint32_t(entries[c].size()));
        put16(cab, (previous ? 1 : 0) | (next ? 2 : 0) | (reserve ? 4 : 0));
        put16(cab, layout.set);
        put16(cab, uint32_t(c));
        cab.insert(cab.end(), head.begin(), head.end());
        for (size_t f = 0; f < folderList[c].size(); ++f) {
            put32(cab, uint32_t(firstAndCount[f].first));
            put16(cab, uint32_t(firstAndCount[f].second));
            put16(cab, folders[folderList[c][f]].compression);
            cab.resize(cab.size() + layout.folderReserve, 0xcc);
        }
        cab.insert(cab.end(), files.begin(), files.end());
        cab.insert(cab.end(), data.begin(), data.end());
        out.push_back(std::move(cab));
    }
    return out;
}

} // namespace reluva::test
