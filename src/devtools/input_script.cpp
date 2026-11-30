// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/input_script.h"

#include "common/text.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

namespace reluva::tools {

namespace {

// A click's button is let go this long after it's pressed, and the next
// step waits a little past that.
constexpr uint64_t kPress = 100;
constexpr uint64_t kSettle = 50;
// A search looks again this often while it waits: matching every frame
// would cost more than the game.
constexpr uint64_t kSearchEvery = 250;

bool parseCoordinate(const std::string &word, int &value, bool &found) {
    found = !word.empty() && word[0] == '@';
    const std::string rest = found ? word.substr(1) : word;
    if (rest.empty()) {
        value = 0;
        return found;
    }
    char *end = nullptr;
    const long v = std::strtol(rest.c_str(), &end, 10);
    if (end == rest.c_str() || *end != '\0')
        return false;
    value = int(v);
    return true;
}

} // namespace

Error InputScript::parse(std::string_view text, const ImageLoader &load) {
    std::istringstream in{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(in, line); ++number) {
        line = line.substr(0, line.find('#'));
        std::istringstream words(line);
        std::vector<std::string> w;
        for (std::string word; words >> word;)
            w.push_back(word);
        if (w.empty())
            continue;
        const std::string where = "line " + std::to_string(number) + ": ";
        Step s;
        s.line = number;
        auto whole = [&](size_t i, uint64_t &out) {
            if (i >= w.size())
                return false;
            char *end = nullptr;
            out = std::strtoull(w[i].c_str(), &end, 10);
            return end != w[i].c_str() && *end == '\0';
        };
        auto coordinates = [&](size_t from, size_t count) {
            for (size_t i = from; i < from + count; ++i) {
                Coordinate c;
                if (i >= w.size() || !parseCoordinate(w[i], c.value, c.found))
                    return false;
                s.at.push_back(c);
            }
            return true;
        };
        auto image = [&](const std::string &name) {
            if (_images.count(name))
                return Error::success();
            image::Image img;
            if (Error err = load(name, img))
                return Error::fail(where + "can't read " + name + ": " + err.message);
            _images[name] = std::move(img);
            return Error::success();
        };
        const std::string verb = w[0];
        bool ok = true;
        if (verb == "wait" || verb == "at" || verb == "timeout") {
            s.kind = verb == "wait" ? Step::Kind::kWait : verb == "at" ? Step::Kind::kAt : Step::Kind::kTimeout;
            ok = w.size() == 2 && whole(1, s.ms);
        } else if (verb == "until" && w.size() >= 2 && w[1] == "pixel") {
            s.kind = Step::Kind::kUntilPixel;
            uint64_t v[5] = {};
            ok = (w.size() == 7 || w.size() == 8) && coordinates(2, 2);
            for (size_t i = 0; ok && i < 3; ++i)
                ok = whole(4 + i, v[i]);
            s.r = int(v[0]), s.g = int(v[1]), s.b = int(v[2]);
            if (ok && w.size() == 8)
                ok = whole(7, v[3]), s.tolerance = int(v[3]);
        } else if (verb == "until" && w.size() >= 2 && w[1] == "image") {
            s.kind = Step::Kind::kUntilImage;
            ok = (w.size() == 5 || w.size() == 6) && coordinates(3, 2);
            s.image = ok ? w[2] : "";
            uint64_t t = 0;
            if (ok && w.size() == 6)
                ok = whole(5, t), s.tolerance = int(t);
            if (ok)
                if (Error err = image(s.image))
                    return err;
        } else if (verb == "find") {
            s.kind = Step::Kind::kFind;
            ok = w.size() == 2 || w.size() == 3 || w.size() == 6 || w.size() == 7;
            s.image = ok ? w[1] : "";
            s.hasBox = w.size() >= 6;
            if (ok && s.hasBox)
                ok = coordinates(2, 4);
            uint64_t t = 0;
            if (ok && (w.size() == 3 || w.size() == 7))
                ok = whole(w.size() - 1, t), s.tolerance = int(t);
            if (ok)
                if (Error err = image(s.image))
                    return err;
        } else if (verb == "move") {
            s.kind = Step::Kind::kMove;
            if (w.size() == 2 && w[1] == "@")
                w.push_back("@");
            ok = w.size() == 3 && coordinates(1, 2);
        } else if (verb == "click" || verb == "rclick" || verb == "down" || verb == "up") {
            // A lone `@`: the place found itself.
            if (w.size() == 2 && w[1] == "@")
                w.push_back("@");
            s.kind = verb == "click"    ? Step::Kind::kClick
                     : verb == "rclick" ? Step::Kind::kRightClick
                     : verb == "down"   ? Step::Kind::kDown
                                        : Step::Kind::kUp;
            ok = (w.size() == 1 || w.size() == 3) && coordinates(1, w.size() - 1);
        } else if (verb == "drag") {
            s.kind = Step::Kind::kDrag;
            ok = w.size() == 5 && coordinates(1, 4);
        } else if (verb == "key") {
            s.kind = Step::Kind::kKey;
            ok = w.size() == 2;
            s.key = ok ? text::toLower(w[1]) : "";
        } else if (verb == "whenever" && w.size() >= 2 && w[1] == "pixel") {
            // whenever pixel x y r g b [tolerance] click x y
            s.kind = Step::Kind::kWhenever;
            const bool tol = w.size() == 11;
            ok = (w.size() == 10 || tol) && w[tol ? 8 : 7] == "click";
            uint64_t v[8] = {};
            for (size_t i = 0; ok && i < 5; ++i)
                ok = whole(2 + i, v[i]);
            if (ok && tol)
                ok = whole(7, v[5]);
            const size_t at = tol ? 9 : 8;
            ok = ok && whole(at, v[6]) && whole(at + 1, v[7]);
            if (ok) {
                Rule rule;
                rule.x = int(v[0]), rule.y = int(v[1]), rule.r = int(v[2]), rule.g = int(v[3]), rule.b = int(v[4]);
                rule.tolerance = tol ? int(v[5]) : 12;
                rule.clickX = int(v[6]), rule.clickY = int(v[7]);
                s.ms = _rules.size();
                _rules.push_back(rule);
            }
        } else if (verb == "pointer") {
            s.kind = Step::Kind::kPointer;
            ok = w.size() == 2 && (w[1] == "relative" || w[1] == "absolute");
            s.relative = ok && w[1] == "relative";
        } else if (verb == "home") {
            s.kind = Step::Kind::kHome;
            ok = w.size() == 1;
        } else {
            ok = false;
        }
        if (!ok)
            return Error::fail(where + "isn't understood");
        _steps.push_back(s);
    }
    return Error::success();
}

Error InputScript::readFile(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Error::fail("Cannot read " + path.string());
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const Error err = parse(text, [&](const std::string &name, image::Image &out) {
        std::ifstream file(path.parent_path() / name, std::ios::binary);
        if (!file)
            return Error::fail("not found");
        const std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return image::decode(data, out);
    });
    return err ? Error::fail(path.string() + ": " + err.message) : Error::success();
}

int InputScript::resolve(const Coordinate &c, bool x) const {
    return c.found ? (x ? _foundX : _foundY) + c.value : c.value;
}

void InputScript::moveTo(uint64_t ms, int x, int y) {
    // Relative, in pieces no longer than a frame's step, one a piece's time
    // apart: the original's mission pointer hears how far the mouse moved
    // since the last frame, no further than to the screen's edge.
    uint64_t at = std::max(ms, _readyAt);
    if (!_relative) {
        Action a;
        a.x = x, a.y = y;
        _pending.push_back({at, a});
    } else {
        int dx = x - _pointerX;
        int dy = y - _pointerY;
        int px = _pointerX;
        int py = _pointerY;
        while (dx || dy) {
            const int sx = std::clamp(dx, -_stepX, _stepX);
            const int sy = std::clamp(dy, -_stepY, _stepY);
            px += sx, py += sy;
            Action a;
            a.relative = true;
            a.dx = sx, a.dy = sy;
            a.x = px, a.y = py;
            _pending.push_back({at, a});
            at += _pieceMs;
            dx -= sx, dy -= sy;
        }
        at += _pieceMs;
    }
    _pointerX = x;
    _pointerY = y;
    _readyAt = at;
}

void InputScript::begin(uint64_t ms) {
    const Step &s = _steps[_line];
    _begun = true;
    _startedAt = ms;
    _log.push_back(text::format("%llu ms: line %d", (unsigned long long)ms, s.line));
    auto press = [&](int button, bool down, bool up) {
        uint64_t at = std::max(ms, _readyAt);
        if (down) {
            Action a;
            a.kind = Action::Kind::kDown;
            a.button = button;
            a.x = _pointerX, a.y = _pointerY;
            _pending.push_back({at, a});
            at += kPress;
        }
        if (up) {
            Action a;
            a.kind = Action::Kind::kUp;
            a.button = button;
            a.x = _pointerX, a.y = _pointerY;
            _pending.push_back({at, a});
        }
        _readyAt = at + kSettle;
    };
    switch (s.kind) {
    case Step::Kind::kMove:
        moveTo(ms, resolve(s.at[0], true), resolve(s.at[1], false));
        break;
    case Step::Kind::kClick:
    case Step::Kind::kRightClick:
    case Step::Kind::kDown:
    case Step::Kind::kUp:
        if (s.at.size() == 2)
            moveTo(ms, resolve(s.at[0], true), resolve(s.at[1], false));
        press(s.kind == Step::Kind::kRightClick ? 1 : 0, s.kind != Step::Kind::kUp, s.kind != Step::Kind::kDown);
        break;
    case Step::Kind::kDrag:
        moveTo(ms, resolve(s.at[0], true), resolve(s.at[1], false));
        press(0, true, false);
        moveTo(ms, resolve(s.at[2], true), resolve(s.at[3], false));
        press(0, false, true);
        break;
    case Step::Kind::kKey: {
        Action a;
        a.kind = Action::Kind::kKey;
        a.key = s.key;
        const uint64_t at = std::max(ms, _readyAt);
        _pending.push_back({at, a});
        a.kind = Action::Kind::kKeyUp;
        _pending.push_back({at + kPress, a});
        _readyAt = at + kPress + kSettle;
        break;
    }
    case Step::Kind::kPointer:
        _relative = s.relative;
        break;
    case Step::Kind::kWhenever:
        _rules[size_t(s.ms)].done = true; // standing from here
        break;
    case Step::Kind::kHome:
        // From far past the corner: the pointer stops there, wherever it was.
        _pointerX = _pointerY = 4000;
        moveTo(ms, 0, 0);
        break;
    case Step::Kind::kTimeout:
        _timeout = s.ms;
        break;
    default:
        break;
    }
}

std::vector<InputScript::Action> InputScript::step(uint64_t ms, const image::Image *screen) {
    std::vector<Action> out;
    // The standing rules first, while nothing else is under way: the
    // pointer goes there, clicks, and comes back where the steps left it.
    constexpr uint64_t kRuleAgain = 1000;
    if (screen)
        _rulesLookedAt = ms;
    if (screen && _pending.empty() && ms >= _readyAt && _failure.empty())
        for (Rule &rule : _rules) {
            if (!rule.done || (rule.lastAt && ms < rule.lastAt + kRuleAgain) || rule.x < 0 || rule.y < 0 ||
                rule.x >= screen->w || rule.y >= screen->h)
                continue;
            const uint8_t *p = screen->pixel(rule.x, rule.y);
            if (std::abs(p[0] - rule.r) > rule.tolerance || std::abs(p[1] - rule.g) > rule.tolerance ||
                std::abs(p[2] - rule.b) > rule.tolerance)
                continue;
            rule.lastAt = ms;
            _log.push_back(text::format("%llu ms: whenever pixel %d, %d: click %d, %d", (unsigned long long)ms, rule.x,
                                        rule.y, rule.clickX, rule.clickY));
            const int backX = _pointerX;
            const int backY = _pointerY;
            moveTo(ms, rule.clickX, rule.clickY);
            uint64_t at = _readyAt;
            for (const bool down : {true, false}) {
                Action a;
                a.kind = down ? Action::Kind::kDown : Action::Kind::kUp;
                a.x = rule.clickX, a.y = rule.clickY;
                _pending.push_back({at, a});
                at += kPress;
            }
            _readyAt = at + kSettle;
            moveTo(ms, backX, backY);
            break;
        }
    while (_failure.empty() && _line < _steps.size()) {
        if (!_begun)
            begin(ms);
        const Step &s = _steps[_line];
        bool finished = false;
        switch (s.kind) {
        case Step::Kind::kWait:
            finished = ms >= _startedAt + s.ms;
            break;
        case Step::Kind::kAt:
            finished = ms >= s.ms;
            break;
        case Step::Kind::kUntilPixel:
            if (screen) {
                const int x = resolve(s.at[0], true);
                const int y = resolve(s.at[1], false);
                if (x >= 0 && y >= 0 && x < screen->w && y < screen->h) {
                    const uint8_t *p = screen->pixel(x, y);
                    finished = std::abs(p[0] - s.r) <= s.tolerance && std::abs(p[1] - s.g) <= s.tolerance &&
                               std::abs(p[2] - s.b) <= s.tolerance;
                }
            }
            break;
        case Step::Kind::kUntilImage:
            if (screen)
                finished =
                    matches(*screen, _images.at(s.image), resolve(s.at[0], true), resolve(s.at[1], false), s.tolerance);
            break;
        case Step::Kind::kFind:
            if (screen && (ms >= _readyAt)) {
                const int x0 = s.hasBox ? resolve(s.at[0], true) : 0;
                const int y0 = s.hasBox ? resolve(s.at[1], false) : 0;
                const int x1 = s.hasBox ? resolve(s.at[2], true) : screen->w;
                const int y1 = s.hasBox ? resolve(s.at[3], false) : screen->h;
                finished = find(*screen, _images.at(s.image), x0, y0, x1, y1, s.tolerance, _foundX, _foundY);
                if (finished)
                    _log.push_back(text::format("%llu ms: found %s at %d, %d", (unsigned long long)ms, s.image.c_str(),
                                                _foundX, _foundY));
                else
                    _readyAt = ms + kSearchEvery;
            }
            break;
        default:
            // An action: done once what it gave is out.
            finished = ms >= _readyAt;
            break;
        }
        const bool waitsOnScreen =
            s.kind == Step::Kind::kUntilPixel || s.kind == Step::Kind::kUntilImage || s.kind == Step::Kind::kFind;
        if (!finished) {
            if (waitsOnScreen && ms >= _startedAt + _timeout)
                _failure = text::format("line %d: not seen in %llu ms", s.line, (unsigned long long)_timeout);
            break;
        }
        ++_line;
        _begun = false;
    }
    // A step begun now gives what's due now, with the frame that let it.
    std::stable_sort(_pending.begin(), _pending.end(), [](const Due &a, const Due &b) { return a.at < b.at; });
    while (!_pending.empty() && _pending.front().at <= ms) {
        out.push_back(_pending.front().action);
        _pending.erase(_pending.begin());
    }
    return out;
}

bool InputScript::watching(uint64_t ms) const {
    constexpr uint64_t kRuleLook = 250;
    for (const Rule &rule : _rules)
        if (rule.done && ms >= _rulesLookedAt + kRuleLook)
            return true;
    if (_line >= _steps.size())
        return false;
    const Step::Kind k = _steps[_line].kind;
    return k == Step::Kind::kUntilPixel || k == Step::Kind::kUntilImage || k == Step::Kind::kFind;
}

bool InputScript::matches(const image::Image &screen, const image::Image &pattern, int x, int y, int tolerance) {
    if (x < 0 || y < 0 || x + pattern.w > screen.w || y + pattern.h > screen.h)
        return false;
    long long sum = 0;
    long long count = 0;
    for (int py = 0; py < pattern.h; ++py)
        for (int px = 0; px < pattern.w; ++px) {
            const uint8_t *p = pattern.pixel(px, py);
            if (p[3] < 128)
                continue;
            const uint8_t *s = screen.pixel(x + px, y + py);
            sum += std::abs(s[0] - p[0]) + std::abs(s[1] - p[1]) + std::abs(s[2] - p[2]);
            count += 3;
        }
    return count > 0 && sum <= (long long)tolerance * count;
}

bool InputScript::find(const image::Image &screen, const image::Image &pattern, int x0, int y0, int x1, int y1,
                       int tolerance, int &foundX, int &foundY) {
    // A coarse pass over every place on a sparse grid of the pattern's
    // texels, then the whole pattern where that passed; the best wins.
    constexpr int kSparse = 4;
    x0 = std::max(0, x0), y0 = std::max(0, y0);
    x1 = std::min(screen.w, x1) - pattern.w, y1 = std::min(screen.h, y1) - pattern.h;
    long long best = -1;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            long long sum = 0;
            long long count = 0;
            for (int py = 0; py < pattern.h; py += kSparse)
                for (int px = 0; px < pattern.w; px += kSparse) {
                    const uint8_t *p = pattern.pixel(px, py);
                    if (p[3] < 128)
                        continue;
                    const uint8_t *s = screen.pixel(x + px, y + py);
                    sum += std::abs(s[0] - p[0]) + std::abs(s[1] - p[1]) + std::abs(s[2] - p[2]);
                    count += 3;
                }
            if (count == 0 || sum > (long long)tolerance * count * 2 || !matches(screen, pattern, x, y, tolerance))
                continue;
            long long whole = 0;
            for (int py = 0; py < pattern.h; ++py)
                for (int px = 0; px < pattern.w; ++px) {
                    const uint8_t *p = pattern.pixel(px, py);
                    if (p[3] < 128)
                        continue;
                    const uint8_t *s = screen.pixel(x + px, y + py);
                    whole += std::abs(s[0] - p[0]) + std::abs(s[1] - p[1]) + std::abs(s[2] - p[2]);
                }
            if (best < 0 || whole < best) {
                best = whole;
                foundX = x + pattern.w / 2;
                foundY = y + pattern.h / 2;
            }
        }
    return best >= 0;
}

} // namespace reluva::tools
