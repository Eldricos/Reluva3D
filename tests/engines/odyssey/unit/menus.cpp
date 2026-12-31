// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: a menu's layout read from a GUI file built here,
// where its panel goes in a window, and its controls drawn with pictures
// and a font of a small install's, as docs/engines/odyssey/games/kotor/
// formats/gui.md says the game's are.

#include "common/events.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/game/container_screen.h"
#include "engines/odyssey/game/dialog_screen.h"
#include "engines/odyssey/game/equipment.h"
#include "engines/odyssey/game/ingame_menu.h"
#include "engines/odyssey/game/game.h"
#include "engines/odyssey/game/main_interface.h"
#include "engines/odyssey/game/main_menu.h"
#include "engines/odyssey/game/party_screen.h"
#include "engines/odyssey/game/tutorial_windows.h"
#include "engines/odyssey/gui/message_box.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/game_ini.h"
#include "engines/odyssey/kotor/options.h"
#include "engines/odyssey/kotor/resources.h"

#include "tests/engines/odyssey/fixtures.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace reluva;
using namespace reluva::odyssey;
using namespace reluva::odyssey::testing;

namespace {

void addExtent(GFFStruct &s, int left, int top, int width, int height) {
    GFFStruct &e = s.addStruct("EXTENT", 0);
    e.addInt("LEFT", left);
    e.addInt("TOP", top);
    e.addInt("WIDTH", width);
    e.addInt("HEIGHT", height);
}

GFFStruct &addBorder(GFFStruct &s, const char *label, const char *fill, int dimension) {
    GFFStruct &b = s.addStruct(label, 0);
    b.addResRef("CORNER", "");
    b.addResRef("EDGE", dimension ? "edge" : "");
    b.addResRef("FILL", fill);
    b.addInt("FILLSTYLE", 2);
    b.addInt("DIMENSION", dimension);
    b.addInt("INNEROFFSET", 0);
    b.addFloat3("COLOR", {1, 1, 1});
    b.addByte("PULSING", 0);
    return b;
}

GFF makeLayout() {
    GFF gui("GUI ");
    GFFStruct &root = gui.root();
    root.addInt("CONTROLTYPE", 2);
    root.addString("TAG", "TGuiPanel");
    addExtent(root, 10, 20, 100, 50);
    std::vector<GFFStruct> &controls = root.addList("CONTROLS");
    GFFStruct &button = controls.emplace_back(0);
    button.addInt("CONTROLTYPE", 6);
    button.addInt("ID", 3);
    button.addString("TAG", "BTN_OK");
    addExtent(button, 4, 5, 40, 10);
    addBorder(button, "BORDER", "red", 0);
    addBorder(button, "HILIGHT", "green", 0);
    GFFStruct &text = button.addStruct("TEXT", 0);
    text.addInt("ALIGNMENT", 18);
    text.addResRef("FONT", "font");
    text.addString("TEXT", "AB");
    text.addDword("STRREF", 0xffffffff);
    GFFStruct &list = controls.emplace_back(0);
    list.addInt("CONTROLTYPE", 11);
    list.addString("TAG", "LB_ITEMS");
    addExtent(list, 50, 0, 40, 40);
    GFFStruct &proto = list.addStruct("PROTOITEM", 0);
    proto.addInt("CONTROLTYPE", 4);
    proto.addString("TAG", "PROTOITEM");
    GFFStruct &bar = list.addStruct("SCROLLBAR", 0);
    bar.addInt("CONTROLTYPE", 9);
    GFFStruct &thumb = bar.addStruct("THUMB", 0);
    thumb.addResRef("IMAGE", "bluefill");
    thumb.addInt("ALIGNMENT", 18);
    list.addInt("PADDING", 5);
    // A label with no TEXT's STRREF or ALIGNMENT: its defaults.
    GFFStruct &label = controls.emplace_back(0);
    label.addInt("CONTROLTYPE", 4);
    label.addString("TAG", "LBL_PLAIN");
    label.addStruct("TEXT", 0).addResRef("FONT", "font");
    return gui;
}

void testRead() {
    GUILayout layout;
    CHECK(!layout.read(makeLayout()));
    CHECK(layout.panel().type == 2 && layout.panel().extent.left == 10 && layout.panel().extent.height == 50);
    if (!(layout.controls().size() == 3)) {
        CHECK(layout.controls().size() == 3);
        return;
    }
    const GUIControl &ok = layout.controls()[0];
    CHECK(ok.type == int32_t(GUIControlType::kButton) && ok.id == 3 && ok.tag == "BTN_OK");
    CHECK(ok.extent.left == 4 && ok.extent.top == 5 && ok.extent.width == 40 && ok.extent.height == 10);
    if (!(ok.border && ok.highlight && ok.text)) {
        CHECK(ok.border && ok.highlight && ok.text);
        return;
    }
    CHECK(ok.border->fill == "red" && ok.highlight->fill == "green" && !ok.selected);
    CHECK(ok.text->text == "AB" && ok.text->font == "font" && ok.text->alignment == 18 && !ok.text->color);
    const GUIControl &list = layout.controls()[1];
    if (!(list.protoItem.size() == 1 && list.scrollBar.size() == 1)) {
        CHECK(list.protoItem.size() == 1 && list.scrollBar.size() == 1);
        return;
    }
    CHECK(list.protoItem[0].tag == "PROTOITEM" && list.padding == 5);
    if (!(list.scrollBar[0].thumb)) {
        CHECK(list.scrollBar[0].thumb);
        return;
    }
    CHECK(list.scrollBar[0].thumb->image == "bluefill" && list.scrollBar[0].thumb->alignment == 18);
    const GUIControl &plain = layout.controls()[2];
    CHECK(plain.text && plain.text->strref == 0xffffffff && plain.text->alignment == 0);
    CHECK(layout.find("btn_ok") == &ok && !layout.find("BTN_NONE"));

    GUILayout wrong;
    CHECK(wrong.read(GFF("UTC ")).message == "not a GUI file but UTC ");
    GFF noPanel("GUI ");
    noPanel.root().addInt("CONTROLTYPE", 6);
    CHECK(wrong.read(noPanel).message == "its root isn't a panel but type 6");
}

void testPlace() {
    const GUIExtent box{174, 210, 290, 87};
    const GUIExtent given = placePanel(box, GUIPlacement::kAsGiven, 1024, 768);
    CHECK(given.left == 174 && given.top == 210);
    const GUIExtent centred = placePanel(box, GUIPlacement::kCentred640, 1024, 768);
    CHECK(centred.left == 174 + 192 && centred.top == 210 + 144 && centred.width == 290);
    const GUIExtent own = placePanel(box, GUIPlacement::kCentredBox, 1024, 768);
    CHECK(own.left == 174 + 367 && own.top == 210 + 340);
    // A window smaller than the layout moves it the other way, halved
    // towards zero.
    CHECK(placePanel({0, 0, 640, 480}, GUIPlacement::kCentred640, 639, 479).left == 0);
    CHECK(placePanel({0, 0, 640, 480}, GUIPlacement::kCentred640, 637, 477).top == -1);

    CHECK(mainMenuLayout(800) == "mainmenu8x6" && mainMenuLayout(1024) == "mainmenu10x7");
    CHECK(mainMenuLayout(1280) == "mainmenu12x9" && mainMenuLayout(1600) == "mainmenu16x12");
    CHECK(mainMenuLayout(640) == "mainmenu" && mainMenuLayout(1152) == "mainmenu");
}

void testWindow() {
    using kotor::GameIni;
    auto size = [](const char *text) {
        const WindowSize w = windowSizeOf(GameIni(text));
        return std::to_string(w.width) + "x" + std::to_string(w.height);
    };
    CHECK(size("") == "800x600");
    CHECK(size("[Graphics Options]\r\nWidth=1280\r\nHeight=960\r\n") == "1280x960");
    // Each kept if it's one of the game's, so a width and height of two sizes go together.
    CHECK(size("[Graphics Options]\nWidth=1600\nHeight=768\n") == "1600x768");
    CHECK(size("[Graphics Options]\nWidth=640\nHeight=480\n") == "800x600");
    CHECK(size("[Graphics Options]\nWidth=1024\nHeight=700\n") == "800x600");
    CHECK(size("[Graphics Options]\nWidth=1024\n") == "800x600");
    CHECK(size("[Graphics Options]\nWidth=wide\nHeight=768\n") == "800x600");

    CHECK(std::string(kLogoFilms[0]) == "leclogo" && std::string(kLogoFilms[2]) == "legal");
    CHECK(mainMenuChoiceOf("BTN_NEWGAME") == MainMenuChoice::kNewGame);
    CHECK(mainMenuChoiceOf("btn_exit") == MainMenuChoice::kExit);
    CHECK(mainMenuChoiceOf("BTN_WARP") == MainMenuChoice::kNone && mainMenuChoiceOf("") == MainMenuChoice::kNone);
}

void testControls(const std::filesystem::path &tmp) {
    using namespace kotor;
    CHECK(keymappingKey("action204") == "Action204");
    CHECK(keymappingKey("action280a") == "Action280A");
    CHECK(keyToken(67) == "key:Q" && tokenKey("key:Q") == 67);
    CHECK(keyToken(kFirstKeyCode) == "key:Enter" && keyToken(89).empty() && keyToken(5).empty());
    CHECK(tokenKey("key:CapsLock") == -1 && tokenKey("mouse:left") == -1);
    CHECK(eventKey('q') == 67 && eventKey(key::kReturn) == kFirstKeyCode && eventKey(key::kF1) == tokenKey("key:F1"));
    CHECK(eventKey(key::kKp0 + 4) == tokenKey("key:Keypad4") && eventKey(key::kLCtrl) == tokenKey("key:LeftCtrl"));
    CHECK(eventKey(key::kUnknown) == -1 && eventKey('!') == -1);

    // Only the keys that changed get a line, the file's others kept as they were.
    const std::string plain = "[Game Options]\r\nAutoSave=1\r\n";
    std::vector<KeyCode> keys = controlKeys(GameIni(plain));
    CHECK(withControlKeys(plain, keys) == plain);
    keys[0] = 70;
    const std::string keysWritten = withControlKeys(plain, keys);
    CHECK(keysWritten.rfind(plain, 0) == 0);
    CHECK(controlKeys(GameIni(keysWritten)) == keys);
    CHECK(keysWritten.find(keymappingKey(controlTable()[0].row) + "=70") != std::string::npos);
    for (KeyCode k = 0; k < 100; ++k)
        CHECK(keyToken(k).empty() || tokenKey(keyToken(k)) == k);

    // The defaults, then [Keymapping]'s, read as atoi reads them.
    const std::vector<KeyCode> defaults = controlKeys(GameIni(""));
    CHECK(defaults.size() == controlTable().size() && defaults[0] == 67);
    const std::vector<KeyCode> set = controlKeys(GameIni("[Keymapping]\r\nAction204=55\r\nAction280A= 12x\r\n"));
    CHECK(set[0] == 55 && set[34] == 12 && set[1] == 55);

    // Lines kept; a key replaced in place, added to its section, or in a section of its own.
    const std::string ini =
        "[Game Options]\r\nSubtitles=1\r\n\r\n[Keymapping]\r\nAction204=67\r\n\r\n[Alias]\r\nHD0=.\\\r\n";
    CHECK(withIniValue(ini, "Keymapping", "Action204", "70") ==
          "[Game Options]\r\nSubtitles=1\r\n\r\n[Keymapping]\r\nAction204=70\r\n\r\n[Alias]\r\nHD0=.\\\r\n");
    CHECK(withIniValue(ini, "Keymapping", "Action205", "56") ==
          "[Game Options]\r\nSubtitles=1\r\n\r\n[Keymapping]\r\nAction204=67\r\nAction205=56\r\n\r\n[Alias]\r\n"
          "HD0=.\\\r\n");
    CHECK(withIniValue("[A]\nX=1", "B", "Y", "2") == "[A]\nX=1\n[B]\nY=2\n");
    CHECK(withIniValue("[A]\nX=1", "A", "Y", "2") == "[A]\nX=1\nY=2\n");
    CHECK(withIniValue("", "A", "Y", "2") == "[A]\nY=2\n");

    // The launcher's adapter: one key an action, written only as asked.
    const std::filesystem::path file = tmp / "swkotor.ini";
    { std::ofstream(file, std::ios::binary) << ini; }
    ControlsBindingAdapter adapter(tmp);
    const input::BindingSnapshot before = adapter.readBindings();
    CHECK(before.size() == controlTable().size());
    CHECK(before.at("binding.play.select_previous") == std::vector<std::string>{"key:Q"});
    CHECK(before.at("binding.play.free_look").empty());
    CHECK(!adapter.canApplyBindings(before, {{"binding.play.select_previous", {"key:Q", "key:W"}}}));
    CHECK(!adapter.canApplyBindings(before, {{"binding.play.select_previous", {"pad:GamepadFaceDown"}}}));
    CHECK(!adapter.canApplyBindings(before, {{"binding.play.free_look", {"key:F"}}}));
    CHECK(!adapter.canApplyBindings(before, {{"binding.play.unknown", {"key:F"}}}));
    CHECK(adapter.applyBindings(
        before, {{"binding.play.select_previous", {"key:T"}}, {"binding.play.forward", {"key:UpArrow"}}}));
    std::ifstream in(file, std::ios::binary);
    const std::string written((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(written == "[Game Options]\r\nSubtitles=1\r\n\r\n[Keymapping]\r\nAction204=70\r\nAction280A=9\r\n\r\n"
                     "[Alias]\r\nHD0=.\\\r\n");
    CHECK(adapter.readBindings().at("binding.play.forward") == std::vector<std::string>{"key:UpArrow"});
    // Changed behind its back, it reads nothing and writes nothing.
    { std::ofstream(file, std::ios::binary | std::ios::app) << "[More]\r\n"; }
    CHECK(adapter.readBindings().empty() && !adapter.storageUnchanged());

    const std::vector<input::Action> actions = controlActions();
    CHECK(actions.size() == controlTable().size() && actions[0].defaultBindings == std::vector<std::string>{"key:Q"});
    CHECK(actions[4].defaultBindings.empty());
}

void testOptions() {
    using namespace kotor;
    const GameOptions defaults;
    CHECK(defaults.get("autosave") == 1 && defaults.get("brightness") == 57 && defaults.get("mouse_sensitivity") == 44);
    CHECK(defaults.get("soft_shadows") == 1 && defaults.get("texture_quality") == 0 && defaults.get("nothing") == 0);
    CHECK(optionKeys().size() == 40 && optionKey("music_volume")->key == "Music Volume");
    CHECK(optionKey("eax")->key == "EAX" && GameOptions().get("eax") == 3 && GameOptions().get("force_software") == 0);
    CHECK(optionKey("tooltips")->key == "Enable Tooltips" && GameOptions().get("tooltips") == 1);

    // A switch keeps its number's lowest bit, a byte its lowest 8, as the program reads them.
    const std::string ini = "[Game Options]\r\nAutoSave=2\r\nMouse Sensitivity=300\r\nDifficulty Level=2\r\n\r\n"
                            "[Graphics Options]\r\nShadows=7\r\n";
    GameOptions read{GameIni(ini)};
    CHECK(read.get("autosave") == 0 && read.get("mouse_sensitivity") == 44 && read.get("difficulty") == 2);
    CHECK(read.get("shadows") == 7 && read.get("music_volume") == 85);

    // The menus hold each to its range.
    read.set("difficulty", 5);
    read.set("music_volume", -3);
    CHECK(read.get("difficulty") == 2 && read.get("music_volume") == 0);

    // Only what differs from the file is written, the rest of it kept.
    const GameOptions same{GameIni(GameOptions().writeTo(""))};
    CHECK(same == GameOptions());
    GameOptions changed{GameIni(ini)};
    const std::string full = changed.writeTo(ini);
    CHECK(GameOptions(GameIni(full)) == changed);
    CHECK(changed.writeTo(full) == full);
    changed.set("autosave", 1);
    const std::string after = changed.writeTo(full);
    CHECK(after == full.substr(0, full.find("AutoSave=")) + "AutoSave=1" +
                       full.substr(full.find("AutoSave=") + std::string("AutoSave=2").size()));
}

// An uncompressed 32-bit TGA, its rows from the top, of one colour or with
// a glyph's white in its left `lit` columns.
Bytes makeTGA(int w, int h, std::array<uint8_t, 4> rgba, int lit = -1) {
    Bytes b(18, 0);
    b[2] = 2;
    b[12] = uint8_t(w);
    b[14] = uint8_t(h);
    b[16] = 32;
    b[17] = 0x28; // 8 alpha bits, top row first
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            std::array<uint8_t, 4> c = rgba;
            if (lit >= 0)
                c = x % 8 < lit ? std::array<uint8_t, 4>{255, 255, 255, 255} : std::array<uint8_t, 4>{0, 0, 0, 0};
            b.insert(b.end(), {c[2], c[1], c[0], c[3]});
        }
    return b;
}

const uint8_t *at(const Surface &s, int x, int y) {
    return s.row(y) + x * 4;
}

void testDraw(const std::filesystem::path &tmp) {
    // The key has to list something.
    const std::vector<Res> bif{{"unused", 2017, text("2DA V2.b")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(tmp / "data" / "one.bif", makeBIF(bif, 0));
    writeFile(tmp / "Override" / "red.tga", makeTGA(2, 2, {255, 0, 0, 255}));
    writeFile(tmp / "Override" / "green.tga", makeTGA(2, 2, {0, 255, 0, 255}));
    // A font of two glyphs, 'A' and 'B', each 8 x 8 in a 16 x 8 texture,
    // each lit in its 4 left columns.
    writeFile(tmp / "Override" / "font.tga", makeTGA(16, 8, {}, 4));
    std::string txi = "numchars 256\nfontheight 0.08\nupperleftcoords 256\n";
    for (int i = 0; i < 256; ++i)
        txi += i == 'A' ? "0 1 0\n" : i == 'B' ? "0.5 1 0\n" : "0 0 0\n";
    txi += "lowerrightcoords 256\n";
    for (int i = 0; i < 256; ++i)
        txi += i == 'A' ? "0.5 0 0\n" : i == 'B' ? "1 0 0\n" : "0 0 0\n";
    writeFile(tmp / "Override" / "font.txi", text(txi));
    kotor::Resources resources;
    if (!(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"))) {
        CHECK(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"));
        return;
    }

    GUIPictures pictures(resources);
    const GUIPicture &font = pictures.get("FONT");
    if (!(font.read && font.glyphs.size() == 256)) {
        CHECK(font.read && font.glyphs.size() == 256);
        return;
    }
    CHECK(font.fontHeight == 8 && font.image.w == 16);
    CHECK(!pictures.get("missing").read && !pictures.get("").read);
    GUIPainter painter(pictures, nullptr);
    CHECK(painter.textWidth("font", "AB") == 16 && painter.textWidth("font", "A?") == 8);

    GUILayout layout;
    if (!(!layout.read(makeLayout()))) {
        CHECK(!layout.read(makeLayout()));
        return;
    }
    Surface screen;
    screen.create(640, 480, PixelFormat::kRGBA32);
    painter.draw(screen, layout, GUIPlacement::kAsGiven);
    // The button at the panel's (10, 20) and its own (4, 5): red, 40 x 10.
    CHECK(at(screen, 14, 25)[0] == 255 && at(screen, 14, 25)[1] == 0 && at(screen, 14, 25)[3] == 255);
    CHECK(at(screen, 53, 34)[0] == 255 && at(screen, 54, 34)[3] == 0 && at(screen, 13, 25)[3] == 0);
    // "AB" centred in it, both ways: 16 wide from x 26, 8 high from y 26,
    // white where the glyphs are lit.
    CHECK(at(screen, 26, 26)[1] == 255 && at(screen, 29, 33)[1] == 255 && at(screen, 30, 30)[1] == 0);
    CHECK(at(screen, 34, 30)[1] == 255 && at(screen, 37, 30)[1] == 255 && at(screen, 38, 30)[1] == 0);
    CHECK(at(screen, 26, 25)[1] == 0 && at(screen, 26, 34)[1] == 0);

    // Highlighted, it's drawn in its HILIGHT, and its text's given instead.
    std::map<std::string, GUIControlState> state;
    state["btn_ok"].highlighted = true;
    state["btn_ok"].text = "B";
    screen.create(640, 480, PixelFormat::kRGBA32);
    painter.draw(screen, layout, GUIPlacement::kCentred640, state);
    CHECK(at(screen, 14, 25)[1] == 255 && at(screen, 14, 25)[0] == 0);
    CHECK(at(screen, 30, 30)[0] == 255 && at(screen, 33, 30)[0] == 255 && at(screen, 34, 30)[0] == 0);

    // A scroll bar 10 x 100: its 2 x 2 arrow centred at each end, the track
    // between them 96 long, a list of 10 showing 5 its thumb 5/15 of that.
    GUIControl bar;
    bar.type = int32_t(GUIControlType::kScrollBar);
    bar.extent = {0, 0, 10, 100};
    bar.border = GUIBorder{};
    bar.dir = GUIImage{"red"};
    bar.thumb = GUIImage{"green"};
    screen.create(640, 480, PixelFormat::kRGBA32);
    painter.drawScrollBar(screen, bar, 0, 0, 0, 5, 10);
    CHECK(at(screen, 4, 0)[0] == 255 && at(screen, 5, 1)[0] == 255 && at(screen, 3, 0)[3] == 0);
    CHECK(at(screen, 4, 99)[0] == 255 && at(screen, 4, 98)[0] == 255);
    CHECK(at(screen, 0, 2)[1] == 255 && at(screen, 9, 33)[1] == 255 && at(screen, 0, 34)[3] == 0);
    // At the end of the list, the thumb at the end of the track.
    screen.create(640, 480, PixelFormat::kRGBA32);
    painter.drawScrollBar(screen, bar, 0, 0, 9, 5, 10);
    CHECK(at(screen, 0, 65)[3] == 0 && at(screen, 0, 66)[1] == 255 && at(screen, 0, 97)[1] == 255);
    // DRAWMODE 1: only the arrows that can be used.
    bar.drawMode = 1;
    screen.create(640, 480, PixelFormat::kRGBA32);
    painter.drawScrollBar(screen, bar, 0, 0, 0, 5, 10);
    CHECK(at(screen, 4, 0)[3] == 0 && at(screen, 4, 99)[0] == 255 && at(screen, 0, 10)[3] == 0);
    CHECK(painter.scrollBarArrowAt(bar, 0, 0, 5, 0) == -1 && painter.scrollBarArrowAt(bar, 0, 0, 5, 99) == 1 &&
          painter.scrollBarArrowAt(bar, 0, 0, 5, 50) == 0 && painter.scrollBarArrowAt(bar, 0, 0, 11, 0) == 0);
}

// The 1.0 release's confirm layout's panel, message and buttons; with
// `font`, its message's prototype's text in that font.
GFF makeConfirm(const char *font = nullptr) {
    GFF gui("GUI ");
    GFFStruct &root = gui.root();
    root.addInt("CONTROLTYPE", 2);
    addExtent(root, 174, 210, 290, 87);
    std::vector<GFFStruct> &controls = root.addList("CONTROLS");
    GFFStruct &list = controls.emplace_back(0);
    list.addInt("CONTROLTYPE", 11);
    list.addString("TAG", "LB_MESSAGE");
    addExtent(list, 6, 10, 278, 20);
    list.addInt("PADDING", 2);
    GFFStruct &proto = list.addStruct("PROTOITEM", 0);
    proto.addInt("CONTROLTYPE", 4);
    addExtent(proto, 8, 12, 258, 16);
    if (font) {
        GFFStruct &t = proto.addStruct("TEXT", 0);
        t.addResRef("FONT", font);
        t.addInt("ALIGNMENT", 18);
    }
    for (const auto &[tag, top] : {std::pair{"BTN_OK", 34}, std::pair{"BTN_CANCEL", 58}}) {
        GFFStruct &button = controls.emplace_back(0);
        button.addInt("CONTROLTYPE", 6);
        button.addString("TAG", tag);
        addExtent(button, 94, top, 100, 22);
    }
    return gui;
}

void testMessageBox() {
    GUILayout confirm;
    CHECK(!confirm.read(makeConfirm()));
    MessageBoxPlaces p;
    // A line that fits: one button, the panel 24 shorter about its middle.
    std::vector<int> widths;
    auto one = [&](int width) {
        widths.push_back(width);
        return 1;
    };
    CHECK(!placeMessageBox(confirm, false, false, 16, one, p));
    CHECK(widths.size() == 1 && widths[0] == 258 && p.textWidth == 258);
    CHECK(p.panel.left == 174 && p.panel.top == 222 && p.panel.width == 290 && p.panel.height == 63);
    CHECK(p.ok.left == 95 && p.ok.top == 34 && p.cancel.width == 0 && p.icon.width == 0);
    // Two buttons and an icon: 32 taller, the message under it.
    CHECK(!placeMessageBox(confirm, true, true, 16, one, p));
    CHECK(p.panel.top == 194 && p.panel.height == 119 && p.message.top == 42);
    CHECK(p.ok.top == 66 && p.cancel.top == 90 && p.cancel.left == 95 && p.icon.width == 32);
    // A long message: taller to over 160, wider to 450, then taller.
    auto lines = [](int width) { return 4000 / width; };
    CHECK(!placeMessageBox(confirm, false, false, 16, lines, p));
    CHECK(p.panel.height == 191 && p.message.height == 148 && p.panel.width == 450 && p.panel.left == 94);
    CHECK(p.panel.top == 158 && p.textWidth == 418 && p.ok.top == 162 && p.ok.left == 175);
    // One that never fits stops at 280 with its scroll bar.
    CHECK(!placeMessageBox(confirm, false, false, 16, [](int) { return 100; }, p));
    CHECK(p.panel.width == 450 && p.panel.height == 287);
    GUILayout empty;
    GFF bare("GUI ");
    bare.root().addInt("CONTROLTYPE", 2);
    CHECK(!empty.read(bare));
    CHECK(bool(placeMessageBox(empty, false, false, 16, one, p)));
}

// A party selection layout: nine member toggles in a row of 40 x 40, then
// Accept, Done and Back.
GFF makeParty() {
    GFF gui("GUI ");
    GFFStruct &root = gui.root();
    root.addInt("CONTROLTYPE", 2);
    addExtent(root, 0, 0, 640, 480);
    std::vector<GFFStruct> &controls = root.addList("CONTROLS");
    for (int i = 0; i < 9; ++i) {
        GFFStruct &c = controls.emplace_back(0);
        c.addInt("CONTROLTYPE", 7);
        c.addString("TAG", "BTN_NPC" + std::to_string(i));
        addExtent(c, i * 50, 0, 40, 40);
    }
    for (const auto &[tag, left] :
         {std::pair{"BTN_ACCEPT", 0}, std::pair{"BTN_DONE", 100}, std::pair{"BTN_BACK", 200}}) {
        GFFStruct &c = controls.emplace_back(0);
        c.addInt("CONTROLTYPE", 6);
        c.addString("TAG", tag);
        addExtent(c, left, 100, 80, 20);
    }
    return gui;
}

void testParty(const std::filesystem::path &tmp) {
    const std::vector<Res> bif{{"unused", 2017, text("2DA V2.b")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(tmp / "data" / "one.bif", makeBIF(bif, 0));
    for (const auto &[name, layout] :
         {std::pair{"partyselection", makeParty()}, std::pair{"confirm", makeConfirm("font")}}) {
        std::vector<uint8_t> bytes;
        CHECK(!layout.write(bytes));
        writeFile(tmp / "Override" / (std::string(name) + ".gui"), bytes);
    }
    kotor::Resources resources;
    if (!(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"))) {
        CHECK(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"));
        return;
    }
    GUIPictures pictures(resources);
    GUIPainter painter(pictures, nullptr);
    // Trask in already, Bastila (0) forced, Carth (2) free to come, the rest not available.
    std::array<PartySlot, 9> slots;
    slots[0].available = true;
    slots[0].forced = true;
    slots[2].available = true;
    slots[3].available = true;
    slots[3].chosen = true;
    PartyScreen screen;
    if (!(!screen.open(resources, painter, slots, 640, 480))) {
        CHECK(!screen.open(resources, painter, slots, 640, 480));
        return;
    }
    CHECK(screen.chosen() == std::vector<int>({0, 3}) && screen.selected() == 0);
    auto click = [&](int x, int y, int clicks = 1) {
        Event ev;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.button = MouseButton::kLeft;
        ev.clicks = clicks;
        PartyScreenResult r = PartyScreenResult::kOpen;
        for (const EventType t : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            ev.type = t;
            r = screen.event(ev);
        }
        return r;
    };
    // A forced member can't be taken out; one not available can't come in.
    click(10, 110);
    CHECK(screen.message() == 42406);
    click(320, 270); // the message's OK
    CHECK(screen.message() == 0xffffffff);
    click(60, 10);
    CHECK(screen.selected() == 1);
    click(10, 110);
    CHECK(screen.message() == 42376 && screen.chosen() == std::vector<int>({0, 3}));
    click(320, 270);
    // No room for a third; out with Trask by a double click, and Carth in.
    click(110, 10, 2);
    CHECK(screen.selected() == 2 && screen.chosen() == std::vector<int>({0, 3}));
    click(160, 10, 2);
    CHECK(screen.chosen() == std::vector<int>({0}));
    click(110, 10);
    click(10, 110);
    CHECK(screen.chosen() == std::vector<int>({0, 2}));
    // Back can't leave a forced selection; Done asks, and OK is done.
    click(210, 110);
    CHECK(screen.message() == 42405);
    click(320, 270);
    click(110, 110);
    CHECK(screen.message() == 38328);
    CHECK(click(320, 250) == PartyScreenResult::kDone); // a question's OK, above its Cancel
    // With fewer than two, Done asks more sharply; with none forced, Back leaves.
    slots[0].forced = false;
    CHECK(!screen.open(resources, painter, slots, 640, 480));
    CHECK(screen.chosen() == std::vector<int>({3}) && screen.selected() == 3);
    click(110, 110);
    CHECK(screen.message() == 38329);
    click(320, 280); // Cancel
    CHECK(screen.message() == 0xffffffff && click(210, 110) == PartyScreenResult::kCancelled);
}

void testInterface(const std::filesystem::path &tmp) {
    CHECK(mainInterfaceLayout(800) == "mipc28x6" && mainInterfaceLayout(640) == "mipc28x6");
    CHECK(mainInterfaceLayout(1024) == "mipc210x7" && mainInterfaceLayout(1280) == "mipc212x9");
    CHECK(mainInterfaceLayout(1600) == "mipc216x12");

    const std::vector<Res> bif{{"unused", 2017, text("2DA V2.b")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(tmp / "data" / "one.bif", makeBIF(bif, 0));
    GFF gui("GUI ");
    gui.root().addInt("CONTROLTYPE", 2);
    addExtent(gui.root(), 0, 0, 800, 600);
    std::vector<GFFStruct> &controls = gui.root().addList("CONTROLS");
    for (const char *tag : {"BTN_EQU", "LBL_CHAR1", "LBL_CHAR2", "PB_VIT3", "LBL_PLOTXP", "BTN_TARGET0"}) {
        GFFStruct &c = controls.emplace_back(0);
        c.addInt("CONTROLTYPE", tag[0] == 'B' ? 6 : 4);
        c.addString("TAG", tag);
        addExtent(c, 0, 0, 32, 32);
    }
    std::vector<uint8_t> bytes;
    CHECK(!gui.write(bytes));
    writeFile(tmp / "Override" / "mipc28x6.gui", bytes);
    kotor::Resources resources;
    if (!(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"))) {
        CHECK(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"));
        return;
    }
    GUIPictures pictures(resources);
    GUIPainter painter(pictures, nullptr);
    MainInterface ui;
    CHECK(!ui.open(resources, painter, 800, 600) && ui.layoutName() == "mipc28x6");
    CHECK(bool(ui.open(resources, painter, 1024, 768)));
    CHECK(!ui.open(resources, painter, 800, 600));
    // A member's place only with someone in it; the notices and targets hidden.
    ui.setParty({{"po_pmain"}});
    CHECK(ui.shown("BTN_EQU") && ui.shown("lbl_char1") && !ui.shown("LBL_CHAR2") && !ui.shown("PB_VIT3"));
    CHECK(!ui.shown("LBL_PLOTXP") && !ui.shown("BTN_TARGET0"));
    ui.setParty({{"po_pmain"}, {"po_ptrask"}, {"po_pcarth"}});
    CHECK(ui.shown("LBL_CHAR2") && ui.shown("PB_VIT3"));
    // Its buttons take the pointer from the area.
    Event ev;
    ev.type = EventType::kMouseDown;
    ev.mouseX = 10;
    ev.mouseY = 10;
    CHECK(ui.event(ev));
    ev.mouseX = 100;
    CHECK(!ui.event(ev));
}

// A container layout: a list of rows 30 high from (20, 40) in a box 100
// high, so three fit, then Get Items and Close.
GFF makeContainer() {
    GFF gui("GUI ");
    GFFStruct &root = gui.root();
    root.addInt("CONTROLTYPE", 2);
    addExtent(root, 0, 0, 640, 480);
    std::vector<GFFStruct> &controls = root.addList("CONTROLS");
    GFFStruct &list = controls.emplace_back(0);
    list.addInt("CONTROLTYPE", 11);
    list.addString("TAG", "LB_ITEMS");
    addExtent(list, 0, 40, 300, 100);
    GFFStruct &proto = list.addStruct("PROTOITEM", 0);
    proto.addInt("CONTROLTYPE", 5);
    proto.addString("TAG", "PROTOITEM");
    addExtent(proto, 20, 40, 200, 30);
    for (const auto &[tag, top] : {std::pair{"BTN_OK", 200}, std::pair{"BTN_CANCEL", 230}}) {
        GFFStruct &c = controls.emplace_back(0);
        c.addInt("CONTROLTYPE", 6);
        c.addString("TAG", tag);
        addExtent(c, 0, top, 100, 20);
    }
    return gui;
}

void testContainer(const std::filesystem::path &tmp) {
    // The footlocker's: a medpac's model variation, clothing's texture variation.
    CHECK(itemIcon("I_MedEqpmnt", 0, false, 2, 1) == "ii_medeqpmnt_002");
    CHECK(itemIcon("a_cloths", 1, false, 7, 1) == "ia_cloths_001");
    CHECK(itemIcon("w_Shortswrd", 0, false, 1, 3) == "iw_shortswrd_001");
    CHECK(itemIcon("a_robe", 1, true, 1, 12) == "ia_robe_m_012");

    const std::vector<Res> bif{{"unused", 2017, text("2DA V2.b")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(tmp / "data" / "one.bif", makeBIF(bif, 0));
    std::vector<uint8_t> bytes;
    CHECK(!makeContainer().write(bytes));
    writeFile(tmp / "Override" / "container.gui", bytes);
    kotor::Resources resources;
    if (!(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"))) {
        CHECK(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"));
        return;
    }
    GUIPictures pictures(resources);
    GUIPainter painter(pictures, nullptr);
    ContainerScreen screen;
    const std::vector<ContainerItem> four{{"Medpac", "ii_medeqpmnt_002"},
                                          {"Medpac", "ii_medeqpmnt_002"},
                                          {"Clothing", "ia_cloths_001"},
                                          {"Short Sword", "iw_shortswrd_001"}};
    if (!(!screen.open(resources, painter, "Footlocker", four, 640, 480))) {
        CHECK(!screen.open(resources, painter, "Footlocker", four, 640, 480));
        return;
    }
    CHECK(screen.title() == "Footlocker" && screen.items().size() == 4 && screen.rowsShown() == 3);
    auto click = [&](int x, int y) {
        Event ev;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.button = MouseButton::kLeft;
        ContainerResult r = ContainerResult::kOpen;
        for (const EventType t : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            ev.type = t;
            r = screen.event(ev);
        }
        return r;
    };
    // A row, and the empty panel, do nothing; Get Items takes, Close closes.
    CHECK(click(50, 75) == ContainerResult::kOpen && click(400, 400) == ContainerResult::kOpen);
    CHECK(click(10, 210) == ContainerResult::kTake);
    CHECK(click(10, 240) == ContainerResult::kClosed);
    Event esc;
    esc.type = EventType::kKeyDown;
    esc.key = key::kEscape;
    CHECK(screen.event(esc) == ContainerResult::kClosed);
    Surface overlay;
    overlay.create(640, 480, PixelFormat::kRGBA32);
    screen.draw(overlay);
}

// dialog.gui's shape: its panel at (48, 378), the line and the replies'
// list both at its corner, the list's rows 16 in.
GFF makeDialog() {
    GFF gui("GUI ");
    GFFStruct &root = gui.root();
    root.addInt("CONTROLTYPE", 2);
    addExtent(root, 48, 378, 544, 100);
    std::vector<GFFStruct> &controls = root.addList("CONTROLS");
    GFFStruct &message = controls.emplace_back(0);
    message.addInt("CONTROLTYPE", 4);
    message.addString("TAG", "LBL_MESSAGE");
    addExtent(message, 0, 0, 544, 100);
    GFFStruct &mt = message.addStruct("TEXT", 0);
    mt.addResRef("FONT", "font");
    mt.addInt("ALIGNMENT", 10);
    GFFStruct &list = controls.emplace_back(0);
    list.addInt("CONTROLTYPE", 11);
    list.addString("TAG", "LB_REPLIES");
    addExtent(list, 0, 0, 544, 98);
    GFFStruct &proto = list.addStruct("PROTOITEM", 0);
    proto.addInt("CONTROLTYPE", 4);
    proto.addString("TAG", "PROTOITEM");
    addExtent(proto, 16, 0, 528, 19);
    GFFStruct &pt = proto.addStruct("TEXT", 0);
    pt.addResRef("FONT", "font");
    pt.addInt("ALIGNMENT", 9);
    return gui;
}

// computer.gui's shape: a panel of 640 x 480, the line's list over the
// replies', each row 19 in.
GFF makeComputer() {
    GFF gui("GUI ");
    GFFStruct &root = gui.root();
    root.addInt("CONTROLTYPE", 2);
    addExtent(root, 0, 0, 640, 480);
    std::vector<GFFStruct> &controls = root.addList("CONTROLS");
    for (const auto &[tag, top, height, row] :
         {std::tuple{"LB_MESSAGE", 50, 120, 28}, std::tuple{"LB_REPLIES", 174, 112, 19}}) {
        GFFStruct &list = controls.emplace_back(0);
        list.addInt("CONTROLTYPE", 11);
        list.addString("TAG", tag);
        addExtent(list, 112, top, 414, height);
        GFFStruct &proto = list.addStruct("PROTOITEM", 0);
        proto.addInt("CONTROLTYPE", 4);
        proto.addString("TAG", "PROTOITEM");
        addExtent(proto, 131, top + 3, 392, row);
        GFFStruct &pt = proto.addStruct("TEXT", 0);
        pt.addResRef("FONT", "font");
        pt.addInt("ALIGNMENT", 9);
    }
    return gui;
}

void testDialog(const std::filesystem::path &tmp) {
    const std::vector<Res> bif{{"unused", 2017, text("2DA V2.b")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(tmp / "data" / "one.bif", makeBIF(bif, 0));
    std::vector<uint8_t> bytes;
    CHECK(!makeDialog().write(bytes));
    writeFile(tmp / "Override" / "dialog.gui", bytes);
    CHECK(!makeComputer().write(bytes));
    writeFile(tmp / "Override" / "computer.gui", bytes);
    kotor::Resources resources;
    if (!(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"))) {
        CHECK(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"));
        return;
    }
    GUIPictures pictures(resources);
    GUIPainter painter(pictures, nullptr);
    DialogScreen screen;
    if (!(!screen.open(resources, painter, 800, 600))) {
        CHECK(!screen.open(resources, painter, 800, 600));
        return;
    }
    // As the original at 800 x 600: 342 rows of the area between bars of
    // 129, the panel at the bottom bar's top and the layout's left from
    // each side.
    CHECK(screen.viewHeight() == 342 && screen.barHeight() == 129);
    const GUIExtent p = screen.panel();
    CHECK(p.left == 48 && p.top == 471 && p.width == 704 && p.height == 100);

    Event key;
    key.type = EventType::kKeyDown;
    auto press = [&](uint32_t k) {
        key.key = k;
        return screen.event(key);
    };
    screen.setLine("Hurry up", {"1. Who are you?", "2. The Endar Spire?"});
    Event move;
    move.type = EventType::kMouseMove;
    CHECK(screen.event(move) == DialogResult::kNone && !screen.showingReplies());
    // Before its replies show, a key ends the line, and gives none.
    CHECK(press('1') == DialogResult::kSkip && screen.chosen() == -1);
    screen.showReplies();
    CHECK(screen.highlighted() == 0);
    CHECK(press('3') == DialogResult::kNone);
    CHECK(press('2') == DialogResult::kChosen && screen.chosen() == 1);
    CHECK(press(key::kDown) == DialogResult::kNone && screen.highlighted() == 1);
    CHECK(press(key::kDown) == DialogResult::kNone && screen.highlighted() == 1);
    CHECK(press(key::kUp) == DialogResult::kNone && press(key::kReturn) == DialogResult::kChosen &&
          screen.chosen() == 0);

    // The bars are black and opaque; the area between them is left.
    Surface overlay;
    overlay.create(800, 600, PixelFormat::kRGBA32);
    screen.draw(overlay);
    auto alpha = [&](int y) { return overlay.pixels[size_t(y) * size_t(overlay.pitch) + 3]; };
    CHECK(alpha(0) == 255 && alpha(128) == 255 && alpha(129) == 0 && alpha(470) == 0 && alpha(471) == 255 &&
          alpha(599) == 255);

    // A computer's screen draws no bars, and takes its replies as the bars
    // do once they show.
    screen.setComputer(true);
    CHECK(screen.computer());
    screen.setLine("Access granted", {"1. Open the doors", "2. Log off"});
    CHECK(!screen.showingReplies());
    screen.showReplies();
    CHECK(press(key::kDown) == DialogResult::kNone && press(key::kReturn) == DialogResult::kChosen &&
          screen.chosen() == 1);
    Surface computer;
    computer.create(800, 600, PixelFormat::kRGBA32);
    screen.draw(computer);
    CHECK(computer.pixels[3] == 0 && computer.pixels[size_t(599) * size_t(computer.pitch) + 3] == 0);
    screen.setComputer(false);
    CHECK(!screen.computer());
}

// Three rows: one of two messages with an icon, one of none, one of one.
void testTutorialWindows(const std::filesystem::path &tmp) {
    const std::vector<Res> bif{{"unused", 2017, text("2DA V2.b")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(tmp / "data" / "one.bif", makeBIF(bif, 0));
    writeFile(tmp / "Override" / "tutorial.2da", text("2DA V2.0\n\nlabel message0 message1 icon\n"
                                                      "0 Two 100 101 lbl_icn\n1 None **** **** ****\n"
                                                      "2 One 102 **** ****\n"));
    std::vector<uint8_t> bytes;
    CHECK(!makeConfirm("font").write(bytes));
    writeFile(tmp / "Override" / "confirm.gui", bytes);
    kotor::Resources resources;
    if (!(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"))) {
        CHECK(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"));
        return;
    }
    GUIPictures pictures(resources);
    GUIPainter painter(pictures, nullptr);
    TutorialWindows windows;
    if (!(!windows.open(resources, painter, 640, 480))) {
        CHECK(!windows.open(resources, painter, 640, 480));
        return;
    }
    // A row with no message, or past the table, shows nothing.
    CHECK(!windows.show(1) && !windows.show(3) && !windows.show(-1) && !windows.isOpen());
    CHECK(windows.show(0) && windows.row() == 0 && windows.message() == 0);
    // None other while one is up.
    CHECK(!windows.show(2));
    Event esc;
    esc.type = EventType::kKeyDown;
    esc.key = key::kEscape;
    windows.event(esc);
    CHECK(windows.isOpen() && windows.message() == 1);
    Surface overlay;
    overlay.create(640, 480, PixelFormat::kRGBA32);
    windows.draw(overlay);
    windows.event(esc);
    CHECK(!windows.isOpen());
    // Each once; kept as shown for the next module.
    CHECK(!windows.show(0) && windows.shownRows()[0] && !windows.shownRows()[2]);
    TutorialWindows next;
    CHECK(!next.open(resources, painter, 640, 480));
    next.setShownRows(windows.shownRows());
    CHECK(!next.show(0) && next.show(2));
    // With the option off, none shows.
    TutorialWindows off;
    CHECK(!off.open(resources, painter, 640, 480));
    off.setPopups(false);
    CHECK(!off.show(2));
}

// Controls of a layout for 640 x 480: each a tag, its type, and its box.
GFF makeBare(const std::vector<std::tuple<const char *, int, GUIExtent>> &controls, int height = 480) {
    GFF gui("GUI ");
    GFFStruct &root = gui.root();
    root.addInt("CONTROLTYPE", 2);
    addExtent(root, 0, 0, 640, height);
    std::vector<GFFStruct> &list = root.addList("CONTROLS");
    for (const auto &[tag, type, e] : controls) {
        GFFStruct &c = list.emplace_back(0);
        c.addInt("CONTROLTYPE", type);
        c.addString("TAG", tag);
        addExtent(c, e.left, e.top, e.width, e.height);
    }
    return gui;
}

// The map's menus: Up and Down go round the notes, Exit and Escape close,
// the inventory's tab shows its items and the map's the map again, the
// messages' tab its two lists in turn, and the other tabs do nothing yet.
void testMapMenu(const std::filesystem::path &tmp) {
    const std::vector<Res> bif{{"unused", 2017, text("2DA V2.b")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\one.bif", bif}}));
    writeFile(tmp / "data" / "one.bif", makeBIF(bif, 0));
    std::vector<uint8_t> bytes;
    CHECK(!makeBare({{"LBLH_MAP", 4, {443, 32, 64, 64}},
                     {"BTN_EQU", 6, {77, 43, 52, 40}},
                     {"BTN_INV", 6, {141, 43, 52, 40}},
                     {"BTN_EQU", 6, {13, 43, 52, 40}},
                     {"BTN_MAP", 6, {446, 43, 52, 40}},
                     {"BTN_MSG", 6, {317, 43, 52, 40}},
                     {"BTN_JOU", 6, {381, 43, 52, 40}}},
                    86)
               .write(bytes));
    writeFile(tmp / "Override" / "top.gui", bytes);
    bytes.clear();
    // journal.gui's shape: its list's rows 39 high from (75, 120), and the
    // two buttons under it.
    GFF journal("GUI ");
    {
        GFF &gui = journal;
        GFFStruct &root = gui.root();
        root.addInt("CONTROLTYPE", 2);
        addExtent(root, 0, 0, 640, 480);
        std::vector<GFFStruct> &controls = root.addList("CONTROLS");
        for (const auto &[tag, e] : {std::pair{"BTN_SWAPTEXT", GUIExtent{321, 378, 218, 27}},
                                     std::pair{"BTN_SORT", GUIExtent{113, 410, 279, 28}}}) {
            GFFStruct &c = controls.emplace_back(0);
            c.addInt("CONTROLTYPE", 6);
            c.addString("TAG", tag);
            addExtent(c, e.left, e.top, e.width, e.height);
        }
        GFFStruct &list = controls.emplace_back(0);
        list.addInt("CONTROLTYPE", 11);
        list.addString("TAG", "LB_ITEMS");
        addExtent(list, 54, 115, 269, 261);
        GFFStruct &proto = list.addStruct("PROTOITEM", 0);
        proto.addInt("CONTROLTYPE", 6);
        proto.addString("TAG", "PROTOITEM");
        addExtent(proto, 75, 120, 243, 39);
    }
    CHECK(!journal.write(bytes));
    writeFile(tmp / "Override" / "journal.gui", bytes);
    bytes.clear();
    CHECK(!makeBare({{"LB_MESSAGES", 11, {48, 114, 544, 289}},
                     {"LB_DIALOG", 11, {48, 114, 544, 289}},
                     {"BTN_SHOW", 6, {113, 410, 279, 28}}})
               .write(bytes));
    writeFile(tmp / "Override" / "messages.gui", bytes);
    bytes.clear();
    CHECK(!makeBare({{"LBL_Map", 4, {95, 118, 440, 256}},
                     {"LBL_MapNote", 4, {90, 376, 460, 33}},
                     {"BTN_UP", 6, {70, 382, 20, 20}},
                     {"BTN_DOWN", 6, {551, 382, 20, 20}},
                     {"BTN_EXIT", 6, {393, 410, 146, 28}}})
               .write(bytes));
    writeFile(tmp / "Override" / "map.gui", bytes);
    // The inventory's list, its rows 50 high from (75, 116), one under the other.
    GFF inventory("GUI ");
    GFFStruct &top = inventory.root();
    top.addInt("CONTROLTYPE", 2);
    addExtent(top, 0, 0, 640, 480);
    GFFStruct &items = top.addList("CONTROLS").emplace_back(0);
    items.addInt("CONTROLTYPE", 11);
    items.addString("TAG", "LB_ITEMS");
    addExtent(items, 55, 112, 269, 294);
    GFFStruct &proto = items.addStruct("PROTOITEM", 0);
    proto.addInt("CONTROLTYPE", 6);
    proto.addString("TAG", "PROTOITEM");
    addExtent(proto, 75, 116, 245, 50);
    bytes.clear();
    CHECK(!inventory.write(bytes));
    writeFile(tmp / "Override" / "inventory.gui", bytes);
    // The equipment's: the body's slot, Equip, and the same list.
    GFF equip("GUI ");
    GFFStruct &whole = equip.root();
    whole.addInt("CONTROLTYPE", 2);
    addExtent(whole, 0, 0, 640, 480);
    std::vector<GFFStruct> &parts = whole.addList("CONTROLS");
    for (const auto &[tag, type, e] :
         std::vector<std::tuple<const char *, int, GUIExtent>>{{"BTN_INV_BODY", 6, {207, 182, 64, 64}},
                                                               {"LBL_INV_BODY", 4, {207, 182, 64, 64}},
                                                               {"BTN_EQUIP", 6, {247, 410, 146, 28}},
                                                               {"LB_ITEMS", 11, {316, 112, 270, 294}}}) {
        GFFStruct &c = parts.emplace_back(0);
        c.addInt("CONTROLTYPE", type);
        c.addString("TAG", tag);
        addExtent(c, e.left, e.top, e.width, e.height);
        if (type == 11) {
            GFFStruct &row = c.addStruct("PROTOITEM", 0);
            row.addInt("CONTROLTYPE", 6);
            row.addString("TAG", "PROTOITEM");
            addExtent(row, 320, 116, 246, 52);
        }
    }
    bytes.clear();
    CHECK(!equip.write(bytes));
    writeFile(tmp / "Override" / "equip.gui", bytes);
    kotor::Resources resources;
    if (!(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"))) {
        CHECK(!resources.open(tmp, "[Alias]\r\nHD0=.\\\r\nOVERRIDE=.\\Override\r\n"));
        return;
    }
    GUIPictures pictures(resources);
    GUIPainter painter(pictures, nullptr);
    InGameMenu menu;
    MapView view;
    view.areaName = "Command Module";
    view.leader = std::array<float, 2>{48, 82};
    view.notes = {{"Bridge", {406, 130}}, {"Escape Pod Access", {311, 156}}, {"Quarters", {48, 82}}};
    InventoryView things;
    things.items = {{"Medpac", "ii_medeqpmnt_002", "Heals."}, {"Short Sword", "iw_shortswrd_001", ""}};
    // At 800 x 600, everything 80 across and 60 down.
    EquipmentView wearing;
    wearing.items = {{"Clothing", "ia_cloths_001", "Plain.", "0x00002"},
                     {"Short Sword", "iw_shortswrd_001", "", "0x00030"},
                     {"Medpac", "ii_medeqpmnt_002", "", ""}};
    wearing.names[1] = "Body";
    if (!(!menu.open(resources, painter, view, things, wearing, MenuPage::kMap, 800, 600))) {
        CHECK(!menu.open(resources, painter, view, things, wearing, MenuPage::kMap, 800, 600));
        return;
    }
    CHECK(menu.note() == 0 && menu.map().notes.size() == 3);
    CHECK(menu.page() == MenuPage::kMap && menu.selected() == 0 && menu.inventory().items.size() == 2);
    auto click = [&](int x, int y) {
        Event ev;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.button = MouseButton::kLeft;
        MenuResult r = MenuResult::kOpen;
        for (const EventType t : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            ev.type = t;
            r = menu.event(ev);
        }
        return r;
    };
    CHECK(click(80 + 80, 60 + 390) == MenuResult::kOpen && menu.note() == 2);
    CHECK(click(80 + 560, 60 + 390) == MenuResult::kOpen && menu.note() == 0);
    CHECK(click(80 + 100, 60 + 60) == MenuResult::kOpen && menu.note() == 0);
    Surface overlay;
    overlay.create(800, 600, PixelFormat::kRGBA32);
    menu.draw(overlay);
    // The inventory's tab, then its second row; Up does nothing there.
    CHECK(click(80 + 160, 60 + 60) == MenuResult::kOpen && menu.page() == MenuPage::kInventory);
    CHECK(click(80 + 200, 60 + 116 + 50 + 10) == MenuResult::kOpen && menu.selected() == 1);
    CHECK(click(80 + 200, 60 + 116 + 2 * 50 + 10) == MenuResult::kOpen && menu.selected() == 1);
    CHECK(click(80 + 80, 60 + 390) == MenuResult::kOpen && menu.note() == 0);
    menu.draw(overlay);
    CHECK(click(80 + 470, 60 + 60) == MenuResult::kOpen && menu.page() == MenuPage::kMap);
    // The equipment: no slot chosen, Equip does nothing; the body's slot
    // lists the clothing alone, and Equip asks for it.
    CHECK(click(80 + 30, 60 + 60) == MenuResult::kOpen && menu.page() == MenuPage::kEquipment);
    CHECK(menu.slot() == -1 && menu.fitting().empty() && !menu.equipping());
    CHECK(click(80 + 300, 60 + 420) == MenuResult::kOpen);
    CHECK(click(80 + 230, 60 + 200) == MenuResult::kOpen && menu.slot() == 1);
    CHECK(menu.fitting() == std::vector<size_t>{0});
    menu.draw(overlay);
    CHECK(click(80 + 300, 60 + 420) == MenuResult::kEquip);
    CHECK(menu.equipping() && menu.equipping()->first == 1 && menu.equipping()->second == 0);
    EquipmentView worn = wearing;
    worn.worn[1] = worn.items[0];
    worn.items.erase(worn.items.begin());
    menu.setEquipment(worn);
    CHECK(menu.slot() == 1 && menu.fitting().empty() && !menu.equipping());
    menu.draw(overlay);
    // The messages: what's been said first, then the feedback by Show.
    menu.setMessages({{"Acquired Item: Medpac"}, {}, "Show Feedback", "Show Dialog"});
    CHECK(click(80 + 340, 60 + 60) == MenuResult::kOpen && menu.page() == MenuPage::kMessages);
    CHECK(!menu.showingFeedback() && menu.messages().feedback.size() == 1);
    CHECK(click(80 + 200, 60 + 420) == MenuResult::kOpen && menu.showingFeedback());
    menu.draw(overlay);
    // The journal: the active quests first, in the order met; a click on a
    // row selects it; the sort goes by name, then priority; the swap shows
    // the finished.
    JournalView quests;
    quests.quests = {{"Zebra", "a", false, 3, 2},
                     {"Attack", "b", false, 1, -1},
                     {"Done", "c", true, 0, 0},
                     {"Middle", "d", false, 1, 0}};
    quests.sorts = {"by Order Received", "by Name", "by Priority", "by Planet"};
    menu.setJournal(quests);
    CHECK(click(80 + 400, 60 + 60) == MenuResult::kOpen && menu.page() == MenuPage::kJournal);
    CHECK(!menu.showingCompleted() && menu.journalShown() == std::vector<size_t>({0, 1, 3}) && menu.quest() == 0);
    CHECK(click(80 + 100, 60 + 120 + 39 + 5) == MenuResult::kOpen && menu.quest() == 1);
    CHECK(click(80 + 200, 60 + 420) == MenuResult::kOpen && menu.journalSort() == 1);
    CHECK(menu.journalShown() == std::vector<size_t>({1, 3, 0}) && menu.quest() == 0);
    CHECK(click(80 + 200, 60 + 420) == MenuResult::kOpen && menu.journalShown() == std::vector<size_t>({1, 3, 0}));
    CHECK(click(80 + 200, 60 + 420) == MenuResult::kOpen && menu.journalShown() == std::vector<size_t>({3, 0, 1}));
    CHECK(click(80 + 200, 60 + 420) == MenuResult::kOpen && menu.journalSort() == 0);
    menu.draw(overlay);
    CHECK(click(80 + 400, 60 + 390) == MenuResult::kOpen && menu.showingCompleted());
    CHECK(menu.journalShown() == std::vector<size_t>({2}) && menu.quest() == 0);
    menu.draw(overlay);
    CHECK(click(80 + 470, 60 + 60) == MenuResult::kOpen && menu.page() == MenuPage::kMap);
    CHECK(click(80 + 400, 60 + 420) == MenuResult::kClosed);
    Event esc;
    esc.type = EventType::kKeyDown;
    esc.key = key::kEscape;
    CHECK(menu.event(esc) == MenuResult::kClosed);
    // With no notes, none is shown, and Up and Down do nothing.
    InGameMenu bare;
    CHECK(!bare.open(resources, painter, MapView{}, InventoryView{}, EquipmentView{}, MenuPage::kInventory, 640, 480));
    CHECK(bare.note() == -1 && bare.selected() == -1 && bare.page() == MenuPage::kInventory);
}

// The slots by the program's table, and an item's by its equipableslots.
void testSlots() {
    CHECK(equipmentSlots().size() == 9);
    const EquipmentSlot *body = equipmentSlot("inv_body");
    CHECK(body && body->slot == 1 && body->name == 31380 && std::string(body->picture) == "armor");
    CHECK(equipmentSlot("INV_WEAP_L") && equipmentSlot("INV_WEAP_L")->slot == 5);
    CHECK(!equipmentSlot("inv_feet"));
    CHECK(fitsSlot("0x00002", 1) && !fitsSlot("0x00002", 0));
    CHECK(fitsSlot("0x00030", 4) && fitsSlot("0x00030", 5) && !fitsSlot("0x00030", 1));
    CHECK(fitsSlot("0x00180", 7) && fitsSlot("0x00180", 8));
    CHECK(!fitsSlot("", 1) && !fitsSlot("0x00002", -1) && !fitsSlot("0x00002", 40));
}

} // namespace

static const reluva::test::Suite kSuite("odyssey.unit.menus",
                                        {
                                            {"layout", [](const std::filesystem::path &) { testRead(); }},
                                            {"placement", [](const std::filesystem::path &) { testPlace(); }},
                                            {"window", [](const std::filesystem::path &) { testWindow(); }},
                                            {"controls", testControls},
                                            {"options", [](const std::filesystem::path &) { testOptions(); }},
                                            {"drawing", testDraw},
                                            {"message box", [](const std::filesystem::path &) { testMessageBox(); }},
                                            {"party selection", testParty},
                                            {"main interface", testInterface},
                                            {"container", testContainer},
                                            {"dialog", testDialog},
                                            {"tutorial windows", testTutorialWindows},
                                            {"map menu", testMapMenu},
                                            {"equipment slots", [](const std::filesystem::path &) { testSlots(); }},
                                        });
