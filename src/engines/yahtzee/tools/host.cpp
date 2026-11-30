// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/yahtzee/host.h"

#include "common/stream.h"
#include "devtools/tool.h"
#include "image/image.h"

#include <charconv>
#include <cstdio>
#include <string_view>

namespace {

constexpr const char *kArguments =
    "<game folder> <disc folder or -> <save folder> <limit> [--high-color] [--trace] [--frame <png>]";

int cmdHost(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(stderr, "usage: reluva-tool yahtzee host %s\n", kArguments);
        return 2;
    }
    reluva::yahtzee::HostOptions options;
    options.game = argv[2];
    if (std::string_view(argv[3]) != "-")
        options.disc = argv[3];
    options.saves = argv[4];
    const std::string_view limit = argv[5];
    const auto result = std::from_chars(limit.data(), limit.data() + limit.size(), options.instructionLimit);
    if (result.ec != std::errc() || result.ptr != limit.data() + limit.size() || !options.instructionLimit) {
        std::fputs("Pass a positive instruction limit\n", stderr);
        return 2;
    }
    std::filesystem::path framePath;
    for (int index = 6; index < argc; ++index) {
        const std::string_view flag = argv[index];
        if (flag == "--trace" && !options.traceCalls) {
            options.traceCalls = true;
        } else if (flag == "--high-color" && options.displayBits == 8) {
            options.displayBits = 16;
        } else if (flag == "--frame" && framePath.empty() && index + 1 < argc) {
            framePath = argv[++index];
        } else {
            std::fprintf(stderr, "usage: reluva-tool yahtzee host %s\n", kArguments);
            return 2;
        }
    }
    options.log = [](const std::string &line) { std::fputs(line.c_str(), stderr); };
    reluva::image::Image frame;
    if (!framePath.empty())
        options.present = [&frame](const reluva::Surface &surface) { frame = {surface.w, surface.h, surface.pixels}; };
    const reluva::Error error = reluva::yahtzee::runRetail(options);
    if (error)
        std::fprintf(stderr, "%s\n", error.message.c_str());
    if (!framePath.empty()) {
        if (frame.rgba.empty()) {
            std::fputs("The game produced no frame\n", stderr);
            return 1;
        }
        if (!reluva::writeFile(framePath, reluva::image::encodePng(frame))) {
            std::fputs("Couldn't write the frame capture\n", stderr);
            return 1;
        }
    }
    return error ? 1 : 0;
}

const reluva::tool::Commands kCommands(
    "yahtzee",
    {{"host", "<game folder> <disc folder or -> <save folder> <limit> [--high-color] [--trace] [--frame <png>]",
      "trace the English game's startup in the x86 host", cmdHost}});

} // namespace
