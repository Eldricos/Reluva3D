// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid as a whole, without the game's files: a small install made
// up here is found, checked, unpacked and started. What happens goes in a
// record (tests/support/record.h), compared with
// tests/engines/noid/data/engine-record.txt.
//
//   reluva-tests noid.engine [--update]

#include "common/headless_system.h"
#include "engines/noid/formats/packed.h"
#include "engines/registry.h"
#include "tests/engines/noid/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("noid");
    if (!engine)
        return test::fail("noid isn't registered");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(dir).size()));
    test::makeNoid(dir);
    const auto found = engine->detect(dir);
    rec.add("detect.games", static_cast<int64_t>(found.size()));
    rec.add("detect.release", found.empty() ? "" : found[0].description);
    rec.add("verify.whole", static_cast<int64_t>(!engine->verifyGameFiles("noid", dir)));

    std::vector<uint8_t> bytes;
    std::vector<uint8_t> man;
    CHECK(readFile(dir / "man.xxz", bytes) && !noid::unpack(bytes, man));
    rec.add("unpack.man", test::Hash().bytes(man).hex());
    std::vector<std::vector<uint8_t>> parts;
    CHECK(readFile(dir / "MDIDF.BIN", bytes) && !noid::unpackBank(bytes, parts));
    test::Hash music;
    for (const auto &part : parts)
        music.bytes(part);
    rec.add("unpack.music.parts", static_cast<int64_t>(parts.size()));
    rec.add("unpack.music", music.hex());

    GameTarget target;
    target.gameId = "noid";
    target.path = dir;
    target.savePath = tmp / "saves";
    HeadlessSystem system;
    rec.add("run", engine->create(system, target)->run().message);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/noid/data/engine-record.txt", "noid.engine",
              "tests/engines/noid/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("noid.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
