// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/menus/menu.h"

#include <algorithm>
#include <cassert>
#include <string>
#include <utility>

namespace reluva::jedi {

namespace {

// How many of a menu's frames a button is held before it acts again (0xb2f7a).
constexpr uint64_t kFramesToScroll = 4;

struct QuestionLook {
    MenuPictures pictures;
    size_t picture; // which of them has the question
    MenuButton yes;
    MenuButton no;
};

// By Question::About.
const QuestionLook &lookOf(Question::About about) {
    static const QuestionLook kLooks[] = {
        {MenuPictures::kAgentDialogs, 0, {.number = 160, .up = 5, .down = 6}, {.number = 170, .up = 3, .down = 4}},
        {MenuPictures::kAgentDialogs, 1, {.number = 180, .up = 5, .down = 6}, {.number = 190, .up = 3, .down = 4}},
        {MenuPictures::kEscapeDialogs, 0, {.number = 410, .up = 6, .down = 5}, {.number = 400, .up = 4, .down = 3}},
        {MenuPictures::kEscapeDialogs, 1, {.number = 430, .up = 6, .down = 5}, {.number = 420, .up = 4, .down = 3}},
        {MenuPictures::kEscapeDialogs, 2, {.number = 450, .up = 10, .down = 9}, {.number = 440, .up = 8, .down = 7}},
    };
    return kLooks[size_t(about)];
}

// Where a message box's text goes is a picture of its own.
constexpr size_t kTextPlace = 3;
constexpr int kLineHeight = 9;

// 0xb8e34
std::vector<std::string> wrap(const Font &font, std::string_view text, int width) {
    std::vector<std::string> lines(1);
    while (!text.empty()) {
        const size_t end = std::min(text.find_first_of(" \n"), text.size());
        const std::string word(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        if (word.empty())
            continue;
        std::string &line = lines.back();
        const std::string longer = line.empty() ? word : line + ' ' + word;
        if (line.empty() || font.width(longer) <= width)
            line = longer;
        else
            lines.push_back(word);
    }
    return lines;
}

} // namespace

bool isInside(const Delta &picture, int x, int y) {
    return x >= picture.left && x <= picture.right && y >= picture.top && y <= picture.bottom;
}

Menu::Menu(MenuScreen &screen, const std::vector<Delta> &pictures, const Menu *under)
    : _screen(screen), _pictures(pictures), _under(under), _canvas(screen.font()) {
}

int Menu::run() {
    _result.reset();
    show();
    while (!_result && !_screen.left()) {
        for (Event event; !_result && _screen.poll(event);)
            handle(event);
        if (_result || _screen.left())
            break;
        scroll();
        show();
        _screen.wait();
    }
    return _screen.left() ? 0 : *_result;
}

void Menu::handle(const Event &event) {
    switch (event.type) {
    case EventType::kKeyDown:
        handleKey(event);
        break;
    case EventType::kTextInput:
        for (const char *c = event.text; *c; ++c)
            type(*c);
        break;
    case EventType::kMouseDown:
        if (_held || _isDragging)
            break;
        for (MenuButton &b : _buttons)
            if (b.shown && isInside(_pictures[b.up], event.mouseX, event.mouseY))
                _held = &b;
        if (_held) {
            _held->isDown = true;
            _nextScroll = _screen.now() + kFramesToScroll * kFrameMillis;
        } else {
            _isDragging = true;
            pressMouse(event.mouseX, event.mouseY);
        }
        break;
    case EventType::kMouseMove:
        if (_held)
            _held->isDown = isInside(_pictures[_held->up], event.mouseX, event.mouseY);
        else if (_isDragging)
            dragMouse(event.mouseX);
        break;
    case EventType::kMouseUp:
        if (MenuButton *released = std::exchange(_held, nullptr)) {
            if (std::exchange(released->isDown, false))
                press(*released);
        } else if (std::exchange(_isDragging, false)) {
            releaseMouse();
        }
        break;
    case EventType::kJoyButtonDown:
        pressJoystick();
        break;
    default:
        break;
    }
}

void Menu::handleKey(const Event &event) {
    const uint64_t now = _screen.now();
    if (event.repeat && now < _nextRepeat)
        return;
    _nextRepeat = now + kFrameMillis;
    if (pressKey(event.key, event.mods) || event.repeat || (event.mods & (keymod::kCtrl | keymod::kAlt)))
        return;
    for (MenuButton &b : _buttons) {
        if (b.shown && _screen.isKeyOf(event.key, b.number)) {
            pressBriefly(b);
            return;
        }
    }
}

// It stays down while a dialog it opens is there.
void Menu::press(MenuButton &button) {
    button.isDown = true;
    show();
    act(button.number);
    button.isDown = false;
}

void Menu::pressBriefly(MenuButton &button) {
    button.downUntil = _screen.now() + kFrameMillis;
    press(button);
}

void Menu::scroll() {
    if (!_held || !_held->scrolls || !_held->isDown || _screen.now() < _nextScroll)
        return;
    _nextScroll += kFrameMillis;
    act(_held->number);
}

bool Menu::looksDown(const MenuButton &button) const {
    return button.isDown || _screen.now() < button.downUntil;
}

void Menu::draw(Canvas &canvas) const {
    canvas.draw(_pictures.front());
    drawButtons(canvas);
}

void Menu::drawButtons(Canvas &canvas) const {
    for (const MenuButton &b : _buttons)
        if (b.shown)
            canvas.draw(_pictures[looksDown(b) ? b.down : b.up]);
}

MenuButton &Menu::button(int number) {
    const auto found = std::ranges::find(_buttons, number, &MenuButton::number);
    assert(found != _buttons.end());
    return *found;
}

void Menu::compose(Canvas &canvas) const {
    if (_under)
        _under->compose(canvas);
    draw(canvas);
}

void Menu::show() {
    const auto drawnOn = [this](uint8_t color) {
        _canvas.clear(color);
        compose(_canvas);
        return _canvas.pixels();
    };
    if (_screen.hasBackdrop())
        _screen.present(drawnOn(0), drawnOn(0xff));
    else
        _screen.present(drawnOn(0));
}

Question::Question(MenuScreen &screen, About about, const Menu *under)
    : Menu(screen, lookOf(about).pictures, under), _picture(lookOf(about).picture), _yes(lookOf(about).yes.number) {
    _buttons = {lookOf(about).yes, lookOf(about).no};
}

void Question::draw(Canvas &canvas) const {
    canvas.draw(pictures()[_picture]);
    drawButtons(canvas);
}

void Question::act(int button) {
    end(button == _yes ? 1 : 0);
}

// 0x94388
MessageBox::MessageBox(MenuScreen &screen, std::string_view text, const Menu *under)
    : Menu(screen, MenuPictures::kMessage, under) {
    const Delta &place = pictures()[kTextPlace];
    _lines = wrap(screen.font(), text, place.right - place.left);
    _buttons = {{.number = 600, .up = 2, .down = 1}};
}

void MessageBox::draw(Canvas &canvas) const {
    Menu::draw(canvas);
    const Delta &place = pictures()[kTextPlace];
    int y = place.top;
    for (const std::string &line : _lines) {
        canvas.write(place.left, y, line, _screen.color(MenuColor::kMessage));
        y += kLineHeight;
    }
}

} // namespace reluva::jedi
