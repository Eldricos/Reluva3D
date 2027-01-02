// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/missions/interface_trace.h"

#include "emulation/x86/cpu.h"
#include "engines/stlegacy/missions/script_interface.h"

#include "common/text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

namespace reluva::stlegacy {

namespace {

// The slots whose methods set only AL, or return nothing, by their code
// in 1.0 (each the same in 1.1 and 1.2); and four that give a pointer.
struct Kind {
    int offset;
    TraceResult result;
};
constexpr Kind kKinds[] = {
    {0x0b8, TraceResult::kNone},   // 0x40bdf0
    {0x144, TraceResult::kByte},   // 0x40bbc0
    {0x14c, TraceResult::kByte},   // 0x408a70
    {0x1a0, TraceResult::kNone},   // 0x40ca40, as +0x1b0
    {0x1b0, TraceResult::kNone},   // 0x40cb80: its st(0) taken off
    {0x218, TraceResult::kNone},   // 0x407bc0 into 0x402800, which leaves its table's count in EAX
    {0x26c, TraceResult::kNone},   // 0x40b630
    {0x288, TraceResult::kObject}, // 0x408180: the craft's AI (0x4a6150)
    {0x2a4, TraceResult::kNone},   // 0x408560
    {0x2ac, TraceResult::kNone},   // 0x4085c0
    {0x2b4, TraceResult::kNone},   // 0x408670
    {0x2b8, TraceResult::kNone},   // 0x408610
    {0x2bc, TraceResult::kNone},   // 0x4086e0
    {0x330, TraceResult::kNone},   // 0x408e90
    {0x370, TraceResult::kNone},   // 0x4090e0
    {0x388, TraceResult::kNone},   // 0x40c8a0
    {0x38c, TraceResult::kNone},   // 0x40c870
    {0x3a0, TraceResult::kNone},   // 0x40c310
    {0x3a4, TraceResult::kNone},   // 0x409050, through +0x3a0
    {0x3b8, TraceResult::kNone},   // 0x40c620
    {0x3bc, TraceResult::kNone},   // 0x40c540
    {0x3c0, TraceResult::kNone},   // 0x408b00
    {0x3c4, TraceResult::kNone},   // 0x408af0
    {0x3cc, TraceResult::kNone},   // 0x40cd00
    {0x3d4, TraceResult::kNone},   // 0x409150
    {0x3dc, TraceResult::kByte},   // 0x409ab0: the flag it replaced
    {0x3e0, TraceResult::kNone},   // 0x409110
    {0x3f4, TraceResult::kNone},   // 0x409c80
    {0x458, TraceResult::kNone},   // 0x40a290 into 0x525450
    {0x464, TraceResult::kNone},   // 0x40a2c0 into 0x527a70
    {0x484, TraceResult::kNone},   // 0x409ce0 into 0x50cf30, as +0x488
    {0x488, TraceResult::kNone},   // 0x409d20
    {0x490, TraceResult::kNone},   // 0x409d70
    {0x4d8, TraceResult::kNone},   // 0x409f40
    {0x524, TraceResult::kObject}, // 0x40a270: the director's object (0x621ba0)
    {0x52c, TraceResult::kNone},   // 0x40e8b0
    {0x530, TraceResult::kObject}, // 0x40efa0: the list's new node
    {0x538, TraceResult::kObject}, // 0x40f330
    {0x5f4, TraceResult::kByte},   // 0x40aea0 into 0x4ed7c0
    {0x5f8, TraceResult::kByte},   // 0x40aec0 into 0x4ed060
    {0x5fc, TraceResult::kNone},   // 0x40aee0
    {0x60c, TraceResult::kNone},   // 0x40d1b0
    {0x620, TraceResult::kNone},   // 0x40b0e0
    {0x658, TraceResult::kNone},   // 0x40d320
    {0x618, TraceResult::kByte},   // 0x40b0f0
    {0x660, TraceResult::kByte},   // 0x40b440
};

// The least float taken for one, not for a pointer: 2^-31.
constexpr uint32_t kFloats = 0x30000000;

float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

std::string number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.9g", v);
    return buf;
}

std::string hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%x", v);
    return buf;
}

} // namespace

TraceResult traceResult(int offset) {
    // The variables made, the getters of the game's objects: pointers.
    if ((offset < 0x020 && offset % 8 == 0) || (offset >= 0x020 && offset <= 0x090))
        return TraceResult::kObject;
    if (offset < 0x020)
        return TraceResult::kNone;
    for (const Kind &k : kKinds)
        if (k.offset == offset)
            return k.result;
    if (offset == 0x34c || offset == 0x350)
        return TraceResult::kVector;
    if (offset % 4 == 0 && scriptInterfaceMethod(offset / 4).x87)
        return TraceResult::kFloat;
    return TraceResult::kInt;
}

std::string traceArgument(const x86::Cpu &cpu, const TracePlace &place, uint32_t value) {
    constexpr size_t kLongest = 128;
    if (value >= 0x10000 && value < cpu.nativeBase() && cpu.valid(value, 1)) {
        std::string s;
        for (uint32_t a = value; s.size() <= kLongest && cpu.valid(a, 1); ++a) {
            const uint8_t c = cpu.read8(a);
            if (!c) {
                if (!s.empty())
                    return "\"" + s + "\"";
                break;
            }
            if (c < 0x20 || c >= 0x7f || c == '"')
                break;
            s += char(c);
        }
    }
    if (place) {
        std::string at = place(value);
        if (!at.empty())
            return at;
    }
    // Ids are negative, counts and flags small, and the floats the missions
    // pass at least 2^-31 (0x30000000): what lies between is taken for a
    // pointer to an object of the game's (a script, a variable), whose
    // address is its process's own.
    if (value >= 0x10000 && value < kFloats)
        return "pointer";
    return hex(value);
}

std::string traceLine(const x86::Cpu &cpu, const TracePlace &place, int offset, const std::vector<uint32_t> &args,
                      uint32_t result, double real) {
    char at[16];
    std::snprintf(at, sizeof at, "+0x%03x(", unsigned(offset));
    std::string line = at;
    for (size_t i = 0; i < args.size(); ++i)
        line += (i ? ", " : "") + traceArgument(cpu, place, args[i]);
    line += ") = ";
    switch (traceResult(offset)) {
    case TraceResult::kInt:
        line += hex(result);
        break;
    case TraceResult::kByte:
        line += hex(result & 0xff);
        break;
    case TraceResult::kNone:
        line += "-";
        break;
    case TraceResult::kFloat:
        line += number(double(float(real)));
        break;
    case TraceResult::kObject:
        line += "object";
        break;
    case TraceResult::kVector:
        if (!cpu.valid(result, 12)) {
            line += hex(result);
            break;
        }
        line += "(" + number(asFloat(cpu.read32(result))) + ", " + number(asFloat(cpu.read32(result + 4))) + ", " +
                number(asFloat(cpu.read32(result + 8))) + ")";
        break;
    }
    return line;
}

bool traceObjectsAt(uint64_t pass) {
    return pass == 1 || pass % 50 == 0;
}

std::string tracePassLine(uint64_t pass, float dt) {
    return "pass " + std::to_string(pass) + " " + number(double(dt));
}

std::string traceObjectLine(const TracedObject &o) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "object 0x%08x ", uint32_t(o.id));
    return buf + std::string("team ") + std::to_string(o.team) + " craft " + (o.craft ? "1" : "0") + " dead " +
           (o.dead ? "1" : "0") + " removed " + (o.removed ? "1" : "0") + " at " + number(double(o.at[0])) + " " +
           number(double(o.at[1])) + " " + number(double(o.at[2]));
}

std::string traceSpawnLine(const TracedObject &o) {
    return "spawned" + traceObjectLine(o).substr(6);
}

std::string traceVariableLine(int offset, uint32_t value) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "variable +0x%03x 0x%x", unsigned(offset), value);
    return buf;
}

std::string traceInputLine(const std::string &input) {
    return "input " + input;
}

std::string traceSpinLine(int32_t id, float spin) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "spin 0x%08x ", uint32_t(id));
    return buf + number(double(spin));
}

std::string traceHullLine(int32_t id, float hull, bool hasShields, float shields) {
    std::string s = "hull " + hex(uint32_t(id)) + " " + number(double(hull));
    if (hasShields)
        s += " shields " + number(double(shields));
    return s;
}

std::string traceHitLine(const TracedHit &h) {
    return "hit " + hex(uint32_t(h.target)) + " " + number(double(h.amount)) + " system " + std::to_string(h.system) +
           " kind " + std::to_string(h.kind) + " by " + hex(uint32_t(h.attacker)) + " weapon " +
           std::to_string(h.weapon) + " state " + hex(h.state);
}

std::string traceDiedLine(int32_t id) {
    return "died " + hex(uint32_t(id));
}

std::string traceFlightLine(const TracedFlight &f) {
    std::string s = "flight " + hex(uint32_t(f.id));
    const auto add = [&](const char *name, const std::array<float, 3> &v) {
        s += std::string(" ") + name + " " + number(double(v[0])) + " " + number(double(v[1])) + " " +
             number(double(v[2]));
    };
    add("at", f.at);
    add("forward", f.forward);
    add("up", f.up);
    add("velocity", f.velocity);
    return s;
}

std::string traceCameraLine(const TracedCamera &c) {
    std::string s = std::string("camera director ") + (c.director ? "1" : "0") + " progress " +
                    number(double(c.progress)) + " done " + (c.done ? "1" : "0");
    const auto add = [&](const char *name, const std::array<float, 3> &v) {
        s += std::string(" ") + name + " " + number(double(v[0])) + " " + number(double(v[1])) + " " +
             number(double(v[2]));
    };
    add("at", c.at);
    add("forward", c.forward);
    add("up", c.up);
    s += " fov " + number(double(c.fov));
    if (!c.chase)
        return s;
    s += " chase " + std::to_string(c.chase) + " frames " + std::to_string(c.seconds.size()) + " seconds";
    for (float x : c.seconds)
        s += " " + number(double(x));
    s += " angles " + number(double(c.pitch)) + " " + number(double(c.yaw));
    add("target", c.target);
    s += " ship";
    for (float x : c.ship)
        s += " " + number(double(x));
    return s;
}

namespace {

constexpr const char *kDrawNames[] = {"manoeuvre", "side", "height", "weapons", "choice", "shot"};

} // namespace

std::string traceDrawLine(const TracedDraw &d) {
    return std::string("draw ") + kDrawNames[size_t(d.kind)] + " " + hex(d.state);
}

InterfaceTrace readTrace(std::string_view text) {
    InterfaceTrace trace;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        std::string_view line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix(1);
        if (line.rfind("pass ", 0) == 0) {
            const size_t space = line.find(' ', 5);
            if (space == std::string_view::npos)
                continue;
            trace.passes.push_back(std::strtof(std::string(line.substr(space + 1)).c_str(), nullptr));
        } else if (line.rfind("variable ", 0) == 0) {
            // Told as the pass begins, before its line.
            trace.variables.emplace_back(trace.passes.size() + 1, std::string(line));
        } else if (line.rfind("object ", 0) == 0) {
            const size_t at = line.find(" at ");
            if (at == std::string_view::npos)
                continue;
            // Told as the pass begins, before its line.
            const auto id = int32_t(std::strtoul(std::string(line.substr(7, 10)).c_str(), nullptr, 16));
            trace.objects[{trace.passes.size() + 1, id}] = {std::string(line.substr(18, at - 18)),
                                                            std::string(line.substr(at + 4))};
        } else if (line.rfind("spawned ", 0) == 0) {
            const size_t at = line.find(" at ");
            if (at == std::string_view::npos || line.size() < 19)
                continue;
            InterfaceTrace::Spawn spawn;
            spawn.pass = trace.passes.size();
            spawn.id = int32_t(std::strtoul(std::string(line.substr(8, 10)).c_str(), nullptr, 16));
            spawn.state = std::string(line.substr(19, at - 19));
            spawn.place = std::string(line.substr(at + 4));
            // The definition, the first argument of the spawn's call, the line before.
            const std::string kCall = "+0x358(\"";
            if (!trace.calls.empty() && trace.calls.back().line.rfind(kCall, 0) == 0) {
                const std::string &call = trace.calls.back().line;
                const size_t quote = call.find('"', kCall.size());
                if (quote != std::string::npos)
                    spawn.odf = call.substr(kCall.size(), quote - kCall.size());
            }
            trace.spawns.push_back(std::move(spawn));
        } else if (line.rfind("spin ", 0) == 0 && line.size() > 16) {
            const auto id = int32_t(std::strtoul(std::string(line.substr(5, 10)).c_str(), nullptr, 16));
            trace.spins[id] = std::strtof(std::string(line.substr(16)).c_str(), nullptr);
        } else if (line.rfind("input ", 0) == 0) {
            trace.inputs.push_back({trace.passes.size(), std::string(line.substr(6))});
        } else if (line.rfind("hull ", 0) == 0) {
            // Told as the pass begins, as the objects are.
            const std::string rest(line.substr(5));
            char *end = nullptr;
            const auto id = int32_t(std::strtoul(rest.c_str(), &end, 16));
            InterfaceTrace::Hull h;
            h.hull = std::strtof(end, &end);
            if (const char *shields = std::strstr(end, " shields ")) {
                h.hasShields = true;
                h.shields = std::strtof(shields + 9, nullptr);
            }
            trace.hulls[{trace.passes.size() + 1, id}] = h;
        } else if (line.rfind("hit ", 0) == 0) {
            const std::string rest(line.substr(4));
            TracedHit h;
            char *end = nullptr;
            h.target = int32_t(std::strtoul(rest.c_str(), &end, 16));
            h.amount = std::strtof(end, &end);
            const auto field = [&](const char *name) -> std::string {
                const size_t at = rest.find(name);
                return at == std::string::npos ? std::string() : rest.substr(at + std::strlen(name));
            };
            h.system = int32_t(std::strtol(field(" system ").c_str(), nullptr, 10));
            h.kind = int32_t(std::strtol(field(" kind ").c_str(), nullptr, 10));
            h.attacker = int32_t(std::strtoul(field(" by ").c_str(), nullptr, 16));
            h.weapon = int32_t(std::strtol(field(" weapon ").c_str(), nullptr, 10));
            h.state = uint32_t(std::strtoul(field(" state ").c_str(), nullptr, 16));
            trace.hits.emplace_back(trace.passes.size(), h);
        } else if (line.rfind("draw ", 0) == 0) {
            const std::string rest(line.substr(5));
            for (size_t k = 0; k < std::size(kDrawNames); ++k) {
                const std::string name = std::string(kDrawNames[k]) + " ";
                if (rest.rfind(name, 0) != 0)
                    continue;
                TracedDraw d;
                d.kind = TracedDraw::Kind(k);
                d.state = uint32_t(std::strtoul(rest.c_str() + name.size(), nullptr, 16));
                trace.draws.emplace_back(trace.passes.size(), d);
            }
        } else if (line.rfind("flight ", 0) == 0) {
            // Told as the pass begins, as the objects are.
            const std::string rest(line.substr(7));
            TracedFlight f;
            char *end = nullptr;
            f.id = int32_t(std::strtoul(rest.c_str(), &end, 16));
            const auto read = [&](const char *name, std::array<float, 3> &v) {
                const size_t at = rest.find(name);
                if (at == std::string::npos)
                    return;
                const char *p = rest.c_str() + at + std::strlen(name);
                for (float &x : v) {
                    x = std::strtof(p, &end);
                    p = end;
                }
            };
            read(" at ", f.at);
            read(" forward ", f.forward);
            read(" up ", f.up);
            read(" velocity ", f.velocity);
            trace.flights[{trace.passes.size() + 1, f.id}] = f;
        } else if (line.rfind("camera ", 0) == 0) {
            // Told as the pass begins, as the objects are.
            const std::string rest(line.substr(6));
            TracedCamera c;
            const auto field = [&](const char *name) -> const char * {
                const size_t at = rest.find(name);
                return at == std::string::npos ? nullptr : rest.c_str() + at + std::strlen(name);
            };
            const auto read = [&](const char *name, std::array<float, 3> &v) {
                const char *p = field(name);
                for (float &x : v) {
                    char *end = nullptr;
                    x = p ? std::strtof(p, &end) : 0;
                    p = end;
                }
            };
            const char *director = field(" director ");
            const char *progress = field(" progress ");
            const char *done = field(" done ");
            const char *fov = field(" fov ");
            c.director = director && *director == '1';
            c.progress = progress ? std::strtof(progress, nullptr) : 0;
            c.done = done && *done == '1';
            read(" at ", c.at);
            read(" forward ", c.forward);
            read(" up ", c.up);
            c.fov = fov ? std::strtof(fov, nullptr) : 0;
            if (const char *chase = field(" chase ")) {
                c.chase = int(std::strtol(chase, nullptr, 10));
                const char *frames = field(" frames ");
                const char *p = field(" seconds");
                for (long n = frames ? std::strtol(frames, nullptr, 10) : 0; n > 0 && p; --n) {
                    char *end = nullptr;
                    c.seconds.push_back(std::strtof(p, &end));
                    p = end;
                }
                std::array<float, 3> angles = {0, 0, 0};
                p = field(" angles ");
                for (size_t i = 0; i < 2 && p; ++i) {
                    char *end = nullptr;
                    angles[i] = std::strtof(p, &end);
                    p = end;
                }
                c.pitch = angles[0];
                c.yaw = angles[1];
                read(" target ", c.target);
                p = field(" ship ");
                for (float &x : c.ship) {
                    char *end = nullptr;
                    x = p ? std::strtof(p, &end) : 0;
                    p = end;
                }
            }
            trace.cameras[trace.passes.size() + 1] = c;
        } else if (line.rfind("died ", 0) == 0) {
            const auto id = int32_t(std::strtoul(std::string(line.substr(5)).c_str(), nullptr, 16));
            trace.deaths.emplace_back(trace.passes.size(), id);
        } else if (line.rfind("+0x", 0) == 0) {
            InterfaceTrace::Call call;
            call.pass = trace.passes.size();
            call.offset = int(std::strtol(std::string(line.substr(1, 5)).c_str(), nullptr, 16));
            call.line = std::string(line);
            trace.calls.push_back(std::move(call));
        }
    }
    return trace;
}

namespace {

// A call's arguments, the line up to its answer.
std::string_view argumentsOf(const std::string &line) {
    const size_t equals = line.rfind(") = ");
    return std::string_view(line).substr(0, equals == std::string::npos ? line.size() : equals);
}

// A float answer (traceLine's kFloat), or none for one that isn't.
bool floatAnswer(const std::string &line, double &out) {
    const size_t equals = line.rfind(") = ");
    if (equals == std::string::npos)
        return false;
    const std::string answer = line.substr(equals + 4);
    if (answer.empty() || answer.rfind("0x", 0) == 0 || answer == "-" || answer == "object" || answer[0] == '(')
        return false;
    char *end = nullptr;
    out = std::strtod(answer.c_str(), &end);
    return end && *end == 0;
}

// Three numbers, as an object line's place: false for what isn't.
bool place(const std::string &text, double out[3]) {
    const char *at = text.c_str();
    for (int i = 0; i < 3; ++i) {
        char *end = nullptr;
        out[i] = std::strtod(at, &end);
        if (end == at)
            return false;
        at = end;
    }
    return true;
}

// Places' distance, or none when either isn't one.
bool distance(const std::string &x, const std::string &y, double &out) {
    double a[3];
    double b[3];
    if (!place(x, a) || !place(y, b))
        return false;
    out = std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
    return true;
}

// FNV-1a of each spawn's definition in lower case, in turn.
uint64_t definitionsHash(const std::vector<InterfaceTrace::Spawn> &spawns, size_t passes) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (const InterfaceTrace::Spawn &s : spawns) {
        if (s.pass > passes)
            continue;
        for (const char c : text::toLower(s.odf) + '\n') {
            h ^= uint8_t(c);
            h *= 0x100000001b3ull;
        }
    }
    return h;
}

// The calls of each pass, by where they begin in `calls`.
std::vector<size_t> passStarts(const InterfaceTrace &t, size_t passes) {
    std::vector<size_t> starts(passes + 2, t.calls.size());
    size_t i = 0;
    for (size_t p = 0; p <= passes; ++p) {
        while (i < t.calls.size() && t.calls[i].pass < p)
            ++i;
        starts[p] = i;
    }
    return starts;
}

} // namespace

namespace {

// A trace's camera events, by pass: a set of each, as TraceComparison::Camera::Event numbers them.
std::map<uint64_t, std::array<bool, 4>> cameraEvents(const std::map<uint64_t, TracedCamera> &cameras, uint64_t passes) {
    std::map<uint64_t, std::array<bool, 4>> out;
    const TracedCamera *last = nullptr;
    for (const auto &[pass, c] : cameras) {
        if (pass > passes)
            break;
        std::array<bool, 4> e = {};
        const bool was = last && last->director;
        e[0] = c.director && !was;
        e[1] = !c.director && was;
        e[2] = c.director && (!was || c.progress < last->progress);
        e[3] = c.director && c.done && (!was || !last->done || e[2]);
        if (e[0] || e[1] || e[2] || e[3])
            out[pass] = e;
        last = &c;
    }
    return out;
}

double apart(const std::array<float, 3> &a, const std::array<float, 3> &b) {
    const double dx = double(a[0]) - b[0];
    const double dy = double(a[1]) - b[1];
    const double dz = double(a[2]) - b[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

void compareCameras(const std::map<uint64_t, TracedCamera> &hosted, const std::map<uint64_t, TracedCamera> &native,
                    uint64_t passes, TraceComparison::Camera &out) {
    const auto h = cameraEvents(hosted, passes);
    const auto n = cameraEvents(native, passes);
    for (const auto &[pass, e] : h)
        for (size_t k = 0; k < 4; ++k) {
            if (!e[k])
                continue;
            ++out.hostedEvents[k];
            const auto it = n.find(pass);
            if (it != n.end() && it->second[k])
                ++out.sameEvents[k];
            else if (!out.firstApart || pass < out.firstApart)
                out.firstApart = pass;
        }
    for (const auto &[pass, e] : n)
        for (size_t k = 0; k < 4; ++k) {
            if (!e[k])
                continue;
            ++out.nativeEvents[k];
            const auto it = h.find(pass);
            if ((it == h.end() || !it->second[k]) && (!out.firstApart || pass < out.firstApart))
                out.firstApart = pass;
        }
    for (const auto &[pass, a] : hosted) {
        const auto it = native.find(pass);
        if (pass > passes || it == native.end())
            continue;
        const TracedCamera &b = it->second;
        ++out.passes;
        out.sameFov += std::fabs(double(a.fov) - double(b.fov)) <= 0.001 ? 1 : 0;
        if (a.director != b.director)
            continue;
        const double d = apart(a.at, b.at);
        const double aim = apart(a.forward, b.forward);
        const bool near = d <= kTraceTolerance && aim <= kAimTolerance;
        if (a.director) {
            ++out.held;
            out.heldNear += near ? 1 : 0;
            if (d > out.heldFurthest) {
                out.heldFurthest = d;
                out.heldFurthestPass = pass;
            }
            out.heldAim = std::max(out.heldAim, aim);
        } else {
            ++out.chase;
            out.chaseNear += near ? 1 : 0;
            if (!near && !out.chaseApart)
                out.chaseApart = pass;
            out.chaseFurthest = std::max(out.chaseFurthest, d);
            out.chaseAim = std::max(out.chaseAim, aim);
        }
    }
}

} // namespace

TraceComparison::Camera compareCameraTraces(const std::map<uint64_t, TracedCamera> &hosted,
                                            const std::map<uint64_t, TracedCamera> &native, uint64_t passes) {
    TraceComparison::Camera out;
    compareCameras(hosted, native, passes, out);
    return out;
}

TraceComparison compareTraces(const InterfaceTrace &hosted, const InterfaceTrace &native) {
    TraceComparison out;
    // Pass 0 is the start-up, before the first pass.
    const size_t passes = std::min(hosted.passes.size(), native.passes.size());
    for (const auto &[key, o] : native.objects)
        out.nativeObjects += key.first <= passes ? 1 : 0;
    // The map is ordered by pass, so an id's first entry is the first pass it is at.
    std::map<int32_t, std::string> firstPlace;
    for (const auto &[key, o] : hosted.objects)
        firstPlace.emplace(key.second, o.second);
    for (const auto &[key, o] : hosted.objects) {
        if (key.first > passes)
            continue;
        ++out.hostedObjects;
        const auto it = native.objects.find(key);
        if (it == native.objects.end())
            continue;
        ++out.bothObjects;
        out.sameState += o.first == it->second.first ? 1 : 0;
        out.samePlace += o.second == it->second.second ? 1 : 0;
        double d = 0;
        if (distance(o.second, it->second.second, d)) {
            out.nearPlace += d <= kTraceTolerance ? 1 : 0;
            out.furthest = std::max(out.furthest, d);
            if (o.first.find("craft 1") != std::string::npos && firstPlace.at(key.second) != o.second) {
                ++out.movedObjects;
                out.movedNear += d <= kTraceTolerance ? 1 : 0;
                out.movedFurthest = std::max(out.movedFurthest, d);
            }
        }
    }
    std::vector<std::pair<uint64_t, std::string>> nativeVariables;
    for (const auto &v : native.variables)
        if (v.first <= passes)
            nativeVariables.push_back(v);
    out.nativeVariables = nativeVariables.size();
    for (const auto &v : hosted.variables) {
        if (v.first > passes)
            continue;
        ++out.hostedVariables;
        if (std::find(nativeVariables.begin(), nativeVariables.end(), v) != nativeVariables.end())
            ++out.sameVariables;
    }
    // The spawns in turn, each side's nth with the other's.
    std::vector<const InterfaceTrace::Spawn *> nativeSpawns;
    for (const InterfaceTrace::Spawn &s : native.spawns)
        if (s.pass <= passes)
            nativeSpawns.push_back(&s);
    out.nativeSpawns = nativeSpawns.size();
    for (const InterfaceTrace::Spawn &a : hosted.spawns) {
        if (a.pass > passes)
            continue;
        const size_t i = out.hostedSpawns++;
        if (i >= nativeSpawns.size())
            continue;
        const InterfaceTrace::Spawn &b = *nativeSpawns[i];
        if (a.pass != b.pass || a.id != b.id)
            continue;
        ++out.sameSpawns;
        if (!text::equalsIgnoreCase(a.odf, b.odf) || a.state != b.state)
            continue;
        ++out.sameSpawnDefinitions;
        double d = 0;
        if (distance(a.place, b.place, d)) {
            out.nearSpawns += d <= kTraceTolerance ? 1 : 0;
            out.spawnFurthest = std::max(out.spawnFurthest, d);
        }
    }
    out.hostedSpawnHash = definitionsHash(hosted.spawns, passes);
    out.nativeSpawnHash = definitionsHash(native.spawns, passes);
    const std::vector<size_t> h = passStarts(hosted, passes);
    const std::vector<size_t> n = passStarts(native, passes);
    for (size_t p = 0; p <= passes; ++p) {
        const size_t hosts = h[p + 1] - h[p];
        const size_t natives = n[p + 1] - n[p];
        out.hosted += hosts;
        out.native += natives;
        bool same = hosts == natives;
        for (size_t i = 0; i < std::max(hosts, natives); ++i) {
            const InterfaceTrace::Call *a = i < hosts ? &hosted.calls[h[p] + i] : nullptr;
            const InterfaceTrace::Call *b = i < natives ? &native.calls[n[p] + i] : nullptr;
            const bool exact = a && b && a->line == b->line;
            double x = 0;
            double y = 0;
            const bool near = a && b && !exact && a->offset == b->offset &&
                              argumentsOf(a->line) == argumentsOf(b->line) && floatAnswer(a->line, x) &&
                              floatAnswer(b->line, y) && std::fabs(x - y) <= kTraceTolerance;
            const bool match = exact || near;
            if (a && b) {
                ++out.compared;
                std::pair<size_t, size_t> &slot = out.bySlot[a->offset];
                ++slot.first;
                if (match)
                    ++slot.second;
                if (exact) {
                    ++out.matching;
                } else if (near) {
                    ++out.near;
                } else if (a->offset != b->offset) {
                    ++out.otherSlot;
                } else if (argumentsOf(a->line) != argumentsOf(b->line)) {
                    ++out.otherArguments;
                } else {
                    ++out.otherAnswer;
                }
            }
            if (!match) {
                same = false;
                if (!out.first.found) {
                    out.first.found = true;
                    out.first.pass = p;
                    out.first.index = i;
                    out.first.offset = a ? a->offset : b->offset;
                    out.first.hosted = a ? a->line : "(none)";
                    out.first.native = b ? b->line : "(none)";
                }
            }
        }
        if (p > 0) {
            ++out.passes;
            if (same)
                ++out.passesMatching;
        }
    }
    // The fight: the hits, each side's nth with the other's.
    std::vector<const std::pair<uint64_t, TracedHit> *> nativeHits;
    for (const auto &hit : native.hits)
        if (hit.first <= passes)
            nativeHits.push_back(&hit);
    out.nativeHits = nativeHits.size();
    for (const auto &hit : hosted.hits) {
        if (hit.first > passes)
            continue;
        const size_t i = out.hostedHits++;
        if (i >= nativeHits.size())
            continue;
        const auto &[pass, b] = *nativeHits[i];
        const TracedHit &a = hit.second;
        out.sameHits += pass == hit.first && a.target == b.target && a.attacker == b.attacker ? 1 : 0;
    }
    for (const auto &death : native.deaths)
        out.nativeDeaths += death.first <= passes ? 1 : 0;
    for (const auto &death : hosted.deaths) {
        if (death.first > passes)
            continue;
        ++out.hostedDeaths;
        out.sameDeaths += std::count(native.deaths.begin(), native.deaths.end(), death) > 0 ? 1 : 0;
    }
    for (const auto &[key, hull] : native.hulls)
        out.nativeHulls += key.first <= passes ? 1 : 0;
    for (const auto &[key, a] : hosted.hulls) {
        if (key.first > passes)
            continue;
        ++out.hostedHulls;
        const auto it = native.hulls.find(key);
        if (it == native.hulls.end())
            continue;
        ++out.bothHulls;
        const InterfaceTrace::Hull &b = it->second;
        double d = std::fabs(double(a.hull) - double(b.hull));
        if (a.hasShields != b.hasShields)
            d = std::max(d, double(std::max(a.shields, b.shields)) + 1);
        else if (a.hasShields)
            d = std::max(d, std::fabs(double(a.shields) - double(b.shields)));
        out.nearHulls += d <= kTraceTolerance ? 1 : 0;
        if (d > out.hullFurthest) {
            out.hullFurthest = d;
            out.hullFurthestPass = key.first;
        }
    }
    // The flights of the crafts the program moved: the map is ordered by
    // pass, so an id's first entry is its first place.
    std::map<int32_t, std::array<float, 3>> firstFlight;
    std::map<int32_t, bool> moved;
    for (const auto &[key, f] : hosted.flights) {
        const auto [it, made] = firstFlight.emplace(key.second, f.at);
        if (!made && it->second != f.at)
            moved[key.second] = true;
    }
    for (const auto &[key, a] : hosted.flights) {
        const auto it = native.flights.find(key);
        if (key.first > passes || !moved.count(key.second) || it == native.flights.end())
            continue;
        const TracedFlight &b = it->second;
        const double dx = double(a.at[0]) - b.at[0];
        const double dy = double(a.at[1]) - b.at[1];
        const double dz = double(a.at[2]) - b.at[2];
        const double d = std::sqrt(dx * dx + dy * dy + dz * dz);
        TraceComparison::Flight &c = out.flights[key.second];
        if (!c.both++)
            c.first = key.first;
        if (d <= kTraceTolerance)
            ++c.near;
        else if (!c.apart)
            c.apart = key.first;
        c.furthest = std::max(c.furthest, d);
    }
    compareCameras(hosted.cameras, native.cameras, passes, out.camera);
    return out;
}

TraceAnswers traceAnswers(const InterfaceTrace &trace, const std::vector<int> &slots) {
    TraceAnswers out;
    out.slots = slots;
    for (const InterfaceTrace::Call &c : trace.calls) {
        if (std::find(slots.begin(), slots.end(), c.offset) == slots.end())
            continue;
        const size_t equals = c.line.rfind(") = 0x");
        if (equals == std::string::npos)
            continue;
        out.answers[{c.pass, c.offset}].push_back(uint32_t(std::strtoul(c.line.c_str() + equals + 4, nullptr, 16)));
    }
    return out;
}

bool TraceAnswers::find(uint64_t pass, int slot, size_t n, uint32_t &out) const {
    const auto it = answers.find({pass, slot});
    if (it == answers.end() || n >= it->second.size())
        return false;
    out = it->second[n];
    return true;
}

} // namespace reluva::stlegacy
