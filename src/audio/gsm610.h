// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::audio {

/**
 * GSM 06.10 full-rate speech (RPE-LTP), decoded as ETSI's standard
 * describes it, in its 16-bit fixed point: 160 samples at 8,000 Hz a
 * frame, from 260 bits of parameters. Microsoft's form (WAV format 0x31)
 * packs two frames into a 65-byte block, low bits first. See
 * docs/common/audio/gsm610.md.
 */
class Gsm610Decoder {
public:
    static constexpr size_t kFrameSamples = 160;
    static constexpr size_t kMsBlockBytes = 65;
    static constexpr size_t kMsBlockSamples = 2 * kFrameSamples;

    /** A frame's coded parameters, as the standard names them. */
    struct Frame {
        std::array<int, 8> larc{}; // log-area ratios, as coded (0 up)
        struct Subframe {
            int nc = 0;                // the long-term predictor's lag, 40 to 120
            int bc = 0;                // its gain, 0 to 3
            int mc = 0;                // the RPE grid, 0 to 3
            int xmaxc = 0;             // the block's maximum, 0 to 63
            std::array<int, 13> xmc{}; // the pulses, 0 to 7
        };
        std::array<Subframe, 4> subframes{};
    };

    /** Back to silence, as at the start of a stream. */
    void reset();
    /** Decodes a frame into 160 samples (13 bits' worth, in 16). */
    void decode(const Frame &frame, int16_t *out);
    /** Decodes one of Microsoft's 65-byte blocks into 320 samples. */
    void decodeMsBlock(const uint8_t *block, int16_t *out);
    /** A Microsoft block's two frames, as coded. */
    static std::array<Frame, 2> unpackMsBlock(const uint8_t *block);

private:
    std::array<int16_t, 8> _larpp{}; // the frame before's decoded LARs
    std::array<int16_t, 160> _drp{}; // the long-term filter's last 120 outputs, then this subframe's 40
    int16_t _nrp = 40;               // the lag last in range
    std::array<int16_t, 9> _v{};     // the short-term filter's state
    int16_t _msr = 0;                // the de-emphasis filter's
};

} // namespace reluva::audio
