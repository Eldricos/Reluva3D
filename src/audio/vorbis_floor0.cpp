// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Written from Xiph's Vorbis I specification, whose sections the numbers
// in the comments are: docs/common/audio/vorbis.md.

#include "audio/vorbis_floor0.h"

#include "common/bytes.h"
#include "common/maths.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace reluva::audio {

namespace {

constexpr double kPi = 3.14159265358979323846;

/** A packet's bits, the lowest of each byte first (2). */
class BitReader {
public:
    explicit BitReader(std::span<const uint8_t> packet) : _packet(packet) {}

    /** Whether more has been asked for than there was. */
    bool ended() const { return _ended; }

    /** Up to 32 bits as a number; 0 past the end. */
    uint32_t bits(unsigned count) {
        uint32_t value = 0;
        for (unsigned got = 0; got < count;) {
            const size_t byte = _at / 8;
            if (byte >= _packet.size()) {
                _ended = true;
                return 0;
            }
            const auto from = unsigned(_at % 8);
            const unsigned some = std::min(8 - from, count - got);
            value |= (uint32_t(_packet[byte]) >> from & ((1u << some) - 1)) << got;
            got += some;
            _at += some;
        }
        return value;
    }
    bool flag() { return bits(1) != 0; }

private:
    std::span<const uint8_t> _packet;
    size_t _at = 0; // in bits
    bool _ended = false;
};

/** How many bits a number takes (9.2.1). */
unsigned bitsOf(uint32_t number) {
    return unsigned(std::bit_width(number));
}

/** A codebook's number (9.2.2). */
float unpackFloat(uint32_t packed) {
    const auto mantissa = float(packed & 0x1fffff);
    return std::ldexp(packed & 0x80000000 ? -mantissa : mantissa, int(packed >> 21 & 0x3ff) - 788);
}

/** Codewords, and the numbers each stands for (3). */
class Codebook {
public:
    /** @param entriesLeft How many entries the stream's other books may have. */
    bool read(BitReader &in, size_t &entriesLeft) {
        if (in.bits(24) != 0x564342)
            return false;
        _dimensions = in.bits(16);
        _entries = in.bits(24);
        if (_dimensions == 0 || _entries == 0 || _entries > entriesLeft)
            return false;
        entriesLeft -= _entries;
        return makeTree(readLengths(in)) && readValues(in) && !in.ended();
    }

    size_t entries() const { return _entries; }
    size_t dimensions() const { return _dimensions; }
    bool hasValues() const { return !_multiplicands.empty(); }

    /** The entry whose codeword is next; none where the packet ends. */
    std::optional<uint32_t> entry(BitReader &in) const {
        int32_t node = 0;
        do {
            const bool side = in.flag();
            if (in.ended())
                return {};
            node = _tree[size_t(node)][side];
        } while (node > 0);
        return uint32_t(~node);
    }

    /** The numbers the next codeword stands for, one to a dimension; false where the packet ends. */
    bool vector(BitReader &in, std::vector<float> &out) const {
        const std::optional<uint32_t> found = entry(in);
        if (!found)
            return false;
        out.resize(_dimensions);
        float last = 0;
        size_t at = _lattice ? *found : *found * _dimensions;
        for (float &value : out) {
            value = float(_multiplicands[_lattice ? at % _multiplicands.size() : at]) * _delta + _minimum + last;
            at = _lattice ? at / _multiplicands.size() : at + 1;
            if (_sequence)
                last = value;
        }
        return true;
    }

private:
    static constexpr unsigned kLongestWord = 32;

    /** Each entry's codeword's length, 0 for one not used (3.2.1). */
    std::vector<uint8_t> readLengths(BitReader &in) const {
        std::vector<uint8_t> lengths(_entries);
        if (in.flag()) { // in order, given as how many there are of each
            unsigned length = in.bits(5) + 1;
            for (size_t at = 0; at < _entries && !in.ended(); ++length) {
                const size_t count = in.bits(bitsOf(uint32_t(_entries - at)));
                if (count > _entries - at || length > kLongestWord)
                    return {};
                std::fill_n(lengths.begin() + ptrdiff_t(at), count, uint8_t(length));
                at += count;
            }
            return lengths;
        }
        const bool sparse = in.flag();
        for (uint8_t &length : lengths) {
            if (in.ended())
                return {};
            if (!sparse || in.flag())
                length = uint8_t(in.bits(5) + 1);
        }
        return lengths;
    }

    /** Gives each entry in turn the lowest codeword left of its length; false unless that takes every one there is. */
    bool makeTree(const std::vector<uint8_t> &lengths) {
        const auto used = lengths.size() - size_t(std::count(lengths.begin(), lengths.end(), uint8_t(0)));
        if (used == 0)
            return false;
        _tree.assign(1, {});
        if (used == 1) { // whichever its one bit is
            const auto only = std::find_if(lengths.begin(), lengths.end(), [](uint8_t length) { return length > 0; });
            _tree[0].fill(~int32_t(only - lengths.begin()));
            return *only == 1;
        }
        // The codewords left are what begins with one of these, at most one of
        // each length, a longer one always lower. Their first bit is the top one.
        std::array<std::optional<uint32_t>, kLongestWord + 1> left;
        left[0] = 0;
        for (size_t entry = 0; entry < lengths.size(); ++entry) {
            const unsigned length = lengths[entry];
            if (length == 0)
                continue;
            unsigned from = length;
            while (from > 0 && !left[from])
                --from;
            if (!left[from])
                return false;
            const uint32_t word = *left[from];
            left[from].reset();
            for (unsigned rest = from + 1; rest <= length; ++rest)
                left[rest] = word | 1u << (kLongestWord - rest);
            addLeaf(word, length, int32_t(entry));
        }
        return std::none_of(left.begin(), left.end(), [](const auto &word) { return word.has_value(); });
    }

    void addLeaf(uint32_t word, unsigned length, int32_t entry) {
        size_t node = 0;
        for (unsigned i = 1; i < length; ++i, word <<= 1) {
            const size_t side = word >> 31;
            if (_tree[node][side] == 0) {
                _tree[node][side] = int32_t(_tree.size());
                _tree.emplace_back();
            }
            node = size_t(_tree[node][side]);
        }
        _tree[node][word >> 31] = ~entry;
    }

    bool readValues(BitReader &in) {
        const uint32_t kind = in.bits(4);
        if (kind == 0)
            return true;
        if (kind > 2)
            return false;
        _lattice = kind == 1;
        _minimum = unpackFloat(in.bits(32));
        _delta = unpackFloat(in.bits(32));
        const unsigned bits = in.bits(4) + 1;
        _sequence = in.flag();
        const size_t count = _lattice ? latticeSide() : _entries * _dimensions;
        for (size_t i = 0; i < count; ++i) {
            _multiplicands.push_back(uint16_t(in.bits(bits)));
            if (in.ended())
                return false;
        }
        return true;
    }

    /** The largest number that, to the power of the dimensions, is no more than the entries (9.2.3). */
    size_t latticeSide() const {
        size_t side = 1;
        const auto fits = [this](size_t number) {
            size_t power = 1;
            for (size_t i = 0; i < _dimensions && power <= _entries; ++i)
                power *= number;
            return power <= _entries;
        };
        while (fits(side + 1))
            ++side;
        return side;
    }

    size_t _dimensions = 0;
    size_t _entries = 0;
    std::vector<std::array<int32_t, 2>> _tree; // by a bit: another node, or ~ an entry
    std::vector<uint16_t> _multiplicands;
    bool _lattice = false; // each number is one of the few multiplicands, not its own
    bool _sequence = false;
    float _minimum = 0;
    float _delta = 0;
};

/** The spectrum's outline, as a filter of line spectral pairs (6). */
class Floor {
public:
    /** @param halves Half of each size of block. */
    bool read(BitReader &in, const std::vector<Codebook> &books, const std::array<size_t, 2> &halves) {
        _order = in.bits(8);
        const uint32_t rate = in.bits(16);
        const uint32_t mapSize = in.bits(16);
        _amplitudeBits = in.bits(6);
        _amplitudeOffset = in.bits(8);
        const uint32_t count = in.bits(4) + 1;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t book = in.bits(8);
            if (book >= books.size() || !books[book].hasValues())
                return false;
            _books.push_back(&books[book]);
        }
        if (in.ended() || rate == 0 || mapSize == 0)
            return false;
        for (uint32_t i = 0; i < mapSize; ++i)
            _cosines.push_back(maths::cos(kPi * i / mapSize));
        for (size_t block = 0; block < 2; ++block)
            for (size_t i = 0; i < halves[block]; ++i) {
                const double place = bark(double(rate) * double(i) / (2.0 * double(halves[block])));
                const auto mapped = uint32_t(place * mapSize / bark(0.5 * rate));
                _maps[block].push_back(uint16_t(std::min(mapped, mapSize - 1)));
            }
        return true;
    }

    /** One channel's outline for a block; false if it has none, so is silent. */
    bool decode(BitReader &in, bool longBlock, std::vector<float> &curve) const {
        double amplitude = in.bits(std::min(_amplitudeBits, 32u));
        if (_amplitudeBits > 32)
            amplitude += std::ldexp(double(in.bits(_amplitudeBits - 32)), 32);
        if (in.ended() || amplitude == 0)
            return false;
        const uint32_t book = in.bits(bitsOf(uint32_t(_books.size())));
        if (book >= _books.size())
            return false;
        std::vector<double> cosines;
        std::vector<float> values;
        float last = 0;
        while (cosines.size() < _order) {
            if (!_books[book]->vector(in, values))
                return false;
            for (const float value : values)
                cosines.push_back(maths::cos(double(value + last)));
            last += values.back();
        }
        synthesize(amplitude / (std::ldexp(1.0, int(_amplitudeBits)) - 1), cosines, _maps[longBlock], curve);
        return !in.ended();
    }

private:
    /** A frequency on the scale of how far apart two sound. */
    static double bark(double frequency) {
        return 13.1 * maths::atan(0.00074 * frequency) + 2.24 * maths::atan(0.0000000185 * frequency * frequency) +
               0.0001 * frequency;
    }

    void synthesize(double amplitude, const std::vector<double> &cosines, const std::vector<uint16_t> &map,
                    std::vector<float> &curve) const {
        for (size_t i = 0; i < curve.size(); ++i) {
            if (i > 0 && map[i] == map[i - 1]) {
                curve[i] = curve[i - 1];
                continue;
            }
            const double at = _cosines[map[i]];
            double p = _order % 2 ? 1 - at * at : (1 - at) / 2;
            double q = _order % 2 ? 0.25 : (1 + at) / 2;
            for (size_t j = 0; j < _order; ++j) {
                const double apart = cosines[j] - at;
                (j % 2 ? p : q) *= 4 * apart * apart;
            }
            const double decibels = (amplitude / std::sqrt(p + q) - 1) * _amplitudeOffset;
            curve[i] = float(maths::exp(0.11512925 * decibels));
        }
    }

    size_t _order = 0;
    unsigned _amplitudeBits = 0;
    uint32_t _amplitudeOffset = 0;
    std::vector<const Codebook *> _books;
    std::vector<double> _cosines;               // of each place on the scale
    std::array<std::vector<uint16_t>, 2> _maps; // each line's place on it, by the size of block
};

/** The spectrum's detail, in passes over partitions of its lines (8). */
class Residue {
public:
    bool read(BitReader &in, const std::vector<Codebook> &books) {
        _kind = in.bits(16);
        _begin = in.bits(24);
        _end = in.bits(24);
        _partitionSize = in.bits(24) + 1;
        _classes.resize(in.bits(6) + 1);
        const uint32_t classBook = in.bits(8);
        if (_kind > 2 || classBook >= books.size())
            return false;
        _classBook = &books[classBook];
        std::vector<uint32_t> passes;
        for (size_t i = 0; i < _classes.size(); ++i) {
            const uint32_t low = in.bits(3);
            passes.push_back(low | (in.flag() ? in.bits(5) << 3 : 0));
        }
        for (size_t i = 0; i < _classes.size(); ++i)
            for (size_t pass = 0; pass < kPasses; ++pass) {
                if (!(passes[i] >> pass & 1))
                    continue;
                const uint32_t book = in.bits(8);
                if (book >= books.size() || !books[book].hasValues())
                    return false;
                _classes[i][pass] = &books[book];
            }
        return !in.ended();
    }

    /** Adds to each of `channels`, all of one size; null for one without a floor. */
    void decode(BitReader &in, const std::vector<std::vector<float> *> &channels) const {
        const auto some = std::find_if(channels.begin(), channels.end(), [](const auto *channel) { return channel; });
        if (some == channels.end())
            return;
        const size_t size = (*some)->size();
        if (_kind != 2) {
            decodeEach(in, channels, size);
            return;
        }
        // All the channels' lines in turn, as if of one.
        std::vector<float> together(size * channels.size());
        decodeEach(in, {&together}, together.size());
        for (size_t channel = 0; channel < channels.size(); ++channel)
            for (size_t i = 0; channels[channel] && i < size; ++i)
                (*channels[channel])[i] = together[i * channels.size() + channel];
    }

private:
    static constexpr size_t kPasses = 8;

    void decodeEach(BitReader &in, const std::vector<std::vector<float> *> &channels, size_t size) const {
        const size_t begin = std::min(_begin, size);
        const size_t end = std::min(_end, size);
        const size_t partitions = end > begin ? (end - begin) / _partitionSize : 0;
        const size_t together = _classBook->dimensions(); // the partitions one codeword gives the classes of
        std::vector<std::vector<uint8_t>> classes(channels.size(), std::vector<uint8_t>(partitions));
        std::vector<float> values;
        for (size_t pass = 0; pass < kPasses; ++pass)
            for (size_t first = 0; first < partitions; first += together) {
                const size_t past = std::min(first + together, partitions);
                for (size_t channel = 0; pass == 0 && channel < channels.size(); ++channel)
                    if (channels[channel] && !readClasses(in, first, classes[channel]))
                        return;
                for (size_t partition = first; partition < past; ++partition)
                    for (size_t channel = 0; channel < channels.size(); ++channel) {
                        if (!channels[channel])
                            continue;
                        const Codebook *book = _classes[classes[channel][partition]][pass];
                        float *lines = channels[channel]->data() + begin + partition * _partitionSize;
                        if (book && !addPartition(in, *book, lines, values))
                            return;
                    }
            }
    }

    /** The classes of the partitions from `first` on that one codeword gives, the last its lowest digit. */
    bool readClasses(BitReader &in, size_t first, std::vector<uint8_t> &classes) const {
        std::optional<uint32_t> entry = _classBook->entry(in);
        if (!entry)
            return false;
        for (size_t i = _classBook->dimensions(); i-- > 0;) {
            if (first + i < classes.size())
                classes[first + i] = uint8_t(*entry % _classes.size());
            *entry /= uint32_t(_classes.size());
        }
        return true;
    }

    bool addPartition(BitReader &in, const Codebook &book, float *lines, std::vector<float> &values) const {
        const size_t dimensions = book.dimensions();
        if (_kind == 0) {
            const size_t step = _partitionSize / dimensions;
            for (size_t i = 0; i < step; ++i) {
                if (!book.vector(in, values))
                    return false;
                for (size_t j = 0; j < dimensions; ++j)
                    lines[i + j * step] += values[j];
            }
            return true;
        }
        for (size_t i = 0; i < _partitionSize; i += dimensions) {
            if (!book.vector(in, values))
                return false;
            for (size_t j = 0; j < std::min(dimensions, _partitionSize - i); ++j)
                lines[i + j] += values[j];
        }
        return true;
    }

    uint32_t _kind = 0;
    size_t _begin = 0;
    size_t _end = 0;
    size_t _partitionSize = 1;
    const Codebook *_classBook = nullptr;
    std::vector<std::array<const Codebook *, kPasses>> _classes; // each class's books by pass; null for none
};

/** Which floors and residues a block's channels use (4.2.4). */
struct Mapping {
    std::vector<std::pair<uint32_t, uint32_t>> couplings; // the magnitude's channel and the angle's
    std::vector<uint32_t> submapOf;                       // by channel
    struct Submap {
        uint32_t floor = 0;
        uint32_t residue = 0;
    };
    std::vector<Submap> submaps;

    bool read(BitReader &in, uint32_t channels, size_t floors, size_t residues) {
        if (in.bits(16) != 0)
            return false;
        submaps.resize(in.flag() ? in.bits(4) + 1 : 1);
        const uint32_t steps = in.flag() ? in.bits(8) + 1 : 0;
        for (uint32_t i = 0; i < steps; ++i) {
            const uint32_t magnitude = in.bits(bitsOf(channels - 1));
            const uint32_t angle = in.bits(bitsOf(channels - 1));
            if (magnitude == angle || magnitude >= channels || angle >= channels)
                return false;
            couplings.emplace_back(magnitude, angle);
        }
        if (in.bits(2) != 0)
            return false;
        submapOf.resize(channels);
        for (uint32_t &submap : submapOf)
            if (submaps.size() > 1 && (submap = in.bits(4)) >= submaps.size())
                return false;
        for (Submap &submap : submaps) {
            in.bits(8); // not used
            submap.floor = in.bits(8);
            submap.residue = in.bits(8);
            if (submap.floor >= floors || submap.residue >= residues)
                return false;
        }
        return !in.ended();
    }
};

/**
 * The inverse transform of a block's lines to samples: the sum of each
 * line times cos(pi / half * (sample + 1/2 + half / 2) * (line + 1/2)),
 * half being half the block. It's a DCT of type 4 with its ends folded
 * out, made from a Fourier transform of a quarter of the block.
 */
class Transform {
public:
    explicit Transform(size_t half) : _turns(half / 2), _roots(half / 4), _work(half / 2) {
        for (size_t i = 0; i < _turns.size(); ++i)
            _turns[i] = turned(-kPi * double(8 * i + 1) / double(8 * half));
        for (size_t i = 0; i < _roots.size(); ++i)
            _roots[i] = turned(-4 * kPi * double(i) / double(half));
    }

    /** @param samples Twice as many as the lines. */
    void run(const std::vector<float> &lines, std::vector<float> &samples) {
        const size_t half = lines.size();
        const size_t quarter = half / 2;
        const unsigned bits = bitsOf(uint32_t(quarter)) - 1;
        for (size_t i = 0; i < quarter; ++i) {
            size_t reversed = 0;
            for (unsigned bit = 0; bit < bits; ++bit)
                reversed |= (i >> bit & 1) << (bits - 1 - bit);
            _work[reversed] = Complex{lines[2 * i], lines[half - 1 - 2 * i]} * _turns[i];
        }
        fourier();
        const auto place = [&](size_t at, double value) {
            if (at < quarter)
                samples[half + quarter + at] = float(-value);
            else
                samples[at - quarter] = float(value);
            samples[half + quarter - 1 - at] = float(-value);
        };
        for (size_t i = 0; i < quarter; ++i) {
            const Complex pair = _work[i] * _turns[i];
            place(2 * i, pair.re);
            place(half - 1 - 2 * i, -pair.im);
        }
    }

private:
    struct Complex {
        double re = 0;
        double im = 0;
        Complex operator*(const Complex &by) const { return {re * by.re - im * by.im, re * by.im + im * by.re}; }
    };

    static Complex turned(double angle) { return {maths::cos(angle), maths::sin(angle)}; }

    /** Of _work, given in the order of its places' bits reversed. */
    void fourier() {
        for (size_t size = 2; size <= _work.size(); size *= 2)
            for (size_t start = 0; start < _work.size(); start += size)
                for (size_t i = 0; i < size / 2; ++i) {
                    Complex &even = _work[start + i];
                    Complex &odd = _work[start + i + size / 2];
                    const Complex by = odd * _roots[i * (_work.size() / size)];
                    odd = {even.re - by.re, even.im - by.im};
                    even = {even.re + by.re, even.im + by.im};
                }
    }

    std::vector<Complex> _turns;
    std::vector<Complex> _roots;
    std::vector<Complex> _work;
};

class Decoder {
public:
    int rate() const { return _rate; }
    int channels() const { return int(_channels); }

    /** The first packet: what the stream is (4.2.2). */
    bool readIdentification(std::span<const uint8_t> packet) {
        if (!isHeader(packet, 1))
            return false;
        BitReader in(packet.subspan(kHeaderBytes));
        const uint32_t version = in.bits(32);
        _channels = in.bits(8);
        const uint32_t rate = in.bits(32);
        in.bits(32); // its bit rates are only hints
        in.bits(32);
        in.bits(32);
        const uint32_t small = in.bits(4);
        const uint32_t large = in.bits(4);
        if (version != 0 || _channels == 0 || rate == 0 || rate > uint32_t(std::numeric_limits<int>::max()) ||
            small < 6 || large > 13 || small > large || in.ended())
            return false;
        _rate = int(rate);
        _halves = {size_t(1) << (small - 1), size_t(1) << (large - 1)};
        return true;
    }

    /** The third: all it's decoded with (4.2.4). */
    bool readSetup(std::span<const uint8_t> packet) {
        if (!isHeader(packet, 5))
            return false;
        BitReader in(packet.subspan(kHeaderBytes));
        size_t entriesLeft = kMostEntries;
        _books.resize(in.bits(8) + 1);
        for (Codebook &book : _books)
            if (!book.read(in, entriesLeft))
                return false;
        for (uint32_t left = in.bits(6) + 1; left > 0; --left)
            if (in.bits(16) != 0) // a transform, of which there are none
                return false;
        _floors.resize(in.bits(6) + 1);
        for (Floor &floor : _floors)
            if (in.bits(16) != 0 || !floor.read(in, _books, _halves))
                return false;
        _residues.resize(in.bits(6) + 1);
        for (Residue &residue : _residues)
            if (!residue.read(in, _books))
                return false;
        _mappings.resize(in.bits(6) + 1);
        for (Mapping &mapping : _mappings)
            if (!mapping.read(in, _channels, _floors.size(), _residues.size()))
                return false;
        _modes.resize(in.bits(6) + 1);
        for (Mode &mode : _modes) {
            mode.longBlock = in.flag();
            const uint32_t window = in.bits(16);
            const uint32_t transform = in.bits(16);
            mode.mapping = in.bits(8);
            if (window != 0 || transform != 0 || mode.mapping >= _mappings.size())
                return false;
        }
        if (!in.flag())
            return false;
        for (size_t block = 0; block < 2; ++block) {
            _transforms.emplace_back(_halves[block]);
            for (size_t i = 0; i < _halves[block]; ++i) {
                const double sine = maths::sin((double(i) + 0.5) / double(_halves[block]) * kPi / 2);
                _slopes[block].push_back(float(maths::sin(kPi / 2 * sine * sine)));
            }
        }
        _before.resize(_channels);
        return true;
    }

    /** Any packet after: a block, which completes the samples since the middle of the last (4.3). */
    void decodeBlock(std::span<const uint8_t> packet, std::vector<int16_t> &out) {
        BitReader in(packet);
        if (in.flag())
            return; // not sound
        const uint32_t number = in.bits(bitsOf(uint32_t(_modes.size() - 1)));
        if (number >= _modes.size())
            return;
        const Mode &mode = _modes[number];
        const bool afterLong = mode.longBlock && in.flag();
        const bool beforeLong = mode.longBlock && in.flag();
        if (in.ended())
            return;
        const std::vector<std::vector<float>> lines = readLines(in, mode);

        const size_t half = _halves[mode.longBlock];
        const std::vector<float> &rise = _slopes[afterLong];
        const std::vector<float> &fall = _slopes[beforeLong];
        const size_t finished = _halfBefore ? (_halfBefore + half) / 2 : 0;
        const size_t first = out.size();
        out.resize(first + finished * _channels);
        std::vector<float> samples(half * 2);
        for (size_t channel = 0; channel < _channels; ++channel) {
            if (lines[channel].empty())
                std::fill(samples.begin(), samples.end(), 0.0f);
            else
                _transforms[mode.longBlock].run(lines[channel], samples);
            for (size_t i = 0; i < half; ++i) {
                samples[i] *= windowAt(rise, half, i);
                samples[half * 2 - 1 - i] *= windowAt(fall, half, i);
            }
            // The last block's three-quarters is at this one's quarter.
            std::vector<float> &before = _before[channel];
            for (size_t i = 0; i < finished; ++i) {
                float sum = i < before.size() ? before[i] : 0.0f;
                if (i + half / 2 >= _halfBefore / 2)
                    sum += samples[i + half / 2 - _halfBefore / 2];
                out[first + i * _channels + channel] = toSample(sum);
            }
            before.assign(samples.begin() + ptrdiff_t(half), samples.end());
        }
        _halfBefore = half;
    }

private:
    static constexpr size_t kHeaderBytes = 7;
    // Of all the codebooks: encoders' own have a few thousand each.
    static constexpr size_t kMostEntries = size_t(1) << 21;

    struct Mode {
        bool longBlock = false;
        uint32_t mapping = 0;
    };

    static bool isHeader(std::span<const uint8_t> packet, uint8_t kind) {
        return packet.size() >= kHeaderBytes && packet[0] == kind && std::memcmp(&packet[1], "vorbis", 6) == 0;
    }

    /** How much of a block's sample `i` is heard, counted from an end whose slope is as long as `slope`. */
    static float windowAt(const std::vector<float> &slope, size_t half, size_t i) {
        const size_t start = (half - slope.size()) / 2;
        if (i < start)
            return 0;
        return i - start < slope.size() ? slope[i - start] : 1.0f;
    }

    static int16_t toSample(float value) {
        const float scaled = value * 32768;
        if (!(scaled > -32768)) // nor a number at all, from a damaged file
            return -32768;
        return scaled < 32767 ? int16_t(std::lrint(scaled)) : int16_t(32767);
    }

    /** Each channel's spectrum; none for a silent one. */
    std::vector<std::vector<float>> readLines(BitReader &in, const Mode &mode) const {
        const Mapping &mapping = _mappings[mode.mapping];
        const size_t half = _halves[mode.longBlock];
        std::vector<std::vector<float>> curves(_channels);
        for (size_t channel = 0; channel < _channels; ++channel) {
            std::vector<float> curve(half);
            const Mapping::Submap &submap = mapping.submaps[mapping.submapOf[channel]];
            if (_floors[submap.floor].decode(in, mode.longBlock, curve))
                curves[channel] = std::move(curve);
        }

        // Coupled channels have both their residues if either has a floor.
        std::vector<std::vector<float>> lines(_channels);
        for (size_t channel = 0; channel < _channels; ++channel)
            lines[channel].resize(curves[channel].size());
        for (const auto &[magnitude, angle] : mapping.couplings)
            if (!lines[magnitude].empty() || !lines[angle].empty()) {
                lines[magnitude].resize(half);
                lines[angle].resize(half);
            }
        for (size_t submap = 0; submap < mapping.submaps.size(); ++submap) {
            std::vector<std::vector<float> *> decoded;
            for (size_t channel = 0; channel < _channels; ++channel)
                if (mapping.submapOf[channel] == submap)
                    decoded.push_back(lines[channel].empty() ? nullptr : &lines[channel]);
            _residues[mapping.submaps[submap].residue].decode(in, decoded);
        }
        for (auto step = mapping.couplings.rbegin(); step != mapping.couplings.rend(); ++step)
            for (size_t i = 0; i < lines[step->first].size(); ++i)
                uncouple(lines[step->first][i], lines[step->second][i]);

        for (size_t channel = 0; channel < _channels; ++channel) {
            if (curves[channel].empty())
                lines[channel].clear();
            for (size_t i = 0; i < lines[channel].size(); ++i)
                lines[channel][i] *= curves[channel][i];
        }
        return lines;
    }

    /** From the larger of two channels' values and how far the other is below it, to the two (4.3.5). */
    static void uncouple(float &magnitude, float &angle) {
        const float other = magnitude > 0 ? magnitude - std::fabs(angle) : magnitude + std::fabs(angle);
        if (angle > 0) {
            angle = other;
        } else {
            angle = magnitude;
            magnitude = other;
        }
    }

    uint32_t _channels = 0;
    int _rate = 0;
    std::array<size_t, 2> _halves = {}; // half of the short blocks' size and of the long ones'
    std::vector<Codebook> _books;
    std::vector<Floor> _floors;
    std::vector<Residue> _residues;
    std::vector<Mapping> _mappings;
    std::vector<Mode> _modes;
    std::vector<Transform> _transforms;        // by the size of block, as the slopes
    std::array<std::vector<float>, 2> _slopes; // a window's rising half

    size_t _halfBefore = 0;                  // of the last block; 0 before the first
    std::vector<std::vector<float>> _before; // its second half, by channel
};

/** An Ogg stream's packets, one at a time, up to where it ends or is broken. */
class Packets {
public:
    explicit Packets(std::span<const uint8_t> file) : _left(file) {}

    bool next(std::vector<uint8_t> &packet) {
        packet.clear();
        for (;;) {
            while (!_lacing.empty()) {
                const size_t size = _lacing.front();
                _lacing = _lacing.subspan(1);
                packet.insert(packet.end(), _body.begin(), _body.begin() + ptrdiff_t(size));
                _body = _body.subspan(size);
                if (size < 255)
                    return true;
            }
            if (!nextPage())
                return false;
        }
    }

    /** How many samples a channel the stream has, if its last page has been read and says. */
    std::optional<uint64_t> length() const { return _length; }

private:
    bool nextPage() {
        constexpr size_t kHeader = 27;
        constexpr uint8_t kLastPage = 4;
        if (_left.size() < kHeader || std::memcmp(_left.data(), "OggS", 4) != 0)
            return false;
        const size_t segments = _left[26];
        if (_left.size() < kHeader + segments)
            return false;
        _lacing = _left.subspan(kHeader, segments);
        size_t size = 0;
        for (const uint8_t segment : _lacing)
            size += segment;
        const uint64_t position = readLE64(&_left[6]);
        const bool last = (_left[5] & kLastPage) != 0;
        if (_left.size() < kHeader + segments + size) {
            _lacing = {};
            return false;
        }
        if (last && position < uint64_t(1) << 63)
            _length = position;
        _body = _left.subspan(kHeader + segments, size);
        _left = _left.subspan(kHeader + segments + size);
        return true;
    }

    std::span<const uint8_t> _left;
    std::span<const uint8_t> _lacing; // the page's, of the packets not taken yet
    std::span<const uint8_t> _body;
    std::optional<uint64_t> _length;
};

} // namespace

bool decodeVorbisFloor0(const uint8_t *data, size_t size, size_t maxSamples, Sound &out) {
    Packets packets({data, size});
    std::vector<uint8_t> packet;
    Decoder decoder;
    if (!packets.next(packet) || !decoder.readIdentification(packet) || !packets.next(packet) ||
        !packets.next(packet) || !decoder.readSetup(packet))
        return false;
    out.channels = decoder.channels();
    out.rate = decoder.rate();
    while (out.samples.size() < maxSamples && packets.next(packet))
        decoder.decodeBlock(packet, out.samples);
    // The last block is whole: the last page says how much of it is sound.
    if (const auto length = packets.length(); length && *length < uint64_t(out.frames()))
        out.samples.resize(size_t(*length) * size_t(out.channels));
    return true;
}

} // namespace reluva::audio
