// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The AWE engine as a whole, without the game's files: the basic engine
// test, run by ctest and CI. It makes a small install of its own (stand-ins
// for motoe.exe and granny2.dll, an acts.txt of one act, interface.txt's
// title, the main menu's scene with its Play hotspot, two scenes of a
// place of its own and their pictures), finds it as the launcher does,
// and plays it through the engine: the main menu, Play, a click on a hotspot that sets a tag and
// goes to the next scene, a quick save, then back to the launcher. Then
// the same in the data viewer, from its Scenes page with N. What happens
// goes into a record (counts and checksums of the screens, the titles and
// the files written), compared with tests/engines/awe/data/engine-record.txt.
// Then And Then There Were None's the same way, from an install of its
// own kind: ac.exe, its text scrambled, its scenes .ac1, its acts by
// chapter and its scenes by place. Then Evil Under the Sun's: euts.exe,
// its scenes and saves .ac3, at 1024 by 768.
//
//   reluva-tests awe.engine [--update]

#include "common/fs.h"
#include "common/headless_system.h"
#include "image/image.h"
#include "engines/awe/attwn/attwn.h"
#include "engines/awe/euts/euts.h"
#include "engines/awe/formats/savegame.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/awe/fixtures.h"
#include "tests/support/installshield_writer.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::awe::testing;
using test::Hash;

namespace {

// The headless System with a player: events at given times. It keeps a
// checksum of every screen shown.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    Hash screens;
    int shown = 0;
    std::vector<std::string> titles;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        screens.bytes(s.pixels);
        shown++;
    }
    void setWindowTitle(const std::string &t) override {
        // The frames a second after the title go with the clock: the
        // titles themselves are what's kept.
        const std::string title = t.substr(0, t.find("  -  "));
        if (titles.empty() || titles.back() != title)
            titles.push_back(title);
    }
    bool pollEvent(Event &ev) override {
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        return false;
    }

private:
    size_t _next = 0;
};

Event key(uint32_t k) {
    Event e;
    e.type = EventType::kKeyDown;
    e.key = k;
    return e;
}

Event mouse(EventType type, int x, int y) {
    Event e;
    e.type = type;
    e.button = MouseButton::kLeft;
    e.mouseX = x;
    e.mouseY = y;
    e.clicks = type == EventType::kMouseDown ? 1 : 0;
    return e;
}

void putFile(const std::filesystem::path &p, const std::vector<uint8_t> &data) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
}

// A picture of its own: stripes of `colour`, `w` by `h`.
std::vector<uint8_t> picture(int w, int h, Color colour) {
    image::Image img;
    img.w = w, img.h = h;
    img.rgba.resize(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = &img.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
            const bool stripe = (x / 16 + y / 16) % 2;
            p[0] = stripe ? colour.r : uint8_t(colour.r / 2);
            p[1] = stripe ? colour.g : uint8_t(colour.g / 2);
            p[2] = stripe ? colour.b : uint8_t(colour.b / 2);
            p[3] = 255;
        }
    return image::encodeTga(img);
}

// A scene: its picture at the top left, and a hotspot over most of the
// screen running `script` (named `name`, as the menu's Play is). The
// script is 512 characters long in an .ac3.
std::vector<uint8_t> scene(const std::string &path, const std::string &picture, const std::string &name,
                           const std::string &script, size_t scriptChars = 256) {
    Bytes b;
    b.tag("SCEN");
    b.text(path, 256);
    b.tag("LOAD");
    b.u16(1);
    b.tag("2DOB");
    b.u16(4); // file, name, two numbers
    b.text(picture, 256);
    b.text("", 256);
    b.u32(0);
    b.u32(1);
    if (!script.empty()) {
        b.tag("SPOT");
        b.u16(28); // the common fields up to the rectangle and the script
        b.text("", 256);
        b.text(name, 256);
        b.u32(0);
        b.u32(1);
        for (float v : {0.0f, 0.0f, 5000.0f})
            b.f32(v);
        for (int i = 0; i < 13; i++)
            b.f32(1);
        b.f32(0);
        for (uint32_t v : {200u, 200u, 824u, 600u})
            b.u32(v);
        b.text(script, scriptChars);
        b.u16(0); // listA
        b.u16(0); // listB
    }
    b.tag("DONE");
    return b.d;
}

void makeInstall(const std::filesystem::path &dir) {
    putFile(dir / "motoe.exe", {'M', 'Z', 0, 0});
    putFile(dir / "granny2.dll", {'M', 'Z', 0, 0});
    putFile(dir / "Text" / "itemlist.txt", utf16File("Item Name\tIn-game Item Description\n"));
    // The window's title, as the game's own names it.
    putFile(dir / "Text" / "interface.txt",
            utf16File("Tag\tText\tTranslation\ntitle\tOrient Express, the test's\t0\n"));
    // One act: its place, then its first scene.
    putFile(dir / "Text" / "acts.txt",
            utf16File("Act\tPreLoad\tLocation to Load\tPost Load\tTime of Day\tWeather\tTrain Moving\t"
                      "Completion Conditions\tEvent\tMusic\tWhat to do\n"
                      "01A\t0\ttest\t\"scene test_01 1 0\"\tday\tnone\tNo\t0\t0\t0\t0\n"));
    putFile(dir / "Locations" / "Menu.Main" / "menu.main_01.ac2",
            scene("Locations\\Menu.Main\\menu.main_01.ac2", "locations\\menu.main\\menu.tga", "playover", "act 01a"));
    putFile(dir / "Locations" / "Menu.Main" / "menu.tga", picture(320, 240, {200, 160, 60}));
    putFile(
        dir / "Locations" / "Test" / "test_01.ac2",
        scene("Locations\\Test\\test_01.ac2", "locations\\test\\one.tga", "door", "tag opened 1, scene test_02 1 0"));
    putFile(dir / "Locations" / "Test" / "test_02.ac2",
            scene("Locations\\Test\\test_02.ac2", "locations\\test\\two.tga", "", ""));
    putFile(dir / "Locations" / "Test" / "one.tga", picture(320, 240, {60, 160, 200}));
    putFile(dir / "Locations" / "Test" / "two.tga", picture(320, 240, {160, 200, 60}));
}

// And Then There Were None's text as ac.exe stores it (.act): a count of
// lines, then each line's length and its bytes XORed with 0x30.
std::vector<uint8_t> scrambled(const std::vector<std::string> &lines) {
    std::vector<uint8_t> out = {uint8_t(lines.size()), uint8_t(lines.size() >> 8)};
    for (const std::string &l : lines) {
        out.push_back(uint8_t(l.size()));
        out.push_back(uint8_t(l.size() >> 8));
        for (char c : l)
            out.push_back(uint8_t(c) ^ 0x30);
    }
    return out;
}

// One of its scenes (.ac1): text a byte a character, no LOAD; as scene(),
// and `event` run as it's entered.
std::vector<uint8_t> sceneAc1(const std::string &path, const std::string &picture, const std::string &name,
                              const std::string &script, const std::string &event = "") {
    Bytes b;
    auto text = [&b](const std::string &t) {
        for (size_t i = 0; i < 256; i++)
            b.d.push_back(i < t.size() ? uint8_t(t[i]) : i == t.size() ? 0 : 0xcd);
    };
    b.tag("SCEN");
    text(path);
    b.tag("2DOB");
    b.u16(4);
    text(picture);
    text("");
    b.u32(0);
    b.u32(1);
    if (!script.empty()) {
        b.tag("SPOT");
        b.u16(28);
        text("");
        text(name);
        b.u32(0);
        b.u32(1);
        for (float v : {0.0f, 0.0f, 5000.0f})
            b.f32(v);
        for (int i = 0; i < 13; i++)
            b.f32(1);
        b.f32(0);
        for (uint32_t v : {200u, 200u, 600u, 450u})
            b.u32(v);
        text(script);
        b.u16(0);
        b.u16(0);
    }
    if (!event.empty()) {
        b.tag("EVNT");
        b.u16(1);
        text("");
        text(event);
    }
    b.tag("DONE");
    return b.d;
}

void makeAttwnInstall(const std::filesystem::path &dir) {
    putFile(dir / "ac.exe", {'M', 'Z', 0, 0});
    putFile(dir / "granny2.dll", {'M', 'Z', 0, 0});
    putFile(dir / "Text" / "itemlist.act", scrambled({"Item\tItem Name\r\n"}));
    // Chapter 1, one act: no place to load, its start script shows the
    // first scene (0x402be0).
    putFile(dir / "Text" / "Chapter01.act",
            scrambled({"Act\tEvent\tTime of Day\tWeather\tCharacters in Act\tCompletion Conditions\tEvent\tMusic\r\n",
                       "1A\t\"scene test01 1 0, fade in\"\t0\t0\t\t0\t0\t\r\n"}));
    // The main menu as the game's: entering it resets the story (to act
    // 1A), its New Game ("newover") is "fade out, act".
    putFile(dir / "Locations" / "Mainmenu" / "Base" / "Mainmenu01.ac1",
            sceneAc1("Locations\\Mainmenu\\Base\\Mainmenu01.ac1", "locations\\mainmenu\\base\\menu.tga", "newover",
                     "fade out, act", "reset"));
    putFile(dir / "Locations" / "Mainmenu" / "Base" / "menu.tga", picture(400, 300, {200, 160, 60}));
    putFile(dir / "Locations" / "Test" / "Base" / "test01.ac1",
            sceneAc1("Locations\\Test\\Base\\test01.ac1", "locations\\test\\base\\one.tga", "door",
                     "tag opened 1, savelast, scene test02 1 0"));
    putFile(dir / "Locations" / "Test" / "Base" / "test02.ac1",
            sceneAc1("Locations\\Test\\Base\\test02.ac1", "locations\\test\\base\\two.tga", "", ""));
    putFile(dir / "Locations" / "Test" / "Base" / "one.tga", picture(400, 300, {60, 160, 200}));
    putFile(dir / "Locations" / "Test" / "Base" / "two.tga", picture(400, 300, {160, 200, 60}));
}

void makeEutsInstall(const std::filesystem::path &dir) {
    putFile(dir / "euts.exe", {'M', 'Z', 0, 0});
    putFile(dir / "granny2.dll", {'M', 'Z', 0, 0});
    putFile(dir / "Text" / "itemlist.txt", utf16File("Item Name\tIn-game Item Description\n"));
    putFile(dir / "Text" / "interface.txt",
            utf16File("Tag\tText\tTranslation\ntitle\tEvil Under the Sun, the test's\t0\n"));
    // Its acts by number, three completion columns.
    putFile(dir / "Text" / "acts.txt",
            utf16File("Act\tPreLoad\tLocation to Load\tPost Load\tTime of Day\tWeather\tMusic\t"
                      "Completion Condition\tCompletion Condition Cont.\tCompletion Condition Cont.\n"
                      "01A\tfade out\ttest\t\"scene test_01 1 0, fade in\"\tday\t0\t0\t0\t0\t0\n"));
    const size_t kLong = 512;
    putFile(dir / "Locations" / "Menu.Main" / "menu.main_01.ac3",
            scene("Locations\\Menu.Main\\menu.main_01.ac3", "locations\\menu.main\\menu.tga", "playgameover", "act 01a",
                  kLong));
    putFile(dir / "Locations" / "Menu.Main" / "menu.tga", picture(512, 384, {200, 160, 60}));
    putFile(dir / "Locations" / "Test" / "test_01.ac3",
            scene("Locations\\Test\\test_01.ac3", "locations\\test\\one.tga", "door", "tag opened 1, scene test_02 1 0",
                  kLong));
    putFile(dir / "Locations" / "Test" / "test_02.ac3",
            scene("Locations\\Test\\test_02.ac3", "locations\\test\\two.tga", "", "", kLong));
    putFile(dir / "Locations" / "Test" / "one.tga", picture(512, 384, {60, 160, 200}));
    putFile(dir / "Locations" / "Test" / "two.tga", picture(512, 384, {160, 200, 60}));
}

// Every file under `dir`, and for a saved game what it holds (not its
// bytes: it keeps the date and time it was made).
std::string listFiles(const std::filesystem::path &dir) {
    std::vector<std::string> names;
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec)) {
            std::ifstream in(it->path(), std::ios::binary);
            const std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), {});
            std::string what = it->path().lexically_relative(dir).generic_string();
            awe::SaveGame save;
            const std::string ext = it->path().extension().string();
            if ((ext == ".ac2" && !awe::readSaveGame(data, save)) ||
                (ext == ".ac1" && !awe::readSaveGame(data, save, awe::attwn::game().saves.layout)) ||
                (ext == ".ac3" && !awe::readSaveGame(data, save, awe::euts::game().saves.layout))) {
                what += " (" + save.location + ", " + save.scene + "; tags";
                for (const auto &[tag, value] : save.tags)
                    what += " " + tag + "=" + std::to_string(value);
                what += ")";
            }
            names.push_back(what);
        }
    std::sort(names.begin(), names.end());
    std::string out;
    for (const std::string &n : names)
        out += (out.empty() ? "" : ", ") + n;
    return out.empty() ? "(none)" : out;
}

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("awe");
    if (!engine)
        return test::fail("awe isn't registered");
    const std::filesystem::path install = tmp / "motoe";
    makeInstall(install);

    // Found as the launcher finds it: by its files, whatever their contents
    // (no release's signatures match the stand-ins).
    const auto found = engine->detect(install);
    rec.add("detect", found.empty() ? "(none)" : found[0].gameId + " " + found[0].description);

    // Played: the main menu; Play; the act's place and its first scene;
    // a click on the door, which sets a tag and goes to the next scene; a
    // quick save (F2); back to the launcher.
    const std::vector<PlayingSystem::Input> inputs = {{3000, mouse(EventType::kMouseMove, 500, 400)},
                                                      {3020, mouse(EventType::kMouseDown, 500, 400)},
                                                      {3040, mouse(EventType::kMouseUp, 500, 400)},
                                                      {6000, mouse(EventType::kMouseMove, 510, 410)},
                                                      {6020, mouse(EventType::kMouseDown, 510, 410)},
                                                      {6040, mouse(EventType::kMouseUp, 510, 410)},
                                                      {9000, key(key::kF1 + 1)},
                                                      {10000, Event{EventType::kReturnToLauncher}}};
    GameTarget target{"motoe", "awe", "motoe", "Murder on the Orient Express", install, {}, {}};
    auto play = [&](const std::string &what, auto &&create, std::vector<PlayingSystem::Input> events) {
        target.savePath = tmp / what;
        PlayingSystem sys;
        sys.inputs = std::move(events);
        auto game = create(sys, target);
        const Error err = game->run();
        rec.add(what + ".result", err ? "error: " + err.message : std::string("ok"));
        rec.add(what + ".size", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
        rec.add(what + ".screens", std::to_string(sys.shown) + " " + sys.screens.hex());
        std::string titles;
        for (const std::string &t : sys.titles)
            titles += (titles.empty() ? "" : " / ") + t;
        rec.add(what + ".titles", titles);
        rec.add(what + ".files", listFiles(tmp / what));
    };
    play("run", [&](System &sys, const GameTarget &t) { return engine->create(sys, t); }, inputs);

    // The viewer: its Scenes page, a new game there (N), then the same.
    if (const MetaViewer *viewer = findViewer("awe")) {
        std::vector<PlayingSystem::Input> withN = {{500, key('n')}};
        withN.insert(withN.end(), inputs.begin(), inputs.end());
        play("viewer", [&](System &sys, const GameTarget &t) { return viewer->create(sys, t); }, withN);
    } else {
        test::fail("awe has no viewer");
    }

    // And Then There Were None: found, then played the same way, at its
    // own 800 by 600 (the clicks inside its hotspots there).
    const std::filesystem::path attwn = tmp / "attwn";
    makeAttwnInstall(attwn);
    const auto foundAttwn = engine->detect(attwn);
    rec.add("attwn.detect", foundAttwn.empty() ? "(none)" : foundAttwn[0].gameId + " " + foundAttwn[0].description);
    target = {"attwn", "awe", "attwn", "And Then There Were None", attwn, {}, {}};
    play("attwn.run", [&](System &sys, const GameTarget &t) { return engine->create(sys, t); }, inputs);
    if (const MetaViewer *viewer = findViewer("awe")) {
        std::vector<PlayingSystem::Input> withN = {{500, key('n')}};
        withN.insert(withN.end(), inputs.begin(), inputs.end());
        play("attwn.viewer", [&](System &sys, const GameTarget &t) { return viewer->create(sys, t); }, withN);
    }

    // Evil Under the Sun: the same, at 1024 by 768.
    const std::filesystem::path euts = tmp / "euts";
    makeEutsInstall(euts);
    const auto foundEuts = engine->detect(euts);
    rec.add("euts.detect", foundEuts.empty() ? "(none)" : foundEuts[0].gameId + " " + foundEuts[0].description);
    target = {"euts", "awe", "euts", "Evil Under the Sun", euts, {}, {}};
    play("euts.run", [&](System &sys, const GameTarget &t) { return engine->create(sys, t); }, inputs);
    if (const MetaViewer *viewer = findViewer("awe")) {
        std::vector<PlayingSystem::Input> withN = {{500, key('n')}};
        withN.insert(withN.end(), inputs.begin(), inputs.end());
        play("euts.viewer", [&](System &sys, const GameTarget &t) { return viewer->create(sys, t); }, withN);
    }

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/awe/data/engine-record.txt", "awe.engine",
              "tests/engines/awe/engine.cpp");
}

// And Then There Were None's install made into its two CDs' cabinet, as
// setup would have it: the game's files in its group on the first, ac.exe
// in "Txt Files" on the second, and setup's own beside them. Imported from
// the first (nothing to copy until the second is added), then the second
// added, it comes out as the install.
void importTest(const std::filesystem::path &tmp) {
    const std::filesystem::path install = tmp / "install";
    makeAttwnInstall(install);
    std::vector<test::CabinetFile> files;
    files.push_back({"", "setup.dll", {1, 2, 3}});
    std::vector<std::filesystem::path> paths;
    for (const auto &e : std::filesystem::recursive_directory_iterator(install))
        if (e.is_regular_file() && e.path().filename() != "ac.exe")
            paths.push_back(e.path());
    std::sort(paths.begin(), paths.end());
    std::vector<uint8_t> exe;
    for (const std::filesystem::path &p : paths) {
        std::ifstream in(p, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string folder = std::filesystem::relative(p.parent_path(), install).generic_string();
        std::replace(folder.begin(), folder.end(), '/', '\\');
        files.push_back({folder == "." ? "" : folder, p.filename().string(), data});
    }
    {
        std::ifstream in(install / "ac.exe", std::ios::binary);
        exe.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const uint32_t game = uint32_t(files.size() - 1);
    files.push_back({"", "ac.exe", exe, true, 2});
    test::writeCabinet(
        {tmp / "cd1", tmp / "cd2"}, files,
        {{"<Support>Setup", 0, 0}, {"Program Executable Files", 1, game}, {"Txt Files", game + 1, game + 1}});

    std::vector<ImportPlan> plans = planImports(tmp / "cd1");
    CHECK(plans.size() == 1);
    if (plans.size() != 1)
        return;
    ImportPlan &plan = plans[0];
    CHECK(plan.game.engineId == "awe" && plan.game.gameId == "attwn");
    CHECK(plan.files.empty() && !plan.incomplete.empty() && plan.addFolderLabel == "Add Other Disc...");
    const MetaEngine *engine = findEngine("awe");
    std::string message;
    CHECK(engine && !engine->addToImport(plan, tmp / "install", message) && !message.empty());
    CHECK(engine && engine->addToImport(plan, tmp / "cd2", message));
    CHECK(plan.files.size() == paths.size() + 1 && plan.incomplete.empty() && plan.notes.empty());

    const std::filesystem::path dest = tmp / "imported";
    CHECK(!runImport(plan, dest, nullptr));
    paths.push_back(install / "ac.exe");
    size_t imported = 0;
    for (const auto &e : std::filesystem::recursive_directory_iterator(dest))
        imported += e.is_regular_file() ? 1 : 0;
    CHECK(imported == paths.size());
    for (const std::filesystem::path &p : paths) {
        const std::filesystem::path to = dest / p.lexically_relative(install);
        CHECK(fs::md5File(to, 0) && fs::md5File(to, 0) == fs::md5File(p, 0));
    }
    const auto found = engine ? engine->detect(dest) : std::vector<DetectedGame>{};
    CHECK(found.size() == 1 && found[0].gameId == "attwn");
}

// Verify Game Files checks what detection does, and every scene: Evil
// Under the Sun's, .ac3, through the same reader.
void verifyTest(const std::filesystem::path &tmp) {
    makeInstall(tmp / "motoe");
    test::checkVerifyGameFiles("awe", "motoe", tmp / "motoe", "motoe.exe");
    const std::filesystem::path euts = tmp / "euts";
    putFile(euts / "euts.exe", {'M', 'Z', 0, 0});
    putFile(euts / "granny2.dll", {'M', 'Z', 0, 0});
    putFile(euts / "Text" / "itemlist.txt", utf16File("Item Name\tIn-game Item Description\n"));
    putFile(euts / "Locations" / "Test" / "test_01.ac3",
            scene("Locations\\Test\\test_01.ac3", "locations\\test\\one.tga", "", ""));
    putFile(euts / "Locations" / "Test" / "test_02.ac3",
            scene("Locations\\Test\\test_02.ac3", "locations\\test\\two.tga", "", ""));
    test::checkVerifyGameFiles("awe", "euts", euts, "euts.exe", "Locations/Test/test_02.ac3",
                               "Locations/Test/test_01.ac3");
}

} // namespace

static const reluva::test::Suite
    kSuite("awe.engine", {
                             {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                             {"import from CD", [](const std::filesystem::path &tmp) { importTest(tmp); }},
                             {"verify game files", verifyTest},
                         });
