// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ogg Vorbis with floors of type 0 (audio/vorbis_floor0.h). No encoder
// has made them since 2001, so the files are made here, and what they
// should sound like is worked out from the specification's formulas as
// they stand, slowly.
//
//   reluva-tests common.unit.vorbis

#include "audio/compressed.h"
#include "common/maths.h"
#include "tests/common/data/tone440_ogg.h"
#include "tests/support/ogg_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using test::Packet;

constexpr double kPi = 3.14159265358979323846;
constexpr std::array<size_t, 2> kHalves = {32, 128}; // of a short block and a long one
constexpr uint32_t kRate = 22050;
constexpr uint32_t kMapSize = 32;
constexpr uint32_t kAmplitudeOffset = 100;
constexpr size_t kPartition = 8;

/** How a file's packets are made. */
struct Shape {
    uint32_t channels = 1;
    uint32_t residueKind = 0;
    bool coupled = false;
    uint32_t order = 2;
};

struct Channel {
    uint32_t amplitude = 0; // of 255; 0 for silence
    bool wideAngles = true; // which of the codebook's two vectors the first angles are
    std::vector<int> lines; // -4, -2, 0, 2 or 4 each
    bool wrongBook = false; // names a codebook that isn't there
};

struct Block {
    bool isLong = false;
    bool afterLong = false;
    bool beforeLong = false;
    std::vector<Channel> channels;

    size_t half() const { return kHalves[isLong]; }
};

class BitWriter {
public:
    void put(uint32_t value, unsigned count) {
        for (unsigned i = 0; i < count; ++i) {
            if (_used++ % 8 == 0)
                _packet.push_back(0);
            _packet.back() |= uint8_t((value >> i & 1) << ((_used - 1) % 8));
        }
    }
    /** A codeword, its first bit the highest. */
    void word(uint32_t value, unsigned count) {
        while (count-- > 0)
            put(value >> count, 1);
    }
    void number(double value) {
        int power = 0;
        const double part = std::frexp(std::fabs(value), &power);
        put(uint32_t(std::lround(part * (1 << 20))), 21);
        put(uint32_t(power - 20 + 788), 10);
        put(value < 0, 1);
    }
    Packet header(uint8_t kind) const {
        Packet packet = {kind, 'v', 'o', 'r', 'b', 'i', 's'};
        packet.insert(packet.end(), _packet.begin(), _packet.end());
        return packet;
    }
    const Packet &packet() const { return _packet; }

private:
    Packet _packet;
    size_t _used = 0;
};

Packet identification(const Shape &shape) {
    BitWriter out;
    out.put(0, 32);
    out.put(shape.channels, 8);
    out.put(kRate, 32);
    for (int i = 0; i < 3; ++i)
        out.put(0, 32);
    out.put(6, 4);
    out.put(8, 4);
    out.put(1, 1);
    return out.header(1);
}

/** Made by nobody, and without any. */
Packet comments() {
    BitWriter out;
    out.put(0, 32);
    out.put(0, 32);
    out.put(1, 1);
    return out.header(3);
}

Packet setup(const Shape &shape) {
    BitWriter out;
    out.put(3 - 1, 8);
    // Two partitions' classes, of two: four codewords of two bits, given in order.
    out.put(0x564342, 24);
    out.put(2, 16);
    out.put(4, 24);
    out.put(1, 1);
    out.put(2 - 1, 5);
    out.put(4, 3);
    out.put(0, 4);
    // Angles, in sixths of a half turn, each from the last: an entry not
    // used, then (2, 4) and (1, 2), of one bit.
    out.put(0x564342, 24);
    out.put(2, 16);
    out.put(3, 24);
    out.put(0, 1);
    out.put(1, 1);
    out.put(0, 1);
    for (int i = 0; i < 2; ++i) {
        out.put(1, 1);
        out.put(1 - 1, 5);
    }
    out.put(2, 4);
    out.number(0);
    out.number(kPi / 6);
    out.put(3 - 1, 4);
    out.put(1, 1);
    for (const uint32_t steps : {0u, 0u, 2u, 2u, 1u, 1u})
        out.put(steps, 3);
    // Two lines, each -2, 0 or 2: seven codewords of three bits, two of four.
    out.put(0x564342, 24);
    out.put(2, 16);
    out.put(9, 24);
    out.put(0, 2);
    for (int i = 0; i < 9; ++i)
        out.put(i < 7 ? 3 - 1 : 4 - 1, 5);
    out.put(1, 4);
    out.number(-2);
    out.number(2);
    out.put(2 - 1, 4);
    out.put(0, 1);
    for (uint32_t i = 0; i < 3; ++i)
        out.put(i, 2);

    out.put(0, 6 + 16);

    out.put(0, 6 + 16); // one floor, of type 0
    out.put(shape.order, 8);
    out.put(kRate, 16);
    out.put(kMapSize, 16);
    out.put(8, 6);
    out.put(kAmplitudeOffset, 8);
    out.put(0, 4);
    out.put(1, 8);

    out.put(0, 6);
    out.put(shape.residueKind, 16);
    out.put(0, 24);
    out.put(1000000, 24); // past the end of any block
    out.put(kPartition - 1, 24);
    out.put(2 - 1, 6);
    out.put(0, 8);
    out.put(0, 4); // the first class has nothing in any pass
    out.put(1, 3); // the second something in the first...
    out.put(1, 1); // and
    out.put(1, 5); // in the fourth
    out.put(2, 8);
    out.put(2, 8);

    out.put(0, 6 + 16);
    out.put(0, 1);
    out.put(shape.coupled, 1);
    if (shape.coupled) {
        out.put(0, 8);
        out.put(0, 1);
        out.put(1, 1);
    }
    out.put(0, 2);
    out.put(0, 8 + 8 + 8);

    out.put(2 - 1, 6);
    for (const uint32_t isLong : {0u, 1u}) {
        out.put(isLong, 1);
        out.put(0, 16 + 16);
        out.put(0, 8);
    }
    out.put(1, 1);
    return out.header(5);
}

/** The detail of some channels' lines, all as long. */
void putResidue(BitWriter &out, const std::vector<std::vector<int>> &vectors, bool spread) {
    const size_t partitions = vectors.empty() ? 0 : vectors[0].size() / kPartition;
    const auto classOf = [&](const std::vector<int> &lines, size_t partition) {
        const auto from = lines.begin() + ptrdiff_t(partition * kPartition);
        return uint32_t(std::any_of(from, from + ptrdiff_t(kPartition), [](int line) { return line != 0; }));
    };
    for (const int pass : {0, 3})
        for (size_t partition = 0; partition < partitions; ++partition) {
            if (pass == 0 && partition % 2 == 0)
                for (const auto &lines : vectors)
                    out.word(classOf(lines, partition) * 2 + classOf(lines, partition + 1), 2);
            for (const auto &lines : vectors) {
                if (!classOf(lines, partition))
                    continue;
                const auto entryOf = [&](size_t line) {
                    const int all = lines[partition * kPartition + line];
                    const int first = std::clamp(all, -2, 2);
                    return uint32_t((pass == 0 ? first : all - first) + 2) / 2;
                };
                for (size_t i = 0; i < kPartition / 2; ++i) {
                    const uint32_t entry =
                        spread ? entryOf(i) + 3 * entryOf(i + kPartition / 2) : entryOf(2 * i) + 3 * entryOf(2 * i + 1);
                    out.word(entry < 7 ? entry : entry + 7, entry < 7 ? 3 : 4);
                }
            }
        }
}

Packet audio(const Shape &shape, const Block &block) {
    BitWriter out;
    out.put(0, 1);
    out.put(block.isLong, 1);
    if (block.isLong) {
        out.put(block.afterLong, 1);
        out.put(block.beforeLong, 1);
    }
    bool any = false;
    for (const Channel &channel : block.channels) {
        out.put(channel.amplitude, 8);
        if (channel.amplitude == 0)
            continue;
        out.put(channel.wrongBook, 1);
        if (channel.wrongBook)
            continue;
        any = true;
        for (uint32_t have = 0; have < shape.order; have += 2)
            out.put(have > 0 || !channel.wideAngles, 1);
    }
    std::vector<std::vector<int>> vectors;
    for (const Channel &channel : block.channels)
        if (any && (shape.coupled || shape.residueKind == 2 || (channel.amplitude && !channel.wrongBook)))
            vectors.push_back(channel.lines);
    if (shape.residueKind == 2 && any) {
        std::vector<int> together;
        for (size_t line = 0; line < block.half(); ++line)
            for (const auto &lines : vectors)
                together.push_back(lines[line]);
        vectors = {together};
    }
    putResidue(out, vectors, shape.residueKind == 0);
    return out.packet();
}

double bark(double x) {
    return 13.1 * maths::atan(.00074 * x) + 2.24 * maths::atan(.0000000185 * x * x) + .0001 * x;
}

/** The square root of p + q at a line: the lower, the louder (6.2.3). */
double filterAt(const Shape &shape, const Channel &channel, size_t line, size_t half) {
    std::vector<double> angles = channel.wideAngles ? std::vector<double>{2, 4} : std::vector<double>{1, 2};
    angles.push_back(angles[1] + 1);
    const double place = bark(double(kRate) * double(line) / (2.0 * double(half))) * kMapSize / bark(.5 * kRate);
    const double w = maths::cos(kPi * std::min(double(kMapSize - 1), std::floor(place)) / kMapSize);
    const auto factor = [&](size_t i) {
        const double apart = maths::cos(angles[i] * kPi / 6) - w;
        return 4 * apart * apart;
    };
    const double p = shape.order == 3 ? (1 - w * w) * factor(1) : (1 - w) / 2 * factor(1);
    const double q = shape.order == 3 ? factor(0) * factor(2) / 4 : (1 + w) / 2 * factor(0);
    return std::sqrt(p + q);
}

double floorAt(const Shape &shape, const Channel &channel, size_t line, size_t half) {
    return maths::exp(.11512925 * (channel.amplitude * kAmplitudeOffset / (255 * filterAt(shape, channel, line, half)) -
                                   double(kAmplitudeOffset)));
}

/** About the amplitude that makes the loudest line 1/20. */
uint32_t quietAmplitude(const Shape &shape, const Channel &channel, size_t half) {
    double least = 1;
    for (size_t line = 0; line < half; ++line)
        least = std::min(least, filterAt(shape, channel, line, half));
    return std::max(1u, uint32_t(255 * least * (1 + maths::log10(.05) * 20 / kAmplitudeOffset)));
}

double windowAt(const Block &block, size_t i) {
    const size_t half = block.half();
    const bool rising = i < half;
    const bool wide = !block.isLong || (rising ? block.afterLong : block.beforeLong);
    const size_t slope = wide ? half : kHalves[0];
    const size_t fromEnd = rising ? i : 2 * half - 1 - i;
    const size_t start = half / 2 - slope / 2;
    if (fromEnd < start)
        return 0;
    if (fromEnd >= start + slope)
        return 1;
    const double sine = maths::sin((double(fromEnd - start) + .5) / double(slope) * kPi / 2);
    return maths::sin(kPi / 2 * sine * sine);
}

/** What the blocks sound like, the channels in turn. */
std::vector<double> sound(const Shape &shape, const std::vector<Block> &blocks) {
    size_t length = 0;
    for (size_t i = 1; i < blocks.size(); ++i)
        length += (blocks[i - 1].half() + blocks[i].half()) / 2;
    std::vector<double> out(length * shape.channels);
    ptrdiff_t middle = 0;
    for (size_t i = 0; i < blocks.size(); ++i) {
        const Block &block = blocks[i];
        const size_t half = block.half();
        if (i > 0)
            middle += ptrdiff_t(blocks[i - 1].half() + half) / 2;
        std::vector<std::vector<int>> lines;
        for (const Channel &channel : block.channels)
            lines.push_back(channel.lines);
        for (size_t line = 0; shape.coupled && line < half; ++line) {
            const int m = lines[0][line];
            const int a = lines[1][line];
            lines[0][line] = a > 0 ? m : m > 0 ? m + a : m - a;
            lines[1][line] = a <= 0 ? m : m > 0 ? m - a : m + a;
        }
        for (size_t c = 0; c < shape.channels; ++c) {
            const Channel &channel = block.channels[c];
            if (channel.amplitude == 0 || channel.wrongBook)
                continue;
            for (size_t j = 0; j < 2 * half; ++j) {
                const ptrdiff_t at = middle - ptrdiff_t(half) + ptrdiff_t(j);
                if (at < 0 || size_t(at) >= length)
                    continue;
                double sum = 0;
                for (size_t line = 0; line < half; ++line)
                    if (lines[c][line])
                        sum +=
                            lines[c][line] * floorAt(shape, channel, line, half) *
                            maths::cos(kPi / double(half) * (double(j) + .5 + double(half) / 2) * (double(line) + .5));
                out[size_t(at) * shape.channels + c] += sum * windowAt(block, j);
            }
        }
    }
    return out;
}

std::vector<uint8_t> file(const Shape &shape, const std::vector<Block> &blocks, int64_t length) {
    std::vector<uint8_t> ogg;
    test::addPages(ogg, {identification(shape)}, 0, 2);
    test::addPages(ogg, {comments(), setup(shape)}, 0);
    std::vector<Packet> packets;
    for (const Block &block : blocks)
        packets.push_back(audio(shape, block));
    test::addPages(ogg, packets, length, 4);
    return ogg;
}

/** Blocks of both sizes in every order they can follow, with a few lines in each. */
std::vector<Block> someBlocks(const Shape &shape) {
    std::vector<Block> blocks = {{false, false, false, {}}, {false, false, false, {}}, {true, false, true, {}},
                                 {true, true, true, {}},    {true, true, false, {}},   {false, false, false, {}},
                                 {true, false, false, {}},  {false, false, false, {}}, {false, false, false, {}}};
    uint32_t random = 1;
    const auto next = [&random](uint32_t below) {
        random = (random * 75 + 74) % 65537;
        return random % below;
    };
    for (size_t i = 0; i < blocks.size(); ++i)
        for (uint32_t c = 0; c < shape.channels; ++c) {
            Channel channel;
            channel.wideAngles = next(2) != 0;
            const bool silent = i == 7 || (i == 3 && c == 1);
            channel.amplitude = silent ? 0 : quietAmplitude(shape, channel, blocks[i].half());
            channel.lines.resize(blocks[i].half());
            for (int n = 0; n < 6; ++n)
                channel.lines[next(uint32_t(channel.lines.size()))] = int(next(5)) * 2 - 4;
            blocks[i].channels.push_back(channel);
        }
    return blocks;
}

/** The largest difference of a file's sound from what it should be, in 16-bit steps; a large one if it isn't as long. */
double difference(const std::vector<uint8_t> &ogg, const std::vector<double> &want) {
    audio::Sound sound;
    if (audio::decodeVorbis(ogg, sound) || sound.samples.size() != want.size())
        return 1e9;
    double most = 0;
    for (size_t i = 0; i < want.size(); ++i)
        most = std::max(most, std::fabs(sound.samples[i] - std::clamp(want[i] * 32768, -32768.0, 32767.0)));
    return most;
}

void testFloor0() {
    for (uint32_t kind = 0; kind < 3; ++kind)
        for (uint32_t order = 2; order <= 3; ++order)
            for (const auto &[channels, coupled] : {std::pair(1u, false), {2u, false}, {2u, true}}) {
                const Shape shape = {channels, kind, coupled, order};
                const std::vector<Block> blocks = someBlocks(shape);
                const std::vector<double> want = sound(shape, blocks);
                const double loudest = *std::max_element(want.begin(), want.end());
                CHECK(loudest > 0.05 && loudest < 1);
                const std::vector<uint8_t> ogg = file(shape, blocks, int64_t(want.size() / channels));
                CHECK(difference(ogg, want) < 1);
            }
}

void testFloor0Ends() {
    const Shape shape = {2, 0, false, 2};
    std::vector<Block> blocks = someBlocks(shape);
    std::vector<double> want = sound(shape, blocks);
    const auto length = int64_t(want.size() / 2);

    // Twice, end to end; and before a file of another rate, which can't go on from it.
    std::vector<uint8_t> joined = file(shape, blocks, length);
    const std::vector<uint8_t> once = joined;
    joined.insert(joined.end(), once.begin(), once.end());
    std::vector<double> twice = want;
    twice.insert(twice.end(), want.begin(), want.end());
    CHECK(difference(joined, twice) < 1);
    std::vector<uint8_t> mixed = once;
    mixed.insert(mixed.end(), std::begin(kTone440Ogg), std::end(kTone440Ogg));
    CHECK(difference(mixed, want) < 1);

    // The last page's position says where in the last block it ends; -1 says nothing.
    CHECK(difference(file(shape, blocks, -1), want) < 1);
    want.resize(want.size() - 2 * 10);
    CHECK(difference(file(shape, blocks, length - 10), want) < 1);

    // A channel that names a codebook that isn't there is silent, and the others play on.
    blocks.back().channels[1].wrongBook = true;
    CHECK(difference(file(shape, blocks, length), sound(shape, blocks)) < 1);
}

/** Damaged anywhere or cut short, it's refused or decoded to something, and never crashes. */
void testFloor0Damaged() {
    for (const Shape &shape : {Shape{2, 0, false, 3}, Shape{2, 2, true, 2}}) {
        const std::vector<Block> blocks = someBlocks(shape);
        const std::vector<uint8_t> ogg = file(shape, blocks, -1);
        audio::Sound sound;
        int refused = 0;
        for (size_t at = 28; at < ogg.size(); ++at) {
            std::vector<uint8_t> damaged = ogg;
            damaged[at] ^= uint8_t(1u << at % 8);
            refused += audio::decodeVorbis(damaged, sound) ? 1 : 0;
            damaged.resize(at);
            refused += audio::decodeVorbis(damaged, sound) ? 1 : 0;
        }
        CHECK(refused > 100);
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.vorbis", {
                                     {"floor 0", [](const std::filesystem::path &) { testFloor0(); }},
                                     {"floor 0 ends", [](const std::filesystem::path &) { testFloor0Ends(); }},
                                     {"floor 0 damaged", [](const std::filesystem::path &) { testFloor0Damaged(); }},
                                 });
