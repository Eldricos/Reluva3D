// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The New Worlds engine as a whole, without the game's files: the basic
// engine test, run by ctest and CI. It makes a small install of its own
// (the 24 archives, one holding the tutorial's map and another the
// cursors; level.dat with one tutorial; a stand-in STNW.exe holding the
// four front-end dialogs as columns of bitmap buttons, and their art) and
// plays it through the engine: Game Options' Accept Settings, Single
// Player Campaign, the tutorial started, its briefing left for play, a few
// of play's keys, Ctrl+X, and Exit. Then again with a key moved in Game
// Controls. What happens goes into a record (counts and checksums of the
// screens, the cursors shown, the files written in the saves folder and
// that the install is as it was), compared with
// tests/engines/newworlds/data/engine-record.txt.
//
//   reluva-tests newworlds.engine [--update]

#include "common/headless_system.h"
#include "common/input_actions.h"
#include "engines/newworlds/ui/controls.h"
#include "engines/registry.h"
#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;
using test::Hash;

namespace {

using Bytes = std::vector<uint8_t>;

// The headless System with a player: events at given times. It keeps a
// checksum of every screen shown and of the cursors given.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    Hash screens;
    Hash cursors;
    int shown = 0;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        screens.bytes(s.pixels);
        shown++;
    }
    // (As the backend: a cursor given again changes nothing.)
    void setMouseCursor(const Cursor *c) override {
        if (c ? *c == cursor() : cursor().empty())
            return;
        HeadlessSystem::setMouseCursor(c);
        cursors.i32(c ? c->w : 0).i32(c ? c->h : 0).i32(c ? c->hotX : 0).bytes(c ? c->rgba : Bytes{});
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

// The front end's dialogs (front_end.cpp's numbers): each a column of
// bitmap buttons, 100 x 16 dialog units from (10, 10), one every 20 down.
// At MS Sans Serif's 6 x 13 base units, without DS_CENTER, a button is at
// (3 + 15, 3 + 16 + 32.5 i) in pixels, 150 x 26.
constexpr uint32_t kExit = 2;
constexpr uint32_t kSinglePlayer = 0x418;
constexpr uint32_t kOptions = 0x458;
constexpr uint32_t kTutorial = 0x455;
constexpr uint32_t kList = 0x41b;
constexpr uint32_t kBack = 0x43e;
constexpr uint32_t kPlay = 0x43f;
constexpr uint32_t kPlayDisabled = 0x46f;
constexpr uint32_t kAccept = 0x463;
constexpr uint32_t kCancel = 0x40c;
const std::map<uint16_t, std::vector<uint32_t>> kDialogs = {
    {0x69, {kSinglePlayer, kOptions, kExit}},
    {0xa4, {kTutorial, kPlay, kPlayDisabled, kBack, kList}},
    {0xb5, {kAccept, kCancel}},
    {0x83, {kCancel}},
};
// Each button's picture, as the front end finds them (kMainArt and so on),
// and the front end's own art (163).
constexpr uint32_t kArt[] = {163, 173, 180, 122, 210, 208, 209, 207, 213, 212, 139};

int buttonRow(uint16_t dialog, uint32_t id) {
    const std::vector<uint32_t> &ids = kDialogs.at(dialog);
    return int(std::find(ids.begin(), ids.end(), id) - ids.begin());
}

void wide(Bytes &b, const char *t) {
    for (; *t; ++t)
        put16(b, uint8_t(*t));
    put16(b, 0);
}

// A DLGTEMPLATEEX (as the unit test's): MS Sans Serif 8, its buttons
// visible bitmap buttons (BS_BITMAP, WS_TABSTOP), the list a list box.
Bytes dialog(uint16_t number) {
    const std::vector<uint32_t> &ids = kDialogs.at(number);
    Bytes d;
    put16(d, 1), put16(d, 0xffff), put32(d, 0), put32(d, 0), put32(d, 0x800000c4), put16(d, uint16_t(ids.size()));
    put16(d, 0), put16(d, 0), put16(d, 422), put16(d, 292);
    put16(d, 0), put16(d, 0), put16(d, 0); // no menu, class, caption
    put16(d, 8), put16(d, 0), d.push_back(0), d.push_back(0);
    wide(d, "MS Sans Serif");
    for (size_t i = 0; i < ids.size(); ++i) {
        while (d.size() % 4)
            d.push_back(0);
        const bool list = ids[i] == kList;
        put32(d, 0), put32(d, 0), put32(d, list ? 0x50010001 : 0x50010080);
        put16(d, list ? 200 : 10), put16(d, uint16_t(list ? 10 : 10 + 20 * i)), put16(d, 100),
            put16(d, list ? 100 : 16);
        put32(d, ids[i]);
        put16(d, 0xffff), put16(d, list ? 0x83 : 0x80);
        wide(d, "");
        put16(d, 0);
    }
    return d;
}

// A 24-bit DIB, w x h, of one colour.
Bytes dib(int w, int h, uint8_t shade) {
    Bytes d;
    put32(d, 40), put32(d, uint32_t(w)), put32(d, uint32_t(h)), put16(d, 1), put16(d, 24);
    put32(d, 0), put32(d, 0), put32(d, 0), put32(d, 0), put32(d, 0), put32(d, 0);
    const int row = (w * 3 + 3) & ~3;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < row; ++x)
            d.push_back(x < w * 3 ? uint8_t(shade + (x % 3) * 30 + y) : 0);
    return d;
}

// A PE32 image (exe_image.cpp's checks) of one section, its resources:
// RT_BITMAP (2) and RT_DIALOG (5), one language each. The image is large
// enough for the front end's text pointers (they read as none).
Bytes stnwExe() {
    std::map<uint32_t, std::map<uint32_t, Bytes>> res;
    for (const auto &[number, ids] : kDialogs)
        res[5][number] = dialog(number);
    for (size_t i = 0; i < std::size(kArt); ++i)
        res[2][kArt[i]] = kArt[i] == 163 ? dib(64, 48, 40) : dib(150, 26, uint8_t(60 + 10 * i));

    // The resource tree: the types' directory, then each type's names
    // directory, then a languages directory and a data entry for each.
    Bytes tree;
    auto dir = [&](size_t count) {
        const size_t at = tree.size();
        tree.resize(at + 16 + 8 * count, 0);
        tree[at + 14] = uint8_t(count);
        return at;
    };
    auto set = [&](size_t at, uint32_t v) { set32(tree, at, v); };
    constexpr uint32_t kRva = 0x1000;
    std::vector<std::pair<size_t, const Bytes *>> leaves;
    const size_t types = dir(res.size());
    size_t t = 0;
    for (const auto &[type, items] : res) {
        const size_t names = dir(items.size());
        set(types + 16 + 8 * t, type), set(types + 20 + 8 * t, 0x80000000u | uint32_t(names));
        size_t n = 0;
        for (const auto &[id, data] : items) {
            const size_t langs = dir(1);
            set(names + 16 + 8 * n, id), set(names + 20 + 8 * n, 0x80000000u | uint32_t(langs));
            const size_t leaf = tree.size();
            tree.resize(leaf + 16, 0);
            set(langs + 16, 1033), set(langs + 20, uint32_t(leaf));
            leaves.push_back({leaf, &data});
            ++n;
        }
        ++t;
    }
    for (const auto &[leaf, data] : leaves) {
        while (tree.size() % 4)
            tree.push_back(0);
        set(leaf, kRva + uint32_t(tree.size())), set(leaf + 4, uint32_t(data->size()));
        tree.insert(tree.end(), data->begin(), data->end());
    }
    const uint32_t raw = (uint32_t(tree.size()) + 0x1ff) & ~0x1ffu;

    Bytes f(0x200, 0);
    auto put = [&](size_t at, uint32_t v, int n) {
        for (int i = 0; i < n; ++i)
            f[at + size_t(i)] = uint8_t(v >> (8 * i));
    };
    f[0] = 'M', f[1] = 'Z';
    put(0x3c, 0x80, 4);
    put(0x80, 0x00004550, 4);
    put(0x84, 0x14c, 2);         // i386
    put(0x86, 1, 2);             // a section
    put(0x94, 224, 2);           // the optional header's size
    put(0x98, 0x10b, 2);         // PE32
    put(0x98 + 28, 0x400000, 4); // the image base
    put(0x98 + 32, 0x1000, 4);
    put(0x98 + 36, 0x200, 4);
    put(0x98 + 56, 0x260000, 4); // the image's size, past the front end's texts
    put(0x98 + 60, 0x200, 4);
    put(0x98 + 92, 16, 4);
    put(0x98 + 96 + 16, kRva, 4);
    put(0x98 + 96 + 20, uint32_t(tree.size()), 4);
    const size_t sec = 0x98 + 224;
    std::memcpy(&f[sec], ".rsrc", 5);
    put(sec + 8, raw, 4);
    put(sec + 12, kRva, 4);
    put(sec + 16, raw, 4);
    put(sec + 20, 0x200, 4);
    tree.resize(raw, 0);
    f.insert(f.end(), tree.begin(), tree.end());
    return f;
}

void writeCat(const std::filesystem::path &path, const std::vector<Item> &items) {
    Builder b;
    b.add(items);
    test::writeFile(path, b.build());
}

const char *const kArchives[] = {
    "fedactor", "fedbuild", "fedgui",  "fedmisc", "kliactor", "klibuild", "kligui",  "klimisc",
    "romactor", "rombuild", "romgui",  "rommisc", "foractor", "forbuild", "formisc", "alnwrld",
    "alpwrld",  "deswrld",  "icewrld", "redwrld", "vlcwrld",  "glblgame", "glblgui", "misc",
};

void makeInstall(const std::filesystem::path &dir) {
    std::filesystem::remove_all(dir);
    const std::string prefix = kPrefix;
    for (const char *name : kArchives) {
        std::vector<Item> items = {file(prefix + "str\\eng\\" + name + ".stb", cattag::kStrings, "strings!")};
        if (std::string(name) == "glblgame") {
            const Bytes map = tinyGmf();
            items.push_back(file(prefix + "map\\coverd3.gmf", cattag::kGmf, std::string(map.begin(), map.end())));
        }
        if (std::string(name) == "glblgui")
            for (const char *cursor : {"point", "move", "select", "attack"}) {
                const Bytes t = textureBytes(8, 8);
                items.push_back(
                    file(prefix + "lbp\\gui\\" + cursor + ".lbp", cattag::kTexture, std::string(t.begin(), t.end())));
            }
        writeCat(dir / (std::string(name) + ".cat"), items);
    }
    const std::string levels = "// The tutorial\r\nC1,2,Basic Training\r\n";
    test::writeFile(dir / "level.dat", Bytes(levels.begin(), levels.end()));
    const std::string ini = "[STNW]\r\nGAMEXRES=640\r\nGAMEYRES=480\r\n";
    test::writeFile(dir / "game.ini", Bytes(ini.begin(), ini.end()));
    test::writeFile(dir / "STNW.exe", stnwExe());
}

// Every file under dir with a checksum, sorted.
std::string listFiles(const std::filesystem::path &dir) {
    std::vector<std::string> names;
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec)) {
            std::ifstream in(it->path(), std::ios::binary);
            const Bytes data((std::istreambuf_iterator<char>(in)), {});
            names.push_back(it->path().lexically_relative(dir).generic_string() + " " + Hash().bytes(data).hex());
        }
    std::sort(names.begin(), names.end());
    std::string out;
    for (const std::string &n : names)
        out += (out.empty() ? "" : ", ") + n;
    return out.empty() ? "(none)" : out;
}

std::string readText(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

Event key(uint32_t k, uint16_t mods = 0, EventType type = EventType::kKeyDown) {
    Event e;
    e.type = type;
    e.key = k;
    e.mods = mods;
    return e;
}

Event mouse(EventType type, int x, int y, MouseButton button = MouseButton::kLeft) {
    Event e;
    e.type = type;
    e.button = button;
    e.mouseX = x;
    e.mouseY = y;
    e.clicks = type == EventType::kMouseDown ? 1 : 0;
    return e;
}

// One run of the game from the made-up install, its record's lines
// under `step`; the checksum of its screens.
std::string playThrough(test::Record &rec, const std::string &step, const std::filesystem::path &tmp,
                        const std::map<std::string, std::string> &settings, uint32_t nextKey) {
    const MetaEngine *engine = findEngine("newworlds");
    if (!engine)
        return test::fail("newworlds isn't registered"), std::string();
    const std::filesystem::path install = tmp / "install";
    const std::filesystem::path saves = tmp / "save";
    makeInstall(install);
    std::filesystem::remove_all(saves);
    const std::string before = listFiles(install);

    GameTarget target{"newworlds", "newworlds", "newworlds", "Star Trek: New Worlds", install, saves, settings, {}};
    PlayingSystem sys;
    uint64_t t = 1000;
    const auto press = [&](uint32_t k, uint16_t mods = 0, uint64_t after = 400) {
        sys.inputs.push_back({t, key(k, mods)});
        sys.inputs.push_back({t + 60, key(k, mods, EventType::kKeyUp)});
        t += after;
    };
    const auto click = [&](uint16_t dialog, uint32_t id) {
        const int x = 18 + 75;
        const int y = 19 + 65 * buttonRow(dialog, id) / 2 + 13;
        sys.inputs.push_back({t, mouse(EventType::kMouseMove, x, y)});
        sys.inputs.push_back({t + 20, mouse(EventType::kMouseDown, x, y)});
        sys.inputs.push_back({t + 40, mouse(EventType::kMouseUp, x, y)});
        t += 600;
    };
    click(0x69, kOptions);
    click(0xb5, kAccept); // game.ini written: in the saves folder
    click(0x69, kSinglePlayer);
    click(0xa4, kTutorial);
    click(0xa4, kPlay);
    t += 3000;
    // The briefing's Next, scene by scene (the tutorial's nine), and on
    // the last to play.
    for (int i = 0; i < 10; ++i)
        press(nextKey, 0, i < 9 ? 400 : 2000);
    // In play: the camera, a menu opened and closed, the right button.
    sys.inputs.push_back({t, key(key::kUp)});
    sys.inputs.push_back({t + 600, key(key::kUp, 0, EventType::kKeyUp)});
    t += 1000;
    press('b');
    press(key::kEscape);
    sys.inputs.push_back({t, mouse(EventType::kMouseMove, 320, 200)});
    sys.inputs.push_back({t + 20, mouse(EventType::kMouseDown, 320, 200, MouseButton::kRight)});
    sys.inputs.push_back({t + 40, mouse(EventType::kMouseUp, 320, 200, MouseButton::kRight)});
    t += 1000;
    press('x', keymod::kCtrl, 3000); // the run left at once: the front end
    click(0x69, kExit);
    const uint64_t stop = t + 5000;
    sys.inputs.push_back({stop, Event{EventType::kReturnToLauncher}});

    auto game = engine->create(sys, target);
    if (!game)
        return test::fail("newworlds made no game"), std::string();
    const Error err = game->run();
    rec.add(step + ".result", err ? "error: " + err.message : std::string("ok"));
    rec.add(step + ".left", sys.getMillis() < stop ? "by Exit" : "not by Exit");
    rec.add(step + ".size", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
    rec.add(step + ".screens", std::to_string(sys.shown) + " " + sys.screens.hex());
    rec.add(step + ".cursors", std::to_string(sys.cursorChanges()) + " " + sys.cursors.hex());
    rec.add(step + ".cursor", sys.cursorVisible() && sys.cursor().empty() ? "the system's, shown" : "a game's");
    rec.add(step + ".saves", listFiles(saves));
    rec.add(step + ".install", listFiles(install) == before ? "as it was" : "CHANGED: " + listFiles(install));
    const std::string ini = readText(saves / "game.ini");
    CHECK(ini.find("GAMEXRES=640") != std::string::npos);
    return sys.screens.hex();
}

void engineTest(const std::filesystem::path &tmp) {
    test::Record rec;
    const std::string played = playThrough(rec, "run", tmp, {}, key::kReturn);
    // Game Controls: the briefing's Next on F5 rather than Return. With F5
    // where Return was, the game goes as it did; with Return, held back
    // now, the briefing stays up until Escape leaves the run.
    input::Action next;
    next.context = "briefing", next.id = "next";
    const std::map<std::string, std::string> moved = {{input::bindingKey(next), input::encodeBindings({"key:F5"})}};
    CHECK(playThrough(rec, "bound", tmp, moved, key::kF1 + 4) == played);
    CHECK(playThrough(rec, "held back", tmp, moved, key::kReturn) != played);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/newworlds/data/engine-record.txt", "newworlds.engine",
              "tests/engines/newworlds/engine.cpp");
}

// Verify Game Files: the whole install passes; STNW.exe gone and an
// archive overwritten are each named, and the other archives aren't.
void verifyTest(const std::filesystem::path &tmp) {
    makeInstall(tmp);
    test::checkVerifyGameFiles("newworlds", "newworlds", tmp, "STNW.exe", "fedactor.cat", "glblgui.cat");
    // level.dat that lists no missions.
    makeInstall(tmp);
    test::writeFile(tmp / "level.dat", Bytes{'/', '/', '\n'});
    const Error err = findEngine("newworlds")->verifyGameFiles("newworlds", tmp);
    CHECK(err && err.message.find("level.dat") != std::string::npos);
}

// Game Controls in front of the game: its defaults let every event pass;
// an action moved sends the game its own input for it, and what it no
// longer has is held back.
void controlsTest() {
    const auto take = [](Controls &c, const Event &ev) {
        std::vector<Event> out;
        c.event(ev, 1000, out);
        return out;
    };
    const auto bind = [](const char *context, const char *id, const std::vector<std::string> &tokens) {
        input::Action a;
        a.context = context, a.id = id;
        return std::pair(input::bindingKey(a), input::encodeBindings(tokens));
    };
    Controls c;
    std::vector<Event> out;
    c.configure({});
    c.setContext("play", out);
    CHECK(!c.active() && out.empty());
    auto got = take(c, key('r'));
    CHECK(got.size() == 1 && got[0].key == 'r');

    // Research on F5 (R held back); groups' Set on Alt+1; the wheel's zoom
    // in on the middle button; Zoom In at Pointer (Ctrl and the left
    // button) on Z.
    c.configure({bind("play", "research_menu", {"key:F5"}), bind("play", "set_group_1", {"key:Alt+1"}),
                 bind("play", "wheel_in", {"mouse:middle"}), bind("play", "zoom_in_here", {"key:Z"})});
    c.setContext("play", out);
    CHECK(c.active());
    CHECK(take(c, key('r')).empty() && take(c, key('r', 0, EventType::kKeyUp)).empty());
    got = take(c, key(key::kF1 + 4));
    CHECK(got.size() == 1 && got[0].type == EventType::kKeyDown && got[0].key == 'r' && got[0].mods == 0);
    got = take(c, key(key::kF1 + 4, 0, EventType::kKeyUp));
    CHECK(got.size() == 1 && got[0].type == EventType::kKeyUp && got[0].key == 'r');
    got = take(c, key('1', keymod::kAlt));
    CHECK(got.size() == 1 && got[0].key == '1' && got[0].mods == keymod::kCtrl);
    got = take(c, key('1', keymod::kAlt, EventType::kKeyUp));
    CHECK(got.size() == 1 && got[0].type == EventType::kKeyUp && got[0].key == '1');
    got = take(c, key('1', keymod::kCtrl)); // Ctrl+1 no longer sets the group
    CHECK(got.empty() && take(c, key('1', keymod::kCtrl, EventType::kKeyUp)).empty());
    got = take(c, key('1')); // the plain digit is still its own
    CHECK(got.size() == 1 && got[0].key == '1' && got[0].mods == 0);
    take(c, key('1', 0, EventType::kKeyUp));
    got = take(c, mouse(EventType::kMouseDown, 30, 40, MouseButton::kMiddle));
    CHECK(got.size() == 1 && got[0].type == EventType::kMouseWheel && got[0].wheelY == 1);
    got = take(c, key('z'));
    CHECK(got.size() == 1 && got[0].type == EventType::kMouseDown && got[0].button == MouseButton::kLeft &&
          got[0].mods == keymod::kCtrl && got[0].mouseX == 30 && got[0].mouseY == 40);
    // Leaving play lets go of what was held.
    out.clear();
    c.setContext("menus", out);
    CHECK(out.size() == 1 && out[0].type == EventType::kMouseUp && out[0].button == MouseButton::kLeft);
    // Other contexts' inputs are the game's.
    got = take(c, key('r'));
    CHECK(got.size() == 1 && got[0].key == 'r');

    // Every action's id, context and defaults are as Game Controls takes them.
    for (const input::Action &a : controlActions()) {
        CHECK(!a.label.empty() && !a.id.empty());
        for (const std::string &t : a.defaultBindings)
            CHECK(input::validBinding(t));
    }
}

} // namespace

static const reluva::test::Suite kSuite("newworlds.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                            {"verify game files", verifyTest},
                                            {"game controls", [](const std::filesystem::path &) { controlsTest(); }},
                                        });
