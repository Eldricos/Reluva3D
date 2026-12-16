// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The games' release files, for telling a game's own from a mod's in a
// captured install: the files an install of each US release holds (not
// the uninstaller's record or the shortcuts, which each machine's
// set-up makes), and its CDs' GAMEDATA as an install places it
// (resource/, episode/, controls/, the program at the top). Made with
// `reluva --hash`'s signatures from an install and the CDs, December
// 2026. The CDs' markers (resource/jk_.cd) are left out: an install
// never has one there. Jedi Knight's program is detection's, as that
// install and CD 1 lacked it.

#include "engines/sith/games.h"

#include "common/fs.h"

#include <algorithm>

namespace reluva::sith {

namespace {

std::vector<FileSignature> jkFiles() {
    return {
        {"controls/ch f-16 combat stick.ctl", "4ffb439f5a85ae421e61013f38e1425a", 1535},
        {"controls/ch flightstick pro optimized with keyboard.ctl", "f45cc99e9a78a2a0f9199521f74314ce", 1488},
        {"controls/ch flightstick pro.ctl", "5e4cbf4ba6b5edb4bfc057dee7a55a81", 1503},
        {"controls/fp gaming assassin 3d with joystick.ctl", "541f09aa7a38cf337fd843425952d9eb", 1564},
        {"controls/gravis gamepad pro.ctl", "70a3f87bedd2e336c648d011aab7d3e1", 1453},
        {"controls/logitech cyberman 2.ctl", "e5c96f4d1c5d22a88e383aa873aa98e0", 1560},
        {"controls/logitech wingman warrior.ctl", "7a3329eeba26ef12d1a86fe1dc77e3a3", 1540},
        {"controls/ms sidewinder 3d pro.ctl", "94aaea9339ef07392f39a2d1dd21e233", 1540},
        {"controls/ms sidewinder game pad.ctl", "ec86cb9e51998fd6f652b5d6932bfe8b", 1453},
        {"controls/ms sidewinder precision pro or ff.ctl", "05496dc92bf2a7d77c52c3807f7a9f5c", 1540},
        {"controls/spacetec spaceorb 360.ctl", "ffe1f4a38419b6805409c5a6b6e29f85", 1543},
        {"controls/thrustmaster fcs optimized with keyboard.ctl", "72a3a670154f814322b6b88749d3e8c8", 1488},
        {"controls/thrustmaster fcs.ctl", "71fadfe28a83cf2ba8ecf8ad1a417c84", 1485},
        {"episode/jk1.gob", "6dea81c8e0dad25194d5008539e4eb34", 34861164},
        {"episode/jk1ctf.gob", "c2d261e0fb240330ac4d97fae5a78c91", 5964087},
        {"episode/jk1mp.gob", "d020772b45ff30af2722f75c7eb1cef2", 3337481},
        {"jedi.doc", "69c162ebc93bc00f4b4635c9f80c9d40", 214528},
        {"jedi.exe", "e3ac0696ae2bc0306002f89d2a05d97c", 309760},
        {"jedi.txt", "0afa756dfade7dd58f963bfde23c82ad", 1736},
        {"readme.txt", "d48bd338f7aaa1941ff535d124aea6b0", 31319},
        {"register.exe", "76853f038d7d05132529e90d76dcdda7", 16896},
        {"resource/res1hi.gob", "48d9f18bf856c8b93ebfac5ebedf7df0", 58703359},
        {"resource/res1low.gob", "0c5b7caa8ae55247a3ae199c7b75b02d", 31931461},
        {"resource/res2.gob", "d3c4718f2e013021e2b80c94fb6641a9", 56069075},
        {"resource/video/01-02a.smk", "5d7b5b229140776d9da8be474528b496", 51556616},
        {"resource/video/03-04a.smk", "02ecc1ac735fb9c978f69fbde1a9af26", 47729456},
        {"resource/video/06a.smk", "5d135b1d9763f01eacbdfa926a56e4a6", 18718516},
        {"resource/video/08-10a.smk", "b1ae53e0b94e48a691521978649734ed", 55994316},
        {"resource/video/12a.smk", "48d363496a275b0c7a97bdac978a4378", 24679708},
        {"resource/video/16a.smk", "e23a284a09ec6bb7f5d052f4de30ad10", 12861144},
        {"resource/video/18-19a.smk", "cd550b595bfd42474c4a252e332a4e6c", 30259912},
        {"resource/video/21a.smk", "52d0790636f5e508889719358fae28ac", 10341400},
        {"resource/video/23a.smk", "b15304889d7b5721bd5cfc086577aadd", 7292120},
        {"resource/video/25a.smk", "e5c59e981682875315c6af75184d1703", 3422272},
        {"resource/video/27a.smk", "060d91b54c551a57ed4aafe21631b7ce", 6329724},
        {"resource/video/33-34a.smk", "11fb5b148cb9641317aebdb55a2b4cd2", 57406636},
        {"resource/video/36a.smk", "c19e687e9c81116238dddb302cceea42", 6574636},
        {"resource/video/38a.smk", "eabd9c3b872a558bad9290c1bba42f24", 20863376},
        {"resource/video/39a.smk", "114ee49c62e8b694ac33f544e368def2", 9040092},
        {"resource/video/41-42a.smk", "caedb83c950df090914df76dee0a6b0c", 38412692},
        {"resource/video/41da.smk", "239f6fa442c46d0112859014584a4704", 1333128},
        {"resource/video/41dsa.smk", "fdf181e42ccd896d916884c8ada6f65c", 5660136},
        {"resource/video/44a.smk", "4cdcc91ac7e6fad134554cd6b7b5ad1e", 18742876},
        {"resource/video/46a.smk", "9c7868d0725a9a8672e582296f03faca", 4525116},
        {"resource/video/48a.smk", "ff6b0401e183102d446202e64e22fb9e", 5671632},
        {"resource/video/50a.smk", "3854781f27c440bba19adb79b15e4fe8", 7643172},
        {"resource/video/52-53a.smk", "57602276e9a20fbc0fe5efb0369882e4", 28729156},
        {"resource/video/54a.smk", "7706650a9018cb2d1df61e44f2a9d839", 9790120},
        {"resource/video/57a.smk", "c6edc12a9edf1e5c164d894447e6ed33", 22838244},
        {"smackw32.dll", "15dfb112c1041a2206b63168dd0283c0", 71168},
        {"website.exe", "7431b14ac6b9ac7136c8c3c2530f9dbb", 16896},
        {"zone.exe", "772bdac8053d0ed3f8135dd11613022b", 16896},
    };
}

std::vector<FileSignature> motsFiles() {
    return {
        {"controls/ch f-16 combat stick.ctm", "87825adf21b1ff9bc6ffe2c59e6279e2", 1615},
        {"controls/ch flightstick pro optimized w_keyboard.ctm", "11f4e477e21ad8fe05bf63774d9a8292", 1465},
        {"controls/ch flightstick pro.ctm", "f0cdfa933d12f34055d9b5df3036bc57", 1453},
        {"controls/chip's precision pro configuration.ctm", "b1772d685a26252318aea48a752ddb34", 1532},
        {"controls/gravis gamepad pro.ctm", "96d2fb0639596b870a3a046183087eb0", 1496},
        {"controls/logitech cyberman 2.ctm", "42b750ecd519a2c9e46f33bc96745402", 1537},
        {"controls/logitech thunderpad digital.ctm", "91be1dce8c5e1149791161619276bfe3", 1524},
        {"controls/logitech wingman extreme digital.ctm", "25cf5b50b732d8b93e781248f0351ccd", 1524},
        {"controls/logitech wingman warrior.ctm", "77be3a920d56152537d95007dd462344", 1485},
        {"controls/ms sidewinder 3d pro.ctm", "7710dfb68e2467b331a00bdc377440cf", 1517},
        {"controls/ms sidewinder gamepad.ctm", "03935a68765401cede0b3bb36bd318c1", 1524},
        {"controls/ms sidewinder precision pro or ff.ctm", "bbd0295257453f9770046e45fdf6d31f", 1658},
        {"controls/spacetec spaceorb 360.ctm", "ac2b20d70fe1ec85da292abf5640b0fb", 1520},
        {"controls/thrustmaster fcs optimized w_keyboard.ctm", "4de944a59f5136a2daad2563fc1e980d", 1465},
        {"controls/thrustmaster fcs.ctm", "91376a579b84ab7f1ac7f1514d0e631f", 1462},
        {"episode/jkm.goo", "1cc4e2488f355352b70f2102f0f1546b", 36273376},
        {"episode/jkm_kfy.goo", "ff399df16f336ce19989db10d20bd59d", 6681212},
        {"episode/jkm_mp.goo", "274976382bd29ed36f087b5e466292f9", 14810929},
        {"episode/jkm_saber.goo", "2dcdf623ebb7d5b6e0234bb0ceb1b4c2", 2482800},
        {"jkm.exe", "1ef9c284fb4fa9df3490b767061aed8b", 1759744},
        {"license.txt", "3c6f55b5312e175734b380ffc645a36b", 7930},
        {"olhook.dll", "d54d591447e9dcc7386cc1ca562d345c", 6996},
        {"readme.txt", "3c1f11159cae809966734aa6c12d7bfb", 30812},
        {"resource/jkmres.goo", "d3c788a2e4afb4a5fc124adf2481cb3a", 86091024},
        {"resource/jkmsndlo.goo", "35eb586560c97db017c1f414e417c4bd", 47200181},
        {"resource/video/cutscenes.zip", "c98461992e893771185dee503ce983c0", 1443714},
        {"resource/video/finale.san", "b491e7d462c494f6980fefb651296f69", 10516004},
        {"resource/video/jkmintro.san", "2accd6a119159c2b94ce7671c4142164", 20470412},
        {"resource/video/s1l1ecs.san", "c9f40ad0aa7997ece36f72a012028b4f", 3017962},
        {"resource/video/s1l1ocs.san", "f5f254d7dc88b0677e75bcbd7603cc31", 21343994},
        {"resource/video/s1l2ecs.san", "8f5e8b3e1c45dea40ece2725a6c66048", 5264522},
        {"resource/video/s1l2ocs.san", "ed8ec549adaa9aa2d5af74b99c67dcba", 3765086},
        {"resource/video/s1l3ecs.san", "4c3e5c401c38c713918835a8eaf8f0d1", 3531672},
        {"resource/video/s1l3ocs.san", "7858b2d0c297ed387a33f09bea3a64a0", 4613822},
        {"resource/video/s1l4ecs.san", "8c1847062f47b34f171f790fc79e1cb5", 11224472},
        {"resource/video/s2l1ecs.san", "e3c177aef8aa7e16583b6dffdf2e5531", 18211934},
        {"resource/video/s2l1ocs.san", "eb2590cc1bd6727830a362261c985c01", 13989038},
        {"resource/video/s2l2aecs.san", "48c2cca636df6f6629ef221597327879", 2015918},
        {"resource/video/s2l2ecs.san", "23fabc05d6716ae7bfb092c1a7c5b292", 6539364},
        {"resource/video/s2l2ocs.san", "b9a98471b2aca7aad3b1df8120d796d8", 2921726},
        {"resource/video/s2l4ecs.san", "9e9560c78feaaf13ee03e27b477df818", 7935820},
        {"resource/video/s4l1ecs.san", "ee53d291c81347e015a5418a58070cd4", 4463222},
        {"resource/video/s4l1ocs.san", "731992409760367c0157fb50f82c8d82", 8880026},
        {"resource/video/s4l2ecs.san", "f15b40c55a6e0779c1e60aae4b61bb7f", 3428618},
        {"resource/video/s4l2ocs.san", "4c0d70fb6b75d4936418272871fb8ba1", 4486190},
        {"resource/video/s4l3ecs.san", "d65a55dc7b30e4d117758b8cc029f3f8", 2959730},
        {"resource/video/s4l3ocs.san", "1ae0d86055898b1b31343ea1398ededb", 2726502},
        {"resource/video/s5l2ocs.san", "8b40bf5903fac8974ec1cf69a48b54a4", 10009760},
        {"resource/video/s5l3ecs.san", "9886efd3bd6e84b4a1672c3d0934d984", 12433220},
        {"resource/video/unsupported.zip", "e49a16390e0838e7d4b88baf960d9318", 585086},
        {"sith.doc", "4eb704a359570c8f6680a57e36a69b15", 281504},
        {"sith.exe", "c84a783faa75b312287bf197c401d115", 343552},
        {"sith.txt", "8a9a888537a6a4fa39be77c4945fad4f", 1737},
        {"website.exe", "7431b14ac6b9ac7136c8c3c2530f9dbb", 16896},
        {"zone.exe", "772bdac8053d0ed3f8135dd11613022b", 16896},
    };
}

} // namespace

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    std::vector<FileSignature> out = gameId == "jk"     ? jkFiles()
                                     : gameId == "mots" ? motsFiles()
                                                        : std::vector<FileSignature>{};
    // Detection's signatures too, where the lists lack a name.
    for (const GameVariant &variant : detectionTable())
        for (const FileSignature &known : variant.files)
            if (variant.gameId == gameId && std::none_of(out.begin(), out.end(), [&](const FileSignature &f) {
                    return f.name == fs::toLower(known.name);
                }))
                out.push_back({fs::toLower(known.name), known.md5, known.size});
    return out;
}

} // namespace reluva::sith
