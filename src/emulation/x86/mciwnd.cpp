// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/mciwnd.h"

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/stream.h"
#include "video/avi.h"

#include <algorithm>
#include <map>
#include <vector>

namespace reluva::x86 {

namespace {

// Message and command numbers as vfw.h and mmsystem.h give them.
enum : uint32_t {
    kWmDestroy = 0x02,
    kWmPaint = 0x0f,
    kWmUser = 0x400,
    kMciwndmGetPosition = kWmUser + 102,
    kMciwndmGetStart = kWmUser + 103,
    kMciwndmGetLength = kWmUser + 104,
    kMciwndmGetEnd = kWmUser + 105,
    kMciwndmGetMode = kWmUser + 106,
    kMciwndmOpen = kWmUser + 153,
    kMciClose = 0x804,
    kMciPlay = 0x806,
    kMciSeek = 0x807,
    kMciStop = 0x808,
    kMciPause = 0x809,
    kMciResume = 0x855,
};

// MCI's modes, which MCIWNDM_GETMODE answers with.
enum : uint32_t {
    kModeNotReady = 524,
    kModeStop = 525,
    kModePlay = 526,
    kModePause = 529,
};

// The errors MCIWNDM_OPEN gives: MCIERR_FILE_NOT_FOUND, MCIERR_INVALID_FILE.
constexpr uint32_t kFileNotFound = 275;
constexpr uint32_t kInvalidFile = 304;
// MCIWNDF_NOAUTOSIZEWINDOW: the window keeps its size for a movie.
constexpr uint32_t kNoAutoSize = 0x1;
// MCIWND_START and MCIWND_END, as MCI_SEEK's position.
constexpr uint32_t kSeekStart = 0xffffffff;
constexpr uint32_t kSeekEnd = 0xfffffffe;

} // namespace

struct MciWnd::State {
    State(MciWnd &o, Win32Process &p) : owner(o), process(p) {}

    struct Movie {
        std::shared_ptr<const std::vector<uint8_t>> file;
        std::unique_ptr<avi::Decoder> decoder;
        std::shared_ptr<audio::Sound> sound; // null when it has none
        audio::SoundHandle playing = audio::kNoSound;
        bool running = false;   // playing, not stopped or paused
        bool paused = false;    // stopped by MCI_PAUSE, to go on from
        int position = 0;       // in frames, when not running; frameCount() is the end
        uint32_t startedAt = 0; // when running: milliseconds() at frame 0
    };

    MciWnd &owner;
    Win32Process &process;
    std::map<uint32_t, Movie> movies; // by window

    double frameMs(const Movie &m) const { return m.decoder->frameMicros() / 1000.0; }

    // Where the movie is: by the clock while it runs, to its end, where
    // it stops.
    int position(Movie &m) const {
        if (!m.running)
            return m.position;
        const double at = (process.milliseconds() - m.startedAt) / frameMs(m);
        if (at >= m.decoder->frameCount()) {
            m.running = false;
            m.position = m.decoder->frameCount();
        }
        return std::min(int(at), m.decoder->frameCount());
    }

    // Decodes up to the frame at `at` (the last one at the end), going
    // back to the start for an earlier one, and draws it if it changed.
    void show(uint32_t window, Movie &m, int at, bool always) {
        const int frame = std::clamp(at, 0, m.decoder->frameCount() - 1);
        if (frame < m.decoder->currentFrame()) {
            m.decoder = std::make_unique<avi::Decoder>();
            m.decoder->load(std::make_unique<MemoryReadStream>(m.file, 0, uint32_t(m.file->size())));
        }
        bool changed = false;
        while (m.decoder->currentFrame() < frame && m.decoder->decodeNextFrame())
            changed = true;
        if (changed || always)
            draw(window, m);
    }

    void draw(uint32_t window, const Movie &m) {
        const Surface &s = m.decoder->surface();
        if (s.w <= 0 || s.h <= 0)
            return;
        std::vector<uint32_t> pixels(size_t(s.w) * size_t(s.h));
        for (int y = 0; y < s.h; ++y) {
            const uint8_t *p = s.row(y);
            for (int x = 0; x < s.w; ++x, p += 4)
                pixels[size_t(y) * size_t(s.w) + size_t(x)] = uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
        }
        process.drawIntoWindow(window, 0, 0, s.w, s.h, pixels.data());
    }

    void stopSound(Movie &m) const {
        if (m.playing != audio::kNoSound && owner.mixer)
            owner.mixer->stop(m.playing);
        m.playing = audio::kNoSound;
    }

    // The sound from `frame` on, played.
    void startSound(Movie &m, int frame) const {
        stopSound(m);
        if (!m.sound || !owner.mixer)
            return;
        const size_t skip = size_t(frame * frameMs(m) * m.sound->rate / 1000.0) * size_t(m.sound->channels);
        if (skip >= m.sound->samples.size())
            return;
        auto rest = std::make_shared<audio::Sound>(*m.sound);
        rest->samples.erase(rest->samples.begin(), rest->samples.begin() + std::ptrdiff_t(skip));
        m.playing = owner.mixer->play(std::move(rest), audio::SoundType::kEffects);
    }

    void stop(Movie &m) const {
        m.position = position(m);
        m.running = false;
        stopSound(m);
    }

    uint32_t open(uint32_t window, const std::string &name) {
        close(window);
        const auto path = process.mapPath ? process.mapPath(process.fullPath(name), false) : std::nullopt;
        std::vector<uint8_t> bytes;
        if (!path || !readFile(*path, bytes))
            return kFileNotFound;
        Movie m;
        m.file = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
        m.decoder = std::make_unique<avi::Decoder>();
        if (!m.decoder->load(std::make_unique<MemoryReadStream>(m.file, 0, uint32_t(m.file->size()))) ||
            !m.decoder->canDecode() || m.decoder->frameCount() == 0)
            return kInvalidFile;
        const avi::Decoder &d = *m.decoder;
        if (d.hasAudio() && (d.audioBits() == 16 || d.audioBits() == 8) && d.audioChannels() > 0) {
            m.sound = std::make_shared<audio::Sound>();
            m.sound->rate = d.audioRate();
            m.sound->channels = d.audioChannels();
            m.sound->format = 1;
            m.sound->sourceBits = d.audioBits();
            const std::vector<uint8_t> &a = d.audio();
            if (d.audioBits() == 16)
                for (size_t i = 0; i + 1 < a.size(); i += 2)
                    m.sound->samples.push_back(int16_t(a[i] | a[i + 1] << 8));
            else
                for (uint8_t v : a)
                    m.sound->samples.push_back(int16_t((v - 128) << 8));
        }
        // The window takes the movie's size unless its style says not to;
        // a child made at CW_USEDEFAULT goes to its parent's corner.
        if (const Win32Process::Window *w = process.window(window); w && !(w->style & kNoAutoSize)) {
            const bool placed = w->x != int(0x80000000);
            process.moveWindow(window, placed ? w->x : 0, placed ? w->y : 0, d.width(), d.height());
        }
        Movie &kept = movies[window] = std::move(m);
        show(window, kept, 0, true);
        return 0;
    }

    void close(uint32_t window) {
        auto it = movies.find(window);
        if (it == movies.end())
            return;
        stopSound(it->second);
        movies.erase(it);
    }

    void play(Movie &m) const {
        int from = position(m);
        if (from >= m.decoder->frameCount())
            from = 0;
        m.startedAt = process.milliseconds() - uint32_t(from * frameMs(m));
        m.running = true;
        m.paused = false;
        startSound(m, from);
    }

    void seek(uint32_t window, Movie &m, uint32_t to) {
        stop(m);
        m.paused = false;
        const int end = m.decoder->frameCount();
        m.position = to == kSeekStart ? 0 : to == kSeekEnd ? end : std::min(int(to), end);
        show(window, m, m.position, false);
    }

    // The window's procedure: what an MCIWnd answers, the rest to
    // DefWindowProcA. Each message brings the picture up to the clock, as
    // programs poll the position while a movie plays.
    uint32_t proc(Cpu &c) {
        const uint32_t window = c.arg(0);
        const uint32_t message = c.arg(1);
        const uint32_t wParam = c.arg(2);
        const uint32_t lParam = c.arg(3);
        auto it = movies.find(window);
        Movie *m = it == movies.end() ? nullptr : &it->second;
        if (m)
            show(window, *m, position(*m), false);

        switch (message) {
        case kMciwndmOpen:
            return lParam && lParam != 0xffffffff ? open(window, c.string(lParam)) : kFileNotFound;
        case kMciClose:
            close(window);
            return 0;
        case kMciPlay:
        case kMciResume:
            if (m)
                play(*m);
            return 0;
        case kMciStop:
        case kMciPause:
            if (m) {
                stop(*m);
                m->paused = message == kMciPause;
            }
            return 0;
        case kMciSeek:
            if (m)
                seek(window, *m, lParam);
            return 0;
        case kMciwndmGetPosition:
            return m ? uint32_t(position(*m)) : 0;
        case kMciwndmGetStart:
            return 0;
        case kMciwndmGetLength:
        case kMciwndmGetEnd:
            return m ? uint32_t(m->decoder->frameCount()) : 0;
        case kMciwndmGetMode: {
            uint32_t mode = kModeNotReady;
            const char *text = "not ready";
            if (m) {
                position(*m);
                mode = m->running ? kModePlay : m->paused ? kModePause : kModeStop;
                text = m->running ? "playing" : m->paused ? "paused" : "stopped";
            }
            if (lParam && wParam)
                c.writeString(lParam, text, wParam);
            return mode;
        }
        case kWmDestroy:
            close(window);
            break;
        default:
            // Other MCIWnd messages: nothing done, nothing to tell.
            if (message >= kWmUser && message < kWmUser + 0x100)
                return 0;
            break;
        }
        uint32_t result = 0;
        if (Error error =
                c.call(process.standIn("USER32.dll", "DefWindowProcA"), {window, message, wParam, lParam}, result))
            c.abort(error.message);
        if (message == kWmPaint && m)
            draw(window, *m);
        return result;
    }
};

MciWnd::MciWnd(Win32Process &process) : _s(std::make_unique<State>(*this, process)) {
    State *s = _s.get();
    process.provideStdcall("MSVFW32.dll", "MCIWndProc", 4, [s](Cpu &c) { return s->proc(c); });
    const uint32_t proc = process.standIn("MSVFW32.dll", "MCIWndProc");
    process.provideStdcall("MSVFW32.dll", "MCIWndRegisterClass", 0, [s, proc](Cpu &) {
        s->process.registerWindowClass("MCIWndClass", proc);
        return 1u; // TRUE, as again when it's registered already
    });
}

MciWnd::~MciWnd() {
    for (auto &[window, movie] : _s->movies)
        _s->stopSound(movie);
}

} // namespace reluva::x86
