// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: .cat archives and string tables, and Verify Game Files.
//
//   reluva-tests newworlds.unit.archives

#include "engines/newworlds/game/ai_sides.h"
#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/game/briefing.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/field_work.h"
#include "engines/newworlds/game/fog.h"
#include "engines/newworlds/game/repairs.h"
#include "engines/newworlds/game/research.h"
#include "engines/newworlds/game/script_effects.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/ui/front_end.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/campaign.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/game/placement.h"
#include "engines/newworlds/game/model_pose.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/render/rasterizer.h"
#include "engines/newworlds/render/star_system.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/game/world.h"
#include "engines/registry.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

void testNormalizeName() {
    CHECK(CatArchive::normalizeName("c:\\prjs\\game\\stc\\bin\\rsc\\dat\\pc_win32\\geo\\rom\\rb_mid.geo") ==
          "geo/rom/rb_mid.geo");
    CHECK(CatArchive::normalizeName("c:\\prjs\\STNWSFX\\alert003.wav") == "stnwsfx/alert003.wav");
    CHECK(CatArchive::normalizeName("") == "");
}

void testRead(const std::filesystem::path &tmp) {
    Builder b;
    b.add(sampleItems());
    CatArchive cat;
    Error err = cat.open(writeArchive(tmp, b.build()));
    CHECK(!err);
    if (err) {
        std::fprintf(stderr, "  %s\n", err.message.c_str());
        return;
    }

    const auto &e = cat.entries();
    CHECK(e.size() == 8);
    CHECK(e[0].name == "str/eng/miss/rom01.stb" && e[0].tag == cattag::kStrings && e[0].parent == -1);
    CHECK(e[0].modified == 966294866);
    CHECK(e[1].container && e[1].parent == -1);
    CHECK(e[2].name == "lbp/txr/rom/rb_muzzl.mmb" && e[2].parent == 1);
    CHECK(e[3].parent == 1);
    CHECK(e[4].container && e[5].container && e[5].parent == 4);
    CHECK(e[6].name == "gui/font.fif" && e[6].parent == 5);
    CHECK(e[7].name == "stnwsfx/alert003.wav" && e[7].parent == -1);

    const CatEntry *wav = cat.find("STNWSFX\\Alert003.WAV");
    CHECK(wav == &e[7]);
    std::vector<uint8_t> data;
    CHECK(wav && !cat.read(*wav, data));
    CHECK(std::string(data.begin(), data.end()) == "RIFF....");
    const CatEntry *mp0 = cat.find("lbp/txr/rom/rb_muzzl.mp0");
    CHECK(mp0 && !cat.read(*mp0, data) && std::string(data.begin(), data.end()) == "pixels");
    CHECK(cat.find("missing.stb") == nullptr);
}

void testRejectsCorruption(const std::filesystem::path &tmp) {
    Builder b;
    b.add(sampleItems());
    const std::vector<uint8_t> good = b.build();
    CatArchive cat;

    std::vector<uint8_t> bad = good;
    bad[0] = 2; // wrong root tag
    CHECK(cat.open(writeArchive(tmp, bad)));

    bad = good;
    bad.push_back(0); // root size no longer matches the file
    CHECK(cat.open(writeArchive(tmp, bad)));

    bad = good;
    bad[0x10] += 1; // first entry's offset off by one: breaks the chunk chain
    CHECK(cat.open(writeArchive(tmp, bad)));

    CHECK(!cat.open(writeArchive(tmp, good)));
}

void testStringTable() {
    const std::vector<std::pair<uint32_t, std::u16string>> strings = {
        {1, u" 'Et Tu?'"},
        {23, u"Stardate 8988.4.  The type 6 world Sakuntula has significant deposits of dilithium."},
        {22, u"~STELLAR CARTOGRAPHY~"},
        {5, u""},
    };
    StringTable t;
    CHECK(!t.parse(stringTableBytes(strings, 4)));
    CHECK(t.strings().size() == 4);
    CHECK(t.find(1) && *t.find(1) == " 'Et Tu?'");
    CHECK(t.find(22) && *t.find(22) == "~STELLAR CARTOGRAPHY~");
    CHECK(t.find(5) && t.find(5)->empty());
    CHECK(t.find(99) == nullptr);

    CHECK(t.parse(stringTableBytes(strings, 5))); // count too high
    CHECK(t.parse(stringTableBytes(strings, 3))); // bytes left over
    auto cut = stringTableBytes(strings, 4);
    cut.pop_back();
    CHECK(t.parse(cut)); // last string unterminated
}

// Verify Game Files checks the release's files and every .cat. An install
// that isn't the release's (glblgame.cat's hash) is checked for the files
// alone: each problem is named, and a whole .cat isn't. (The engine test
// has the whole made-up install.)
void testVerify(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("newworlds");
    if (!engine)
        return test::fail("newworlds isn't registered");
    Builder b;
    b.add(sampleItems());
    const auto cat = b.build();
    std::filesystem::copy_file(writeArchive(tmp / "cat", cat), tmp / "glblgame.cat");
    std::filesystem::copy_file(writeArchive(tmp / "cat", cat), tmp / "missions.cat");
    std::ofstream(tmp / "sounds.cat", std::ios::binary) << "Not what the game wrote here.";
    const Error err = engine->verifyGameFiles("newworlds", tmp);
    CHECK(err);
    CHECK(err.message.find("STNW.exe is missing") != std::string::npos);
    CHECK(err.message.find("glblgame.cat") == std::string::npos);
    CHECK(err.message.find("fedactor.cat is missing") != std::string::npos);
    CHECK(err.message.find("level.dat is missing") != std::string::npos);
    CHECK(err.message.find("sounds.cat: ") != std::string::npos);
    CHECK(err.message.find("missions.cat") == std::string::npos);
}

} // namespace

static const reluva::test::Suite
    kSuite("newworlds.unit.archives",
           {
               {"normalize name", [](const std::filesystem::path &) { testNormalizeName(); }},
               {"read", [](const std::filesystem::path &tmp) { testRead(tmp); }},
               {"rejects corruption", [](const std::filesystem::path &tmp) { testRejectsCorruption(tmp); }},
               {"string table", [](const std::filesystem::path &) { testStringTable(); }},
               {"verify game files", testVerify},
           });
