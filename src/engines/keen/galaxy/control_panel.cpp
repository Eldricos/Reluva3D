// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/control_panel.h"

#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/help.h"

#include <algorithm>
#include <optional>
#include <tuple>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

// Pictures, from the panel's first: each menu's own come first.
constexpr size_t kPaddleWar = 12;
constexpr size_t kBack = 15;

// Glyphs of the lines' icons.
constexpr int kIcon = 0x5c; // the next is the same, lit
constexpr int kIconUnpicked = kIcon + 2;
constexpr int kIconOff = kIcon + 4;
constexpr int kWaitsForKey = 0x64;

// The colours of the wrist computer's screen.
constexpr uint8_t kDark = 8;
constexpr uint8_t kGreen = 10;
constexpr uint8_t kAround = 3;
// What letters turn over to come out green, or bright.
constexpr uint8_t kLetters = kGreen;
constexpr uint8_t kBrightLetters = 2;

// Where the screen is on the picture, in pixels.
constexpr int kLeft = 0x4a;
constexpr int kTop = 0x30;
constexpr int kWidth = 0xa0;
constexpr int kHeight = 0x66;
constexpr int kLineLeft = 0x4d;
constexpr int kLineRight = 0xe7;
constexpr int kLinesTop = 0x3c;
constexpr int kLineHeight = 8;

constexpr int kDeniedSound = 0xe;
// How long an icon is lit, and then isn't, in ticks.
constexpr uint32_t kBlink = 35;

// A slot's box.
constexpr int kSlotWidth = 0x94;
constexpr int kSlotHeight = 9;
constexpr int kSlotsApart = 11;

int centredLeft(int width) {
    return kLeft + (kWidth - width) / 2;
}

} // namespace

ControlPanel::ControlPanel(Game &game)
    : _game(game), _words(game.episode.words), _screens(game.episode.screens),
      _canvas(game.console, game.data.graphics, game.page) {
    _canvas.setLetters(Letters::kSmall);
    addMenus();
}

void ControlPanel::addMenus() {
    _menus.resize(size_t(Menu::kCount));
    const auto add = [this](Menu which, int left, int top, size_t picture, std::vector<Line> lines, size_t at = 0) {
        // Icons are whole bytes from the left.
        const int x = (left + kLeft + 7) & ~7;
        int y = top + kLinesTop;
        for (Line &line : lines) {
            y += line.apart ? kLineHeight : 0;
            line.x = x;
            line.y = y;
            y += kLineHeight;
        }
        menu(which) = {left, top, picture, std::move(lines), at};
    };
    const auto words = [this](uint16_t at) { return _game.words(at); };
    const auto opens = [&](uint8_t key, uint16_t text, Menu which) {
        return Line{.key = key, .text = words(text), .does = Does::kOpens, .opens = which};
    };
    const auto does = [&](uint8_t key, uint16_t text, Does what) {
        return Line{.key = key, .text = words(text), .does = what};
    };
    add(Menu::kMain, 0x20, 4, 0,
        {opens(scan::kN, _words.newGame, Menu::kNewGame), opens(scan::kL, _words.loadGame, Menu::kLoad),
         opens(scan::kS, _words.saveGame, Menu::kSave), opens(scan::kC, _words.configure, Menu::kConfigure),
         does(scan::kR, _words.returnToGame, Does::kReturns), does(scan::kE, _words.endGame, Does::kEnds),
         does(scan::kP, _words.paddleWar, Does::kPlaysPaddleWar), does(scan::kQ, _words.quit, Does::kQuits)});
    add(Menu::kNewGame, 8, 0, 1,
        {does(scan::kE, _words.easy, Does::kEasy), does(scan::kN, _words.normal, Does::kNormal),
         does(scan::kH, _words.hard, Does::kHard)},
        1);
    for (const auto &[which, picture, what] :
         {std::tuple(Menu::kLoad, 2, Does::kLoads), std::tuple(Menu::kSave, 3, Does::kSaves)}) {
        std::vector<Line> slots;
        for (int i = 0; i < kSlots; ++i)
            slots.push_back({.key = uint8_t(scan::k1 + i), .text = "", .does = what});
        add(which, 4, 3, size_t(picture), std::move(slots));
        for (int i = 0; i < kSlots; ++i)
            menu(which).lines[size_t(i)].y = 3 + kLinesTop + i * kSlotsApart;
    }

    Line keyboard = opens(scan::kK, _words.useKeyboard, Menu::kKeyboard);
    keyboard.apart = true;
    // The launcher has the joysticks.
    Line joystick1 = opens(scan::k1, _words.useJoystick[0], Menu::kConfigure);
    Line joystick2 = opens(scan::k1 + 1, _words.useJoystick[1], Menu::kConfigure);
    Line gamepad = opens(scan::kG, _words.useGamepad, Menu::kConfigure);
    joystick1.off = joystick2.off = gamepad.off = true;
    add(Menu::kConfigure, 0, 0, 4,
        {opens(scan::kS, _words.sound, Menu::kSound), opens(scan::kM, _words.music, Menu::kMusic),
         opens(scan::kO, _words.options, Menu::kOptions), keyboard, joystick1, joystick2, gamepad});
    add(Menu::kSound, 8, 0, 5,
        {does(scan::kN, _words.noSound, Does::kPicks), does(scan::kP, _words.speaker, Does::kPicks),
         does(scan::kA, _words.adLib, Does::kPicks), does(scan::kQ, _words.quietAdLib, Does::kPicks)});
    add(Menu::kMusic, 8, 0, 6,
        {does(scan::kN, _words.noMusic, Does::kPicks), does(scan::kA, _words.adLib, Does::kPicks)});
    add(Menu::kOptions, 8, 0, 11,
        {does(scan::kS, _words.scoreBox.on, Does::kTurnsOption),
         does(scan::kT, _words.twoButtons.on, Does::kTurnsOption), does(scan::kM, _words.smooth.on, Does::kTurnsOption),
         does(scan::kC, _words.svga.on, Does::kTurnsOption)});
    add(Menu::kKeyboard, 8, 0, 7,
        {opens(scan::kM, _words.movement, Menu::kMovement), opens(scan::kB, _words.buttonsMenu, Menu::kButtons)});
    std::vector<Line> directions;
    for (const uint16_t text : _words.directions)
        directions.push_back(does(0, text, Does::kSetsKey));
    add(Menu::kMovement, 0, 0, 8, std::move(directions));
    add(Menu::kButtons, 0, 0, 9,
        {does(scan::kJ, _words.buttons[0], Does::kSetsKey), does(scan::kP, _words.buttons[1], Does::kSetsKey),
         does(scan::kF, _words.buttons[2], Does::kSetsKey)});
}

// Has the lines say how things are.
void ControlPanel::refresh() {
    enum { kSave = 2, kReturn = 4, kEnd = 5 };
    std::vector<Line> &main = menu(Menu::kMain).lines;
    main[kSave].off = main[kEnd].off = !_inGame;
    main[kReturn].text = _game.words(_inGame ? _words.returnToGame : _words.returnToDemo);

    const Options &options = _game.options;
    std::vector<Line> &turned = menu(Menu::kOptions).lines;
    const std::array<std::pair<bool, const OptionWords *>, 4> states = {{{options.scoreBox, &_words.scoreBox},
                                                                         {options.twoButtons, &_words.twoButtons},
                                                                         {options.smooth, &_words.smooth},
                                                                         {options.svga, &_words.svga}}};
    for (size_t i = 0; i < states.size(); ++i)
        turned[i].text = _game.words(states[i].first ? states[i].second->on : states[i].second->off);
    menu(Menu::kButtons).lines.back().off = options.twoButtons;

    for (int i = 0; i < kSlots; ++i) {
        const std::optional<std::string> name = saveName(_game, i);
        Line &saved = menu(Menu::kSave).lines[size_t(i)];
        Line &loaded = menu(Menu::kLoad).lines[size_t(i)];
        saved.text = loaded.text = name.value_or("");
        saved.picked = loaded.picked = name.has_value();
        loaded.off = !name;
    }
}

// Drawing.

void ControlPanel::drawBack() {
    _game.page.fill(0, 0, Page::kWidth, Page::kHeight, kAround);
    _canvas.picture(_screens.panel + kBack, 0, 0);
}

void ControlPanel::draw() {
    const MenuPage &page = now();
    drawBack();
    _canvas.across(kLineLeft, kLineRight, 0x37, kGreen);
    _canvas.picture(_screens.panel + page.picture, 0x50, kTop);
    for (size_t i = 0; i < page.lines.size(); ++i)
        drawLine(page.lines[i], i == page.at);
    if (isIn(Menu::kConfigure)) {
        const std::string control = _game.words(_words.control);
        const std::string keyboard = _game.words(_words.keyboard);
        const Canvas::Size size = _canvas.measure(control + keyboard);
        const int y = 0x84 - size.height;
        _canvas.setColor(kLetters);
        _canvas.write(_canvas.write(centredLeft(size.width), y, control), y, keyboard);
    }
    drawPrompts();
}

void ControlPanel::drawPrompts() {
    constexpr int kY = 0x87;
    _canvas.setColor(kLetters);
    _canvas.write(0x4e, kY, _prompts[0]);
    _canvas.write(0xe6 - _canvas.measure(_prompts[1]).width, kY, _prompts[1]);
    const Canvas::Size size = _canvas.measure(_prompts[2]);
    _canvas.write(centredLeft(size.width), kY + _canvas.measure("A").height + 1, _prompts[2]);
    _canvas.across(kLineLeft, kLineRight, 0x85, kGreen);
}

void ControlPanel::drawIcon(const Line &line, bool lit) {
    const int icon = line.off ? kIconOff : line.does == Does::kPicks && !line.picked ? kIconUnpicked : kIcon;
    _canvas.glyph(icon + int(lit), line.x, line.y);
}

void ControlPanel::drawLine(const Line &line, bool lit) {
    if (line.does == Does::kLoads || line.does == Does::kSaves) {
        drawSlot(line, lit);
        const std::string text = line.picked ? line.text : _game.words(_words.empty);
        _canvas.fill({line.x + 1, line.y + 2, kSlotWidth - 2, kSlotHeight - 2}, kDark);
        _canvas.write(line.x + (line.picked ? 2 : 0x3c), line.y + 2, text);
        return;
    }
    _canvas.fill({0x4b, line.y, 0x9f, kLineHeight}, kDark);
    drawIcon(line, lit);
    const bool bright = lit && (!line.off || line.does == Does::kSetsKey);
    _canvas.setColor(bright ? kBrightLetters : kLetters);
    _canvas.write(line.x + 8, line.y + 1, line.text);
    if (line.does == Does::kSetsKey)
        drawKeyLine(line, lit);
}

// The box of a slot, whose letters come in its colour.
void ControlPanel::drawSlot(const Line &line, bool lit) {
    const uint8_t letters = lit ? kBrightLetters : kLetters;
    const auto color = uint8_t(letters ^ kDark);
    const int right = line.x + kSlotWidth;
    const int bottom = line.y + kSlotHeight;
    _canvas.setColor(letters);
    _canvas.across(line.x, right, line.y, color);
    _canvas.across(line.x, right, bottom, color);
    _canvas.down(line.y, bottom, line.x, color);
    _canvas.down(line.y, bottom, right, color);
}

// The key that a line has now, in its box.
void ControlPanel::drawKeyLine(const Line &line, bool lit) {
    const uint8_t letters = lit ? kBrightLetters : kLetters;
    _canvas.setColor(letters);
    _canvas.fill({line.x + 0x5a, line.y, 0x28, 8}, uint8_t(letters ^ kDark));
    _canvas.fill({line.x + 0x5b, line.y + 1, 0x26, 6}, kDark);
    KeyChoice keys = _game.console.keyChoice();
    const auto number = size_t(&line - now().lines.data());
    _canvas.write(line.x + 0x60, line.y + 1, keyName(keyOf(number, keys)));
}

// Boxes over it.

Canvas::Area ControlPanel::drawBox(int width, int height) {
    _canvas.picture(_screens.box, kLeft, kTop);
    const Canvas::Area box = {centredLeft(width), kTop + (kHeight - height) / 2, width, height};
    _canvas.fill({box.left, box.top, width + 1, height + 1}, kDark);
    const int right = box.left + width + 1;
    const int bottom = box.top + height + 1;
    _canvas.across(box.left - 1, right, box.top - 1, kGreen);
    _canvas.across(box.left - 1, right, bottom, kGreen);
    _canvas.down(box.top - 1, bottom, box.left - 1, kGreen);
    _canvas.down(box.top - 1, bottom, right, kGreen);
    return box;
}

bool ControlPanel::ask(const std::string &question, const std::string &yes, const std::string &no) {
    const int letters = _canvas.measure("A").height;
    int width = std::max(_canvas.measure(question).width, _canvas.measure(yes).width);
    if (!no.empty())
        width = std::max(width, _canvas.measure(no).width);
    const Canvas::Area box = drawBox(width + 7, letters * (no.empty() ? 4 : 5));
    const auto write = [&](int y, uint8_t color, const std::string &text) {
        _canvas.setColor(color);
        _canvas.write(box.left + (box.width - _canvas.measure(text).width) / 2, y, text);
    };
    int y = box.top + letters + 1;
    write(y, kBrightLetters, question);
    y += 2 * letters - 1;
    _canvas.across(box.left + 3, box.left + box.width - 3, y, kGreen);
    y += 2;
    write(y, kLetters, yes);
    write(y + letters, kLetters, no);
    _canvas.show();

    Console &console = _game.console;
    console.forgetKeys();
    console.untilKey();
    const bool agreed = console.key() == scan::kY || console.key() == console.keyChoice().jump;
    console.forgetKeys();
    draw();
    return agreed;
}

void ControlPanel::tell(uint16_t text) {
    ask(_game.words(text), _game.words(_words.anyKey), "");
}

bool ControlPanel::confirm(const QuestionWords &words, bool needed) {
    return !needed || ask(_game.words(words.question), _game.words(words.yes), _game.words(_words.backOut));
}

void ControlPanel::drawTitled(uint16_t title, const std::string &name) {
    const std::string first = _game.words(title);
    const std::string second = '"' + name + '"';
    const Canvas::Size one = _canvas.measure(first);
    const Canvas::Size other = _canvas.measure(second);
    const Canvas::Area box = drawBox(std::max(one.width, other.width) + 6, one.height * 2 + 2);
    _canvas.write(box.left + (box.width - one.width) / 2, box.top + 2, first);
    _canvas.write(box.left + (box.width - other.width) / 2, box.top + 2 + one.height, second);
    _canvas.show();
}

// Going about in it.

void ControlPanel::enter(Menu which) {
    _path.push_back(which);
    _prompts = {_game.words(_words.arrowsMove), _game.words(_words.enterSelects),
                _game.words(_path.size() > 1 ? _words.escapeBacksOut : _words.escapeQuits)};
    refresh();
    draw();
}

void ControlPanel::goBack() {
    if (_path.size() == 1) {
        _done = _quits = confirm(_words.quitQuestion, true);
        return;
    }
    _path.pop_back();
    const Menu to = _path.back();
    _path.pop_back();
    enter(to);
}

void ControlPanel::moveTo(size_t line) {
    MenuPage &page = now();
    const size_t from = std::exchange(page.at, line);
    drawLine(page.lines[from], from == line);
    drawLine(page.lines[line], true);
}

void ControlPanel::choose() {
    MenuPage &page = now();
    const size_t at = page.at;
    const Line line = page.lines[at];
    if (line.off) {
        _game.console.play(kDeniedSound);
        return;
    }
    const auto start = [this](Difficulty difficulty) {
        if (confirm(_words.newQuestion, _unsaved)) {
            _game.request.newGame = difficulty;
            _done = true;
        }
    };
    switch (line.does) {
    case Does::kOpens:
        enter(line.opens);
        break;
    case Does::kPicks:
        for (Line &other : page.lines)
            other.picked = false;
        page.lines[at].picked = true;
        draw();
        break;
    case Does::kEasy:
        start(Difficulty::kEasy);
        break;
    case Does::kNormal:
        start(Difficulty::kNormal);
        break;
    case Does::kHard:
        start(Difficulty::kHard);
        break;
    case Does::kLoads:
        load(at);
        break;
    case Does::kSaves:
        save(at);
        break;
    case Does::kReturns:
        _done = true;
        break;
    case Does::kEnds:
        _done = _game.request.toTitle = confirm(_words.endQuestion, _unsaved);
        break;
    case Does::kQuits:
        _done = _quits = confirm(_words.quitQuestion, true);
        break;
    case Does::kPlaysPaddleWar:
        playPaddleWar();
        draw();
        break;
    case Does::kTurnsOption:
        turnOption(at);
        break;
    case Does::kSetsKey:
        setKey(at);
        break;
    }
}

void ControlPanel::hear(uint8_t key) {
    const MenuPage &page = now();
    const KeyChoice &keys = _game.console.keyChoice();
    if (key == scan::kUp) {
        if (page.at > 0)
            moveTo(page.at - 1);
    } else if (key == scan::kDown) {
        if (page.at + 1 < page.lines.size())
            moveTo(page.at + 1);
    } else if (key == scan::kEnter || key == keys.jump || key == keys.pogo) {
        choose();
    } else if (key == scan::kEscape) {
        goBack();
    } else if (key == scan::kF1) {
        showHelp(_game);
        draw();
    } else {
        const auto line = std::ranges::find(page.lines, key, &Line::key);
        if (line != page.lines.end())
            moveTo(size_t(line - page.lines.begin()));
    }
}

void ControlPanel::open() {
    Console &console = _game.console;
    _inGame = _unsaved = _game.world && !_game.demo.demo;
    _done = _quits = false;
    console.stopSong();
    _game.page.setPan(0, 0);
    std::vector<Line> &sounds = menu(Menu::kSound).lines;
    std::vector<Line> &music = menu(Menu::kMusic).lines;
    const size_t sound =
        size_t(console.soundCard()) + size_t(console.quiet() && console.soundCard() == SoundCard::kAdLib);
    for (size_t i = 0; i < sounds.size(); ++i)
        sounds[i].picked = i == sound;
    menu(Menu::kSound).at = sound;
    for (size_t i = 0; i < music.size(); ++i)
        music[i].picked = i == size_t(console.musicOn());
    menu(Menu::kMusic).at = size_t(console.musicOn());
    constexpr size_t kReturnLine = 4;
    menu(Menu::kMain).at = _inGame ? kReturnLine : 0;
    _path.clear();
    enter(Menu::kMain);
    console.setLight(Light::kNormal);
    console.forgetKeys();

    bool lit = true;
    uint32_t turned = console.clock();
    while (!_done) {
        if (console.clock() - turned >= kBlink) {
            lit = !lit;
            turned = console.clock();
            const Line &line = now().lines[now().at];
            if (line.does == Does::kLoads || line.does == Does::kSaves)
                drawSlot(line, true);
            else
                drawIcon(line, lit);
        }
        _canvas.show();
        console.frames(1);
        if (const uint8_t key = console.key()) {
            console.forgetKeys();
            hear(key);
            console.forgetKeys();
            lit = true;
            turned = console.clock();
        }
    }
    apply();
    if (_quits) {
        constexpr uint8_t kLettersOnWhite = 3;
        _canvas.setLetters(Letters::kUsual);
        _canvas.open(20, 3);
        _canvas.setColor(kLettersOnWhite);
        _canvas.printInMiddle(_game.words(_words.quitting));
        _canvas.show();
        throw GameLeft{};
    }
}

// Has the sounds and the music as they were picked, and keeps everything.
void ControlPanel::apply() {
    const auto pickedOf = [this](Menu which) {
        const std::vector<Line> &lines = menu(which).lines;
        return size_t(std::ranges::find(lines, true, &Line::picked) - lines.begin());
    };
    const size_t sound = pickedOf(Menu::kSound);
    const auto loudest = size_t(SoundCard::kAdLib);
    _game.console.setSoundCard(SoundCard(std::min(sound, loudest)), sound > loudest);
    _game.console.setMusicOn(pickedOf(Menu::kMusic) == 1);
    saveSettings(_game);
}

// What lines do.

void ControlPanel::turnOption(size_t line) {
    Options &options = _game.options;
    const std::array<std::pair<bool *, const OptionWords *>, 4> all = {{{&options.scoreBox, &_words.scoreBox},
                                                                        {&options.twoButtons, &_words.twoButtons},
                                                                        {&options.smooth, &_words.smooth},
                                                                        {&options.svga, &_words.svga}}};
    const auto &[option, words] = all[line];
    *option = !*option;
    refresh();
    tell(*option ? words->nowOn : words->nowOff);
}

void ControlPanel::load(size_t slot) {
    if (!confirm(_words.loadQuestion, _unsaved))
        return;
    drawTitled(_words.loading, now().lines[slot].text);
    _game.request.load = loadGame(_game, int(slot));
    if (_game.request.load) {
        _done = true;
        return;
    }
    draw();
    ask(_game.words(_words.error) + _game.words(_words.incomplete), _game.words(_words.anyKeyLoud), "");
}

void ControlPanel::save(size_t slot) {
    _prompts[0] = _game.words(_words.typeName);
    _prompts[1] = _game.words(_words.enterAccepts);
    draw();
    const Line line = now().lines[slot];
    _canvas.fill({line.x + 1, line.y + 2, kSlotWidth - 2, kSlotHeight - 2}, kDark);
    _canvas.setColor(kBrightLetters);
    std::optional<std::string> name =
        _canvas.type(line.x + 2, line.y + 2, line.text, {.characters = kLongestSaveName, .width = 0x8a});
    if (name) {
        if (name->empty())
            name = _game.words(_words.untitled);
        drawTitled(_words.saving, *name);
        if (saveGame(_game, int(slot), *name)) {
            _unsaved = false;
        } else {
            draw();
            ask(_game.words(_words.error) + _game.words(_words.diskFull), _game.words(_words.anyKeyLoud), "");
        }
    }
    _path.pop_back();
    enter(Menu::kSave);
}

uint8_t &ControlPanel::keyOf(size_t line, KeyChoice &keys) const {
    if (isIn(Menu::kButtons))
        return line == 0 ? keys.jump : line == 1 ? keys.pogo : keys.shoot;
    // The menu goes round; the file's order is by rows.
    constexpr std::array<size_t, 8> kPlaces = {0, 1, 2, 4, 7, 6, 5, 3};
    return keys.directions[kPlaces[line]];
}

std::string ControlPanel::keyName(uint8_t key) const {
    const Program &program = _game.data.program;
    const std::string named = program.textInImage(_words.namedKeys);
    const size_t at = named.find(char(key));
    return at == std::string::npos ? program.textAt(_words.keyNames + size_t(key) * 2)
                                   : program.textAt(_words.namedKeyNames + at * 2);
}

void ControlPanel::setKey(size_t line) {
    const Line place = now().lines[line];
    Console &console = _game.console;
    // A key is only itself meanwhile, whatever the launcher has it do.
    console.keyboard().setTyping(true);
    console.forgetKeys();
    uint32_t turned = console.clock() - kBlink;
    bool lit = false;
    while (!console.key() || console.key() == scan::kLeftShift) {
        if (console.clock() - turned >= kBlink) {
            turned = console.clock();
            lit = !lit;
            _canvas.fill({place.x + 0x5a, place.y, 0x28, 8}, kBrightLetters ^ kDark);
            _canvas.fill({place.x + 0x5b, place.y + 1, 0x26, 6}, kDark);
            if (lit)
                _canvas.glyph(kWaitsForKey, place.x + 0x6a, place.y);
            _canvas.show();
        }
        console.frames(1);
    }
    const uint8_t key = console.key();
    console.keyboard().setTyping(false);
    console.forgetKeys();
    if (key != scan::kEscape) {
        KeyChoice keys = console.keyChoice();
        uint8_t &chosen = keyOf(line, keys);
        std::vector<uint8_t> others(keys.directions.begin(), keys.directions.end());
        others.insert(others.end(), {keys.jump, keys.pogo, keys.shoot});
        if (key != chosen && std::ranges::find(others, key) != others.end()) {
            tell(_words.keyUsed);
            return;
        }
        chosen = key;
        console.setKeyChoice(keys);
    }
    draw();
}

// The game within the game (0x1c241).

void ControlPanel::drawPoints(int keen, int computer) {
    constexpr int kY = 0x34;
    _canvas.setColor(kBrightLetters);
    const auto write = [&](int x, int width, uint16_t text, int points) {
        _canvas.fill({x, kY, width, 6}, kDark);
        _canvas.write(_canvas.write(x, kY, _game.words(text)), kY, std::to_string(points));
    };
    write(0x50, 0x2a, _words.keen, keen);
    write(0xb6, 0x32, _words.computer, computer);
}

void ControlPanel::playPaddleWar() {
    constexpr int kFieldLeft = 0x4e;
    constexpr int kFieldRight = 0xdb;
    constexpr int kComputerRow = 0x42;
    constexpr int kKeenRow = 0x87;
    constexpr int kPointsToWin = 21;
    const size_t paddlePicture = _screens.box + 3;
    const size_t ballPicture = paddlePicture + 1;
    enum { kHitByKeen, kHitWall, kHitByComputer, kPointLost, kPointWon };

    drawBack();
    _canvas.picture(_screens.panel + kPaddleWar, 0x82, kTop);
    _canvas.across(kLineLeft, kLineRight, 0x3c, kGreen);
    _canvas.across(kLineLeft, kLineRight, 0x8f, kGreen);
    drawPoints(0, 0);

    Console &console = _game.console;
    const auto play = [&](int sound) { console.play(_screens.paddleSounds + sound); };
    int keen = 0x94;
    int computer = 0x94;
    int keenPoints = 0;
    int computerPoints = 0;
    // The ball, in quarters of a pixel, and how far it goes in a tick.
    int ballX = 0;
    int ballY = 0;
    int speedX = 0;
    int speedY = 0;
    bool served = false;
    int toServe = 0;
    int hitsToSpeedUp = 0;
    bool towardsComputer = false;
    int turns = 0;
    const auto startServe = [&] {
        constexpr int kWait = 70;
        served = false;
        toServe = kWait;
        hitsToSpeedUp = 10;
    };
    startServe();

    // Moves everything by a tick; false once it's won or lost.
    const auto tick = [&](const Controls &controls) {
        if (controls.x < 0 && keen > kFieldLeft)
            keen -= 2;
        else if (controls.x > 0 && keen < kFieldRight)
            keen += 2;
        // The computer rests at every third tick.
        if (served && turns++ % 3 != 0) {
            int aim = ballX / 4;
            if (aim % 2 == 0)
                aim += _game.random.next() & 1;
            if (computer + 6 < aim && computer < kFieldRight)
                ++computer;
            else if (computer + 6 > aim && computer > kFieldLeft)
                --computer;
        }
        if (!served) {
            if (--toServe != 0)
                return true;
            served = true;
            speedX = 1 - _game.random.next() % 3;
            speedY = towardsComputer ? -3 : 3;
            ballX = 0x99 * 4;
            ballY = 0x63 * 4;
        }
        if ((ballX + speedX) / 4 > 0xe4 || (ballX + speedX) / 4 < kFieldLeft) {
            play(kHitWall);
            speedX = -speedX;
        }
        ballX += speedX;
        const int nextRow = (ballY + speedY) / 4;
        const bool lost = nextRow > 0x89;
        if (lost || nextRow < 0x3e) {
            towardsComputer = !lost;
            int &points = lost ? computerPoints : keenPoints;
            ++points;
            play(lost ? kPointLost : kPointWon);
            drawPoints(keenPoints, computerPoints);
            if (points == kPointsToWin) {
                tell(lost ? _words.lost : _words.won);
                return false;
            }
            startServe();
            return true;
        }
        ballY += speedY;
        const int x = ballX / 4;
        const int row = ballY / 4;
        const auto hits = [x](int paddle) { return paddle - 5 <= x && paddle + 11 > x; };
        int hitter = 0;
        if (speedY < 0 && row >= kComputerRow && row < kComputerRow + 3 && hits(computer)) {
            hitter = computer;
            play(kHitByComputer);
        } else if (speedY > 0 && row >= kKeenRow - 3 && row < kKeenRow && hits(keen)) {
            if (speedY / 4 < 3 && --hitsToSpeedUp == 0) {
                hitsToSpeedUp = 10;
                ++speedY;
            }
            hitter = keen;
            play(kHitByKeen);
        }
        if (hitter != 0) {
            speedX = (x + 5 - hitter) / 2 - 4;
            if (speedX == 0)
                speedX = -1;
            speedY = -speedY;
        }
        return true;
    };

    const Page empty = _game.page;
    uint32_t then = console.clock();
    console.forgetKeys();
    while (console.key() != scan::kEscape) {
        constexpr uint32_t kMost = 4;
        const uint32_t now = console.clock();
        const Controls controls = console.controls();
        for (uint32_t ticks = std::min(now - then, kMost); ticks > 0; --ticks)
            if (!tick(controls)) {
                console.forgetKeys();
                return;
            }
        then = now;
        _game.page = empty;
        drawPoints(keenPoints, computerPoints);
        if (served)
            _canvas.sprite(ballPicture + size_t(ballX / 4 % 2), ballX / 4, ballY / 4);
        _canvas.sprite(paddlePicture, computer, kComputerRow);
        _canvas.sprite(paddlePicture, keen, kKeenRow);
        _canvas.show();
        console.frames(1);
    }
    console.forgetKeys();
}

} // namespace reluva::keen::galaxy
