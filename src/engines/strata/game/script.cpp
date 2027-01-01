// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/game/script.h"

#include "engines/strata/game/world.h"

#include <cctype>
#include <cstdlib>

namespace reluva::strata {

namespace {

constexpr size_t kMostText = 1 << 20;
constexpr size_t kMostHandlers = 256;
constexpr size_t kMostVariables = 256;
constexpr size_t kMostSteps = 1 << 16;
constexpr int kMostNumber = 1000000000;
constexpr int kMostTag = 1 << 20;
constexpr int kMostSeconds = 3600; // a wait's or every's

bool words(std::string_view line, std::vector<std::string> &out) {
    static thread_local std::vector<ScriptWord> found;
    size_t comment = 0;
    const bool closed = scriptWords(line, found, comment);
    out.clear();
    for (ScriptWord &w : found)
        out.push_back(std::move(w.text));
    return closed;
}

bool wholeNumber(const std::string &s, int low, int high, int &out) {
    if (s.empty())
        return false;
    char *end = nullptr;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    if (*end != '\0' || v < low || v > high)
        return false;
    out = int(v);
    return true;
}

// Seconds as ticks: whole and up to three decimals, so the sum is made the same on every system.
bool seconds(const std::string &s, int &ticks) {
    const size_t dot = s.find('.');
    const std::string whole = s.substr(0, dot);
    const std::string part = dot == std::string::npos ? std::string() : s.substr(dot + 1);
    int w = 0;
    if (!(whole.empty() && !part.empty()) && !wholeNumber(whole, 0, kMostSeconds, w))
        return false;
    if (part.size() > 3 || (dot != std::string::npos && part.empty()))
        return false;
    int thousandths = 0;
    for (size_t i = 0; i < 3; ++i) {
        const char c = i < part.size() ? part[i] : '0';
        if (!std::isdigit(static_cast<unsigned char>(c)))
            return false;
        thousandths = thousandths * 10 + (c - '0');
    }
    const int64_t total = int64_t(w) * 1000 + thousandths;
    if (total > int64_t(kMostSeconds) * 1000)
        return false;
    ticks = int((total * kTicRate + 500) / 1000);
    return true;
}

bool isName(const std::string &s) {
    return scriptName(s);
}

class Compiler {
public:
    Compiler(const ThingCatalog &things, Script &out) : _things(things), _out(out) {}

    std::optional<ScriptError> line(int number, const std::vector<std::string> &w) {
        _line = number;
        if (w.empty())
            return std::nullopt;
        const std::string &cmd = w[0];
        if (cmd == "on")
            return begin(w);
        if (!_handler)
            return fail("\"" + cmd + "\" is outside an \"on\" block");
        if (cmd == "end")
            return end(w);
        if (cmd == "else")
            return otherwise(w);
        if (cmd == "if")
            return when(w);
        return command(w);
    }

    std::optional<ScriptError> finish() {
        if (_handler)
            return ScriptError{_handler->line, "the \"on\" block starting here has no \"end\""};
        return std::nullopt;
    }

private:
    struct Open {
        size_t test;     // the if's step
        size_t skip = 0; // its else's jump, past the else's steps
        bool hasElse = false;
    };

    std::optional<ScriptError> fail(std::string message) const { return ScriptError{_line, std::move(message)}; }

    std::optional<ScriptError> arity(const std::vector<std::string> &w, size_t low, size_t high) const {
        if (w.size() - 1 < low || w.size() - 1 > high)
            return fail("\"" + w[0] + "\" takes " +
                        (low == high ? std::to_string(low) : std::to_string(low) + " to " + std::to_string(high)) +
                        (high == 1 ? " word" : " words") + " after it");
        return std::nullopt;
    }

    std::optional<ScriptError> begin(const std::vector<std::string> &w) {
        if (_handler)
            return fail("an \"on\" block starts inside another: the one before has no \"end\"");
        if (w.size() < 2)
            return fail("\"on\" needs an event: start, trigger, enter, killed or every");
        ScriptHandler h;
        h.line = _line;
        const std::string &e = w[1];
        if (e == "start") {
            if (w.size() != 2)
                return fail("\"on start\" takes nothing after it");
            h.event = ScriptEvent::kStart;
        } else if (e == "trigger" || e == "enter" || e == "killed") {
            h.event = e == "trigger" ? ScriptEvent::kTrigger
                      : e == "enter" ? ScriptEvent::kEnter
                                     : ScriptEvent::kKilled;
            if (w.size() != 3 || !wholeNumber(w[2], 1, kMostTag, h.arg))
                return fail("\"on " + e + "\" needs a tag, a whole number from 1");
        } else if (e == "every") {
            h.event = ScriptEvent::kEvery;
            if (w.size() != 3 || !seconds(w[2], h.arg) || h.arg < 1)
                return fail("\"on every\" needs a time in seconds, more than 0 and at most 3600");
        } else {
            return fail("\"" + e + "\" isn't an event: start, trigger, enter, killed or every");
        }
        if (_out.handlers.size() >= kMostHandlers)
            return fail("a script has at most 256 \"on\" blocks");
        _out.handlers.push_back(std::move(h));
        _handler = &_out.handlers.back();
        return std::nullopt;
    }

    std::optional<ScriptError> end(const std::vector<std::string> &w) {
        if (auto e = arity(w, 0, 0))
            return e;
        if (!_open.empty()) {
            const Open o = _open.back();
            _open.pop_back();
            const int here = int(_handler->steps.size());
            if (o.hasElse)
                _handler->steps[o.skip].target = here;
            else
                _handler->steps[o.test].target = here;
            return std::nullopt;
        }
        _handler = nullptr;
        return std::nullopt;
    }

    std::optional<ScriptError> otherwise(const std::vector<std::string> &w) {
        if (auto e = arity(w, 0, 0))
            return e;
        if (_open.empty() || _open.back().hasElse)
            return fail("\"else\" with no \"if\" before it");
        Open &o = _open.back();
        o.hasElse = true;
        o.skip = _handler->steps.size();
        ScriptStep jump;
        jump.op = ScriptOp::kJump;
        if (auto e = add(jump))
            return e;
        _handler->steps[o.test].target = int(_handler->steps.size());
        return std::nullopt;
    }

    std::optional<ScriptError> when(const std::vector<std::string> &w) {
        ScriptStep s;
        s.op = ScriptOp::kIf;
        if (w.size() == 2) {
            s.compare = ScriptCompare::kNonZero;
            if (auto e = variable(w[1], s.var))
                return e;
        } else if (w.size() == 3 && w[1] == "not") {
            s.compare = ScriptCompare::kZero;
            if (auto e = variable(w[2], s.var))
                return e;
        } else if (w.size() == 4) {
            const std::string &op = w[2];
            static const std::pair<const char *, ScriptCompare> kOps[] = {
                {"=", ScriptCompare::kEqual},      {"!=", ScriptCompare::kNotEqual},
                {"<", ScriptCompare::kLess},       {">", ScriptCompare::kGreater},
                {"<=", ScriptCompare::kLessEqual}, {">=", ScriptCompare::kGreaterEqual}};
            bool found = false;
            for (const auto &[name, c] : kOps)
                if (op == name) {
                    s.compare = c;
                    found = true;
                }
            if (!found)
                return fail("\"" + op + "\" isn't a comparison: =, !=, <, >, <= or >=");
            if (auto e = variable(w[1], s.var))
                return e;
            if (auto e = value(w[3], s.value))
                return e;
        } else {
            return fail("\"if\" takes a variable, \"not\" and a variable, or a variable, a comparison and a value");
        }
        _open.push_back({_handler->steps.size()});
        return add(s);
    }

    std::optional<ScriptError> command(const std::vector<std::string> &w) {
        const std::string &cmd = w[0];
        ScriptStep s;
        if (cmd == "message") {
            if (auto e = arity(w, 1, 1))
                return e;
            if (w[1].size() < 2 || w[1][0] != '"')
                return fail("\"message\" needs its text in quotes");
            s.op = ScriptOp::kMessage;
            s.text = w[1].substr(1, w[1].size() - 2);
        } else if (cmd == "special") {
            if (auto e = arity(w, 2, 2))
                return e;
            const auto action = actionFromName(w[1]);
            if (!action || !worksSectors(*action))
                return fail("\"" + w[1] +
                            "\" isn't an action a script can run on a tag: door, door_open, door_close, lift, "
                            "floor_raise, floor_lower, ceiling_raise, ceiling_lower, crusher, crusher_stop, "
                            "stairs, lift_endless, lift_stop, elevator, lights_on or lights_off");
            s.op = ScriptOp::kSpecial;
            s.special.action = *action;
            if (auto e = tag(w[2], s.tag))
                return e;
        } else if (cmd == "set" || cmd == "add") {
            if (auto e = arity(w, 2, 2))
                return e;
            s.op = cmd == "set" ? ScriptOp::kSet : ScriptOp::kAdd;
            if (auto e = variable(w[1], s.var))
                return e;
            if (auto e = value(w[2], s.value))
                return e;
        } else if (cmd == "wait") {
            if (auto e = arity(w, 1, 1))
                return e;
            s.op = ScriptOp::kWait;
            if (!seconds(w[1], s.value.number))
                return fail("\"wait\" needs a time in seconds, from 0 to 3600, with three decimals at most");
        } else if (cmd == "sound") {
            if (auto e = arity(w, 1, 1))
                return e;
            s.op = ScriptOp::kSound;
            for (int i = 1; i < int(Sound::kCount); ++i)
                if (w[1] == soundName(Sound(i)))
                    s.sound = Sound(i);
            if (s.sound == Sound::kNone)
                return fail("\"" + w[1] + "\" isn't one of Strata's sounds");
        } else if (cmd == "spawn" || cmd == "give") {
            if (auto e = arity(w, cmd == "spawn" ? 2 : 1, cmd == "spawn" ? 2 : 1))
                return e;
            s.op = cmd == "spawn" ? ScriptOp::kSpawn : ScriptOp::kGive;
            s.def = _things.find(w[1]);
            if (s.def < 0)
                return fail("\"" + w[1] + "\" isn't a kind of thing");
            const ThingKind kind = _things[s.def].kind;
            if (s.op == ScriptOp::kGive && kind != ThingKind::kPickup)
                return fail("\"" + w[1] + "\" isn't something to pick up, so it can't be given");
            if (s.op == ScriptOp::kSpawn && (kind == ThingKind::kPlayerStart || kind == ThingKind::kTeleportDest))
                return fail("\"" + w[1] + "\" is a place, not a thing that can be spawned");
            if (s.op == ScriptOp::kSpawn)
                if (auto e = tag(w[2], s.tag))
                    return e;
        } else if (cmd == "light") {
            if (auto e = arity(w, 2, 2))
                return e;
            s.op = ScriptOp::kLight;
            if (auto e = tag(w[1], s.tag))
                return e;
            if (!wholeNumber(w[2], 0, 255, s.value.number))
                return fail("\"light\" needs a light from 0 to 255");
        } else if (cmd == "exit" || cmd == "secret_exit" || cmd == "stop") {
            if (auto e = arity(w, 0, 0))
                return e;
            s.op = cmd == "exit" ? ScriptOp::kExit : cmd == "stop" ? ScriptOp::kStop : ScriptOp::kSecretExit;
        } else {
            return fail("\"" + cmd + "\" isn't a command");
        }
        return add(s);
    }

    std::optional<ScriptError> add(ScriptStep s) {
        if (_handler->steps.size() >= kMostSteps)
            return fail("an \"on\" block has at most 65536 steps");
        s.line = _line;
        _handler->steps.push_back(std::move(s));
        return std::nullopt;
    }

    std::optional<ScriptError> tag(const std::string &w, int &out) const {
        if (!wholeNumber(w, 1, kMostTag, out))
            return fail("\"" + w + "\" isn't a tag, a whole number from 1");
        return std::nullopt;
    }

    std::optional<ScriptError> variable(const std::string &w, int &out) {
        if (!isName(w))
            return fail("\"" + w +
                        "\" isn't a variable's name: small letters, digits and _, not starting with a digit");
        for (size_t i = 0; i < _out.variables.size(); ++i)
            if (_out.variables[i] == w) {
                out = int(i);
                return std::nullopt;
            }
        if (_out.variables.size() >= kMostVariables)
            return fail("a script has at most 256 variables");
        out = int(_out.variables.size());
        _out.variables.push_back(w);
        return std::nullopt;
    }

    std::optional<ScriptError> value(const std::string &w, ScriptValue &out) {
        if (wholeNumber(w, -kMostNumber, kMostNumber, out.number)) {
            out.variable = false;
            return std::nullopt;
        }
        out.variable = true;
        if (isName(w))
            return variable(w, out.number);
        return fail("\"" + w + "\" is neither a whole number, at most a billion either way, nor a variable");
    }

    const ThingCatalog &_things;
    Script &_out;
    ScriptHandler *_handler = nullptr;
    std::vector<Open> _open;
    int _line = 0;
};

} // namespace

// A "..." is one word, its quotes kept so a message is told from a name; # to the line's end is a comment, but not
// inside quotes.
bool scriptWords(std::string_view line, std::vector<ScriptWord> &out, size_t &comment) {
    out.clear();
    comment = line.size();
    size_t i = 0;
    while (i < line.size()) {
        const char c = line[i];
        if (c == '#') {
            comment = i;
            break;
        }
        if (std::isspace(static_cast<unsigned char>(c))) {
            ++i;
            continue;
        }
        if (c == '"') {
            const size_t close = line.find('"', i + 1);
            if (close == std::string_view::npos) {
                out.push_back({i, std::string(line.substr(i))});
                return false;
            }
            out.push_back({i, std::string(line.substr(i, close - i + 1))});
            i = close + 1;
            continue;
        }
        size_t end = i;
        while (end < line.size() && !std::isspace(static_cast<unsigned char>(line[end])) && line[end] != '#')
            ++end;
        out.push_back({i, std::string(line.substr(i, end - i))});
        i = end;
    }
    return true;
}

bool scriptName(std::string_view s) {
    if (s.empty() || !(std::islower(static_cast<unsigned char>(s[0])) || s[0] == '_'))
        return false;
    for (const char c : s)
        if (!(std::islower(static_cast<unsigned char>(c)) || std::isdigit(static_cast<unsigned char>(c)) || c == '_'))
            return false;
    return true;
}

const std::vector<std::string> &scriptEvents() {
    static const std::vector<std::string> kEvents{"start", "trigger", "enter", "killed", "every"};
    return kEvents;
}

const std::vector<std::string> &scriptCommands() {
    static const std::vector<std::string> kCommands{"message", "special", "set",   "add",         "wait", "sound",
                                                    "spawn",   "give",    "light", "secret_exit", "exit", "stop"};
    return kCommands;
}

const std::vector<std::string> &scriptComparisons() {
    static const std::vector<std::string> kComparisons{"=", "!=", "<", ">", "<=", ">="};
    return kComparisons;
}

std::vector<std::string> scriptActions() {
    std::vector<std::string> out;
    for (int a = 0; a < int(Action::kCount); ++a)
        if (worksSectors(Action(a)))
            out.emplace_back(actionName(Action(a)));
    return out;
}

std::vector<std::string> scriptSounds() {
    std::vector<std::string> out;
    for (int i = 1; i < int(Sound::kCount); ++i)
        out.emplace_back(soundName(Sound(i)));
    return out;
}

bool worksSectors(Action a) {
    switch (a) {
    case Action::kDoor:
    case Action::kDoorOpen:
    case Action::kDoorClose:
    case Action::kLift:
    case Action::kFloorRaise:
    case Action::kFloorLower:
    case Action::kCeilingRaise:
    case Action::kCeilingLower:
    case Action::kCrusher:
    case Action::kCrusherStop:
    case Action::kStairs:
    case Action::kLiftEndless:
    case Action::kLiftStop:
    case Action::kElevator:
    case Action::kLightsOn:
    case Action::kLightsOff:
        return true;
    default:
        return false;
    }
}

std::optional<ScriptError> compileScript(std::string_view text, const ThingCatalog &things, Script &out) {
    out = Script();
    if (text.size() > kMostText)
        return ScriptError{0, "the script is longer than a megabyte"};
    Compiler c(things, out);
    std::vector<std::string> w;
    int number = 0;
    for (size_t at = 0; at <= text.size();) {
        size_t nl = text.find('\n', at);
        if (nl == std::string_view::npos)
            nl = text.size();
        std::string_view line = text.substr(at, nl - at);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        ++number;
        std::optional<ScriptError> e;
        if (!words(line, w))
            e = ScriptError{number, "a quote with no quote closing it"};
        else
            e = c.line(number, w);
        if (e) {
            out = Script();
            return e;
        }
        at = nl + 1;
    }
    if (auto e = c.finish()) {
        out = Script();
        return e;
    }
    return std::nullopt;
}

} // namespace reluva::strata
