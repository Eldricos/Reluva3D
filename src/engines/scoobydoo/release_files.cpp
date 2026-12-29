// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Jinx at the Sphinx's release files, for telling the game's own from a
// mod's in a captured copy: each file of the game as Reluva imports it
// (the install's at the top, the CD's in cd/), with its first bytes' MD5
// and its size as detection signs them. Made December 2026 from an
// import of the English CD.

#include "engines/scoobydoo/content.h"
#include "engines/scoobydoo/detection.h"

namespace reluva::scoobydoo {

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    if (gameId != kJinxId)
        return {};
    return {
        {"hd.mma", "f980eaa5b907e514dd3649f38804adc1", 8225330},
        {"hd.mmp", "2308fed132b80abd631daf4160a886bd", 11264558},
        {"mummy.mms", "17d996eb0ed078a90ce9ab76357e81b9", 887171},
        {"mummy_hd.mmf", "1b9127ab93fe83c86b7d105547b68842", 10557374},
        {"scooby.exe", "2df7a8e242d525e589abbd2372a80824", 847872},
        {"cd/ibslogo.avi", "5cd7491cd7bb472350a57a10d1578861", 9021440},
        {"cd/mummy.mma", "73f64d40da88fa7d5aa79959733299fc", 34870606},
        {"cd/mummy.mmf", "2771ec9187236d3afdfb0a8883610218", 57219822},
        {"cd/mummy.mmp", "acd69eec416b74a5f2aade1c06e441ef", 107393012},
        {"cd/mummy_01.mmf", "d646c9695e9d3bc28c688e2cb817efb2", 97978720},
        {"cd/mummy_02.mmf", "b6755c0d49ebefc6846203c995cd9cbc", 168966920},
        {"cd/tlclogo.avi", "77e3a63ff31603e6b555ca3847c892c0", 8221184},
        {"cd/wblogo.avi", "39feda89629df13d36ccdeaccf3354d8", 2180096},
    };
}

} // namespace reluva::scoobydoo
