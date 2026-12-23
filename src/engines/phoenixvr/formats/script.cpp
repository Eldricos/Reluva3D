// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/formats/script.h"

#include "common/fs.h"

#include <cctype>
#include <charconv>

namespace reluva::phoenixvr {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.remove_suffix(1);
    return s;
}

bool isName(std::string_view s) {
    if (s.empty() || std::isdigit(static_cast<unsigned char>(s[0])))
        return false;
    for (char c : s)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_')
            return false;
    return true;
}

bool parseInt(std::string_view s, int &out) {
    s = trim(s);
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc() && end == s.data() + s.size();
}

std::string_view withoutComment(std::string_view line) {
    for (size_t i = 0; i < line.size(); i++)
        if (line[i] == ';' || (line[i] == '/' && i + 1 < line.size() && line[i + 1] == '/'))
            return line.substr(0, i);
    return line;
}

std::vector<std::string> splitList(std::string_view s) {
    std::vector<std::string> out;
    for (;;) {
        const size_t comma = s.find(',');
        out.emplace_back(trim(s.substr(0, comma)));
        if (comma == std::string_view::npos)
            return out;
        s.remove_prefix(comma + 1);
    }
}

// The game's reader takes a run of `=`, `!`, `<` and `>` as one word
// (0x43ad80), so `a>=3` is `a`, `>=`, `3`.
bool parseCondition(std::string_view s, Condition &out) {
    const size_t at = s.find_first_of("=!<>");
    if (at == std::string_view::npos) {
        out = {std::string(trim(s)), "", ""};
        return !out.left.empty();
    }
    const size_t end = s.find_first_not_of("=!<>", at);
    out.left = trim(s.substr(0, at));
    out.op = s.substr(at, end - at);
    out.right = end == std::string_view::npos ? "" : trim(s.substr(end));
    static const char *const kOps[] = {"=", "!=", "<", ">", "<=", ">="};
    bool known = false;
    for (const char *op : kOps)
        known = known || out.op == op;
    return known && !out.left.empty() && !out.right.empty();
}

class Parser {
public:
    explicit Parser(Script &out) : _out(out) {}

    Error line(int number, std::string_view text) {
        _line = number;
        text = trim(withoutComment(text));
        if (text.empty())
            return Error::success();
        if (text.front() == '[')
            return mark(text);
        // The game passes over a line in no test, before any warp or a warp's first, unreported, as runs showed.
        if (!_part)
            return Error::success();
        Statement st;
        st.line = _line;
        if (const size_t paren = text.find('(');
            paren != std::string_view::npos && isName(trim(text.substr(0, paren)))) {
            const size_t close = text.rfind(')');
            if (close == std::string_view::npos || close < paren)
                return fail("a command without its ')'");
            st.kind = Statement::Kind::kCommand;
            st.name = trim(text.substr(0, paren));
            const std::string_view args = trim(text.substr(paren + 1, close - paren - 1));
            if (!args.empty())
                st.args = splitList(args);
        } else if (const size_t eq = text.find('='); eq != std::string_view::npos && isName(trim(text.substr(0, eq)))) {
            st.kind = Statement::Kind::kAssign;
            st.name = trim(text.substr(0, eq));
            st.args.emplace_back(trim(text.substr(eq + 1)));
        } else {
            return fail("neither a command nor an assignment");
        }
        target().push_back(std::move(st));
        return Error::success();
    }

    void finish() { closeTest(); }

private:
    struct Open {
        Statement *statement;
        bool inElse;
    };

    Error fail(const std::string &what) const {
        return Error::fail("script line " + std::to_string(_line) + ": " + what);
    }

    std::vector<Statement> &target() {
        if (_open.empty())
            return *_part;
        Open &top = _open.back();
        return top.inElse ? top.statement->otherwise : top.statement->then;
    }

    // An [ifand] still open at the end of its test goes, with every line after it, unreported, as a run showed;
    // the lines before it stay. Nothing outside it was added since, so it is still its part's last.
    void closeTest() {
        if (!_open.empty())
            _part->pop_back();
        _open.clear();
        _part = nullptr;
    }

    Error mark(std::string_view text) {
        const size_t close = text.find(']');
        if (close == std::string_view::npos)
            return fail("a '[' without its ']'");
        const std::string name = fs::toLower(text.substr(1, close - 1));
        std::string_view value = trim(text.substr(close + 1));
        if (!value.empty() && value.front() == ':')
            value = trim(value.substr(1));

        if (name == "var") {
            Variable v;
            v.line = _line;
            const size_t eq = value.find('=');
            v.name = trim(value.substr(0, eq));
            if (eq != std::string_view::npos)
                v.value = trim(value.substr(eq + 1));
            if (!isName(v.name))
                return fail("a variable without a name");
            _out.variables.push_back(std::move(v));
            return Error::success();
        }
        if (name == "warp") {
            closeTest();
            const std::vector<std::string> files = splitList(value);
            if (files.empty() || files[0].empty())
                return fail("a warp without its picture");
            Warp w;
            w.line = _line;
            w.picture = files[0];
            if (files.size() > 1)
                w.hotSpots = files[1];
            _out.warps.push_back(std::move(w));
            return Error::success();
        }
        if (name == "test" || name == "stest") {
            closeTest();
            if (_out.warps.empty())
                return fail("a test before any warp");
            Test t;
            t.line = _line;
            t.sub = name == "stest";
            if (!parseInt(value, t.id))
                return fail("a test without its number");
            std::vector<Test> &tests = _out.warps.back().tests;
            tests.push_back(std::move(t));
            _part = &tests.back().lines;
            return Error::success();
        }
        if (name == "clic" || name == "in" || name == "out") {
            if (!_part || _out.warps.empty() || _out.warps.back().tests.empty())
                return fail("[" + name + "] outside a test");
            if (!_open.empty())
                return fail("[" + name + "] inside an [ifand]");
            Test &t = _out.warps.back().tests.back();
            bool &has = name == "clic" ? t.hasClick : name == "in" ? t.hasEnter : t.hasLeave;
            has = true;
            _part = name == "clic" ? &t.click : name == "in" ? &t.enter : &t.leave;
            return Error::success();
        }
        if (name == "ifand" || name == "ifor") {
            if (!_part)
                return fail("[" + name + "] outside a test");
            Statement st;
            st.kind = Statement::Kind::kIf;
            st.line = _line;
            st.any = name == "ifor";
            for (const std::string &c : splitList(value)) {
                Condition cond;
                if (!parseCondition(c, cond))
                    return fail("a condition that isn't 'a', or 'a' and 'b' with =, !=, <, >, <= or >= between");
                st.conditions.push_back(std::move(cond));
            }
            std::vector<Statement> &into = target();
            into.push_back(std::move(st));
            _open.push_back({&into.back(), false});
            return Error::success();
        }
        if (name == "else") {
            if (_open.empty() || _open.back().inElse)
                return fail("an [else] with no [ifand] open");
            _open.back().inElse = true;
            return Error::success();
        }
        if (name == "endif") {
            if (_open.empty())
                return fail("an [endif] with no [ifand] open");
            _open.pop_back();
            return Error::success();
        }
        return fail("an unknown mark [" + name + "]");
    }

    Script &_out;
    int _line = 0;
    std::vector<Statement> *_part = nullptr; // where the test's lines go
    std::vector<Open> _open;
};

} // namespace

const Test *Warp::test(int id, bool sub) const {
    for (const Test &t : tests)
        if (t.id == id && t.sub == sub)
            return &t;
    return nullptr;
}

const Warp *Script::warp(std::string_view picture) const {
    const std::string wanted = fs::toLower(picture);
    for (const Warp &w : warps)
        if (fs::toLower(w.picture) == wanted)
            return &w;
    return nullptr;
}

Error parseScript(std::string_view text, Script &out) {
    out = {};
    Parser parser(out);
    int number = 1;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        if (Error err = parser.line(number++, text.substr(0, end)))
            return err;
        if (end == std::string_view::npos)
            break;
        text.remove_prefix(end + 1);
    }
    parser.finish();
    return Error::success();
}

} // namespace reluva::phoenixvr
