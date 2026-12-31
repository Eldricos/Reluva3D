// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/host/gate.h"

#include <algorithm>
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

} // namespace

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
        format("%s, %ux%u, capabilities %s, draw threads %s, native code for the blocks %s, sound %s\n",
               run.map.c_str(), run.width, run.height, capsName(run.caps), drawThreadsName(run.drawThreads),
               run.nativeBlocks ? "on" : "off", run.sound ? "on" : "off");
    if (run.drawThreads == Threads::kGpu && result.drewOn != Threads::kGpu)
        out += "  no GPU: drawn on the draw threads (auto)\n";
    if (result.mapCommand && result.firstDrawn) {
        const GateSnapshot &a = *result.mapCommand;
        const GateSnapshot &b = *result.firstDrawn;
        out += format("  load, from the map command to the first frame drawn (frame %u): %.2f seconds, %.2f billion "
                      "instructions\n",
                      result.firstDrawnFrame, double(b.nanoseconds - a.nanoseconds) / 1e9,
                      double(b.instructions - a.instructions) / 1e9);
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
    for (size_t part = 0; part < x86::TimeSplit::kParts; ++part)
        out += format("    %7.2f %s\n", perFrameMs(b.split[part] - a.split[part], frames),
                      x86::TimeSplit::name(x86::TimeSplit::Part(part)));
    out += format("  beside it, ms a frame: the draw threads %.2f, added up; the sound's mixing %.2f\n",
                  perFrameMs(b.drawThreadNanoseconds - a.drawThreadNanoseconds, frames),
                  perFrameMs(b.mixNanoseconds - a.mixNanoseconds, frames));
    const auto each = [frames](uint64_t from, uint64_t to) { return double(to - from) / frames; };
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
