// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Alpha Team's release files, for telling the game's own from a
// mod's in a captured copy: each file setup installs from the CD's
// InstallShield cabinet into the game's folder, both lightmaps' (setup
// installs the high or the low resolution's LMap.pac), and the intro
// movie it copies from the CD's top, with its first bytes' MD5 and its
// size as detection signs them. Made December 2026 from the English CD
// (its cabinet unpacked by unshield) and an install from it: each
// installed file is the cabinet's, byte for byte, but Config.txt and
// Game.txt, which the cabinet has empty.

#include "engines/netimmerse/alphateam/content.h"

namespace reluva::netimmerse::alphateam {

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    if (gameId != kGameId)
        return {};
    return {
        {"ambient.pac", "5b5a637eff72489fe191e6ba575dd3af", 126598304},
        {"audio.pac", "2881a2a26b94d9d2c8401f3450a19759", 92796224},
        {"baseclasscomp.dll", "8fbb0fe147149f89921adff975a8afa8", 28672},
        {"behaviorcomp.dll", "6299d480b1a0021860b8f54594d2f957", 40960},
        {"bhvr.pac", "6e2ed1e3cc81583995361fa0ff31bd77", 4532456},
        {"ddpackeddirfilelib.dll", "14f314cb3da82541eb9c468e81f9ee8c", 69632},
        {"etc.pac", "4a1e77f9c0b6d1d912571666838c91c5", 11794154},
        {"fin.pac", "3044e816442cbf6965c128991ade421f", 20642530},
        {"launcher.exe", "de95d165154ea6e0ce1972015bcd0205", 507904},
        {"legoateam.exe", "f4e48a14ef43f73ded1536266e16b94b", 61440},
        {"legologiccomp.dll", "ca2e20470b3100f9a25dfe6456a119e6", 163840},
        {"lmap.pac", "c78850aa53e5ff5230ff9818b6738df2", 53475662},
        {"lmiintro.avi", "ccbee7b02fcdbc819b9f8bbc65946467", 39840492},
        {"loadcomp.dll", "10435e2f0634c42c586536c654804010", 749568},
        {"locale_en.pac", "333f2476ec15acf658af87f09dcbca43", 82323720},
        {"map.pac", "9d61f551f7649d7e3456a57dcb266339", 19654043},
        {"nia3dsound.dll", "6ff0790b6909d2d4f143de6d823fbcdb", 69632},
        {"nianimation.dll", "3ab365045b855574cf6ded5569eec9ca", 270336},
        {"nicollision.dll", "182cc079ad4fb4503bf49349e597b7a1", 188416},
        {"nidirect3d.dll", "f53fbd3ac816d13057231ccaf7888805", 225280},
        {"nimain.dll", "df186391bbb9471bf91972c3eef7bd3c", 667648},
        {"lmap.pac", "78d6cb2943468cd8b866eeca6c5d7a32", 3421132},
    };
}

std::vector<std::string> secretFiles(std::string_view gameId) {
    if (gameId != kGameId)
        return {};
    // Written on the player's machine, each naming it: the CD's drive and
    // the display (Config.txt), the settings and progress (Game.txt).
    return {"config.txt", "game.txt"};
}

} // namespace reluva::netimmerse::alphateam
