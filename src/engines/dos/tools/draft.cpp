// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Drafts a record for a DOS game Reluva doesn't list: a developer's start
// on adding it (docs/engines/dos/drafting.md), never a way for players to
// run one.

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/dos/draft.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;

constexpr const char *kUsage = "usage: reluva-tool dos draft <game folder> <out folder> [--program <path>] "
                               "[--seconds <n>] [--label <volume>]\n";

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
    dos::DraftOptions options;
    for (int i = 4; i + 1 < argc; i += 2)
        if (std::strcmp(argv[i], "--program") == 0)
            options.program = argv[i + 1];
        else if (std::strcmp(argv[i], "--label") == 0)
            options.label = argv[i + 1];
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
    dos::Draft draft;
    if (const Error e = dos::draftGame(folder, options, draft)) {
        std::fprintf(stderr, "dos draft: %s\n", e.message.c_str());
        return 1;
    }
    bool ok = write(out / "DRAFT.md", dos::draftReport(draft)) && write(out / "record.cpp", dos::draftRecord(draft)) &&
              write(out / (draft.id + ".ini"), dos::draftMetadata(draft));
    if (const pc::Vga::Frame &f = draft.run.screen; ok && !f.empty()) {
        image::Image picture{f.width, f.height, {}};
        const std::vector<uint8_t> rgb = f.rgb();
        picture.rgba.reserve(rgb.size() / 3 * 4);
        for (size_t i = 0; i + 2 < rgb.size(); i += 3)
            picture.rgba.insert(picture.rgba.end(), {rgb[i], rgb[i + 1], rgb[i + 2], 255});
        ok = writeFile(out / "screen.png", image::encodePng(picture));
    }
    std::printf("%s: %s, %zu programs; the draft in %s\n", draft.id.c_str(),
                draft.program.empty() ? "no program the machine runs" : draft.program.c_str(), draft.programs.size(),
                out.string().c_str());
    return ok ? 0 : 1;
}

const tool::Commands
    kCommands("dos", {{"draft", "<game folder> <out folder> [--program <path>] [--seconds <n>] [--label <volume>]",
                       "draft a record for a DOS game Reluva doesn't list: its programs and what "
                       "they are, the files that tell its release, what a short run showed, and "
                       "the checklist left; for a developer to finish",
                       cmdDraft}});

} // namespace
