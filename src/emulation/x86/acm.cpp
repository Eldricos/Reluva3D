// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The structures and numbers are msacm.h's and mmreg.h's (Windows SDK);
// what each function does is from Microsoft's documentation.

#include "emulation/x86/acm.h"

#include "audio/adpcm.h"
#include "common/text.h"
#include "emulation/x86/multimedia_device.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr const char *kDll = "MSACM32.dll";

constexpr uint32_t kOk = 0;
constexpr uint32_t kInvalidHandle = 5;
constexpr uint32_t kNotSupported = 8;
constexpr uint32_t kInvalidFlag = 10;
constexpr uint32_t kInvalidParameter = 11;
constexpr uint32_t kNotPossible = 512;
constexpr uint32_t kUnprepared = 514;

constexpr uint32_t kPcm = 1;
constexpr uint32_t kMsAdpcm = 2;
constexpr uint32_t kImaAdpcm = 0x11;

constexpr uint32_t kCodec = 1; // ACMDRIVERDETAILS_SUPPORTF_*
constexpr uint32_t kConverter = 2;

// ACMSTREAMHEADER, and its status.
constexpr uint32_t kHeaderSize = 84;
constexpr uint32_t kDone = 0x10000;
constexpr uint32_t kPrepared = 0x20000;

constexpr uint32_t kOpenMessage = 0x3d4;
constexpr uint32_t kCloseMessage = 0x3d5;
constexpr uint32_t kDoneMessage = 0x3d6;

constexpr int kRates[] = {8000, 11025, 22050, 44100};

struct Driver {
    uint32_t id;
    uint32_t tag; // what it converts to and from PCM; PCM itself for the converter
    const char *shortName;
    const char *longName;
};
// The numbers are Reluva's own: programs only hand them back.
constexpr Driver kDrivers[] = {
    {0xacd001, kPcm, "PCM Converter", "Reluva PCM Converter"},
    {0xacd002, kMsAdpcm, "MS-ADPCM", "Reluva Microsoft ADPCM Codec"},
    {0xacd003, kImaAdpcm, "IMA-ADPCM", "Reluva IMA ADPCM Codec"},
};
struct Tag {
    uint32_t tag;
    uint32_t formatSize; // WAVEFORMATEX and what the tag adds
    const char *name;
};
constexpr Tag kTags[] = {{kPcm, 16, "PCM"}, {kMsAdpcm, 50, "Microsoft ADPCM"}, {kImaAdpcm, 20, "IMA ADPCM"}};

const Driver *driverOf(uint32_t idOrHandle) {
    for (const Driver &d : kDrivers)
        if (d.id == idOrHandle)
            return &d;
    return nullptr;
}
const Tag *tagOf(uint32_t tag) {
    for (const Tag &t : kTags)
        if (t.tag == tag)
            return &t;
    return nullptr;
}
bool hasTag(const Driver *driver, uint32_t tag) {
    return !driver || tag == kPcm || driver->tag == tag;
}

// A WAVEFORMATEX the program has or is given.
struct Format {
    uint32_t tag = 0;
    int channels = 0;
    int rate = 0;
    uint32_t align = 0;
    int bits = 0;
    std::vector<audio::AdpcmPredictor> predictors;

    static Format pcm(int channels, int rate, int bits) {
        return {kPcm, channels, rate, uint32_t(channels * bits / 8), bits, {}};
    }
    // With the block sizes Microsoft's description of the codecs recommends.
    static Format adpcm(uint32_t tag, int channels, int rate) {
        const uint32_t scale = tag == kMsAdpcm ? (rate * channels >= 44100   ? 4
                                                  : rate * channels >= 22050 ? 2
                                                                             : 1)
                                               : uint32_t(channels * std::max(1, rate / 11025));
        return {tag, channels, rate, 256 * scale, 4, {}};
    }
    // A kind's standard formats, by number.
    static Format standard(uint32_t tag, uint32_t index) {
        if (tag == kPcm)
            return pcm(index & 1 ? 2 : 1, kRates[index / 4], index & 2 ? 16 : 8);
        return adpcm(tag, index & 1 ? 2 : 1, kRates[index / 2]);
    }
    static uint32_t standards(uint32_t tag) { return uint32_t(std::size(kRates)) * (tag == kPcm ? 4 : 2); }

    bool read(Cpu &c, uint32_t at) {
        if (!at || !c.valid(at, 16))
            return false;
        tag = c.read16(at);
        channels = c.read16(at + 2);
        rate = int(std::min(c.read32(at + 4), 0x7fffffffu));
        align = c.read16(at + 12);
        bits = c.read16(at + 14);
        if (tag == kMsAdpcm && c.valid(at, 22) && c.read16(at + 16) >= 32 && c.valid(at, 22 + 4 * c.read16(at + 20)))
            for (uint32_t i = 0; i < c.read16(at + 20); ++i)
                predictors.emplace_back(int16_t(c.read16(at + 22 + 4 * i)), int16_t(c.read16(at + 24 + 4 * i)));
        return true;
    }
    bool valid() const {
        if (channels < 1 || channels > 2 || rate < 1 || rate > 192000)
            return false;
        if (tag == kPcm)
            return (bits == 8 || bits == 16) && align == uint32_t(channels * bits / 8);
        return tagOf(tag) && bits == 4 && blockFrames() > 1;
    }
    uint32_t blockFrames() const {
        return uint32_t(tag == kPcm       ? 1
                        : tag == kMsAdpcm ? audio::msAdpcmBlockFrames(channels, align)
                                          : audio::imaBlockFrames(channels, align));
    }
    uint32_t bytesPerSecond() const { return uint32_t(uint64_t(uint32_t(rate)) * align / blockFrames()); }
    // As much of it as `size` bytes hold.
    void write(Cpu &c, uint32_t at, uint32_t size) const {
        std::vector<uint8_t> b;
        const auto put = [&b](uint32_t v, int bytes) {
            for (int i = 0; i < bytes; ++i)
                b.push_back(uint8_t(v >> (8 * i)));
        };
        put(tag, 2);
        put(uint32_t(channels), 2);
        put(uint32_t(rate), 4);
        put(bytesPerSecond(), 4);
        put(align, 2);
        put(uint32_t(bits), 2);
        put(tagOf(tag)->formatSize - (tag == kPcm ? 16 : 18), 2);
        if (tag != kPcm)
            put(blockFrames(), 2);
        if (tag == kMsAdpcm) {
            put(uint32_t(audio::msAdpcmPredictors().size()), 2);
            for (const auto &[first, second] : audio::msAdpcmPredictors()) {
                put(uint32_t(first), 2);
                put(uint32_t(second), 2);
            }
        }
        std::copy_n(b.begin(), std::min<size_t>(size, b.size()), c.memory().data() + at);
    }
    std::string name() const {
        return text::format("%d.%03d kHz, %d Bit, %s", rate / 1000, rate % 1000, bits,
                            channels == 1 ? "Mono" : "Stereo");
    }
};

// Which driver converts one format into another; null if none does.
const Driver *converting(const Driver *driver, const Format &from, const Format &to) {
    if (!from.valid() || !to.valid())
        return nullptr;
    const uint32_t other = from.tag == kPcm ? to.tag : from.tag;
    if ((from.tag != kPcm && to.tag != kPcm) || (driver && driver->tag != other))
        return nullptr;
    // The codecs don't resample.
    if (other != kPcm && (from.rate != to.rate || from.channels != to.channels))
        return nullptr;
    const auto *found =
        std::find_if(std::begin(kDrivers), std::end(kDrivers), [&](const Driver &d) { return d.tag == other; });
    return found;
}

std::vector<int16_t> samplesOf(const uint8_t *data, size_t count, int bits) {
    std::vector<int16_t> out(count);
    for (size_t i = 0; i < count; ++i)
        out[i] = bits == 8 ? int16_t((int(data[i]) - 128) * 256) : int16_t(data[2 * i] | data[2 * i + 1] << 8);
    return out;
}

struct Stream : KernelObject {
    Format from;
    Format to;
    DeviceCallback callback;
    double phase = 0; // where the next frame comes from in the source, when resampling

    // Converts what fits; how much was read, and written.
    std::pair<uint32_t, uint32_t> convert(const uint8_t *source, uint32_t length, uint8_t *out, uint32_t room,
                                          bool wholeBlocks) {
        if (to.tag != kPcm)
            return encode(source, length, out, room, wholeBlocks);
        if (from.tag != kPcm)
            return decode(source, length, out, room, wholeBlocks);
        return resample(source, length, out, room);
    }

private:
    void writeSample(uint8_t *out, size_t index, int value) const {
        if (to.bits == 8) {
            out[index] = uint8_t((value >> 8) + 128);
            return;
        }
        out[2 * index] = uint8_t(value);
        out[2 * index + 1] = uint8_t(value >> 8);
    }

    std::pair<uint32_t, uint32_t> decode(const uint8_t *source, uint32_t length, uint8_t *out, uint32_t room,
                                         bool wholeBlocks) const {
        uint32_t blocks = length / from.align;
        if (!wholeBlocks && length % from.align)
            ++blocks;
        blocks = std::min(blocks, room / (from.blockFrames() * to.align));
        const uint32_t used = std::min(length, blocks * from.align);
        audio::Sound sound;
        const Error error =
            from.tag == kImaAdpcm
                ? audio::decodeImaAdpcm(source, used, from.channels, from.rate, from.align, 0, sound)
                : audio::decodeMsAdpcm(source, used, from.channels, from.rate, from.align, 0,
                                       from.predictors.empty() ? audio::msAdpcmPredictors() : from.predictors, sound);
        // A damaged block ends it; what's before it is as good as any.
        (void)error;
        for (size_t i = 0; i < sound.samples.size(); ++i)
            writeSample(out, i, sound.samples[i]);
        return {used, uint32_t(sound.samples.size()) * uint32_t(to.bits / 8)};
    }

    std::pair<uint32_t, uint32_t> encode(const uint8_t *source, uint32_t length, uint8_t *out, uint32_t room,
                                         bool wholeBlocks) const {
        const uint32_t blockBytes = to.blockFrames() * from.align;
        uint32_t blocks = length / blockBytes;
        if (!wholeBlocks && length % blockBytes >= from.align)
            ++blocks;
        blocks = std::min(blocks, room / to.align);
        const uint32_t frames = std::min(length / from.align, blocks * to.blockFrames());
        const std::vector<int16_t> samples = samplesOf(source, size_t(frames) * size_t(from.channels), from.bits);
        const std::vector<uint8_t> coded = to.tag == kImaAdpcm
                                               ? audio::encodeImaAdpcm(samples.data(), frames, to.channels, to.align)
                                               : audio::encodeMsAdpcm(samples.data(), frames, to.channels, to.align);
        std::copy(coded.begin(), coded.end(), out);
        return {frames * from.align, uint32_t(coded.size())};
    }

    std::pair<uint32_t, uint32_t> resample(const uint8_t *source, uint32_t length, uint8_t *out, uint32_t room) {
        const size_t frames = length / from.align;
        const auto in = size_t(from.channels);
        const std::vector<int16_t> samples = samplesOf(source, frames * in, from.bits);
        const double step = double(from.rate) / to.rate;
        uint32_t made = 0;
        for (; made < room / to.align && phase < double(frames); ++made, phase += step) {
            const auto at = size_t(phase);
            const size_t next = std::min(at + 1, frames - 1);
            const double part = phase - double(at);
            int value[2]{};
            for (size_t c = 0; c < 2; ++c) {
                const size_t channel = std::min(c, in - 1);
                value[c] =
                    int(std::lround(samples[at * in + channel] * (1 - part) + samples[next * in + channel] * part));
            }
            if (to.channels == 1)
                writeSample(out, made, (value[0] + value[1]) / 2);
            else
                for (size_t c = 0; c < 2; ++c)
                    writeSample(out, 2 * size_t(made) + c, value[c]);
        }
        const size_t used = std::min(frames, size_t(phase));
        phase -= double(used);
        return {uint32_t(used) * from.align, made * to.align};
    }
};

} // namespace

struct AudioCompression::State {
    Win32Process &process;
    DeviceMessages messages;
    std::map<uint32_t, std::shared_ptr<Stream>> streams;

    explicit State(Win32Process &p) : process(p), messages(p, "ACM callbacks") {}

    std::shared_ptr<Stream> stream(uint32_t handle) const {
        const auto found = streams.find(handle);
        return found == streams.end() ? nullptr : found->second;
    }

    static bool callBack(Cpu &c, uint32_t function, const std::vector<uint32_t> &arguments) {
        uint32_t more = 0;
        if (Error error = c.call(function, arguments, more))
            c.abort(error.message);
        return more;
    }

    // --- drivers ---

    static uint32_t driverDetails(Cpu &c) {
        constexpr uint32_t kSize = 920;
        const Driver *d = driverOf(c.arg(0));
        if (!d)
            return kInvalidHandle;
        const uint32_t at = c.arg(1);
        if (!at || !c.valid(at, 4) || c.read32(at) < 4 || !c.valid(at, std::min(c.read32(at), kSize)))
            return kInvalidParameter;
        // It's given as much as it says it has room for.
        const uint32_t size = std::min(c.read32(at), kSize);
        std::vector<uint8_t> b(kSize);
        const auto put = [&b](uint32_t offset, uint32_t v) {
            for (uint32_t i = 0; i < 4; ++i)
                b[offset + i] = uint8_t(v >> (8 * i));
        };
        const auto say = [&b](uint32_t offset, const std::string &s) {
            std::copy(s.begin(), s.end(), b.begin() + offset);
        };
        put(0, size);
        say(4, "audc");
        put(16, 0x04000000);
        put(20, 0x04000000);
        put(24, d->tag == kPcm ? kConverter : kCodec);
        put(28, d->tag == kPcm ? 1 : 2);
        say(40, d->shortName);
        say(72, d->longName);
        std::copy_n(b.begin(), size, c.memory().data() + at);
        return kOk;
    }

    static uint32_t metrics(Cpu &c) {
        const uint32_t out = c.arg(2);
        if (!out || !c.valid(out, 4))
            return kInvalidParameter;
        uint32_t answer = 0;
        switch (c.arg(1)) {
        case 1: // drivers
            answer = uint32_t(std::size(kDrivers));
            break;
        case 2: // codecs
            answer = 2;
            break;
        case 3: // converters
            answer = 1;
            break;
        case 4: // filters, disabled drivers, hardware, and the program's own of each
        case 5:
        case 6:
        case 20:
        case 21:
        case 22:
        case 23:
        case 24:
        case 51: // the largest filter's size
            break;
        case 50: // the largest format's
            answer = 50;
            break;
        case 100:   // what a driver supports
        case 101: { // and its place
            const Driver *d = driverOf(c.arg(0));
            if (!d)
                return kInvalidHandle;
            answer = c.arg(1) == 101 ? uint32_t(d - kDrivers) + 1 : d->tag == kPcm ? kConverter : kCodec;
            break;
        }
        default:
            return kNotSupported;
        }
        c.write32(out, answer);
        return kOk;
    }

    // --- formats ---

    static uint32_t supports(const Driver *d, uint32_t tag) {
        return tag == kPcm && (!d || d->tag == kPcm) ? kConverter : kCodec;
    }
    static const Driver &forTag(const Driver *d, uint32_t tag) {
        return d ? *d : *std::find_if(std::begin(kDrivers), std::end(kDrivers), [&](const Driver &e) {
            return e.tag == tag;
        });
    }

    // ACMFORMATTAGDETAILS: its size, index, tag, format's size, support, standard formats, name.
    static void writeTag(Cpu &c, uint32_t at, uint32_t index, const Tag &t, const Driver *d) {
        c.write32(at + 4, index);
        c.write32(at + 8, t.tag);
        c.write32(at + 12, t.formatSize);
        c.write32(at + 16, supports(d, t.tag));
        c.write32(at + 20, Format::standards(t.tag));
        c.writeString(at + 24, t.name, 48);
    }
    static std::vector<const Tag *> tagsOf(const Driver *d) {
        std::vector<const Tag *> out;
        for (const Tag &t : kTags)
            if (hasTag(d, t.tag))
                out.push_back(&t);
        return out;
    }
    static constexpr uint32_t kTagSize = 72;

    static uint32_t tagDetails(Cpu &c) {
        const Driver *d = driverOf(c.arg(0));
        const uint32_t at = c.arg(1);
        if (c.arg(0) && !d)
            return kInvalidHandle;
        if (!at || !c.valid(at, kTagSize) || c.read32(at) < kTagSize)
            return kInvalidParameter;
        const std::vector<const Tag *> tags = tagsOf(d);
        const uint32_t wanted = c.read32(at + 8);
        size_t found = tags.size();
        switch (c.arg(2) & 0xf) {
        case 0:
            found = c.read32(at + 4);
            break;
        case 2: // the one with the largest format, of a tag or all
            if (!wanted) {
                found =
                    size_t(std::max_element(tags.begin(), tags.end(),
                                            [](const Tag *a, const Tag *b) { return a->formatSize < b->formatSize; }) -
                           tags.begin());
                break;
            }
            [[fallthrough]];
        case 1:
            found = size_t(std::find_if(tags.begin(), tags.end(), [&](const Tag *t) { return t->tag == wanted; }) -
                           tags.begin());
            break;
        default:
            return kInvalidFlag;
        }
        if (found >= tags.size())
            return kNotPossible;
        writeTag(c, at, uint32_t(found), *tags[found], d);
        return kOk;
    }

    static uint32_t enumerateTags(Cpu &c) {
        const Driver *d = driverOf(c.arg(0));
        const uint32_t at = c.arg(1);
        if (c.arg(0) && !d)
            return kInvalidHandle;
        if (!at || !c.valid(at, kTagSize) || c.read32(at) < kTagSize || !c.arg(2))
            return kInvalidParameter;
        const uint32_t function = c.arg(2);
        const uint32_t instance = c.arg(3);
        uint32_t index = 0;
        for (const Tag *t : tagsOf(d)) {
            writeTag(c, at, index++, *t, d);
            if (!callBack(c, function, {forTag(d, t->tag).id, at, instance, supports(d, t->tag)}))
                break;
        }
        return kOk;
    }

    // ACMFORMATDETAILS: its size, index, tag, support, the format and its room, name.
    static constexpr uint32_t kFormatSize = 152;
    static void writeFormat(Cpu &c, uint32_t at, uint32_t index, const Format &f, const Driver *d) {
        c.write32(at + 4, index);
        c.write32(at + 8, f.tag);
        c.write32(at + 12, supports(d, f.tag));
        c.writeString(at + 24, f.name(), 128);
    }
    static bool validFormatDetails(Cpu &c, uint32_t at) {
        return at && c.valid(at, kFormatSize) && c.read32(at) >= kFormatSize && c.read32(at + 20) >= 16 &&
               c.read32(at + 16) && c.valid(c.read32(at + 16), c.read32(at + 20));
    }

    static uint32_t formatDetails(Cpu &c) {
        const Driver *d = driverOf(c.arg(0));
        const uint32_t at = c.arg(1);
        if (c.arg(0) && !d)
            return kInvalidHandle;
        if (!validFormatDetails(c, at))
            return kInvalidParameter;
        const uint32_t to = c.read32(at + 16);
        const uint32_t room = c.read32(at + 20);
        Format f;
        uint32_t index = 0;
        switch (c.arg(2) & 0xf) {
        case 0: {
            const uint32_t tag = c.read32(at + 8);
            index = c.read32(at + 4);
            if (!tagOf(tag) || !hasTag(d, tag))
                return kNotPossible;
            if (index >= Format::standards(tag) || room < tagOf(tag)->formatSize)
                return kInvalidParameter;
            f = Format::standard(tag, index);
            f.write(c, to, room);
            break;
        }
        case 1:
            f.read(c, to);
            if (!f.valid() || !hasTag(d, f.tag))
                return kNotPossible;
            break;
        default:
            return kInvalidFlag;
        }
        writeFormat(c, at, index, f, d);
        return kOk;
    }

    uint32_t enumerateFormats(Cpu &c) const {
        constexpr uint32_t kSameTag = 0x10000;
        constexpr uint32_t kSameChannels = 0x20000;
        constexpr uint32_t kSameRate = 0x40000;
        constexpr uint32_t kSameBits = 0x80000;
        constexpr uint32_t kConvertible = 0x100000;
        constexpr uint32_t kSuggested = 0x200000;
        const Driver *d = driverOf(c.arg(0));
        const uint32_t at = c.arg(1);
        const uint32_t function = c.arg(2);
        const uint32_t instance = c.arg(3);
        const uint32_t flags = c.arg(4);
        if (c.arg(0) && !d)
            return kInvalidHandle;
        if (!validFormatDetails(c, at) || !function)
            return kInvalidParameter;
        const uint32_t to = c.read32(at + 16);
        const uint32_t room = c.read32(at + 20);
        Format like;
        like.read(c, to);
        for (const Tag *t : tagsOf(d))
            for (uint32_t i = 0; i < Format::standards(t->tag); ++i) {
                const Format f = Format::standard(t->tag, i);
                if (room < t->formatSize || ((flags & kSameTag) && f.tag != like.tag) ||
                    ((flags & kSameChannels) && f.channels != like.channels) ||
                    ((flags & kSameRate) && f.rate != like.rate) || ((flags & kSameBits) && f.bits != like.bits) ||
                    ((flags & (kConvertible | kSuggested)) && !converting(d, like, f)))
                    continue;
                // Suggested are those that keep the wave as it is, or best.
                if ((flags & kSuggested) && (f.channels != like.channels || f.rate != like.rate || f.bits == 8))
                    continue;
                f.write(c, to, room);
                writeFormat(c, at, flags & kSuggested ? 0 : i, f, d);
                if (!callBack(c, function, {forTag(d, t->tag).id, at, instance, supports(d, t->tag)}))
                    return kOk;
            }
        return kOk;
    }

    // What a format is best converted to: PCM of 16 bits for a compressed
    // one, itself for PCM, but for what the program asks of it.
    static uint32_t suggest(Cpu &c) {
        const Driver *d = driverOf(c.arg(0));
        const uint32_t out = c.arg(2);
        const uint32_t room = c.arg(3);
        const uint32_t flags = c.arg(4);
        if (c.arg(0) && !d)
            return kInvalidHandle;
        Format from;
        Format asked;
        if (!from.read(c, c.arg(1)) || room < 16 || !c.valid(out, room) || !asked.read(c, out))
            return kInvalidParameter;
        if (!from.valid())
            return kNotPossible;
        const int channels = flags & 0x20000 ? asked.channels : from.channels;
        const int rate = flags & 0x40000 ? asked.rate : from.rate;
        uint32_t tag = kPcm;
        if (flags & 0x10000)
            tag = asked.tag;
        else if (d && from.tag == kPcm)
            tag = d->tag;
        const int bits = flags & 0x80000 ? asked.bits : tag != kPcm ? 4 : from.tag == kPcm ? from.bits : 16;
        if (!tagOf(tag) || channels < 1 || channels > 2 || rate < 1)
            return kNotPossible;
        Format to = tag == kPcm ? Format::pcm(channels, rate, bits) : Format::adpcm(tag, channels, rate);
        if (to.bits != bits || !converting(d, from, to))
            return kNotPossible;
        if (room < tagOf(tag)->formatSize)
            return kInvalidParameter;
        to.write(c, out, room);
        return kOk;
    }

    // --- streams ---

    uint32_t open(Cpu &c) {
        // acmStreamOpen(where, driver, from, to, filter, callback, instance, flags)
        constexpr uint32_t kQuery = 1;
        constexpr uint32_t kAsync = 2;
        const uint32_t out = c.arg(0);
        const uint32_t flags = c.arg(7);
        const Driver *d = driverOf(c.arg(1));
        if (c.arg(1) && !d)
            return kInvalidHandle;
        auto s = std::make_shared<Stream>();
        if (!s->from.read(c, c.arg(2)) || !s->to.read(c, c.arg(3)))
            return kInvalidParameter;
        if (c.arg(4) || !converting(d, s->from, s->to))
            return kNotPossible;
        if (flags & kQuery)
            return kOk;
        if (!out || !c.valid(out, 4) || (flags & kAsync && !s->callback.set(flags & 0x70000, c.arg(5), c.arg(6))))
            return kInvalidParameter;
        const uint32_t handle = process.addHandle(s);
        streams.emplace(handle, s);
        c.write32(out, handle);
        if (s->callback.kind) {
            messages.start(c);
            messages.post(c, s->callback, handle, kOpenMessage);
        }
        return kOk;
    }

    // How large the other side's buffer has to be for one side's.
    uint32_t size(Cpu &c) const {
        const auto s = stream(c.arg(0));
        if (!s)
            return kInvalidHandle;
        const uint64_t bytes = c.arg(1);
        if (!bytes || !c.arg(2) || !c.valid(c.arg(2), 4))
            return kInvalidParameter;
        c.write32(c.arg(2), 0);
        const uint32_t query = c.arg(3) & 0xf;
        if (query > 1)
            return kInvalidFlag;
        const uint64_t fromFrames = s->from.blockFrames();
        const uint64_t toFrames = s->to.blockFrames();
        const auto fromRate = uint64_t(s->from.rate);
        const auto toRate = uint64_t(s->to.rate);
        const auto up = [](uint64_t a, uint64_t b) { return (a + b - 1) / b; };
        uint64_t answer = 0;
        if (query == 0) {
            const uint64_t frames = up(up(bytes, s->from.align) * fromFrames * toRate, fromRate);
            answer = up(frames, toFrames) * s->to.align;
        } else {
            const uint64_t frames = bytes / s->to.align * toFrames * fromRate / toRate;
            answer = frames / fromFrames * s->from.align;
        }
        if (!answer || answer > 0xffffffff)
            return kNotPossible;
        c.write32(c.arg(2), uint32_t(answer));
        return kOk;
    }

    uint32_t prepare(Cpu &c, bool on) const {
        const uint32_t at = c.arg(1);
        if (!stream(c.arg(0)))
            return kInvalidHandle;
        if (!at || !c.valid(at, kHeaderSize) || c.read32(at) < kHeaderSize)
            return kInvalidParameter;
        const uint32_t status = c.read32(at + 4);
        if (!on && !(status & kPrepared))
            return kUnprepared;
        if (!on)
            c.write32(at + 4, status & ~kPrepared);
        else if (!(status & kPrepared))
            c.write32(at + 4, kPrepared);
        return kOk;
    }

    uint32_t convert(Cpu &c) {
        constexpr uint32_t kBlockAlign = 0x4;
        constexpr uint32_t kStart = 0x10;
        constexpr uint32_t kEnd = 0x20;
        const auto s = stream(c.arg(0));
        const uint32_t at = c.arg(1);
        const uint32_t flags = c.arg(2);
        if (!s)
            return kInvalidHandle;
        if (!at || !c.valid(at, kHeaderSize) || c.read32(at) < kHeaderSize)
            return kInvalidParameter;
        if (!(c.read32(at + 4) & kPrepared))
            return kUnprepared;
        const uint32_t source = c.read32(at + 12);
        const uint32_t length = c.read32(at + 16);
        const uint32_t out = c.read32(at + 28);
        const uint32_t room = c.read32(at + 32);
        if (!c.valid(source, length) || !c.valid(out, room))
            return kInvalidParameter;
        if (flags & kStart)
            s->phase = 0;
        uint8_t *memory = c.memory().data();
        const auto [used, made] =
            s->convert(memory + source, length, memory + out, room, (flags & kBlockAlign) && !(flags & kEnd));
        c.write32(at + 20, used);
        c.write32(at + 36, made);
        c.write32(at + 4, c.read32(at + 4) | kDone);
        if (s->callback.kind)
            messages.post(c, s->callback, c.arg(0), kDoneMessage, at);
        return kOk;
    }

    uint32_t close(Cpu &c) {
        const auto s = stream(c.arg(0));
        if (!s)
            return kInvalidHandle;
        streams.erase(c.arg(0));
        if (s->callback.kind)
            messages.post(c, s->callback, c.arg(0), kCloseMessage);
        process.closeHandle(c.arg(0));
        return kOk;
    }

    void provide();
};

void AudioCompression::State::provide() {
    const auto add = [this](const char *name, int arguments, Cpu::Native function) {
        process.provideStdcall(kDll, name, arguments, std::move(function));
    };
    add("acmGetVersion", 0, [](Cpu &) { return 0x04000000u; });
    add("acmMetrics", 3, [](Cpu &c) { return metrics(c); });
    add("acmDriverEnum", 3, [](Cpu &c) {
        const uint32_t function = c.arg(0);
        const uint32_t instance = c.arg(1);
        if (!function)
            return kInvalidParameter;
        for (const Driver &d : kDrivers)
            if (!callBack(c, function, {d.id, instance, d.tag == kPcm ? kConverter : kCodec}))
                break;
        return kOk;
    });
    // A driver's ID serves as its handle.
    add("acmDriverID", 3, [this](Cpu &c) {
        const auto s = stream(c.arg(0));
        const Driver *d = s ? converting(nullptr, s->from, s->to) : driverOf(c.arg(0));
        if (!d)
            return kInvalidHandle;
        if (!c.arg(1) || !c.valid(c.arg(1), 4))
            return kInvalidParameter;
        c.write32(c.arg(1), d->id);
        return kOk;
    });
    add("acmDriverOpen", 3, [](Cpu &c) {
        if (!driverOf(c.arg(1)))
            return kInvalidHandle;
        if (!c.arg(0) || !c.valid(c.arg(0), 4))
            return kInvalidParameter;
        c.write32(c.arg(0), c.arg(1));
        return kOk;
    });
    add("acmDriverClose", 2, [](Cpu &c) { return driverOf(c.arg(0)) ? kOk : kInvalidHandle; });
    add("acmDriverDetailsA", 3, [](Cpu &c) { return driverDetails(c); });
    // Drivers of the program's own, another order of them, and messages to them.
    for (const auto &[name, arguments] :
         {std::pair("acmDriverAddA", 5), std::pair("acmDriverRemove", 2), std::pair("acmDriverPriority", 3),
          std::pair("acmDriverMessage", 4), std::pair("acmStreamMessage", 4), std::pair("acmFormatChooseA", 1)})
        add(name, arguments, [](Cpu &) { return kNotSupported; });

    add("acmFormatTagDetailsA", 3, [](Cpu &c) { return tagDetails(c); });
    add("acmFormatTagEnumA", 5, [](Cpu &c) { return enumerateTags(c); });
    add("acmFormatDetailsA", 3, [](Cpu &c) { return formatDetails(c); });
    add("acmFormatEnumA", 5, [this](Cpu &c) { return enumerateFormats(c); });
    add("acmFormatSuggest", 5, [](Cpu &c) { return suggest(c); });
    // No filters: none is found, and there's nothing to go through.
    for (const auto &[name, arguments] :
         {std::pair("acmFilterTagDetailsA", 3), std::pair("acmFilterDetailsA", 3), std::pair("acmFilterChooseA", 1)})
        add(name, arguments, [](Cpu &) { return kNotPossible; });
    for (const char *name : {"acmFilterTagEnumA", "acmFilterEnumA"})
        add(name, 5, [](Cpu &) { return kOk; });

    add("acmStreamOpen", 8, [this](Cpu &c) { return open(c); });
    add("acmStreamClose", 2, [this](Cpu &c) { return close(c); });
    add("acmStreamSize", 4, [this](Cpu &c) { return size(c); });
    add("acmStreamPrepareHeader", 3, [this](Cpu &c) { return prepare(c, true); });
    add("acmStreamUnprepareHeader", 3, [this](Cpu &c) { return prepare(c, false); });
    add("acmStreamConvert", 3, [this](Cpu &c) { return convert(c); });
    // Every conversion is done by the time it's asked for returns.
    add("acmStreamReset", 2, [this](Cpu &c) { return stream(c.arg(0)) ? kOk : kInvalidHandle; });
}

AudioCompression::AudioCompression(Win32Process &process) : _s(std::make_unique<State>(process)) {
    _s->provide();
}

AudioCompression::~AudioCompression() = default;

} // namespace reluva::x86
