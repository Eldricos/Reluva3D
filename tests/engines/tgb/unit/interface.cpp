// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The screen: that controls tell the scripts what they do in the original
// program, whose log is in data/scripts/, and where things are drawn.

#include "common/stream.h"
#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/interface/markup.h"
#include "engines/tgb/program.h"

#include "tests/engines/tgb/game_writer.h"
#include "tests/support/test.h"

#include <cstring>
#include <sstream>

using namespace reluva;
using namespace reluva::tgb;
using tgb::test::Bytes;

namespace {

namespace stdfs = std::filesystem;

const char *const kKeyText = "made up";

// A program with a game folder of its own, someone at its keys and mouse, and what it logs.
class Played {
public:
    explicit Played(const stdfs::path &tmp) : _tmp(tmp) {
        add("common/data/fonts/Test 12 (ansi).uft", tgb::test::writeFont());
        stdfs::create_directories(tmp / "game/ghost_hunter"); // which is looked for when it's named
        ProgramOptions options;
        options.game = tmp / "game";
        options.written = tmp / "written";
        options.key = crypto::sha256(reinterpret_cast<const uint8_t *>(kKeyText), std::strlen(kKeyText));
        options.host.log = [this](Machine::Tone, const std::string &line) { log += line + "\n"; };
        program = std::make_unique<Program>(std::move(options));
        _screen.create(kScreenWidth, kScreenHeight, PixelFormat::kRGBA32);
        run("setModPaths(\"common;ghost_hunter\"); $Gui::fontCacheDirectory = \"common/data/fonts\";"
            "createCanvas(\"Test\"); new GuiControlProfile(GuiDefaultProfile) { fontType = \"Test\"; fontSize = 12; };"
            "new GuiControlProfile(Back) { opaque = 1; fillColor = \"10 20 30\"; };"
            "new GuiControl(Page) { profile = Back; };");
    }

    void add(const std::string &name, const Bytes &file) const {
        const stdfs::path path = _tmp / "game" / name;
        stdfs::create_directories(path.parent_path());
        CHECK(writeFile(path, file));
    }
    std::string run(const std::string &text) const { return program->machine().evaluate(text); }

    void wait(uint32_t milliseconds) {
        constexpr uint32_t kFrame = 20;
        for (uint32_t passed = 0; passed < milliseconds; passed += kFrame) {
            program->advance(kFrame);
            program->draw(_screen);
        }
    }
    Colour at(int x, int y) {
        program->draw(_screen);
        const uint8_t *const pixel = _screen.row(y) + ptrdiff_t(x) * 4;
        return {pixel[0], pixel[1], pixel[2], pixel[3]};
    }

    void mouse(EventType type, int clicks = 1) const {
        Event event;
        event.type = type;
        event.mouseX = _x;
        event.mouseY = _y;
        event.clicks = clicks;
        event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
        program->handle(event);
    }
    void move(int x, int y) {
        _x = x;
        _y = y;
        mouse(EventType::kMouseMove);
    }
    void key(uint32_t key, uint16_t modifiers = 0) const {
        for (const EventType type : {EventType::kKeyDown, EventType::kKeyUp}) {
            Event event;
            event.type = type;
            event.key = key;
            event.mods = modifiers;
            program->handle(event);
        }
    }
    void type(const std::string &text) const {
        for (const char character : text) {
            Event event;
            event.type = EventType::kTextInput;
            event.text[0] = character;
            program->handle(event);
        }
    }

    /** One of xdotool's lines, those of controls.cs. */
    void step(const std::string &line) {
        static const std::map<std::string, uint32_t> kKeys = {
            {"Left", key::kLeft},     {"BackSpace", key::kBackspace}, {"Home", key::kHome}, {"Delete", key::kDelete},
            {"End", key::kEnd},       {"Return", key::kReturn},       {"Tab", key::kTab},   {"shift+Tab", key::kTab},
            {"Escape", key::kEscape},
        };
        std::istringstream words(line);
        std::string what;
        std::string value;
        words >> what >> value;
        if (what == "mousemove") {
            int y = 0;
            words >> y;
            move(std::stoi(value), y);
        } else if (what == "mousedown") {
            mouse(EventType::kMouseDown);
        } else if (what == "mouseup") {
            mouse(EventType::kMouseUp);
        } else if (what == "click") {
            for (int click = 1; click <= (value == "--repeat" ? 2 : 1); click++) {
                mouse(EventType::kMouseDown, click);
                mouse(EventType::kMouseUp, click);
            }
        } else if (what == "type") {
            type(value);
        } else if (what == "key") {
            key(kKeys.at(value), value.starts_with("shift") ? keymod::kShift : uint16_t(0));
        }
    }

    std::unique_ptr<Program> program;
    std::string log;

private:
    stdfs::path _tmp;
    Surface _screen;
    int _x = 0;
    int _y = 0;
};

std::string readText(const stdfs::path &path) {
    std::vector<uint8_t> file;
    CHECK(readFile(path, file));
    std::string text(file.begin(), file.end());
    std::erase(text, '\r'); // as Git may have added
    return text;
}

void testAsProgram(const stdfs::path &tmp) {
    const stdfs::path data = RELUVA_SOURCE_DIR "/tests/engines/tgb/data/scripts";
    Played played(tmp);
    const std::string text = readText(data / "controls.cs");
    played.add("ghost_hunter/controls.cs", Bytes(text.begin(), text.end()));
    CHECK(played.program->machine().runFile("ghost_hunter/controls.cs"));
    played.run("Canvas.setContent(Page);");
    const int pages = std::stoi(played.run("return $pages;"));
    for (int n = 1; n <= pages; n++) {
        const std::string number = std::to_string(n);
        if (played.program->machine().findFunction("page" + number))
            played.program->machine().call("page" + number, {});
        played.wait(100);
        played.step(played.run("return $do[" + number + "];"));
        // Longer than two clicks may be apart.
        played.wait(600);
    }
    std::string ours;
    std::istringstream lines(played.log);
    for (std::string line; std::getline(lines, line);)
        if (line.starts_with("** "))
            ours += line + "\n";
    const std::string theirs = readText(data / "controls.log");
    CHECK(!theirs.empty() && ours == theirs);
    if (ours != theirs)
        std::printf("ours:\n%s\nthe program's:\n%s\n", played.log.c_str(), theirs.c_str());
}

void testFading(const stdfs::path &tmp) {
    Played played(tmp);
    played.add(
        "ghost_hunter/white.xpng",
        tgb::test::writePicture(tgb::test::plainPicture(4, 4, {255, 255, 255, 255}, {255, 255, 255, 255}), kKeyText));
    // One that's saved as done is to be shown all the same.
    played.run("new GuiFadeinBitmapCtrl(Fade) { bitmap = \"ghost_hunter/white\"; fadeinTime = 1000; waitTime = 500;"
               " fadeoutTime = 1000; done = 1; }; function Fade::click() { $clicks++; } Canvas.setContent(Fade);");
    CHECK(played.at(500, 300) == (Colour{0, 0, 0, 255}));
    played.wait(500);
    const Colour half = played.at(500, 300);
    CHECK(half.r > 120 && half.r < 135 && played.run("return Fade.done;") == "0");
    played.wait(700);
    CHECK(played.at(500, 300) == (Colour{255, 255, 255, 255}));
    played.wait(1400);
    CHECK(played.at(500, 300) == (Colour{0, 0, 0, 255}) && played.run("return Fade.done;") == "1");
    played.move(10, 10);
    played.mouse(EventType::kMouseDown);
    CHECK(played.run("return $clicks;") == "1");
}

void testText(const stdfs::path &tmp) {
    // The font has an A that is 4 x 6 at (1, 2), its left half of another colour, and goes on by 6.
    Played played(tmp);
    played.run("new GuiControlProfile(Clear) { fontType = \"Test\"; fontSize = 12; fontColor = \"255 0 0\"; };"
               "new GuiControlProfile(Right : Clear) { justify = \"right\"; };"
               "new GuiTextCtrl(T) { profile = Right; position = \"100 100\"; extent = \"50 20\"; text = \"AA\"; };"
               "new GuiMLTextCtrl(M) { profile = Clear; position = \"100 200\"; extent = \"200 20\"; };"
               "Page.add(T); Page.add(M); M.setText(\"AA<color:00ff00>A\"); Canvas.setContent(Page);");
    const auto drawn = [&](int y, int from) {
        std::vector<int> places;
        for (int x = from; x < from + 100; x++)
            if (played.at(x, y) != Colour{10, 20, 30, 255})
                places.push_back(x);
        return places;
    };
    // At the right side of the control, and in the middle of its height.
    CHECK(drawn(108, 90) == (std::vector<int>{139, 140, 141, 142, 145, 146, 147, 148}));
    CHECK(drawn(203, 90) == (std::vector<int>{101, 102, 103, 104, 107, 108, 109, 110}));
    // The second piece is over the last letter of the first.
    const Colour green = played.at(109, 207);
    CHECK(green.g > green.r);
}

// A font without pictures, all of whose letters go on by 10, to lay a page out with.
Font evenFont(int lineHeight) {
    Font font;
    font.lineHeight = lineHeight;
    font.foot = lineHeight - 4;
    font.letters.resize(1);
    font.letters[0].width = 10;
    font.letters[0].advance = 10;
    font.map.assign(256, 0);
    return font;
}

void testMarkup() {
    const Font small = evenFont(20);
    const Font large = evenFont(30);
    const auto picture = std::make_shared<image::Image>();
    picture->w = 40;
    picture->h = 50;
    PageStart start;
    start.font = &small;
    start.findFont = [&](const std::string &name, int) { return name == "Large" ? &large : nullptr; };
    start.findPicture = [&](const std::string &) { return picture; };
    // Each piece as "x y text", and how high it all is.
    const auto laid = [&](const std::string &text) {
        const TextPage page = layOut(text, 100, start);
        std::string all;
        for (const TextPage::Piece &piece : page.pieces)
            all += std::to_string(piece.at.x) + " " + std::to_string(piece.at.y) + " " + piece.text + "|";
        return all + std::to_string(page.height);
    };
    CHECK(laid("one\ntwo") == "0 0 one|0 20 two|40");
    // Words go to the next line whole, without the space between.
    CHECK(laid("one two three") == "0 0 one two |0 20 three|40");
    CHECK(laid("0123456789 b") == "0 0 0123456789|0 20 b|40");
    // Unless they're longer than a line.
    CHECK(laid("0123456789abc") == "0 0 0123456789|0 20 abc|40");
    // The next piece starts over the last letter of the one before.
    CHECK(laid("<just:center>abc") == "40 0 abc|20" && laid("<just:right>abc") == "80 0 abc|20");
    CHECK(laid("ab<color:ff0000>cd") == "0 0 ab|10 0 cd|20");
    // All of a line stand on the foot of its largest font.
    CHECK(laid("a<font:Large:30>b\nc") == "0 10 a|0 0 b|0 30 c|60");
    CHECK(laid("<spush><font:Large:30>a<spop><br>b") == "0 0 a|0 30 b|50");
    CHECK(laid("<lmargin:20>a<br>b") == "20 0 a|20 20 b|40");
    CHECK(laid("<tab:50,70>a\tb") == "0 0 a|50 0 b|20");
    // A text goes past a picture on its side, and there's room for it all.
    CHECK(laid("<bitmap:p>abcd efgh") == "40 0 abcd |40 20 efgh|50");
    // What isn't a tag is text.
    CHECK(laid("<b>a") == "0 0 <b>a|20");
    const TextPage link = layOut("a<linkcolor:0000ff><a:web>b</a>c", 100, start);
    CHECK(link.pieces.size() == 3 && link.pieces[1].isLink && link.pieces[1].colour.b == 255 && !link.pieces[2].isLink);
    // Where not even a letter fits, it still ends.
    CHECK(layOut("abc def", 5, start).pieces.empty());
}

void testPainter() {
    Surface surface;
    surface.create(8, 2, PixelFormat::kRGBA32);
    Painter painter(surface);
    const auto red = [&](int x) { return int(surface.row(0)[ptrdiff_t(x) * 4]); };
    painter.fill(painter.clip(), {100, 0, 0, 255});
    painter.fill(Rect(0, 0, 1, 1), {200, 0, 0, 128});
    CHECK(red(0) == 150 && red(1) == 100);
    // Stretched, a picture goes evenly from the middle of a pixel to the next's.
    image::Image picture;
    picture.w = 2;
    picture.h = 1;
    picture.rgba = {0, 0, 0, 255, 200, 0, 0, 255};
    painter.picture(picture, Rect(0, 0, 8, 1));
    CHECK(red(0) == 0 && red(1) == 0 && red(2) == 25 && red(3) == 75 && red(4) == 125 && red(5) == 175 &&
          red(6) == 200);
    painter.setClip(Rect(0, 0, 4, 1));
    painter.fill(Rect(0, 0, 8, 1), {9, 0, 0, 255});
    CHECK(red(3) == 9 && red(4) == 125);
    const std::vector<Rect> parts = pictureParts(tgb::test::plainPicture(4, 4, {1, 1, 1, 255}, {1, 1, 1, 255}));
    CHECK(parts.empty());
}

void testFont() {
    // A letter that one hasn't got comes from another; its own stay.
    Font font;
    CHECK(!font.read(tgb::test::writeFont()));
    Font other = evenFont(9);
    other.pictures.emplace_back();
    const int own = font.letter('A')->advance;
    font.addMissing(other);
    CHECK(font.letter('A')->advance == own && font.letter('A')->picture == 0);
    CHECK(font.letter('B') && font.letter('B')->advance == 10 && font.letter('B')->picture == 1);
    CHECK(font.letter(200) && !font.letter(256));
}

void testCipher(const stdfs::path &tmp) {
    // Made up to whole blocks with zeros, and to no more; as text it ends at the first.
    Played played(tmp);
    played.run("$cipher = new Cipher(); $file = new FileObject();"
               "function keep(%text) { $file.openForWrite(\"ghost_hunter/a.tmp\"); $file.writeLine(%text);"
               " $file.close(); $cipher.encryptFile(\"ghost_hunter/a.tmp\", \"K\", \"ghost_hunter/a.xav\");"
               " $cipher.decryptFile(\"ghost_hunter/a.xav\", \"K\", \"ghost_hunter/b.tmp\");"
               " $file.openForRead(\"ghost_hunter/b.tmp\"); %line = $file.readLine() @ \"|\" @ $file.readLine();"
               " $file.close(); return %line; }");
    const stdfs::path written = tmp / "written/ghost_hunter";
    for (const auto &[text, size] :
         {std::pair<std::string, uintmax_t>{"", 16}, {"0123456789abcd", 16}, {"0123456789abcde", 32}}) {
        CHECK(played.run("return keep(\"" + text + "\");") == text + "|");
        CHECK(stdfs::file_size(written / "a.xav") == size && stdfs::file_size(written / "b.tmp") == size);
    }
    CHECK(played.run("return $cipher.decryptFile(\"ghost_hunter/none.xav\", \"K\", \"ghost_hunter/c.tmp\");") == "0");
}

void testPointer(const stdfs::path &tmp) {
    Played played(tmp);
    CHECK(played.program->pointer().empty());
    played.add("ghost_hunter/hand.xpng",
               tgb::test::writePicture(tgb::test::plainPicture(16, 32, {1, 2, 3, 255}, {4, 5, 6, 255}), kKeyText));
    played.run(
        "new GuiCursor(Hand) { hotSpot = \"3 2\"; renderOffset = \"0.5 1\"; bitmapName = \"ghost_hunter/hand\"; };"
        "Canvas.setCursor(Hand);");
    const Cursor pointer = played.program->pointer();
    CHECK(pointer.w == 16 && pointer.h == 32 && pointer.hotX == 11 && pointer.hotY == 18);
    played.run("Canvas.hideCursor();");
    CHECK(played.program->pointer().empty());
}

void testCareless(const stdfs::path &tmp) {
    // Sizes that make no sense, and controls that go while they're being told of something.
    Played played(tmp);
    played.run(
        "new GuiControlProfile(All) { fontType = \"Test\"; fontSize = 12; border = 1; opaque = 1;"
        " canKeyFocus = 1; tab = 1; }; new GuiControlProfile(Themed : All) { border = -1; bitmap = \"none\"; };");
    const std::vector<std::string> classes = {
        "GuiControl",     "GuiBitmapCtrl",   "GuiChunkedBitmapCtrl", "GuiFadeinBitmapCtrl",
        "GuiButtonCtrl",  "GuiCheckBoxCtrl", "GuiTextCtrl",          "GuiTextEditCtrl",
        "GuiWindowCtrl",  "GuiMLTextCtrl",   "GuiBitmapButtonCtrl",  "GuiBitmapButtonTextCtrl",
        "GuiListBoxCtrl", "GuiTextListCtrl", "GuiScrollCtrl",        "GuiSliderCtrl",
        "t2dSceneWindow",
    };
    for (const std::string &name : classes)
        for (const std::string size : {"0 0", "-50 -50", "1 1", "2000000000 2000000000", "3 1000000"}) {
            played.run(
                "$c = new " + name + "(C) { profile = All; position = \"5 5\"; extent = \"" + size +
                "\"; minExtent = \"0 0\"; text = \"AC <just:center> ACA\"; command = \"$c.delete();\";"
                " range = \"0 0\"; ticks = 100; }; Page.add(C); Canvas.setContent(Page);"
                "C.setText(\"A<font:Test:12>C<bitmap:none><lmargin:900>A\"); C.addItem(\"A\"); C.addRow(1, \"A\\tC\");");
            played.wait(40);
            played.run("C.setProfile(Themed); C.resize(-5, -5, " + size.substr(0, size.find(' ')) + ", 30);");
            played.wait(40);
            played.move(6, 6);
            played.mouse(EventType::kMouseDown);
            played.move(900, 700);
            played.move(6, 6);
            played.mouse(EventType::kMouseUp);
            played.type("A");
            played.key(key::kReturn);
            played.wait(40);
            played.run("if (isObject(C)) C.delete();");
        }
    // Everything goes as one thing is told that it wakes.
    played.run("function Last::onWake(%this) { Page.delete(); Canvas.setContent(new GuiControl()); }"
               "new GuiControl(Outer) { new GuiControl(Last); new GuiButtonCtrl(); }; Canvas.pushDialog(Outer);"
               "function Self::onDialogPush(%this) { %this.delete(); } Canvas.pushDialog(new GuiControl(Self));"
               "function Gone::onDialogPop(%this) { %this.delete(); } Canvas.pushDialog(new GuiControl(Gone));"
               "Canvas.popDialog(Gone); $in = new GuiControl(); $out = new GuiControl(); $in.add($out); $out.add($in);"
               "Canvas.add(Canvas); Canvas.setContent($in);");
    played.wait(40);
    played.run("Canvas.delete();");
    played.move(6, 6);
    played.key(key::kTab);
    played.wait(40);
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.interface",
                                        {
                                            {"as the program", testAsProgram},
                                            {"fading", testFading},
                                            {"text", testText},
                                            {"markup", [](const stdfs::path &) { testMarkup(); }},
                                            {"painter", [](const stdfs::path &) { testPainter(); }},
                                            {"font", [](const stdfs::path &) { testFont(); }},
                                            {"cipher", testCipher},
                                            {"pointer", testPointer},
                                            {"careless", testCareless},
                                        });
