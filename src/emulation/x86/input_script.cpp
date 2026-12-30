// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/input_script.h"

#include "common/events.h"
#include "common/fs.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>

namespace reluva::x86 {

namespace {

constexpr double kHold = 0.1; // seconds a key or button is held, unless the step says

std::string trimmed(std::string_view s) {
    size_t from = 0;
    size_t to = s.size();
    while (from < to && std::isspace(uint8_t(s[from])))
        ++from;
    while (to > from && std::isspace(uint8_t(s[to - 1])))
        --to;
    return std::string(s.substr(from, to - from));
}

// A number of seconds, not negative; false if it isn't one.
bool seconds(const std::string &text, double &out) {
    char *end = nullptr;
    out = std::strtod(text.c_str(), &end);
    return !text.empty() && end && !*end && out >= 0;
}

bool point(const std::string &text, int &x, int &y) {
    char extra = 0;
    return std::sscanf(text.c_str(), "%d,%d%c", &x, &y, &extra) == 2;
}

// A key by the script's name for it, as events.h codes it; 0 if none.
uint32_t keyNamed(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames = {
        {"esc", key::kEscape}, {"enter", key::kReturn},        {"space", key::kSpace},
        {"tab", key::kTab},    {"backspace", key::kBackspace}, {"up", key::kUp},
        {"down", key::kDown},  {"left", key::kLeft},           {"right", key::kRight}};
    if (const auto it = kNames.find(name); it != kNames.end())
        return it->second;
    if (name.size() >= 2 && name[0] == 'f') {
        const int n = std::atoi(name.c_str() + 1);
        if (n >= 1 && n <= 12 && name == "f" + std::to_string(n))
            return key::kF1 + uint32_t(n - 1);
    }
    if (name.size() == 1 && std::isalnum(uint8_t(name[0])))
        return uint32_t(std::tolower(uint8_t(name[0])));
    return 0;
}

} // namespace

Error InputScript::parse(std::string_view text, InputScript &out) {
    const std::lock_guard<std::mutex> lock(out._mutex);
    out._steps.clear();
    out._at = 0;
    out._opened.clear();
    out._started = false;
    out._stopped = false;
    out._width = 0;
    out._height = 0;
    std::string all(text);
    for (char &c : all)
        if (c == ';')
            c = '\n';
    std::istringstream lines(all);
    std::string line;
    int number = 0;
    while (std::getline(lines, line)) {
        ++number;
        if (const size_t hash = line.find('#'); hash != std::string::npos)
            line.erase(hash);
        line = trimmed(line);
        if (line.empty())
            continue;
        std::istringstream words(line);
        std::string verb;
        std::string first;
        std::string second;
        std::string extra;
        words >> verb >> first >> second >> extra;
        Step s;
        s.text = line;
        bool ok = extra.empty();
        if (verb == "size") {
            s.kind = Step::Kind::kSize;
            unsigned w = 0;
            unsigned h = 0;
            char more = 0;
            ok = ok && second.empty() && std::sscanf(first.c_str(), "%ux%u%c", &w, &h, &more) == 2 && w && h;
            s.count = w;
            s.height = h;
        } else if (verb == "wait") {
            s.kind = Step::Kind::kWait;
            ok = ok && second.empty() && seconds(first, s.seconds);
        } else if (verb == "frames") {
            s.kind = Step::Kind::kFrames;
            char *end = nullptr;
            s.count = std::strtoull(first.c_str(), &end, 10);
            ok = ok && second.empty() && !first.empty() && end && !*end;
        } else if (verb == "file") {
            // The rest of the line, as names may hold spaces.
            s.kind = Step::Kind::kFile;
            s.name = fs::toLower(trimmed(std::string_view(line).substr(verb.size())));
            ok = !s.name.empty();
        } else if (verb == "key") {
            s.kind = Step::Kind::kKey;
            s.seconds = kHold;
            s.name = first;
            const uint32_t code = keyNamed(first);
            ok = ok && code && windowsKey(code, s.virtualKey, s.scanCode) &&
                 (second.empty() || seconds(second, s.seconds));
        } else if (verb == "hold" || verb == "release") {
            s.kind = verb == "hold" ? Step::Kind::kHold : Step::Kind::kRelease;
            s.name = first;
            const uint32_t code = keyNamed(first);
            ok = ok && second.empty() && code && windowsKey(code, s.virtualKey, s.scanCode);
        } else if (verb == "move" || verb == "click") {
            s.kind = verb == "move" ? Step::Kind::kMove : Step::Kind::kClick;
            s.seconds = kHold;
            ok = ok && point(first, s.x, s.y) &&
                 (second.empty() || (s.kind == Step::Kind::kClick && seconds(second, s.seconds)));
        } else if (verb == "mark") {
            s.kind = Step::Kind::kMark;
        } else if (verb == "stop") {
            s.kind = Step::Kind::kStop;
            ok = ok && first.empty();
        } else {
            ok = false;
        }
        if (!ok)
            return Error::fail("input script, line " + std::to_string(number) + ": can't read \"" + line + "\"");
        out._steps.push_back(std::move(s));
    }
    return Error::success();
}

void InputScript::toScreen(Win32Process &process, int x, int y, int &sx, int &sy) const {
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
    if (const auto area = process.clientArea(window ? window() : process.mainWindow())) {
        left = (*area)[0];
        top = (*area)[1];
        width = (*area)[2];
        height = (*area)[3];
    }
    if (_width && _height && width > 0 && height > 0) {
        x = int(int64_t(x) * width / _width);
        y = int(int64_t(y) * height / _height);
    }
    sx = left + x;
    sy = top + y;
}

bool InputScript::advance(Win32Process &process, Step &s, uint64_t nowMs) {
    const auto held = [&] { return nowMs >= _began + uint64_t(s.seconds * 1000 + 0.5); };
    const auto told = [&](const std::string &input) {
        if (onInput)
            onInput(input);
    };
    switch (s.kind) {
    case Step::Kind::kSize:
        _width = int(s.count);
        _height = int(s.height);
        return true;
    case Step::Kind::kWait:
        return held();
    case Step::Kind::kFrames:
        return _frames >= s.count;
    case Step::Kind::kFile: {
        const auto seen = std::find_if(_opened.begin(), _opened.end(), [&](const std::string &path) {
            return path.size() >= s.name.size() &&
                   path.compare(path.size() - s.name.size(), s.name.size(), s.name) == 0;
        });
        if (seen == _opened.end())
            return false;
        _opened.clear();
        return true;
    }
    case Step::Kind::kKey:
        if (!_pressed) {
            process.key(s.virtualKey, s.scanCode, true);
            told("key " + s.name + " down");
            _pressed = true;
        }
        if (!held())
            return false;
        process.key(s.virtualKey, s.scanCode, false);
        told("key " + s.name + " up");
        return true;
    case Step::Kind::kHold:
    case Step::Kind::kRelease:
        process.key(s.virtualKey, s.scanCode, s.kind == Step::Kind::kHold);
        told("key " + s.name + (s.kind == Step::Kind::kHold ? " down" : " up"));
        return true;
    case Step::Kind::kMove:
    case Step::Kind::kClick: {
        if (!_pressed) {
            int x = 0;
            int y = 0;
            toScreen(process, s.x, s.y, x, y);
            process.mouseMoveTo(x, y);
            told("move " + std::to_string(s.x) + "," + std::to_string(s.y));
            if (s.kind == Step::Kind::kMove)
                return true;
            process.mouseButton(0, true);
            told("button down");
            _pressed = true;
        }
        if (!held())
            return false;
        process.mouseButton(0, false);
        told("button up");
        return true;
    }
    case Step::Kind::kMark:
        return true;
    case Step::Kind::kStop:
        _stopped = true;
        return true;
    }
    return true;
}

void InputScript::tick(Win32Process &process, uint64_t nowMs) {
    const std::lock_guard<std::mutex> lock(_mutex);
    while (_at < _steps.size() && !_stopped) {
        Step &s = _steps[_at];
        if (!_started) {
            _started = true;
            _began = nowMs;
            _pressed = false;
            _frames = 0;
        }
        if (!advance(process, s, nowMs))
            return;
        ++_at;
        _started = false;
        if (onStep)
            onStep(nowMs, s.text);
    }
}

void InputScript::framePresented() {
    const std::lock_guard<std::mutex> lock(_mutex);
    ++_frames;
}

void InputScript::fileOpened(const std::string &path) {
    const std::lock_guard<std::mutex> lock(_mutex);
    if (_at < _steps.size() && !_stopped)
        _opened.push_back(fs::toLower(path));
}

bool InputScript::stopped() const {
    const std::lock_guard<std::mutex> lock(_mutex);
    return _stopped;
}

size_t InputScript::taken() const {
    const std::lock_guard<std::mutex> lock(_mutex);
    return _at;
}

} // namespace reluva::x86
