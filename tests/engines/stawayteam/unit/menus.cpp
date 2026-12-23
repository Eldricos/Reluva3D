// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The menus' parts: the game's fonts as its text is drawn with them,
// buttons, their labels, shortcuts and clicks, the credits' lines, and the
// team selection's roster, mission and rules.

#include "engines/stawayteam/ui/briefing.h"
#include "engines/stawayteam/ui/debriefing.h"
#include "engines/stawayteam/ui/escape_menu.h"
#include "engines/stawayteam/ui/layout.h"
#include "engines/stawayteam/ui/save_menu.h"
#include "engines/stawayteam/ui/sound_options.h"
#include "engines/stawayteam/ui/static_text.h"
#include "engines/stawayteam/game/campaign.h"
#include "engines/stawayteam/ui/button.h"
#include "engines/stawayteam/ui/credits.h"
#include "engines/stawayteam/ui/font.h"
#include "engines/stawayteam/ui/key_config.h"
#include "engines/stawayteam/ui/main_menu.h"
#include "engines/stawayteam/ui/music.h"
#include "engines/stawayteam/ui/objectives_window.h"
#include "engines/stawayteam/game/bindings.h"
#include "engines/stawayteam/game/controls.h"
#include "engines/stawayteam/game/options.h"
#include "engines/stawayteam/game/original_save.h"
#include "engines/stawayteam/game/team.h"
#include "engines/stawayteam/ui/team_selection.h"
#include "engines/stawayteam/ui/widgets.h"

#include "tests/engines/stawayteam/support.h"
#include "tests/support/test.h"

#include <array>
#include <cstdio>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stawayteam;

namespace {

void testFont() {
    MemoryArchive data;
    // A and B, 3 and 4 pixels wide: a font without lower case.
    data.files["Cache/Fonts/Test.seq16"] = fontFile({solidFrame(3, 5, 0xffff), solidFrame(4, 5, 0xffe0)}, 65);
    Font font;
    CHECK(font.load(data, "Missing"));
    CHECK(!font.load(data, "Test") && font.loaded());
    CHECK(font.width("AB") == 7);
    CHECK(font.width("ab") == 7); // drawn as capitals
    CHECK(font.width("A\x01"
                     "B") == 7);  // control characters left out
    CHECK(font.width("Z?") == 6); // characters it hasn't got drawn as its first
    CHECK(font.baseline() == 11);
    // Lines broken at spaces, at line breaks, and narrower beside a picture.
    CHECK((font.wrap("AB AB AB", 17) == std::vector<std::string>{"AB AB", "AB"}));
    CHECK((font.wrap("AB AB AB", 17, 5, 1) == std::vector<std::string>{"AB", "AB AB"}));
    CHECK((font.wrap("AB\n\nB", 0) == std::vector<std::string>{"AB", "", "B"}));
}

void testButtons() {
    MemoryArchive data;
    data.files["Cache/Interface/Screens/Menu/Button Default.frm16"] = solidFrame(40, 10, 0x001f);
    ButtonGroup group;
    group.setOrigin(100, 50);
    for (int i = 0; i < 2; ++i) {
        Button button(data, "Menu", "Button", 0, i * 20);
        button.setLabel(i == 0 ? "PLAY &NETWORK GAME" : "&QUIT", nullptr, 0, 0);
        group.add(std::move(button));
    }
    CHECK(group.buttons()[0].label() == "PLAY NETWORK GAME" && group.buttons()[0].shortcut() == 'n');
    CHECK(group.buttons()[1].width() == 40 && group.buttons()[1].shortcut() == 'q');

    // An enabled button's shortcut underlined in light blue a row under
    // the baseline, kept inside the button, 1 in from the character's
    // sides: B, 4 wide, after A, 3, the label centred in 40.
    data.files["Cache/Fonts/Test.seq16"] = fontFile({solidFrame(3, 5, 0xffff), solidFrame(4, 5, 0xffe0)}, 65);
    Font font;
    CHECK(!font.load(data, "Test"));
    Button underlined(data, "Menu", "Button", 0, 0);
    underlined.setLabel("A&B", &font, 0, 0);
    Surface surface;
    surface.create(40, 10, PixelFormat::kRGBA32);
    underlined.draw(surface, 0, 0, true, false);
    const auto lit = [&](int x) {
        const uint8_t *p = surface.row(9) + x * 4;
        return p[0] == 63 && p[1] == 154 && p[2] == 255;
    };
    CHECK(!lit(19) && lit(20) && lit(21) && !lit(22));
    underlined.setEnabled(false);
    surface.create(40, 10, PixelFormat::kRGBA32);
    underlined.draw(surface, 0, 0, false, false);
    CHECK(!lit(20));

    // Its label lit under the mouse and 0.66 bright away from it, a
    // quarter of its colour in the toolkit's steps; at 4 a second, the
    // label dims from one to the other in a quarter of a second.
    Button fading(data, "Menu", "Button", 0, 0);
    fading.setLabel("A&B", &font, 0, 0);
    fading.setFadeRate(4.0f);
    const auto label = [&](bool hover, uint64_t now) {
        surface.create(40, 10, PixelFormat::kRGBA32);
        fading.draw(surface, 0, 0, hover, false, now);
        return int(surface.row(2)[17 * 4]);
    };
    const int whole = label(true, 1000);
    CHECK(whole > 200);
    CHECK(label(false, 1100) == whole);
    CHECK(label(false, 1200) == whole * 128 / 256);
    CHECK(label(false, 1300) == whole * 64 / 256);
    CHECK(label(false, 2000) == whole * 64 / 256);

    // With the focus, the arrows and Tab move it round the buttons, and
    // Enter presses the one that has it.
    group.setFocus(0);
    Event arrow;
    arrow.type = EventType::kKeyDown;
    arrow.key = key::kDown;
    CHECK(group.handleEvent(arrow, nullptr) == -1 && group.focus() == 1);
    arrow.key = key::kTab;
    CHECK(group.handleEvent(arrow, nullptr) == -1 && group.focus() == 0);
    arrow.key = key::kUp;
    CHECK(group.handleEvent(arrow, nullptr) == -1 && group.focus() == 1);
    CHECK(group.pressFocused(0, nullptr) == 1);

    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = 'q';
    // A shortcut is taken only with Alt held, and not Ctrl.
    CHECK(group.handleEvent(ev, nullptr) == -1);
    ev.mods = keymod::kAlt;
    CHECK(group.handleEvent(ev, nullptr) == 1);
    ev.key = 'Q';
    CHECK(group.handleEvent(ev, nullptr) == 1);
    ev.mods = keymod::kAlt | keymod::kCtrl;
    CHECK(group.handleEvent(ev, nullptr) == -1);
    // A click: down and up on the same button chooses it; let go off it, nothing.
    Event mouse;
    mouse.button = MouseButton::kLeft;
    mouse.type = EventType::kMouseDown;
    mouse.mouseX = 110;
    mouse.mouseY = 55;
    CHECK(group.handleEvent(mouse, nullptr) == -1);
    mouse.type = EventType::kMouseUp;
    CHECK(group.handleEvent(mouse, nullptr) == 0);
    mouse.type = EventType::kMouseDown;
    CHECK(group.handleEvent(mouse, nullptr) == -1);
    mouse.type = EventType::kMouseUp;
    mouse.mouseY = 75;
    CHECK(group.handleEvent(mouse, nullptr) == -1);
}

void testCredits() {
    // Comments left out, blank lines kept, the line ends' CR dropped, and
    // a line cut at 255 characters.
    const Font font;
    const CreditsRoll roll("// comment\r\n_Heading\r\n\r\nRole: Name\n/also a comment\n" + std::string(300, 'x'), font);
    CHECK(roll.lines().size() == 4);
    CHECK(roll.lines()[0] == "_Heading" && roll.lines()[1].empty() && roll.lines()[2] == "Role: Name");
    CHECK(roll.lines()[3].size() == 255);

    // A heading's line fades as its text does: whole across the middle,
    // part see-through toward the edges.
    MemoryArchive data;
    data.files["Cache/Fonts/Test.seq16"] = fontFile({solidFrame(3, 5, 0xffff), solidFrame(4, 5, 0xffe0)}, 65);
    Font drawn;
    CHECK(!drawn.load(data, "Test"));
    std::string headings;
    for (int i = 0; i < 20; ++i)
        headings += "_AB\n";
    CreditsRoll heading(headings, drawn);
    bool whole = false;
    bool faded = false;
    for (uint64_t now = 0; now < 20000; now += 50) {
        Surface screen;
        screen.create(40, 60, PixelFormat::kRGBA32);
        heading.draw(screen, 0, 0, 40, 60, now);
        for (int y = 0; y < 60; ++y) {
            const uint8_t *p = screen.row(y) + 20 * 4;
            if (p[1] == 0 && p[2] == 0 && p[0] == 0x9c)
                whole = true;
            else if (p[1] == 0 && p[2] == 0 && p[0] > 0 && p[0] < 0x9c)
                faded = true;
        }
    }
    CHECK(whole && faded);
}

void testRandomNumbers() {
    // The briefing's: 1 number of 3 digits a row, 3 rows; idle 5 seconds,
    // then 10 changes 0.03 seconds apart, and idle again (0x54ca10).
    TextObject def;
    CHECK(!readTextObject("CMenuDefinition\n{\nNernie=Array\n{\nItem Count=1\nNernie=CRandomNumberNernie\n{\n"
                          "Position=61,161\nFont=Numbers Gold\nWidth of Numbers=3\nColumn Width=1\nColumn Height=3\n"
                          "Space Between Columns=5\nSpace Between Rows=2\nIdle Time=5\nTime Between Changes=0.03\n"
                          "Number of Changes=10\n}\n}\n}\n",
                          def));
    MemoryArchive data;
    std::vector<RandomNumbers> numbers = readRandomNumbers(data, &def, 1);
    CHECK(numbers.size() == 1 && numbers[0].numbers().size() == 3 && numbers[0].numbers()[0].size() == 3);
    RandomNumbers &n = numbers[0];
    const auto shown = n.numbers();
    n.update(4.9f);
    CHECK(n.numbers() == shown);
    int changes = 0;
    auto before = n.numbers();
    for (int i = 0; i < 100; ++i) {
        n.update(0.031f);
        if (n.numbers() != before)
            ++changes;
        before = n.numbers();
    }
    CHECK(changes == 10);
}

void testWidgets() {
    MemoryArchive data;
    data.files["Cache/Fonts/Test.seq16"] = fontFile({solidFrame(3, 5, 0xffff), solidFrame(4, 5, 0xffe0)}, 65);
    Font font;
    CHECK(!font.load(data, "Test"));
    image::Image picture;
    picture.w = 40;
    picture.h = 10;
    picture.rgba.assign(40 * 10 * 4, 200);
    // Dimmed, its colours scaled and its alpha kept.
    const image::Image dim = dimmed(picture, 0.5f);
    CHECK(dim.rgba[0] == 100 && dim.rgba[3] == 200);

    PictureButton button(picture, "CA&NCEL", &font);
    button.setPosition(10, 20);
    CHECK(button.label() == "CANCEL");
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = 'n';
    ev.mods = keymod::kAlt;
    CHECK(button.handleEvent(ev, 100, 100, nullptr));
    Event mouse;
    mouse.button = MouseButton::kLeft;
    mouse.mouseX = 115;
    mouse.mouseY = 125;
    mouse.type = EventType::kMouseDown;
    CHECK(!button.handleEvent(mouse, 100, 100, nullptr));
    mouse.type = EventType::kMouseUp;
    CHECK(button.handleEvent(mouse, 100, 100, nullptr));

    // A toggle: its box, the label, and 1 between them.
    image::Image box;
    box.w = box.h = 5;
    box.rgba.assign(5 * 5 * 4, 255);
    Toggle toggle(box, box, "AB", &font);
    CHECK(toggle.width() == 5 + 7 + 1 && toggle.height() == 5);
    mouse.mouseX = 2;
    mouse.mouseY = 2;
    mouse.type = EventType::kMouseDown;
    CHECK(!toggle.handleEvent(mouse, 0, 0));
    mouse.type = EventType::kMouseUp;
    CHECK(toggle.handleEvent(mouse, 0, 0));
}

void testToolkit() {
    MemoryArchive data;
    // A font whose baseline is 11: 2 fifths.
    data.files["Cache/Fonts/Test.seq16"] = fontFile({solidFrame(3, 5, 0xffff), solidFrame(4, 5, 0xffe0)}, 65);
    Font font;
    CHECK(!font.load(data, "Test"));

    // A raised frame 2 thick: light on top and left, dark on the right
    // and bottom; inside it, as it was.
    Surface s;
    s.create(10, 10, PixelFormat::kRGBA32);
    drawBevel(s, 0, 0, 10, 10, 2, true);
    CHECK(s.row(0)[0] == 0xc8 && s.row(1)[1 * 4] == 0xc8 && s.row(5)[9 * 4] == 0x50 && s.row(9)[5 * 4] == 0x50);
    CHECK(s.row(5)[5 * 4] == 0);

    // A slider: as high as the baseline, 4 fifths and 2; dragged, its value
    // follows the mouse, kept to 0-99.
    Slider slider(&font, 100, {});
    slider.setWidth(112);
    slider.setPosition(0, 0);
    CHECK(slider.height() == 11 + 8 + 2);
    Event mouse;
    mouse.button = MouseButton::kLeft;
    mouse.type = EventType::kMouseDown;
    mouse.mouseX = 6 + 50;
    mouse.mouseY = 5;
    CHECK(slider.handleEvent(mouse, 0, 0) && slider.value() == 50);
    mouse.type = EventType::kMouseMove;
    mouse.mouseX = 500;
    CHECK(slider.handleEvent(mouse, 0, 0) && slider.value() == 99);
    mouse.type = EventType::kMouseUp;
    CHECK(!slider.handleEvent(mouse, 0, 0));
    mouse.type = EventType::kMouseMove;
    mouse.mouseX = 0;
    CHECK(!slider.handleEvent(mouse, 0, 0) && slider.value() == 99);
    // Clicked, it has the keys: Home to 0, Right a step up, Left a step
    // down, End to the top; Up and Down aren't its.
    Event press;
    press.type = EventType::kKeyDown;
    press.key = key::kHome;
    CHECK(slider.handleEvent(press, 0, 0) && slider.value() == 0);
    press.key = key::kRight;
    CHECK(slider.handleEvent(press, 0, 0) && slider.value() == 5);
    press.key = key::kUp;
    CHECK(!slider.handleEvent(press, 0, 0) && slider.value() == 5);
    press.key = key::kLeft;
    CHECK(slider.handleEvent(press, 0, 0) && slider.value() == 0);
    press.key = key::kEnd;
    CHECK(slider.handleEvent(press, 0, 0) && slider.value() == 99);

    // Its thumb's texture starts at the thumb's top left, not the screen's.
    image::Image fill;
    fill.w = 3;
    fill.h = 3;
    for (int i = 0; i < 9; ++i)
        fill.rgba.insert(fill.rgba.end(), {uint8_t(i * 20), 7, 9, 255});
    Slider textured(&font, 100, fill);
    textured.setWidth(112);
    textured.setPosition(4, 4);
    Surface screen;
    screen.create(130, 40, PixelFormat::kRGBA32);
    textured.draw(screen, 0, 0);
    const uint8_t *inside = screen.row(6) + 6 * 4;
    CHECK(inside[0] == 8 * 20 && inside[1] == 7);

    // A check box: its box the baseline and 2, then the label; a click or
    // its key turns it over.
    CheckBox box("&Pause", &font);
    CHECK(box.label() == "Pause" && box.height() == 13);
    Event key;
    key.type = EventType::kKeyDown;
    key.key = 'p';
    key.mods = keymod::kAlt;
    CHECK(box.handleEvent(key, 0, 0) && box.checked());
    CHECK(box.handleEvent(key, 0, 0) && !box.checked());
}

void testOptions(const std::filesystem::path &tmp) {
    // Without a file, the program's defaults; set, written and read back.
    const std::filesystem::path file = tmp / "saves" / "options.ini";
    GameOptions options;
    options.load(file);
    CHECK(options.scrollSpeed == 450.0f && options.scrollAccel == 15.0f && options.pauseWhenHit &&
          options.brightness == 1.0f);
    options.scrollSpeed = 900.0f;
    options.pauseWhenHit = false;
    options.brightness = 1.25f;
    options.save();
    GameOptions again;
    again.load(file);
    CHECK(again.scrollSpeed == 900.0f && !again.pauseWhenHit && again.brightness == 1.25f &&
          again.scrollAccel == 15.0f);

    // The sound's: defaults, then set and read back; on the mixer, music
    // -8 dB and effects whole, the master over both; muted, its least.
    CHECK(again.masterVolume == 0 && again.musicVolume == -800 && again.effectsVolume == 1.0f && again.stereo &&
          again.playVoiceovers && again.mixingChannels == 32);
    audio::Mixer mixer(22050);
    again.applySound(mixer);
    CHECK(mixer.typeVolume(audio::SoundType::kMusic) == 102 &&
          mixer.typeVolume(audio::SoundType::kEffects) == audio::kMaxVolume);
    again.masterVolume = -2000;
    again.musicMute = true;
    again.stereo = false;
    again.mixingChannels = 5;
    again.save();
    GameOptions third;
    third.load(file);
    CHECK(third.masterVolume == -2000 && third.musicMute && !third.stereo && third.mixingChannels == 5);
    third.applySound(mixer);
    CHECK(mixer.typeVolume(audio::SoundType::kEffects) == 26 && mixer.typeVolume(audio::SoundType::kMusic) == 1);

    // The brightness adds to each colour: at 1.25, 32 (red and blue in
    // 8s, green in 4s), kept to 255; under 1.0625, nothing.
    Surface screen;
    screen.create(2, 1, PixelFormat::kRGBA32);
    uint8_t *p = screen.row(0);
    p[0] = 10;
    p[1] = 20;
    p[2] = 240;
    brightenScreen(screen, 1.25f);
    CHECK(p[0] == 42 && p[1] == 52 && p[2] == 255);
    brightenScreen(screen, 1.05f);
    CHECK(p[0] == 42);
    brightenScreen(screen, 1.1f);
    CHECK(p[0] == 50 && p[1] == 64);
    // Faded to half, as the briefing's EXIT ends: 64 taken away.
    brightenScreen(screen, 0.5f);
    CHECK(p[0] == 0 && p[1] == 0 && p[2] == 191);
}

void testControls() {
    // The program's 48 actions, their default bindings shown as the
    // keyboard screen shows them.
    const auto &actions = gameActions();
    CHECK(actions.size() == 48 && std::string(actions[0].name) == "Walk");
    Controls controls;
    CHECK(controls.text(0) == "W");
    CHECK(controls.text(3) == "Left");
    CHECK(controls.text(21) == "], Wheel Down");
    CHECK(controls.text(25).empty());
    CHECK(keyName(0x4e) == "Num +" && scanCode('w') == 0x11 && scanCode(key::kKpPlus) == 0x4e &&
          scanCode(key::kLeft) == 0x14b);
    // Keys go by their place, and are named as the player's layout names them.
    Event q;
    q.key = 'a';
    q.place = 0x14;
    CHECK(scanCode(q) == 0x10 && keyPlace(0x10) == 0x14 && keyPlace(0x11d) == 0xe4);
    q.place = 0;
    CHECK(scanCode(q) == 0x1e);
    const KeyLabels french = [](int code) -> std::string {
        if (code == 0x10)
            return "A";
        if (code == 0x03)
            return "\xc3\x89";
        if (code == 0x56)
            return "<";
        return code == 0x2a ? "Left Shift" : "";
    };
    CHECK(keyName(0x10, french) == "A" && keyName(0x03, french) == "\xc9" && keyName(0x56, french) == "<");
    CHECK(keyName(0x2a, french) == "Shift" && keyName(0x11, french) == "W" && keyName(0x56).empty());
    // Where the system names keys itself, as Windows does in its language,
    // its names are taken for every key, as the game's are.
    const KeyLabels german = [](int code) -> std::string {
        if (code == 0x2a)
            return "Umschalt";
        return code == 0x14b ? "Nach-links" : "";
    };
    CHECK(keyName(0x2a, french, german) == "Umschalt" && keyName(0x14b, {}, german) == "Nach-links" &&
          keyName(0x10, french, german) == "A" && keyName(0x4e, {}, german) == "Num +");

    // Binding a key another action has takes it from that one.
    const auto lost = controls.bindKey(25, 0x11, 0);
    CHECK(lost.size() == 1 && lost[0] == "Walk" && controls.text(25) == "W" && controls.text(0).empty());
    CHECK(controls.bindKey(1, 0x13, 0x2a).empty() && controls.text(1) == "Shift+R");
    controls.clearKey(21);
    CHECK(controls.text(21) == "Wheel Down");
    // A joystick's button likewise.
    CHECK(controls.bindJoystick(7, 2).empty() && controls.text(7) == "Enter, Joy Button 3");
    // The stick's left is its button 28 (0x4e14a0).
    CHECK(controls.bindJoystick(6, JoystickDirections::kFirstButton + 4).empty());
    CHECK(controls.text(6).ends_with(", Joy Left"));
    // The stick and hat as those buttons (0x4e11b0): pushed left past a
    // fifth of its way, its left's pressed; back in, let go; the hat's up
    // and right at once; still for 30 seconds, let go.
    JoystickDirections js;
    Event axis;
    axis.type = EventType::kJoyAxis;
    axis.joyAxis = 0;
    axis.joyValue = -30000;
    std::vector<Event> moved = js.handle(axis, 100000);
    CHECK(moved.size() == 1 && moved[0].type == EventType::kJoyButtonDown && moved[0].joyButton == 28);
    axis.joyValue = -3000;
    moved = js.handle(axis, 101000);
    CHECK(moved.size() == 1 && moved[0].type == EventType::kJoyButtonUp && moved[0].joyButton == 28);
    Event hat;
    hat.type = EventType::kJoyHat;
    hat.joyHat = joyhat::kUp | joyhat::kRight;
    moved = js.handle(hat, 102000);
    CHECK(moved.size() == 2 && moved[0].joyButton == 25 && moved[1].joyButton == 26);
    axis.joyValue = -30000;
    moved = js.handle(axis, 103000);
    CHECK(moved.size() == 1 && moved[0].joyButton == 28);
    CHECK(js.update(120000).empty());
    moved = js.update(133500);
    CHECK(moved.size() == 1 && moved[0].type == EventType::kJoyButtonUp && moved[0].joyButton == 28);
    const auto gone = controls.bindJoystick(8, 2);
    CHECK(gone.size() == 1 && gone[0] == "Pause" && controls.text(7) == "Enter");

    // Kept as the program keeps them, and read back; reset, the defaults.
    Config file;
    controls.scheme = 1;
    controls.save(file);
    CHECK(file.get("NO JOYSTICK Control Configuration", "Movement Walk") == "0,0,0,0");
    Controls again;
    again.load(file);
    CHECK(again.text(25) == "W" && again.text(1) == "Shift+R" && again.scheme == 1);
    again.reset();
    CHECK(again.text(0) == "W" && again.text(25).empty());

    // The keyboard screen: a click on Walk waits for a key; Esc gives up,
    // the binding kept; Delete takes the key away; Enter presses EXIT.
    MemoryArchive data;
    data.files["Cache/Fonts/Trek Small.seq16"] = fontFile({solidFrame(3, 5, 0xffff)}, 65);
    TextObject rules;
    GameOptions options;
    KeyConfigScreen screen(data, rules, options);
    Event click;
    click.button = MouseButton::kLeft;
    click.mouseX = 10;
    click.mouseY = 2 + 0x18 + 5;
    const auto clickWalk = [&] {
        click.type = EventType::kMouseDown;
        (void)screen.handleEvent(click, nullptr, 0);
        click.type = EventType::kMouseUp;
        (void)screen.handleEvent(click, nullptr, 0);
    };
    Event press;
    press.type = EventType::kKeyDown;
    clickWalk();
    press.key = key::kEscape;
    CHECK(!screen.handleEvent(press, nullptr, 0) && options.controls.text(0) == "W");
    clickWalk();
    press.key = key::kDelete;
    CHECK(!screen.handleEvent(press, nullptr, 0) && options.controls.text(0).empty());
    // A key is bound as every key is let go, with the one held before it,
    // whatever it is; 1-6 are the program's and can't be bound.
    const auto key = [&](EventType type, uint32_t k) {
        press.type = type;
        press.key = k;
        (void)screen.handleEvent(press, nullptr, 0);
    };
    clickWalk();
    key(EventType::kKeyDown, key::kLShift);
    key(EventType::kKeyDown, 'r');
    key(EventType::kKeyUp, 'r');
    CHECK(options.controls.text(0).empty());
    key(EventType::kKeyUp, key::kLShift);
    CHECK(options.controls.text(0) == "Shift+R");
    clickWalk();
    key(EventType::kKeyDown, '1');
    key(EventType::kKeyDown, 't');
    key(EventType::kKeyUp, 't');
    key(EventType::kKeyUp, '1');
    CHECK(options.controls.text(0) == "T");
    press.type = EventType::kKeyDown;
    press.key = key::kReturn;
    CHECK(screen.handleEvent(press, nullptr, 0));
}

std::vector<uint8_t> bytesOf(const std::string &text) {
    return {text.begin(), text.end()};
}

// An officer of the roster, with an item or none.
std::string officer(const char *first, const char *last, const char *field, const char *item) {
    std::string out = std::string("CTeamMemberInfo\n{\n\tFirst Name=") + first + "\n\tLast Name=" + last +
                      "\n\tRank=Ensign\n\tField=" + field + "\n\tPortrait=" + first +
                      "\n\tIs Available=1\n\tAttribute=Array\n\t{\n\t\tItem Count=1\n"
                      "\t\tAttribute=CTeamMemberAttribute\n\t\t{\n\t\t\tName=Speed\n\t\t\tValue=40\n\t\t}\n\t}\n"
                      "\tInventory=Array\n\t{\n";
    if (*item)
        out +=
            std::string(
                "\t\tItem Count=1\n\t\tInventory Item=CStarTrekInventoryItemHolder\n\t\t{\n\t\t\tInventory Definition=") +
            item + "\n\t\t\tCount=1\n\t\t}\n";
    else
        out += "\t\tItem Count=0\n";
    return out + "\t}\n}\n";
}

// Game Controls: the keyboard screen's actions, their bindings as the
// launcher's tokens, options.ini kept in step, and the actions it sets
// read from what it binds them to.
void testLauncherBindings(const std::filesystem::path &tmp) {
    const auto actions = launcherActions();
    CHECK(actions.size() == gameActions().size());
    const auto find = [&](const char *id) {
        for (size_t i = 0; i < actions.size(); ++i)
            if (actions[i].id == id)
                return i;
        return actions.size();
    };
    const size_t walk = find("walk");
    const size_t run = find("run");
    const size_t pause = find("pause");
    const size_t next = find("inventory_next");
    CHECK(walk < actions.size() && actions[walk].context == "movement" && actions[walk].label == "Walk");
    CHECK(actions[walk].defaultBindings == std::vector<std::string>({"key:W"}));
    CHECK(actions[next].defaultBindings == std::vector<std::string>({"key:RightBracket", "wheel:down"}));
    CHECK(actions[find("zoom_in")].defaultBindings == std::vector<std::string>({"key:KeypadAdd"}));
    CHECK(actions[find("tricorder")].defaultBindings.empty());
    CHECK(actions[find("skip_in_game_movie")].label == "Skip In-Game Movie");
    CHECK(actions[find("chat_network_only")].context == "general");
    for (const auto &a : actions)
        CHECK(a.exclusive && a.conflictContext == "map" && input::validBindingList(a.defaultBindings));

    // Each part of a binding has its token, or the whole has none.
    CHECK(bindingTokens({0x13, 0x2a, 0, 0}) == std::vector<std::string>({"key:Shift+R"}));
    CHECK(bindingTokens({0, 0, (1 << 2) | (1 << JoystickDirections::kFirstButton), 4}) ==
          std::vector<std::string>({"mouse:middle", "joybutton:2", "hat:left"}));
    CHECK(bindingTokens({0x14d, 0, 1 << 31, 0}) == std::vector<std::string>({"key:RightArrow", "joyaxis:1+"}));
    CHECK(!bindingTokens({0x27, 0, 0, 0}));     // ; has no name
    CHECK(!bindingTokens({0x11, 0x11d, 0, 0})); // held with Right Ctrl
    CHECK(!bindingTokens({0x11, 0x1e, 0, 0}));  // held with A
    CHECK(!bindingTokens({0, 0, 0, 1}));        // the Move Button
    CHECK(tokensBinding({"key:Ctrl+Q", "wheel:up", "joybutton:0"}) == (Binding{0x10, 0x1d, 1, 16}));
    CHECK(tokensBinding({}) == Binding{});
    CHECK(!tokensBinding({"key:W", "key:R"}));
    CHECK(!tokensBinding({"key:Ctrl+Shift+W"}));
    CHECK(!tokensBinding({"key:F1"})); // kept for the program
    CHECK(!tokensBinding({"key:2"}));
    CHECK(!tokensBinding({"pad:GamepadFaceDown"}));
    CHECK(!tokensBinding({"mouse:left"}));
    CHECK(!tokensBinding({"joybutton:24"}));

    // options.ini: the game's defaults, then a change written where the
    // keyboard screen reads it; one that two actions would share refused,
    // as one made against a file that's changed since.
    const auto file = tmp / "Away" / "options.ini";
    OptionsBindingAdapter native(file);
    const auto defaults = native.readBindings();
    CHECK(defaults.size() == actions.size());
    for (const auto &a : actions)
        CHECK(defaults.at(input::bindingKey(a)) == a.defaultBindings);
    const auto walkKey = input::bindingKey(actions[walk]);
    CHECK(native.canApplyBindings(defaults, {{walkKey, {"key:Ctrl+Q", "joybutton:3"}}}));
    CHECK(!native.canApplyBindings(defaults, {{walkKey, {"key:R"}}}));
    CHECK(!native.canApplyBindings(defaults, {{walkKey, {"pad:GamepadFaceDown"}}}));
    CHECK(!native.canApplyBindings({}, {{walkKey, {"key:Q"}}}));
    CHECK(native.applyBindings(defaults, {{walkKey, {"key:Ctrl+Q", "joybutton:3"}}}));
    GameOptions written;
    written.load(file);
    CHECK(written.controls.binding(walk) == (Binding{0x10, 0x1d, 8, 0}));
    CHECK(written.controls.binding(run) == gameActions()[run].defaults);
    CHECK(native.readBindings().at(walkKey) == std::vector<std::string>({"key:Ctrl+Q", "joybutton:3"}));
    CHECK(native.storageUnchanged());
    // The keyboard screen binding a key the launcher can't name: the
    // action's no longer offered, the rest are.
    written.controls.bindKey(run, 0x27, 0);
    written.save();
    CHECK(!native.storageUnchanged());
    OptionsBindingAdapter again(file);
    CHECK(again.readBindings().size() == actions.size() - 1 &&
          !again.readBindings().count(input::bindingKey(actions[run])));

    // At play: only the actions set are the launcher's; one held as play
    // starts waits to be let go; the wheel's a press let go at once.
    Controls controls;
    LauncherBindings bindings;
    bindings.configure({{input::bindingKey(actions[pause]), "key:F5"}, {input::bindingKey(actions[next]), "wheel:up"}},
                       controls);
    CHECK(controls.launcherOwned(pause) && controls.launcherOwned(next) && !controls.launcherOwned(walk));
    Event f5;
    f5.type = EventType::kKeyDown;
    f5.key = key::kF1 + 4;
    bindings.event(f5);
    CHECK(bindings.changes().empty());
    f5.type = EventType::kKeyUp;
    bindings.event(f5);
    CHECK(bindings.changes().empty());
    f5.type = EventType::kKeyDown;
    bindings.event(f5);
    CHECK(bindings.changes() == (std::vector<std::pair<size_t, bool>>{{pause, true}}));
    bindings.clear();
    CHECK(bindings.changes() == (std::vector<std::pair<size_t, bool>>{{pause, false}}));
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = 1;
    bindings.event(wheel);
    CHECK(bindings.changes() == (std::vector<std::pair<size_t, bool>>{{next, true}, {next, false}}));
    // The stick and hat made into buttons 24 on aren't the launcher's.
    Event hat;
    hat.type = EventType::kJoyButtonDown;
    hat.joyButton = JoystickDirections::kFirstButton;
    bindings.configure({{input::bindingKey(actions[pause]), "joybutton:24"}}, controls);
    bindings.changes();
    bindings.event(hat);
    CHECK(bindings.changes().empty() && !controls.launcherOwned(next));
}

void testTeamSelection() {
    MemoryArchive data;
    data.files["Character/Starting Roster/Slovaak.txt"] = bytesOf(officer("Slovaak", "", "Engineering", ""));
    data.files["Character/Starting Roster/Ann Bee.txt"] = bytesOf(officer("Ann", "Bee", "Command", "Tricorder"));
    data.files["Character/Starting Roster/Cy Dee.txt"] = bytesOf(officer("Cy", "Dee", "Command", "Hypospray"));
    data.files["Character/Character Portraits/Ann.TXT"] =
        bytesOf("CStarTrekFrame\n{\n\tRace=Human\n\tGender=Female\n\tHead Icon=Ann Head\n"
                "\tHead Model=!Unknown Model\n\tBody Model=Characters/Ann\n}\n");
    data.files["Character/Field/Command.txt"] = bytesOf("CFieldDefinition\n{\n}\n");
    data.files["Character/Field/Engineering.txt"] = bytesOf("CFieldDefinition\n{\n}\n");
    data.files["Levels/Mission 02/Mission 02.MDS"] =
        bytesOf("CMissionDescription\n{\n\tMission Name=The Test\n\tShow Team Selection=1\n"
                "\tTransporter Background=Shuttle\n\tMax Members To Start=2\n\tOverride selected team=1\n"
                "\tWho Should Start=Array\n\t{\n\t\tItem Count=1\n\t\tWho Should Start=Slovaak\n\t}\n"
                "\tItems=Array\n\t{\n\t\tItem Count=1\n\t\tItems=Tricorder\n\t}\n"
                "\tRecommended Items=Array\n\t{\n\t\tItem Count=1\n\t\tRecommend=Hypospray\n\t}\n"
                "\tTemp Items=Array\n\t{\n\t\tItem Count=1\n\t\tTemporary Items=Antimatter Charges\n\t}\n}\n");
    data.files["Inventory/Item Definitions/Tricorder.txt"] =
        bytesOf("CStarTrekInventoryItemDefinition\n{\n\tPrintable Item Name=A Tricorder\n\tIcon Image=Tricorder\n"
                "\tInventory Type=Gadget\n\tDisplay In Inventory=1\n\tBriefing Script=Items\n"
                "\tBriefing Text=Tricorder\n}\n");
    data.files["Inventory/Item Types/!None.txt"] = bytesOf("CInventoryTypeDefinition\n{\n}\n");
    data.files["Inventory/Item Types/Gadget.txt"] = bytesOf("CInventoryTypeDefinition\n{\n}\n");
    data.files["Inventory/Item Types/Primary.txt"] = bytesOf("CInventoryTypeDefinition\n{\n}\n");

    std::vector<TeamMember> roster;
    CHECK(!loadRoster(data, roster) && roster.size() == 3);
    // In their files' order; a portrait's definition gives race and icon.
    CHECK(roster[0].id == "Ann Bee" && roster[0].name() == "Ann Bee" && roster[0].race == "Human");
    CHECK(roster[0].headIcon == "Ann Head" && roster[0].hasItem("Tricorder") && !roster[2].hasItem("Tricorder"));
    CHECK(roster[0].attributes.size() == 1 && roster[0].attributes[0].value == 40);
    // "!Unknown Model" is no model: Worf's head isn't the editor's cube.
    CHECK(roster[0].headModel.empty() && roster[0].bodyModel == "Characters/Ann");
    CHECK(roster[2].name() == "Slovaak");
    CHECK((loadFields(data) == std::vector<std::string>{"Command", "Engineering"}));
    Mission mission;
    CHECK(loadMission(data, 3, mission));
    CHECK(!loadMission(data, 2, mission) && mission.name == "The Test" && mission.showTeamSelection);
    CHECK(mission.maxMembers == 2 && mission.overrideTeam && mission.items == std::vector<std::string>{"Tricorder"});
    CHECK(mission.recommendedItems == std::vector<std::string>{"Hypospray"});
    CHECK(mission.tempItems == std::vector<std::string>{"Antimatter Charges"});
    // The items by their files' names; the types but !None.
    const auto items = loadItems(data);
    CHECK(items.size() == 1 && items.at("Tricorder").printableName == "A Tricorder");
    CHECK(items.at("Tricorder").type == "Gadget" && items.at("Tricorder").displayInInventory);
    CHECK(items.at("Tricorder").briefingScript == "Items" && items.at("Tricorder").iconImage == "Tricorder");
    CHECK((loadItemTypes(data) == std::vector<std::string>{"Gadget", "Primary"}));

    // The buttons by their shortcuts: the screen's layout gives only them.
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tMenu=Array\n\t\t{\n\t\t\tItem Count=1\n"
                          "\t\t\tMenu=CAnimatedMenuInfo\n\t\t\t{\n\t\t\t\tMenu Name=Team Selection\n"
                          "\t\t\t\tMenu Definition=CStarTrekTeamSelectionMenu\n\t\t\t\t{\n"
                          "\t\t\t\t\tExitButton Text=E&XIT\n\t\t\t\t\tContinueButton Text=&START MISSION\n"
                          "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n",
                          rules));
    TeamSelectionScreen screen(data, rules, mission, roster);
    // Who the mission says starts on the transporter.
    CHECK(screen.team() == std::vector<size_t>{2});
    Event start;
    start.type = EventType::kKeyDown;
    start.key = 's';
    start.mods = keymod::kAlt;
    // Slovaak hasn't the tricorder the mission needs.
    CHECK(screen.handleEvent(start, nullptr, 0) == TeamSelectionScreen::Choice::kNone);
    roster[2].inventory.push_back({"Tricorder", 1});
    TeamSelectionScreen ready(data, rules, mission, roster);
    CHECK(ready.handleEvent(start, nullptr, 0) == TeamSelectionScreen::Choice::kStartMission);
    // EXIT asks first.
    Event exit = start;
    exit.key = 'x';
    CHECK(ready.handleEvent(exit, nullptr, 0) == TeamSelectionScreen::Choice::kNone);
    Event yes = start;
    yes.key = key::kEscape;
    CHECK(ready.handleEvent(yes, nullptr, 0) == TeamSelectionScreen::Choice::kNone);
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    ready.draw(surface, 0);
    // A network game: the host takes the other's requests by its own
    // rules, Slovaak being required; the other follows the host's team and
    // can't start the mission (0x5eb540, 0x5ebc92).
    CHECK(ready.request(0, true, 0) && ready.team() == std::vector<size_t>({2, 0}));
    CHECK(!ready.request(1, true, 0) && !ready.request(2, false, 0) && ready.request(0, false, 0));
    TeamSelectionScreen other(data, rules, mission, roster);
    std::vector<std::pair<size_t, bool>> asked;
    other.followHost([&](size_t member, bool add) { asked.emplace_back(member, add); });
    other.setTeam({0, 2});
    CHECK(other.team() == std::vector<size_t>({0, 2}) && asked.empty());
    CHECK(other.handleEvent(start, nullptr, 0) == TeamSelectionScreen::Choice::kNone);

    // The items' lists in a font 8 high, lines 9 apart: the required
    // Tricorder at 12 and the recommended Hypospray at the panel's foot, 51,
    // not under the required at 33. A click shows its holder, banded red
    // while the team hasn't it, blue once it has (0x5e9781, 0x5e986d).
    data.files["Cache/Fonts/Trek Small.seq16"] = fontFile({solidFrame(3, 5, 0xffff)}, 65);
    TextObject panel;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tMenu=Array\n\t\t{\n\t\t\tItem Count=1\n"
                          "\t\t\tMenu=CAnimatedMenuInfo\n\t\t\t{\n\t\t\t\tMenu Name=Team Selection\n"
                          "\t\t\t\tMenu Definition=CStarTrekTeamSelectionMenu\n\t\t\t\t{\n"
                          "\t\t\t\t\tSkill Pos=300,300\n\t\t\t\t\tSkill Size=100,60\n"
                          "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n",
                          panel));
    TeamSelectionScreen lists(data, panel, mission, roster);
    lists.setTeam({});
    Event click;
    click.type = EventType::kMouseDown;
    click.button = MouseButton::kLeft;
    click.mouseX = 395;
    const auto band = [&](int y) {
        std::fill(surface.pixels.begin(), surface.pixels.end(), uint8_t(0));
        lists.draw(surface, 500);
        const uint8_t *p = surface.row(y) + 350 * 4;
        return std::array<int, 3>{p[0], p[1], p[2]};
    };
    click.mouseY = 300 + 51;
    lists.handleEvent(click, nullptr, 0);
    CHECK((band(351) == std::array<int, 3>{80, 0, 0}) && (band(333) == std::array<int, 3>{0, 0, 0}));
    click.mouseY = 300 + 12;
    lists.handleEvent(click, nullptr, 0);
    CHECK((band(312) == std::array<int, 3>{80, 0, 0}));
    lists.setTeam({0, 1, 2});
    lists.handleEvent(click, nullptr, 0);
    CHECK((band(312) == std::array<int, 3>{0, 0, 80}));
}
void testBriefing() {
    MemoryArchive data;
    data.files["Levels/Mission 01/Mission 01.MDS"] = bytesOf(
        "CMissionDescription\n{\n\tMission Name=The Test\n\tShow Briefing=1\n\tBriefing Movie=Generic/None.bik\n"
        "\tLoop movie=1\n\tBriefing Music=Briefing.ogg\n\tScript=CBriefingScript\n\t{\n\t\tScript=Array\n\t\t{\n"
        "\t\t\tArray Count=2\n"
        "\t\t\tArray Item=CBriefingScriptLine\n\t\t\t{\n\t\t\t\tScript=Mission 01/Mission 01\n"
        "\t\t\t\tText=01 One\n\t\t\t\tWho is speaking=Marcus Refelian\n\t\t\t\tFrame to start=-1\n\t\t\t}\n"
        "\t\t\tArray Item=CBriefingScriptLine\n\t\t\t{\n\t\t\t\tScript=Mission 01/Mission 01\n"
        "\t\t\t\tText=01 Two\n\t\t\t\tWho is speaking=Data\n\t\t\t\tFrame to start=707\n\t\t\t}\n"
        "\t\t}\n\t}\n}\n");
    data.files["Levels/Mission 01/Mission 01.RDS"] =
        bytesOf(":01 One\r\nThe first line of the briefing.\r\n:01 Two\r\nThe second.\r\n");
    Mission mission;
    CHECK(!loadMission(data, 1, mission) && mission.showBriefing && mission.loopMovie);
    CHECK(mission.briefingMovie == "Generic/None.bik" && mission.briefingMusic == "Briefing.ogg");
    CHECK(mission.briefing.size() == 2 && mission.briefing[0].script == "Mission 01/Mission 01");
    CHECK(mission.briefing[1].text == "01 Two" && mission.briefing[1].speaker == "Data");
    CHECK(mission.briefing[0].frameToStart == -1 && mission.briefing[1].frameToStart == 707);

    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tMenu=Array\n\t\t{\n\t\t\tItem Count=1\n"
                          "\t\t\tMenu=CAnimatedMenuInfo\n\t\t\t{\n\t\t\t\tMenu Name=Briefing Screen\n"
                          "\t\t\t\tMenu Definition=CStarTrekBriefingMenu\n\t\t\t\t{\n"
                          "\t\t\t\t\tContinueButton Text=&CONTINUE\n\t\t\t\t\tEndBriefingButton Text=&END BRIEFING\n"
                          "\t\t\t\t\tTextDisplay Text Speed=10\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n",
                          rules));
    GameOptions options;
    BriefingScreen screen(data, "", rules, mission, options, nullptr, 0);
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    // Typed out at Rules.txt's speed: 10 characters a second.
    screen.draw(surface, 1000);
    CHECK(screen.line() == 0 && !screen.typed());
    // Space shows the line whole; with no voice or movie to wait for, the
    // next comes by itself.
    Event space;
    space.type = EventType::kKeyDown;
    space.key = ' ';
    CHECK(screen.handleEvent(space, 1000) == BriefingScreen::Choice::kNone);
    screen.draw(surface, 1010);
    CHECK(screen.line() == 0 && screen.typed());
    screen.draw(surface, 1020);
    CHECK(screen.line() == 1 && !screen.typed());
    Event end = space;
    end.key = 'e';
    end.mods = keymod::kAlt;
    CHECK(screen.handleEvent(end, 1030) == BriefingScreen::Choice::kEndBriefing);

    // Fifteen lines (the test font's) in a window of 20 pixels: its scroll
    // bar, by pixels (0x4e81c0): the text 6 a line less the spacing, 89, so
    // 69 to scroll; between the arrows 20, the thumb the least, 4 long, as
    // 400 / 89 is less (0x4e7c80).
    std::string longText;
    for (int i = 0; i < 10; ++i)
        longText += i ? " AAA" : "AAA";
    data.files["Levels/Mission 01/Mission 01.RDS"] = bytesOf(":01 One\r\nB\r\n:01 Two\r\n" + longText + "\r\n");
    data.files["Cache/Fonts/Test.seq16"] = fontFile({solidFrame(3, 5, 0xffff), solidFrame(4, 5, 0xffe0)}, 65);
    data.files["Cache/Interface/Screens/Briefing/Scroll Background.frm16"] = solidFrame(19, 40, 0x1111);
    for (const char *name : {"Scroll Up Default", "Scroll Up Press", "Scroll Down Default", "Scroll Down Press"})
        data.files["Cache/Interface/Screens/Briefing/" + std::string(name) + ".frm16"] = solidFrame(19, 10, 0x2222);
    data.files["Cache/Interface/Screens/Briefing/Scroll Thumb.frm16"] = solidFrame(19, 4, 0x3333);
    TextObject scrolling;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tMenu=Array\n\t\t{\n"
                          "\t\t\tItem Count=1\n\t\t\tMenu=CAnimatedMenuInfo\n\t\t\t{\n"
                          "\t\t\t\tMenu Name=Briefing Screen\n\t\t\t\tMenu Definition=CStarTrekBriefingMenu\n"
                          "\t\t\t\t{\n\t\t\t\t\tTextDisplay Text Speed=10\n"
                          "\t\t\t\t\tBriefing Text Font=Test\n\t\t\t\t\tTextDisplay Window Pos=100,100\n"
                          "\t\t\t\t\tTextDisplay Pos=0,0\n\t\t\t\t\tTextDisplay Size=12,20\n"
                          "\t\t\t\t\tTextDisplay Text Spacing=1\n\t\t\t\t\tScroll Pos=12,0\n"
                          "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n",
                          scrolling));
    BriefingScreen tall(data, "", scrolling, mission, options, nullptr, 0);
    // On to the second line, the long one, typed whole.
    CHECK(tall.handleEvent(space, 0) == BriefingScreen::Choice::kNone);
    tall.draw(surface, 1);
    tall.draw(surface, 1);
    CHECK(tall.handleEvent(space, 1) == BriefingScreen::Choice::kNone);
    tall.draw(surface, 1);
    CHECK(tall.line() == 1 && tall.typed() && tall.scrolled() == 0);
    const auto click = [&](int x, int y) {
        Event down;
        down.type = EventType::kMouseDown;
        down.button = MouseButton::kLeft;
        down.mouseX = x;
        down.mouseY = y;
        tall.handleEvent(down, 2);
        Event up = down;
        up.type = EventType::kMouseUp;
        tall.handleEvent(up, 2);
        tall.draw(surface, 2);
    };
    // The down arrow a pixel; the wheel 12 a notch; below the thumb 10.
    click(120, 135);
    CHECK(tall.scrolled() == 1);
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = -1;
    tall.handleEvent(wheel, 2);
    tall.draw(surface, 2);
    CHECK(tall.scrolled() == 13);
    click(120, 128);
    CHECK(tall.scrolled() == 23);
    // The thumb, at 110 + 23 x 16 / 69 = 115, dragged up 2 pixels: 2 x 69
    // / 16 = 8 back, as near as whole pixels go.
    Event grab;
    grab.type = EventType::kMouseDown;
    grab.button = MouseButton::kLeft;
    grab.mouseX = 120;
    grab.mouseY = 116;
    tall.handleEvent(grab, 3);
    Event move = grab;
    move.type = EventType::kMouseMove;
    move.mouseY = 114;
    tall.handleEvent(move, 3);
    CHECK(tall.scrolled() == 15);
    // Over the top, held to none; the up arrow at none stays there.
    move.mouseY = 50;
    tall.handleEvent(move, 3);
    CHECK(tall.scrolled() == 0);
}
void testDebriefing() {
    MemoryArchive data;
    data.files["Levels/Mission 01/Mission 01.MDS"] =
        bytesOf("CMissionDescription\n{\n\tMission Name=The Test\n\tShow Debriefing=1\n"
                "\tDebriefing Music=Debriefing.ogg\n\tPrimary Song=Full.ogg\n\tRandom Song=Array\n\t{\n"
                "\t\tItem Count=2\n\t\tRandom Song=Sub 1.ogg\n\t\tRandom Song=Sub 2.ogg\n\t}\n"
                "\tDebrief Script=CBriefingScript\n\t{\n\t\tScript=Array\n\t\t{\n"
                "\t\t\tArray Count=2\n"
                "\t\t\tArray Item=CBriefingScriptLine\n\t\t\t{\n\t\t\t\tScript=Mission 01/Mission 01\n"
                "\t\t\t\tText=01 Debrief\n\t\t\t\tWho is speaking=Marcus Refelian\n\t\t\t}\n"
                "\t\t\tArray Item=CBriefingScriptLine\n\t\t\t{\n\t\t\t\tScript=Mission 01/Mission 01\n"
                "\t\t\t\tText=01 Debrief2\n\t\t\t\tWho is speaking=Data\n\t\t\t}\n"
                "\t\t}\n\t}\n}\n");
    data.files["Levels/Mission 01/Mission 01.RDS"] =
        bytesOf(":01 Debrief\r\nWell done.\r\n:01 Debrief2\r\nAgreed.\r\n");
    Mission mission;
    CHECK(!loadMission(data, 1, mission) && mission.showDebriefing && mission.debriefingMusic == "Debriefing.ogg");
    CHECK(mission.debriefing.size() == 2 && mission.debriefing[1].speaker == "Data" && mission.briefing.empty());
    CHECK(mission.primarySong == "Full.ogg" &&
          (mission.randomSongs == std::vector<std::string>{"Sub 1.ogg", "Sub 2.ogg"}));
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tMenu=Array\n\t\t{\n\t\t\tItem Count=1\n"
                          "\t\t\tMenu=CAnimatedMenuInfo\n\t\t\t{\n\t\t\t\tMenu Name=Debriefing Screen\n"
                          "\t\t\t\tMenu Definition=CStarTrekDebriefingMenu\n\t\t\t\t{\n"
                          "\t\t\t\t\tContinueButton Text=&CONTINUE\n\t\t\t\t\tTextDisplay Text Speed=10\n"
                          "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n",
                          rules));
    GameOptions options;
    DebriefingScreen screen(data, rules, mission, options, nullptr, {{ObjectiveStatus::kComplete, "Done", true}},
                            125.0f, 0);
    Surface surface;
    surface.create(640, 480, PixelFormat::kRGBA32);
    // The panels fade in one after another: the mission's from 0.75
    // seconds, the objectives' from 1.25, the text's from 1.75, each over
    // 0.75; the lines are typed once theirs is in.
    screen.draw(surface, 1000);
    CHECK(screen.shown(0) > 0.3f && screen.shown(0) < 0.4f && screen.shown(1) == 0.0f && screen.shown(2) == 0.0f);
    screen.draw(surface, 2500);
    CHECK(screen.shown(2) == 1.0f && screen.line() == 0 && !screen.typed());
    // Space shows a line whole; without a voice-over the next then comes
    // by itself; CONTINUE after the last goes on.
    Event space;
    space.type = EventType::kKeyDown;
    space.key = ' ';
    CHECK(screen.handleEvent(space, 2500) == DebriefingScreen::Choice::kNone && screen.typed());
    screen.draw(surface, 2510);
    CHECK(screen.line() == 1);
    screen.draw(surface, 3500);
    CHECK(screen.typed());
    CHECK(screen.handleEvent(space, 3500) == DebriefingScreen::Choice::kContinue && !screen.left());
    // Leaving, the panels fade out over half a second each, the text's
    // first, then the objectives', then the mission's (0x48ab86).
    screen.draw(surface, 3750);
    CHECK(screen.shown(2) == 0.5f && screen.shown(1) == 1.0f && screen.shown(0) == 1.0f);
    screen.draw(surface, 4250);
    CHECK(screen.shown(2) == 0.0f && screen.shown(1) == 0.5f && screen.shown(0) == 1.0f && !screen.left());
    CHECK(screen.handleEvent(space, 4250) == DebriefingScreen::Choice::kNone);
    screen.draw(surface, 5000);
    CHECK(screen.shown(0) == 0.0f && screen.left());
}
void testOriginalSaves(const std::filesystem::path &tmp) {
    // The original's saves, as its writer writes them: a description, and
    // the maps' holder, the team's list and the game's data one after
    // another (0x5c7ac0, 0x4f76f0), compressed.
    const std::filesystem::path folder = tmp / "Save Games";
    std::filesystem::create_directories(folder);
    const auto write = [](const std::filesystem::path &path, const std::string &text) {
        std::ofstream(path, std::ios::binary) << text;
    };
    write(folder / "Outpost.DSC", "CSaveGameDescription\r\n{\r\n\tVersion=1\r\n\tMission Time=90.5\r\n"
                                  "\tTotal Time=600\r\n\tMission=Mission 03/Mission 03\r\n"
                                  "\tMission Name=Outpost\r\n\tMission Desc=\r\n\tIs In Game=1\r\n"
                                  "\tIs Quick Save=0\r\n}\r\n");
    // The game's data as a real one has it: Current Team the officers' parts,
    // Current Team Member their places in the roster, Discovered Items a flag
    // for each item in the program's order.
    const std::string text =
        "CLayerHolder\r\n{\r\n\tReferenced Object List Location=0x00000000\r\n\tCurrent Active Layer=1\r\n"
        "\tLayer=\r\n\tLayer=CLayerSaveData\r\n\t{\r\n\t\tWidth=2000\r\n"
        "\t\tPartial File Name=Mission 03/03 Outpost\r\n\t}\r\n}\r\n"
        "CPlayerListHolder\r\n{\r\n\tPlayer=Array\r\n\t{\r\n\t\tItem Count=0\r\n\t}\r\n}\r\n"
        "CStarTrekSaveData\r\n{\r\n\tCurrent Team=Array\r\n\t{\r\n\t\tItem Count=1\r\n"
        "\t\tTeam Member=0x00AB1234 (CEntityStarTrekTeamMember)\r\n\t}\r\n\tRoster=Array\r\n\t{\r\n"
        "\t\tItem Count=2\r\n\t\tRoster=CTeamMemberInfo\r\n\t\t{\r\n\t\t\tFirst Name=Chad\r\n"
        "\t\t\tLast Name=Verax\r\n\t\t}\r\n\t\tRoster=CTeamMemberInfo\r\n\t\t{\r\n"
        "\t\t\tFirst Name=Slovaak\r\n\t\t\tInventory=Array\r\n\t\t\t{\r\n\t\t\t\tItem Count=1\r\n"
        "\t\t\t\tInventory Item=CStarTrekInventoryItemHolder\r\n\t\t\t\t{\r\n"
        "\t\t\t\t\tInventory Definition=Hypospray\r\n\t\t\t\t\tCount=2\r\n\t\t\t\t}\r\n\t\t\t}\r\n"
        "\t\t}\r\n\t}\r\n\tMission Time=90.5\r\n\tCurrent Mission=Mission 03/Mission 03\r\n"
        "\tDiscovered Items=Array\r\n\t{\r\n\t\tItem Count=3\r\n\t\tIs Discovered=0\r\n"
        "\t\tIs Discovered=1\r\n\t\tIs Discovered=1\r\n\t}\r\n"
        "\tCurrent Team Member=Array\r\n\t{\r\n\t\tItem Count=1\r\n\t\tCurrent Team Member=1\r\n\t}\r\n"
        "\tScore=450\r\n}\r\nReferenced Objects\r\n{\r\n\t1\r\n\t0x00AB1234\r\n}\r\n";
    // Saved as the program writes it: 1001, the text's size, the text as a
    // zlib stream (0x5c7cf1), here of stored blocks.
    std::string sav;
    const auto put32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            sav += char(v >> (8 * i));
    };
    put32(1001);
    put32(uint32_t(text.size()));
    sav += "\x78\x01";
    for (size_t at = 0; at < text.size(); at += 65535) {
        const size_t n = std::min<size_t>(65535, text.size() - at);
        sav += char(at + n == text.size() ? 1 : 0);
        sav += char(n & 0xff);
        sav += char(n >> 8);
        sav += char(~n & 0xff);
        sav += char((~n >> 8) & 0xff);
        sav += text.substr(at, n);
    }
    uint32_t a = 1;
    uint32_t b = 0;
    for (const unsigned char c : text) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    const uint32_t adler = b << 16 | a;
    for (int i = 3; i >= 0; --i)
        sav += char(adler >> (8 * i));
    write(folder / "Outpost.sav", sav);
    write(folder / "broken.DSC", "CSomethingElse\r\n{\r\n}\r\n");
    // Named by the program SaveGameNN, its name typed its Mission Desc.
    write(folder / "SaveGame01.DSC", "CSaveGameDescription\r\n{\r\n\tVersion=2\r\n\tMission Time=1\r\n"
                                     "\tTotal Time=1\r\n\tMission=Mission 01/Mission 01\r\n"
                                     "\tMission Desc=Start -- Mission 01: Klingon Base on Rigel 4\r\n}\r\n");
    const auto all = listOriginalSaves(folder);
    CHECK(all.size() == 2);
    std::vector<std::pair<std::filesystem::path, SaveGame>> saves;
    for (const auto &each : all)
        if (each.first.filename() == "SaveGame01.DSC")
            CHECK(each.second.name == "Start -- Mission 01: Klingon Base on Rigel 4");
        else
            saves.push_back(each);
    CHECK(saves.size() == 1);
    const SaveGame &save = saves[0].second;
    CHECK(save.name == "Outpost" && save.original == folder / "Outpost.DSC" && save.campaign.mission == 3 &&
          save.missionTime == 90.5f && save.campaign.time == 509.5f && save.missionName == "Outpost");
    OriginalGame game;
    CHECK(!readOriginalGame(save.original, game));
    CHECK(game.maps.size() == 1 && game.shownMap == 0 && game.data);
    CHECK(*game.maps[0]->value("Partial File Name") == "Mission 03/03 Outpost");
    const Campaign campaign = originalCampaign(game, save, {"A", "B", "C"});
    CHECK(campaign.mission == 3 && campaign.score == 450 &&
          campaign.discovered == std::vector<std::string>({"B", "C"}));
    // The team by its places in the saved roster, matched by name to the
    // game's, with their saved items.
    std::vector<TeamMember> roster(2);
    roster[0].id = "Chad Verax";
    roster[0].firstName = "Chad";
    roster[0].lastName = "Verax";
    roster[1].id = "Slovaak";
    roster[1].firstName = "Slovaak";
    roster[1].portrait = "Vulcan";
    const std::vector<TeamMember> team = originalTeam(game, roster);
    CHECK(team.size() == 1 && team[0].id == "Slovaak" && team[0].portrait == "Vulcan" &&
          team[0].inventory.size() == 1 && team[0].inventory[0].name == "Hypospray" && team[0].inventory[0].count == 2);
    // Saved as text alone, as the program's reader takes too (0x5c7fb4).
    write(folder / "Outpost.sav", text);
    OriginalGame plain;
    CHECK(!readOriginalGame(save.original, plain) && plain.maps.size() == 1 && originalTeam(plain, roster).size() == 1);
    CHECK(originalMission("Mission 12/Mission 12") == 12 && originalMission("") == 0);
}

void testCampaign(const std::filesystem::path &tmp) {
    // A mission's score: its base, and the points of each objective done
    // that isn't required (0x50ca70).
    MissionObjectives mission;
    mission.baseScore = 100;
    std::vector<Objective> objectives(3);
    const auto set = [&](size_t i, ObjectiveStatus status, bool required, int points) {
        objectives[i].status = status;
        objectives[i].required = required;
        objectives[i].points = points;
    };
    set(0, ObjectiveStatus::kComplete, true, 50);
    set(1, ObjectiveStatus::kComplete, false, 25);
    set(2, ObjectiveStatus::kFailed, false, 30);
    CHECK(missionScore(mission, objectives) == 125);
    // Set to stun: a Weapon Setting of Stun, or the hand weapons' Weapon
    // Kills of 0 (the neck pinch's); by default an item kills.
    const auto setTo = [](const char *fields) {
        TextObject held;
        CHECK(!readTextObject(std::string("CStarTrekHandWeaponInventoryItem\n{\n") + fields + "}\n", held));
        return setToStun(held);
    };
    CHECK(setTo("\tWeapon Setting=Stun\n") && !setTo("\tWeapon Setting=Kill\n"));
    CHECK(setTo("\tWeapon Kills=0\n") && !setTo("\tWeapon Kills=1\n") && !setTo(""));
    // An officer's items as had: one not found yet left out; one overridden
    // by an item found since, that one, and on along those found.
    std::map<std::string, ItemDefinition> defs;
    defs["Phaser"].overriddenBy = "Phaser Damage Increase";
    defs["Phaser Damage Increase"].startsDiscovered = false;
    defs["Phaser Damage Increase"].overriddenBy = "Phaser Overload";
    defs["Phaser Overload"].startsDiscovered = false;
    defs["Mines"].startsDiscovered = false;
    CHECK(heldAs(defs, "Phaser", {}) == "Phaser" && heldAs(defs, "Mines", {}).empty());
    CHECK(heldAs(defs, "Phaser", {"Phaser Damage Increase"}) == "Phaser Damage Increase");
    CHECK(heldAs(defs, "Phaser", {"Phaser Damage Increase", "Phaser Overload"}) == "Phaser Overload");
    std::vector<TeamMember> officers(1);
    officers[0].inventory = {{"Phaser", -1}, {"Mines", 2}, {"Tricorder", -1}};
    resolveInventories(officers, defs, {"Phaser Damage Increase"});
    CHECK(officers[0].inventory.size() == 2 && officers[0].inventory[0].name == "Phaser Damage Increase" &&
          officers[0].inventory[1].name == "Tricorder");
    // Items found as the score reaches their points, once.
    std::map<std::string, ItemDefinition> items;
    items["Phaser"].startsDiscovered = true;
    items["Remote Mine"].startsDiscovered = false;
    items["Remote Mine"].pointsToDiscover = 250;
    items["Super Rifle"].startsDiscovered = false;
    items["Super Rifle"].pointsToDiscover = 900;
    items["Holographic Projection"].startsDiscovered = false;
    items["Holographic Projection"].pointsToDiscover = -1;
    Campaign campaign;
    campaign.score = 300;
    CHECK(foundByScore(items, campaign) == std::vector<std::string>{"Remote Mine"});
    campaign.discovered.push_back("Remote Mine");
    CHECK(foundByScore(items, campaign).empty());
    // Written and read back; listed newest first.
    SaveGame save;
    save.name = "Before the outpost";
    save.savedAt = 1000;
    save.missionName = "Klingon Outpost";
    save.missionTime = 3725.5f;
    save.campaign = campaign;
    save.campaign.mission = 2;
    save.campaign.toDescribe = {"Super Rifle"};
    save.campaign.team = {"Marcus Refelian", "Chad Verax"};
    const std::filesystem::path folder = tmp / "Save Games";
    CHECK(!writeSaveGame(folder / "a.sav", save));
    SaveGame back;
    CHECK(!readSaveGame(folder / "a.sav", back));
    CHECK(back.name == save.name && back.savedAt == 1000 && back.campaign.mission == 2 && back.campaign.score == 300 &&
          back.campaign.discovered == save.campaign.discovered &&
          back.campaign.toDescribe == save.campaign.toDescribe && back.campaign.team == save.campaign.team &&
          back.missionTime == 3725.5f && back.missionName == "Klingon Outpost");
    save.name = "Later";
    save.savedAt = 2000;
    CHECK(!writeSaveGame(folder / "b.sav", save));
    const auto saves = listSaveGames(folder);
    CHECK(saves.size() == 2 && saves[0].second.name == "Later");
    // The game as it stands and its picture, beside it; its state read
    // only when it's asked for; deleted with it.
    save.state = {1, 2, 3};
    save.picture.w = 2;
    save.picture.h = 1;
    save.picture.rgba = {255, 0, 0, 255, 0, 0, 255, 255};
    CHECK(!writeSaveGame(folder / "c.sav", save));
    CHECK(std::filesystem::exists(folder / "c.state") && std::filesystem::exists(folder / "c.png"));
    CHECK(!readSaveGame(folder / "c.sav", back));
    CHECK(back.state.empty() && back.picture.w == 2 && back.picture.rgba == save.picture.rgba);
    CHECK(!readSaveGame(folder / "c.sav", back, true) && back.state == save.state);
    removeSaveGame(folder / "c.sav");
    CHECK(!std::filesystem::exists(folder / "c.sav") && !std::filesystem::exists(folder / "c.state") &&
          !std::filesystem::exists(folder / "c.png"));

    // A mission's start saved as it begins (0x5c3057): one a mission, the
    // last start's over the one before, with no state, so it loads to the
    // start.
    const std::filesystem::path starts = tmp / "Starts";
    Campaign first;
    first.mission = 1;
    first.score = 10;
    CHECK(!writeStartSave(starts, 1, "Klingon Base on Rigel 4", first));
    first.score = 20;
    CHECK(!writeStartSave(starts, 1, "Klingon Base on Rigel 4", first));
    Campaign second;
    second.mission = 2;
    CHECK(!writeStartSave(starts, 2, "Leyte Gulf", second));
    const auto listed = listSaveGames(starts);
    CHECK(listed.size() == 2);
    for (const auto &[path, saved] : listed) {
        if (saved.campaign.mission == 1)
            CHECK(saved.name == "Start -- Mission 01: Klingon Base on Rigel 4" && saved.campaign.score == 20 &&
                  path.filename() == "save001.sav");
        else
            CHECK(saved.name == "Start -- Mission 02: Leyte Gulf" && path.filename() == "save002.sav");
        SaveGame whole;
        CHECK(!readSaveGame(path, whole, true) && whole.state.empty());
    }
}

void testSaveScreen(const std::filesystem::path &tmp) {
    MemoryArchive data;
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n{\n\tMenu=Array\n\t{\n\t\tItem Count=2\n"
                          "\t\tMenu=CAnimatedMenuInfo\n\t\t{\n\t\t\tMenu Name=Save Game Screen\n"
                          "\t\t\tMenu Definition=CStarTrekSaveGameMenu\n\t\t\t{\n\t\t\t\tList Pos=57,96\n"
                          "\t\t\t\tList Size=362,352\n\t\t\t}\n\t\t}\n"
                          "\t\tMenu=CAnimatedMenuInfo\n\t\t{\n\t\t\tMenu Name=Load Game Screen\n"
                          "\t\t\tMenu Definition=CStarTrekLoadGameMenu\n\t\t\t{\n\t\t\t\tList Pos=57,96\n"
                          "\t\t\t\tList Size=362,352\n\t\t\t}\n\t\t}\n\t}\n}\n}\n",
                          rules));
    CHECK(menuDefinition(rules, "Load Game Screen") != nullptr);
    const std::filesystem::path folder = tmp / "Save Games";
    SaveGame toSave;
    toSave.name = "Mission 03: The";
    toSave.campaign.mission = 3;
    toSave.state = {7};
    // The map's view, shrunk to Image Width (129), as tall as keeps its shape.
    toSave.picture.w = 258;
    toSave.picture.h = 194;
    toSave.picture.rgba.assign(size_t(258) * 194 * 4, 200);
    // Saving: the name offered, typed on, saved by Enter.
    SaveGameScreen save(data, rules, SaveGameScreen::Mode::kSave, folder, toSave);
    Event typed;
    typed.type = EventType::kTextInput;
    std::snprintf(typed.text, sizeof typed.text, " Tower");
    CHECK(save.handleEvent(typed, nullptr) == SaveGameScreen::Choice::kNone);
    Event enter;
    enter.type = EventType::kKeyDown;
    enter.key = key::kReturn;
    CHECK(save.handleEvent(enter, nullptr) == SaveGameScreen::Choice::kSaved);
    // Loading: it's listed and chosen.
    SaveGameScreen load(data, rules, SaveGameScreen::Mode::kLoad, folder);
    CHECK(load.saves().size() == 1 && load.saves()[0].second.name == "Mission 03: The Tower");
    CHECK(load.saves()[0].second.picture.w == 129 && load.saves()[0].second.picture.h == 97);
    CHECK(load.handleEvent(enter, nullptr) == SaveGameScreen::Choice::kLoad && load.chosen().campaign.mission == 3 &&
          load.chosen().state == std::vector<uint8_t>{7});
    // The original's saves, from the install's Save Game and from Reluva's
    // copies for it, after Reluva's; the copy of a save of Reluva's, the
    // same name at the same time, listed once.
    auto original = [](const std::filesystem::path &dsc, const char *name, const char *time) {
        std::filesystem::create_directories(dsc.parent_path());
        std::ofstream(dsc, std::ios::binary)
            << "CSaveGameDescription\r\n{\r\n\tVersion=2\r\n\tMission Time=" << time
            << "\r\n\tTotal Time=1\r\n\tMission=Mission 01/Mission 01\r\n\tMission Desc=" << name << "\r\n}\r\n";
    };
    original(tmp / "install" / "Save Game" / "SaveGame01.DSC", "Played in the original", "5");
    original(tmp / "Save Game" / "SaveGame01.DSC", "Mission 03: The Tower", "0");
    original(tmp / "Save Game" / "SaveGame02.DSC", "Another copy", "7");
    SaveGameScreen both(data, rules, SaveGameScreen::Mode::kLoad, folder);
    both.addOriginals({tmp / "install" / "Save Game", tmp / "Save Game"});
    CHECK(both.saves().size() == 3 && both.saves()[0].second.original.empty() &&
          both.saves()[1].second.name == "Played in the original" && both.saves()[2].second.name == "Another copy");
}

void testMusic() {
    // A song queued fades the one playing out, then starts; one ending is
    // followed by the next of the Random Songs.
    std::vector<uint8_t> wav = {'R', 'I', 'F', 'F', 40,  0,   0,   0,   'W',  'A',  'V', 'E', 'f',  'm',  't', ' ',
                                16,  0,   0,   0,   1,   0,   1,   0,   0x22, 0x56, 0,   0,   0x44, 0xac, 0,   0,
                                2,   0,   16,  0,   'd', 'a', 't', 'a', 4,    0,    0,   0,   1,    0,    1,   0};
    MemoryArchive data;
    data.files["Music/Startup.ogg"] = wav;
    data.files["Music/Briefing.ogg"] = wav;
    data.files["Music/Random.ogg"] = wav;
    audio::Mixer mixer(22050);
    MusicQueue music(data, &mixer);
    music.setRandomSongs({"Random.ogg"});
    music.play("Startup.ogg");
    CHECK(music.current() == "Startup.ogg" && mixer.isTypePlaying(audio::SoundType::kMusic));
    music.queue("Briefing.ogg", 100, 1000);
    music.update(1050);
    CHECK(music.current() == "Startup.ogg" && music.queued());
    music.update(1100);
    CHECK(music.current() == "Briefing.ogg" && !music.queued());
    int16_t out[256];
    mixer.mix(out, 128);
    CHECK(!mixer.isTypePlaying(audio::SoundType::kMusic));
    music.update(1200);
    CHECK(music.current() == "Random.ogg" && mixer.isTypePlaying(audio::SoundType::kMusic));
    // Without Random Songs, the last song again.
    mixer.mix(out, 128);
    music.setRandomSongs({});
    music.update(1300);
    CHECK(music.current() == "Random.ogg");
}

void testEndGameWindow() {
    // A failed mission's END GAME asks to be pressed again (0x50d981).
    MemoryArchive data;
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tMenu=Array\n\t\t{\n\t\t\tItem Count=1\n"
                          "\t\t\tMenu=CAnimatedMenuInfo\n\t\t\t{\n\t\t\t\tMenu Name=End Game Menu\n"
                          "\t\t\t\tMenu Definition=CStarTrekEndGameDisplay\n\t\t\t\t{\n"
                          "\t\t\t\t\tEndGameButton Text=&END GAME\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n",
                          rules));
    EndGameWindow window(data, rules, false, "Failed.", 640, 480);
    Event key;
    key.type = EventType::kKeyDown;
    key.key = 'e';
    key.mods = keymod::kAlt;
    CHECK(window.handleEvent(key, nullptr) == EndGameWindow::Choice::kNone);
    CHECK(window.handleEvent(key, nullptr) == EndGameWindow::Choice::kEndGame);
    // Enter presses the first: alone LOAD GAME; in a network game, no LOAD
    // GAME, so the host's RESTART; the player who joined has END GAME alone
    // (0x50d11f, 0x50d137).
    Event enter;
    enter.type = EventType::kKeyDown;
    enter.key = key::kReturn;
    EndGameWindow alone(data, rules, false, "Failed.", 640, 480);
    EndGameWindow host(data, rules, false, "Failed.", 640, 480, true, false);
    EndGameWindow joined(data, rules, false, "Failed.", 640, 480, true, true);
    CHECK(alone.handleEvent(enter, nullptr) == EndGameWindow::Choice::kLoadGame);
    CHECK(host.handleEvent(enter, nullptr) == EndGameWindow::Choice::kRestart);
    CHECK(joined.handleEvent(enter, nullptr) == EndGameWindow::Choice::kNone);
    CHECK(joined.handleEvent(enter, nullptr) == EndGameWindow::Choice::kEndGame);
}

void testNotice() {
    // A word with OK alone: Enter closes it, never a yes.
    MemoryArchive data;
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    ConfirmDialog notice(data, rules, "The host has left the network game.", 640, 480, true);
    Event enter;
    enter.type = EventType::kKeyDown;
    enter.key = key::kReturn;
    CHECK(notice.handleEvent(enter, nullptr) == std::optional<bool>(false));
}

void testLoadingScreen() {
    // The picture, LOADING over it ending at (500, 363), and the spinner's
    // frame at (515, 335) by the time (0x5c5700, 0x4f7740).
    MemoryArchive data;
    CHECK(!LoadingScreen(data).loaded());
    data.files["Cache/Interface/Loading.frm16"] = solidFrame(640, 480, 0x001f);
    data.files["Cache/Fonts/Placar Condensed.seq16"] = fontFile({solidFrame(3, 5, 0xffff)}, 65);
    data.files["Cache/Sequences/Interface/Loading Spinner.seq16"] =
        sequenceFile({solidFrame(6, 6, 0xf800), solidFrame(6, 6, 0x07e0)}, 4.0f);
    const LoadingScreen loading(data);
    CHECK(loading.loaded());
    const auto at = [](const Surface &s, int x, int y) {
        const uint8_t *p = s.row(y) + x * 4;
        return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16;
    };
    Surface first;
    first.create(640, 480, PixelFormat::kRGBA32);
    loading.draw(first, 0);
    Surface later = first;
    loading.draw(later, 300);
    const uint32_t picture = at(first, 5, 5);
    CHECK(picture != 0);
    CHECK(at(first, 515, 335) != picture && at(later, 515, 335) != picture);
    CHECK(at(first, 515, 335) != at(later, 515, 335));
    bool text = false;
    for (int y = 340; y < 363; ++y)
        for (int x = 480; x < 510; ++x)
            text = text || at(first, x, y) != picture;
    CHECK(text);
    for (int x = 480; x < 510; ++x)
        CHECK(at(first, x, 364) == picture && at(first, x + 30, 350) == picture);
}

void testFocus() {
    // The escape menu's focus starts on RESUME, made last; Down goes round
    // to CONFIGURE, which Enter then presses (0x5bae31, 0x401e00).
    MemoryArchive data;
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n}\n", rules));
    EscapeWindow window(data, rules, 640, 480);
    Event down;
    down.type = EventType::kKeyDown;
    down.key = key::kDown;
    Event enter;
    enter.type = EventType::kKeyDown;
    enter.key = key::kReturn;
    CHECK(window.handleEvent(down, nullptr) == EscapeWindow::Choice::kNone);
    CHECK(window.handleEvent(enter, nullptr) == EscapeWindow::Choice::kConfigure);
    // The ring passes over what won't take the focus.
    const auto even = [](int i) { return i % 2 == 0; };
    CHECK(moveFocus(down, 0, 5, even) == 2 && moveFocus(down, 4, 5, even) == 0);
    Event left;
    left.type = EventType::kKeyDown;
    left.key = key::kLeft;
    CHECK(moveFocus(left, 2, 5, even) == 0 && moveFocus(left, 2, 5, even, false) == 2);

    // The sound window's focus starts on its first label: Enter presses
    // CONTINUE; Tab goes to the master's mute, which Enter then presses.
    GameOptions options;
    SoundOptionsWindow sound(data, options, 640, 480);
    CHECK(sound.handleEvent(enter, nullptr));
    SoundOptionsWindow again(data, options, 640, 480);
    Event tab;
    tab.type = EventType::kKeyDown;
    tab.key = key::kTab;
    CHECK(!again.handleEvent(tab, nullptr) && !again.handleEvent(enter, nullptr) && options.masterMute);
    // Back round, Shift+Tab, from the mute past the label to CONTINUE.
    tab.mods = keymod::kShift;
    CHECK(!again.handleEvent(tab, nullptr) && again.handleEvent(enter, nullptr));
}

void testEscapeMenu() {
    MemoryArchive data;
    TextObject rules;
    CHECK(!readTextObject("CRules\n{\n\tCustom Rules=CCustomRules\n\t{\n\t\tMenu=Array\n\t\t{\n\t\t\tItem Count=1\n"
                          "\t\t\tMenu=CAnimatedMenuInfo\n\t\t\t{\n\t\t\t\tMenu Name=Confirm Dialog\n"
                          "\t\t\t\tMenu Definition=CStarTrekConfirmDialogMenu\n\t\t\t\t{\n"
                          "\t\t\t\t\tYesButton Text=&Yes\n\t\t\t\t\tNoButton Text=&No\n"
                          "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n",
                          rules));
    EscapeWindow window(data, rules, 640, 480);
    // Its six buttons, all of them to use.
    const auto &buttons = window.buttons();
    CHECK(buttons.size() == 6 && buttons[0].label() == "CONFIGURE" && buttons[5].label() == "RESUME");
    CHECK(buttons[0].enabled() && buttons[1].enabled() && buttons[2].enabled() && buttons[3].enabled());
    // A network game's: CONFIGURE, END GAME and RESUME (0x5bab3e).
    EscapeWindow networked(data, rules, 640, 480, true);
    CHECK(networked.buttons().size() == 3 && networked.buttons()[1].label() == "END GAME" &&
          networked.buttons()[2].label() == "RESUME");
    // RESTART MISSION asks first: no keeps the window, yes restarts.
    Event key;
    key.type = EventType::kKeyDown;
    key.key = 'm';
    key.mods = keymod::kAlt;
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
    key.key = 'n';
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
    key.key = 'm';
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
    key.key = 'y';
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kRestart);
    key.key = 'c';
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kConfigure);
    // In the dialog, Left gives Yes the focus, and Enter presses it.
    key.key = 'm';
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
    key.key = key::kLeft;
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
    key.key = key::kReturn;
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kRestart);
    // Enter in the dialog presses No, its default button.
    key.key = 'm';
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
    key.key = key::kReturn;
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
    key.key = 'y';
    CHECK(window.handleEvent(key, nullptr) == EscapeWindow::Choice::kNone);
}
} // namespace

static const reluva::test::Suite
    kSuite("stawayteam.unit.menus",
           {
               {"font", [](const std::filesystem::path &) { testFont(); }},
               {"buttons", [](const std::filesystem::path &) { testButtons(); }},
               {"credits", [](const std::filesystem::path &) { testCredits(); }},
               {"widgets", [](const std::filesystem::path &) { testWidgets(); }},
               {"random numbers", [](const std::filesystem::path &) { testRandomNumbers(); }},
               {"toolkit", [](const std::filesystem::path &) { testToolkit(); }},
               {"options", [](const std::filesystem::path &tmp) { testOptions(tmp); }},
               {"controls", [](const std::filesystem::path &) { testControls(); }},
               {"launcher bindings", [](const std::filesystem::path &tmp) { testLauncherBindings(tmp); }},
               {"team selection", [](const std::filesystem::path &) { testTeamSelection(); }},
               {"briefing", [](const std::filesystem::path &) { testBriefing(); }},
               {"debriefing", [](const std::filesystem::path &) { testDebriefing(); }},
               {"escape menu", [](const std::filesystem::path &) { testEscapeMenu(); }},
               {"music", [](const std::filesystem::path &) { testMusic(); }},
               {"focus", [](const std::filesystem::path &) { testFocus(); }},
               {"loading screen", [](const std::filesystem::path &) { testLoadingScreen(); }},
               {"notice", [](const std::filesystem::path &) { testNotice(); }},
               {"end game window", [](const std::filesystem::path &) { testEndGameWindow(); }},
               {"campaign", [](const std::filesystem::path &tmp) { testCampaign(tmp); }},
               {"save screen", [](const std::filesystem::path &tmp) { testSaveScreen(tmp); }},
               {"original saves", [](const std::filesystem::path &tmp) { testOriginalSaves(tmp); }},
           });
