// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/ucfb.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace reluva::zero {

namespace {

constexpr uint32_t kLevel = tag("lvl_");
// A nested level's name and size, before its chunks.
constexpr size_t kLevelHeader = 8;
constexpr uint32_t kBinary = tag("BIN_");
// After the one chunk of an animation's "BIN_": zeroes, or bytes that look
// like leftovers.
constexpr size_t kBinaryTail = 2;

// The names behind the hashed tags of the sound and film files.
constexpr const char *kTagNames[] = {
    "ChannelInterleave",
    "Data",
    "Format",
    "Frequency",
    "ID",
    "Info",
    "Length",
    "Name",
    "NumChannels",
    "NumSamples",
    "NumSegments",
    "NumSubstreams",
    "Padding",
    "Sample",
    "SampleBank",
    "SampleEnd",
    "SampleInfo",
    "Segment",
    "SegmentEnd",
    "SegmentInfo",
    "Size",
    "Stream",
    "StreamList",
    "SubstreamInterleave",
    "Template",
};

// The chunks that hold chunks wherever they are.
constexpr uint32_t kContainers[] = {
    // models, collision and animation
    tag("modl"), tag("segm"), tag("shdw"), tag("CSHD"), tag("GSHD"), tag("skel"), tag("gmod"), tag("LOWR"), tag("coll"),
    tag("TREE"), tag("prim"), tag("zaa_"), tag("zaf_"), tag("FFAZ"), tag("LEKS"), tag("SNKS"), tag("STSJ"),
    // textures, shaders, fonts and text
    tag("tex_"), tag("FMT_"), tag("FACE"), tag("LVL_"), tag("SHDR"), tag("PIPE"), tag("VSP_"), tag("PSP_"), tag("STAT"),
    tag("PASS"), tag("font"), tag("FTEX"), tag("Locl"),
    // classes, scripts, effects and settings
    tag("entc"), tag("expc"), tag("ordc"), tag("wpnc"), tag("scr_"), tag("fx__"), tag("SCOP"), tag("load"), tag("mcfg"),
    tag("snd_"), tag("mus_"), tag("tsr_"), tag("ffx_"),
    // a map
    tag("wrld"), tag("inst"), tag("regn"), tag("BARR"), tag("Hint"), tag("tern"), tag("PCHS"), tag("PTCH"), tag("COMN"),
    tag("CUTS"), tag("CUTR"), tag("WATR"), tag("CPAT"), tag("LPTC"), tag("SLTM"), tag("sky_"), tag("bnd_"), tag("prp_"),
    tag("PATH"), tag("path"), tag("plan"),
    // sounds and films; the names of the first three aren't known
    0x5e262256, 0x2f1f7060, 0xf9f40518, hashName("SampleBank"), hashName("StreamList"), hashName("Stream"), kLevel};

} // namespace

std::string UcfbChunk::text(size_t at) const {
    if (at >= size)
        return {};
    const uint8_t *begin = data + at;
    return std::string(begin, std::find(begin, data + size, uint8_t(0)));
}

bool holdsChunks(const UcfbChunk &chunk, uint32_t parent) {
    switch (chunk.tag) {
    case tag("INFO"):
        return parent == tag("inst") || parent == tag("regn") || parent == tag("BARR") || parent == tag("Hint");
    case tag("DATA"):
        return parent == tag("CSHD");
    case kBinary:
        return chunk.u32(0) == tag("FFAZ");
    default:
        return std::find(std::begin(kContainers), std::end(kContainers), chunk.tag) != std::end(kContainers);
    }
}

std::string tagText(uint32_t value) {
    // The names go first: the hash of "Stream" spells "emo_".
    for (const char *name : kTagNames)
        if (hashName(name) == value)
            return name;
    std::string text;
    for (int shift = 0; shift < 32; shift += 8) {
        const char c = char(value >> shift);
        const bool plain =
            (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == ' ';
        if (!plain) {
            char number[11];
            std::snprintf(number, sizeof number, "0x%08x", unsigned(value));
            return number;
        }
        text += c;
    }
    return text;
}

UcfbReader::UcfbReader(const UcfbChunk &parent) : _data(parent.data), _size(parent.size) {
    if (parent.tag == kLevel) {
        _pos = kLevelHeader;
        _err = _size < kLevelHeader || parent.u32(4) != _size - kLevelHeader;
    } else if (parent.tag == kBinary && _size >= kBinaryTail) {
        _size -= kBinaryTail;
    }
}

bool UcfbReader::next(UcfbChunk &out) {
    if (_err || _pos >= _size)
        return false;
    const size_t left = _size - _pos;
    if (left < 8 || readLE32(_data + _pos + 4) > left - 8) {
        _err = true;
        return false;
    }
    out.tag = readLE32(_data + _pos);
    out.size = readLE32(_data + _pos + 4);
    out.data = _data + _pos + 8;
    _pos = (_pos + 8 + out.size + 3) & ~size_t(3);
    return true;
}

bool UcfbReader::find(uint32_t tag, UcfbChunk &out) {
    while (next(out))
        if (out.tag == tag)
            return true;
    return false;
}

bool findChunk(const UcfbChunk &parent, uint32_t tag, UcfbChunk &out) {
    return UcfbReader(parent).find(tag, out);
}

Error openUcfb(const std::vector<uint8_t> &data, UcfbReader &out) {
    if (data.size() < 8 || readLE32(data.data()) != tag("ucfb"))
        return Error::fail("not a ucfb file");
    const size_t size = readLE32(data.data() + 4);
    if (size != data.size() - 8)
        return Error::fail("the file is cut short, or longer than it says");
    out = UcfbReader(UcfbChunk{tag("ucfb"), data.data() + 8, size});
    return Error::success();
}

} // namespace reluva::zero
