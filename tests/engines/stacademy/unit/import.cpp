// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Starfleet Academy's unit tests: importing it from copies of its CDs,
// their images, and an install.
//
//   reluva-tests stacademy.unit.import

#include "tests/engines/stacademy/fixtures.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <iterator>

using namespace reluva;
namespace made = reluva::stacademy::test;

namespace {

namespace stdfs = std::filesystem;

std::string contents(const stdfs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void writeImage(const stdfs::path &file, int disc) {
    std::vector<test::IsoEntry> entries;
    for (const auto &[name, content] : made::discFiles(disc))
        entries.push_back({name, {content.begin(), content.end()}});
    const std::vector<uint8_t> image = test::makeIsoImage(entries, "SFACD_" + std::to_string(disc));
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(image.data()), std::streamsize(image.size()));
}

// `plan` done into `out` gives the whole game, each CD's voices its own,
// and nothing of the installer's.
void checkImported(const ImportPlan &plan, const stdfs::path &out) {
    CHECK(plan.incomplete.empty());
    CHECK(!runImport(plan, out, nullptr));
    CHECK(stacademy::detectGame("stacademy", out).size() == 1);
    CHECK(stacademy::missingParts(out).empty());
    CHECK(!stacademy::verifyGameFiles(out));
    CHECK(contents(out / "sfa.exe") == "program");
    CHECK(contents(out / "sfad3d.exe") == "Direct3D program");
    CHECK(contents(out / "readme.txt") == "readme");
    CHECK(contents(out / "movies" / "grs" / "ONE.MVE") == made::kFilm);
    CHECK(contents(out / "cd5" / "SOUNDS" / "M29" / "ONE.ACM") == "voice on 5");
    for (const ImportPlan::File &f : plan.files)
        CHECK(f.to.find("SETUP") == std::string::npos && f.to.find("ereg") == std::string::npos);
}

// The five CDs' images side by side, one of them picked.
void testImages(const stdfs::path &tmp) {
    for (int disc = 1; disc <= stacademy::kDiscCount; ++disc)
        writeImage(tmp / "images" / ("disc" + std::to_string(disc) + ".iso"), disc);
    const auto plans = stacademy::planImport("stacademy", tmp / "images" / "disc3.iso");
    CHECK(plans.size() == 1);
    if (!plans.empty())
        checkImported(plans[0], tmp / "out");
}

// A copy of each CD in a folder of its own, added one at a time, the
// game's own files not first.
void testOneByOne(const stdfs::path &tmp) {
    for (int disc = 1; disc <= stacademy::kDiscCount; ++disc)
        made::write(tmp / std::to_string(disc) / "copy", made::discFiles(disc));
    auto plans = stacademy::planImport("stacademy", tmp / "2" / "copy");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.incomplete.find("CD 1") != std::string::npos);
    std::string message;
    CHECK(!stacademy::addToImport(plan, tmp / "2" / "copy", message));
    CHECK(message == "its files are being copied already");
    CHECK(!stacademy::addToImport(plan, tmp / "nothing", message));
    CHECK(message.find("not one of") == 0);
    CHECK(stacademy::addToImport(plan, tmp / "1" / "copy", message));
    CHECK(plan.incomplete.find("CDs 3, 4 and 5") != std::string::npos);
    CHECK(stacademy::addToImport(plan, tmp / "5" / "copy", message));
    CHECK(stacademy::addToImport(plan, tmp / "3" / "copy", message));
    CHECK(plan.incomplete.find("add CD 4") != std::string::npos);
    CHECK(stacademy::addToImport(plan, tmp / "4" / "copy", message));
    checkImported(plan, tmp / "out");
}

// An install with the CDs copied over one another beside it.
void testInstallAndMergedDiscs(const stdfs::path &tmp) {
    made::write(tmp / "in" / "installed", made::installFiles());
    for (int disc = 1; disc <= stacademy::kDiscCount; ++disc)
        made::write(tmp / "in" / "merged", made::discFiles(disc));
    const auto plans = stacademy::planImport("stacademy", tmp / "in");
    CHECK(plans.size() == 1);
    if (plans.empty())
        return;
    CHECK(plans[0].files[0].from.parent_path().filename() == "installed");
    checkImported(plans[0], tmp / "out");
}

// An import can be imported again, as when moving it.
void testImportedGame(const stdfs::path &tmp) {
    made::writeWholeGame(tmp / "game");
    const auto plans = stacademy::planImport("stacademy", tmp / "game");
    CHECK(plans.size() == 1);
    if (!plans.empty())
        checkImported(plans[0], tmp / "out");
}

// A CD missing one of its folders isn't taken for a whole one.
void testHalfCopied(const stdfs::path &tmp) {
    made::write(tmp, made::discFiles(4));
    stdfs::remove_all(tmp / "MOVIES" / "G30");
    CHECK(stacademy::planImport("stacademy", tmp).empty());
}

} // namespace

static const reluva::test::Suite kSuite("stacademy.unit.import",
                                        {
                                            {"images", testImages},
                                            {"one by one", testOneByOne},
                                            {"install and merged CDs", testInstallAndMergedDiscs},
                                            {"imported game", testImportedGame},
                                            {"half copied", testHalfCopied},
                                        });
