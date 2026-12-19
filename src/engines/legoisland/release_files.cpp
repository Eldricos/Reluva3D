// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Island's release files, for telling the game's own from a mod's in
// a captured copy: each file of an import, the CD's DATA/DISK and LEGO
// folders' as the installer and the import name them, and those the
// installer adds from the CD's MSREG and SETUP folders, with its first
// bytes' MD5 and its size as detection signs them. Made December 2026
// from the English 1.0 CD, an install from it and an import of both:
// each install's and import's file is the CD's, byte for byte.

#include "engines/legoisland/content.h"

namespace reluva::legoisland {

namespace {

// An import's: the install's and the CD's scripts.
std::vector<FileSignature> importFiles() {
    return {
        {"config.exe", "9091c9c252b49a9b897a7716757ab191", 95744},
        {"isle.exe", "3f55861b36a2db58dc77e654a1e30858", 86528},
        {"lego/data/act1inf.dta", "ae536cbe87d07c07dff43820eb20fc57", 65393},
        {"lego/data/act2inf.dta", "56bec3c632c27709c613b2a1143fd58f", 10080},
        {"lego/data/act3inf.dta", "6123004e4ab9876c6e50e84069f4160b", 1732},
        {"lego/data/blddinf.dta", "727b1acdcbd5d61ea61d72433aed94c5", 562},
        {"lego/data/bldhinf.dta", "d5682f8817cac63c976672a089fd2466", 622},
        {"lego/data/bldjinf.dta", "0822e81a863c952efc00f79ff12879ca", 639},
        {"lego/data/bldrinf.dta", "cbef367920817f1f45e9071dcf8b819b", 562},
        {"lego/data/gmaininf.dta", "4082077d8a4fac7f3d30c99dc5bb6a78", 3354},
        {"lego/data/hospinf.dta", "cffdcbc056c5024d8490233b2045b440", 2630},
        {"lego/data/icubeinf.dta", "2b3807be76dc4d6d35967a9e6cc3dde0", 89},
        {"lego/data/ielevinf.dta", "2979b8a4f4c88daa1bd9942d7b41a29f", 6},
        {"lego/data/iisleinf.dta", "2979b8a4f4c88daa1bd9942d7b41a29f", 6},
        {"lego/data/imaininf.dta", "69d2a6e22e4bf648ceae816867680cc9", 4518},
        {"lego/data/ireginf.dta", "eb2ffd54d051d425cddef38fb75c3634", 650},
        {"lego/data/obstinf.dta", "55f1d40ea317ee1395bf24615a7a3d02", 8315},
        {"lego/data/pmaininf.dta", "5243dd21c5122c8e1f4a2bb544c05b21", 623},
        {"lego/data/raccinf.dta", "f57c5963ded369207c62b0a23d3e21ea", 7501},
        {"lego/data/racjinf.dta", "8b11454ec7169fddd4525ade4459b6b8", 478},
        {"lego/data/testinf.dta", "8b11454ec7169fddd4525ade4459b6b8", 478},
        {"lego/data/world.wdb", "a2de77ebfa5164ec949f19cd5c7bb58c", 9944860},
        {"lego/scripts/act2/act2main.si", "20901df128c2d50394a630c87f519890", 45416448},
        {"lego/scripts/act3/act3.si", "a0ee8decec7ed2282e41ee21ecda930f", 16646144},
        {"lego/scripts/build/copter.si", "1008a4041da79e1bbadef89429f22a4f", 3866624},
        {"lego/scripts/build/dunecar.si", "5322863c66dc14d2b685e1e4c0411d47", 3145728},
        {"lego/scripts/build/jetski.si", "8350693bdc13b9e834499b9f062c587b", 4456448},
        {"lego/scripts/build/racecar.si", "2d1843cdf731446e72c50886e606a504", 4128768},
        {"lego/scripts/credits.si", "0066a4c6564cced348c5876d79b6e887", 26935296},
        {"lego/scripts/garage/garage.si", "71ec462052887bdbff8e03e1cd338abb", 5963776},
        {"lego/scripts/hospital/hospital.si", "9a9d56d7607824176aa558dbb4ab1a53", 4784128},
        {"lego/scripts/infocntr/elevbott.si", "8485ede8c9b4cf1773581be115de7def", 458752},
        {"lego/scripts/infocntr/histbook.si", "e1d9c485beff875951032e78c1492994", 393216},
        {"lego/scripts/infocntr/infodoor.si", "806d7e87e02914fc62ba960051a6639b", 1703936},
        {"lego/scripts/infocntr/infomain.si", "1192ff5c677ce543179c126ff9703d1d", 58130432},
        {"lego/scripts/infocntr/infoscor.si", "ef371f2fee3da7a70de433817a1af1e1", 16515072},
        {"lego/scripts/infocntr/regbook.si", "37141391d2a549e06c1f4fdd9f3a5b45", 4259840},
        {"lego/scripts/intro.si", "53171853b06936e21bf50a5c2b70748c", 60882944},
        {"lego/scripts/isle/isle.si", "8e49cb1f47b2978aeac06a1b8a86d35c", 157155328},
        {"lego/scripts/isle/jukebox.si", "76238759e524090790b5a068f7f8300b", 96600064},
        {"lego/scripts/isle/jukeboxw.si", "d4c4354618e370b9e4d60522feef9d6b", 983040},
        {"lego/scripts/nocd.si", "7806343c4412dcd4ad9902b93b46f66e", 393216},
        {"lego/scripts/police/police.si", "34a26bd4f6d7f9f439c5b04631c98bf3", 917504},
        {"lego/scripts/race/carrace.si", "d2ad6991e827079257b7f635864225e0", 10878976},
        {"lego/scripts/race/carracer.si", "db82d0f1d871ae47b513a3f3933dc1f6", 131072},
        {"lego/scripts/race/jetrace.si", "cbc24260aeb5057c0f71ecfe22c4e3d0", 7274496},
        {"lego/scripts/race/jetracer.si", "0b387e39fde870da808b0b60b403eeb0", 65536},
        {"lego/scripts/sndanim.si", "beb809c4be5ae5c6e8aad08f237edd5f", 360448},
        {"lego1.dll", "b7ca2f80366a427797cc3f820c48a0f1", 1134080},
        {"legoisle.exe", "9091c9c252b49a9b897a7716757ab191", 95744},
        {"mfc42.dll", "e2ad07f0f899c998fff18c5ba2f85d89", 1011472},
        {"msvcrt.dll", "620546c7b615e7562af2a6280a2d551c", 266240},
    };
}

// The installer's, beside the game's in an install (MSRUN.EXE is the CD's
// MSREG/MSRUN32.EXE).
std::vector<FileSignature> installerFiles() {
    return {
        {"msreg.ini", "0ea81e1d1b6de61383e1cf1a4e549e1b", 374},
        {"msreg32.dll", "c8777afe712ac015c550227cafc1f98d", 29184},
        {"msrun.exe", "0fc5e10cb0ea3c1d623ac86e4d21b3e6", 25088},
        {"readme.hlp", "1c5390abd252c1d81b51104a89fcb7a5", 110011},
        {"uninst.exe", "8a5a1569fd05e2198a030c3579db3106", 108032},
        {"uninst.ini", "d3035da9ecd527b29f277cd7dce3bc8b", 4083},
    };
}

} // namespace

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    if (gameId != kGameId)
        return {};
    std::vector<FileSignature> files = importFiles();
    for (FileSignature &file : installerFiles())
        files.push_back(std::move(file));
    return files;
}

std::vector<std::string> secretFiles(std::string_view gameId) {
    if (gameId != kGameId)
        return {};
    // Written on the player's machine: the installer's log of its paths,
    // and the game's players and their history.
    return {"install.log", "players.gsi", "history.gsi"};
}

} // namespace reluva::legoisland
