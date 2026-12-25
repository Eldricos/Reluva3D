// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/decode.h"

#include "audio/aiff.h"
#include "audio/compressed.h"
#include "audio/mp3.h"
#include "audio/voc.h"
#include "audio/wav.h"

#include <cstring>

namespace reluva::audio {

namespace {

// Those whose size is much their file's, so that it can be looked at after.
bool decodePlain(const std::vector<uint8_t> &data, Sound &out, Error &err) {
    if (data.size() >= 12 && std::memcmp(data.data(), "RIFF", 4) == 0 && std::memcmp(data.data() + 8, "WAVE", 4) == 0)
        err = decodeWav(data, out);
    else if (isVoc(data))
        err = decodeVoc(data, out);
    else if (isAiff(data))
        err = decodeAiff(data, out);
    else
        return false;
    return true;
}

} // namespace

Error decodeSound(const std::vector<uint8_t> &data, Sound &out, size_t mostFrames) {
    if (Error err; decodePlain(data, out, err))
        return !err && out.frames() > mostFrames ? Error::fail(kTooLong) : err;
    if (data.size() >= 4 && std::memcmp(data.data(), "OggS", 4) == 0)
        return decodeVorbis(data, out, mostFrames);
    if (data.size() >= 4 && std::memcmp(data.data(), "fLaC", 4) == 0)
        return decodeFlac(data, out, mostFrames);
    return decodeMp3(data, out, mostFrames);
}

const char *formatName(int format) {
    switch (format) {
    case kWavePCM:
        return "PCM";
    case kWaveMSADPCM:
        return "Microsoft ADPCM";
    case kWaveALaw:
        return "A-law";
    case kWaveMuLaw:
        return "mu-law";
    case kWaveIMAADPCM:
        return "IMA ADPCM";
    case kFormatMp3:
        return "MP3";
    case kFormatVorbis:
        return "Ogg Vorbis";
    case kFormatFlac:
        return "FLAC";
    case kFormatEaXa:
        return "EA-XA";
    case kFormatMicroTalk:
        return "MicroTalk";
    default:
        return "?";
    }
}

} // namespace reluva::audio
