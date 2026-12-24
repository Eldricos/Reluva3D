// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// EPAC, the sounds' transform codec
// (docs/engines/scoobydoo/games/jinx/formats/epac.md).

#include "engines/scoobydoo/formats/epac.h"

#include "common/maths.h"
#include "common/pe.h"
#include "common/stream.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <numbers>
#include <string>
#include <type_traits>

namespace reluva::scoobydoo {

namespace {

// Where this version of Scooby.exe keeps each table.
constexpr std::array<uint32_t, 16> kTrees = {
    0x47a5b8, 0x47a6fc, 0x47a840, 0x47b204, 0x47bbc8, 0x47e14c, 0x4806d0, 0x486d54,
    0x48d3d8, 0x48d79c, 0x48db60, 0x48e264, 0x48f028, 0x4903ac, 0x491a70, 0x493c74,
};
// For rates to 24,000 a second, as all the game's sounds are (0x464fc0).
constexpr uint32_t kLongWindow = 0x4adb28;
constexpr uint32_t kShortWindow = 0x4acf28;
constexpr uint32_t kLongBands = 0x4aae28;
constexpr uint32_t kShortBands = 0x4aaed4;

constexpr uint32_t kBranch = 0x10000;
// No tree of the game's is near this; it only stops a bad one.
constexpr size_t kMostNodes = 0x8000;
constexpr int kScaleTree = 15;
constexpr int kShortWindows = 8;
constexpr int kShortSize = 128;
constexpr int kHalf = 512;
// The first books code four values, the rest two (0x463145).
constexpr int kFirstPairBook = 9;
constexpr int kEscapeBook = 15;
constexpr int kEscape = 16;
// The scale factors' codes are a difference, from -60 (0x462d6a).
constexpr int kScaleBias = 60;

// The block types: 0 a long block, 1 a long one before a short, 2 a long
// one after a short, 3 eight short ones (0x463ae0). 4 to 7 never come in
// the game's sounds.
constexpr int kLong = 0;
constexpr int kLongToShort = 1;
constexpr int kShortToLong = 2;
constexpr int kShort = 3;

// What the windows are scaled by: the transform's own size (0x464fc0).
const double kLongScale = -std::numbers::sqrt2 / 1024;
const double kShortScale = -std::numbers::sqrt2 / kShortSize;
// How a long block's start is kept where a short one follows (0x464df0).
constexpr double kHeldStart = 0.125;

class Bits {
public:
    Bits(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    // Past the end the game reads zeros (0x463840).
    int bit() {
        const size_t at = _pos++;
        return at / 8 < _size ? (_data[at / 8] >> (7 - at % 8)) & 1 : 0;
    }
    uint32_t get(int count) {
        uint32_t v = 0;
        for (int i = 0; i < count; ++i)
            v = v << 1 | uint32_t(bit());
        return v;
    }
    uint32_t code(const std::vector<uint32_t> &tree) {
        size_t at = 0;
        while (tree[at] & kBranch)
            at = bit() ? at + 1 : at + (tree[at] & 0xffff);
        return tree[at];
    }

    bool done() const { return _pos / 8 >= _size; }

private:
    const uint8_t *_data;
    size_t _size;
    size_t _pos = 0;
};

// A block type's bands: one window of 49, or 8 of 14.
struct Layout {
    int windows = 1;
    int bands = 0;
    int sectionBits = 0; // a section's run of bands
    std::vector<int> ends;
};

int bandStart(const Layout &layout, int band) {
    return band ? layout.ends[size_t(band - 1)] : 0;
}

int signedBits(uint32_t v, int shift, int bits) {
    const int value = int(v >> shift) & ((1 << bits) - 1);
    return value & (1 << (bits - 1)) ? value - (1 << bits) : value;
}

std::complex<double> unitAt(double angle) {
    return {maths::cos(angle), maths::sin(angle)};
}

// X[k] = sum x[n] cos(pi/N (n + 1/2)(k + 1/2)), done as a complex FFT of N/2.
void dct4(double *x, int n) {
    const int m = n / 2;
    std::vector<std::complex<double>> z(static_cast<size_t>(m));
    const double pi = std::numbers::pi;
    for (int i = 0; i < m; ++i)
        z[size_t(i)] = std::complex<double>(x[2 * i], x[n - 1 - 2 * i]) * unitAt(-pi * i / n);
    for (int i = 1, j = 0; i < m; ++i) {
        int bit = m >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(z[size_t(i)], z[size_t(j)]);
    }
    for (int len = 2; len <= m; len <<= 1) {
        const std::complex<double> step = unitAt(-2 * pi / len);
        for (int i = 0; i < m; i += len) {
            std::complex<double> w = 1;
            for (int k = 0; k < len / 2; ++k, w *= step) {
                const std::complex<double> a = z[size_t(i + k)];
                const std::complex<double> b = z[size_t(i + k + len / 2)] * w;
                z[size_t(i + k)] = a + b;
                z[size_t(i + k + len / 2)] = a - b;
            }
        }
    }
    for (int i = 0; i < m; ++i) {
        const std::complex<double> y = z[size_t(i)] * unitAt(-pi * (4 * i + 1) / (4.0 * n));
        x[2 * i] = y.real();
        x[n - 1 - 2 * i] = -y.imag();
    }
}

// Joins a block's second half to the one before's first (0x464d10).
void join(const double *x, const double *prev, double *out, const double *pairs, int n) {
    for (int i = 0; i < n; ++i) {
        const double p = prev[n - 1 - i];
        const double v = x[n + i];
        out[i] = p * pairs[2 * i + 1] - v * pairs[2 * i];
        out[2 * n - 1 - i] = v * pairs[2 * i + 1] + p * pairs[2 * i];
    }
}

// The short window's join, where a long block meets a short one (0x464d80).
void joinShort(const double *x, const double *overlap, double *out, const double *pairs) {
    for (int i = 0; i < 64; ++i) {
        const double *w = pairs + 4 * i;
        out[575 - i] = w[1] * x[960 + i] + w[0] * overlap[511 - i];
        out[448 + i] = w[3] * overlap[511 - i] + w[2] * x[960 + i];
    }
}

Error readTree(const std::vector<uint8_t> &file, const PeImage &pe, uint32_t address, std::vector<uint32_t> &out) {
    const int64_t at = pe.fileOffset(uint32_t(address - pe.imageBase));
    if (at < 0)
        return Error::fail("no code tree at " + std::to_string(address));
    const auto node = [&](size_t i, uint32_t &v) {
        const size_t p = size_t(at) + 4 * i;
        if (p + 4 > file.size())
            return false;
        v = uint32_t(file[p] | file[p + 1] << 8 | file[p + 2] << 16) | uint32_t(file[p + 3]) << 24;
        return true;
    };
    std::vector<size_t> todo = {0};
    size_t count = 0;
    while (!todo.empty()) {
        const size_t i = todo.back();
        todo.pop_back();
        uint32_t v = 0;
        if (i >= kMostNodes || !node(i, v))
            return Error::fail("a code tree runs off");
        count = std::max(count, i + 1);
        if (v & kBranch) {
            if ((v & 0xffff) < 2)
                return Error::fail("a code tree loops");
            todo.push_back(i + 1);
            todo.push_back(i + (v & 0xffff));
        }
    }
    out.resize(count);
    for (size_t i = 0; i < count; ++i)
        node(i, out[i]);
    return {};
}

template<typename T, size_t N>
bool readArray(const std::vector<uint8_t> &file, const PeImage &pe, uint32_t address, std::array<T, N> &out) {
    const int64_t at = pe.fileOffset(uint32_t(address - pe.imageBase));
    if (at < 0 || size_t(at) + sizeof(T) * N > file.size())
        return false;
    for (size_t i = 0; i < N; ++i) {
        uint32_t v = 0;
        for (size_t b = 0; b < sizeof(T); ++b)
            v |= uint32_t(file[size_t(at) + sizeof(T) * i + b]) << (8 * b);
        if constexpr (std::is_same_v<T, float>)
            std::memcpy(&out[i], &v, sizeof(float));
        else
            out[i] = T(v);
    }
    return true;
}

template<size_t N>
bool rises(const std::array<int16_t, N> &bands, int last) {
    for (size_t i = 1; i < N; ++i)
        if (bands[i] <= bands[i - 1])
            return false;
    return bands[0] > 0 && bands[N - 1] == last;
}

template<size_t N>
bool balanced(const std::array<float, N> &window) {
    for (size_t i = 0; i < N / 2; ++i)
        if (std::abs(window[i] * window[i] + window[N - 1 - i] * window[N - 1 - i] - 1.0f) > 1e-3f)
            return false;
    return true;
}

} // namespace

Error readEpacTables(const std::filesystem::path &exe, EpacTables &out) {
    std::vector<uint8_t> file;
    if (!readFile(exe, file))
        return Error::fail("Cannot read " + exe.string());
    PeImage pe;
    if (Error e = parsePe(file, pe))
        return e;
    for (size_t i = 0; i < kTrees.size(); ++i)
        if (Error e = readTree(file, pe, kTrees[i], out.trees[i]))
            return Error::fail(exe.string() + ": " + e.message);
    if (!readArray(file, pe, kLongWindow, out.longWindow) || !readArray(file, pe, kShortWindow, out.shortWindow) ||
        !readArray(file, pe, kLongBands, out.longBands) || !readArray(file, pe, kShortBands, out.shortBands))
        return Error::fail(exe.string() + " has no EPAC tables where this version keeps them");
    if (!balanced(out.longWindow) || !balanced(out.shortWindow) || !rises(out.longBands, 1024) ||
        !rises(out.shortBands, kShortSize))
        return Error::fail(exe.string() + "'s EPAC tables aren't the ones known");
    return {};
}

EpacDecoder::EpacDecoder(const EpacTables &tables, int channels) : _tables(tables), _channels(channels) {
    // Half of 10 to the power of a tenth of the scale factor: in 32nds below
    // 20, whole numbers from there (0x463950).
    for (size_t i = 0; i < _gains.size(); ++i) {
        const double v = maths::pow(10.0, double(i) / 10);
        _gains[i] = i < 20 ? std::nearbyint(v * 16) / 32 : std::nearbyint(v / 2);
    }
    const auto &wl = tables.longWindow;
    const auto &ws = tables.shortWindow;
    _longPairs.resize(1024);
    for (size_t i = 0; i < kHalf; ++i) {
        _longPairs[2 * i] = wl[i] * kLongScale;
        _longPairs[2 * i + 1] = wl[1023 - i] * kLongScale;
    }
    _shortPairs.resize(kShortSize);
    _joinPairs.resize(4 * kShortSize / 2);
    for (size_t i = 0; i < kShortSize / 2; ++i) {
        _shortPairs[2 * i] = ws[i] * kShortScale;
        _shortPairs[2 * i + 1] = ws[kShortSize - 1 - i] * kShortScale;
        _joinPairs[4 * i] = ws[i] * kShortScale;
        _joinPairs[4 * i + 1] = ws[kShortSize - 1 - i] * kLongScale;
        _joinPairs[4 * i + 2] = ws[i] * -kLongScale;
        _joinPairs[4 * i + 3] = ws[kShortSize - 1 - i] * kShortScale;
    }
    for (int c = 0; c < 2; ++c) {
        _coefs[c].assign(kEpacBlockSamples, 0);
        _overlap[c].assign(kHalf, 0);
        _out[c].assign(kEpacBlockSamples, 0);
    }
}

Error EpacDecoder::decode(const uint8_t *data, size_t size, int16_t *out) {
    const size_t count = kEpacBlockSamples * size_t(_channels);
    if (!size) {
        std::fill(out, out + count, int16_t(0));
        return {};
    }
    for (const std::vector<uint32_t> &tree : _tables.trees)
        if (tree.empty())
            return Error::fail("EPAC's tables haven't been read");
    Bits bits(data, size);
    bits.get(1); // the game keeps it (0x461917) but nothing in its decoder reads it
    const int type = int(bits.get(3));
    if (type > kShort)
        return Error::fail("an EPAC block of type " + std::to_string(type) + ", which the game's sounds don't use");
    Layout layout;
    if (type == kShort) {
        layout.windows = kShortWindows;
        layout.bands = int(_tables.shortBands.size());
        layout.sectionBits = 3;
        for (int w = 0; w < kShortWindows; ++w)
            for (int16_t end : _tables.shortBands)
                layout.ends.push_back(w * kShortSize + end);
    } else {
        layout.bands = int(_tables.longBands.size());
        layout.sectionBits = 5;
        layout.ends.assign(_tables.longBands.begin(), _tables.longBands.end());
    }
    // Where each group of windows that share their scale factors ends.
    std::vector<int> groups;
    if (type == kShort)
        for (int w = 1; w < kShortWindows; ++w)
            if (!bits.bit())
                groups.push_back(w);
    groups.push_back(layout.windows);

    std::vector<uint8_t> midSide;
    if (bits.bit())
        for (size_t g = 0; g < groups.size(); ++g)
            for (int m = 0; m < layout.bands; ++m)
                midSide.push_back(uint8_t(bits.bit()));

    const int total = layout.windows * layout.bands;
    const int runEscape = (1 << layout.sectionBits) - 1;
    for (int c = 0; c < _channels; ++c) {
        std::vector<double> &coefs = _coefs[size_t(c)];
        std::fill(coefs.begin(), coefs.end(), 0.0);
        // Sections: runs of bands coded by one book, 0 for silent ones.
        std::vector<std::pair<int, int>> sections; // book, the band after
        for (int band = 0; band < total;) {
            const int book = int(bits.get(4));
            int run = 0;
            for (int r = runEscape; r == runEscape;) {
                r = int(bits.get(layout.sectionBits));
                run += r;
            }
            band += run;
            if (band > total || (run == 0 && bits.done()))
                return Error::fail("an EPAC block's sections overrun its bands");
            sections.emplace_back(book, band);
        }
        std::vector<int> books(size_t(total), 0);
        int from = 0;
        for (const auto &[book, end] : sections) {
            std::fill(books.begin() + from, books.begin() + end, book);
            from = end;
        }
        // A scale factor for each band any window of the group codes.
        std::vector<int> scales(size_t(total), 0);
        bool first = true;
        int scale = 0;
        int w0 = 0;
        for (int end : groups) {
            for (int m = 0; m < layout.bands; ++m) {
                bool coded = false;
                for (int w = w0; w < end; ++w)
                    coded |= books[size_t(w * layout.bands + m)] != 0;
                if (!coded)
                    continue;
                if (first)
                    scale = int(bits.get(7));
                else
                    scale += int(bits.code(_tables.trees[kScaleTree])) - kScaleBias;
                first = false;
                if (scale < 0 || scale >= int(_gains.size()))
                    return Error::fail("an EPAC block's scale factor is out of range");
                for (int w = w0; w < end; ++w)
                    scales[size_t(w * layout.bands + m)] = scale;
            }
            w0 = end;
        }
        from = 0;
        for (const auto &[book, end] : sections) {
            for (int band = from; band < end && book; ++band) {
                const double gain = _gains[size_t(scales[size_t(band)])];
                const std::vector<uint32_t> &tree = _tables.trees[size_t(book - 1)];
                for (int k = bandStart(layout, band); k < layout.ends[size_t(band)];) {
                    const uint32_t v = bits.code(tree);
                    int values[4];
                    int n = 0;
                    if (book < kFirstPairBook) {
                        for (int shift = 12; shift >= 0; shift -= 4)
                            values[n++] = signedBits(v, shift, 4);
                    } else {
                        values[n++] = signedBits(v, 8, 7);
                        values[n++] = signedBits(v, 0, 7);
                    }
                    for (int i = 0; i < n; ++i) {
                        if (book == kEscapeBook && std::abs(values[i]) == kEscape) {
                            int width = 4;
                            while (bits.bit())
                                if (++width > 24)
                                    return Error::fail("an EPAC block's escape runs on");
                            const int big = int(bits.get(width)) + (1 << width);
                            values[i] = values[i] < 0 ? -big : big;
                        }
                    }
                    for (int i = 0; i < n && k < layout.ends[size_t(band)]; ++i, ++k)
                        coefs[size_t(k)] = std::copysign(maths::pow(std::abs(values[i]), 1.5) * gain, values[i]);
                }
            }
            from = end;
        }
    }

    if (_channels == 2 && !midSide.empty()) {
        const int size = int(kEpacBlockSamples) / layout.windows;
        int w0 = 0;
        for (size_t g = 0; g < groups.size(); ++g) {
            for (int m = 0; m < layout.bands; ++m) {
                if (!midSide[g * size_t(layout.bands) + size_t(m)])
                    continue;
                for (int w = w0; w < groups[g]; ++w) {
                    for (int k = w * size + bandStart(layout, m); k < w * size + layout.ends[size_t(m)]; ++k) {
                        const double a = _coefs[0][size_t(k)];
                        const double b = _coefs[1][size_t(k)];
                        _coefs[1][size_t(k)] = a + b;
                        _coefs[0][size_t(k)] = b - a;
                    }
                }
            }
            w0 = groups[g];
        }
    }

    for (int c = 0; c < _channels; ++c)
        synthesize(type, _coefs[size_t(c)], _overlap[size_t(c)], _out[size_t(c)]);
    for (size_t i = 0; i < kEpacBlockSamples; ++i)
        for (int c = 0; c < _channels; ++c)
            out[i * size_t(_channels) + size_t(c)] =
                int16_t(std::nearbyint(std::clamp(_out[size_t(c)][i], -32768.0, 32767.0)));
    return {};
}

void EpacDecoder::synthesize(int type, std::vector<double> &coefs, std::vector<double> &overlap,
                             std::vector<double> &out) {
    double *x = coefs.data();
    double *ov = overlap.data();
    double *o = out.data();
    constexpr int kKept = 448; // what a short block's window leaves of a long half
    if (type == kShort) {
        for (int w = 0; w < kShortWindows; ++w)
            dct4(x + kShortSize * w, kShortSize);
        std::copy(ov, ov + kKept, o);
        // Windows 0 to 3 make the rest of this block; 4 is split between it
        // and the next, and 5 to 7 go to the next.
        const double *prev = ov + kKept;
        for (int w = 0; w < 4; ++w) {
            join(x + kShortSize * w, prev, o + kKept + kShortSize * w, _shortPairs.data(), 64);
            prev = x + kShortSize * w;
        }
        join(x + 4 * kShortSize, prev, ov, _shortPairs.data(), 64);
        std::copy(ov, ov + 64, o + 960);
        std::copy(ov + 64, ov + 128, ov);
        for (int w = 5; w < kShortWindows; ++w)
            join(x + kShortSize * w, x + kShortSize * (w - 1), ov + 64 + kShortSize * (w - 5), _shortPairs.data(), 64);
        std::copy(x + 7 * kShortSize, x + 7 * kShortSize + 64, ov + kKept);
        return;
    }
    if (type == kShortToLong)
        std::copy(ov, ov + kKept, o);
    dct4(x, int(kEpacBlockSamples));
    if (type == kShortToLong) {
        joinShort(x, ov, o, _joinPairs.data());
        for (int j = 0; j < kKept; ++j)
            o[576 + j] = kLongScale * x[959 - j];
    } else {
        join(x, ov, o, _longPairs.data(), kHalf);
    }
    if (type == kLongToShort) {
        for (int j = 0; j < kKept; ++j)
            ov[j] = kLongScale * x[511 - j];
        for (int j = 0; j < 64; ++j)
            ov[kKept + j] = x[j] * kHeldStart;
    } else {
        std::copy(x, x + kHalf, ov);
    }
}

} // namespace reluva::scoobydoo
