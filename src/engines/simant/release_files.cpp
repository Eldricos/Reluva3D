// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimAnt's release files, for telling the game's own from a mod's in a
// captured copy: each file of the game as Reluva imports it (all of the
// install's but SIMANTW.SYM, the program's symbols, and the tunes in
// SOUND), with its first bytes' MD5 and its size as detection signs them.
// Made December 2026 from an install of version 1.34.

#include "engines/simant/content.h"

namespace reluva::simant {

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    if (gameId != "simant")
        return {};
    return {
        {"font1", "30d8df802ddb68392f573cb64adddb11", 2694},
        {"font2", "0360e0e260f2a14c1b76989b078ecaa8", 2674},
        {"font3", "d717d9ba10664d678d5424f404de518d", 2942},
        {"font4", "d6b9ffd52a9482b3b24a964ea51f1608", 3070},
        {"fontres.fon", "f463e66c8b752134ec4f6e2e208070b3", 11264},
        {"mwinnt.dat", "7fc7ed79aa038d36ff229f0389eb2506", 211484},
        {"mwinnt.ndx", "db37e40f1b4df45fe3b8fd7ee5a8d809", 3236},
        {"readme.wri", "25b0cde05a80cd9b243f7c034bd1ba8e", 143488},
        {"shared.dat", "dcbc09c8d8bb6eb0397bd54f94117212", 103953},
        {"shared.ndx", "0f63aaa6f69608268ace322ebd979199", 4164},
        {"simant.cfg", "8e04ccb225de895f4753817b5065daf5", 37},
        {"simant.hlp", "c949f913a1f0201781ddfe46fee71151", 197256},
        {"simantw.exe", "1ed6bf3155fbc0b84931a68eea1ac61d", 516096},
        {"sound.dat", "53179b29c307979ae6a39d5032a0da1e", 288704},
        {"sound.ndx", "8a59b21d295a40c3f6f0fe6870dc8fc3", 1476},
        {"sound/antthme1.mid", "71b12e6271edfaa9809e7fdfe0203115", 6369},
        {"sound/antthme2.mid", "2d6a09ed74ae72b3211090f754296af3", 8075},
        {"sound/antthme3.mid", "47982f318095e9a2be786ed68cef8c1c", 4001},
        {"sound/attack.mid", "4d3b93466a0342fecbc6b09ff8b4495c", 248},
        {"sound/badnews.mid", "3a89706f21e88149e6b37ae99b4aff77", 235},
        {"sound/blackq.mid", "6dce0800ade0a325b469e8e3d8f63b50", 396},
        {"sound/call2arm.mid", "d508222880d4cf6a70c85274f8f06633", 366},
        {"sound/defeat.mid", "9b8eb95b9ad038f4c1be48dc9c53af91", 4136},
        {"sound/gamethme.mid", "5c8e75bd9df7d6392b04b0f57efcd314", 18721},
        {"sound/happy1.mid", "9f7776c5847ac7db45501b2cb14455c2", 350},
        {"sound/happy2.mid", "57058912579f6a7babb94ab35844c314", 336},
        {"sound/hmanawar.mid", "211248f776e032e12f5c6be388aeb857", 3919},
        {"sound/hmanthme.mid", "330ba10179ff7a7aa8949578ec130d98", 4155},
        {"sound/jolly1.mid", "e0de3727f56cf16daab53797382868b7", 822},
        {"sound/jolly2.mid", "a2267dedf5e683f573b01b7538f4c6cf", 784},
        {"sound/jolly3.mid", "920b9245f03174d2bc8311adf843ef1a", 480},
        {"sound/jolly4.mid", "e7479ade862c1742a647121ce1800ec3", 806},
        {"sound/jolly5.mid", "0c487569c460da489ec93f758256e558", 758},
        {"sound/newbody.mid", "cbde9834a7ff37e687e216fe71b946dd", 596},
        {"sound/newcoln2.mid", "e7014544fd9b567da2c865256fd309a1", 714},
        {"sound/omnious1.mid", "6d7377b5c6d3e743f43191a56e681ca8", 625},
        {"sound/qn4day.mid", "d164a7c8f0868f834105994b0171fd6c", 631},
        {"sound/redq.mid", "9e40212a9a24bd66b713c8148f8a3798", 1238},
        {"sound/sad1.mid", "74b26e9ab0a1758b0093b80bc847e0a1", 570},
        {"sound/sad2.mid", "3e220e19f53ed0d3d21a4ec696a11694", 632},
        {"sound/sad3.mid", "294cabf4794f9223209f83fcb44ba253", 393},
        {"sound/sad4.mid", "ae9b18d02858454112fce3355180a13a", 280},
        {"sound/victory.mid", "e50a7ec0c8155b7dae713a71cfa0aadf", 4983},
        {"sound/victqndd.mid", "291d3a38b1117b8c4f223f33ec4ca6f0", 257},
        {"wingant.dat", "c1f657b3b4caea2c8348b95964a951b1", 379458},
        {"wingant.ndx", "cfcdd3e220f13ec82ba9417ce82d1452", 3268},
    };
}

} // namespace reluva::simant
