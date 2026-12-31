// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A 16-bit program run for a player, on a system with no window: what it's
// given, what's on the screen, its help, and leaving it.
//
//   reluva-tests common.unit.win16_host

#include "audio/mixer.h"
#include "common/headless_system.h"
#include "common/stream.h"
#include "emulation/x86/win16_host.h"
#include "tests/support/help_writer.h"
#include "tests/support/test.h"
#include "tests/support/win16_program.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::x86::win16;
using test::LoggedMessage;
namespace stdfs = std::filesystem;

/** The player, who does something at a time or looks at the screen. */
class Player : public HeadlessSystem {
public:
    void at(uint64_t time, Event event) {
        _steps.emplace_back(time, [this, event] { _events.push_back(event); });
    }
    void at(uint64_t time, std::function<void()> look) { _steps.emplace_back(time, std::move(look)); }
    void press(uint64_t time, uint32_t key) {
        at(time, {.type = EventType::kKeyDown, .key = key});
        at(time, {.type = EventType::kKeyUp, .key = key});
    }
    void click(uint64_t time, int x, int y) {
        for (const EventType type : {EventType::kMouseDown, EventType::kMouseUp})
            at(time, {.type = type, .mouseX = x, .mouseY = y, .button = MouseButton::kLeft, .clicks = 1});
    }

    Error initGraphics(int width, int height, PixelFormat format) override {
        _format = format;
        return HeadlessSystem::initGraphics(width, height, format);
    }
    void setPalette(const Color *colors, int start, int count) override {
        std::copy_n(colors, count, _palette.begin() + start);
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        CHECK(screen.format == _format && screen.w == width() && screen.h == height());
        _screen = screen;
    }
    bool pollEvent(Event &event) override {
        while (_events.empty() && !_steps.empty() && _steps.front().first <= getMillis()) {
            const auto step = std::move(_steps.front().second);
            _steps.pop_front();
            step();
        }
        if (_events.empty())
            return false;
        event = _events.front();
        _events.pop_front();
        return true;
    }
    bool readGamepad(GamepadState &out) override {
        out = pad;
        return true;
    }
    void showError(const std::string &title, const std::string &text) override { errors += title + ": " + text; }

    bool isHelpShown() const { return _format == PixelFormat::kRGBA32; }
    /** A pixel's colour, as 0xrrggbb. */
    uint32_t pixel(int x, int y) const {
        if (isHelpShown()) {
            const uint8_t *p = _screen.row(y) + size_t(x) * 4;
            return uint32_t(p[0] << 16 | p[1] << 8 | p[2]);
        }
        const Color &c = _palette[_screen.row(y)[x]];
        return uint32_t(c.r << 16 | c.g << 8 | c.b);
    }
    /** How many of the pixels in a rectangle aren't white. */
    int inked(const Rect &in) const {
        int count = 0;
        for (int y = in.top; y < in.bottom; ++y)
            for (int x = in.left; x < in.right; ++x)
                count += pixel(x, y) != 0xffffff;
        return count;
    }

    GamepadState pad;
    std::string errors;

private:
    std::deque<std::pair<uint64_t, std::function<void()>>> _steps;
    std::deque<Event> _events;
    std::array<Color, 256> _palette{};
    Surface _screen;
    PixelFormat _format = PixelFormat::kCLUT8;
};

/** The game: the test's program, in a folder of its own. */
struct Game {
    explicit Game(const stdfs::path &folder) {
        options.name = "Game";
        options.program = "GAME.EXE";
        options.game = folder / "game";
        options.saves = folder / "saves";
        stdfs::create_directories(options.game);
        CHECK(writeFile(options.game / "Game.exe", test::makeWin16Program("GAME")));
    }
    /** What the program wrote down, but for the mouse's moves unless they're asked for. */
    std::vector<LoggedMessage> log(bool withMoves = false) const {
        std::vector<uint8_t> file;
        CHECK(readFile(options.saves / "LOG.DAT", file) && file.size() % 8 == 0);
        std::vector<LoggedMessage> messages;
        for (size_t i = 0; i + 8 <= file.size(); i += 8) {
            const auto word = [&](size_t at) { return uint16_t(file[i + at] | file[i + at + 1] << 8); };
            if (word(0) != kMouseMove || withMoves)
                messages.push_back({word(0), word(2), word(4), word(6)});
        }
        return messages;
    }
    /** Each message's number and wParam, in hex. */
    std::string brief() const {
        std::string text;
        for (const LoggedMessage &m : log()) {
            char s[16];
            std::snprintf(s, sizeof s, "%x:%x ", unsigned(m.message), unsigned(m.word));
            text += s;
        }
        return text;
    }

    x86::Win16HostOptions options;
};

void testInput(const stdfs::path &folder) {
    Game game(folder);
    Player player;
    int typed = 0;
    player.at(100, [&] {
        typed = player.inked(Rect(0, 0, 640, 60));
        CHECK(typed == 0 && player.pixel(320, 240) == 0xffffff);
    });
    player.press(200, 'a');
    player.click(300, 30, 40);
    player.at(400, [&] { CHECK(player.inked(Rect(0, 0, 640, 60)) > 0); });
    player.press(500, 'x');
    CHECK(!x86::runWin16Program(player, game.options));
    CHECK(game.brief() == "100:41 102:61 101:41 201:1 202:0 100:58 ");
    const auto log = game.log();
    CHECK(log[3].low == 30 && log[3].high == 40);
    // Written beside the player's copy, not in it.
    CHECK(!stdfs::exists(game.options.game / "LOG.DAT"));
    CHECK(player.cursorVisible() && player.cursor().empty());
}

// A button's events bring where the mouse is with them, but aren't moves.
void testStill(const stdfs::path &folder) {
    Game game(folder);
    Player player;
    player.at(100, {.type = EventType::kMouseMove, .mouseX = 30, .mouseY = 40});
    player.click(300, 30, 40);
    player.at(400, {.type = EventType::kMouseMove, .mouseX = 30, .mouseY = 40});
    player.press(500, 'x');
    CHECK(!x86::runWin16Program(player, game.options));
    std::vector<uint16_t> messages;
    for (const LoggedMessage &m : game.log(true))
        if (m.message == kMouseMove || m.message == kLeftDown || m.message == kLeftDown + 1)
            messages.push_back(m.message);
    CHECK(messages == std::vector<uint16_t>({kMouseMove, kLeftDown, kLeftDown + 1}));
}

void testControls(const stdfs::path &folder) {
    Game game(folder);
    game.options.controls = {{"game", "write", "Write", {"key:B"}, 'b'}, {"game", "press", "Press", {}, 0, 0, 0}};
    game.options.settings = {{"binding.game.write", "key:F9"}, {"binding.game.press", "pad:GamepadFaceDown"}};
    Player player;
    player.press(200, key::kF1 + 8);
    player.press(400, 'b'); // another's now
    // In a message box, every key is itself.
    player.press(600, 'm');
    player.press(700, 'b');
    player.press(800, key::kReturn);
    player.at(900, [&] { player.pad.buttons = 1u << kPadSouth; });
    player.at(950, [&] { player.pad.buttons = 0; });
    player.press(1000, 'x');
    CHECK(!x86::runWin16Program(player, game.options));
    CHECK(game.brief() == "100:42 102:62 101:42 100:4d 102:6d 101:d 201:1 202:0 100:58 ");
}

void testPointer(const stdfs::path &folder) {
    Game game(folder);
    Player player;
    player.at(100, {.type = EventType::kMouseMove, .mouseX = 700, .mouseY = 300});
    player.at(200, [&] { CHECK(player.cursorVisible() && player.inked(Rect(95, 45, 115, 65)) == 0); });
    // Moved by the program, it's drawn, and buttons are pressed there.
    player.press(300, key::kRight);
    player.at(400, [&] {
        CHECK(!player.cursorVisible() && player.pixel(100, 50) == 0 && player.inked(Rect(95, 45, 115, 65)) > 20);
    });
    player.click(500, 639, 300);
    player.at(600, {.type = EventType::kMouseMove, .mouseX = 200, .mouseY = 210});
    player.at(700, [&] { CHECK(player.cursorVisible() && player.inked(Rect(95, 45, 115, 65)) == 0); });
    player.click(800, 200, 210);
    player.press(900, 'x');
    CHECK(!x86::runWin16Program(player, game.options));
    std::vector<Point> moved;
    std::vector<Point> clicked;
    for (const LoggedMessage &m : game.log(true))
        if (m.message == kMouseMove)
            moved.emplace_back(m.low, m.high);
        else if (m.message == kLeftDown)
            clicked.emplace_back(m.low, m.high);
    // No further than the screen goes.
    CHECK(std::ranges::find(moved, Point(639, 300)) != moved.end());
    CHECK(clicked == std::vector<Point>({Point(100, 50), Point(200, 210)}));
}

void testHelp(const stdfs::path &folder) {
    Game game(folder);
    game.options.width = 800;
    game.options.height = 600;
    std::string titles;
    game.options.editHelpTopic = [&](const std::string &title) {
        titles += title + ", ";
        return title;
    };
    CHECK(writeFile(game.options.game / "GAME.HLP", test::makeOldHelp()));
    CHECK(writeFile(game.options.game / "Another.hlp", test::makeOldHelp()));
    Player player;
    uint32_t corner = 0;
    player.press(200, 'h');
    player.at(300, [&] {
        // In the middle of a larger screen, whose edge is as it was.
        CHECK(player.isHelpShown() && player.cursorVisible());
        corner = player.pixel(10, 10);
        CHECK(corner == 0xffffff && player.pixel(400, 300) != corner);
    });
    player.press(400, 'a'); // not the program's
    player.at(450, {.type = EventType::kMouseMove, .mouseX = 200, .mouseY = 210});
    player.press(500, key::kEscape);
    player.at(600, [&] { CHECK(!player.isHelpShown() && player.pixel(400, 300) == 0xffffff); });
    player.click(700, 200, 210);
    player.press(800, 't');
    player.at(900, [&] { CHECK(player.isHelpShown()); });
    player.press(1000, key::kEscape);
    player.at(1050, [&] { CHECK(titles == "Ants (id=0x100), , Nest (id=0x200), "); }); // read once
    player.press(1100, 'o');
    player.press(1200, key::kEscape);
    player.press(1300, 'x');
    CHECK(!x86::runWin16Program(player, game.options));
    CHECK(player.errors.empty() && titles.size() == 2 * std::string("Ants (id=0x100), , Nest (id=0x200), ").size());
    CHECK(game.brief() == "100:48 102:68 101:48 201:1 202:0 100:54 102:74 101:54 100:4f 102:6f 101:4f 100:58 ");
}

void testMissingHelp(const stdfs::path &folder) {
    Game game(folder);
    Player player;
    player.press(200, 'o');
    player.press(300, 'x');
    CHECK(!x86::runWin16Program(player, game.options));
    CHECK(player.errors == "Game's help can't be shown: ANOTHER.HLP is missing.");
}

void testLeaving(const stdfs::path &folder) {
    Game game(folder);
    std::string asked;
    bool leaves = false;
    game.options.confirmQuit = [&](bool toLauncher) {
        asked += toLauncher ? "launcher " : "quit ";
        return leaves;
    };
    CHECK(writeFile(game.options.game / "GAME.HLP", test::makeOldHelp()));
    Player player;
    player.at(100, {.type = EventType::kQuit});
    player.press(200, 'a');
    player.press(300, 'h');
    player.at(400, {.type = EventType::kReturnToLauncher});
    player.at(500, [&] {
        CHECK(player.isHelpShown());
        leaves = true;
    });
    player.at(600, {.type = EventType::kQuit}); // from the help
    CHECK(!x86::runWin16Program(player, game.options));
    CHECK(asked == "quit launcher quit " && player.getMillis() < 700);
    // Without being asked, it's at once.
    game.options.confirmQuit = {};
    Player other;
    other.at(100, {.type = EventType::kReturnToLauncher});
    CHECK(!x86::runWin16Program(other, game.options) && other.getMillis() < 200);
}

void testSound(const stdfs::path &folder) {
    Game game(folder);
    const auto hasLibrary = [&] {
        Player player;
        player.press(200, 's');
        player.press(300, 'x');
        CHECK(!x86::runWin16Program(player, game.options));
        const auto log = game.log();
        const auto found = std::ranges::find(log, test::kLoggedSound, &LoggedMessage::message);
        return found != log.end() && found->word == 1;
    };
    CHECK(!hasLibrary());
    audio::Mixer mixer(22050);
    game.options.mixer = &mixer;
    CHECK(hasLibrary());
}

void testNoProgram(const stdfs::path &folder) {
    Game game(folder);
    game.options.program = "OTHER.EXE";
    Player player;
    CHECK(x86::runWin16Program(player, game.options).message == "OTHER.EXE is missing from the game's folder.");
}

} // namespace

static const test::Suite kSuite("common.unit.win16_host", {{"input", testInput},
                                                           {"a still mouse", testStill},
                                                           {"controls", testControls},
                                                           {"pointer", testPointer},
                                                           {"help", testHelp},
                                                           {"missing help", testMissingHelp},
                                                           {"leaving", testLeaving},
                                                           {"sound", testSound},
                                                           {"no program", testNoProgram}});
