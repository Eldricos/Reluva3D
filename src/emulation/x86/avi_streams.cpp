// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/avi_streams.h"

#include "video/avi.h"

#include <algorithm>
#include <functional>
#include <limits>
#include <utility>

namespace reluva::x86 {

namespace {

using avi::fourcc;
using Bytes = std::vector<uint8_t>;

uint32_t le32(const Bytes &b, size_t at) {
    return at + 4 <= b.size()
               ? uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24
               : 0;
}
uint16_t le16(const Bytes &b, size_t at) {
    return at + 2 <= b.size() ? uint16_t(b[at] | b[at + 1] << 8) : uint16_t(0);
}

struct Riff {
    uint32_t code = 0; // a list's type for a list
    bool list = false;
    size_t at = 0; // its contents
    size_t size = 0;
};

// Each chunk from `at` to `end`; one that says it goes on past it ends there.
void eachChunk(const Bytes &b, size_t at, size_t end, const std::function<void(const Riff &)> &use) {
    while (at + 8 <= end) {
        Riff r;
        r.code = le32(b, at);
        r.at = at + 8;
        r.size = std::min<size_t>(le32(b, at + 4), end - r.at);
        at = r.at + r.size + (r.size & 1);
        if ((r.code == fourcc("LIST") || r.code == fourcc("RIFF")) && r.size >= 4) {
            r.list = true;
            r.code = le32(b, r.at);
            r.at += 4;
            r.size -= 4;
        }
        use(r);
    }
}

Bytes contents(const Bytes &b, const Riff &r) {
    return {b.begin() + ptrdiff_t(r.at), b.begin() + ptrdiff_t(r.at + r.size)};
}

// The stream a chunk's code is for ("01wb"), or -1.
int streamOf(uint32_t code) {
    const int tens = int(code & 0xff) - '0';
    const int ones = int(code >> 8 & 0xff) - '0';
    return tens >= 0 && tens <= 9 && ones >= 0 && ones <= 9 ? 10 * tens + ones : -1;
}
// Whether it's of the stream's data, not a change of palette or an index.
bool isData(uint32_t code) {
    return streamOf(code) >= 0 && code >> 16 != (uint32_t('p') | uint32_t('c') << 8);
}

// What a header may leave to the format: the size and rate of samples.
void complete(AviStream &s, uint32_t microsPerFrame) {
    const uint16_t blockAlign = le16(s.format, 12); // WAVEFORMAT's
    const bool sound = s.type == fourcc("auds");
    if (sound && !s.sampleSize && le16(s.format, 0) == 1 /* PCM */)
        s.sampleSize = blockAlign;
    if (s.type == fourcc("vids"))
        s.sampleSize = 0; // uncompressed films have some written, and a frame in each chunk still
    if (!s.rate || !s.scale) {
        s.scale = sound ? std::max<uint32_t>(blockAlign, 1) : microsPerFrame;
        s.rate = sound ? le32(s.format, 8) : 1000000;
    }
}

struct Reader {
    const std::shared_ptr<const Bytes> file;
    AviContents &out;
    std::vector<std::shared_ptr<AviStream>> streams;
    std::vector<std::pair<uint32_t, bool>> index; // each entry's code, and if it's a key frame

    void header(const Riff &list) {
        const Bytes &b = *file;
        eachChunk(b, list.at, list.at + list.size, [&](const Riff &r) {
            if (r.code == fourcc("avih") && r.size >= 40) {
                out.microsPerFrame = le32(b, r.at);
                out.maxBytesPerSecond = le32(b, r.at + 4);
                out.flags = le32(b, r.at + 12);
                out.suggestedBuffer = le32(b, r.at + 28);
                out.width = le32(b, r.at + 32);
                out.height = le32(b, r.at + 36);
            } else if (r.list && r.code == fourcc("strl")) {
                stream(r);
            }
        });
    }
    void stream(const Riff &list) {
        const Bytes &b = *file;
        const auto s = std::make_shared<AviStream>();
        s->file = file;
        eachChunk(b, list.at, list.at + list.size, [&](const Riff &r) {
            if (r.code == fourcc("strh") && r.size >= 48) {
                s->type = le32(b, r.at);
                s->handler = le32(b, r.at + 4);
                s->flags = le32(b, r.at + 8);
                s->priority = le16(b, r.at + 12);
                s->language = le16(b, r.at + 14);
                s->initialFrames = le32(b, r.at + 16);
                s->scale = le32(b, r.at + 20);
                s->rate = le32(b, r.at + 24);
                s->start = int32_t(le32(b, r.at + 28));
                s->suggestedBuffer = le32(b, r.at + 36);
                s->quality = le32(b, r.at + 40);
                s->sampleSize = le32(b, r.at + 44);
                // Its frame is in short numbers, or in a header of 64 bytes, long ones.
                for (size_t i = 0; i < 4 && r.size >= 56; ++i)
                    s->frame[i] =
                        r.size >= 64 ? int32_t(le32(b, r.at + 48 + 4 * i)) : int16_t(le16(b, r.at + 48 + 2 * i));
            } else if (r.code == fourcc("strf")) {
                s->format = contents(b, r);
            } else if (r.code == fourcc("strn")) {
                const Bytes text = contents(b, r);
                s->name.assign(text.begin(), std::find(text.begin(), text.end(), uint8_t(0)));
            } else if (!r.list) {
                s->extra.emplace(r.code, contents(b, r));
            }
        });
        streams.push_back(s);
    }
    void movie(const Riff &list) {
        eachChunk(*file, list.at, list.at + list.size, [&](const Riff &r) {
            if (r.list && r.code == fourcc("rec "))
                eachChunk(*file, r.at, r.at + r.size, [&](const Riff &inner) { data(inner); });
            else
                data(r);
        });
    }
    void data(const Riff &r) {
        if (!r.list && isData(r.code) && size_t(streamOf(r.code)) < streams.size())
            streams[size_t(streamOf(r.code))]->chunks.push_back({r.at, uint32_t(r.size), false});
    }
    // The index's entries are in the order of the chunks, so a stream's
    // are matched by their numbers: its offsets aren't needed, which some
    // files count from the file's start and others from the list's.
    void keys() {
        for (const auto &s : streams)
            for (size_t i = 0; i < s->chunks.size(); ++i)
                s->chunks[i].key = s->type != fourcc("vids") || i == 0;
        std::vector<size_t> next(streams.size());
        for (const auto &[code, key] : index) {
            const size_t n = isData(code) ? size_t(streamOf(code)) : streams.size();
            if (n < streams.size() && next[n] < streams[n]->chunks.size())
                if (AviStream::Chunk &chunk = streams[n]->chunks[next[n]++]; key)
                    chunk.key = true;
        }
    }
    void film(const Riff &riff) {
        const Bytes &b = *file;
        eachChunk(b, riff.at, riff.at + riff.size, [&](const Riff &r) {
            if (r.list && r.code == fourcc("hdrl")) {
                header(r);
            } else if (r.list && r.code == fourcc("movi")) {
                movie(r);
            } else if (r.list && r.code == fourcc("INFO")) {
                eachChunk(b, r.at, r.at + r.size, [&](const Riff &text) { extra(text); });
            } else if (r.code == fourcc("idx1")) {
                for (size_t at = r.at; at + 16 <= r.at + r.size; at += 16)
                    index.emplace_back(le32(b, at), (le32(b, at + 4) & 0x10) != 0); // AVIIF_KEYFRAME
            } else {
                extra(r);
            }
        });
    }
    void extra(const Riff &r) const {
        if (!r.list)
            out.extra.emplace(r.code, contents(*file, r));
    }
    void wave(const Riff &riff) {
        const auto s = std::make_shared<AviStream>();
        s->file = file;
        s->type = fourcc("auds");
        eachChunk(*file, riff.at, riff.at + riff.size, [&](const Riff &r) {
            if (r.code == fourcc("fmt "))
                s->format = contents(*file, r);
            else if (r.code == fourcc("data"))
                s->chunks.push_back({r.at, uint32_t(r.size), true});
            else
                extra(r);
        });
        s->sampleSize = le16(s->format, 12);
        if (s->sampleSize)
            streams.push_back(s);
    }
};

} // namespace

int32_t AviStream::length() const {
    if (!sampleSize)
        return int32_t(chunks.size());
    uint64_t bytes = 0;
    for (const Chunk &c : chunks)
        bytes += c.size;
    return int32_t(std::min<uint64_t>(bytes / sampleSize, std::numeric_limits<int32_t>::max()));
}

int32_t AviStream::sampleAt(int32_t ms) const {
    return scale ? int32_t(int64_t(ms) * rate / (int64_t(scale) * 1000)) : 0;
}

int32_t AviStream::timeOf(int32_t sample) const {
    if (!rate)
        return 0;
    // The whole seconds apart, as a damaged header's numbers may be any.
    const int64_t units = int64_t(sample) * scale;
    const int64_t seconds = std::clamp<int64_t>(units / rate, -1000000, 1000000);
    return int32_t(seconds * 1000 + (units % rate * 1000 + rate - 1) / rate);
}

std::vector<uint8_t> AviStream::read(int32_t from, int32_t samples, int32_t &took) const {
    took = 0;
    std::vector<uint8_t> data;
    const int64_t first = int64_t(from) - start;
    if (first < 0 || first >= length() || !samples)
        return data;
    if (!sampleSize) {
        const Chunk &c = chunks[size_t(first)];
        took = 1;
        data.assign(file->begin() + ptrdiff_t(c.at), file->begin() + ptrdiff_t(c.at + c.size));
        return data;
    }
    uint64_t skip = uint64_t(first) * sampleSize;
    uint64_t wanted = uint64_t(std::min<int64_t>(samples < 0 ? length() : samples, length() - first)) * sampleSize;
    for (const Chunk &c : chunks) {
        if (skip >= c.size) {
            skip -= c.size;
            continue;
        }
        const uint64_t n = std::min<uint64_t>(c.size - skip, wanted);
        const auto begin = file->begin() + ptrdiff_t(c.at + skip);
        data.insert(data.end(), begin, begin + ptrdiff_t(n));
        skip = 0;
        wanted -= n;
        // A sample may be split between two chunks: then the next is needed too.
        if (!wanted || (samples < 0 && data.size() >= sampleSize))
            break;
    }
    took = int32_t(data.size() / sampleSize);
    data.resize(size_t(took) * sampleSize);
    return data;
}

bool AviContents::read(std::vector<uint8_t> bytes) {
    *this = {};
    const auto file = std::make_shared<const Bytes>(std::move(bytes));
    Reader reader{file, *this, {}, {}};
    eachChunk(*file, 0, file->size(), [&](const Riff &r) {
        if (!r.list)
            return;
        if (r.code == fourcc("AVI ") || r.code == fourcc("AVIX")) // the second, a long film's further parts
            reader.film(r);
        else if (r.code == fourcc("WAVE"))
            reader.wave(r);
    });
    reader.keys();
    for (const auto &s : reader.streams) {
        complete(*s, microsPerFrame);
        streams.push_back(s);
    }
    return !streams.empty();
}

} // namespace reluva::x86
