// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Zero commands for a game's sounds and films.

#include "audio/wav.h"
#include "devtools/tool.h"
#include "engines/zero/formats/packs.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

bool openPacks(const char *file, std::vector<Pack> &out) {
    if (Error err = findPacks(file, out)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

// The item two numbers on the command line say; null without it.
const PackItem *chosen(const std::vector<Pack> &packs, char **argv, const Pack *&pack) {
    const size_t which = std::strtoul(argv[3], nullptr, 10);
    const size_t item = std::strtoul(argv[4], nullptr, 10);
    if (which >= packs.size() || item >= packs[which].items.size()) {
        std::fprintf(stderr, "no such sound or film: see the packs command\n");
        return nullptr;
    }
    pack = &packs[which];
    return &pack->items[item];
}

// The sounds, streams and films in a file.
int cmdPacks(int argc, char **argv) {
    std::vector<Pack> packs;
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero packs <file>\n");
        return 2;
    }
    if (!openPacks(argv[2], packs))
        return 1;
    constexpr const char *kKinds[] = {"bank", "stream", "films"};
    for (size_t i = 0; i < packs.size(); ++i) {
        const Pack &p = packs[i];
        std::printf("%zu: %s 0x%08x, format %d, %d channel(s), %zu item(s)%s\n", i, kKinds[size_t(p.kind)],
                    unsigned(p.name), p.format, p.channels, p.items.size(), p.hasData ? "" : ", a list only");
        for (size_t k = 0; k < p.items.size(); ++k)
            std::printf("  %zu: 0x%08x at 0x%llx, %u bytes, %d Hz\n", k, unsigned(p.items[k].name),
                        static_cast<unsigned long long>(p.items[k].offset), unsigned(p.items[k].size), p.items[k].rate);
    }
    return 0;
}

// A sound as a WAV file, or a film as it's stored: a Bink file.
int cmdExtract(int argc, char **argv) {
    if (argc < 6) {
        std::fprintf(stderr, "usage: reluva-tool zero extract <file> <pack> <item> <out.wav or .bik>\n");
        return 2;
    }
    std::vector<Pack> packs;
    const Pack *pack = nullptr;
    const PackItem *item = openPacks(argv[2], packs) ? chosen(packs, argv, pack) : nullptr;
    if (!item)
        return 1;
    std::vector<uint8_t> bytes;
    audio::Sound sound;
    if (Error err =
            pack->kind == Pack::Kind::kFilms ? loadPackItem(*pack, *item, bytes) : loadPackSound(*pack, *item, sound)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    if (pack->kind != Pack::Kind::kFilms)
        bytes = audio::encodePcmWav(sound);
    std::ofstream out(argv[5], std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    return out ? 0 : 1;
}

const Commands kCommands("zero", {
                                     {"packs", "<file>", "list a file's banks of sounds, streams and films", cmdPacks},
                                     {"extract", "<file> <pack> <item> <out.wav or .bik>",
                                      "write one of a file's sounds or films out", cmdExtract},
                                 });

} // namespace
