// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Packs data with LZX for tests, as a cabinet's frames, laid out as
// Microsoft's published LZX format and [MS-PATCH] have it (docs/common/lzx.md):
// verbatim, aligned offset and uncompressed blocks, greedy matches that
// take a repeated offset where one fits, and x86 calls translated.

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <optional>
#include <unordered_map>
#include <vector>

namespace reluva::test {

/** One LZX block: its type (1 verbatim, 2 aligned offset, 3 uncompressed) and the bytes it unpacks to. */
struct LzxBlock {
    int type = 1;
    size_t size = 0;
};

/** What a packing used, for a test to see it was what it meant to try. */
struct LzxStats {
    std::array<size_t, 3> repeated{}; ///< matches by R0, R1, R2
    size_t matches = 0;
    size_t longMatches = 0;    ///< over 8 bytes: with the length tree
    size_t alignedMatches = 0; ///< with aligned offset bits
    size_t acrossFrames = 0;
    size_t calls = 0;         ///< x86 calls translated
    size_t wholeWordPads = 0; ///< uncompressed blocks begun at a word's start
};

/** How to pack. */
struct LzxOptions {
    int windowBits = 21;
    /** The blocks, in order; the last takes what they leave. None: one verbatim block. */
    std::vector<LzxBlock> blocks;
    /** The header's translation size: x86 calls translated when there is one. */
    std::optional<int32_t> translationSize;
    /** Whether matches may run on from one frame into the next, as the patches' cabinets' do. */
    bool acrossFrames = true;
    bool matches = true;
    /** Uncompressed blocks' repeated offsets as stored; none: the ones the blocks before leave. */
    std::optional<std::array<uint32_t, 3>> storedOffsets;
    LzxStats *stats = nullptr;
};

namespace detail {

// Words of 16 bits, little-endian, each filled from its highest bit.
struct LzxBits {
    std::vector<uint8_t> out;
    uint32_t word = 0;
    int count = 0;

    void put(uint32_t value, int n) {
        for (int i = n - 1; i >= 0; --i) {
            word = word << 1 | ((value >> i) & 1);
            if (++count == 16) {
                out.push_back(uint8_t(word));
                out.push_back(uint8_t(word >> 8));
                word = 0;
                count = 0;
            }
        }
    }
    // To the next word; with `whole`, a whole word when at one's start.
    void align(bool whole = false) {
        if (count)
            put(0, 16 - count);
        else if (whole)
            put(0, 16);
    }
};

// Code lengths for `freq`, none over `longest`: Huffman's, the counts
// halved until they fit. Two codes at least where anything is used.
inline std::vector<uint8_t> codeLengths(std::vector<uint32_t> freq, int longest) {
    const size_t n = freq.size();
    std::vector<uint8_t> lengths(n, 0);
    size_t used = size_t(std::count_if(freq.begin(), freq.end(), [](uint32_t f) { return f > 0; }));
    if (used == 0)
        return lengths;
    if (used == 1)
        for (size_t i = 0; i < n; ++i)
            if (freq[i] == 0) {
                freq[i] = 1;
                break;
            }
    for (;;) {
        struct Node {
            uint64_t weight;
            std::vector<size_t> symbols;
        };
        std::vector<Node> nodes;
        for (size_t i = 0; i < n; ++i)
            if (freq[i])
                nodes.push_back({freq[i], {i}});
        std::fill(lengths.begin(), lengths.end(), 0);
        while (nodes.size() > 1) {
            std::stable_sort(nodes.begin(), nodes.end(),
                             [](const Node &a, const Node &b) { return a.weight < b.weight; });
            Node merged{nodes[0].weight + nodes[1].weight, nodes[0].symbols};
            merged.symbols.insert(merged.symbols.end(), nodes[1].symbols.begin(), nodes[1].symbols.end());
            for (size_t s : merged.symbols)
                ++lengths[s];
            nodes.erase(nodes.begin(), nodes.begin() + 2);
            nodes.push_back(std::move(merged));
        }
        if (*std::max_element(lengths.begin(), lengths.end()) <= longest)
            return lengths;
        for (uint32_t &f : freq)
            if (f)
                f = f / 2 + 1;
    }
}

// The canonical codes for `lengths`.
inline std::vector<uint32_t> canonicalCodes(const std::vector<uint8_t> &lengths) {
    std::vector<uint32_t> codes(lengths.size(), 0);
    uint32_t code = 0;
    for (int len = 1; len <= 16; ++len) {
        for (size_t i = 0; i < lengths.size(); ++i)
            if (lengths[i] == len)
                codes[i] = code++;
        code <<= 1;
    }
    return codes;
}

struct LzxTree {
    std::vector<uint8_t> lengths;
    std::vector<uint32_t> codes;

    void make(const std::vector<uint32_t> &freq, int longest) {
        lengths = codeLengths(freq, longest);
        codes = canonicalCodes(lengths);
    }
    void put(LzxBits &bits, size_t symbol) const { bits.put(codes[symbol], lengths[symbol]); }
};

// Lengths `next[first..last)` written as changes to `prev`, with the
// pretree: runs of zeros (17, 18), of one length (19), else each changed.
inline void writeLengths(LzxBits &bits, const std::vector<uint8_t> &prev, const std::vector<uint8_t> &next,
                         size_t first, size_t last) {
    struct Code {
        int code;
        uint32_t extra;
        int extraBits;
        int same; // for 19: the change after it
    };
    std::vector<Code> codes;
    const auto change = [&](size_t x, uint8_t len) { return (prev[x] + 17 - len) % 17; };
    for (size_t x = first; x < last;) {
        size_t run = 1;
        while (x + run < last && next[x + run] == next[x])
            ++run;
        if (next[x] == 0 && run >= 20) {
            run = std::min<size_t>(run, 51);
            codes.push_back({18, uint32_t(run - 20), 5, 0});
        } else if (next[x] == 0 && run >= 4) {
            run = std::min<size_t>(run, 19);
            codes.push_back({17, uint32_t(run - 4), 4, 0});
        } else if (run >= 4) {
            run = std::min<size_t>(run, 5);
            codes.push_back({19, uint32_t(run - 4), 1, change(x, next[x])});
        } else {
            run = 1;
            codes.push_back({change(x, next[x]), 0, 0, 0});
        }
        x += run;
    }
    std::vector<uint32_t> freq(20, 0);
    for (const Code &c : codes) {
        ++freq[size_t(c.code)];
        if (c.code == 19)
            ++freq[size_t(c.same)];
    }
    LzxTree pretree;
    pretree.make(freq, 15);
    for (uint8_t l : pretree.lengths)
        bits.put(l, 4);
    for (const Code &c : codes) {
        pretree.put(bits, size_t(c.code));
        bits.put(c.extra, c.extraBits);
        if (c.code == 19)
            pretree.put(bits, size_t(c.same));
    }
}

inline int lzxFooterBits(size_t slot) {
    return slot < 4 ? 0 : std::min(int(slot - 2) / 2, 17);
}

// x86 calls made absolute, as an encoder does before packing a frame.
inline size_t translateCalls(std::vector<uint8_t> &data, int32_t translationSize) {
    size_t calls = 0;
    for (size_t start = 0; start < data.size() && start < (size_t(1) << 30); start += 32768) {
        const size_t size = std::min<size_t>(32768, data.size() - start);
        if (size <= 10)
            continue;
        for (size_t i = 0; i < size - 10; ++i) {
            uint8_t *p = data.data() + start + i;
            if (p[0] != 0xe8)
                continue;
            const auto at = int32_t(start + i);
            const auto relative =
                int32_t(uint32_t(p[1]) | uint32_t(p[2]) << 8 | uint32_t(p[3]) << 16 | uint32_t(p[4]) << 24);
            const int64_t target = int64_t(at) + relative;
            if (target >= 0 && target < int64_t(translationSize) + at) {
                const auto value = int32_t(target >= translationSize ? relative - translationSize : target);
                for (int k = 0; k < 4; ++k)
                    p[1 + k] = uint8_t(uint32_t(value) >> (8 * k));
                ++calls;
            }
            i += 4;
        }
    }
    return calls;
}

} // namespace detail

/** `data` packed with LZX, as a cabinet folder's frames: each unpacks to 32,768 bytes but the last. */
inline std::vector<std::vector<uint8_t>> lzxFrames(std::vector<uint8_t> data, const LzxOptions &options = {}) {
    using detail::LzxBits;
    using detail::LzxTree;
    constexpr size_t kFrame = 32768;
    if (data.empty())
        return {};
    LzxStats unused;
    LzxStats &stats = options.stats ? *options.stats : unused;
    if (options.translationSize)
        stats.calls = detail::translateCalls(data, *options.translationSize);
    const size_t window = size_t(1) << options.windowBits;
    size_t slots = 0;
    std::vector<uint32_t> base(1, 0);
    while (base.back() < window) {
        base.push_back(base.back() + (1u << detail::lzxFooterBits(slots)));
        ++slots;
    }
    const size_t mainElements = 256 + 8 * slots;

    std::vector<LzxBlock> blocks = options.blocks;
    if (blocks.empty())
        blocks.push_back({1, data.size()});
    size_t planned = 0;
    for (size_t i = 0; i + 1 < blocks.size(); ++i)
        planned += blocks[i].size;
    blocks.back().size = data.size() - std::min(planned, data.size());

    std::vector<std::vector<uint8_t>> frames;
    LzxBits bits;
    size_t pos = 0; // bytes the stream has unpacked to so far
    size_t boundary = kFrame;
    const auto cut = [&] {
        bits.align();
        frames.push_back(std::move(bits.out));
        bits.out.clear();
    };
    const auto advance = [&](size_t n) {
        pos += n;
        if (pos >= boundary && pos > 0) {
            cut();
            boundary += kFrame;
        }
    };
    bits.put(options.translationSize ? 1 : 0, 1);
    if (options.translationSize) {
        bits.put(uint32_t(*options.translationSize) >> 16, 16);
        bits.put(uint32_t(*options.translationSize) & 0xffff, 16);
    }

    std::array<uint32_t, 3> repeated = {1, 1, 1};
    std::unordered_map<uint32_t, std::vector<size_t>> seen;
    const auto key = [&](size_t at) {
        return uint32_t(data[at]) | uint32_t(data[at + 1]) << 8 | uint32_t(data[at + 2]) << 16;
    };
    const auto remember = [&](size_t from, size_t to) {
        for (size_t at = from; at < to; ++at)
            if (at + 2 < data.size())
                seen[key(at)].push_back(at);
    };
    std::vector<uint8_t> mainPrev(mainElements, 0);
    std::vector<uint8_t> lengthPrev(249, 0);

    size_t at = 0;
    for (const LzxBlock &block : blocks) {
        if (block.size == 0)
            continue;
        const size_t end = at + block.size;
        bits.put(uint32_t(block.type), 3);
        bits.put(uint32_t(block.size), 24);
        if (block.type == 3) {
            if (bits.count == 0)
                ++stats.wholeWordPads;
            bits.align(true);
            if (options.storedOffsets)
                repeated = *options.storedOffsets;
            for (uint32_t r : repeated)
                for (int k = 0; k < 4; ++k)
                    bits.out.push_back(uint8_t(r >> (8 * k)));
            for (; at < end; ++at) {
                bits.out.push_back(data[at]);
                if (at + 1 == end && (block.size & 1))
                    bits.out.push_back(0);
                remember(at, at + 1);
                advance(1);
            }
            continue;
        }
        // The block's matches and literals first, for its trees.
        struct Token {
            size_t length = 0; // 0 for a literal
            uint8_t literal = 0;
            size_t slot = 0;
            uint32_t footer = 0;
        };
        std::vector<Token> tokens;
        for (size_t p = at; p < end;) {
            size_t longest = std::min<size_t>(257, end - p);
            if (!options.acrossFrames)
                longest = std::min(longest, kFrame - p % kFrame);
            size_t best = 0;
            size_t bestOffset = 0;
            const auto measure = [&](size_t offset) {
                size_t n = 0;
                while (n < longest && data[p - offset + n] == data[p + n])
                    ++n;
                return n;
            };
            if (options.matches) {
                for (uint32_t r : repeated)
                    if (r <= p && r < window - 3)
                        if (const size_t n = measure(r); n >= 2 && n > best) {
                            best = n;
                            bestOffset = r;
                        }
                if (p + 2 < data.size())
                    if (const auto found = seen.find(key(p)); found != seen.end())
                        for (size_t k = found->second.size(); k-- > 0 && found->second.size() - k <= 32;) {
                            const size_t offset = p - found->second[k];
                            if (offset >= window - 3)
                                break;
                            if (const size_t n = measure(offset); n > best + 1) {
                                best = n;
                                bestOffset = offset;
                            }
                        }
            }
            if (best < 2) {
                tokens.push_back({0, data[p], 0, 0});
                remember(p, p + 1);
                ++p;
                continue;
            }
            Token t;
            t.length = best;
            ++stats.matches;
            if (best > 8)
                ++stats.longMatches;
            if (p / kFrame != (p + best - 1) / kFrame)
                ++stats.acrossFrames;
            const auto r = std::find(repeated.begin(), repeated.end(), uint32_t(bestOffset));
            if (r != repeated.end()) {
                t.slot = size_t(r - repeated.begin());
                ++stats.repeated[t.slot];
                std::swap(repeated[0], repeated[t.slot]);
            } else {
                const uint32_t formatted = uint32_t(bestOffset) + 2;
                while (base[t.slot + 1] <= formatted)
                    ++t.slot;
                t.footer = formatted - base[t.slot];
                repeated = {uint32_t(bestOffset), repeated[0], repeated[1]};
            }
            tokens.push_back(t);
            remember(p, p + best);
            p += best;
        }
        std::vector<uint32_t> mainFreq(mainElements, 0);
        std::vector<uint32_t> lengthFreq(249, 0);
        std::vector<uint32_t> alignedFreq(8, 0);
        const auto alignedBits = [&](const Token &t) { return block.type == 2 && detail::lzxFooterBits(t.slot) >= 3; };
        for (const Token &t : tokens) {
            if (t.length == 0) {
                ++mainFreq[t.literal];
                continue;
            }
            const size_t header = std::min<size_t>(t.length - 2, 7);
            ++mainFreq[256 + t.slot * 8 + header];
            if (header == 7)
                ++lengthFreq[t.length - 9];
            if (alignedBits(t)) {
                ++alignedFreq[t.footer & 7];
                ++stats.alignedMatches;
            }
        }
        LzxTree mainTree;
        LzxTree lengthTree;
        LzxTree alignedTree;
        mainTree.make(mainFreq, 16);
        lengthTree.make(lengthFreq, 16);
        if (block.type == 2) {
            // Every aligned value given a code, so that any block's tree is whole.
            for (uint32_t &f : alignedFreq)
                ++f;
            alignedTree.make(alignedFreq, 7);
            for (uint8_t l : alignedTree.lengths)
                bits.put(l, 3);
        }
        detail::writeLengths(bits, mainPrev, mainTree.lengths, 0, 256);
        detail::writeLengths(bits, mainPrev, mainTree.lengths, 256, mainElements);
        detail::writeLengths(bits, lengthPrev, lengthTree.lengths, 0, 249);
        mainPrev = mainTree.lengths;
        lengthPrev = lengthTree.lengths;
        for (const Token &t : tokens) {
            if (t.length == 0) {
                mainTree.put(bits, t.literal);
                advance(1);
                continue;
            }
            const size_t header = std::min<size_t>(t.length - 2, 7);
            mainTree.put(bits, 256 + t.slot * 8 + header);
            if (header == 7)
                lengthTree.put(bits, t.length - 9);
            const int extra = detail::lzxFooterBits(t.slot);
            if (alignedBits(t)) {
                bits.put(t.footer >> 3, extra - 3);
                alignedTree.put(bits, t.footer & 7);
            } else {
                bits.put(t.footer, extra);
            }
            advance(t.length);
        }
        at = end;
    }
    if (pos > boundary - kFrame || frames.empty())
        cut();
    return frames;
}

} // namespace reluva::test
