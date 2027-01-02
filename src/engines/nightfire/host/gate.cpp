// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/host/gate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::nightfire {

namespace {

using Caps = x86::DirectX::Direct3D8Caps;
using Threads = x86::DirectX::DrawThreads;

constexpr uint32_t kLargestMode = 4096;

// printf into a string.
template<typename... Args>
std::string format(const char *pattern, Args... args) {
    char text[256];
    std::snprintf(text, sizeof text, pattern, args...);
    return text;
}

double perFrameMs(uint64_t nanoseconds, uint32_t frames) {
    return frames ? double(nanoseconds) / 1e6 / frames : 0.0;
}

// The other stand-ins' time from `a` to `b`, by name, the most first:
// those of `least` nanoseconds or more, `most` of them at most.
std::vector<std::pair<std::string, uint64_t>> standInsBetween(const GateResult &result, const GateSnapshot &a,
                                                              const GateSnapshot &b, uint64_t least, size_t most) {
    std::vector<std::pair<std::string, uint64_t>> all;
    for (size_t label = 1; label < b.standIns.size(); ++label) {
        const uint64_t spent = b.standIns[label] - (label < a.standIns.size() ? a.standIns[label] : 0);
        if (spent >= least && spent)
            all.emplace_back(label < result.standInNames.size() ? result.standInNames[label] : "?", spent);
    }
    std::stable_sort(all.begin(), all.end(), [](const auto &x, const auto &y) { return x.second > y.second; });
    if (all.size() > most)
        all.resize(most);
    return all;
}

std::string filesReport(const x86::Win32Process::FileWork &a, const x86::Win32Process::FileWork &b) {
    return format("files opened %llu, paths asked about %llu, folders read for names %llu, folders searched %llu, "
                  "folders made %llu",
                  static_cast<unsigned long long>(b.opened - a.opened),
                  static_cast<unsigned long long>(b.queries - a.queries),
                  static_cast<unsigned long long>(b.foldersRead - a.foldersRead),
                  static_cast<unsigned long long>(b.foldersSearched - a.foldersSearched),
                  static_cast<unsigned long long>(b.foldersMade - a.foldersMade)) +
           (b.closedBehind != a.closedBehind || b.waits != a.waits
                ? format(", closed behind %llu, waited for them %llu times, %.1f ms",
                         static_cast<unsigned long long>(b.closedBehind - a.closedBehind),
                         static_cast<unsigned long long>(b.waits - a.waits), double(b.waitedNs - a.waitedNs) / 1e6)
                : std::string());
}

// Where the load's wall clock went, from the map command `a` to the first
// frame drawn `b`, for a machine whose loads are to be compared with
// another's.
std::string loadReport(const GateResult &result, const GateSnapshot &a, const GateSnapshot &b) {
    std::string out = "  the load's wall clock, seconds:\n";
    for (size_t part = 0; part < x86::TimeSplit::kParts; ++part) {
        const uint64_t spent = b.split[part] - a.split[part];
        if (spent < 10'000'000)
            continue;
        out += format("    %7.2f %s\n", double(spent) / 1e9, x86::TimeSplit::name(x86::TimeSplit::Part(part)));
        if (part != x86::TimeSplit::kNative)
            continue;
        for (const auto &[name, spent] : standInsBetween(result, a, b, 50'000'000, 8))
            out += format("           %7.2f %s\n", double(spent) / 1e9, name.c_str());
    }
    out += "  the load's " + filesReport(a.files, b.files) +
           format("; block fits stood in for %llu; native calls %llu, the steady clock read in %.0f ns\n",
                  static_cast<unsigned long long>(b.blockFits - a.blockFits),
                  static_cast<unsigned long long>(b.nativeCalls - a.nativeCalls), result.clockRead);
    return out;
}

} // namespace

double clockRead() {
    constexpr int kReads = 100'000;
    const auto start = std::chrono::steady_clock::now();
    auto last = start;
    for (int i = 0; i < kReads; ++i)
        last = std::chrono::steady_clock::now();
    return double(std::chrono::duration_cast<std::chrono::nanoseconds>(last - start).count()) / kReads;
}

double percentile(std::vector<double> values, double fraction) {
    if (values.empty())
        return 0;
    std::stable_sort(values.begin(), values.end());
    const double rank = std::ceil(std::clamp(fraction, 0.0, 1.0) * double(values.size()));
    return values[size_t(std::max(rank, 1.0)) - 1];
}

std::optional<std::pair<uint32_t, uint32_t>> parseMode(const std::string &text) {
    const size_t x = text.find('x');
    if (x == std::string::npos || x == 0 || x + 1 == text.size())
        return std::nullopt;
    const std::string width = text.substr(0, x);
    const std::string height = text.substr(x + 1);
    const auto digits = [](const std::string &s) {
        return s.size() <= 4 && std::all_of(s.begin(), s.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
    };
    if (!digits(width) || !digits(height))
        return std::nullopt;
    const auto w = uint32_t(std::strtoul(width.c_str(), nullptr, 10));
    const auto h = uint32_t(std::strtoul(height.c_str(), nullptr, 10));
    if (!w || !h || w > kLargestMode || h > kLargestMode)
        return std::nullopt;
    return std::pair{w, h};
}

std::optional<Caps> parseCaps(const std::string &text) {
    for (const Caps caps : {Caps::kAll, Caps::kNoPixelShaders, Caps::kOneTexture})
        if (text == capsName(caps))
            return caps;
    return std::nullopt;
}

std::optional<Threads> parseDrawThreads(const std::string &text) {
    for (const Threads threads : {Threads::kOne, Threads::kAuto, Threads::kGpu})
        if (text == drawThreadsName(threads))
            return threads;
    return std::nullopt;
}

const char *capsName(Caps caps) {
    switch (caps) {
    case Caps::kNoPixelShaders:
        return "no-pixel-shaders";
    case Caps::kOneTexture:
        return "one-texture";
    case Caps::kAll:
        break;
    }
    return "all";
}

const char *drawThreadsName(Threads threads) {
    switch (threads) {
    case Threads::kOne:
        return "one";
    case Threads::kGpu:
        return "gpu";
    case Threads::kAuto:
    case Threads::kAlways:
        break;
    }
    return "auto";
}

std::string gateReport(const GateRun &run, const GateResult &result) {
    std::string out =
        format("%s, %ux%u, capabilities %s, draw threads %s, native code for the blocks %s, the "
               "renderer's block fits %s, the music decoded %s, files closed %s, sound %s%s\n",
               run.map.c_str(), run.width, run.height, capsName(run.caps), drawThreadsName(run.drawThreads),
               run.nativeBlocks ? "on" : "off", run.nativeBlockFits ? "native" : "emulated",
               run.nativeVorbis ? "native" : "emulated", run.closesBehind ? "behind" : "inline",
               run.sound ? "on" : "off", run.presentLate ? ", frames shown a Present late" : "");
    if (run.drawThreads == Threads::kGpu && result.drewOn != Threads::kGpu)
        out += "  no GPU: drawn on the draw threads (auto)\n";
    if (result.mapCommand && result.firstDrawn) {
        const GateSnapshot &a = *result.mapCommand;
        const GateSnapshot &b = *result.firstDrawn;
        out += format("  load, from the map command to the first frame drawn (frame %u): %.2f seconds, %.2f billion "
                      "instructions\n",
                      result.firstDrawnFrame, double(b.nanoseconds - a.nanoseconds) / 1e9,
                      double(b.instructions - a.instructions) / 1e9);
        out += loadReport(result, a, b);
    } else if (result.mapCommand) {
        out += "  load: no frame drawn\n";
    }
    if (!result.from || !result.to || result.frameMs.empty())
        return out;
    const GateSnapshot &a = *result.from;
    const GateSnapshot &b = *result.to;
    const auto frames = uint32_t(result.frameMs.size());
    const double seconds = double(b.nanoseconds - a.nanoseconds) / 1e9;
    const uint64_t instructions = b.instructions - a.instructions;
    out += format("  %u frames from frame %u: %.2f seconds, %.1f frames a second, %.0f million instructions a "
                  "second, %llu a frame\n",
                  frames, result.fromFrame, seconds, seconds > 0 ? frames / seconds : 0.0,
                  seconds > 0 ? double(instructions) / seconds / 1e6 : 0.0,
                  static_cast<unsigned long long>(instructions / frames));
    out += format("  frames presented at %dx%d\n", result.frameWidth, result.frameHeight);
    out += format("  frame times, ms: median %.1f, 95th %.1f, 99th %.1f, worst %.1f\n", percentile(result.frameMs, 0.5),
                  percentile(result.frameMs, 0.95), percentile(result.frameMs, 0.99), percentile(result.frameMs, 1));
    out += "  a frame's wall clock, ms:\n";
    for (size_t part = 0; part < x86::TimeSplit::kParts; ++part) {
        out += format("    %7.2f %s\n", perFrameMs(b.split[part] - a.split[part], frames),
                      x86::TimeSplit::name(x86::TimeSplit::Part(part)));
        if (part != x86::TimeSplit::kNative)
            continue;
        // A twentieth of a millisecond a frame or more, the 8 that took the most.
        for (const auto &[name, spent] : standInsBetween(result, a, b, uint64_t(frames) * 50000, 8))
            out += format("           %7.2f %s\n", perFrameMs(spent, frames), name.c_str());
    }
    out += format("  beside it, ms a frame: the draw threads %.2f, added up; the sound's mixing %.2f\n",
                  perFrameMs(b.drawThreadNanoseconds - a.drawThreadNanoseconds, frames),
                  perFrameMs(b.mixNanoseconds - a.mixNanoseconds, frames));
    const auto each = [frames](uint64_t from, uint64_t to) { return double(to - from) / frames; };
    out += format("  native calls a frame: %.1f\n", each(a.nativeCalls, b.nativeCalls));
    out += format("  draws a frame: %.1f; drawn only by the processor: %.1f with a pixel shader, %.1f from a cube, "
                  "%.1f into a cube\n",
                  each(a.draws, b.draws), each(a.pixelShaderDraws, b.pixelShaderDraws), each(a.cubeDraws, b.cubeDraws),
                  each(a.cubeTargetDraws, b.cubeTargetDraws));
    if (result.sound)
        out += format("  sound underruns: %llu (stale blocks heard: %llu)\n",
                      static_cast<unsigned long long>(b.underruns - a.underruns),
                      static_cast<unsigned long long>(b.staleAudible - a.staleAudible));
    else
        out += "  sound underruns: not counted, the sound off\n";
    out += "  guest instructions a frame, by module:\n";
    for (const auto &[module, count] : b.byModule) {
        uint64_t before = 0;
        for (const auto &[m, n] : a.byModule)
            if (m == module)
                before = n;
        if (count > before)
            out += format("    %12llu %s\n", static_cast<unsigned long long>((count - before) / frames),
                          module.empty() ? "(no module)" : module.c_str());
    }
    return out;
}

std::string slowestReport(const GateResult &result, size_t count) {
    if (!count || !result.from || result.frames.size() != result.frameMs.size() || result.frames.empty())
        return "";
    std::vector<size_t> order(result.frames.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t a, size_t b) { return result.frameMs[a] > result.frameMs[b]; });
    order.resize(std::min(count, order.size()));
    std::string out = "  the slowest frames, ms:\n";
    for (const size_t i : order) {
        const GateSnapshot &a = i ? result.frames[i - 1] : *result.from;
        const GateSnapshot &b = result.frames[i];
        out += format("    frame %u, %.1f:", result.fromFrame + uint32_t(i) + 1, result.frameMs[i]);
        for (size_t part = 0; part < x86::TimeSplit::kParts; ++part) {
            const double ms = perFrameMs(b.split[part] - a.split[part], 1);
            if (ms < 1)
                continue;
            out += format(" %s %.1f", x86::TimeSplit::name(x86::TimeSplit::Part(part)), ms);
            if (part == x86::TimeSplit::kNative) {
                std::string calls;
                for (const auto &[name, spent] : standInsBetween(result, a, b, 500000, 6))
                    calls += format("%s%s %.1f", calls.empty() ? "" : ", ", name.c_str(), perFrameMs(spent, 1));
                if (!calls.empty())
                    out += " (" + calls + ")";
            }
            out += ";";
        }
        const x86::Win32Process::FileWork &fa = a.files;
        const x86::Win32Process::FileWork &fb = b.files;
        if (fb.queries != fa.queries || fb.opened != fa.opened || fb.foldersRead != fa.foldersRead ||
            fb.foldersSearched != fa.foldersSearched || fb.foldersMade != fa.foldersMade ||
            fb.closedBehind != fa.closedBehind || fb.waits != fa.waits)
            out += " " + filesReport(fa, fb) + ";";
        const uint64_t instructions = b.instructions - a.instructions;
        out += format(" the draw threads %.1f; %llu draws; %.2f million instructions",
                      perFrameMs(b.drawThreadNanoseconds - a.drawThreadNanoseconds, 1),
                      static_cast<unsigned long long>(b.draws - a.draws), double(instructions) / 1e6);
        std::string modules;
        for (const auto &[module, n] : b.byModule) {
            uint64_t before = 0;
            for (const auto &[m, k] : a.byModule)
                if (m == module)
                    before = k;
            if (n > before && (n - before) * 10 >= instructions)
                modules +=
                    format(", %s %.2f", module.empty() ? "(no module)" : module.c_str(), double(n - before) / 1e6);
        }
        out += modules + "\n";
    }
    return out;
}

std::string refusalsReport(const std::map<std::string, uint64_t> &refused) {
    if (refused.empty())
        return "  DirectX's methods refused: none\n";
    std::string out = "  DirectX's methods refused, and how often:\n";
    for (const auto &[what, count] : refused)
        out += format("    %8llu %s\n", static_cast<unsigned long long>(count), what.c_str());
    return out;
}

std::string techniquesReport(const std::map<std::string, uint64_t> &techniques) {
    std::vector<std::pair<std::string, uint64_t>> all(techniques.begin(), techniques.end());
    std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    std::string out = "  the run's draws, loading's too, by how they were made (Direct3D 8's states):\n";
    for (const auto &[how, count] : all)
        out += format("    %10llu %s\n", static_cast<unsigned long long>(count), how.c_str());
    return out;
}

} // namespace reluva::nightfire
