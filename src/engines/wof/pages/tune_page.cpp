// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Tunes page: each tune and effect, its notes drawn as bars, higher
// for a higher note.
//   Up/Down: the tune   Space or Enter: play it as the game does, or stop

#include "engines/wof/pages/pages.h"

#include "common/events.h"
#include "graphics/draw.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace reluva::wof {

namespace {

constexpr std::array<const char *, kTuneCount> kNames = {"Tick",   "Letter Found", "Turn Lost",
                                                         "Solved", "Never Played", "Title"};
constexpr int kGraphTop = 110;
constexpr int kGraphHeight = 64;

class TunePage : public Page {
public:
    TunePage(Surface &screen, const GameData &data, audio::PCSpeaker &speaker)
        : _screen(screen), _data(data), _speaker(speaker) {}

    void activate(uint64_t /*nowMs*/) override { draw(); }
    void deactivate() override { stop(); }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int count = int(kTuneCount);
        switch (key) {
        case key::kUp:
            stop();
            _current = (_current + count - 1) % count;
            break;
        case key::kDown:
            stop();
            _current = (_current + 1) % count;
            break;
        case key::kSpace:
        case key::kReturn:
            if (_playing) {
                stop();
            } else {
                _speaker.play(tune().notes, tune().repeat);
                _playing = true;
                _start = nowMs;
            }
            break;
        default:
            return;
        }
        _now = nowMs;
        draw();
    }

    void update(uint64_t nowMs) override {
        constexpr uint64_t kStep = 40;
        if (!_playing || nowMs - _now < kStep)
            return;
        _now = nowMs;
        // By the clock and not the speaker, which nothing drives without sound output.
        if (!tune().repeat && counts(nowMs - _start) >= length())
            stop();
        draw();
    }

    std::string title() const override { return std::string("Wheel of Fortune: Tunes, ") + kNames[size_t(_current)]; }

private:
    const Tune &tune() const { return _data.program.tunes[size_t(_current)]; }

    static uint64_t counts(uint64_t ms) { return ms * audio::PCSpeaker::kClock / 1000; }

    uint64_t length() const {
        uint64_t counts = 0;
        for (const auto &note : tune().notes)
            counts += note.length;
        return counts;
    }

    void stop() {
        _speaker.stop();
        _playing = false;
    }

    void draw() {
        draw::fill(_screen, kBlack);
        drawText(_screen, 0, 0, "Tunes", kYellow);
        for (int i = 0; i < int(kTuneCount); ++i)
            drawText(_screen, 2, 2 + i, kNames[size_t(i)], i == _current ? kYellow : kGreen);
        const uint64_t all = length();
        const uint64_t hundredths = all * 100 / audio::PCSpeaker::kClock;
        const std::string decimals = std::to_string(hundredths % 100);
        drawText(_screen, 0, 10,
                 std::to_string(tune().notes.size()) + " notes, " + std::to_string(all / kTickCounts) + " ticks, " +
                     std::to_string(hundredths / 100) + "." + (decimals.size() < 2 ? "0" : "") + decimals + " s");
        drawText(_screen, 0, 11, tune().repeat ? "Repeats" : "Once");

        const uint64_t at = _playing ? counts(_now - _start) % all : 0;
        uint16_t highest = 0xffff; // the smallest count is the highest note
        for (const auto &note : tune().notes)
            if (note.divisor)
                highest = std::min(highest, note.divisor);
        uint64_t from = 0;
        for (const auto &note : tune().notes) {
            const uint64_t to = from + note.length;
            const int left = int(from * uint64_t(_screen.w) / all);
            const int right = std::max(left + 1, int(to * uint64_t(_screen.w) / all));
            const int height = note.divisor ? std::max(1, kGraphHeight * highest / note.divisor) : 0;
            const bool sounding = _playing && at >= from && at < to;
            draw::fillRect(_screen, left, kGraphTop + kGraphHeight - height, std::max(1, right - left - 1), height,
                           sounding ? kYellow : kRed);
            from = to;
        }
        draw::fillRect(_screen, 0, kGraphTop + kGraphHeight, _screen.w, 1, kGreen);
        drawText(_screen, 0, 24, _playing ? "Space: stop" : "Space: play");
    }

    Surface &_screen;
    const GameData &_data;
    audio::PCSpeaker &_speaker;
    int _current = 0;
    bool _playing = false;
    uint64_t _start = 0;
    uint64_t _now = 0;
};

} // namespace

std::unique_ptr<Page> makeTunePage(Surface &screen, const GameData &data, audio::PCSpeaker &speaker) {
    return std::make_unique<TunePage>(screen, data, speaker);
}

} // namespace reluva::wof
