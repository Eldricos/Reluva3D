// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Written from E-mu's published SoundFont Technical Specification 2.01.

#include "audio/soundfont.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <string>
#include <utility>

namespace reluva::audio {

namespace {

// Generators, by the specification's numbers.
enum Generator {
    kStartOffset = 0,
    kEndOffset = 1,
    kLoopStartOffset = 2,
    kLoopEndOffset = 3,
    kStartCoarse = 4,
    kVibratoToPitch = 6,
    kModEnvelopeToPitch = 7,
    kEndCoarse = 12,
    kPan = 17,
    kDelayVibrato = 23,
    kFrequencyVibrato = 24,
    kAttackModEnvelope = 26,
    kDecayModEnvelope = 28,
    kSustainModEnvelope = 29,
    kReleaseModEnvelope = 30,
    kAttackVolume = 34,
    kDecayVolume = 36,
    kSustainVolume = 37,
    kReleaseVolume = 38,
    kInstrument = 41,
    kKeyRange = 43,
    kVelocityRange = 44,
    kLoopStartCoarse = 45,
    kAttenuation = 48,
    kLoopEndCoarse = 50,
    kCoarseTune = 51,
    kFineTune = 52,
    kSampleId = 53,
    kSampleModes = 54,
    kScaleTuning = 56,
    kExclusiveClass = 57,
    kRootKey = 58,
    kGenerators = 61,
};

using Values = std::array<int, kGenerators>;

// What a zone has when it says nothing.
Values defaults() {
    Values v{};
    for (const int g : {kDelayVibrato, kAttackModEnvelope, kDecayModEnvelope, kReleaseModEnvelope, kAttackVolume,
                        kDecayVolume, kReleaseVolume})
        v[size_t(g)] = -12000;
    v[kKeyRange] = v[kVelocityRange] = 127 << 8;
    v[kScaleTuning] = 100;
    v[kRootKey] = -1;
    return v;
}

// A list of fixed-size records in the file's articulation part.
struct Table {
    std::span<const uint8_t> bytes;
    size_t size = 1;

    size_t count() const { return bytes.size() / size; }
    uint16_t word(size_t record, size_t offset) const { return readLE16(bytes.data() + record * size + offset); }
    uint32_t dword(size_t record, size_t offset) const { return readLE32(bytes.data() + record * size + offset); }
    std::string name(size_t record) const {
        const auto *begin = reinterpret_cast<const char *>(bytes.data() + record * size);
        return {begin, std::find(begin, begin + 20, '\0')};
    }
};

constexpr int kMostDepth = 8; // of lists in lists (a font has two)

struct File {
    std::span<const uint8_t> samples;
    std::map<std::string, std::span<const uint8_t>> chunks;

    Table table(const char *name, size_t size) const {
        const auto it = chunks.find(name);
        return {it == chunks.end() ? std::span<const uint8_t>{} : it->second, size};
    }
};

void readChunks(std::span<const uint8_t> d, File &out, int depth = 0) {
    for (size_t at = 0; at + 8 <= d.size();) {
        const std::string id(reinterpret_cast<const char *>(d.data() + at), 4);
        const size_t size = readLE32(d.data() + at + 4);
        const auto body = d.subspan(at + 8, std::min(size, d.size() - at - 8));
        if (id == "LIST" && body.size() >= 4) {
            if (depth < kMostDepth)
                readChunks(body.subspan(4), out, depth + 1);
        } else if (id == "smpl")
            out.samples = body;
        else
            out.chunks.emplace(id, body);
        if (size >= d.size() - at - 8)
            break;
        at += 8 + size + (size & 1);
    }
}

// A zone's generators set over `values`; the last one's number, by which a
// zone is known to be one that plays or one for all the others. False for a
// zone past the file's lists.
bool readZone(const Table &bags, const Table &generators, size_t bag, Values &values,
              std::array<bool, kGenerators> &set, int &last) {
    last = -1;
    if (bag + 1 >= bags.count())
        return false;
    const size_t end = std::min<size_t>(bags.word(bag + 1, 0), generators.count());
    for (size_t g = bags.word(bag, 0); g < end; ++g) {
        const int number = generators.word(g, 0);
        last = number;
        if (number >= kGenerators)
            continue;
        const uint16_t amount = generators.word(g, 2);
        const bool isUnsigned =
            number == kKeyRange || number == kVelocityRange || number == kInstrument || number == kSampleId;
        values[size_t(number)] = isUnsigned ? int(amount) : int(int16_t(amount));
        set[size_t(number)] = true;
    }
    return true;
}

// DLS's connections (docs/common/audio/dls.md).
void connect(std::vector<DlsConnection> &out, uint16_t source, uint16_t control, uint16_t destination, double scale) {
    DlsConnection c;
    c.source = source;
    c.control = control;
    c.destination = destination;
    c.scale = int32_t(std::clamp(scale * 65536, -2147483647.0, 2147483647.0));
    out.push_back(c);
}

std::vector<DlsConnection> articulationOf(const Values &v) {
    constexpr uint16_t kNone = 0;
    constexpr uint16_t kLfo = 1;
    constexpr uint16_t kKey = 3;
    constexpr uint16_t kModEnvelope = 5;
    constexpr uint16_t kModWheel = 0x81;
    constexpr uint16_t kPitch = 3;
    constexpr int kWheelCents = 50; // the vibrato every sound has from the wheel
    std::vector<DlsConnection> c;
    connect(c, kNone, kNone, 0x206, v[kAttackVolume]);
    connect(c, kNone, kNone, 0x207, v[kDecayVolume]);
    connect(c, kNone, kNone, 0x209, v[kReleaseVolume]);
    // Sustain is given as decibels down, in tenths; of the synthesizer's 96.
    connect(c, kNone, kNone, 0x20a, 1000 - std::clamp(v[kSustainVolume], 0, 960) / 0.96);
    connect(c, kNone, kNone, 0x30a, v[kAttackModEnvelope]);
    connect(c, kNone, kNone, 0x30b, v[kDecayModEnvelope]);
    connect(c, kNone, kNone, 0x30d, v[kReleaseModEnvelope]);
    connect(c, kNone, kNone, 0x30e, 1000 - std::clamp(v[kSustainModEnvelope], 0, 1000));
    connect(c, kNone, kNone, 4, std::clamp(v[kPan], -500, 500));
    connect(c, kNone, kNone, 0x105, v[kDelayVibrato]);
    connect(c, kNone, kNone, 0x104, v[kFrequencyVibrato]);
    connect(c, kLfo, kNone, kPitch, v[kVibratoToPitch]);
    connect(c, kLfo, kModWheel, kPitch, kWheelCents);
    connect(c, kModEnvelope, kNone, kPitch, v[kModEnvelopeToPitch]);
    connect(c, kKey, kNone, kPitch, 128.0 * v[kScaleTuning]);
    return c;
}

// The preset's amounts are added to the instrument's.
void addPreset(Values &values, const Values &preset, const std::array<bool, kGenerators> &set) {
    for (const int g :
         {kVibratoToPitch, kModEnvelopeToPitch, kPan, kDelayVibrato, kFrequencyVibrato, kAttackModEnvelope,
          kDecayModEnvelope, kSustainModEnvelope, kReleaseModEnvelope, kAttackVolume, kDecayVolume, kSustainVolume,
          kReleaseVolume, kAttenuation, kCoarseTune, kFineTune, kScaleTuning})
        if (set[size_t(g)])
            values[size_t(g)] += preset[size_t(g)];
}

struct Builder {
    const File &file;
    DlsCollection &out;
    Table instruments = file.table("inst", 22);
    Table instrumentBags = file.table("ibag", 4);
    Table instrumentGenerators = file.table("igen", 4);
    Table headers = file.table("shdr", 46);
    std::map<std::array<uint32_t, 3>, uint32_t> waves{}; // a sample's part (its number, start, end), to its wave
    int64_t copied = 0;

    void addInstrument(size_t index, const Values &preset, const std::array<bool, kGenerators> &presetSet,
                       DlsInstrument &to);
    bool addRegion(const Values &v, const Values &preset, DlsInstrument &to);
};

void Builder::addInstrument(size_t index, const Values &preset, const std::array<bool, kGenerators> &presetSet,
                            DlsInstrument &to) {
    if (index + 1 >= instruments.count())
        return;
    Values global = defaults();
    const size_t first = instruments.word(index, 20);
    const size_t end = instruments.word(index + 1, 20);
    for (size_t bag = first; bag < end; ++bag) {
        Values v = global;
        std::array<bool, kGenerators> set{};
        int last = -1;
        if (!readZone(instrumentBags, instrumentGenerators, bag, v, set, last))
            return;
        if (last != kSampleId) {
            if (bag == first)
                global = v;
            continue;
        }
        addPreset(v, preset, presetSet);
        addRegion(v, preset, to);
    }
}

bool Builder::addRegion(const Values &v, const Values &preset, DlsInstrument &to) {
    constexpr uint16_t kRomSample = 0x8000;
    const auto sample = size_t(v[kSampleId]);
    if (sample + 1 >= headers.count() || headers.word(sample, 44) & kRomSample)
        return false;
    DlsRegion r;
    r.keyLow = std::max(v[kKeyRange] & 0xff, preset[kKeyRange] & 0xff);
    r.keyHigh = std::min(v[kKeyRange] >> 8, preset[kKeyRange] >> 8);
    r.velocityLow = std::max(v[kVelocityRange] & 0xff, preset[kVelocityRange] & 0xff);
    r.velocityHigh = std::min(v[kVelocityRange] >> 8, preset[kVelocityRange] >> 8);
    if (r.keyLow > r.keyHigh || r.velocityLow > r.velocityHigh || r.velocityHigh <= 0)
        return false;
    const auto at = [&](size_t offset, int fine, int coarse) {
        return int64_t(headers.dword(sample, offset)) + v[size_t(fine)] + int64_t(v[size_t(coarse)]) * 32768;
    };
    const int64_t total = int64_t(file.samples.size() / 2);
    const int64_t start = at(20, kStartOffset, kStartCoarse);
    const int64_t end = std::min(at(24, kEndOffset, kEndCoarse), total);
    if (start < 0 || start >= end)
        return false;
    // Every zone could ask for its own part of a sample; no real font's come
    // to more than a few times the whole.
    if (copied > 4 * total)
        return false;
    const auto [it, added] =
        waves.try_emplace({uint32_t(sample), uint32_t(start), uint32_t(end)}, uint32_t(out.waves.size()));
    if (added) {
        DlsWave wave;
        wave.name = headers.name(sample);
        wave.rate = int(std::min(headers.dword(sample, 36), uint32_t(200000)));
        wave.samples.reserve(size_t(end - start));
        for (int64_t i = start; i < end; ++i)
            wave.samples.push_back(int16_t(readLE16(file.samples.data() + i * 2)));
        out.waves.push_back(std::move(wave));
        copied += end - start;
    }
    r.wave = it->second;
    r.keyGroup = uint16_t(v[kExclusiveClass]);
    r.hasInfo = true;
    const int original = headers.bytes[sample * headers.size + 40];
    const auto correction = int8_t(headers.bytes[sample * headers.size + 41]);
    r.info.unityNote = v[kRootKey] >= 0 && v[kRootKey] <= 127 ? v[kRootKey] : original <= 127 ? original : 60;
    // In the ranges the format gives them (its section 8.1.2).
    r.info.fineTune = std::clamp(v[kCoarseTune], -120, 120) * 100 + std::clamp(v[kFineTune], -99, 99) + correction;
    // Tenths of a decibel down. The makers' own synthesizers took off less
    // than half of it, and fonts are made for that.
    r.info.gain = -int32_t(std::clamp(v[kAttenuation], 0, 1440) * 0.4 * 65536);
    const int64_t loopStart = at(28, kLoopStartOffset, kLoopStartCoarse) - start;
    const int64_t loopEnd = at(32, kLoopEndOffset, kLoopEndCoarse) - start;
    r.info.looped = (v[kSampleModes] & 1) && loopStart >= 0 && loopEnd > loopStart && loopEnd <= end - start;
    if (r.info.looped) {
        r.info.loopStart = uint32_t(loopStart);
        r.info.loopLength = uint32_t(loopEnd - loopStart);
    }
    r.articulation = articulationOf(v);
    to.regions.push_back(std::move(r));
    return true;
}

} // namespace

Error readSoundFont(std::span<const uint8_t> data, DlsCollection &out) {
    out = DlsCollection{};
    if (data.size() < 12 || std::memcmp(data.data(), "RIFF", 4) != 0 || std::memcmp(data.data() + 8, "sfbk", 4) != 0)
        return Error::fail("Not a SoundFont file");
    File file;
    readChunks(data.subspan(12), file);
    const Table version = file.table("ifil", 4);
    if (version.count() && version.word(0, 0) != 2)
        return Error::fail("The SoundFont is of version " + std::to_string(version.word(0, 0)) + ", which isn't read");
    const Table presets = file.table("phdr", 38);
    const Table presetBags = file.table("pbag", 4);
    const Table presetGenerators = file.table("pgen", 4);
    if (file.samples.empty() || presets.count() < 2)
        return Error::fail("The SoundFont has no samples or no presets");
    Builder builder{file, out};
    for (size_t p = 0; p + 1 < presets.count(); ++p) {
        constexpr int kDrumBank = 128;
        DlsInstrument instrument;
        instrument.name = presets.name(p);
        instrument.program = presets.word(p, 20);
        const int bank = presets.word(p, 22);
        instrument.bank = bank == kDrumBank ? DlsInstrument::kDrums : uint32_t(bank) << 8;
        instrument.layered = true;
        Values global{};
        global[kKeyRange] = global[kVelocityRange] = 127 << 8;
        std::array<bool, kGenerators> globalSet{};
        const size_t first = presets.word(p, 24);
        const size_t end = presets.word(p + 1, 24);
        for (size_t bag = first; bag < end; ++bag) {
            Values v = global;
            auto set = globalSet;
            int last = -1;
            if (!readZone(presetBags, presetGenerators, bag, v, set, last))
                break;
            if (last == kInstrument)
                builder.addInstrument(size_t(v[kInstrument]), v, set, instrument);
            else if (bag == first)
                global = v, globalSet = set;
        }
        if (!instrument.regions.empty())
            out.instruments.push_back(std::move(instrument));
    }
    if (out.instruments.empty())
        return Error::fail("The SoundFont has no instruments that can be played");
    return Error::success();
}

} // namespace reluva::audio
