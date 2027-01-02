// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Drafts a record for a Windows game Reluva doesn't list: a developer's
// start on adding it (docs/engines/windows/drafting.md), never a way for
// players to run one.

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/windows/draft.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva;

constexpr const char *kUsage =
    "usage: reluva-tool windows draft <game folder> <out folder> [--program <path>] [--seconds <n>]\n";

bool write(const std::filesystem::path &path, const std::string &text) {
    if (writeFile(path, std::vector<uint8_t>(text.begin(), text.end())))
        return true;
    std::fprintf(stderr, "Can't write %s\n", path.string().c_str());
    return false;
}

int cmdDraft(int argc, char **argv) {
    if (argc < 4) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    const std::filesystem::path folder = argv[2];
    const std::filesystem::path out = argv[3];
    windows::DraftOptions options;
    for (int i = 4; i + 1 < argc; i += 2)
        if (std::strcmp(argv[i], "--program") == 0)
            options.program = argv[i + 1];
        else if (std::strcmp(argv[i], "--seconds") == 0)
            options.seconds = std::atof(argv[i + 1]);
        else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    std::error_code ec;
    std::filesystem::create_directories(out / "writes", ec);
    if (ec) {
        std::fprintf(stderr, "Can't make %s: %s\n", out.string().c_str(), ec.message().c_str());
        return 1;
    }
    // What the game writes goes to the draft's folder, never the game's.
    options.writes = out / "writes";
    windows::Draft draft;
    if (const Error e = windows::draftGame(folder, options, draft)) {
        std::fprintf(stderr, "windows draft: %s\n", e.message.c_str());
        return 1;
    }
    bool ok = write(out / "DRAFT.md", windows::draftReport(draft)) &&
              write(out / "record.cpp", windows::draftRecord(draft)) &&
              write(out / (draft.id + ".ini"), windows::draftMetadata(draft));
    if (const windows::Draft::Run &r = draft.run; ok && r.width) {
        image::Image picture{r.width, r.height, {}};
        picture.rgba.reserve(r.pixels.size() * 4);
        for (const uint32_t v : r.pixels)
            picture.rgba.insert(picture.rgba.end(), {uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v), 255});
        ok = writeFile(out / "screen.png", image::encodePng(picture));
    }
    std::printf("%s: %s, %zu programs; the draft in %s\n", draft.id.c_str(),
                draft.program.empty() ? "no program Reluva hosts" : draft.program.c_str(), draft.programs.size(),
                out.string().c_str());
    return ok ? 0 : 1;
}

const tool::Commands kCommands("windows",
                               {{"draft", "<game folder> <out folder> [--program <path>] [--seconds <n>]",
                                 "draft a record for a Windows game Reluva doesn't list: its programs, "
                                 "the windows-needs verdict on the game's, the files that tell its "
                                 "release, what a short run showed, and what's left; for a developer to finish",
                                 cmdDraft}});

} // namespace
