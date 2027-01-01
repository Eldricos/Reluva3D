// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/shortcuts.h"

#include "common/events.h"
#include "common/settings.h"

#include <utility>
#include <vector>

namespace reluva::shortcuts {

namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return out;
}

// The keys a chord's name may end in, beyond letters and digits.
const std::vector<std::pair<const char *, uint32_t>> &namedKeys() {
    static const std::vector<std::pair<const char *, uint32_t>> kKeys = [] {
        std::vector<std::pair<const char *, uint32_t>> k{{"Enter", key::kReturn},
                                                         {"Escape", key::kEscape},
                                                         {"Space", key::kSpace},
                                                         {"Tab", key::kTab},
                                                         {"Backspace", key::kBackspace},
                                                         {"Delete", key::kDelete},
                                                         {"Insert", key::kInsert},
                                                         {"Home", key::kHome},
                                                         {"End", key::kEnd},
                                                         {"PageUp", key::kPageUp},
                                                         {"PageDown", key::kPageDown},
                                                         {"Up", key::kUp},
                                                         {"Down", key::kDown},
                                                         {"Left", key::kLeft},
                                                         {"Right", key::kRight},
                                                         {"Pause", key::kPause},
                                                         {"PrintScreen", key::kPrintScreen}};
        static const char *const kF[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
        for (uint32_t i = 0; i < 12; ++i)
            k.emplace_back(kF[i], key::kF1 + i);
        return k;
    }();
    return kKeys;
}

} // namespace

Chord parse(std::string_view text) {
    Chord chord;
    while (!text.empty()) {
        const size_t plus = text.find('+', 1);
        const std::string part = lower(text.substr(0, plus));
        text = plus == std::string_view::npos ? std::string_view{} : text.substr(plus + 1);
        const bool last = text.empty();
        if (!last) {
            if (part == "ctrl")
                chord.mods |= keymod::kCtrl;
            else if (part == "alt")
                chord.mods |= keymod::kAlt;
            else if (part == "shift")
                chord.mods |= keymod::kShift;
            else
                return {};
            continue;
        }
        if (part.size() == 1 && ((part[0] >= 'a' && part[0] <= 'z') || (part[0] >= '0' && part[0] <= '9'))) {
            chord.key = static_cast<uint8_t>(part[0]);
            return chord;
        }
        for (const auto &[n, k] : namedKeys())
            if (lower(n) == part) {
                chord.key = k;
                return chord;
            }
    }
    return {};
}

std::string name(Chord chord) {
    if (chord.empty())
        return {};
    std::string out;
    if (chord.mods & keymod::kCtrl)
        out += "Ctrl+";
    if (chord.mods & keymod::kAlt)
        out += "Alt+";
    if (chord.mods & keymod::kShift)
        out += "Shift+";
    if ((chord.key >= 'a' && chord.key <= 'z') || (chord.key >= '0' && chord.key <= '9'))
        return out + static_cast<char>(chord.key >= 'a' ? chord.key - 'a' + 'A' : chord.key);
    for (const auto &[n, k] : namedKeys())
        if (k == chord.key)
            return out + n;
    return {};
}

Table::Table() {
    bind(Action::kReturnToLauncher, {key::kF1 + 4, keymod::kCtrl});
    bind(Action::kFullscreen, {key::kReturn, keymod::kAlt});
    bind(Action::kScreenshot, {key::kF1 + 11, 0});
    bind(Action::kPause, {key::kPause, 0});
}

void Table::bind(Action action, Chord chord) {
    if (!chord.empty())
        for (Chord &c : _chords)
            if (c == chord)
                c = {};
    _chords[static_cast<size_t>(action)] = chord;
}

std::optional<Action> Table::match(uint32_t key, uint16_t mods) const {
    if (key == 0)
        return std::nullopt;
    for (size_t i = 0; i < _chords.size(); ++i)
        if (_chords[i] == Chord{key, mods})
            return static_cast<Action>(i);
    return std::nullopt;
}

Table Table::fromSettings(const std::map<std::string, std::string> &settings) {
    Table t;
    auto apply = [&](const char *key, Action action) {
        const auto it = settings.find(key);
        if (it == settings.end() || it->second.empty())
            return;
        // A chord another shortcut has stays its, so no setting can take
        // the way back to the launcher.
        const Chord chord = parse(it->second);
        const auto taken = t.match(chord.key, chord.mods);
        if (!taken || *taken == action)
            t.bind(action, chord);
    };
    apply(settings::kScreenshotKey, Action::kScreenshot);
    apply(settings::kShortcutPixels, Action::kNextPixels);
    apply(settings::kShortcutAspect, Action::kNextAspect);
    apply(settings::kShortcutSlower, Action::kSlower);
    apply(settings::kShortcutFaster, Action::kFaster);
    apply(settings::kShortcutRecord, Action::kRecord);
    return t;
}

int nextSpeed(int percent, bool faster) {
    if (faster) {
        for (const int step : kSpeedSteps)
            if (step > percent)
                return step;
        return kSpeedSteps.back();
    }
    for (auto it = kSpeedSteps.rbegin(); it != kSpeedSteps.rend(); ++it)
        if (*it < percent)
            return *it;
    return kSpeedSteps.front();
}

void Toast::show(std::string text, uint64_t now) {
    _text = std::move(text);
    _since = now;
}

const std::string *Toast::visible(uint64_t now) const {
    return !_text.empty() && now >= _since && now - _since < kShownMs ? &_text : nullptr;
}

} // namespace reluva::shortcuts
