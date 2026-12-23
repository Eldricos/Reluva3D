// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Phoenix VR commands for the plain files: the text lists,
// the Targa pictures and the WAV sounds.

#include "audio/wav.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/phoenixvr/formats/text.h"
#include "engines/phoenixvr/tools/checklist.h"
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

// Every picture, sound and text list under a folder read, and what they hold; with -v, each one's
// path and a checksum of what it reads as.
int cmdCheck(int argc, char **argv) {
    const bool listed = argc > 3 && std::string(argv[3]) == "-v";
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool phoenixvr files-check <game folder> [-v]\n");
        return 2;
    }
    std::error_code ec;
    int pictures = 0;
    int sounds = 0;
    int lists = 0;
    size_t entries = 0;
    int failed = 0;
    for (const auto &[name, path] : checks::gameFiles(argv[2], {".tga", ".wav", ".txt"}, ec)) {
        std::vector<uint8_t> data;
        if (!readFile(path, data)) {
            std::printf("%s: can't be read\n", name.c_str());
            failed++;
            continue;
        }
        const std::string ext = fs::toLower(path.extension().string());
        checks::Checksum sum;
        Error err;
        if (ext == ".tga") {
            image::Image img;
            err = image::decode(data, img);
            sum.bytes(&img.w, sizeof img.w);
            sum.bytes(&img.h, sizeof img.h);
            sum.values(img.rgba);
            pictures++;
        } else if (ext == ".wav") {
            audio::Sound sound;
            err = audio::decodeWav(data, sound);
            sum.bytes(&sound.rate, sizeof sound.rate);
            sum.bytes(&sound.channels, sizeof sound.channels);
            sum.values(sound.samples);
            sounds++;
        } else {
            const std::vector<std::string> list = parseTextList(data);
            for (const std::string &line : list)
                sum.bytes(line.c_str(), line.size() + 1);
            entries += list.size();
            lists++;
        }
        if (err) {
            std::printf("%s: %s\n", name.c_str(), err.message.c_str());
            failed++;
        } else if (listed) {
            std::printf("%s: %s\n", name.c_str(), sum.hex().c_str());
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
                  {"files-check", "<game folder> [-v]",
                   "read every picture (.tga), sound (.wav) and text list; -v lists each with a checksum", cmdCheck},
              });

} // namespace
