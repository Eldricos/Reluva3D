// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/ms_compress.h"

#include "common/bytes.h"
#include "common/inflate.h"
#include "common/text.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <optional>

namespace reluva {

namespace {

constexpr std::array<uint8_t, 8> kSzdd = {'S', 'Z', 'D', 'D', 0x88, 0xf0, 0x27, 0x33};
constexpr std::array<uint8_t, 8> kSzQBasic = {'S', 'Z', ' ', 0x88, 0xf0, 0x27, 0x33, 0xd1};
constexpr std::array<uint8_t, 8> kKwaj = {'K', 'W', 'A', 'J', 0x88, 0xf0, 0x27, 0xd1};
constexpr size_t kSzddHeader = 14;
constexpr size_t kSzQBasicHeader = 12;
constexpr size_t kKwajHeader = 14;

constexpr size_t kWindow = 4096;

bool startsWith(std::span<const uint8_t> file, const std::array<uint8_t, 8> &signature) {
    return file.size() >= signature.size() && std::equal(signature.begin(), signature.end(), file.begin());
}

// The last 4096 bytes out, spaces before there are any, and all of them.
struct Output {
    std::vector<uint8_t> &out;
    size_t limit;
    size_t pos;
    std::array<uint8_t, kWindow> window{};

    Output(std::vector<uint8_t> &bytes, size_t size, size_t start) : out(bytes), limit(size), pos(start) {
        window.fill(' ');
    }
    bool full() const { return out.size() >= limit; }
    void put(uint8_t b) {
        if (full())
            return;
        out.push_back(b);
        window[pos] = b;
        pos = (pos + 1) % kWindow;
    }
    void copy(size_t from, size_t length) {
        for (size_t i = 0; i < length; ++i)
            put(window[(from + i) % kWindow]);
    }
};

// A byte of flags, then for each, lowest first, a byte as it is (1) or a
// place in the window and a length.
void unpackLzss(std::span<const uint8_t> in, Output &out) {
    size_t at = 0;
    while (at < in.size() && !out.full()) {
        const uint8_t flags = in[at++];
        for (int bit = 0; bit < 8; ++bit) {
            if (flags >> bit & 1) {
                if (at >= in.size())
                    return;
                out.put(in[at++]);
                continue;
            }
            if (at + 2 > in.size())
                return;
            out.copy(size_t(in[at] | (in[at + 1] & 0xf0) << 4), size_t(in[at + 1] & 0x0f) + 3);
            at += 2;
        }
    }
}

struct BitReader {
    std::span<const uint8_t> in;
    size_t at = 0; // in bits
    bool ended = false;

    uint32_t bits(int count) { // most significant first
        uint32_t v = 0;
        for (int i = 0; i < count; ++i, ++at) {
            if (at / 8 >= in.size()) {
                ended = true;
                return 0;
            }
            v = v << 1 | (in[at / 8] >> (7 - at % 8) & 1u);
        }
        return v;
    }
};

// Canonical Huffman codes of up to 15 bits.
class Huffman {
public:
    // Reads the codes' lengths, kept in one of four ways; false if they
    // can't be.
    bool read(BitReader &in, uint32_t way, size_t symbols) {
        std::vector<int> lengths(symbols);
        if (way == 0) {
            int all = 0;
            while (size_t(1) << all < symbols)
                ++all;
            std::fill(lengths.begin(), lengths.end(), all);
        } else if (way > 3) {
            return false;
        } else {
            int length = 0;
            for (size_t i = 0; i < symbols; ++i) {
                if (i == 0 || way == 3)
                    length = int(in.bits(4));
                else if (way == 1)
                    length = !in.bits(1) ? length : !in.bits(1) ? length + 1 : int(in.bits(4));
                else if (const uint32_t change = in.bits(2); change == 3)
                    length = int(in.bits(4));
                else
                    length += int(change) - 1;
                if (length < 0 || length > kLongest)
                    return false;
                lengths[i] = length;
            }
        }
        int room = 1;
        for (int length = 1; length <= kLongest; ++length) {
            for (size_t i = 0; i < symbols; ++i)
                if (lengths[i] == length) {
                    _symbols.push_back(uint16_t(i));
                    ++_count[size_t(length)];
                }
            room = room * 2 - _count[size_t(length)];
            if (room < 0)
                return false;
        }
        return !in.ended;
    }
    // -1 for no such code, or if the data ends in it.
    int decode(BitReader &in) const {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int length = 1; length <= kLongest; ++length) {
            code |= int(in.bits(1));
            if (in.ended)
                return -1;
            const int count = _count[size_t(length)];
            if (code - first < count)
                return _symbols[size_t(index + code - first)];
            index += count;
            first = (first + count) * 2;
            code *= 2;
        }
        return -1;
    }

private:
    static constexpr int kLongest = 15;
    std::array<int, kLongest + 1> _count{};
    std::vector<uint16_t> _symbols; // in code order
};

// KWAJ's own method: runs of bytes and copies from the window, coded with
// five sets of Huffman codes.
bool unpackLzh(std::span<const uint8_t> file, Output &out) {
    BitReader in{file};
    std::array<uint32_t, 6> ways{}; // the sixth isn't used
    for (uint32_t &way : ways)
        way = in.bits(4);
    Huffman copies;
    Huffman copiesAfterRun;
    Huffman runs;
    Huffman distances;
    Huffman literals;
    if (!copies.read(in, ways[0], 16) || !copiesAfterRun.read(in, ways[1], 16) || !runs.read(in, ways[2], 32) ||
        !distances.read(in, ways[3], 64) || !literals.read(in, ways[4], 256))
        return false;
    const Huffman *next = &copies;
    while (!out.full()) {
        const int length = next->decode(in);
        if (length < 0)
            return in.ended;
        if (length > 0) {
            const int high = distances.decode(in);
            const uint32_t low = in.bits(6);
            if (in.ended)
                return true;
            if (high < 0)
                return false;
            const size_t distance = size_t(high) << 6 | low;
            out.copy(out.pos + kWindow - distance, size_t(length) + 2);
            next = &copies;
            continue;
        }
        const int run = runs.decode(in);
        if (run < 0)
            return in.ended;
        // The longest run may be followed by more of it, any other only by a copy.
        next = run == 31 ? &copies : &copiesAfterRun;
        for (int i = 0; i <= run; ++i) {
            const int literal = literals.decode(in);
            if (literal < 0)
                return in.ended;
            out.put(uint8_t(literal));
        }
    }
    return true;
}

// Blocks of deflate data, each going on from the ones before.
Error unpackMsZip(std::span<const uint8_t> in, std::vector<uint8_t> &out, size_t limit) {
    size_t at = 0;
    while (at + 2 <= in.size()) {
        const size_t size = readLE16(&in[at]);
        at += 2;
        if (size == 0)
            break;
        if (size < 2 || size > in.size() - at || in[at] != 'C' || in[at + 1] != 'K')
            return Error::fail("A damaged block in a compressed file");
        size_t used = 0;
        if (const Error e = inflateMore(&in[at + 2], size - 2, out, used, limit))
            return e;
        at += size;
    }
    return Error::success();
}

// What a KWAJ file's header has after its fixed part.
struct KwajExtras {
    std::optional<uint32_t> size;
    std::string name; // with the ending, if it's kept
};

KwajExtras readKwajExtras(std::span<const uint8_t> file) {
    KwajExtras extras;
    const uint16_t flags = readLE16(&file[12]);
    size_t at = kKwajHeader;
    const auto skipCounted = [&] {
        if (at + 2 <= file.size())
            at += readLE16(&file[at]);
        at += 2;
    };
    const auto text = [&](size_t longest) {
        std::string s;
        while (at < file.size() && file[at] && s.size() < longest)
            s += char(file[at++]);
        if (at < file.size() && file[at] == 0)
            ++at;
        return s;
    };
    if (flags & 1) {
        if (at + 4 <= file.size())
            extras.size = readLE32(&file[at]);
        at += 4;
    }
    if (flags & 2)
        at += 2;
    if (flags & 4)
        skipCounted();
    if (flags & 8)
        extras.name = text(8);
    if (flags & 16)
        if (const std::string ending = text(3); !ending.empty() && !extras.name.empty())
            extras.name += "." + ending;
    return extras;
}

Error expandKwaj(std::span<const uint8_t> file, std::vector<uint8_t> &out, size_t maxSize) {
    if (file.size() < kKwajHeader)
        return Error::fail("The compressed file ends early");
    const uint16_t method = readLE16(&file[8]);
    const size_t start = readLE16(&file[10]);
    if (start < kKwajHeader || start > file.size())
        return Error::fail("The compressed file's header is damaged");
    const std::optional<uint32_t> size = readKwajExtras(file).size;
    if (size && *size > maxSize)
        return Error::fail("The compressed file is too large unpacked");
    // One more than allowed, to tell when it's too large.
    const size_t limit = size ? *size : maxSize + 1;
    const std::span<const uint8_t> in = file.subspan(start);
    switch (method) {
    case 0:
    case 1:
        out.assign(in.begin(), in.begin() + ptrdiff_t(std::min(in.size(), limit)));
        if (method == 1)
            for (uint8_t &b : out)
                b ^= 0xff;
        break;
    case 2: {
        Output window(out, limit, kWindow - 18);
        unpackLzss(in, window);
        break;
    }
    case 3: {
        Output window(out, limit, 0);
        if (!unpackLzh(in, window))
            return Error::fail("Damaged data in a compressed file");
        break;
    }
    case 4:
        if (const Error e = unpackMsZip(in, out, limit))
            return e;
        break;
    default:
        return Error::fail(text::format("Files compressed by method %d aren't supported", int(method)));
    }
    if (size && out.size() < *size)
        return Error::fail("The compressed file ends early");
    if (out.size() > maxSize)
        return Error::fail("The compressed file is too large unpacked");
    return Error::success();
}

// One a file system takes, with no folders in it.
bool isPlainName(const std::string &name) {
    return !name.empty() && std::all_of(name.begin(), name.end(), [](char c) {
        return uint8_t(c) > ' ' && uint8_t(c) < 0x7f && !std::strchr("\"*/:<>?\\|", c);
    });
}

} // namespace

bool isCompressedFile(std::span<const uint8_t> file) {
    return startsWith(file, kSzdd) || startsWith(file, kSzQBasic) || startsWith(file, kKwaj);
}

Error expandFile(std::span<const uint8_t> file, std::vector<uint8_t> &out, size_t maxSize) {
    out.clear();
    if (startsWith(file, kKwaj))
        return expandKwaj(file, out, maxSize);
    const bool qbasic = startsWith(file, kSzQBasic);
    if (!qbasic && !startsWith(file, kSzdd))
        return Error::fail("Not a file COMPRESS.EXE made");
    const size_t header = qbasic ? kSzQBasicHeader : kSzddHeader;
    if (file.size() < header)
        return Error::fail("The compressed file ends early");
    if (!qbasic && file[8] != 'A')
        return Error::fail("The file is compressed in an unknown way");
    const uint32_t size = readLE32(&file[header - 4]);
    if (size > maxSize)
        return Error::fail("The compressed file is too large unpacked");
    Output window(out, size, kWindow - (qbasic ? 18 : 16));
    unpackLzss(file.subspan(header), window);
    if (out.size() < size)
        return Error::fail("The compressed file ends early");
    return Error::success();
}

std::string expandedName(std::string_view name, std::span<const uint8_t> file) {
    const bool lower = std::none_of(name.begin(), name.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
    std::string given;
    if (startsWith(file, kKwaj) && file.size() >= kKwajHeader)
        given = readKwajExtras(file).name;
    else if (startsWith(file, kSzdd) && file.size() >= kSzddHeader && file[9] && !name.empty() &&
             (name.back() == '_' || name.back() == '$'))
        given = std::string(name.substr(0, name.size() - 1)) + char(file[9]);
    if (!isPlainName(given.substr(given.empty() ? 0 : given.size() - 1)) ||
        (startsWith(file, kKwaj) && !isPlainName(given)))
        return std::string(name);
    return lower ? text::toLower(given) : given;
}

} // namespace reluva
