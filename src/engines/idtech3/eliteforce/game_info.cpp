// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/eliteforce/game_info.h"

#include "engines/idtech3/cvars.h"
#include "engines/idtech3/eliteforce/ref_entity.h"

namespace reluva::idtech3::eliteforce {

GameInfo gameInfo() {
    GameInfo g;
    g.gameId = "stvef";
    g.name = "Star Trek: Voyager - Elite Force";
    g.baseDir = "baseEF";
    g.installFolders = {"SETUP"}; // the English CD's SETUP/BaseEF
    g.demoExtensions = {".efdemo", ".dm_24"};
    g.code = GameCode::kEliteForce;
    g.multiplayerName = "Holomatch";
    // As stvoyHM.exe 1.2 draws it (0x408866), and 1.0's; 1.1's isn't
    // known, taken to be 1.2's. Single player's as 1.2's stvoy.exe and
    // the Expansion's draw them (0x405141); 1.0's can't be read from its
    // copy-protected program, so it keeps Reluva's own console.
    g.consoleVersion = "ST:V HM v1.20";
    g.patchConsoleVersions = {{"1.0", "ST:V HM v0.28"}};
    g.spPatchConsoleVersions = {{"1.1", "ST:V EF v1.10"}};
    g.spExpansionConsoleVersion = "ST:V EF v1.20";
    g.refEntity = kRefEntityLayout;
    g.spRefEntity = kSpRefEntityLayout;
    // The command's button bits: attack 1 (Quake III's) and alt attack 32
    // (Elite Force's own), found with reluva-tool idtech3 game-run -buttons: holding
    // either changes the same player state words (weapon time, ammunition,
    // events). See docs/engines/idtech3/games/stvef/systems/syscalls.md.
    g.buttonAttack = 1;
    g.buttonAltAttack = 32;
    g.playerModel = "munro";
    g.spPlayerName = "Munro";
    g.spGameDll = "efgamex86.dll";
    g.spUiDll = "efuix86.dll";
    g.firstMap = "borg1";
    g.multiplayerMapPrefixes = {"hm_", "ctf_"}; // Holomatch's
    g.malePlayer = {"munro/default", "hazard/default", "hazard/default"};
    g.femalePlayer = {"alexandria/default", "hazardfemale/default", "hazardfemale/default"};
    g.cinematicExtension = ".bik";
    g.serverCvars = {
        {"sv_hostname", "Reluva", CvarStore::kServerInfo | CvarStore::kArchive},
        {"sv_maxclients", "8", CvarStore::kServerInfo | CvarStore::kLatch | CvarStore::kArchive},
    };
    return g;
}

std::vector<std::string> masterServers() {
    return {"master.stef1.ravensoft.com", "efmaster.tjps.eu", "master.stvef.org", "master.stef1.daggolin.de"};
}

} // namespace reluva::idtech3::eliteforce
