// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/ui/windows.h"

#include "engines/carmen/render/lettering.h"

#include <algorithm>
#include <array>

namespace reluva::carmen {

namespace {

// Of the program's colours.
constexpr uint8_t kBlack = 0;
constexpr uint8_t kShadow = 8;
constexpr uint8_t kRed = 12;
constexpr uint8_t kYellow = 14;
constexpr uint8_t kWhite = 15;

// A message's window, inside its frame (DS:430a).
constexpr Rect kInside{56, 68, 264, 119};
constexpr int kMessageTicks = 216;

// A question's two buttons (DS:4150), and how long one stays pressed, then let go.
constexpr std::array<Button, 2> kYesNo = {{{{100, 102, 140, 114}, 1, 1, 0, 0}, {{180, 102, 220, 114}, 0, 0, 1, 1}}};
constexpr int kNo = 1;
constexpr int kPressTicks = 12;
constexpr uint8_t kButtonShape = 0x86; // the button itself is a character of the game's font

constexpr uint16_t kBubbleSet = 65476;

Rect moved(Rect area, int right, int down) {
    area.translate(right, down);
    return area;
}

Rect grown(const Rect &area, int across, int down) {
    return {area.left - across, area.top - down, area.right + across, area.bottom + down};
}

} // namespace

// By 0857:0eea and 0857:100d, with the style at DS:42de.
class Windows::Window {
public:
    explicit Window(Screen &screen) : _screen(screen), _under(screen.canvas()) {
        Canvas &canvas = screen.canvas();
        const Rect &in = kInside;
        canvas.fill({kOutside.left, kOutside.top, kOutside.right - kShadowRight, kOutside.bottom - kShadowDown},
                    kBlack);
        canvas.fill({kOutside.right - kShadowRight, in.top, kOutside.right, kOutside.bottom}, kShadow);
        canvas.fill({in.left, kOutside.bottom - kShadowDown, kOutside.right, kOutside.bottom}, kShadow);
        // A white band, a pixel in from the edge.
        const Rect band = grown(in, kMargin - 1, kMargin - 1);
        canvas.fill({band.left, band.top, in.left, band.bottom}, kWhite);
        canvas.fill({in.right, band.top, band.right, band.bottom}, kWhite);
        canvas.fill({in.left, band.top, in.right, in.top}, kWhite);
        canvas.fill({in.left, in.bottom, in.right, band.bottom}, kWhite);
    }
    ~Window() { _screen.canvas().copy(_under, kOutside); }
    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;

private:
    static constexpr int kMargin = 4;
    static constexpr int kShadowDown = 3;
    static constexpr int kShadowRight = 4;
    static constexpr Rect kOutside{kInside.left - kMargin, kInside.top - kMargin,
                                   kInside.right + kMargin + kShadowRight, kInside.bottom + kMargin + kShadowDown};

    Screen &_screen;
    Canvas _under;
};

Windows::Windows(Screen &screen, Sounds &sounds)
    : _screen(screen), _sounds(sounds), _bubble(screen.load(DataFile::kBubbles, kBubbleSet)) {
}

// By 0857:0d6d: the middle of a large one; low and to the right in a small one, so that the pointer doesn't hide it.
void Windows::pointAt(const Button &button) {
    constexpr int kLarge = 30;
    const Rect &area = button.area;
    if (area.width() > kLarge || area.height() > kLarge)
        _screen.movePointer({(area.left + area.right) / 2, (area.top + area.bottom) / 2});
    else
        _screen.movePointer({area.right - 3 * area.width() / 10, area.bottom - 3 * area.height() / 10});
}

// By 0857:0930 and, for the keys that work wherever there's something to choose, 0349:0006.
int Windows::choose(std::span<const Button> buttons, int current) {
    struct Shown {
        Screen &screen;
        bool before;
        ~Shown() { screen.showPointer(before); }
    } const shown{_screen, _screen.showPointer(true)};

    if (_keyboard)
        pointAt(buttons[size_t(current)]);
    for (;;) {
        const Input input = _screen.idle();
        const Button &at = buttons[size_t(current)];
        int next = -1;
        switch (input) {
        case Input::kChoose: {
            const auto found =
                std::ranges::find_if(buttons, [&](const Button &b) { return b.area.contains(_screen.pointer()); });
            if (found != buttons.end())
                return int(found - buttons.begin());
            break;
        }
        case Input::kCancel:
            return -1;
        case Input::kLeft:
            next = at.left;
            break;
        case Input::kRight:
            next = at.right;
            break;
        case Input::kUp:
            next = at.up;
            break;
        case Input::kDown:
            next = at.down;
            break;
        case Input::kNext:
            next = (current + 1) % int(buttons.size());
            break;
        case Input::kMode:
            changeMode();
            break;
        case Input::kVersion:
            message(_screen.data().program().text(Text::kAbout));
            break;
        case Input::kSound:
            _sounds.turn(!_sounds.on());
            message(_screen.data().program().text(_sounds.on() ? Text::kSoundOn : Text::kSoundOff));
            break;
        default:
            break;
        }
        if (next < 0)
            continue;
        // With the mouse away from it, the first press only brings the pointer to the button it's at.
        if (_keyboard || at.area.contains(_screen.pointer()))
            current = next;
        pointAt(buttons[size_t(current)]);
    }
}

void Windows::changeMode() {
    _keyboard = !_keyboard;
    message(_screen.data().program().text(_keyboard ? Text::kKeyboardMode : Text::kMouseMode));
}

// By 0857:0e10. Nothing moves by itself behind it.
void Windows::message(const std::string &text) {
    const bool pointer = _screen.showPointer(false);
    {
        const Window window(_screen);
        const WhileWaiting still(_screen, {});
        write(_screen.canvas(), _screen.font(), text, grown(kInside, -2, -1), Along::kCenter, Along::kCenter, kWhite);
        const uint64_t end = _screen.after(kMessageTicks);
        while (_screen.idle() == Input::kNone && !_screen.over(end)) {}
    }
    _screen.showPointer(pointer);
}

// By 0857:334f.
bool Windows::ask(const std::string &question) {
    const Window window(_screen);
    write(_screen.canvas(), _screen.font(), question, grown(kInside, -2, -4), Along::kCenter, Along::kStart, kWhite);
    const Program &program = _screen.data().program();
    const std::array<std::string, 2> labels = {program.text(Text::kYes), program.text(Text::kNo)};
    for (size_t i = 0; i < labels.size(); ++i)
        drawButton(kYesNo[i].area, labels[i], false);
    const Point before = _screen.pointer();
    const int chosen = choose(kYesNo, kNo);
    if (chosen >= 0)
        for (const bool pressed : {true, false}) {
            drawButton(kYesNo[size_t(chosen)].area, labels[size_t(chosen)], pressed);
            _screen.wait(kPressTicks);
        }
    if (_keyboard)
        _screen.movePointer(before);
    return chosen == 0;
}

// By 0857:3440.
void Windows::drawButton(const Rect &area, const std::string &label, bool pressed) {
    Canvas &canvas = _screen.canvas();
    const Rect at = moved(area, pressed, pressed);
    if (pressed)
        canvas.fill(area, kBlack);
    if (const Font::Character *shape = _screen.font().find(kButtonShape)) {
        if (!pressed)
            canvas.letter(area.left + 1, area.top + 1, *shape, kShadow);
        canvas.letter(at.left, at.top, *shape, kWhite);
    }
    write(canvas, _screen.font(), label, at, Along::kCenter, Along::kCenter, pressed ? kRed : kBlack);
}

// By 0857:0bbf.
void Windows::pressAnyKey(const Rect &area) {
    Canvas &canvas = _screen.canvas();
    const Canvas under = canvas;
    canvas.fill(area, kRed);
    canvas.frame(area, kYellow);
    canvas.fill(grown(area, -3, -3), kWhite);
    write(canvas, _screen.font(), _screen.data().program().text(Text::kPressAnyKey), area, Along::kCenter,
          Along::kCenter, kBlack);
    while (_screen.idle() == Input::kNone) {}
    canvas.copy(under, area);
}

// By 0857:2b4f, which sizes it, and 0857:285c, which draws it.
void Windows::bubble(const std::string &words, Rect area, Tail tail, bool growsUp) {
    enum Part { kTopLeft, kTopRight, kBottomLeft, kBottomRight, kLeftTail, kRightTail, kBottomTail };
    constexpr int kLeastBeside = 30; // so that there's room for a tail at the side
    constexpr int kTailAt = 5;       // eighths of the way along its side

    const Font &font = _screen.font();
    int height = int(breakLines(font, words, area.width(), Along::kStart).size()) * lineStep(font);
    if (tail != Tail::kBottom)
        height = std::max(height, kLeastBeside);
    if (growsUp)
        area.top = area.bottom - height;
    else
        area.bottom = area.top + height;

    Canvas &canvas = _screen.canvas();
    canvas.setClip(tail == Tail::kBottom ? grown(area, 12, 12) : grown(area, 21, 3));
    const int left = area.left - 10;
    const int right = area.right - 4;
    const int top = area.top - 2;
    const int bottom = area.bottom - 6;
    canvas.fill({area.left, top, area.right, area.bottom + 1}, kWhite);
    canvas.seeThrough(left, top, _bubble[kTopLeft]);
    canvas.seeThrough(right, top, _bubble[kTopRight]);
    canvas.seeThrough(right, bottom, _bubble[kBottomRight]);
    canvas.fill({left + 2, top + 10, left + 10, bottom}, kWhite);
    canvas.fill({right, top + 10, right + 15, bottom}, kWhite);
    canvas.seeThrough(left, bottom, _bubble[kBottomLeft]);
    canvas.fill({right + 13, top + 10, right + 16, bottom}, kShadow);
    canvas.fill({left + 16, bottom + 7, right, bottom + 9}, kShadow);

    const int acrossFrom = left + 14;
    const int downFrom = top + 8;
    const int beside = (bottom - downFrom - 11) / 8 * kTailAt + downFrom;
    switch (tail) {
    case Tail::kBottom:
        canvas.seeThrough((right - acrossFrom - 9) / 8 * kTailAt + acrossFrom, bottom + 7, _bubble[kBottomTail]);
        break;
    case Tail::kLeft:
        canvas.seeThrough(left - 11, beside, _bubble[kLeftTail]);
        break;
    case Tail::kRight:
        canvas.seeThrough(right + 10, beside, _bubble[kRightTail]);
        break;
    }
    canvas.clearClip();
    write(canvas, font, words, area, Along::kStart, Along::kCenter, kBlack);
}

} // namespace reluva::carmen
