// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director's unit tests: movies played with their scripts, and the boxes
// the scripts ask for.

#include "engines/director/player/player.h"

#include "common/headless_system.h"
#include "tests/engines/director/movie_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <functional>
#include <utility>

using namespace reluva;
using director::Player;
using director::PlayerSetup;
using director::PropertyList;
using director::Symbol;
using director::Value;
using director::test::Bytes;
using director::test::Change;
using director::test::joined;
using director::test::longs;
using director::test::MadeHandler;
using director::test::makeSprite;
using director::test::spriteAt;
using director::test::words;

namespace {

using Texts = std::vector<std::string>;

/** The names of all scripts, each added as it is first used. */
Texts &allNames() {
    static Texts names;
    return names;
}
int nameOf(const std::string &name) {
    Texts &names = allNames();
    const auto found = std::find(names.begin(), names.end(), name);
    if (found != names.end())
        return int(found - names.begin());
    names.push_back(name);
    return int(names.size()) - 1;
}

Bytes all(const std::vector<Bytes> &parts) {
    Bytes out;
    for (const Bytes &part : parts)
        director::test::append(out, part);
    return out;
}

// Bytecode: values, and what is done with them.
Bytes number(int n) {
    return {0x41, uint8_t(n)};
}
Bytes symbol(const std::string &name) {
    return {0x45, uint8_t(nameOf(name))};
}
Bytes literal(int which) {
    return {0x44, uint8_t(which * 8)};
}
Bytes the(const std::string &property) {
    return {0x5f, uint8_t(nameOf(property))};
}
/** The handler's first parameter, and a property of it. */
Bytes mine(const std::string &property) {
    return {0x4b, 0, 0x61, uint8_t(nameOf(property))};
}
Bytes function(const std::string &name, const std::vector<Bytes> &arguments) {
    return joined({all(arguments), {0x43, uint8_t(arguments.size()), 0x57, uint8_t(nameOf(name))}});
}
Bytes tell(const std::string &name, const std::vector<Bytes> &arguments = {}) {
    return joined({all(arguments), {0x42, uint8_t(arguments.size()), 0x57, uint8_t(nameOf(name))}});
}
Bytes setSprite(int channel, int property, const Bytes &value) {
    return joined({number(channel), value, number(property), {0x5d, 6}});
}
constexpr int kLocH = 13;
constexpr int kVisible = 25;

MadeHandler on(const std::string &event, const std::vector<Bytes> &code) {
    return {nameOf(event), {nameOf("me")}, {}, joined({all(code), {0x01}})};
}

/** A system whose mouse does things at their times, and which leaves at the end. */
class ActingSystem : public HeadlessSystem {
public:
    std::vector<std::pair<uint64_t, Event>> events;
    std::vector<std::pair<uint64_t, GamepadState>> pads; ///< a controller's states, each from its time on
    uint64_t leavesAt = 5000;
    uint32_t showTakes = 0; ///< milliseconds, as with a display that is waited for
    int shows = 0;
    Surface screen;

    void add(uint64_t at, EventType type, int x = 0, int y = 0) {
        Event event;
        event.type = type;
        event.mouseX = x;
        event.mouseY = y;
        event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
        event.clicks = 1;
        events.emplace_back(at, event);
    }
    void press(uint64_t at, uint32_t key) {
        add(at, EventType::kKeyDown);
        events.back().second.key = key;
    }
    void write(uint64_t at, char c) {
        add(at, EventType::kTextInput);
        events.back().second.text[0] = c;
    }
    void updateScreen(const Surface &s) override {
        screen = s;
        ++shows;
        delayMillis(showTakes);
    }
    bool readGamepad(GamepadState &out) override {
        for (const auto &[from, pad] : pads)
            if (from <= getMillis())
                out = pad;
        return !pads.empty();
    }
    bool pollEvent(Event &event) override {
        if (_next < events.size() && events[_next].first <= getMillis()) {
            event = events[_next++].second;
            return true;
        }
        if (getMillis() < leavesAt || _left)
            return false;
        _left = true;
        event = {};
        event.type = EventType::kQuit;
        return true;
    }

private:
    size_t _next = 0;
    bool _left = false;
};

/** Writes down what scripts `note`, lets time pass where they `pause`, and writes what the screen has at a row of 24, a place each 8. */
class Notes : public director::ScriptLibrary {
public:
    explicit Notes(ActingSystem &system) : _system(system) {}
    Texts all;

    bool call(const std::string &name, std::vector<Value> &arguments, Value &) override {
        std::string text;
        if (name == "look") {
            for (int x = 4; x < _system.screen.w; x += 8)
                text += _system.screen.row(24)[ptrdiff_t(x) * 4] == 9 ? 'X' : '.';
        } else if (name == "notice") {
            _notice = "Something to know";
        } else if (name == "pause") {
            _system.delayMillis(uint32_t(arguments.at(0).number()));
            return true;
        } else if (name != "note") {
            return false;
        }
        for (const Value &each : arguments)
            text += (text.empty() ? "" : " ") + each.text();
        all.push_back(text);
        return true;
    }
    std::string takeNotice() override { return std::exchange(_notice, {}); }

private:
    ActingSystem &_system;
    std::string _notice;
};

struct MadeMovie {
    std::vector<MadeHandler> first;  ///< of the behaviour of the sprite in channel 1, over the left of the stage
    std::vector<MadeHandler> second; ///< of that in channel 2, over the right
    std::vector<MadeHandler> frame;  ///< the script of every frame
    std::vector<MadeHandler> movies;
    Texts literals; ///< of the frame's script
    int frames = 3;
};

/** Writes a movie of 64 by 48, whose two sprites go on through all but the last frame. */
void writeMovie(const std::filesystem::path &file, const MadeMovie &made) {
    using namespace director::test;
    const Bytes grey = {0, 9, 9, 9, 0, 9, 9, 9, 0, 9, 9, 9, 0, 9, 9, 9};
    const Bytes frameScript = makeScript(made.frame, made.literals);
    const std::vector<MadeMember> members = {
        {1, 1, "piece", bitmapDetails(2, 2, 32, 8), {{"BITD", grey}}},
        {2, 11, "first", words({1}), {}, 2},
        {3, 11, "second", words({1}), {}, 3},
        {4, 11, "frame", words({1}), {}, 4},
        {5, 11, "all", words({3}), {}, 5},
        {6, 3, "Message", {}, {{"STXT", makeText("one")}}},
        {7, 6, "click", {}, {{"sndH", soundHeader(8, 8, 1, 4)}, {"sndS", {0, 128, 255, 128}}}},
        {8, 6, "first", {}, {{"sndH", soundHeader(8, 8, 1, 4)}, {"sndS", {0, 128, 255, 128}}}},
        {9, 2, "loop", words({10, 20, 30, 80, 0, 14, 0}), {{"SCVW", makeScore({{}})}}}};
    std::vector<std::vector<Change>> frames(size_t(made.frames));
    frames[0] = {{0, joined({words({1, 4}), longs({0})})},
                 {spriteAt(1), makeSprite(1, 1, 8, 24, 16, 16, 0, 0, 2)},
                 {spriteAt(2), makeSprite(1, 1, 56, 24, 16, 16, 0, 0, 4)}};
    if (made.frames > 1)
        frames.back() = {{spriteAt(1), Bytes(48)}};
    const std::vector<Bytes> spans = {longs({1, made.frames - 1, 0, 0, 7}), joined({words({1, 2}), longs({0})}),
                                      longs({1, made.frames - 1, 0, 0, 8}), joined({words({1, 3}), longs({0})})};
    const Chunks before = makeCast(members);
    Chunks more = makeScripts(kFirstMade + uint32_t(before.size()), allNames(),
                              {makeAttached(makeScript(made.first)), makeAttached(makeScript(made.second)),
                               makeAttached(frameScript), makeScript(made.movies)});
    more.emplace_back("VWSC", makeScore(frames, {2, 4}, spans));
    more.emplace_back("VWLB", makeLabels({{1, "Begin"}, {made.frames, "Last"}}));
    test::writeFile(file, makeMovieFile("MV93", makeCast(members, more)));
}

/** Plays "a.dxr" to its end, and says what was noted. */
Texts play(const std::filesystem::path &dir, ActingSystem &system, bool *left = nullptr,
           const std::function<void(PlayerSetup &)> &change = {}) {
    Notes notes(system);
    PlayerSetup setup;
    setup.folder = dir;
    setup.saves = dir / "saves";
    setup.title = "Made";
    setup.libraries = {&notes};
    if (change)
        change(setup);
    Player player(system, std::move(setup));
    if (Error err = player.open("A.dir"))
        return {err.message};
    player.run();
    if (left)
        *left = player.left();
    return notes.all;
}

Texts withoutRepeats(const Texts &all) {
    Texts out;
    for (const std::string &each : all)
        if (out.empty() || out.back() != each)
            out.push_back(each);
    return out;
}

void testOrder(const std::filesystem::path &tmp) {
    const auto noted = [](const std::string &event) {
        return on(event, {tell("note", {symbol(event), mine("spriteNum")})});
    };
    MadeMovie made;
    made.first = {noted("beginSprite"), noted("enterFrame"), noted("exitFrame")};
    made.second = made.first;
    made.frame = {on("enterFrame", {tell("note", {symbol("enter"), the("frame"), the("frameLabel")})})};
    // What nothing else takes comes to the movie's scripts.
    made.movies = {on("exitFrame", {tell("note", {symbol("exit")})}), on("enterFrame", {tell("note", {symbol("no")})})};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem system;
    bool left = true;
    const Texts expected = {"beginSprite 1", "beginSprite 2", "enterFrame 1", "enterFrame 2",
                            "enter 1 Begin", "exitFrame 1",   "exitFrame 2",  "exit",
                            "enterFrame 1",  "enterFrame 2",  "enter 2 ",     "exitFrame 1",
                            "exitFrame 2",   "exit",          "enter 3 Last", "exit"};
    CHECK(play(tmp, system, &left) == expected && !left);
}

void testMouse(const std::filesystem::path &tmp) {
    const auto noted = [](const std::string &event) {
        return on(event, {tell("note", {symbol(event), mine("spriteNum"), the("mouseDown"), the("clickOn")})});
    };
    MadeMovie made;
    made.first = {noted("mouseEnter"), noted("mouseLeave"),     noted("mouseDown"),
                  noted("mouseUp"),    noted("mouseUpOutSide"), noted("mouseWithin")};
    made.second = {noted("mouseEnter")};
    made.frame = {on("mouseDown", {tell("note", {symbol("stage"), the("mouseH"), the("mouseV")})}),
                  on("exitFrame", {tell("go", {the("frame")})})};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem system;
    system.leavesAt = 2000;
    system.add(100, EventType::kMouseMove, 5, 24);
    system.add(200, EventType::kMouseDown, 5, 24);
    system.add(300, EventType::kMouseUp, 5, 24);
    system.add(400, EventType::kMouseMove, 60, 24);
    system.add(500, EventType::kMouseMove, 5, 24);
    system.add(600, EventType::kMouseDown, 5, 24);
    system.add(700, EventType::kMouseUp, 30, 24);
    system.add(800, EventType::kMouseDown, 30, 40);
    system.add(900, EventType::kMouseUp, 30, 40);
    bool left = false;
    const Texts expected = {"mouseEnter 1 0 0", "mouseWithin 1 0 0",    "mouseDown 1 1 1",  "mouseWithin 1 1 1",
                            "mouseUp 1 0 1",    "mouseWithin 1 0 1",    "mouseLeave 1 0 1", "mouseEnter 2 0 1",
                            "mouseEnter 1 0 1", "mouseWithin 1 0 1",    "mouseDown 1 1 1",  "mouseWithin 1 1 1",
                            "mouseLeave 1 0 1", "mouseUpOutSide 1 0 1", "stage 30 40"};
    CHECK(withoutRepeats(play(tmp, system, &left)) == expected && left);
}

void testGoing(const std::filesystem::path &tmp) {
    // What is after a `go` is still done, in the new frame; the others of the old frame aren't told.
    MadeMovie made;
    made.first = {on("enterFrame", {tell("go", {number(4)}), tell("note", {symbol("went"), the("frame")})})};
    made.second = {on("enterFrame", {tell("note", {symbol("second")})})};
    made.frame = {on("enterFrame", {tell("note", {symbol("frame"), the("frame")})})};
    made.frames = 4;
    writeMovie(tmp / "a.dxr", made);
    ActingSystem system;
    CHECK(play(tmp, system) == Texts({"frame 4", "went 4"}));

    // To another movie, whose name has the extension it had once; from there it quits.
    MadeMovie other;
    other.frame = {on("exitFrame", {tell("note", {symbol("other"), the("frame"), {0x49, uint8_t(nameOf("kept"))}}),
                                    tell("quit"), tell("note", {symbol("no")})})};
    writeMovie(tmp / "b.dxr", other);
    made.first = {};
    made.second = {};
    made.frame = {on("exitFrame", {number(7),
                                   {0x4f, uint8_t(nameOf("kept"))},
                                   tell("go", {literal(0), literal(1)}),
                                   tell("note", {the("frame")})})};
    made.literals = {"last", "B.dir"};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem going;
    bool left = true;
    CHECK(play(tmp, going, &left) == Texts({"3", "other 3 7"}) && !left);
    // Neither a label nor a movie that isn't there is gone to: that ends the script alone.
    made.literals = {"first", "B.dir"};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem lost;
    CHECK(play(tmp, lost).empty());
    std::filesystem::remove(tmp / "b.dxr");
    ActingSystem staying;
    CHECK(play(tmp, staying).empty() && staying.getMillis() < staying.leavesAt);
    // One gone to before the first is drawn, in a frame it hasn't: the end.
    writeMovie(tmp / "b.dxr", other);
    made.frame = {on("enterFrame", {tell("go", {number(9), literal(1)}), tell("note", {the("frame")})})};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem ending;
    CHECK(play(tmp, ending, &left) == Texts{"0"} && !left);
    ActingSystem none;
    std::filesystem::remove(tmp / "a.dxr");
    CHECK(play(tmp, none) == Texts{"A.dxr isn't there"});
}

void testSprites(const std::filesystem::path &tmp) {
    MadeMovie made;
    // Moved, hidden and shown within one handler; the first is put back as its span ends, but not shown.
    made.frame = {on("exitFrame", {tell("look"), setSprite(1, kLocH, number(24)), tell("look"), tell("updateStage"),
                                   tell("look"), setSprite(2, kVisible, number(0)), tell("updateStage"), tell("look"),
                                   tell("note", {number(1), number(kLocH)})})};
    made.frames = 2;
    writeMovie(tmp / "a.dxr", made);
    ActingSystem system;
    const Texts noted = play(tmp, system);
    const Texts expected = {"XX....XX", "XX....XX", "..XX..XX", "..XX....", "1 13",
                            "........", "........", "........", "........", "1 13"};
    CHECK(noted == expected);
}

void testCommands(const std::filesystem::path &tmp) {
    const auto asked = [&](const std::vector<Bytes> &code, const Texts &literals = {}) {
        MadeMovie made;
        made.frame = {on("exitFrame", code), on("enterFrame", {})};
        made.literals = literals;
        made.frames = 1;
        writeMovie(tmp / "a.dxr", made);
        ActingSystem system;
        const Texts noted = play(tmp, system);
        return noted.size() == 1 ? noted[0] : "noted " + std::to_string(noted.size());
    };
    const auto note = [](const std::vector<Bytes> &values) { return tell("note", values); };
    const Texts texts = {"message", "two", "Last", "PIECE", "none", "first"};
    CHECK(asked({note({function("member", {literal(0)}), function("marker", {literal(2)})})}, texts) ==
          "(member 6 of castLib 1) 1");
    // The field's text, and a new one.
    const auto message = [&](const Bytes &property) { return joined({function("member", {literal(0)}), property}); };
    const Bytes text = {0x61, uint8_t(nameOf("text"))};
    const Bytes setText = {0x62, uint8_t(nameOf("text"))};
    CHECK(asked({note({message(text)})}, texts) == "one");
    CHECK(asked({message(joined({literal(1), setText})), note({message(text)})}, texts) == "two");
    CHECK(asked({note({function("random", {number(1)}), the("soundLevel"), the("mouseUp")})}) == "1 7 1");
    // Half a second of sound, asked of at once; then stopped.
    CHECK(asked({tell("puppetSound", {number(1), number(7)}),
                 note({function("soundBusy", {number(1)}), function("soundBusy", {number(2)})})}) == "1 0");
    // A sound by its name, though a script has it too. A film loop's middle.
    CHECK(asked({tell("puppetSound", {number(1), literal(5)}), note({function("soundBusy", {number(1)})})}, texts) ==
          "1");
    CHECK(asked({note({joined({function("member", {number(9)}), {0x61, uint8_t(nameOf("regPoint"))}})})}) ==
          "point(30, 10)");
    // What isn't there: a label, a member's number, and a cursor by it.
    const Bytes numberOfNone = joined({literal(4), number(0), number(10), {0x5c, 9}});
    CHECK(asked({note({function("marker", {literal(4)}), numberOfNone})}, texts) == "0 -1");
    CHECK(asked({tell("cursor", {function("list", {numberOfNone, number(1)})}), note({number(1)})}, texts) == "1");
    // Anything else that isn't there ends the script.
    CHECK(asked({function("member", {literal(4)}), note({number(1)})}, texts) == "noted 0");
    CHECK(asked({tell("puppetSound", {number(1), literal(4)}), note({number(1)})}, texts) == "noted 0");
    CHECK(asked({tell("go", {literal(4)}), note({number(1)})}, texts) == "noted 0");
    CHECK(asked({tell("sing"), note({number(1)})}) == "noted 0");
    CHECK(asked({note({the("weather")})}) == "noted 0");
    CHECK(asked({setSprite(120, kLocH, number(1)), setSprite(1, 99, number(1)), note({number(1)})}) == "noted 0");
}

void testNotice(const std::filesystem::path &tmp) {
    // A click made while a box is shown isn't the stage's.
    MadeMovie made;
    made.first = {on("mouseDown", {tell("note", {symbol("clicked")})})};
    made.frame = {on("exitFrame", {tell("notice"), tell("note", {symbol("after"), the("mouseDown")}), tell("quit")})};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem system;
    system.add(200, EventType::kMouseDown, 5, 24);
    system.press(300, key::kReturn);
    CHECK(play(tmp, system) == Texts({"", "after 0"}) && system.getMillis() >= 300);
    // The player leaves from the box: the script goes no further.
    ActingSystem leaving;
    leaving.leavesAt = 300;
    bool left = false;
    CHECK(play(tmp, leaving, &left) == Texts{""} && left);
}

void testBeginning(const std::filesystem::path &tmp) {
    // It goes to the label and runs the handlers there, and nothing of the frames before is seen.
    MadeMovie made;
    made.frame = {on("exitFrame", {tell("note", {symbol("exit"), the("frame")}), tell("quit")})};
    made.movies = {on("init", {tell("note", {symbol("init"), the("frame")})})};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem system;
    CHECK(play(tmp, system, nullptr, [](PlayerSetup &setup) { setup.beginning = {"Last", {"init", "missing"}, ""}; }) ==
          Texts({"init 3", "exit 3"}));
}

void testController(const std::filesystem::path &tmp) {
    MadeMovie made;
    made.first = {on("mouseDown", {tell("note", {symbol("first")})})};
    made.second = {on("mouseDown", {tell("note", {symbol("second"), the("mouseV")}), tell("quit")})};
    made.frame = {on("exitFrame", {tell("go", {the("frame")})})};
    writeMovie(tmp / "a.dxr", made);
    // From the middle to the right for 60 ms, then a press.
    GamepadState still;
    GamepadState right;
    right.axes[0] = 1;
    GamepadState pressed;
    pressed.buttons = 1u << kPadSouth;
    const auto acts = [&](ActingSystem &system) {
        system.pads = {{0, still}, {100, right}, {160, still}, {300, pressed}};
    };
    ActingSystem system;
    acts(system);
    CHECK(play(tmp, system, nullptr, [](PlayerSetup &setup) { setup.settings.emplace(); }) == Texts{"second 24"});
    // Without the game's settings it does nothing.
    ActingSystem without;
    acts(without);
    CHECK(play(tmp, without).empty());
}

void testSlowDisplay(const std::filesystem::path &tmp) {
    // Updates of the stage take as long as ever on a display that is waited for.
    constexpr size_t kUpdates = 800;
    std::vector<Bytes> code(kUpdates, tell("updateStage"));
    code.push_back(tell("quit"));
    MadeMovie made;
    made.frame = {on("exitFrame", code)};
    writeMovie(tmp / "a.dxr", made);
    const auto length = [&](uint32_t showTakes) {
        ActingSystem system;
        system.showTakes = showTakes;
        play(tmp, system);
        return int64_t(system.getMillis());
    };
    const int64_t usual = length(0);
    CHECK(usual >= 500 && usual < 600);
    for (const uint32_t takes : {3u, 5u, 17u, 34u})
        CHECK(std::abs(length(takes) - usual) < 120);

    // In a script that waits between them, each is shown.
    constexpr int kWaiting = 20;
    std::vector<Bytes> waiting;
    for (int i = 0; i < kWaiting; ++i) {
        waiting.push_back(tell("pause", {number(33)}));
        waiting.push_back(tell("updateStage"));
    }
    waiting.push_back(tell("quit"));
    made.frame = {on("exitFrame", waiting)};
    writeMovie(tmp / "a.dxr", made);
    ActingSystem system;
    system.showTakes = 17;
    play(tmp, system);
    CHECK(system.shows >= kWaiting);
}

/** Xtras over a stage of the size that Battlegammon's has. */
struct Boxes {
    ActingSystem system;
    director::Input input{system};
    director::Dialogs dialogs{system, input, "Made"};
    Surface stage;
    director::Xtras xtras;

    explicit Boxes(const std::filesystem::path &dir)
        : xtras(dialogs, [this]() -> const Surface & { return stage; }, dir / "saves", dir / "game") {
        stage.create(640, 480, PixelFormat::kRGBA32);
    }
    Value call(const std::string &name, std::vector<Value> arguments) {
        Value result;
        CHECK(xtras.call(name, arguments, result));
        return result;
    }
    Value make(const std::string &xtra) { return call("new", {call("xtra", {xtra})}); }
};

void testFiles(const std::filesystem::path &tmp) {
    test::writeFile(tmp / "game" / "Battlegammon.bbg", {1});
    test::writeFile(tmp / "game" / "other.txt", {1});
    Boxes boxes(tmp);
    const Value file = boxes.make("fileio");
    boxes.call("setfiltermask", {file, "Battlegammon files (*.bbg),*.bbg"});
    boxes.system.write(10, '1');
    boxes.system.write(20, '/'); // no name can have it
    boxes.system.press(100, key::kReturn);
    CHECK(boxes.call("displaysave", {file, "Save", "Game"}).text() == "Game1.bbg");
    // A name that is there: asked, No, then another; and given up.
    test::writeFile(tmp / "saves" / "Game1.bbg", {1});
    boxes.system.press(200, key::kReturn);
    boxes.system.press(300, key::kEscape);
    boxes.system.press(400, key::kBackspace);
    boxes.system.press(500, key::kReturn);
    CHECK(boxes.call("displaysave", {file, "Save", "Game1"}).text() == "Game.bbg");
    boxes.system.press(600, key::kReturn);
    boxes.system.press(700, key::kReturn);
    CHECK(boxes.call("displaysave", {file, "Save", "game1"}).text() == "game1.bbg");
    boxes.system.press(800, key::kEscape);
    CHECK(boxes.call("displaysave", {file, "Save", "Game"}).text().empty());
    // The player's own come first.
    boxes.system.press(900, key::kReturn);
    CHECK(boxes.call("displayopen", {file}).text() == "Game1.bbg");
    boxes.system.press(1000, key::kDown);
    boxes.system.press(1000, key::kDown);
    boxes.system.press(1100, key::kReturn);
    CHECK(boxes.call("displayopen", {file}).text() == "Battlegammon.bbg" && boxes.dialogs.shown() == 9);
    // An answer given before is taken once, and no box is shown for it.
    boxes.xtras.answer("Game7.bbg");
    CHECK(boxes.call("displayopen", {file}).text() == "Game7.bbg" && boxes.dialogs.shown() == 9);
    boxes.system.press(1200, key::kEscape);
    CHECK(boxes.call("displayopen", {file}).text().empty() && boxes.dialogs.shown() == 10);
}

void testMessages(const std::filesystem::path &tmp) {
    Boxes boxes(tmp);
    const Value messages = boxes.make("MUI");
    const auto alert = [&](const std::string &buttons) {
        auto settings = std::make_shared<PropertyList>();
        settings->items = {{Symbol{"buttons"}, Symbol{buttons}},
                           {Symbol{"title"}, "Quit"},
                           {Symbol{"message"}, "Do you want to leave the game that is being played, and all in it?"}};
        return boxes.call("alert", {messages, settings}).number();
    };
    boxes.system.press(100, key::kReturn);
    boxes.system.press(200, key::kEscape);
    CHECK(alert("YesNo") == 1 && alert("YesNo") == 2);
    // The second button, clicked; a click let go elsewhere is none.
    constexpr int kNoX = 360;
    int y = 0;
    for (int at = 250; at < 330 && y == 0; ++at) // below the text, on its button's first row
        if (boxes.system.screen.row(at)[size_t(kNoX) * 4] == 192 && at > 262)
            y = at + 4;
    boxes.system.add(300, EventType::kMouseDown, kNoX, y);
    boxes.system.add(310, EventType::kMouseUp, 5, 5);
    boxes.system.add(400, EventType::kMouseDown, kNoX, y);
    boxes.system.add(410, EventType::kMouseUp, kNoX, y);
    CHECK(alert("YesNo") == 2 && boxes.system.getMillis() >= 410 && boxes.system.getMillis() < 1000);
    // As the player leaves, every box is answered by its last button.
    CHECK(alert("YesNo") == 2 && boxes.dialogs.left() && alert("Ok") == 1);
    std::vector<Value> none;
    Value result;
    CHECK(!boxes.xtras.call("new", none, result) && !boxes.xtras.call("alert", none, result));
    std::vector<Value> unknown = {boxes.call("xtra", {"NetLingo"})};
    CHECK(!boxes.xtras.call("new", unknown, result));
}

} // namespace

static const reluva::test::Suite kSuite("director.unit.player", {
                                                                    {"order", testOrder},
                                                                    {"mouse", testMouse},
                                                                    {"going", testGoing},
                                                                    {"sprites", testSprites},
                                                                    {"commands", testCommands},
                                                                    {"notice", testNotice},
                                                                    {"beginning", testBeginning},
                                                                    {"controller", testController},
                                                                    {"slow display", testSlowDisplay},
                                                                    {"files", testFiles},
                                                                    {"messages", testMessages},
                                                                });
