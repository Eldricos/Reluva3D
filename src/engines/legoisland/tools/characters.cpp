// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's LEGO Island command for the characters' looks in LEGO1.DLL
// (docs/engines/legoisland/formats/characters.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/legoisland/formats/characters.h"

#include <cstdio>

namespace {

using namespace reluva;
using namespace reluva::legoisland;
using namespace reluva::tool;

// Each character's pieces: the part drawn, its colour or picture; then where
// each piece starts, the colours and the paints' defaults.
int cmdCharacters(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool legoisland characters <LEGO1.DLL>\n");
        return 2;
    }
    std::vector<uint8_t> dll;
    if (!readFile(argv[2], dll)) {
        std::fprintf(stderr, "%s: can't be read\n", argv[2]);
        return 1;
    }
    CharacterLooks looks;
    if (Error e = readCharacterLooks(dll, looks)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const CharacterLook &c : looks.characters) {
        std::printf("%s:", c.name.c_str());
        for (size_t p = 0; p < kCharacterPieces.size(); p++) {
            const CharacterPieceLook &l = c.pieces[p];
            std::printf(" %s=", kCharacterPieces[p]);
            if (!l.part.empty())
                std::printf("%s/", l.part.c_str());
            std::printf("%s", (l.texture.empty() ? l.color : l.texture).c_str());
        }
        std::printf("\n");
    }
    if (looks.hasStarts)
        for (size_t p = 0; p < kCharacterPieces.size(); p++) {
            const CharacterPieceStart &st = looks.starts[p];
            std::printf("start %s: at %.3f %.3f %.3f, facing %.3f %.3f %.3f, up %.3f %.3f %.3f\n", kCharacterPieces[p],
                        st.position[0], st.position[1], st.position[2], st.direction[0], st.direction[1],
                        st.direction[2], st.up[0], st.up[1], st.up[2]);
        }
    for (const LegoColor &c : looks.colors)
        std::printf("colour %s: %u %u %u\n", c.name.c_str(), c.rgb[0], c.rgb[1], c.rgb[2]);
    for (const auto &[name, color] : looks.paints)
        std::printf("paint %s: %s\n", name.c_str(), color.c_str());
    std::printf("%zu characters, %zu colours, %zu paints\n", looks.characters.size(), looks.colors.size(),
                looks.paints.size());
    return 0;
}

const Commands kCommands("legoisland",
                         {
                             {"characters", "<LEGO1.DLL>",
                              "the characters' looks (hats, colours, faces) and the colours, from the game's tables",
                              cmdCharacters},
                         });

} // namespace
