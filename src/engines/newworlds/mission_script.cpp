// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/mission_script.h"
#include "engines/newworlds/bytes.h"

#include "engines/newworlds/ai_data.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <utility>

namespace reluva::newworlds {

namespace {

// Words and "quoted strings" of a line, up to a # comment.
bool tokenize(std::string_view line, std::vector<std::string>& out) {
    out.clear();
    size_t i = 0;
    while (i < line.size()) {
        const char c = line[i];
        if (std::isspace(static_cast<unsigned char>(c))) {
            ++i;
        } else if (c == '#') {
            break;
        } else if (c == '"') {
            const size_t end = line.find('"', i + 1);
            if (end == std::string_view::npos)
                return false;
            out.emplace_back(line.substr(i + 1, end - i - 1));
            i = end + 1;
        } else {
            size_t end = i;
            while (end < line.size() && !std::isspace(static_cast<unsigned char>(line[end])) && line[end] != '#')
                ++end;
            out.emplace_back(line.substr(i, end - i));
            i = end;
        }
    }
    return true;
}

bool toInt(const std::string& s, int& out) {
    if (s.empty())
        return false;
    char* end = nullptr;
    const long long v = std::strtoll(s.c_str(), &end, 10); // (long is 32 bits on Windows)
    if (*end)
        return false;
    out = int(v);
    return true;
}

using bytes::sameName;

// "colony-hub" -> "Colony hub"
std::string displayName(const std::string& id) {
    std::string s = id;
    std::replace(s.begin(), s.end(), '-', ' ');
    if (!s.empty())
        s[0] = char(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}

// The timer a failing mission ends on (a name no script can use).
const std::string kFailTimer = "\x01" "fail";

const char* sectionName(const std::string& s) {
    static const std::pair<const char*, const char*> names[] = {
        {"command", "Command"},         {"operations", "Operations"}, {"engineering", "Engineering"},
        {"science", "Science"},         {"medical", "Medical"},       {"security", "Security"},
        {"intelligence", "Intelligence"}, {"communications", "Communications"}};
    for (const auto& [id, name] : names)
        if (s == id)
            return name;
    return nullptr;
}

// The events a handler can wait for (those the game reports, and the
// script's own follow-ons), each with the least and most arguments it
// takes (-1: no most).
struct EventKind {
    const char* kind;
    int least, most;
};
constexpr EventKind kEventKinds[] = {
    {"start", 0, 0},              {"built", 1, 1},              {"built-all", 1, -1},         {"approach", 2, 2},
    {"scan-started", 2, 2},       {"scanned", 2, 2},            {"scan-lost", 2, 2},          {"scanned-nothing", 1, 1},
    {"cell-scanned", 1, 1},       {"researched", 1, 1},         {"research-available", 1, 1}, {"entered", 1, 1},
    {"captured", 1, 2},           {"capture-lost", 1, 1},       {"vacated", 1, 1},            {"held", 2, 2},
    {"destroyed", 1, 1},          {"hub-destroyed", 1, 1},      {"side-failed", 1, 1},        {"completed", 1, 1},
    {"all-completed", 0, 0},      {"timer", 1, 1},              {"signal", 1, 1},             {"mine-exhausted", 0, 0},
    {"power-low", 0, 0},          {"short-resources", 0, 0},    {"short-crew", 0, 0},         {"count", 3, 3},
    {"seen", 1, 1},               {"colony-size", 1, 2},        {"colony-total", 1, 2},       {"stock", 2, 2},
    {"key", 1, 1},                {"inside", 2, 2},             {"outside", 2, 2},            {"beamed-up", 1, 1},
    {"standing", 2, 2},           {"infection", 1, 1},          {"cured", 0, 0},              {"captured-by", 2, 3},
    {"scanned-by", 2, 2},         {"held-by", 3, 3},            {"beaten", 1, 1},             {"futile", 1, 1},
};

// Whether a handler's event is one of those, with as many arguments (a
// count's comparison one the monitors know); else why not.
std::string badEvent(const ScriptEvent& e) {
    const auto it = std::find_if(std::begin(kEventKinds), std::end(kEventKinds),
                                 [&](const EventKind& k) { return e.kind == k.kind; });
    if (it == std::end(kEventKinds))
        return "unknown event " + e.kind;
    const int n = int(e.args.size());
    if (n < it->least || (it->most >= 0 && n > it->most))
        return "wrong number of arguments for " + e.kind;
    if (e.kind == "count" && e.args[1] != "==" && e.args[1] != "<=" && e.args[1] != ">=")
        return "expected: count <what> <=|>=|== <n>";
    return {};
}

// The actions a handler can take: what each does when it runs (the kind
// of thing, as MissionRun::run carries it out), and the arguments it
// takes (fits: whether they're right, given the script; usage: how they
// should be).
enum class Op {
    Say, Complete, Reveal, Win, Lose, Timer, Research, Stop, Switch, Fail, Signal, Random, Stance, Ai, Stock, Effect
};
using Args = std::vector<std::string>;
struct Verb {
    const char* verb;
    Op op;
    bool (*fits)(const Args& a, const MissionScript& m);
    const char* usage;
};
bool isInt(const std::string& s) {
    int n;
    return toInt(s, n);
}
bool one(const Args& a, const MissionScript&) { return a.size() == 1; }
bool objectiveId(const Args& a, const MissionScript&) { return a.size() == 1 && isInt(a[0]); }
bool none(const Args& a, const MissionScript&) { return a.empty(); }
bool stock(const Args& a, const MissionScript&) { return a.size() == 2 && isInt(a[1]); }
bool zone(const Args& a, const MissionScript& m) { return !a.empty() && m.zones.count(a[0]); }
constexpr Verb kVerbs[] = {
    {"say", Op::Say, [](const Args& a, const MissionScript&) { return a.size() == 2 || a.size() == 3; },
     "say <sender> \"text\" [clip]"},
    {"complete", Op::Complete, objectiveId, "complete <objective id>"},
    {"reveal", Op::Reveal, objectiveId, "reveal <objective id>"},
    {"win", Op::Win, [](const Args&, const MissionScript&) { return true; }, "win"},
    {"lose", Op::Lose, objectiveId, "lose <objective id>"},
    {"timer", Op::Timer, [](const Args& a, const MissionScript&) { return a.size() == 2 && isInt(a[1]); },
     "timer <name> <seconds>"},
    {"research", Op::Research, one, "research <name>"},
    {"stop", Op::Stop, one, "stop <name>"},
    {"arm", Op::Switch, one, "arm <label>"},
    {"disarm", Op::Switch, one, "disarm <label>"},
    {"fail", Op::Fail,
     [](const Args& a, const MissionScript&) {
         return !a.empty() && a.size() <= 2 && isInt(a[0]) && (a.size() == 1 || isInt(a[1]));
     },
     "fail <objective id> [seconds]"},
    {"signal", Op::Signal, one, "signal <name>"},
    {"random", Op::Random, [](const Args& a, const MissionScript&) { return !a.empty(); }, "random <signal>..."},
    {"hostile", Op::Stance, one, "hostile <side>"},
    {"neutral", Op::Stance, one, "neutral <side>"},
    {"allied", Op::Stance, one, "allied <side>"},
    {"ai", Op::Ai, [](const Args& a, const MissionScript&) { return a.size() >= 2; }, "ai <side> <order>"},
    {"give", Op::Stock, stock, "give <material> <amount>"},
    {"take", Op::Stock, stock, "take <material> <amount>"},
    {"top-up", Op::Effect,
     [](const Args& a, const MissionScript&) {
         return (a.size() == 1 && a[0] == "off") || (!a.empty() && a.size() % 2 == 0);
     },
     "top-up <material> <amount>... | top-up off"},
    {"damage", Op::Effect,
     [](const Args& a, const MissionScript&) {
         return a.size() >= 2 && a.size() <= 3 && (a[1] == "all" || isInt(a[1]));
     },
     "damage <group> <percent>|all [<side>]"},
    {"beam-up", Op::Effect, one, "beam-up <group>"},
    {"spawn", Op::Effect,
     [](const Args& a, const MissionScript&) {
         return a.size() >= 5 && a.size() <= 6 && isInt(a[2]) && isInt(a[3]) && isInt(a[4]);
     },
     "spawn <side> <type> <count> <a> <b> [<group>]"},
    {"move", Op::Effect,
     [](const Args& a, const MissionScript&) {
         const bool loop = !a.empty() && a.back() == "loop";
         return a.size() >= 3 && (a.size() - 1 - (loop ? 1 : 0)) % 2 == 0;
     },
     "move <group> <a> <b>... [loop]"},
    {"meteors", Op::Effect,
     [](const Args& a, const MissionScript& m) {
         char* end = nullptr;
         return zone(a, m) && a.size() == 2 && (a[1] == "off" || (std::strtod(a[1].c_str(), &end) > 0 && !*end));
     },
     "meteors <zone> <seconds>|off"},
    {"storm", Op::Effect, zone, "storm <zone>"},
    {"infect", Op::Effect, none, "infect"},
    {"cure", Op::Effect, none, "cure"},
};

const Verb* findVerb(const std::string& verb) {
    for (const Verb& v : kVerbs)
        if (verb == v.verb)
            return &v;
    return nullptr;
}

} // namespace

Error parseMissionScripts(std::string_view text, std::vector<MissionScript>& out, std::string_view file) {
    out.clear();
    // "scripts/c4.nws:23: why"
    const std::string where = file.empty() ? std::string("mission script") : std::string(file);
    auto at = [&](int line, const std::string& why) {
        return Error::fail(where + ":" + std::to_string(line) + ": " + why);
    };
    int lineNo = 0;
    std::vector<std::string> t;
    while (!text.empty()) {
        ++lineNo;
        const size_t nl = text.find('\n');
        const std::string_view line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view() : text.substr(nl + 1);
        auto fail = [&](const std::string& why) { return at(lineNo, why); };
        if (!tokenize(line, t))
            return fail("unterminated string");
        if (t.empty())
            continue;
        const bool indented = std::isspace(static_cast<unsigned char>(line[0]));
        if (t[0] == "mission") {
            if (t.size() != 3 || t[2].size() != 1)
                return fail("expected: mission <name> <side>");
            out.push_back({});
            out.back().mission = t[1];
            out.back().side = char(std::toupper(static_cast<unsigned char>(t[2][0])));
            out.back().file = file;
            continue;
        }
        if (out.empty())
            return fail("expected a mission line first");
        MissionScript& m = out.back();
        if (indented) {
            if (m.handlers.empty())
                return fail("an action outside an on/every block");
            m.handlers.back().actions.push_back({t[0], {t.begin() + 1, t.end()}, lineNo});
            continue;
        }
        if (t[0] == "site") {
            int a, b;
            if (t.size() != 4 || !toInt(t[2], a) || !toInt(t[3], b))
                return fail("expected: site <name> <a> <b>");
            m.sites[t[1]] = {a, b};
        } else if (t[0] == "zone") {
            int a0, b0, a1, b1;
            if (t.size() != 6 || !toInt(t[2], a0) || !toInt(t[3], b0) || !toInt(t[4], a1) || !toInt(t[5], b1))
                return fail("expected: zone <name> <a> <b> <a2> <b2>");
            m.zones[t[1]] = {std::min(a0, a1), std::min(b0, b1), std::max(a0, a1), std::max(b0, b1)};
        } else if (t[0] == "objective") {
            int id;
            if (t.size() < 2 || !toInt(t[1], id))
                return fail("expected: objective <string id> [hidden] [optional]");
            MissionScript::Objective o;
            o.id = uint32_t(id);
            for (size_t i = 2; i < t.size(); ++i) {
                if (t[i] == "hidden")
                    o.hidden = true;
                else if (t[i] == "optional")
                    o.optional = true;
                else
                    return fail("unknown objective flag " + t[i]);
            }
            m.objectives.push_back(o);
        } else if (t[0] == "lose" || t[0] == "fail" || t[0] == "on" || t[0] == "every") {
            // A handler; "as <label> [dormant]" at its end.
            MissionScript::Handler h;
            if (!t.empty() && t.back() == "dormant") {
                h.dormant = true;
                t.pop_back();
            }
            if (t.size() >= 2 && t[t.size() - 2] == "as") {
                h.label = t.back();
                t.resize(t.size() - 2);
            } else if (h.dormant) {
                return fail("a dormant handler needs a label: ... as <label> dormant");
            }
            h.line = lineNo;
            if (t[0] == "lose" || t[0] == "fail") {
                int id;
                if (t.size() < 3 || !toInt(t[1], id))
                    return fail("expected: " + t[0] + " <string id> <event>...");
                h.event = {t[2], {t.begin() + 3, t.end()}};
                h.actions.push_back({t[0], {t[1]}, lineNo});
            } else {
                if (t.size() < 2)
                    return fail("expected an event");
                h.every = t[0] == "every";
                h.event = {t[1], {t.begin() + 2, t.end()}};
            }
            if (const std::string why = badEvent(h.event); !why.empty())
                return fail(why);
            m.handlers.push_back(std::move(h));
        } else {
            return fail("unknown line " + t[0]);
        }
    }
    // Check the actions now that the whole script is read.
    for (const MissionScript& m : out)
        for (const MissionScript::Handler& h : m.handlers)
            for (const MissionScript::Action& a : h.actions) {
                const Verb* v = findVerb(a.verb);
                if (!v)
                    return at(a.line, "unknown action " + a.verb);
                if (!v->fits(a.args, m))
                    return at(a.line, std::string("expected: ") + v->usage);
                const auto labelled = [&](const MissionScript::Handler& o) { return o.label == a.args[0]; };
                if (v->op == Op::Switch && std::none_of(m.handlers.begin(), m.handlers.end(), labelled))
                    return at(a.line, "no handler labelled " + a.args[0]);
            }
    return Error::success();
}

const MissionScript* findMissionScript(std::string_view shortName, char side) {
    for (const MissionScript& s : missionScripts())
        if (sameName(s.mission, shortName) && s.side == std::toupper(static_cast<unsigned char>(side)))
            return &s;
    return nullptr;
}

MissionRun::MissionRun(const MissionScript& script, const MissionScript* generic) : script_(script) {
    for (const auto& h : script.handlers)
        rules_.push_back({&h, false, !h.dormant});
    if (generic)
        for (const auto& h : generic->handlers)
            rules_.push_back({&h, false, !h.dormant});
    for (const auto& o : script.objectives)
        if (!o.hidden)
            revealed_.insert(o.id);
    // The rules' fingerprint, for savestates (FNV-1a over each handler's
    // event, label, switches, line and actions): a save of a script since
    // edited is refused rather than read into the wrong rules.
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const std::string& v) {
        for (const char c : v + '\0')
            h = (h ^ uint8_t(c)) * 1099511628211ull;
    };
    for (const Rule& r : rules_) {
        const MissionScript::Handler& hd = *r.handler;
        mix(hd.event.kind);
        for (const std::string& a : hd.event.args)
            mix(a);
        mix(hd.label + (hd.every ? "+every" : "") + (hd.dormant ? "+dormant" : "") + "@" + std::to_string(hd.line));
        for (const MissionScript::Action& a : hd.actions) {
            mix(a.verb);
            for (const std::string& v : a.args)
                mix(v);
        }
        mix("\x01");
    }
    rulesHash_ = h;
}

bool MissionRun::requirementsMet(const ScriptEvent& want) const {
    // built-all: each argument "name[*count]" (alternatives with |) built.
    for (const std::string& req : want.args) {
        bool any = false;
        size_t from = 0;
        while (from <= req.size() && !any) {
            const size_t bar = std::min(req.find('|', from), req.size());
            const std::string alt = req.substr(from, bar - from);
            const size_t star = alt.find('*');
            const std::string name = alt.substr(0, star);
            const int count = star == std::string::npos ? 1 : std::atoi(alt.c_str() + star + 1);
            const auto it = built_.find(name);
            any = it != built_.end() && it->second >= count;
            from = bar + 1;
        }
        if (!any)
            return false;
    }
    return true;
}

bool MissionRun::handles(const ScriptEvent& event) const {
    return std::any_of(rules_.begin(), rules_.end(), [&](const Rule& r) { return matches(r.handler->event, event); });
}

bool MissionRun::matches(const ScriptEvent& want, const ScriptEvent& got) const {
    if (want.kind == "built-all")
        return got.kind == "built" && requirementsMet(want);
    // The game's monitors compare: stock <material> <at least>; count <what>
    // <op> <n> against count <what> <now>; colony-size [<side>] <percent>
    // (and colony-total, which counts the buildings other sides hold),
    // reached growing (over 100) or shrinking (to 100 or under).
    // captured <what> <percent>: the share of a colony held, reached. (A
    // plain captured <what> [<member>] is the raid's, not this.)
    auto share = [](const ScriptEvent& e) {
        return e.kind == "captured" && e.args.size() == 2 && !e.args[1].empty() &&
               std::isdigit(static_cast<unsigned char>(e.args[1][0]));
    };
    if (want.kind == "captured" && got.kind == "captured" && share(want) != share(got))
        return false;
    if (want.kind == got.kind && (want.kind == "infection" || want.kind == "standing" || share(want))) {
        // infection <percent>, standing <what> <seconds>: reached.
        if (want.args.empty() || want.args.size() != got.args.size())
            return false;
        for (size_t i = 0; i + 1 < want.args.size(); ++i)
            if (want.args[i] != got.args[i])
                return false;
        return std::atof(got.args.back().c_str()) >= std::atof(want.args.back().c_str());
    }
    if (want.kind == got.kind &&
        (want.kind == "stock" || want.kind == "count" || want.kind == "colony-size" || want.kind == "colony-total")) {
        auto num = [](const std::string& v, double& out) {
            char* end = nullptr;
            out = std::strtod(v.c_str(), &end);
            return end && *end == 0 && !v.empty();
        };
        double w = 0, g = 0;
        if (want.kind == "stock")
            return want.args.size() == 2 && got.args.size() == 2 && want.args[0] == got.args[0] &&
                   num(want.args[1], w) && num(got.args[1], g) && g >= w;
        if (want.kind == "count") {
            if (want.args.size() != 3 || got.args.size() != 2 || want.args[0] != got.args[0] || !num(want.args[2], w) ||
                !num(got.args[1], g))
                return false;
            const std::string& op = want.args[1];
            return op == "==" ? g == w : op == "<=" ? g <= w : op == ">=" ? g >= w : false;
        }
        if (want.args.empty() || want.args.size() != got.args.size() || !num(want.args.back(), w) ||
            !num(got.args.back(), g))
            return false;
        if (want.args.size() == 2 && want.args[0] != got.args[0])
            return false;
        return w > 100 ? g >= w : g <= w;
    }
    if (want.kind == "signal" && got.kind == "signal" && !want.args.empty() && !got.args.empty()) {
        // signal <name>*N: the N-th time it's raised.
        const size_t star = want.args[0].find('*');
        if (want.args[0].substr(0, star) != got.args[0])
            return false;
        const int n = star == std::string::npos ? 1 : std::atoi(want.args[0].c_str() + star + 1);
        const auto it = signals_.find(got.args[0]);
        return star == std::string::npos ? true : it != signals_.end() && it->second == n;
    }
    if (want.kind != got.kind || want.args.size() > got.args.size())
        return false;
    for (size_t i = 0; i < want.args.size(); ++i)
        if (want.args[i] != "*" && want.args[i] != got.args[i])
            return false;
    return true;
}

std::string MissionRun::expand(const std::string& text, const ScriptEvent& ev) const {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        const size_t close = text[i] == '{' ? text.find('}', i) : std::string::npos;
        if (close == std::string::npos) {
            out += text[i];
            continue;
        }
        const std::string key = text.substr(i + 1, close - i - 1);
        auto pos = [](int v) {
            std::string s = std::to_string(v);
            return std::string(s.size() < 3 ? 3 - s.size() : 0, '0') + s;
        };
        if (key == "a" && ev.a >= 0)
            out += pos(ev.a);
        else if (key == "b" && ev.b >= 0)
            out += pos(ev.b);
        else if (key == "1" && !ev.args.empty())
            out += displayName(ev.args[0]);
        else if (key.rfind("site:", 0) == 0 && script_.sites.count(key.substr(5))) {
            const auto [a, b] = script_.sites.at(key.substr(5));
            out += "<" + pos(a) + ":" + pos(b) + ">";
        } else {
            out += text.substr(i, close - i + 1);
        }
        i = close;
    }
    return out;
}

void MissionRun::run(const MissionScript::Handler& h, const ScriptEvent& ev, std::vector<Output>& out) {
    std::vector<ScriptEvent> follow;
    std::vector<const Rule*> armedNow;
    for (const MissionScript::Action& a : h.actions) {
        if (finished())
            break;
        const Verb* v = findVerb(a.verb);
        if (!v)
            continue;
        switch (v->op) {
        case Op::Say: {
            // (sender:N: the face the game's mail names for it.)
            const size_t colon = a.args[0].find(':');
            const std::string who = a.args[0].substr(0, colon);
            const char* section = sectionName(who);
            Output o{Output::Message, section ? section : who, expand(a.args[1], ev), 0,
                     a.args.size() > 2 ? a.args[2] : std::string()};
            if (colon != std::string::npos)
                o.face = std::atoi(a.args[0].c_str() + colon + 1);
            out.push_back(std::move(o));
            break;
        }
        case Op::Complete: {
            const uint32_t id = uint32_t(std::atoi(a.args[0].c_str()));
            if (completed_.insert(id).second) {
                revealed_.insert(id);
                out.push_back({Output::Completed, {}, {}, id, {}});
                follow.push_back({"completed", {a.args[0]}});
            }
            break;
        }
        case Op::Reveal: {
            const uint32_t id = uint32_t(std::atoi(a.args[0].c_str()));
            if (revealed_.insert(id).second)
                out.push_back({Output::Revealed, {}, {}, id, {}});
            break;
        }
        case Op::Win:
            won_ = true;
            out.push_back({Output::Won, {}, {}, 0, {}});
            break;
        case Op::Lose:
            lost_ = true;
            failId_ = uint32_t(std::atoi(a.args[0].c_str()));
            out.push_back({Output::Lost, {}, {}, failId_, {}});
            break;
        case Op::Timer:
            timers_[a.args[0]] = std::atof(a.args[1].c_str()) * kScriptSecond;
            break;
        case Op::Research:
            out.push_back({Output::Research, {}, a.args[0], 0, {}});
            follow.push_back({"research-available", {a.args[0]}});
            break;
        case Op::Stop:
            timers_.erase(a.args[0]);
            break;
        case Op::Switch:
            for (Rule& r : rules_)
                if (r.handler->label == a.args[0]) {
                    const bool was = r.armed;
                    r.armed = a.verb == "arm";
                    if (r.armed)
                        r.fired = false;
                    if (r.armed && !was)
                        armedNow.push_back(&r);
                }
            break;
        case Op::Fail:
            // Failing: lost when the delay runs out (the game says why, then
            // that the mission has failed, then ends it).
            if (!failing_) {
                failing_ = true;
                failId_ = uint32_t(std::atoi(a.args[0].c_str()));
                timers_[kFailTimer] = (a.args.size() > 1 ? std::atof(a.args[1].c_str()) : 20.0) * kScriptSecond;
                out.push_back({Output::Failing, {}, {}, failId_, {}});
            }
            break;
        case Op::Signal:
            follow.push_back({"signal", {a.args[0]}});
            break;
        case Op::Random:
            random_ = random_ * 1664525u + 1013904223u;
            follow.push_back({"signal", {a.args[(random_ >> 16) % a.args.size()]}});
            break;
        case Op::Stance:
            out.push_back({Output::Stance, a.args[0], a.verb, 0, {}});
            break;
        case Op::Ai: {
            std::string order;
            for (size_t i = 1; i < a.args.size(); ++i)
                order += (i > 1 ? " " : "") + a.args[i];
            out.push_back({Output::Ai, a.args[0], order, 0, {}});
            break;
        }
        case Op::Stock:
            out.push_back({Output::Stock, a.verb, a.args[0] + " " + a.args[1], 0, {}});
            break;
        case Op::Effect: {
            std::string text;
            for (size_t i = 0; i < a.args.size(); ++i)
                text += (i ? " " : "") + a.args[i];
            out.push_back({Output::Effect, a.verb, text, 0, {}});
            break;
        }
        }
    }
    for (const ScriptEvent& f : follow) {
        auto more = fire(f);
        out.insert(out.end(), more.begin(), more.end());
    }
    // A monitor woken now looks at the state as it is (the game's monitors
    // test the present, not changes).
    for (const Rule* r : armedNow)
        checkArmed(*r, out);
}

void MissionRun::checkArmed(const Rule& r, std::vector<Output>& out) {
    if (finished())
        return;
    const ScriptEvent& want = r.handler->event;
    if (want.kind == "built" && !want.args.empty()) {
        if (auto it = built_.find(want.args[0]); it != built_.end() && it->second > 0) {
            Rule& rule = const_cast<Rule&>(r);
            rule.fired = true;
            run(*r.handler, {"built", {want.args[0]}}, out);
        }
        return;
    }
    if (want.kind == "built-all") {
        if (requirementsMet(want)) {
            Rule& rule = const_cast<Rule&>(r);
            rule.fired = true;
            run(*r.handler, {"built", {}}, out);
        }
        return;
    }
    for (const auto& [key, ev] : state_)
        if (ev.kind == want.kind && matches(want, ev)) {
            Rule& rule = const_cast<Rule&>(r);
            rule.fired = true;
            run(*r.handler, ev, out);
            return;
        }
}

void MissionRun::checkAllCompleted(std::vector<Output>& out) {
    if (allDone_ || finished())
        return;
    bool any = false;
    for (const auto& o : script_.objectives) {
        if (o.optional || !revealed_.count(o.id))
            continue;
        if (!completed_.count(o.id))
            return;
        any = true;
    }
    if (!any)
        return;
    allDone_ = true;
    auto more = fire({"all-completed", {}});
    out.insert(out.end(), more.begin(), more.end());
}

std::vector<MissionRun::Output> MissionRun::fire(const ScriptEvent& event) {
    std::vector<Output> out;
    if (finished())
        return out;
    if (depth_ > 16) {
        // Follow-on events nested this deep are a loop in the script
        // (signals raising each other): dropped, and said so once.
        if (dropped_++ == 0)
            std::fprintf(stderr, "mission script %s: events nested over 16 deep, dropped (first: %s)\n",
                         script_.mission.c_str(), event.kind.c_str());
        return out;
    }
    ++depth_;
    if (event.kind == "built" && !event.args.empty())
        ++built_[event.args[0]];
    if (event.kind == "signal" && !event.args.empty())
        ++signals_[event.args[0]];
    if ((event.kind == "stock" || event.kind == "count" || event.kind == "colony-size" || event.kind == "colony-total") &&
        !event.args.empty())
        state_[event.kind + " " + (event.args.size() > 1 ? event.args[0] : std::string())] = event;
    // The rules that hear it are those on as it happens, worked out before
    // any runs: one armed by another's actions hears the next such event,
    // whatever the order they're written in. One switched off (or, once
    // only, fired by a follow-on) meanwhile doesn't run.
    std::vector<Rule*> hearing;
    for (Rule& r : rules_)
        if (r.armed && (!r.fired || r.handler->every) && matches(r.handler->event, event))
            hearing.push_back(&r);
    for (Rule* r : hearing) {
        if (!r->armed || (r->fired && !r->handler->every))
            continue;
        r->fired = true;
        run(*r->handler, event, out);
        if (finished())
            break;
    }
    if (depth_ == 1)
        checkAllCompleted(out);
    --depth_;
    return out;
}

std::vector<MissionRun::Output> MissionRun::advance(double seconds) {
    std::vector<Output> out;
    for (auto& [name, left] : timers_)
        left -= seconds;
    // The timers that ran out, one at a time, soonest first (by name if
    // together), looked for again after each: a handler may stop one
    // that's due (it doesn't fire) or start one again (it waits its new
    // time). One fires at most once a call, so a timer of 0 its handler
    // restarts fires on the next. (Within a tick's rounding counts as run
    // out: 0.8 s timers in 50 ms steps.)
    std::set<std::string> done;
    while (!finished()) {
        auto due = timers_.end();
        for (auto it = timers_.begin(); it != timers_.end(); ++it)
            if (it->second <= 1e-6 && !done.count(it->first) && (due == timers_.end() || it->second < due->second))
                due = it;
        if (due == timers_.end())
            break;
        const std::string name = due->first;
        timers_.erase(due);
        done.insert(name);
        if (name == kFailTimer) {
            lost_ = true;
            out.push_back({Output::Lost, {}, {}, failId_, {}});
            continue;
        }
        auto more = fire({"timer", {name}});
        out.insert(out.end(), more.begin(), more.end());
    }
    return out;
}

std::vector<ScriptEvent> MissionRun::awaited() const {
    std::vector<ScriptEvent> out;
    for (const Rule& r : rules_) {
        const ScriptEvent& e = r.handler->event;
        const bool fails = std::any_of(r.handler->actions.begin(), r.handler->actions.end(),
                                       [](const MissionScript::Action& a) { return a.verb == "lose" || a.verb == "fail"; });
        if (r.armed && !r.fired && !r.handler->every && !fails && e.kind != "timer" && e.kind != "signal" &&
            e.kind != "completed" && e.kind != "all-completed" && e.kind != "research-available")
            out.push_back(e);
    }
    return out;
}

bool MissionRun::waitsOnTimers(const ScriptEvent& event) const {
    bool off = false;
    for (const Rule& r : rules_) {
        if (!matches(r.handler->event, event))
            continue;
        if (r.armed && (!r.fired || r.handler->every))
            return false;
        off = off || !r.armed;
    }
    return off;
}

std::vector<MissionRun::Output> MissionRun::walk(const ScriptEvent& event, double& waited) {
    std::vector<Output> out;
    waited = 0;
    auto failed = [&] {
        return std::any_of(out.begin(), out.end(),
                           [](const Output& o) { return o.kind == Output::Failing || o.kind == Output::Lost; });
    };
    while (!finished() && waitsOnTimers(event) && nextTimer() >= 0 && waited < 3600 && !failed()) {
        const double step = nextTimer();
        waited += step;
        auto more = advance(step);
        out.insert(out.end(), more.begin(), more.end());
    }
    if (!finished()) {
        auto more = fire(event);
        out.insert(out.end(), more.begin(), more.end());
    }
    return out;
}

double MissionRun::nextTimer() const {
    double next = -1;
    for (const auto& [name, left] : timers_)
        if (next < 0 || left < next)
            next = left;
    return next;
}

MissionRun::State MissionRun::objectiveState(uint32_t id) const {
    if (completed_.count(id))
        return State::Complete;
    return revealed_.count(id) ? State::Incomplete : State::Hidden;
}

std::vector<ScriptEvent> MissionRun::walkthrough() const {
    std::vector<ScriptEvent> out;
    for (const auto& h : script_.handlers) {
        const ScriptEvent& e = h.event;
        // Lost-mission handlers, follow-on events and timers happen by
        // themselves (or shouldn't, in a walkthrough).
        if (h.every || e.kind == "completed" || e.kind == "all-completed" || e.kind == "timer" ||
            e.kind == "signal" || e.kind == "research-available" ||
            std::any_of(h.actions.begin(), h.actions.end(),
                        [](const MissionScript::Action& a) { return a.verb == "lose" || a.verb == "fail"; }))
            continue;
        if (e.kind == "built-all") {
            for (const std::string& req : e.args) {
                const std::string alt = req.substr(0, req.find('|'));
                const size_t star = alt.find('*');
                const int n = star == std::string::npos ? 1 : std::atoi(alt.c_str() + star + 1);
                for (int i = 0; i < n; ++i)
                    out.push_back({"built", {alt.substr(0, star)}});
            }
            continue;
        }
        ScriptEvent ev = e;
        // A count monitor reports the count it waits for.
        if (ev.kind == "count" && ev.args.size() == 3)
            ev.args = {ev.args[0], ev.args[2]};
        for (std::string& arg : ev.args)
            if (arg == "*")
                arg = "somewhere";
        if (!e.args.empty() && script_.sites.count(e.args.back())) {
            ev.a = script_.sites.at(e.args.back()).first;
            ev.b = script_.sites.at(e.args.back()).second;
        }
        out.push_back(std::move(ev));
    }
    return out;
}

std::string announcementFor(const ScriptEvent& event, const std::vector<MissionRun::Output>& out, char side) {
    const std::string s = side == 'K' ? "k" : side == 'R' ? "r" : "f";
    auto has = [&](MissionRun::Output::Kind k) {
        return std::any_of(out.begin(), out.end(), [&](const MissionRun::Output& o) { return o.kind == k; });
    };
    if (has(MissionRun::Output::Won))
        return s + "miswin";
    if (has(MissionRun::Output::Lost))
        return s + "mislose";
    if (has(MissionRun::Output::Completed))
        return s + "objmet";
    if (event.kind == "power-low")
        return s + "lowpowr";
    return {};
}

// The game's table (exe.md#sounds), by type id (in order): each a clip
// in Media/Misc. Upgrades and advanced versions have their base's; the
// Romulans' power, shield, security, defence and farm buildings the
// Federation's; ids 15, 17, 25 and 76 have no name in the game's tables.
std::string buildingFinishedClip(int type) {
    static constexpr std::pair<int, const char*> kClips[] = {
        {15, "B_fsccom"}, {16, "B_fsccom"}, {17, "B_fvycom"}, {21, "B_fsgcom"}, {22, "B_fpgcom"}, {23, "FED004b"},
        {24, "B_fvycom"}, {25, "B_fsfcom"}, {26, "B_frpcom"}, {27, "B_ftpcom"}, {28, "KLI004b"}, {29, "A_ksgcom"},
        {30, "A_kpgcom"}, {31, "A_kvycom"}, {32, "A_ksfcom"}, {43, "ROM004a"}, {44, "B_fabcom"}, {45, "B_fmscom"},
        {49, "KLI004b"}, {50, "A_klfcom"}, {51, "A_krpcom"}, {52, "A_kmscom"}, {53, "A_kcycom"}, {54, "A_kdtcom"},
        {65, "B_rmscom"}, {66, "B_rsfcom"}, {67, "B_rrescom"}, {68, "A_kchcom"}, {69, "B_fsgcom"}, {70, "B_fpgcom"},
        {71, "B_rvycom"}, {72, "B_rtpcom"}, {73, "A_ktpcom"}, {74, "B_fsccom"}, {75, "A_kacom"}, {76, "B_rsfcom"},
        {77, "B_fcycom"}, {78, "B_rcycom"}, {80, "B_fptcom"}, {81, "B_fptcom"}, {82, "A_kphtcom"},
        {83, "B_fphtcom"}, {84, "B_fphtcom"}, {121, "B_rrpcom"}, {122, "B_fsfcom"}, {123, "B_fsbycom"},
        {124, "A_ksbcom"}, {125, "B_rsbcom"}, {126, "B_fsbcom"}, {127, "A_ksscom"}, {128, "B_rsscom"},
        {146, "B_fvycom"}, {147, "B_fvycom"}, {158, "B_fapgcom"}, {159, "FED004b"}, {160, "FED004b"},
        {161, "B_fcycom"}, {162, "B_fcycom"}, {163, "B_famscom"}, {164, "B_fsbcom"}, {165, "B_fsbycom"},
        {166, "B_frpcom"}, {167, "B_frpcom"}, {168, "KLI004b"}, {169, "KLI004b"}, {171, "B_fhfcom"},
        {172, "A_kapgcom"}, {173, "B_ramscom"}, {174, "ROM004a"}, {175, "ROM004a"}, {176, "B_rcycom"},
        {177, "B_rvycom"}, {178, "B_fapgcom"}, {179, "B_rsscom"}, {180, "B_rsbcom"}, {181, "B_rrpcom"},
        {182, "B_fhfcom"}, {183, "A_kvycom"}, {184, "A_ksscom"}, {185, "A_ksscom"}, {186, "A_ksscom"},
        {187, "A_ksbcom"}, {188, "A_ksbcom"}, {189, "A_kamscom"}, {190, "A_krpcom"}, {191, "A_kcycom"},
        {192, "A_kcycom"}, {293, "B_fsbcom"}, {294, "B_fsbcom"}, {295, "B_fsbcom"}, {296, "B_fsbcom"},
        {297, "B_fsbcom"}, {298, "B_fsbycom"}, {299, "B_fsbycom"}, {300, "B_fsbycom"}, {301, "B_fsbycom"},
        {302, "A_ksscom"}, {303, "A_ksscom"}, {304, "A_ksscom"}, {305, "A_ksbcom"}, {306, "A_ksbcom"},
        {307, "B_rsscom"}, {308, "B_rsscom"}, {309, "B_rsscom"}, {310, "B_rsscom"}, {311, "B_rsscom"},
        {312, "B_rsbcom"}, {313, "B_rsbcom"}, {314, "B_rsbcom"}, {315, "B_rsbcom"},
    };
    const auto* it = std::lower_bound(std::begin(kClips), std::end(kClips), type,
                                      [](const std::pair<int, const char*>& e, int t) { return e.first < t; });
    if (it != std::end(kClips) && it->first == type)
        return it->second;
    return {};
}

void MissionRun::syncState(save::Serializer& s) {
    // The rules, one for each of the script's handlers (and the generic
    // ones), in the order made on starting: only whether each has fired
    // and is armed changes.
    if (s.count(rules_.size()) != rules_.size() && s.loading())
        s.fail("a mission script of another shape");
    uint64_t hash = rulesHash_;
    s(hash);
    if (s.loading() && hash != rulesHash_)
        s.fail("mission " + script_.mission + "'s script has changed since the save was made");
    for (Rule& r : rules_)
        s(r.fired)(r.armed);
    s(built_)(completed_)(revealed_)(timers_)(signals_)(state_)(random_)(won_)(lost_)(allDone_)(failing_);
    s(failId_)(depth_);
}

} // namespace reluva::newworlds
