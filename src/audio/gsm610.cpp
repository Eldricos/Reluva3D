// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GSM 06.10's decoder, written from ETSI's standard (ETS 300 961), its
// sections on the decoder and its fixed-point arithmetic: each step as the
// standard gives it, so the samples are its to the bit.

#include "audio/gsm610.h"

#include <algorithm>

namespace reluva::audio {

namespace {

// The standard's arithmetic: 16-bit, saturating.
int16_t saturate(int32_t v) {
    return int16_t(std::clamp<int32_t>(v, -32768, 32767));
}

int16_t add(int16_t a, int16_t b) {
    return saturate(int32_t(a) + b);
}

int16_t sub(int16_t a, int16_t b) {
    return saturate(int32_t(a) - b);
}

// Rounded: a x b / 32768.
int16_t multR(int16_t a, int16_t b) {
    if (a == -32768 && b == -32768)
        return 32767;
    return int16_t((int32_t(a) * b + 16384) >> 15);
}

// Decoding the log-area ratios: the coded value's offset (MIC), and the
// quantiser's B and 1/A.
constexpr std::array<int16_t, 8> kMic{-32, -32, -16, -16, -8, -8, -4, -4};
constexpr std::array<int16_t, 8> kB{0, 0, 2048, -2560, 94, -1792, -341, -1144};
constexpr std::array<int16_t, 8> kInvA{13107, 13107, 13107, 13107, 19223, 17476, 31454, 29708};
// The long-term predictor's gains.
constexpr std::array<int16_t, 4> kQlb{3277, 11469, 21299, 32767};
// The block maximum's mantissas, (9 + m) / 16 less a step, for the RPE
// pulses (the standard's FAC).
constexpr std::array<int16_t, 8> kFac{18431, 20479, 22527, 24575, 26623, 28671, 30719, 32767};
// Bits a parameter: the LARs, then a subframe's.
constexpr std::array<int, 8> kLarBits{6, 6, 5, 5, 4, 4, 3, 3};

// LARs into reflection coefficients (the standard's approximation).
int16_t reflection(int16_t lar) {
    int16_t t = lar == -32768 ? 32767 : int16_t(lar < 0 ? -lar : lar);
    if (t < 11059)
        t = int16_t(t << 1);
    else if (t < 20070)
        t = add(t, 11059);
    else
        t = add(int16_t(t >> 2), 26112);
    return lar < 0 ? int16_t(-t) : t;
}

} // namespace

void Gsm610Decoder::reset() {
    *this = Gsm610Decoder{};
}

void Gsm610Decoder::decode(const Frame &frame, int16_t *out) {
    std::array<int16_t, 8> larpp{};
    for (size_t i = 0; i < 8; ++i) {
        int16_t t = int16_t(add(int16_t(frame.larc[i] & 63), kMic[i]) << 10);
        t = sub(t, int16_t(kB[i] << 1));
        t = multR(kInvA[i], t);
        larpp[i] = add(t, t);
    }
    // The short-term residual, a subframe at a time: the RPE pulses on
    // their grid, through the long-term synthesis filter.
    std::array<int16_t, 160> residual{};
    for (size_t s = 0; s < 4; ++s) {
        const Frame::Subframe &sf = frame.subframes[s];
        int xmaxc = sf.xmaxc & 63;
        int exp = xmaxc > 15 ? (xmaxc >> 3) - 1 : 0;
        int mant = xmaxc - (exp << 3);
        if (mant == 0) {
            exp = -4;
            mant = 7;
        } else {
            while (mant <= 7) {
                mant = mant << 1 | 1;
                --exp;
            }
            mant -= 8;
        }
        const int shift = 6 - exp;
        const auto round = int16_t(1 << (shift - 1));
        std::array<int16_t, 40> erp{};
        for (size_t i = 0; i < 13; ++i) {
            auto t = int16_t(((sf.xmc[i] & 7) * 2 - 7) << 12);
            t = add(multR(kFac[size_t(mant)], t), round);
            erp[size_t(sf.mc & 3) + 3 * i] = int16_t(t >> shift);
        }
        const int nc = sf.nc & 127;
        const int16_t lag = nc < 40 || nc > 120 ? _nrp : int16_t(nc);
        _nrp = lag;
        const int16_t gain = kQlb[size_t(sf.bc & 3)];
        for (size_t k = 0; k < 40; ++k)
            _drp[120 + k] = add(erp[k], multR(gain, _drp[120 + k - size_t(lag)]));
        std::copy(_drp.begin() + 120, _drp.end(), residual.begin() + long(s * 40));
        std::copy(_drp.begin() + 40, _drp.end(), _drp.begin());
    }
    // The short-term synthesis filter, its coefficients moving from the
    // frame before's LARs to this one's over the first 40 samples.
    const auto filter = [&](size_t from, size_t to, const std::array<int16_t, 8> &larp) {
        std::array<int16_t, 8> rrp{};
        for (size_t i = 0; i < 8; ++i)
            rrp[i] = reflection(larp[i]);
        for (size_t k = from; k < to; ++k) {
            int16_t sri = residual[k];
            for (size_t i = 8; i-- > 0;) {
                sri = sub(sri, multR(rrp[i], _v[i]));
                _v[i + 1] = add(_v[i], multR(rrp[i], sri));
            }
            _v[0] = sri;
            residual[k] = sri;
        }
    };
    std::array<int16_t, 8> larp{};
    for (size_t i = 0; i < 8; ++i)
        larp[i] = add(add(int16_t(_larpp[i] >> 2), int16_t(larpp[i] >> 2)), int16_t(_larpp[i] >> 1));
    filter(0, 13, larp);
    for (size_t i = 0; i < 8; ++i)
        larp[i] = add(int16_t(_larpp[i] >> 1), int16_t(larpp[i] >> 1));
    filter(13, 27, larp);
    for (size_t i = 0; i < 8; ++i)
        larp[i] = add(add(int16_t(_larpp[i] >> 2), int16_t(larpp[i] >> 2)), int16_t(larpp[i] >> 1));
    filter(27, 40, larp);
    filter(40, 160, larpp);
    _larpp = larpp;
    // De-emphasis, then up to 16 bits, the 3 bits below 13 cleared.
    for (size_t k = 0; k < 160; ++k) {
        _msr = add(residual[k], multR(_msr, 28180));
        out[k] = int16_t(add(_msr, _msr) & ~7);
    }
}

std::array<Gsm610Decoder::Frame, 2> Gsm610Decoder::unpackMsBlock(const uint8_t *block) {
    size_t bit = 0;
    const auto take = [&](int n) {
        int v = 0;
        for (int i = 0; i < n; ++i, ++bit)
            v |= ((block[bit / 8] >> (bit % 8)) & 1) << i;
        return v;
    };
    std::array<Frame, 2> frames{};
    for (Frame &f : frames) {
        for (size_t i = 0; i < 8; ++i)
            f.larc[i] = take(kLarBits[i]);
        for (Frame::Subframe &s : f.subframes) {
            s.nc = take(7);
            s.bc = take(2);
            s.mc = take(2);
            s.xmaxc = take(6);
            for (int &x : s.xmc)
                x = take(3);
        }
    }
    return frames;
}

void Gsm610Decoder::decodeMsBlock(const uint8_t *block, int16_t *out) {
    const std::array<Frame, 2> frames = unpackMsBlock(block);
    decode(frames[0], out);
    decode(frames[1], out + kFrameSamples);
}

} // namespace reluva::audio
