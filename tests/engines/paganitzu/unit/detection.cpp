// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu's unit tests: recognising the parts and checking their files.

#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/formats/files.h"
#include "engines/registry.h"

#include "tests/engines/paganitzu/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>
#include <set>

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("paganitzu");
    CHECK(engine != nullptr);
}

// A folder with none of a release's files isn't recognised.
void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("paganitzu");
    CHECK(engine && engine->detect(tmp).empty());
}

// Every file of every release has a name of its part's, a hash and a size, and no two releases are alike.
void testTable() {
    std::set<std::string> descriptions;
    std::set<std::string> programs;
    for (const paganitzu::Release &release : paganitzu::releases()) {
        const GameVariant &variant = release.variant;
        const paganitzu::Part *part = paganitzu::findPart(variant.gameId);
        CHECK(part != nullptr);
        if (!part)
            continue;
        CHECK(descriptions.insert(variant.description).second);
        std::set<std::string> names;
        for (const FileSignature &file : variant.files) {
            CHECK(file.name.starts_with(std::string(part->prefix) + ".0") && names.insert(file.name).second);
            CHECK(file.md5.size() == 32 && file.size > 0);
        }
        for (const char *telling : {".001", ".002", ".007"})
            CHECK(names.count(part->prefix + std::string(telling)) == 1);
        const auto program = std::find_if(variant.files.begin(), variant.files.end(),
                                          [](const FileSignature &file) { return file.name.ends_with(".002"); });
        CHECK(program != variant.files.end() && programs.insert(program->md5).second);
    }
}

// Every file of a release is one whose format is known.
void testContents() {
    using paganitzu::Content;
    using paganitzu::contentOf;
    for (const paganitzu::Release &release : paganitzu::releases())
        for (const FileSignature &file : release.variant.files)
            CHECK(contentOf(paganitzu::findPart(release.variant.gameId)->number,
                            std::filesystem::path(file.name).extension().string())
                      .has_value());
    CHECK(contentOf(1, ".001") == Content::kProgram && contentOf(1, ".016") == Content::kEgaPictures);
    CHECK(contentOf(2, ".009") == Content::kEgaPictures && contentOf(3, ".018") == Content::kProgram);
    for (const char *other : {".000", ".017", ".exe", ".01", "", "0012", ".999"})
        CHECK(!contentOf(1, other));
    CHECK(!contentOf(0, ".001") && !contentOf(4, ".001"));
}

// Another release's files are the part still, and said to be unknown; in capitals, as DOS names them, too.
void testUnknownRelease(const std::filesystem::path &tmp) {
    std::ofstream(tmp / "PAGA2.002") << "not the game's";
    CHECK(findEngine("paganitzu")->detect(tmp).empty());
    std::ofstream(tmp / "PAGA2.007") << "not the game's";
    const std::vector<DetectedGame> found = findEngine("paganitzu")->detect(tmp);
    CHECK(found.size() == 1);
    CHECK(!found.empty() && found[0].gameId == "paganitzu2" && found[0].platform == "dos" &&
          found[0].description.find("unknown release") != std::string::npos);
    CHECK(findEngine("paganitzu")->titleInfo("paganitzu2", tmp).version.empty());
}

// The parts' files have names of their own, so one folder can hold all three.
void testSharedFolder(const std::filesystem::path &tmp) {
    for (const char *id : {"paganitzu3", "paganitzu1", "paganitzu2"})
        test::makePaganitzu(tmp, id);
    const std::vector<DetectedGame> found = findEngine("paganitzu")->detect(tmp);
    CHECK(found.size() == 3);
    for (size_t i = 0; i < found.size(); i++)
        CHECK(found[i].gameId == "paganitzu" + std::to_string(i + 1));
}

// An unknown release's files, each part's own, must be there and read.
void testVerify(const std::filesystem::path &tmp) {
    for (const auto &[id, last] :
         {std::pair{"paganitzu1", std::string("paga1.016")}, std::pair{"paganitzu2", std::string("paga2.021")},
          std::pair{"paganitzu3", std::string("paga3.018")}}) {
        const std::filesystem::path dir = tmp / id;
        test::makePaganitzu(dir, id);
        test::checkVerifyGameFiles("paganitzu", id, dir, last, last.substr(0, 5) + ".007", last.substr(0, 5) + ".005");
        const Error err = findEngine("paganitzu")->verifyGameFiles(id, dir);
        CHECK(err.message.find(last + " is missing") != std::string::npos);
        CHECK(err.message.find(".003") == std::string::npos);
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("paganitzu.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
               {"table", [](const std::filesystem::path &) { testTable(); }},
               {"contents", [](const std::filesystem::path &) { testContents(); }},
               {"unknown release", [](const std::filesystem::path &tmp) { testUnknownRelease(tmp); }},
               {"shared folder", [](const std::filesystem::path &tmp) { testSharedFolder(tmp); }},
               {"verify", [](const std::filesystem::path &tmp) { testVerify(tmp); }},
           });
