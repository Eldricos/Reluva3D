// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/aiff.h"

#include "audio/ima4.h"
#include "common/bytes.h"

#include <algorithm>
#include <cmath>

namespace reluva::audio {

namespace {

// The sample rate, a big-endian 80-bit IEEE 754 number.
double extended(const uint8_t *p) {
    const int exponent = readBE16(p) & 0x7fff;
    const double mantissa = double(readBE32(p + 2)) * 4294967296.0 + double(readBE32(p + 6));
    return exponent == 0 ? 0 : std::ldexp(mantissa, exponent - 16383 - 63);
}

} // namespace

bool isAiff(const std::vector<uint8_t> &data) {
    if (data.size() < 12 || readBE32(data.data()) != tagBE('F', 'O', 'R', 'M'))
        return false;
    const uint32_t type = readBE32(&data[8]);
    return type == tagBE('A', 'I', 'F', 'F') || type == tagBE('A', 'I', 'F', 'C');
}

Error decodeAiff(const std::vector<uint8_t> &data, Sound &out) {
    out = Sound{};
    if (!isAiff(data))
        return Error::fail("Not an AIFF file");
    const uint8_t *format = nullptr;
    const uint8_t *sound = nullptr;
    size_t formatSize = 0;
    size_t soundSize = 0;
    for (size_t at = 12; at + 8 <= data.size();) {
        const uint32_t tag = readBE32(&data[at]);
        const size_t size = std::min<size_t>(readBE32(&data[at + 4]), data.size() - at - 8);
        if (tag == tagBE('C', 'O', 'M', 'M')) {
            format = &data[at] + 8;
            formatSize = size;
        } else if (tag == tagBE('S', 'S', 'N', 'D') && size >= 8) {
            // An offset to the first sample, and a block size.
            const size_t skip = std::min<size_t>(readBE32(&data[at + 8]), size - 8) + 8;
            sound = &data[at] + 8 + skip;
            soundSize = size - skip;
        }
        at += 8 + size + (size & 1);
    }
    if (!format || formatSize < 18)
        return Error::fail("The AIFF has no format");
    const bool compressed = readBE32(&data[8]) == tagBE('A', 'I', 'F', 'C') && formatSize >= 22;
    const uint32_t kind = compressed ? readBE32(format + 18) : tagBE('N', 'O', 'N', 'E');
    const int channels = readBE16(format);
    const uint64_t frames = readBE32(format + 2);
    const int bits = readBE16(format + 6);
    const double rate = extended(format + 8);
    if (channels < 1 || channels > 2 || !(rate >= 1 && rate <= 192000))
        return Error::fail("The AIFF's channels or rate aren't ones played");
    out.channels = channels;
    out.rate = int(std::lround(rate));
    if (kind == tagBE('i', 'm', 'a', '4')) {
        out.format = 0x11;
        out.sourceBits = 4;
        const size_t whole = size_t(std::min<uint64_t>(frames * kIma4PacketBytes * size_t(channels), soundSize));
        decodeIma4(sound, whole, channels, out.samples);
        return Error::success();
    }
    if (kind != tagBE('N', 'O', 'N', 'E') && kind != tagBE('t', 'w', 'o', 's'))
        return Error::fail("The AIFF's compression isn't one played");
    if (bits != 8 && bits != 16)
        return Error::fail("AIFF sound of " + std::to_string(bits) + " bits isn't played");
    out.format = 1;
    out.sourceBits = bits;
    const size_t each = size_t(bits) / 8;
    const size_t count = size_t(std::min<uint64_t>(frames * size_t(channels), soundSize / each));
    out.samples.resize(count / size_t(channels) * size_t(channels));
    for (size_t i = 0; i < out.samples.size(); ++i)
        out.samples[i] = each == 2 ? int16_t(readBE16(sound + i * 2)) : int16_t(int8_t(sound[i]) * 256);
    return Error::success();
}

} // namespace reluva::audio
