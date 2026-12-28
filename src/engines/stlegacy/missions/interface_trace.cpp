// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/missions/interface_trace.h"

#include "emulation/x86/cpu.h"
#include "engines/stlegacy/missions/script_interface.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace reluva::stlegacy {

namespace {

// The slots whose methods set only AL, or return nothing, by their code
// in 1.0 (each the same in 1.1 and 1.2); and two that give a pointer.
struct Kind {
    int offset;
    TraceResult result;
};
constexpr Kind kKinds[] = {
    {0x0b8, TraceResult::kNone},   // 0x40bdf0
    {0x144, TraceResult::kByte},   // 0x40bbc0
    {0x14c, TraceResult::kByte},   // 0x408a70
    {0x330, TraceResult::kNone},   // 0x408e90
    {0x370, TraceResult::kNone},   // 0x4090e0
    {0x3c0, TraceResult::kNone},   // 0x408b00
    {0x3c4, TraceResult::kNone},   // 0x408af0
    {0x3dc, TraceResult::kByte},   // 0x409ab0: the flag it replaced
    {0x3e0, TraceResult::kNone},   // 0x409110
    {0x3f4, TraceResult::kNone},   // 0x409c80
    {0x488, TraceResult::kNone},   // 0x409d20
    {0x490, TraceResult::kNone},   // 0x409d70
    {0x4d8, TraceResult::kNone},   // 0x409f40
    {0x52c, TraceResult::kNone},   // 0x40e8b0
    {0x530, TraceResult::kObject}, // 0x40efa0: the list's new node
    {0x538, TraceResult::kObject}, // 0x40f330
    {0x5fc, TraceResult::kNone},   // 0x40aee0
    {0x620, TraceResult::kNone},   // 0x40b0e0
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

std::string traceVariableLine(int offset, uint32_t value) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "variable +0x%03x 0x%x", unsigned(offset), value);
    return buf;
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
            const auto id = int32_t(std::strtoul(std::string(line.substr(7, 10)).c_str(), nullptr, 16));
            trace.objects[id] = {std::string(line.substr(18, at - 18)), std::string(line.substr(at + 4))};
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

TraceComparison compareTraces(const InterfaceTrace &hosted, const InterfaceTrace &native) {
    TraceComparison out;
    out.hostedObjects = hosted.objects.size();
    out.nativeObjects = native.objects.size();
    for (const auto &[id, o] : hosted.objects) {
        const auto it = native.objects.find(id);
        if (it == native.objects.end())
            continue;
        ++out.bothObjects;
        out.sameState += o.first == it->second.first ? 1 : 0;
        out.samePlace += o.second == it->second.second ? 1 : 0;
    }
    // Pass 0 is the start-up, before the first pass.
    const size_t passes = std::min(hosted.passes.size(), native.passes.size());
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
            const bool match = a && b && a->line == b->line;
            if (a && b) {
                ++out.compared;
                std::pair<size_t, size_t> &slot = out.bySlot[a->offset];
                ++slot.first;
                if (match) {
                    ++out.matching;
                    ++slot.second;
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
    return out;
}

} // namespace reluva::stlegacy
