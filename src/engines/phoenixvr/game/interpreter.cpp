// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/game/interpreter.h"

#include "common/fs.h"

#include <cstdint>
#include <cstdlib>
#include <utility>

namespace reluva::phoenixvr {

namespace {

struct Named {
    const char *name;
    float value;
};

// The constants game.exe knows (0x480b90), but for the keys of a run of
// letters, digits, keypad digits and F keys, which `constant` works out;
// keys are Windows' key codes.
constexpr Named kConstants[] = {
    {"_OFF", 0},
    {"_ON", 1},
    {"_FALSE", 0},
    {"_TRUE", 1},
    {"_BLEND_ALPHA", 0},
    {"_BLEND_ADD", 1},
    {"_BLEND_AVERAGE", 2},
    {"_CURSOR_STATIC", 1},
    {"_CURSOR_BOUND", 2},
    {"_CURSOR_FOLLOW", 3},
    {"_IN_EVENT", 0},
    {"_OUT_EVENT", 1},
    {"_CLIC_EVENT", 2},
    {"_ON_IDDLE", 0},
    {"_ON_TEST", 1},
    {"_ON_WARP", 0},
    {"_ON_SCREEN", 1},
    {"_FADE_OUT", 0},
    {"_FADE_IN", 1},
    {"_FILTER_NONE", 0},
    {"_FILTER_AUTO", 1},
    {"_FILTER_ALWAYS", 2},
    {"_KEY_BACK", 8},
    {"_KEY_TAB", 9},
    {"_KEY_RETURN", 13},
    {"_KEY_ESCAPE", 27},
    {"_KEY_SPACE", 32},
    {"_KEY_PRIOR", 33},
    {"_KEY_NEXT", 34},
    {"_KEY_END", 35},
    {"_KEY_HOME", 36},
    {"_KEY_LEFT", 37},
    {"_KEY_UP", 38},
    {"_KEY_RIGHT", 39},
    {"_KEY_DOWN", 40},
    {"_KEY_INSERT", 45},
    {"_KEY_DELETE", 46},
    {"_KEY_HELP", 47},
    {"_KEY_MULTIPLY", 106},
    {"_KEY_ADD", 107},
    {"_KEY_SEPARATOR", 108},
    {"_KEY_SUBSTRACT", 109},
    {"_KEY_DECIMAL", 110},
    {"_KEY_DIVIDE", 111},
    {"_KEY_LSHIFT", 160},
    {"_KEY_RSHIFT", 161},
    {"_KEY_LCONTROL", 162},
    {"_KEY_RCONTROL", 163},
};

std::optional<float> keyRun(std::string_view key) {
    if (key.size() == 1 && key[0] >= '0' && key[0] <= '9')
        return static_cast<float>(key[0]);
    if (key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z')
        return static_cast<float>(key[0]);
    if (key.size() == 4 && key.substr(0, 3) == "NUM" && key[3] >= '0' && key[3] <= '9')
        return static_cast<float>(96 + key[3] - '0');
    if (key.size() == 2 && key[0] == 'F' && key[1] >= '1' && key[1] <= '8')
        return static_cast<float>(112 + key[1] - '1');
    return std::nullopt;
}

// The number a word starts with, as the game reads one (sscanf's "%f").
std::optional<float> leadingNumber(std::string_view word) {
    const std::string text(word);
    char *end = nullptr;
    const float value = std::strtof(text.c_str(), &end);
    if (end == text.c_str())
        return std::nullopt;
    return value;
}

// game.exe turns a float to a whole number by cutting off its fraction (0x45fa10).
int32_t truncated(float f) {
    return static_cast<int32_t>(f);
}

// A command that sets its first argument, a variable, to `op` of the other two.
Command operation(float (*op)(float, float)) {
    return [op](Interpreter &in, const Statement &st) {
        if (!checkArgs(in, st, 3))
            return Flow::kGoOn;
        if (!in.variable(st.args[0])) {
            in.report(st.line, "unknown token '" + st.args[0] + "'");
            return Flow::kGoOn;
        }
        float values[2] = {};
        for (size_t i = 0; i < 2; i++) {
            const std::optional<float> v = in.evaluate(st.args[1 + i]);
            if (!v) {
                in.report(st.line, "unknown token '" + st.args[1 + i] + "'");
                return Flow::kGoOn;
            }
            values[i] = *v;
        }
        in.setVariable(st.args[0], op(values[0], values[1]));
        return Flow::kGoOn;
    };
}

} // namespace

std::optional<float> constant(std::string_view name) {
    for (const Named &c : kConstants)
        if (name == c.name)
            return c.value;
    if (name.substr(0, 5) == "_KEY_")
        return keyRun(name.substr(5));
    return std::nullopt;
}

void Interpreter::load(const Script &script) {
    _variables.clear();
    _ended = false;
    for (const phoenixvr::Variable &v : script.variables) {
        const float start = v.value.empty() ? 0.0f : leadingNumber(v.value).value_or(0.0f);
        bool known = false;
        for (Variable &have : _variables)
            if (have.name == v.name) {
                have.value = start;
                known = true;
            }
        if (!known)
            _variables.push_back({v.name, start});
    }
}

std::optional<float> Interpreter::variable(std::string_view name) const {
    for (const Variable &v : _variables)
        if (v.name == name)
            return v.value;
    return std::nullopt;
}

bool Interpreter::setVariable(std::string_view name, float value) {
    for (Variable &v : _variables)
        if (v.name == name) {
            v.value = value;
            return true;
        }
    return false;
}

std::optional<float> Interpreter::evaluate(std::string_view word) const {
    if (word.empty())
        return std::nullopt;
    if (word[0] == '_')
        if (const std::optional<float> c = constant(word))
            return c;
    if (const std::optional<float> v = variable(word))
        return v;
    return leadingNumber(word);
}

void Interpreter::define(std::string_view name, Command command) {
    _commands[fs::toLower(name)] = std::move(command);
}

Flow Interpreter::run(const std::vector<Statement> &lines) {
    for (const Statement &st : lines)
        if (statement(st) == Flow::kStop)
            return Flow::kStop;
    return Flow::kGoOn;
}

Flow Interpreter::statement(const Statement &st) {
    switch (st.kind) {
    case Statement::Kind::kAssign: {
        if (!variable(st.name)) {
            report(st.line, "unknown command '" + st.name + "'");
            return Flow::kGoOn;
        }
        const std::optional<float> value = evaluate(st.args.empty() ? "" : st.args[0]);
        if (!value) {
            report(st.line, "unknown token '" + (st.args.empty() ? std::string() : st.args[0]) + "'");
            return Flow::kGoOn;
        }
        setVariable(st.name, *value);
        return Flow::kGoOn;
    }
    case Statement::Kind::kIf:
        return run(holds(st) ? st.then : st.otherwise);
    case Statement::Kind::kCommand:
        break;
    }
    const auto found = _commands.find(fs::toLower(st.name));
    if (found == _commands.end()) {
        if (_unknown)
            return _unknown(*this, st);
        report(st.line, "unknown command '" + st.name + "'");
        return Flow::kGoOn;
    }
    return found->second(*this, st);
}

std::optional<bool> Interpreter::condition(const Condition &cond, int line) {
    const std::optional<float> left = evaluate(cond.left);
    if (!left) {
        report(line, "unknown token '" + cond.left + "'");
        return std::nullopt;
    }
    if (cond.op.empty())
        return *left != 0.0f;
    const std::optional<float> right = evaluate(cond.right);
    if (!right) {
        report(line, "unknown token '" + cond.right + "'");
        return std::nullopt;
    }
    const float a = *left;
    const float b = *right;
    if (cond.op == "=")
        return a == b;
    if (cond.op == "!=")
        return a != b;
    if (cond.op == "<")
        return a < b;
    if (cond.op == ">")
        return a > b;
    if (cond.op == "<=")
        return a <= b;
    if (cond.op == ">=")
        return a >= b;
    report(line, "unknown condition '" + cond.op + "'");
    return std::nullopt;
}

bool Interpreter::holds(const Statement &st) {
    // Every condition is weighed, none skipped once the answer is known; one
    // the game can't weigh ends the weighing with the answer as it stands.
    bool result = !st.any;
    for (const Condition &cond : st.conditions) {
        const std::optional<bool> one = condition(cond, st.line);
        if (!one)
            return result;
        result = st.any ? result || *one : result && *one;
    }
    return result;
}

Flow Interpreter::enter(const Warp &warp) {
    resetHover();
    const Test *test = warp.test(-1);
    if (!test)
        return Flow::kGoOn;
    return run(test->hasEnter ? test->enter : test->lines);
}

Flow Interpreter::click(const Test &test) {
    if (test.hasClick)
        return run(test.click);
    if (test.hasEnter || test.hasLeave)
        return Flow::kGoOn;
    return run(test.lines);
}

void Interpreter::resetHover() {
    _inside.clear();
    _insideSprites.clear();
}

Interpreter::Hovered Interpreter::hover(const Warp &warp, const std::vector<bool> &inside, bool clicked, bool sprites) {
    std::vector<bool> &was = sprites ? _insideSprites : _inside;
    was.resize(inside.size(), false);
    std::vector<int> left;
    std::vector<int> entered;
    for (size_t i = 0; i < inside.size(); i++) {
        if (was[i] && !inside[i])
            left.push_back(static_cast<int>(i));
        if (!was[i] && inside[i])
            entered.push_back(static_cast<int>(i));
        was[i] = inside[i];
    }
    // What [out] and [in] come to doesn't stop the others' (0x449a52, 0x449ac6).
    for (int i : left)
        if (const Test *t = warp.test(i, sprites); t && t->hasLeave)
            run(t->leave);
    for (int i : entered)
        if (const Test *t = warp.test(i, sprites); t && t->hasEnter)
            run(t->enter);
    Hovered out;
    if (!clicked)
        return out;
    for (size_t i = 0; i < inside.size(); i++) {
        const Test *t = warp.test(static_cast<int>(i), sprites);
        if (!inside[i] || !t)
            continue;
        // A test under the pointer takes the click, whether it runs anything (0x449b92, 0x43d82f).
        out.clickTaken = true;
        if (click(*t) == Flow::kStop && !sprites) {
            out.flow = Flow::kStop;
            return out;
        }
    }
    return out;
}

Flow Interpreter::event(const Warp &warp, int n, int kind) {
    // The first test numbered n with the part asked for; a click's, the first numbered n.
    for (const Test &t : warp.tests) {
        if (t.id != n || t.sub)
            continue;
        if (kind == 0 && t.hasEnter)
            return run(t.enter);
        if (kind == 1 && t.hasLeave)
            return run(t.leave);
        if (kind == 2)
            return run(t.hasClick ? t.click : t.lines);
    }
    return Flow::kGoOn;
}

void Interpreter::report(int line, const std::string &message) {
    _reports.push_back("line " + std::to_string(line) + ": " + message);
}

std::vector<std::string> Interpreter::takeReports() {
    return std::exchange(_reports, {});
}

bool checkArgs(Interpreter &interpreter, const Statement &st, size_t args) {
    if (st.args.size() == args)
        return true;
    interpreter.report(st.line, st.name + " - number of parameters error (" + std::to_string(args) + ")");
    return false;
}

void defineCoreCommands(Interpreter &interpreter) {
    interpreter.define("add", operation([](float a, float b) { return a + b; }));
    interpreter.define("sub", operation([](float a, float b) { return a - b; }));
    interpreter.define("mul", operation([](float a, float b) { return a * b; }));
    interpreter.define("div", operation([](float a, float b) { return a / b; }));
    interpreter.define("and",
                       operation([](float a, float b) { return static_cast<float>(truncated(a) & truncated(b)); }));
    interpreter.define("or",
                       operation([](float a, float b) { return static_cast<float>(truncated(a) | truncated(b)); }));
    interpreter.define("not", [](Interpreter &in, const Statement &st) {
        if (!checkArgs(in, st, 1))
            return Flow::kGoOn;
        const std::optional<float> v = in.variable(st.args[0]);
        if (!v) {
            in.report(st.line, "unknown token '" + st.args[0] + "'");
            return Flow::kGoOn;
        }
        in.setVariable(st.args[0], *v == 0.0f ? 1.0f : 0.0f);
        return Flow::kGoOn;
    });
    const Command end = [](Interpreter &in, const Statement &st) {
        if (!checkArgs(in, st, 0))
            return Flow::kGoOn;
        in.endScript();
        return Flow::kStop;
    };
    interpreter.define("end", end);
    interpreter.define("end_script", end);
    interpreter.define("quit_script", end);
    interpreter.define("break", [](Interpreter &, const Statement &) { return Flow::kStop; });
}

} // namespace reluva::phoenixvr
