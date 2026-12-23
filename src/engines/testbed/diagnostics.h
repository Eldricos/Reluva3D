// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/save_replace.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <set>
#include <span>
#include <string_view>

namespace reluva::testbed {

/** Bounded history of ready, finite axis samples for one connection. */
struct ControllerHistory {
    bool connected = false;
    bool ready = false;
    uint64_t instance = 0;
    unsigned changes = 0;
    unsigned readyChanges = 0;
    unsigned samples = 0;
    unsigned suppressed = 0;
    unsigned rejected = 0;
    std::array<float, 32> minimum{};
    std::array<float, 32> maximum{};
    size_t axisCount = 0;

    /** Update identity and readiness; discard ranges when the connection changes. */
    void observe(bool present, bool armed, uint64_t identity, std::span<const float> axes) {
        identity = present ? identity : 0;
        armed = present && armed;
        if (present != connected || identity != instance) {
            ++changes;
            samples = 0;
            axisCount = 0;
        }
        if (armed != ready)
            ++readyChanges;
        connected = present;
        ready = armed;
        instance = identity;
        if (!ready) {
            ++suppressed;
            return;
        }
        if (axes.size() > minimum.size() ||
            !std::all_of(axes.begin(), axes.end(), [](float value) { return std::isfinite(value); })) {
            ++rejected;
            return;
        }
        if (axisCount != axes.size()) {
            samples = 0;
            axisCount = axes.size();
        }
        for (size_t i = 0; i < axisCount; ++i) {
            minimum[i] = samples == 0 ? axes[i] : std::min(minimum[i], axes[i]);
            maximum[i] = samples == 0 ? axes[i] : std::max(maximum[i], axes[i]);
        }
        ++samples;
    }
};

/** Pause handshake accounting, with idempotent transitions. */
struct PauseHistory {
    bool pending = false;
    unsigned requests = 0;
    unsigned completed = 0;
    unsigned invalidIntervals = 0;
    double wallMs = 0;
    uint64_t gameMs = 0;
    uint64_t audioFrames = 0;
    double startWall = 0;
    uint64_t startGame = 0;
    uint64_t startAudio = 0;

    /** Observe a handshake boundary using independent clock samples. */
    void observe(bool paused, double wall, uint64_t game, uint64_t audio) {
        if (paused == pending)
            return;
        pending = paused;
        if (paused) {
            ++requests;
            startWall = wall;
            startGame = game;
            startAudio = audio;
        } else {
            ++completed;
            const double delta = wall - startWall;
            const bool validWall = std::isfinite(delta) && delta >= 0 && std::isfinite(wallMs + delta);
            const bool validGame =
                game >= startGame && game - startGame <= std::numeric_limits<uint64_t>::max() - gameMs;
            const bool validAudio =
                audio >= startAudio && audio - startAudio <= std::numeric_limits<uint64_t>::max() - audioFrames;
            if (!validWall || !validGame || !validAudio)
                ++invalidIntervals;
            if (validWall)
                wallMs += delta;
            if (validGame)
                gameMs += game - startGame;
            if (validAudio)
                audioFrames += audio - startAudio;
        }
    }
};

/** Elapsed counter value, clamped when a backend clock moves backwards. */
inline uint64_t elapsedCounter(uint64_t now, uint64_t start) {
    return now >= start ? now - start : 0;
}

/** Fixed diagnostic frame interval categories, not acceptance thresholds. */
inline int intervalBucket(double ms) {
    if (!std::isfinite(ms) || ms < 0)
        return -1;
    return ms < 8 ? 0 : ms < 25 ? 1 : ms < 100 ? 2 : 3;
}

/** Held-input observations; reset counters without forgetting held controls. */
template<typename Key>
struct HeldHistory {
    std::set<Key> held;
    unsigned downs = 0;
    unsigned ups = 0;
    unsigned duplicateDowns = 0;
    unsigned unmatchedUps = 0;
    unsigned cleared = 0;

    void down(Key key) {
        ++downs;
        if (!held.insert(key).second)
            ++duplicateDowns;
    }
    void up(Key key) {
        ++ups;
        if (!held.erase(key))
            ++unmatchedUps;
    }
    void clear() {
        cleared += unsigned(held.size());
        held.clear();
    }
    void resetCounts() { downs = ups = duplicateDowns = unmatchedUps = cleared = 0; }
};

/** Frame interval statistics independent of the presentation backend. */
struct FrameHistory {
    uint64_t count = 0;
    uint64_t rejected = 0;
    std::array<uint64_t, 4> buckets{};
    double sum = 0;
    double minimum = 0;
    double maximum = 0;

    /** Ignore invalid intervals rather than contaminating the aggregate. */
    void observe(double ms) {
        const int bucket = intervalBucket(ms);
        if (bucket < 0 || !std::isfinite(sum + ms)) {
            ++rejected;
            return;
        }
        minimum = count == 0 ? ms : std::min(minimum, ms);
        maximum = std::max(maximum, ms);
        sum += ms;
        ++count;
        ++buckets[size_t(bucket)];
    }

    /** Average presentation rate over accepted intervals. */
    double fps() const {
        const double rate = sum > 0 ? 1000.0 * double(count) / sum : 0;
        return std::isfinite(rate) ? rate : 0;
    }
};

/** Validate one complete report envelope, not the meaning of its measurements. */
inline bool validReport(std::string_view report) {
    constexpr std::string_view kBegin = "Testbed: report_begin version=1\n";
    constexpr std::string_view kEnd = "Testbed: report_end\n";
    if (!report.starts_with(kBegin) || !report.ends_with(kEnd) || report.size() <= kBegin.size() + kEnd.size())
        return false;
    auto body = report.substr(kBegin.size(), report.size() - kBegin.size() - kEnd.size());
    while (!body.empty()) {
        const auto newline = body.find('\n');
        if (newline == std::string_view::npos)
            return false;
        const auto line = body.substr(0, newline);
        if (!line.starts_with("Testbed: ") || line.starts_with("Testbed: report_begin") ||
            line.starts_with("Testbed: report_end"))
            return false;
        for (unsigned char ch : line)
            if (ch < 32 || ch == 127)
                return false;
        body.remove_prefix(newline + 1);
    }
    return true;
}

/** Publish only a complete version-one report in the assigned directory. */
inline bool exportReport(const std::filesystem::path &folder, std::string_view report) {
    if (folder.empty() || !validReport(report))
        return false;
    return replaceSaveFile(folder / "testbed-diagnostics.txt",
                           std::span(reinterpret_cast<const uint8_t *>(report.data()), report.size()));
}

} // namespace reluva::testbed
