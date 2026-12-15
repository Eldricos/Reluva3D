// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR commands for the plain files: the text lists,
// the Targa pictures and the WAV sounds.

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/formats/text.h"
#include "image/image.h"

#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

using namespace reluva;
using namespace reluva::phoenixvr;
using namespace reluva::tool;

// A text list's entries, numbered as the scripts number them.
int cmdText(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr text <file.txt>\n");
        return 2;
    }
    std::vector<uint8_t> data;
    if (!readFile(argv[2], data)) {
        std::fprintf(stderr, "%s: can't be read\n", argv[2]);
        return 1;
    }
    const std::vector<std::string> list = parseTextList(data);
    for (size_t i = 0; i < list.size(); ++i)
        std::printf("%4zu  %s\n", i + 1, list[i].c_str());
    return 0;
}

// Every picture, sound and text list under a folder read, and what they hold.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr files-check <game folder>\n");
        return 2;
    }
    std::error_code ec;
    int pictures = 0;
    int sounds = 0;
    int lists = 0;
    size_t entries = 0;
    int failed = 0;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(argv[2], ec)) {
        if (!entry.is_regular_file())
            continue;
        const std::string ext = fs::toLower(entry.path().extension().string());
        if (ext != ".tga" && ext != ".wav" && ext != ".txt")
            continue;
        std::vector<uint8_t> data;
        if (!readFile(entry.path(), data)) {
            std::printf("%s: can't be read\n", entry.path().string().c_str());
            failed++;
            continue;
        }
        Error err;
        if (ext == ".tga") {
            image::Image img;
            err = image::decode(data, img);
            pictures++;
        } else if (ext == ".wav") {
            audio::Sound sound;
            err = audio::decodeWav(data, sound);
            sounds++;
        } else {
            entries += parseTextList(data).size();
            lists++;
        }
        if (err) {
            std::printf("%s: %s\n", entry.path().string().c_str(), err.message.c_str());
            failed++;
        }
    }
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    std::printf("%d pictures, %d sounds, %d text lists (%zu entries); %d failed\n", pictures, sounds, lists, entries,
                failed);
    return failed ? 1 : 0;
}

const Commands
    kCommands("phoenixvr",
              {
                  {"text", "<file.txt>", "list a text list's entries, numbered as the scripts number them", cmdText},
                  {"files-check", "<game folder>", "read every picture (.tga), sound (.wav) and text list", cmdCheck},
              });

} // namespace
