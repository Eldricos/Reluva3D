// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What LEGO Alpha Team tells the launcher about an install: the window
// title's language, from its locale archive. Every file is made up in the
// test.

#include "engines/registry.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <string>

using namespace reluva;

namespace {

void writeInstall(const std::filesystem::path &dir, std::initializer_list<const char *> locales) {
    for (const char *name : {"LEGOATeam.exe", "Bhvr.pac"})
        test::writeFile(dir / name, {'x'});
    for (const char *name : locales)
        test::writeFile(dir / name, {'x'});
}

// The language is the locale archive's; with none, or more than one, it's
// left to detection. The name doesn't need the game's files.
void testTitleLanguage(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("netimmerse");
    if (!engine)
        return test::fail("netimmerse isn't registered");
    writeInstall(tmp / "english", {"Locale_en.pac"});
    writeInstall(tmp / "german", {"LOCALE_DE.PAC"});
    writeInstall(tmp / "none", {});
    writeInstall(tmp / "two", {"Locale_en.pac", "Locale_fr.pac"});

    const GameTitleInfo english = engine->titleInfo("legoalphateam", tmp / "english");
    CHECK(english.name == "LEGO Alpha Team" && english.language == "en");
    CHECK(english.expansion.empty() && english.version.empty());
    CHECK(engine->titleInfo("legoalphateam", tmp / "german").language == "de");
    CHECK(engine->titleInfo("legoalphateam", tmp / "none").language.empty());
    CHECK(engine->titleInfo("legoalphateam", tmp / "two").language.empty());

    const GameTitleInfo gone = engine->titleInfo("legoalphateam", tmp / "gone");
    CHECK(gone.name == "LEGO Alpha Team" && gone.language.empty());
    CHECK(engine->titleInfo("other", tmp / "english").name.empty());
}

} // namespace

static const reluva::test::Suite kSuite("netimmerse.unit.launcher",
                                        {
                                            {"the window title's language", testTitleLanguage},
                                        });
