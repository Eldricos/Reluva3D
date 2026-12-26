// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// binkw32.dll's calls, as RAD's Bink SDK documents them, on Reluva's own
// decoder.

#include "emulation/x86/bink.h"

#include "audio/mixer.h"
#include "emulation/x86/win32.h"
#include "video/bink.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr const char *kDll = "binkw32.dll";
// The BINK structure's fields the programs read; the rest is left zero.
constexpr uint32_t kWidth = 0x0;
constexpr uint32_t kHeight = 0x4;
constexpr uint32_t kFrames = 0x8;
constexpr uint32_t kFrameNum = 0xc;
constexpr uint32_t kStructSize = 0x100;
// BinkCopyToBuffer's flags above the surface type.
constexpr uint32_t kTypeMask = 0x0fffffff;
// Direct3D 9's formats, as D3DSURFACE_DESC holds them.
constexpr uint32_t kR8G8B8 = 20;
constexpr uint32_t kA8R8G8B8 = 21;
constexpr uint32_t kX8R8G8B8 = 22;
constexpr uint32_t kR5G6B5 = 23;
constexpr uint32_t kX1R5G5B5 = 24;
constexpr uint32_t kA1R5G5B5 = 25;
constexpr uint32_t kA4R4G4B4 = 26;
constexpr uint32_t kYuy2Format = 0x32595559; // "YUY2"
constexpr uint32_t kUyvyFormat = 0x59565955; // "UYVY"
constexpr uint32_t kGetDesc = 12;            // IDirect3DSurface9's, after IUnknown's 3 and the resource's 8
constexpr uint32_t kDescSize = 32;           // D3DSURFACE_DESC
constexpr int kNormalVolume = 32768;         // BinkSetVolume's 1.0

uint32_t bytesPerPixel(uint32_t type) {
    switch (type) {
    case Bink::k24:
    case Bink::k24R:
        return 3;
    case Bink::k32:
    case Bink::k32R:
    case Bink::k32A:
    case Bink::k32Ra:
        return 4;
    case Bink::k4444:
    case Bink::k5551:
    case Bink::k555:
    case Bink::k565:
    case Bink::kYuy2:
    case Bink::kUyvy:
        return 2;
    default:
        return 0;
    }
}

// An RGBA pixel in one of the RGB surface types.
void put(uint8_t *to, uint32_t type, const uint8_t *rgba) {
    const uint32_t r = rgba[0];
    const uint32_t g = rgba[1];
    const uint32_t b = rgba[2];
    const uint32_t a = rgba[3];
    auto word = [&](uint32_t v) { to[0] = uint8_t(v), to[1] = uint8_t(v >> 8); };
    switch (type) {
    case Bink::k24:
        to[0] = uint8_t(b), to[1] = uint8_t(g), to[2] = uint8_t(r);
        break;
    case Bink::k24R:
        to[0] = uint8_t(r), to[1] = uint8_t(g), to[2] = uint8_t(b);
        break;
    case Bink::k32:
    case Bink::k32A:
        to[0] = uint8_t(b), to[1] = uint8_t(g), to[2] = uint8_t(r), to[3] = uint8_t(type == Bink::k32A ? a : 255);
        break;
    case Bink::k32R:
    case Bink::k32Ra:
        to[0] = uint8_t(r), to[1] = uint8_t(g), to[2] = uint8_t(b), to[3] = uint8_t(type == Bink::k32Ra ? a : 255);
        break;
    case Bink::k4444:
        word((a >> 4) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | b >> 4);
        break;
    case Bink::k5551:
    case Bink::k555:
        word((type == Bink::k5551 ? (a >> 7) << 15 : 0x8000u) | (r >> 3) << 10 | (g >> 3) << 5 | b >> 3);
        break;
    case Bink::k565:
        word((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
        break;
    default:
        break;
    }
}

struct Movie {
    bink::Movie movie;
    uint32_t address = 0;            // the BINK structure, in the program's memory
    uint32_t current = 1;            // the frame shown next, from 1, as FrameNum
    std::optional<uint32_t> startMs; // when frame 1 is due, by the process's clock
    std::shared_ptr<audio::SoundStream> sound;
    audio::SoundHandle playing = audio::kNoSound;
    std::vector<int16_t> samples;
    std::vector<uint8_t> rgba; // the last frame decoded, converted when first copied
    int rgbaOf = -1;           // the frame it holds

    double frameMs() const { return 1000.0 * movie.rateDenominator() / std::max(1u, movie.rateNumerator()); }
};

} // namespace

struct Bink::State {
    Win32Process &process;
    audio::Mixer *mixer;
    std::mutex lock; // the program decodes on one thread and copies on another
    std::map<uint32_t, std::unique_ptr<Movie>> movies;
    uint32_t soundParam = 0; // BinkSetSoundSystem's: none, no sound

    State(Win32Process &p, audio::Mixer *m) : process(p), mixer(m) {}

    Movie *find(uint32_t bink) {
        const auto it = movies.find(bink);
        return it == movies.end() ? nullptr : it->second.get();
    }

    void writeFrameNum(Cpu &c, const Movie &m) { c.write32(m.address + kFrameNum, m.current); }

    bool readFile(const std::string &name, std::vector<uint8_t> &out) {
        const uint32_t handle = process.openFile(name, "rb");
        Win32Process::OpenFile *f = handle ? process.file(handle) : nullptr;
        if (!f)
            return false;
        std::FILE *file = f->file;
        std::fseek(file, 0, SEEK_END);
        const long size = std::ftell(file);
        std::fseek(file, 0, SEEK_SET);
        out.resize(size > 0 ? size_t(size) : 0);
        const bool ok = size >= 0 && std::fread(out.data(), 1, out.size(), file) == out.size();
        process.closeFile(handle);
        return ok;
    }

    uint32_t open(Cpu &c, uint32_t namePointer) {
        // Only a file's name is taken: the flags that open other sources
        // (a handle, memory) are left to come with a program that uses them.
        const std::string name = c.string(namePointer, 260);
        std::vector<uint8_t> file;
        if (!readFile(name, file))
            return 0;
        auto m = std::make_unique<Movie>();
        if (m->movie.open(std::move(file)) || !m->movie.frameCount())
            return 0;
        m->address = process.memory().alloc(kStructSize);
        if (!m->address)
            return 0;
        c.write32(m->address + kWidth, uint32_t(m->movie.width()));
        c.write32(m->address + kHeight, uint32_t(m->movie.height()));
        c.write32(m->address + kFrames, m->movie.frameCount());
        writeFrameNum(c, *m);
        if (mixer && soundParam && m->movie.audioRate() > 0) {
            m->sound = std::make_shared<audio::SoundStream>(m->movie.audioRate(), m->movie.audioChannels());
            m->playing = mixer->playStream(m->sound, audio::SoundType::kEffects);
        }
        const uint32_t address = m->address;
        movies.emplace(address, std::move(m));
        return address;
    }

    void close(uint32_t bink) {
        Movie *m = find(bink);
        if (!m)
            return;
        if (m->playing != audio::kNoSound)
            mixer->stop(m->playing);
        process.memory().free(m->address);
        movies.erase(bink);
    }

    // Frame `current` decoded, from the last decoded or the start.
    void decode(Movie &m) {
        const int wanted = int(m.current) - 1;
        if (m.movie.frameNumber() > wanted)
            m.movie.rewind();
        while (m.movie.frameNumber() < wanted) {
            bool more = true;
            m.samples.clear();
            if (m.movie.nextFrame(more, m.sound ? &m.samples : nullptr) || !more)
                return;
            if (m.sound && !m.samples.empty())
                m.sound->push(m.samples.data(), m.samples.size());
        }
    }

    // Due: whether frame `current` may be shown.
    bool due(Movie &m) const {
        const uint32_t now = process.milliseconds();
        if (!m.startMs)
            m.startMs = now;
        const double at = *m.startMs + m.frameMs() * (m.current - 1);
        return double(now) >= at;
    }

    void next(Cpu &c, Movie &m) {
        if (m.current < m.movie.frameCount()) {
            ++m.current;
        } else {
            // Round to frame 1, which is due a frame after the last.
            m.current = 1;
            if (m.startMs)
                *m.startMs += uint32_t(m.frameMs() * m.movie.frameCount() + 0.5);
        }
        writeFrameNum(c, m);
    }

    // The surface type of an IDirect3DSurface9, by its format (GetDesc).
    uint32_t surfaceType(Cpu &c, uint32_t surface) {
        if (!c.valid(surface, 4) || !c.valid(c.read32(surface) + 4 * kGetDesc, 4))
            return kUnknown;
        const uint32_t desc = process.memory().alloc(kDescSize);
        if (!desc)
            return kUnknown;
        uint32_t result = 1;
        const Error e = c.call(c.read32(c.read32(surface) + 4 * kGetDesc), {surface, desc}, result);
        const uint32_t format = c.read32(desc);
        process.memory().free(desc);
        if (e || result != 0)
            return kUnknown;
        switch (format) {
        case kR8G8B8:
            return k24;
        case kA8R8G8B8:
            return k32A;
        case kX8R8G8B8:
            return k32;
        case kR5G6B5:
            return k565;
        case kX1R5G5B5:
            return k555;
        case kA1R5G5B5:
            return k5551;
        case kA4R4G4B4:
            return k4444;
        case kYuy2Format:
            return kYuy2;
        case kUyvyFormat:
            return kUyvy;
        default:
            return kUnknown;
        }
    }

    uint32_t copy(Cpu &c, Movie &m, uint32_t dest, uint32_t pitch, uint32_t destHeight, uint32_t x, uint32_t y,
                  uint32_t flags) {
        const uint32_t type = flags & kTypeMask;
        const uint32_t bytes = bytesPerPixel(type);
        if (!bytes || m.movie.frameNumber() < 0)
            return 1;
        const uint32_t width = uint32_t(m.movie.width());
        const uint32_t rows = std::min<uint32_t>(uint32_t(m.movie.height()), destHeight > y ? destHeight - y : 0);
        const bool yuv = type == kYuy2 || type == kUyvy;
        if (!yuv && m.rgbaOf != m.movie.frameNumber()) {
            m.movie.toRgba(m.rgba, bink::Movie::Rgb::kBinkw32);
            m.rgbaOf = m.movie.frameNumber();
        }
        for (uint32_t row = 0; row < rows; ++row) {
            const uint64_t at = uint64_t(dest) + uint64_t(y + row) * pitch + uint64_t(x) * bytes;
            const uint64_t span = yuv ? uint64_t(width + 1) / 2 * 4 : uint64_t(width) * bytes;
            if (at > 0xffffffffu || !c.valid(uint32_t(at), span))
                return 1;
            uint8_t *to = c.pixels() + at;
            if (yuv) {
                const uint8_t *luma = m.movie.decodedPlane(0).data() + size_t(row) * size_t(m.movie.pitch(0));
                const size_t chromaRow = size_t(row / 2) * size_t(m.movie.pitch(1));
                const uint8_t *u = m.movie.decodedPlane(1).data() + chromaRow;
                const uint8_t *v = m.movie.decodedPlane(2).data() + chromaRow;
                for (uint32_t px = 0; px < width; px += 2, to += 4) {
                    const uint8_t y0 = luma[px];
                    const uint8_t y1 = px + 1 < width ? luma[px + 1] : y0;
                    if (type == kYuy2)
                        to[0] = y0, to[1] = u[px / 2], to[2] = y1, to[3] = v[px / 2];
                    else
                        to[0] = u[px / 2], to[1] = y0, to[2] = v[px / 2], to[3] = y1;
                }
                continue;
            }
            const uint8_t *from = m.rgba.data() + size_t(row) * width * 4;
            for (uint32_t px = 0; px < width; ++px, to += bytes, from += 4)
                put(to, type, from);
        }
        return 0;
    }
};

Bink::Bink(Win32Process &process, audio::Mixer *mixer) : _s(std::make_unique<State>(process, mixer)) {
    State *s = _s.get();
    process.provideStdcall(kDll, "_BinkOpen@8", 2, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        return s->open(c, c.arg(0));
    });
    process.provideStdcall(kDll, "_BinkClose@4", 1, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        s->close(c.arg(0));
        return 0u;
    });
    process.provideStdcall(kDll, "_BinkWait@4", 1, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        Movie *m = s->find(c.arg(0));
        return m && !s->due(*m) ? 1u : 0u;
    });
    process.provideStdcall(kDll, "_BinkDoFrame@4", 1, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        if (Movie *m = s->find(c.arg(0)))
            s->decode(*m);
        return 0u;
    });
    process.provideStdcall(kDll, "_BinkNextFrame@4", 1, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        if (Movie *m = s->find(c.arg(0)))
            s->next(c, *m);
        return 0u;
    });
    process.provideStdcall(kDll, "_BinkCopyToBuffer@28", 7, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        Movie *m = s->find(c.arg(0));
        return m ? s->copy(c, *m, c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), c.arg(6)) : 1u;
    });
    process.provideStdcall(kDll, "_BinkSetVolume@12", 3, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        Movie *m = s->find(c.arg(0));
        if (m && m->playing != audio::kNoSound) {
            // Above 1.0 is louder than the mixer plays.
            const int volume = std::clamp(int32_t(c.arg(2)), 0, kNormalVolume);
            s->mixer->setVolume(m->playing, volume * audio::kMaxVolume / kNormalVolume);
        }
        return 0u;
    });
    // The program names the sound system by BinkOpenDirectSound's address
    // and gives its DirectSound object; the movies' sound goes to the mixer
    // whatever it gives, but none at all with 0.
    process.provideStdcall(kDll, "_BinkSetSoundSystem@8", 2, [s](Cpu &c) {
        const std::lock_guard<std::mutex> hold(s->lock);
        s->soundParam = c.arg(1);
        return 1u;
    });
    process.provideStdcall(kDll, "_BinkOpenDirectSound@4", 1, [](Cpu &) { return 0u; });
    process.provideStdcall(kDll, "_BinkDX9SurfaceType@4", 1, [s](Cpu &c) { return s->surfaceType(c, c.arg(0)); });
}

Bink::~Bink() = default;

} // namespace reluva::x86
