// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/mciwnd.h"

#include "audio/mixer.h"
#include "audio/sound.h"
#include "emulation/x86/avi_movie.h"
#include "emulation/x86/sound_lines.h"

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
    State(MciWnd &o, Win32Process &p, std::shared_ptr<SoundLines> l) : owner(o), process(p), lines(std::move(l)) {
        lines->onChange([this](SoundLines::Line, bool) {
            for (const auto &[window, movie] : movies)
                applyVolume(movie);
        });
    }

    struct Movie {
        AviMovie movie;
        audio::SoundHandle playing = audio::kNoSound;
        bool running = false;   // playing, not stopped or paused
        bool paused = false;    // stopped by MCI_PAUSE, to go on from
        int position = 0;       // in frames, when not running; frameCount() is the end
        uint32_t startedAt = 0; // when running: milliseconds() at frame 0
    };

    MciWnd &owner;
    Win32Process &process;
    std::shared_ptr<SoundLines> lines;
    std::map<uint32_t, Movie> movies; // by window

    double frameMs(const Movie &m) const { return m.movie.frameMs(); }

    // Where the movie is: by the clock while it runs, to its end, where
    // it stops.
    int position(Movie &m) const {
        if (!m.running)
            return m.position;
        const double at = (process.milliseconds() - m.startedAt) / frameMs(m);
        if (at >= m.movie.frames()) {
            m.running = false;
            m.position = m.movie.frames();
        }
        return std::min(int(at), m.movie.frames());
    }

    // Draws the frame at `at` (the last one at the end) if it changed.
    void show(uint32_t window, Movie &m, int at, bool always) const {
        if (m.movie.show(at) || always)
            m.movie.draw(process, window);
    }

    void applyVolume(const Movie &m) const {
        if (m.playing != audio::kNoSound && owner.mixer)
            lines->apply(*owner.mixer, m.playing, SoundLines::kWave);
    }

    void stopSound(Movie &m) const {
        if (m.playing != audio::kNoSound && owner.mixer)
            owner.mixer->stop(m.playing);
        m.playing = audio::kNoSound;
    }

    // The sound from `frame` on, played.
    void startSound(Movie &m, int frame) const {
        stopSound(m);
        const std::shared_ptr<const audio::Sound> sound = m.movie.sound();
        if (!sound || !owner.mixer)
            return;
        const size_t skip = size_t(frame * frameMs(m) * sound->rate / 1000.0) * size_t(sound->channels);
        if (skip >= sound->samples.size())
            return;
        auto rest = std::make_shared<audio::Sound>(*sound);
        rest->samples.erase(rest->samples.begin(), rest->samples.begin() + std::ptrdiff_t(skip));
        m.playing = owner.mixer->play(std::move(rest), audio::SoundType::kEffects);
        applyVolume(m);
    }

    void stop(Movie &m) const {
        m.position = position(m);
        m.running = false;
        stopSound(m);
    }

    uint32_t open(uint32_t window, const std::string &name) {
        close(window);
        std::vector<uint8_t> bytes;
        if (!readProgramFile(process, name, bytes))
            return kFileNotFound;
        Movie m;
        if (!m.movie.open(std::move(bytes)))
            return kInvalidFile;
        // The window takes the movie's size unless its style says not to;
        // a child made at CW_USEDEFAULT goes to its parent's corner.
        if (const Win32Process::Window *w = process.window(window); w && !(w->style & kNoAutoSize)) {
            const bool placed = w->x != int(0x80000000);
            process.moveWindow(window, placed ? w->x : 0, placed ? w->y : 0, m.movie.width(), m.movie.height());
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
        if (from >= m.movie.frames())
            from = 0;
        m.startedAt = process.milliseconds() - uint32_t(from * frameMs(m));
        m.running = true;
        m.paused = false;
        startSound(m, from);
    }

    void seek(uint32_t window, Movie &m, uint32_t to) const {
        stop(m);
        m.paused = false;
        const int end = m.movie.frames();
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
            return m ? uint32_t(m->movie.frames()) : 0;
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
            m->movie.draw(process, window);
        return result;
    }
};

MciWnd::MciWnd(Win32Process &process, std::shared_ptr<SoundLines> lines)
    : _s(std::make_unique<State>(*this, process, orOwnLines(std::move(lines)))) {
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
