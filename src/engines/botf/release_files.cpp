// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Birth of the Federation's release files, for telling the game's own from
// a mod's in a captured copy: each file of the game as Reluva imports it
// (the install's, music.snd from the CD and its language folder's movies
// and end-of-game narration), with its first bytes' MD5 and its size as
// detection signs them. Made December 2026 from an import of the English
// release. The settings, the saved games, the crash log and the
// uninstaller's log are the player's own.

#include "engines/botf/content.h"

namespace reluva::botf {

std::vector<FileSignature> officialFiles(std::string_view gameId) {
    if (gameId != "botf")
        return {};
    return {
        {"alt.res", "85b83104c882c4e54c2084a1779e0d6e", 12992536},
        {"colormod.exe", "a488d8755b612e1ff93bdd9b8b373571", 65110},
        {"disk.id", "6495eb2b9c02646083f0bb9e07793306", 30},
        {"dxreg.dll", "50a10c8911e7dd004d6cb989a681178a", 66857},
        {"english.snd", "806bf768303d60745c792fae58ec506f", 39509316},
        {"english/c.avi", "494022fb46bfcc7d701823ff8ec0e18b", 11605588},
        {"english/ceogalli.wav", "f3c18bdc8fcd854c811b95d4d0ba7d18", 1044540},
        {"english/ceoganni.wav", "ff840502877e5d369ef2341e29c8c7c2", 901180},
        {"english/ceogdomi.wav", "03cb52e0cdf979c6801bbc3e700ca2e2", 920636},
        {"english/ceogloss.wav", "980d662281386ac4646fec67c8c72e30", 687164},
        {"english/f.avi", "31ee96c31b0d2ebbcf5749d77f8e42dc", 11847650},
        {"english/feogalli.wav", "35e4b4fc89cea0d9139752a31f683c20", 1011772},
        {"english/feoganni.wav", "c169c5b0eea55b2f99cf5d7af8ce9a0e", 811068},
        {"english/feogdomi.wav", "e597f3dc91ac692274960d244629be08", 976956},
        {"english/feogloss.wav", "0091d91165acfb131021ed940fc3b264", 567356},
        {"english/h.avi", "0ec959881da7f9184ceb29051b0c8133", 11904198},
        {"english/heogalli.wav", "65f48fb4191e6c577185770b1ca8fc42", 832572},
        {"english/heoganni.wav", "4a5ba292bc4be33adc0f9bab3a43720b", 826428},
        {"english/heogdomi.wav", "ff5fa0a03444b3104194e7dba8058080", 781372},
        {"english/heogloss.wav", "5f9f1dd4ac8ba2ccd1b6ab584ac9f688", 631868},
        {"english/k.avi", "8a9497d99eb839a53f4a062e94ec9a10", 11942342},
        {"english/keogalli.wav", "8ecde3247a949b7555c3c7a47fad532f", 1110076},
        {"english/keoganni.wav", "0520616b64331836227279a3de00fe0f", 1154108},
        {"english/keogdomi.wav", "b55d23068bb59257653f340d671721ae", 1176636},
        {"english/keogloss.wav", "399744be753461017a1c0fd820b7ae91", 673852},
        {"english/open.avi", "5f312b8b32b4e6ff5b1371874a406606", 26892490},
        {"english/r.avi", "94610558f461ca1647f424c11f150db8", 11768394},
        {"english/reogalli.wav", "8110f7fe60b7f94d1858d2b1c27d4706", 1015868},
        {"english/reoganni.wav", "4bad0d8eda42f465e525532e58b9d0b0", 959548},
        {"english/reogdomi.wav", "d404852768fd937bf757600019444efd", 1024060},
        {"english/reogloss.wav", "9d3010400032dbbdde49efc824e5feb6", 649276},
        {"gen.mpr", "639a866a7c2baff4d1e4e2238f379591", 10240},
        {"hsbr.exe", "5169221f78fc5e03c9834124e06034af", 2100736},
        {"intro.wav", "302b0b5f8509d2ce941cbe936f623596", 6632064},
        {"mpr555.dll", "997197798dea81da104d038975fb771a", 123392},
        {"mpr555m.dll", "8f8b2e4e972398ed0258c7ed077a5a51", 115200},
        {"mpr555p.dll", "fcfe9a4f611a39d8367418439bb8782c", 121344},
        {"mpr555pm.dll", "8ea7334dc5bd87e9eba97e33aa9499b6", 113664},
        {"mpr565.dll", "d7d475aa9a6788366e0c39c640ebcc38", 123392},
        {"mpr565m.dll", "6aa1359a08a8304c52fb96b39380b1ce", 115200},
        {"mpr565p.dll", "26062fc541a7bacb6760fbefc303b381", 121344},
        {"mpr565pm.dll", "918255a4c53917d186915f38aee40078", 113664},
        {"mpr97.dll", "f48e8de065c94d57923d6c586e9fc2dc", 20480},
        {"mprtest.exe", "3929e8b34c93f064acdb674b80cf6c61", 72719},
        {"mpsinfo.exe", "7dc3c3f81c5094b9bd7e60bdb936d723", 50176},
        {"mpsinfo.txt", "d41d8cd98f00b204e9800998ecf8427e", 0},
        {"msdaemon.dll", "603b8b6570bf90c72ebee543c1a89ffd", 764},
        {"msnzone.url", "af4d3e1346986a1cc5c656fdc4a79b26", 87},
        {"mss16.dll", "2a9bdde504965bbfa5e769e38f9fe0d3", 112128},
        {"mss32.dll", "28089b1ba92b5140b64a5573864d7645", 159744},
        {"mssb16.tsk", "5a5a92b77228175875fd12515eb8d09e", 4640},
        {"msvcrt.dll", "d83aa121497153fbf1c502b04336dcde", 271632},
        {"music.snd", "8c6b02cc653054fdcab78db463e5f06a", 75449840},
        {"readme.doc", "aa36d717105e08f20a1c40ad84a227bf", 987136},
        {"sfx.snd", "ee602d2849a2731c789101ec5ea2e238", 7747778},
        {"stbof.res", "2e888c1eaefa901da9e2dbd6229798a5", 79901501},
        {"trek.exe", "a6e91db92cf3e0d6eac8e3ef666fa9b7", 237547},
        {"trek.icd", "c59c1835fc11b571482b7d330c068f9d", 1771520},
        {"tutor1.pdf", "0e7191cbc2843119a9e83d2f4f7c1ee5", 1071667},
    };
}

std::vector<std::string> secretFiles(std::string_view gameId) {
    if (gameId != "botf")
        return {};
    std::vector<std::string> out = {"Stbof.ini", "Uninst.isu", "Crash.log", "auto.sav", "last.sav"};
    for (int i = 0; i < 12; ++i)
        out.push_back("game" + std::to_string(i) + ".sav");
    return out;
}

} // namespace reluva::botf
