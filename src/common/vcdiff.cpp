// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/vcdiff.h"

#include <array>
#include <fstream>
#include <istream>
#include <limits>
#include <vector>

namespace reluva {

namespace {

// The header's indicator bits (RFC 3284 4.1), and xdelta3's application
// header beside them.
constexpr uint8_t kSecondaryCompression = 0x01;
constexpr uint8_t kOwnCodeTable = 0x02;
constexpr uint8_t kApplicationHeader = 0x04;
// A window's (4.2), and xdelta3's checksum of its target.
constexpr uint8_t kFromSource = 0x01;
constexpr uint8_t kFromTarget = 0x02;
constexpr uint8_t kAdler32 = 0x04;
constexpr uint64_t kApplicationHeaderLimit = 64 * 1024;

enum class Op : uint8_t { kNone, kAdd, kRun, kCopy };

struct Instruction {
    Op op = Op::kNone;
    uint8_t size = 0; ///< 0: the size follows in the instructions
    uint8_t mode = 0;
};

using CodeTable = std::array<std::array<Instruction, 2>, 256>;

// The default code table (5.6), built as the RFC lays it out.
const CodeTable &defaultCodeTable() {
    static const CodeTable kTable = [] {
        CodeTable table{};
        size_t i = 0;
        table[i++][0] = {Op::kRun, 0, 0};
        for (uint8_t size = 0; size <= 17; ++size)
            table[i++][0] = {Op::kAdd, size, 0};
        for (uint8_t mode = 0; mode <= 8; ++mode) {
            table[i++][0] = {Op::kCopy, 0, mode};
            for (uint8_t size = 4; size <= 18; ++size)
                table[i++][0] = {Op::kCopy, size, mode};
        }
        for (uint8_t mode = 0; mode <= 5; ++mode)
            for (uint8_t add = 1; add <= 4; ++add)
                for (uint8_t copy = 4; copy <= 6; ++copy)
                    table[i++] = {Instruction{Op::kAdd, add, 0}, Instruction{Op::kCopy, copy, mode}};
        for (uint8_t mode = 6; mode <= 8; ++mode)
            for (uint8_t add = 1; add <= 4; ++add)
                table[i++] = {Instruction{Op::kAdd, add, 0}, Instruction{Op::kCopy, 4, mode}};
        for (uint8_t mode = 0; mode <= 8; ++mode)
            table[i++] = {Instruction{Op::kCopy, 4, mode}, Instruction{Op::kAdd, 1, 0}};
        return table;
    }();
    return kTable;
}

// Bytes in memory read in order, failing past the end.
class Section {
public:
    Section(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    bool empty() const { return _at == _size; }
    bool byte(uint8_t &out) {
        if (_at == _size)
            return false;
        out = _data[_at++];
        return true;
    }
    // A variable-length integer (2): base 128, most significant first,
    // the top bit set on all but the last byte.
    bool integer(uint64_t &out) {
        uint64_t value = 0;
        uint8_t b = 0;
        do {
            if (!byte(b) || value > (std::numeric_limits<uint64_t>::max() >> 7))
                return false;
            value = (value << 7) | (b & 0x7f);
        } while (b & 0x80);
        out = value;
        return true;
    }
    bool take(uint64_t size, const uint8_t *&out) {
        if (size > _size - _at)
            return false;
        out = _data + _at;
        _at += size;
        return true;
    }
    Section split(uint64_t size) {
        const uint8_t *start = nullptr;
        if (!take(size, start))
            return {nullptr, 0};
        return {start, size};
    }

private:
    const uint8_t *_data;
    size_t _size;
    size_t _at = 0;
};

bool readByte(std::istream &in, uint8_t &out) {
    const auto c = in.get();
    if (c == std::istream::traits_type::eof())
        return false;
    out = static_cast<uint8_t>(c);
    return true;
}

bool readInteger(std::istream &in, uint64_t &out) {
    uint64_t value = 0;
    uint8_t b = 0;
    do {
        if (!readByte(in, b) || value > (std::numeric_limits<uint64_t>::max() >> 7))
            return false;
        value = (value << 7) | (b & 0x7f);
    } while (b & 0x80);
    out = value;
    return true;
}

bool readBytes(std::istream &in, uint64_t size, std::vector<uint8_t> &out) {
    out.resize(size);
    in.read(reinterpret_cast<char *>(out.data()), static_cast<std::streamsize>(size));
    return static_cast<uint64_t>(in.gcount()) == size;
}

uint32_t adler32(const std::vector<uint8_t> &bytes) {
    constexpr uint32_t kModulus = 65521;
    uint32_t a = 1;
    uint32_t b = 0;
    for (const uint8_t byte : bytes) {
        a = (a + byte) % kModulus;
        b = (b + a) % kModulus;
    }
    return (b << 16) | a;
}

// The address cache (5.1), which COPY's modes read addresses through.
class AddressCache {
public:
    bool decode(uint8_t mode, uint64_t here, Section &addresses, uint64_t &out) {
        uint64_t value = 0;
        if (mode == 0) {
            if (!addresses.integer(value))
                return false;
            out = value;
        } else if (mode == 1) {
            if (!addresses.integer(value))
                return false;
            // Past the start wraps round, which the caller's range check refuses.
            out = here - value;
        } else if (mode < 2 + kNear) {
            if (!addresses.integer(value) || value > std::numeric_limits<uint64_t>::max() - _near[mode - 2])
                return false;
            out = _near[mode - 2] + value;
        } else if (mode < 2 + kNear + kSame) {
            uint8_t b = 0;
            if (!addresses.byte(b))
                return false;
            out = _same[(mode - 2 - kNear) * 256 + b];
        } else {
            return false;
        }
        _near[_next] = out;
        _next = (_next + 1) % kNear;
        _same[out % _same.size()] = out;
        return true;
    }

private:
    static constexpr size_t kNear = 4;
    static constexpr size_t kSame = 3;
    std::array<uint64_t, kNear> _near{};
    size_t _next = 0;
    std::array<uint64_t, kSame * 256> _same{};
};

Error malformed(const std::string &what) {
    return Error::fail("Malformed VCDIFF delta: " + what);
}

// One window (4.2, 4.3): its source segment `segment` and its delta
// encoding, after the indicator and segment fields, into `out`.
Error decodeWindow(const std::vector<uint8_t> &segment, const std::vector<uint8_t> &encoding, bool checksum,
                   const VcdiffLimits &limits, std::vector<uint8_t> &out) {
    Section header(encoding.data(), encoding.size());
    uint64_t targetSize = 0;
    uint8_t indicator = 0;
    uint64_t dataSize = 0;
    uint64_t instructionsSize = 0;
    uint64_t addressesSize = 0;
    if (!header.integer(targetSize) || !header.byte(indicator) || !header.integer(dataSize) ||
        !header.integer(instructionsSize) || !header.integer(addressesSize))
        return malformed("a window's header is cut short");
    if (targetSize > limits.window)
        return Error::fail("A VCDIFF window is larger than allowed");
    if (indicator != 0)
        return Error::fail("VCDIFF secondary compression isn't supported");
    uint32_t expected = 0;
    if (checksum) {
        const uint8_t *bytes = nullptr;
        if (!header.take(4, bytes))
            return malformed("a window's checksum is cut short");
        expected = (uint32_t(bytes[0]) << 24) | (uint32_t(bytes[1]) << 16) | (uint32_t(bytes[2]) << 8) | bytes[3];
    }
    Section data = header.split(dataSize);
    Section instructions = header.split(instructionsSize);
    Section addresses = header.split(addressesSize);
    if (!header.empty() || (dataSize && data.empty()) || (instructionsSize && instructions.empty()) ||
        (addressesSize && addresses.empty()))
        return malformed("a window's sections don't fill its encoding");

    out.clear();
    out.reserve(targetSize);
    AddressCache cache;
    const auto &table = defaultCodeTable();
    while (!instructions.empty()) {
        uint8_t index = 0;
        if (!instructions.byte(index))
            break;
        for (const auto &instruction : table[index]) {
            if (instruction.op == Op::kNone)
                continue;
            uint64_t size = instruction.size;
            if (size == 0 && !instructions.integer(size))
                return malformed("an instruction's size is cut short");
            if (size > targetSize - out.size())
                return malformed("instructions make more than the window's target");
            const uint8_t *bytes = nullptr;
            switch (instruction.op) {
            case Op::kAdd:
                if (!data.take(size, bytes))
                    return malformed("an ADD runs past the data");
                out.insert(out.end(), bytes, bytes + size);
                break;
            case Op::kRun:
                if (!data.take(1, bytes))
                    return malformed("a RUN runs past the data");
                out.insert(out.end(), size, bytes[0]);
                break;
            case Op::kCopy: {
                // Addresses run through the source segment, then the target so far.
                const uint64_t here = segment.size() + out.size();
                uint64_t address = 0;
                if (!cache.decode(instruction.mode, here, addresses, address) || address >= here)
                    return malformed("a COPY's address is out of range");
                // Byte by byte: a copy may overlap what it writes, repeating it.
                for (uint64_t k = 0; k < size; ++k) {
                    const uint64_t at = address + k;
                    out.push_back(at < segment.size() ? segment[at] : out[at - segment.size()]);
                }
                break;
            }
            case Op::kNone:
                break;
            }
        }
    }
    if (out.size() != targetSize || !data.empty() || !addresses.empty())
        return malformed("a window's instructions don't make its target");
    if (checksum && adler32(out) != expected)
        return Error::fail("A VCDIFF window's checksum doesn't match its target");
    return Error::success();
}

bool streamSize(std::istream &in, uint64_t &out) {
    in.seekg(0, std::ios::end);
    const auto end = in.tellg();
    in.seekg(0, std::ios::beg);
    if (!in || end < 0)
        return false;
    out = static_cast<uint64_t>(end);
    return true;
}

} // namespace

Error applyVcdiff(std::istream &source, std::istream &delta, std::iostream &target, const VcdiffLimits &limits) {
    uint64_t sourceSize = 0;
    if (!streamSize(source, sourceSize))
        return Error::fail("Can't read the VCDIFF source");
    std::vector<uint8_t> bytes;
    if (!readBytes(delta, 4, bytes) || bytes != std::vector<uint8_t>{0xd6, 0xc3, 0xc4, 0x00})
        return Error::fail("Not a VCDIFF delta");
    uint8_t indicator = 0;
    if (!readByte(delta, indicator))
        return malformed("its header is cut short");
    if (indicator & kSecondaryCompression)
        return Error::fail("VCDIFF secondary compression isn't supported");
    if (indicator & kOwnCodeTable)
        return Error::fail("A VCDIFF delta's own code table isn't supported");
    if (indicator & ~(kSecondaryCompression | kOwnCodeTable | kApplicationHeader))
        return malformed("its header has unknown indicators");
    if (indicator & kApplicationHeader) {
        uint64_t size = 0;
        if (!readInteger(delta, size) || size > kApplicationHeaderLimit || !readBytes(delta, size, bytes))
            return malformed("its application header is cut short");
    }

    uint64_t written = 0;
    std::vector<uint8_t> segment;
    std::vector<uint8_t> encoding;
    std::vector<uint8_t> window;
    for (;;) {
        uint8_t windowIndicator = 0;
        if (!readByte(delta, windowIndicator))
            break;
        if (windowIndicator & ~(kFromSource | kFromTarget | kAdler32))
            return malformed("a window has unknown indicators");
        if ((windowIndicator & kFromSource) && (windowIndicator & kFromTarget))
            return malformed("a window copies from both source and target");
        segment.clear();
        if (windowIndicator & (kFromSource | kFromTarget)) {
            uint64_t size = 0;
            uint64_t position = 0;
            if (!readInteger(delta, size) || !readInteger(delta, position))
                return malformed("a window's segment is cut short");
            if (size > limits.segment)
                return Error::fail("A VCDIFF window's source segment is larger than allowed");
            const bool fromSource = windowIndicator & kFromSource;
            const uint64_t available = fromSource ? sourceSize : written;
            if (position > available || size > available - position)
                return malformed("a window's segment is outside its file");
            std::istream &from = fromSource ? source : target;
            from.clear();
            from.seekg(static_cast<std::streamoff>(position));
            if (!readBytes(from, size, segment))
                return Error::fail(fromSource ? "Can't read the VCDIFF source" : "Can't read back the VCDIFF target");
        }
        uint64_t encodingSize = 0;
        if (!readInteger(delta, encodingSize))
            return malformed("a window's size is cut short");
        if (encodingSize > limits.encoding)
            return Error::fail("A VCDIFF window's encoding is larger than allowed");
        if (!readBytes(delta, encodingSize, encoding))
            return malformed("a window is cut short");
        if (Error e = decodeWindow(segment, encoding, windowIndicator & kAdler32, limits, window))
            return e;
        if (window.size() > limits.target - written)
            return Error::fail("A VCDIFF target is larger than allowed");
        target.clear();
        target.seekp(0, std::ios::end);
        target.write(reinterpret_cast<const char *>(window.data()), static_cast<std::streamsize>(window.size()));
        if (!target)
            return Error::fail("Can't write the VCDIFF target");
        written += window.size();
    }
    return Error::success();
}

Error applyVcdiffFile(const std::filesystem::path &source, const std::filesystem::path &delta,
                      const std::filesystem::path &target, const VcdiffLimits &limits) {
    std::ifstream sourceFile(source, std::ios::binary);
    if (!sourceFile)
        return Error::fail("Can't open " + source.string());
    std::ifstream deltaFile(delta, std::ios::binary);
    if (!deltaFile)
        return Error::fail("Can't open " + delta.string());
    Error result;
    {
        std::fstream targetFile(target, std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc);
        if (!targetFile)
            return Error::fail("Can't create " + target.string());
        result = applyVcdiff(sourceFile, deltaFile, targetFile, limits);
        targetFile.close();
        if (!result && targetFile.fail())
            result = Error::fail("Can't write " + target.string());
    }
    if (result) {
        std::error_code ec;
        std::filesystem::remove(target, ec);
    }
    return result;
}

} // namespace reluva
