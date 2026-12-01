// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/settings.h"

#include "audio/mixer.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::settings {

namespace {

const std::string *find(const std::map<std::string, std::string> &s, const char *key) {
    const auto it = s.find(key);
    return it == s.end() || it->second.empty() ? nullptr : &it->second;
}

bool flag(const std::map<std::string, std::string> &s, const char *key, bool fallback) {
    const std::string *v = find(s, key);
    return v ? *v != "0" : fallback;
}

} // namespace

DisplayOptions display(const std::map<std::string, std::string> &s) {
    DisplayOptions d;
    d.fullscreen = flag(s, kFullscreen, d.fullscreen);
    if (const auto *v = find(s, kFullscreenMode))
        d.fullscreenMode = *v == "exclusive" ? "exclusive" : "borderless";
    if (const auto *v = find(s, kFpsLimit)) {
        char *end = nullptr;
        const long fps = std::strtol(v->c_str(), &end, 10);
        if (end && !*end && fps >= 15 && fps <= 360)
            d.fpsLimit = static_cast<int>(fps);
    }
    d.confineMouse = flag(s, kConfineMouse, false);
    d.manualPause = flag(s, kManualPause, false);
    if (const auto *v = find(s, kAudioDevice))
        d.audioDevice = *v;
    if (const std::string *v = find(s, kWindowScale))
        d.windowScale = *v == "auto" ? DisplayOptions::kAutoScale : std::clamp(std::atoi(v->c_str()), 0, 8);
    d.integerScaling = flag(s, kIntegerScaling, d.integerScaling);
    d.smooth = flag(s, kSmooth, d.smooth);
    d.pauseOnFocusLoss = flag(s, kPauseOnFocusLoss, d.pauseOnFocusLoss);
    d.titleLanguage = flag(s, kTitleLanguage, d.titleLanguage);
    d.titleVersion = flag(s, kTitleVersion, d.titleVersion);
    d.titleFps = flag(s, kTitleFps, d.titleFps);
    d.vsync = flag(s, kVsync, d.vsync);
    return d;
}

int volume(const std::map<std::string, std::string> &s, const char *key, int fallbackPercent) {
    int percent = fallbackPercent;
    if (const std::string *v = find(s, key)) {
        char *end = nullptr;
        const long n = std::strtol(v->c_str(), &end, 10);
        if (end && !*end)
            percent = int(n);
    }
    return std::clamp(percent, 0, 200) * audio::kMaxVolume / 100;
}

} // namespace reluva::settings
