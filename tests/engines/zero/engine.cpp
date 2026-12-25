// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/zero/data/engine-record.txt.
//
//   reluva-tests zero.engine [--update]
//
// It checks the install isn't taken for a game, and has a script make a menu
// of its own and take a player through it: add steps as the engine learns to
// run its games, then --update and review the record.

#include "engines/registry.h"
#include "engines/zero/interface/functions.h"
#include "engines/zero/interface/painter.h"
#include "engines/zero/interface/screens.h"

#include "tests/support/record.h"
#include "tests/support/test.h"

using namespace reluva;

namespace {

// Two screens: a list of two buttons, which the mouse is over or not, and
// what the second opens.
const char *const kMenu = R"(
function add(screen, name, text, y)
    ScriptCB_AddIFText(screen..".buttons."..name)
    local label = ScriptCB_IFObj_GetCPointer()
    ScriptCB_IFText_SetString(text)
    ScriptCB_IFObj_SetPos(0, y)
    ScriptCB_IFObj_CreateHotSpot(200, 30)
    ScriptCB_EndIFObj()
    return label
end
function make(screen)
    ScriptCB_AddIFContainer(screen..".buttons")
    ScriptCB_IFObj_SetScreenPosition(0.5, 0.5)
    ScriptCB_EndIFObj()
end
main = {} other = {} log = ""
make("main") make("other")
main.play = add("main", "play", "play", 0)
main.more = add("main", "more", "more", 40)
other.back = add("other", "back", "back", 0)
function note(what) log = log..what.."; " end
function main.Enter(this, fwd) note("main") end
function main.HandleMouse(this, x, y)
    this.on = nil
    if ScriptCB_IFObj_TestHotSpot(this.play) then this.on = "play" end
    if ScriptCB_IFObj_TestHotSpot(this.more) then this.on = "more" end
end
function main.Input_Accept(this)
    note("accept "..tostring(this.on))
    if this.on == "more" then ScriptCB_PushScreen("other") end
end
function other.Enter(this, fwd) note("other") end
function other.Input_Back(this) note("back") ScriptCB_PopScreen() end
ScriptCB_SetIFScreen("main")
)";

void playMenu(test::Record &rec) {
    zero::ScriptHost host;
    zero::InterfaceScreens screens(host);
    const zero::Catalog catalog;
    zero::InterfaceFonts fonts(catalog, 0);
    zero::addInterfaceFunctions(
        host,
        {screens, fonts, [](const std::string &key) { return std::u16string(key.begin(), key.end()); }, 800, 600});
    const auto wait = [&screens] {
        for (int i = 0; i < 5; ++i)
            screens.update(0.05f);
    };
    const auto click = [&](int x, int y) {
        screens.moveMouse(x, y);
        wait();
        screens.press(zero::MenuInput::kAccept);
        screens.release(zero::MenuInput::kAccept);
        wait();
    };
    if (host.runText(kMenu))
        test::fail("the menu's script doesn't run");
    wait();
    click(10, 10);
    click(410, 310);
    click(410, 350);
    screens.press(zero::MenuInput::kBack);
    screens.release(zero::MenuInput::kBack);
    wait();
    rec.add("menu.log", host.global("log").text);
    rec.add("menu.objects", static_cast<int64_t>(screens.objects().size()));
    rec.add("menu.problems", static_cast<int64_t>(host.problems().size()));
}

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("zero");
    if (!engine)
        return test::fail("zero isn't registered");
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    playMenu(rec);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/zero/data/engine-record.txt", "zero.engine",
              "tests/engines/zero/engine.cpp");
}

} // namespace

static const reluva::test::Suite kSuite("zero.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                        });
