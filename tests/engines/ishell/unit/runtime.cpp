// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell's runtime, on titles made here: its cookies, its commands and
// events, its clocks, its mouse and what it draws.

#include "engines/ishell/game/panorama.h"
#include "engines/ishell/game/runtime.h"

#include "tests/engines/ishell/archive.h"
#include "tests/engines/ishell/scene_writer.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;
using namespace reluva::ishell;

namespace {

class TestHost : public Host {
public:
    void present(const Surface & /*screen*/) override { frames++; }
    double now() override { return time; }
    void wait(int milliseconds) override { time += milliseconds; }
    bool leaving() override { return false; }

    double time = 0;
    int frames = 0;
};

/** A title of the documents given, begun with MAIN.K. */
struct Title {
    Title(const std::filesystem::path &folder, const std::map<std::string, std::string> &documents) : runtime(host) {
        ishell::test::writeArchive(folder / "Content", documents);
        CHECK(!runtime.open(folder, folder / "saves"));
        runtime.start("Content/Main.k");
        runtime.idle();
    }
    void run(double milliseconds) {
        for (const double end = host.time + milliseconds; host.time < end; host.time += 10)
            runtime.idle();
        runtime.idle();
    }
    std::string get(const char *name) { return runtime.cookies().get(name); }
    int red(int x, int y) const { return runtime.screen().row(y)[size_t(x) * 4]; }

    TestHost host;
    Runtime runtime;
};

// A document of one box, its events given.
std::string box(const std::string &events, const std::string &more = {}) {
    return "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; " + more + "\nEvents is [" + events +
           "];\nend;\n";
}

// A token's event running the commands.
std::string onToken(const char *name, const std::string &commands) {
    return std::string("cTokenEvent with MessageData is \"") + name + "\"; Commands is [" + commands + "]; end";
}

std::string assign(const char *name, const char *value) {
    return std::string("cDoCookieCommand with CookieName is \"") + name + "\"; Value is \"" + value + "\"; end";
}

void testCookies() {
    Cookies cookies;
    cookies.set("Name", "one");
    CHECK(cookies.get("nAME") == "one" && cookies.get("other").empty());
    CHECK(cookieNumber("12") == 12 && cookieNumber("-3") == -3 && !cookieNumber("1a") && !cookieNumber(""));
    const std::vector<std::string> items = {"a", "b c", "3"};
    CHECK(cookieList(listCookie(items)) == items);
    CHECK(cookieList("").empty() && cookieList("text").empty());
}

void testRegion() {
    // As Windows wrote some, each number's halves swapped.
    Region swapped;
    CHECK(swapped.parse({0x000affff, 0x000a0014, 0x001e0028}));
    CHECK(swapped.contains(10, 20) && !swapped.contains(9, 20) && !swapped.contains(10, 40));

    // Bounds (10, 20) to (30, 40), less its middle's (15, 25) to (25, 35).
    const std::vector<uint32_t> data = {0xffff0000 | 48, 0x0014000a, 0x0028001e, 0x0014000a, 0x001e7fff, 0x0019000f,
                                        0x00197fff,      0x0023000f, 0x00197fff, 0x0028000a, 0x001e7fff, 0x7fff0000};
    Region region;
    CHECK(region.parse(data));
    CHECK(region.contains(10, 20) && region.contains(29, 39) && !region.contains(30, 39) && !region.contains(9, 20));
    CHECK(!region.contains(15, 25) && !region.contains(24, 34) && region.contains(25, 34) && region.contains(15, 35));
    CHECK(!region.parse({0xffff0030}));
    CHECK(!region.parse({data.begin(), data.end() - 3}));
}

void testTable() {
    const std::string text = "\t2\t2\rID\tName\rINTEGER\tSTRING\r1\ta b\r2\t\r";
    Table table;
    CHECK(table.parse(text));
    CHECK(table.columns.size() == 2 && table.rows.size() == 2 && table.rows[0][1] == "a b" && table.rows[1][1].empty());
    CHECK(table.text() == text);
    CHECK(!table.parse("") && !table.parse("\t2\t9\rID\tName\rINTEGER\tSTRING\r"));
}

void testConditions(const std::filesystem::path &tmp) {
    const auto when = [](const char *type, const char *value, const char *then) {
        return std::string(type) + " with CookieName is \"n\"; Value is \"" + value + "\"; Commands is [" +
               assign("went", then) + "]; end";
    };
    const auto chain = [&](const char *n) {
        return assign("n", n) + ", " + when("cIfCookieCommand", "1", "one") + ", " +
               when("cElseIfCookieCommand", "2", "two") + ", cElseCookieCommand with Commands is [" +
               assign("went", "else") + "]; end, ";
    };
    const auto keep = [](const char *name) {
        return std::string("cDoCookieCommand with CookieName is \"") + name +
               "\"; Value is \"went\"; ValueFlag is true; end";
    };
    Title title(tmp, {{"MAIN.K", box("cOffscreenEvent with Commands is [" + chain("1") + keep("a") + ", " + chain("2") +
                                     keep("b") + ", " + chain("3") + keep("c") + "]; end")}});
    CHECK(title.get("a") == "one" && title.get("b") == "two" && title.get("c") == "else");
}

void testArithmetic(const std::filesystem::path &tmp) {
    const std::string add = "cDoCookieCommand with CookieName is \"n\"; Mode is ExecuteAdd; Value is \"2\"; end";
    const std::string join = "cDoCookieCommand with CookieName is \"t\"; Mode is ExecuteAdd; Value is \"b\"; end";
    const std::string repeat = "cRepeatCommand with repeatMode is repeatWith; StartValue is \"i\"; StartValueFlag is "
                               "true; initValue is 1; EndValue is 4; StepValue is 1; Commands is [" +
                               add + "]; end";
    // The game's own spelling.
    const std::string less = "cDoCookieCommand with CookieName is \"m\"; Mode is ExecuteSubstract; Value is \"3\"; end";
    Title title(tmp,
                {{"MAIN.K", box("cOffscreenEvent with Commands is [" + assign("n", "10") + ", " + repeat + ", " +
                                assign("m", "5") + ", " + less + ", " + assign("t", "a") + ", " + join + "]; end")}});
    CHECK(title.get("n") == "18" && title.get("i") == "4" && title.get("t") == "ab");
    CHECK(title.get("m") == "2");
}

void testCollections(const std::filesystem::path &tmp) {
    const auto command = [](const char *what, const std::string &more) {
        return std::string("cKR_CollectionCommand with CollectionCookie is \"list\"; CollectionCommand is ") + what +
               "; " + more + " end, ";
    };
    Title title(tmp, {{"MAIN.K", box("cOffscreenEvent with Commands is [" + command("Append", "Para_String is \"a\";") +
                                     command("Append", "Para_String is \"b\";") +
                                     command("PutAt", "Para_ID is 2; Para_String is \"c\";") +
                                     command("Push", "Para_String is \"z\";") +
                                     command("GetAt", "Para_ID is 3; CollectionResult is \"third\";") +
                                     command("GetAt", "Para_ID is 4; CollectionResult is \"fourth\";") +
                                     command("Pop", "CollectionResult is \"first\";") +
                                     command("Count", "CollectionResult is \"count\";") + "]; end")}});
    CHECK(title.get("third") == "c" && title.get("fourth") == "void" && title.get("first") == "z");
    CHECK(title.get("count") == "2");
}

void testMouse(const std::filesystem::path &tmp) {
    // A button and, inside a hidden box, one that can't be reached; the button hidden is still pressed.
    const std::string text =
        "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oButton, oHidden];\nEvents is [" +
        onToken("pressed", assign("told", "yes")) +
        "];\nend;\n"
        "object oButton is cBox\nwith\nX is 100; Y is 50; Width is 20; Height is 10; Shown is false; Cursor is "
        "oFingerCursor;\nEvents is [cMouseDownEvent with Commands is [cTokenCommand with TokenName is \"pressed\"; "
        "end, cMouseCookieCommand with CookieName is \"x\"; end]; end, cMouseUpEvent with Flag is false; Commands is "
        "[" +
        assign("up", "outside") + "]; end, cMouseUpEvent with Commands is [" + assign("up", "inside") +
        "]; end, cMouseIdleEvent with Commands is [cDoCookieCommand with CookieName is \"held\"; Mode is ExecuteAdd; "
        "Value is \"1\"; end" +
        "]; end, cMouseEnterEvent with Commands is [" + assign("over", "in") +
        "]; end, cMouseLeaveEvent with Commands is [" + assign("over", "out") +
        "]; end];\nend;\n"
        "object oHidden is cBox\nwith\nEnabled is false; Shown is false; Elements is [oInner];\nend;\n"
        "object oInner is cBox\nwith\nX is 200; Width is 20; Height is 10;\nEvents is [cMouseDownEvent with Commands "
        "is [" +
        assign("inner", "yes") + "]; end];\nend;\n";
    Title title(tmp, {{"MAIN.K", text}});
    title.runtime.mouseOver(105, 55);
    CHECK(title.get("over") == "in" && title.runtime.cursor() == "oFingerCursor");
    title.runtime.mouseDown(105, 55);
    CHECK(title.get("held").empty());
    title.run(100);
    CHECK(title.get("held") == "3");
    title.runtime.mouseUp(105, 55);
    title.run(100);
    CHECK(title.get("held") == "3");
    CHECK(title.get("told") == "yes" && title.get("x") == "105" && title.get("up") == "inside");
    title.runtime.mouseDown(105, 55);
    title.runtime.mouseDragged(300, 300);
    title.runtime.mouseUp(300, 300);
    CHECK(title.get("up") == "outside");
    title.runtime.mouseOver(300, 300);
    CHECK(title.get("over") == "out");
    title.runtime.mouseDown(205, 5);
    title.runtime.mouseUp(205, 5);
    CHECK(title.get("inner").empty());
}

void testClipping(const std::filesystem::path &tmp) {
    // Both of the region (10, 20) to (30, 40).
    const auto shape = [](const char *name, const char *x, const char *more) {
        return std::string("object ") + name + " is cBox\nwith\nX is " + x +
               "; Width is 50; Height is 50; Kind is DrawOpaque; Red is 65535; "
               "Region is {$FFFF000A,$0014000A,$0028001E}; " +
               more + "\nend;\n";
    };
    Title title(tmp, {{"MAIN.K",
                       "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oCut, oWhole];\nend;\n" +
                           shape("oCut", "0", "Clipping is true; Elements is [oInner];") + shape("oWhole", "100", "") +
                           shape("oInner", "20", "")}});
    title.run(20);
    CHECK(title.red(10, 20) == 255 && title.red(29, 39) == 255);
    CHECK(title.red(9, 20) == 0 && title.red(30, 39) == 0 && title.red(45, 30) == 0);
    CHECK(title.red(100, 0) == 255 && title.red(149, 49) == 255);
}

void testText(const std::filesystem::path &tmp) {
    const auto field = [](const char *name, const char *y, const char *more) {
        return std::string("object ") + name + " is cField\nwith\nX is 100; Y is " + y +
               "; Width is 176; Height is 41; Clipping is true; Editable is false; " + more + "\nend;\n";
    };
    Title title(
        tmp,
        {{"MAIN.K", "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oTwo, oPlain];\nend;\n" +
                        field("oTwo", "100",
                              "Text is \"To Save or Replace, click in any slot below:\"; FontSize is 14; Bold is "
                              "true; FontName is \"Helvetica\"; FontRed is 161; FontGreen is 161; FontBlue is 161;") +
                        field("oPlain", "200", "Text is \"HHH\"; Transparent is false;")}});
    title.run(20);
    // The last column with some of a letter.
    const auto right = [&](int top, int bottom) {
        int last = 0;
        for (int y = top; y < bottom; y++)
            for (int x = 0; x < 640; x++)
                if (title.red(x, y) > 80)
                    last = std::max(last, x);
        return last;
    };
    // The first line fills the field's width, "click" on it, and the second is shorter.
    CHECK(right(100, 116) >= 270 && right(100, 116) < 276);
    CHECK(right(116, 132) > 200 && right(116, 132) < 250);
    CHECK(right(132, 141) == 0);
    // Black on white, the letters' feet 12 below the top.
    int lowest = 0;
    for (int y = 200; y < 241; y++)
        for (int x = 100; x < 140; x++)
            if (title.red(x, y) < 128)
                lowest = y;
    CHECK(lowest == 211 && title.red(270, 240) == 255);
}

void testFilter(const std::filesystem::path &tmp) {
    // Two boxes, each 1.5 times as bright: the second's red would pass white's.
    const auto pair = [](const std::string &name, const char *x, const char *colour) {
        return "object oColour" + name + " is cBox\nwith\nX is " + x +
               "; Width is 10; Height is 10; Kind is DrawOpaque; " + colour + "\nend;\nobject oFilter" + name +
               " is cBox\nwith\nX is " + x +
               "; Width is 10; Height is 10;\nEvents is [cOnscreenEvent with Commands is [cSetBoxCommand with Target is "
               "oTargetSelf; Kind is DrawFilter; Description is "
               "\"vmul\\$00\\$00\\$00\\$01\\$00\\$00\\$00\\$00\\$00\\$00\\$00\\$00\\$00\\$00\\$00\\$96\"; end]; end];\nend;\n";
    };
    Title title(tmp, {{"MAIN.K", "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oColourA, "
                                 "oFilterA, oColourB, oFilterB];\nend;\n" +
                                     pair("A", "0", "Red is 100; Green is 60; Blue is 20;") +
                                     pair("B", "20", "Red is 204; Green is 102; Blue is 51;")}});
    title.run(20);
    const auto colour = [&](int x) {
        const uint8_t *at = title.runtime.screen().row(5) + size_t(x) * 4;
        return std::vector<int>(at, at + 3);
    };
    CHECK((colour(5) == std::vector<int>{150, 90, 30}));
    CHECK((colour(25) == std::vector<int>{255, 128, 64}));
}

void testClock(const std::filesystem::path &tmp) {
    const std::string run = "cOnscreenEvent with Commands is [cRunCommand with end]; end, ";
    const std::string finished = "cFinishedEvent with Commands is [" + assign("done", "yes") + "]; end, ";
    const std::string half = "cTimeEvent with Time is 30; TimeScale is 60; Commands is [cDoCookieCommand with "
                             "CookieName is \"half\"; Mode is ExecuteAdd; Value is \"1\"; end]; end";
    Title title(tmp / "once", {{"MAIN.K", box(run + finished + half, "Duration is 60; TimeScale is 60;")}});
    title.run(400);
    CHECK(title.get("half").empty() && title.get("done").empty());
    title.run(200);
    CHECK(title.get("half") == "1" && title.get("done").empty());
    title.run(500);
    CHECK(title.get("done") == "yes");

    Title looping(tmp / "loops",
                  {{"MAIN.K", box(run + finished + half, "Duration is 60; TimeScale is 60; Looping is true;")}});
    looping.runtime.cookies().set("half", "0");
    looping.run(2700);
    CHECK(looping.get("half") == "3" && looping.get("done").empty());
}

void testSaving(const std::filesystem::path &tmp) {
    // The table comes before the box it tells of its row, which has to hear of it all the same.
    const std::string main =
        "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oSaves, oSlot];\nEvents is ["
        "cKeyboardEvent with Value is \"s\"; Commands is [" +
        assign("Name", "mine") +
        ", cASTableDoRowCommand with Target is oSaves; OperationMode is SetRow; SelectionMode is SelectCurrent; end, "
        "cASTableDoTableCommand with Target is oSaves; end]; end];\nend;\n"
        "object oSaves is cASTable\nwith\nURL is \"Content/Saves.tab\"; URLOption is GetDiskURL;\nEvents is ["
        "cLoadedEvent with Commands is [cASTableDoRowCommand with Target is oTargetSelf; SelectionMode is SelectNext; end]; "
        "end, cASTableDoneEvent with Commands is [cTokenCommand with TokenName is \"row\"; Mode is "
        "ExecuteTargetDownwards; Target is oSlot; end]; end];\nend;\n"
        "object oSlot is cBox\nwith\nEvents is [" +
        onToken("row", "cDoCookieCommand with CookieName is \"shown\"; Value is \"Name\"; ValueFlag is true; end") +
        "];\nend;\n";
    std::filesystem::create_directories(tmp / "Content");
    std::ofstream(tmp / "Content" / "Saves.tab", std::ios::binary) << "\t2\t1\rID\tName\rINTEGER\tSTRING\r1\tEmpty\r";
    {
        Title title(tmp, {{"MAIN.K", main}});
        CHECK(title.get("shown") == "Empty");
        title.runtime.keyDown('s');
    }
    Title again(tmp, {{"MAIN.K", main}});
    CHECK(again.get("shown") == "mine");
}

void testTyping(const std::filesystem::path &tmp) {
    const std::string main =
        "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oDialog];\nEvents is ["
        "cTokenEvent with MessageData is \"open\"; Commands is [cShowCommand with Target is oDialog; end]; end, "
        "cTokenEvent with MessageData is \"close\"; Commands is ["
        "cFieldCookieCommand with Target is oName; CookieName is \"typed\"; end, "
        "cShowCommand with Target is oDialog; Mode is Clear; end]; end, "
        "cKeyboardEvent with Value is \"o\"; Commands is [cTokenCommand with TokenName is \"open\"; end]; end];\nend;\n"
        "object oDialog is cBox\nwith\nShown is false; Width is 200; Height is 100; Elements is [oName];\n"
        "Events is [cKeyboardEvent with Test is IsReturn; Commands is ["
        "cTokenCommand with TokenName is \"close\"; end]; end];\nend;\n"
        "object oName is cField\nwith\nWidth is 100; Height is 20; Text is \"Empty\";\nend;\n";
    Title title(tmp, {{"MAIN.K", main}});
    title.run(20);
    CHECK(!title.runtime.typing());
    title.runtime.keyDown('o');
    CHECK(title.runtime.typing());
    // The first character replaces the text, the next go after it.
    for (const char c : {'a', 'x', '\b', 'b', '\r'})
        title.runtime.keyDown(c);
    CHECK(title.get("typed") == "ab");
    CHECK(!title.runtime.typing());
}

void testDocuments(const std::filesystem::path &tmp) {
    const std::string main =
        "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oPlace];\nEvents is ["
        "cKeyboardEvent with Value is \"s\"; Commands is [cBrowseCommand with URL is \"Second.k\"; end]; end];\nend;\n"
        "object oPlace is cDocument\nwith\nX is 10; Y is 20; URL is \"Inner.k\"; AdjustWidth is GetDataWidth; "
        "AdjustHeight is GetDataHeight;\nend;\n";
    const auto colour = [](const char *red, const std::string &events) {
        return std::string("module oRoot1 is cBox\nwith\nWidth is 30; Height is 40; Kind is DrawOpaque; Red is ") +
               red + ";\nEvents is [" + events + "];\nend;\n";
    };
    const std::string first = "cMouseDownEvent with Commands is [cBrowseCommand with URL is \"Other.k\"; end, " +
                              assign("rest", "ran") + "]; end";
    const std::string other = "cMouseDownEvent with Commands is [cBackCommand with end]; end";
    Title title(tmp, {{"MAIN.K", main},
                      {"INNER.K", colour("65535", first)},
                      {"OTHER.K", colour("32768", other)},
                      {"SECOND.K", box(onToken("x", assign("a", "b")))}});
    title.run(20);
    CHECK(title.red(10, 20) == 255 && title.red(39, 59) == 255);
    CHECK(title.red(9, 20) == 0 && title.red(40, 59) == 0);
    const auto click = [&] {
        title.runtime.mouseDown(15, 25);
        title.runtime.mouseUp(15, 25);
        title.run(20);
    };
    click();
    // Its own document replaced, an element's commands go no further.
    CHECK(title.red(10, 20) == 128 && title.get("rest").empty());
    click();
    CHECK(title.red(10, 20) == 255);
    // A key goes outwards from the element given them, and one no event is for is no one's.
    title.runtime.keyDown('n');
    title.run(20);
    CHECK(title.runtime.document() == "MAIN.K");
    title.runtime.keyDown('s');
    title.run(20);
    CHECK(title.runtime.document() == "SECOND.K");
}

// A hot spot's link is followed after its script.
void testLinks(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "Content");
    ishell::test::writeScene(tmp / "Content" / "a.scene");
    const std::string main =
        "module oRoot1 is cBox\nwith\nWidth is 640; Height is 480; Elements is [oView];\nend;\n"
        "object oView is cVRElement\nwith\nWidth is 16; Height is 8; URL is \"a.scene\"; CurrentNode is 10; "
        "Pan is 45; NodeList is cNodeList with Items is [cNodeListElement with NodeID is 10; "
        "HotSpots is cHotSpotList with Items is [cHotSpotElement with HSID is 7; HSEnabled is true; "
        "Events is [cMouseUpEvent with Commands is [" +
        assign("ran", "1") + "]; end]; end]; end; end]; end;\nend;\n";
    Title title(tmp, {{"MAIN.K", main}});
    title.run(20);
    const Element *root = title.runtime.root();
    Panorama *panorama = root ? root->children[0]->panorama.get() : nullptr;
    CHECK(panorama && panorama->node() == 10);
    if (!panorama)
        return;
    panorama->setAngle(0, 45, false);
    title.run(20);
    title.runtime.mouseOver(8, 4);
    title.runtime.mouseDown(8, 4);
    title.runtime.mouseUp(8, 4);
    CHECK(title.get("ran") == "1" && panorama->node() == 20);
}

// A mod's folder over the game's: a document loose in its Content read in
// place of MEDIADB's, any case, unless a choice below hides it; and its
// files found before the game's.
void testLayers(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    const std::filesystem::path mod = tmp / "mod";
    ishell::test::writeArchive(game / "Content", {{"MAIN.K", box(onToken("x", assign("from", "game")))},
                                                  {"SECOND.K", box(onToken("x", assign("from", "game")))}});
    std::filesystem::create_directories(mod / "content");
    std::ofstream(mod / "content" / "main.k") << box(onToken("x", assign("from", "mod")));
    std::ofstream(mod / "content" / "Second.K") << box(onToken("x", assign("from", "mod")));
    std::ofstream(game / "Content" / "a.pct") << "game";
    std::ofstream(mod / "content" / "A.PCT") << "mod";
    std::ofstream(game / "Content" / "b.pct") << "game";
    const auto from = [&](const std::string &document, std::set<std::string> hidden) {
        TestHost host;
        Runtime runtime(host);
        CHECK(!runtime.open(game, tmp / "saves", {{mod, std::move(hidden)}}));
        runtime.start("Content/" + document);
        runtime.idle();
        runtime.sendToken("x");
        runtime.idle();
        return runtime.cookies().get("from");
    };
    CHECK(from("Main.k", {}) == "mod");
    CHECK(from("Second.k", {}) == "mod");
    CHECK(from("Second.k", {"content/second.k"}) == "game");
    TestHost host;
    Runtime runtime(host);
    CHECK(!runtime.open(game, {}, {{mod, {}}}));
    std::vector<std::filesystem::path> seen;
    runtime.watch([&](const std::filesystem::path &file) { seen.push_back(file); });
    const auto a = runtime.find("Content/a.pct");
    const auto b = runtime.find("CONTENT/B.PCT");
    CHECK(a && a->parent_path() == mod / "content");
    CHECK(b && b->parent_path() == game / "Content");
    CHECK(!runtime.find("Content/c.pct"));
    CHECK(seen.size() == 2);
}

} // namespace

static const reluva::test::Suite kSuite("ishell.unit.runtime",
                                        {
                                            {"cookies", [](const std::filesystem::path &) { testCookies(); }},
                                            {"typing", testTyping},
                                            {"saving", testSaving},
                                            {"regions", [](const std::filesystem::path &) { testRegion(); }},
                                            {"tables", [](const std::filesystem::path &) { testTable(); }},
                                            {"conditions", testConditions},
                                            {"arithmetic and loops", testArithmetic},
                                            {"lists", testCollections},
                                            {"the mouse", testMouse},
                                            {"clipping", testClipping},
                                            {"filters", testFilter},
                                            {"text", testText},
                                            {"clocks", testClock},
                                            {"documents in documents", testDocuments},
                                            {"links", testLinks},
                                            {"mods' folders", testLayers},
                                        });
