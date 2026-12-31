// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The controls dialogs are made of. Their messages' numbers are WM_USER's on.

#include "emulation/x86/win16_block.h"

#include "common/text.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace reluva::x86 {

using namespace win16;

namespace {

constexpr uint16_t kIBeam = 0x7f01;
constexpr uint16_t kArrow = 0x7f00;
constexpr uint16_t kDoubleClicks = 8;
constexpr int kTextMargin = 3; // inside an edit control

// What a control tells its parent.
constexpr uint16_t kClicked = 0;
constexpr uint16_t kDoubleClicked = 5;
constexpr uint16_t kEditFocused = 0x100;
constexpr uint16_t kEditUnfocused = 0x200;
constexpr uint16_t kEditChanged = 0x300;
constexpr uint16_t kEditUpdated = 0x400;
constexpr uint16_t kListSelected = 1;
constexpr uint16_t kListDoubleClicked = 2;

// WM_GETDLGCODE's answers.
constexpr uint32_t kWantsArrows = 1;
constexpr uint32_t kHasSelection = 8;
constexpr uint32_t kDefaultButton = 0x10;
constexpr uint32_t kPlainButton = 0x20;
constexpr uint32_t kWantsCharacters = 0x80;
constexpr uint32_t kIsStatic = 0x100;

constexpr uint32_t kListNotifies = 1; // LBS_
constexpr uint32_t kListSorts = 2;
constexpr uint32_t kListError = 0xffffffff;

} // namespace

void Win16User::addControls() {
    addNativeClass("BUTTON", kDoubleClicks, kArrow, 0, &Win16User::buttonProcedure);
    addNativeClass("STATIC", 0, kArrow, 0, &Win16User::staticProcedure);
    addNativeClass("EDIT", kDoubleClicks, kIBeam, kColorWindow + 1, &Win16User::editProcedure);
    addNativeClass("LISTBOX", kDoubleClicks, kArrow, kColorWindow + 1, &Win16User::listProcedure);
    addNativeClass("SCROLLBAR", 0, kArrow, 0, &Win16User::scrollBarProcedure);
}

void Win16User::notify(uint16_t window, uint16_t code) {
    if (const Window *w = find(window))
        send(w->parent, kCommand, w->menu, wordPair(window, code));
}

void Win16User::redraw(uint16_t window) {
    if (const Window *w = find(window))
        invalidate(window, Area(w->client), true);
}

// "&File" is "File" with its first letter underlined; "&&" is one "&".
std::string Win16User::withoutMnemonic(const std::string &text, int *underlined) const {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '&' && i + 1 < text.size()) {
            ++i;
            if (text[i] != '&' && underlined)
                *underlined = int(out.size());
        }
        out += text[i];
    }
    return out;
}

void Win16User::drawLabel(Win16Gdi::DeviceContext &dc, int x, int y, const std::string &label, uint32_t ink) {
    int underlined = -1;
    const std::string text = withoutMnemonic(label, &underlined);
    _gdi.text(dc, x, y, text, ink);
    if (underlined < 0)
        return;
    const Point before = _gdi.measure(dc, text.substr(0, size_t(underlined)));
    const Point letter = _gdi.measure(dc, text.substr(size_t(underlined), 1));
    const int line = y + letter.y - 2;
    _gdi.fill(dc, Rect(x + before.x, line, x + before.x + letter.x, line + 1), ink);
}

// Has the program draw its button: WM_DRAWITEM, with a DRAWITEMSTRUCT.
void Win16User::drawOwnButton(uint16_t window, uint16_t context, uint16_t action) {
    constexpr uint16_t kIsButton = 4; // ODT_BUTTON
    constexpr uint32_t kSize = 26;
    enum State : uint16_t { kSelected = 1, kIsDisabled = 4, kHasFocus = 0x10 };
    const Window &w = *find(window);
    Win16Gdi::DeviceContext *dc = _gdi.context(context);
    if (!dc)
        return;
    if (w.control->font)
        dc->state.font = w.control->font;
    Block block(_process, kSize);
    const auto state = uint16_t((w.control->pressed ? kSelected : 0) | (w.style & kDisabled ? kIsDisabled : 0) |
                                (_focus == window ? kHasFocus : 0));
    uint16_t at = 0;
    for (const uint16_t v : {kIsButton, w.menu, uint16_t(0), action, state, window, context}) {
        _cpu.write16(block.at(at), v);
        at = uint16_t(at + 2);
    }
    writeRect16(_cpu, block.at(at), Rect(0, 0, w.client.width(), w.client.height()));
    send(w.parent, kDrawItem, w.menu, block.at());
}

// Push buttons, and those the program draws.
uint32_t Win16User::buttonProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    constexpr uint16_t kGetState = kUser + 2;
    constexpr uint16_t kSetState = kUser + 3;
    constexpr uint16_t kSetStyle = kUser + 4;
    constexpr uint32_t kDefault = 1;
    constexpr uint32_t kOwnerDrawn = 0xb;
    constexpr uint32_t kKind = 0xf;
    constexpr uint16_t kAll = 1; // what's to be drawn: everything, that it's pressed, or that it has the focus
    constexpr uint16_t kPress = 2;
    constexpr uint16_t kFocus = 4;
    Window *w = find(window);
    if (!w)
        return 0;
    if (!w->control)
        w->control = std::make_unique<Control>();
    Control &c = *w->control;
    const bool isDefault = (w->style & kKind) == kDefault;
    const bool isOwn = (w->style & kKind) == kOwnerDrawn;
    const auto redrawNow = [&](uint16_t action) {
        if (!isOwn) {
            redraw(window);
            updateWindow(window);
        } else if (isVisible(window)) {
            const uint16_t dc = contextFor(window, false);
            drawOwnButton(window, dc, action);
            releaseContext(dc);
        }
    };
    const auto press = [&](bool pressed) {
        if (std::exchange(c.pressed, pressed) != pressed)
            redrawNow(kPress);
    };
    switch (message) {
    case kCreate:
        if ((w->style & kKind) > kDefault && !isOwn)
            _cpu.abort("Buttons of style " + std::to_string(w->style & kKind) + " aren't supported");
        return 0;
    case kGetDialogCode:
        return isDefault ? kDefaultButton : kPlainButton;
    case kEraseBackground:
        return 1;
    case kPaint: {
        Block block(_process, 32);
        const uint16_t handle = beginPaint(window, block.at());
        if (isOwn) {
            drawOwnButton(window, handle, kAll);
        } else if (Win16Gdi::DeviceContext *dc = _gdi.context(handle)) {
            if (c.font)
                dc->state.font = c.font;
            Rect r(0, 0, w->client.width(), w->client.height());
            _gdi.frame(*dc, r, color(kColorWindowFrame));
            const int edge = isDefault ? 2 : 1; // a thicker line for the one Enter stands for
            if (edge > 1)
                _gdi.frame(*dc, Rect(1, 1, r.right - 1, r.bottom - 1), color(kColorWindowFrame));
            drawEdge(*dc, Rect(edge, edge, r.right - edge, r.bottom - edge), c.pressed);
            const Point size = _gdi.measure(*dc, withoutMnemonic(w->text));
            const int shift = c.pressed ? 1 : 0;
            const Point at((r.right - size.x) / 2 + shift, (r.bottom - size.y) / 2 + shift);
            drawLabel(*dc, at.x, at.y, w->text, color(w->style & kDisabled ? kColorGrayText : kColorButtonText));
            if (_focus == window)
                _gdi.frame(*dc, Rect(at.x - 2, at.y - 1, at.x + size.x + 2, at.y + size.y + 1),
                           color(kColorButtonShadow));
        }
        endPaint(block.at());
        return 0;
    }
    case kSetText:
        w->text = _cpu.string(data);
        redraw(window);
        return 1;
    case win16::kSetFont:
        c.font = word;
        return 0;
    case kGetFont:
        return c.font;
    case win16::kSetFocus:
        isOwn ? redrawNow(kFocus) : redraw(window);
        return 0;
    case kKillFocus:
        c.pressed = false;
        isOwn ? redrawNow(kFocus) : redraw(window);
        return 0;
    case kEnable:
        redraw(window);
        return 0;
    case kLeftDouble:
        if (isOwn) {
            notify(window, kDoubleClicked);
            return 0;
        }
        [[fallthrough]];
    case kLeftDown:
        setCapture(window);
        setFocus(window);
        if (find(window))
            press(true);
        return 0;
    case kMouseMove:
        if (_capture == window)
            press(Rect(0, 0, w->client.width(), w->client.height()).contains(signedWord(data), signedWord(data >> 16)));
        return 0;
    case kLeftUp:
        if (_capture == window) {
            setCapture(0);
            if (std::exchange(c.pressed, false)) {
                redrawNow(kPress);
                notify(window, kClicked);
            }
        }
        return 0;
    case kKeyDown:
        if (word == kKeySpace)
            press(true);
        return 0;
    case kKeyUp:
        if (word == kKeySpace && c.pressed) {
            press(false);
            notify(window, kClicked);
        }
        return 0;
    case kGetState:
        return uint32_t(c.pressed ? 4 : 0) | (_focus == window ? 8 : 0);
    case kSetState:
        press(word);
        return 0;
    case kSetStyle:
        w->style = (w->style & ~kKind) | (word & kKind);
        redraw(window);
        return 0;
    default:
        return defaultProcedure(window, message, word, data);
    }
}

// Text, lines broken between words, or an icon.
uint32_t Win16User::staticProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    constexpr uint32_t kKind = 0x1f;
    constexpr uint32_t kCenter = 1;
    constexpr uint32_t kRight = 2;
    constexpr uint32_t kIcon = 3;
    constexpr uint32_t kNoPrefix = 0x80;
    Window *w = find(window);
    if (!w)
        return 0;
    if (!w->control)
        w->control = std::make_unique<Control>();
    const uint32_t kind = w->style & kKind;
    switch (message) {
    case kGetDialogCode:
        return kIsStatic;
    case kNcHitTest:
        return uint32_t(kHitTransparent);
    case kEraseBackground:
        return 1;
    case win16::kSetFont:
        w->control->font = word;
        return 0;
    case kGetFont:
        return w->control->font;
    case kSetText:
        w->text = _cpu.string(data);
        redraw(window);
        return 1;
    case kPaint: {
        constexpr uint32_t kControlKind = 6;
        Block block(_process, 32);
        const uint16_t handle = beginPaint(window, block.at());
        const uint16_t brush = uint16_t(send(w->parent, kControlColor, handle, wordPair(window, kControlKind)));
        w = find(window);
        Win16Gdi::DeviceContext *dc = _gdi.context(handle);
        if (w && dc) {
            if (w->control->font)
                dc->state.font = w->control->font;
            _gdi.fillWithBrush(*dc, Rect(0, 0, w->client.width(), w->client.height()), brush);
            const auto icon = _pictures.find(uint16_t(w->control->selected));
            if (kind == kIcon) {
                if (icon != _pictures.end())
                    _gdi.picture(*dc, 0, 0, icon->second.picture.w, icon->second.picture.h, icon->second.picture.rgba);
            } else {
                int y = 0;
                const std::string shown = w->style & kNoPrefix ? w->text : withoutMnemonic(w->text);
                const std::vector<std::string> lines = linesOf(*dc, shown, w->client.width());
                for (const std::string &line : lines) {
                    const Point size = _gdi.measure(*dc, line);
                    const int spare = w->client.width() - size.x;
                    const int x = kind == kCenter ? spare / 2 : kind == kRight ? spare : 0;
                    if (lines.size() == 1 && !(w->style & kNoPrefix))
                        drawLabel(*dc, x, y, w->text, dc->state.textColor);
                    else
                        _gdi.text(*dc, x, y, line, dc->state.textColor);
                    y += size.y;
                }
            }
        }
        endPaint(block.at());
        return 0;
    }
    default:
        return defaultProcedure(window, message, word, data);
    }
}

// One line of text.

void Win16User::editInsert(uint16_t window, const std::string &text) {
    Window *w = find(window);
    Control &c = *w->control;
    const auto [from, to] = std::minmax(c.caret, c.anchor);
    const int left = int(w->text.size()) - (to - from);
    const std::string fits = text.substr(0, size_t(std::max(0, c.limit - left)));
    w->text.replace(size_t(from), size_t(to - from), fits);
    c.caret = c.anchor = from + int(fits.size());
    redraw(window);
    notify(window, kEditUpdated);
    notify(window, kEditChanged);
}

void Win16User::editKey(Window &w, uint8_t key) {
    Control &c = *w.control;
    const int length = int(w.text.size());
    const bool shift = _keys[kKeyShift] & 0x80;
    int to = c.caret;
    switch (key) {
    case kKeyLeft:
    case kKeyUpArrow:
        to = std::max(0, c.caret - 1);
        break;
    case kKeyRight:
    case kKeyDownArrow:
        to = std::min(length, c.caret + 1);
        break;
    case kKeyHome:
        to = 0;
        break;
    case kKeyEnd:
        to = length;
        break;
    case kKeyDelete:
        if (c.caret == c.anchor)
            c.caret = std::min(length, c.caret + 1);
        editInsert(w.handle, "");
        return;
    default:
        return;
    }
    c.caret = to;
    if (!shift)
        c.anchor = to;
    redraw(w.handle);
}

uint32_t Win16User::editProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    constexpr uint16_t kGetSelection = kUser;
    constexpr uint16_t kSetSelection = kUser + 1;
    constexpr uint16_t kLimitText = kUser + 21;
    Window *w = find(window);
    if (!w)
        return 0;
    if (!w->control)
        w->control = std::make_unique<Control>();
    Control &c = *w->control;
    const auto length = int(w->text.size());
    // The first character shown, so that the caret is in sight.
    const auto first = [&](const Win16Gdi::DeviceContext &dc) {
        int from = 0;
        while (from < c.caret && _gdi.measure(dc, w->text.substr(size_t(from), size_t(c.caret - from))).x >
                                     w->client.width() - 2 * kTextMargin)
            ++from;
        return from;
    };
    switch (message) {
    case kCreate:
        if (w->style & 4) // ES_MULTILINE
            _cpu.abort("Edit controls of more than one line aren't supported");
        return 0;
    case kGetDialogCode:
        return kWantsArrows | kHasSelection | kWantsCharacters;
    case win16::kSetFont:
        c.font = word;
        return 0;
    case kGetFont:
        return c.font;
    case kSetText:
        w->text = data ? _cpu.string(data) : std::string();
        c.caret = c.anchor = 0;
        redraw(window);
        notify(window, kEditUpdated);
        notify(window, kEditChanged);
        return 1;
    case kPaint: {
        Block block(_process, 32);
        const uint16_t handle = beginPaint(window, block.at());
        if (Win16Gdi::DeviceContext *dc = _gdi.context(handle)) {
            if (c.font)
                dc->state.font = c.font;
            const int from = first(*dc);
            const bool focused = _focus == window;
            const auto [start, end] = std::minmax(c.caret, c.anchor);
            int x = kTextMargin;
            int caret = x;
            const int height = _gdi.measure(*dc, "X").y;
            const int y = std::max(0, (w->client.height() - height) / 2);
            for (int i = from; i < length; ++i) {
                const std::string one = w->text.substr(size_t(i), 1);
                const int wide = _gdi.measure(*dc, one).x;
                const bool selected = focused && i >= start && i < end;
                if (selected)
                    _gdi.fill(*dc, Rect(x, y, x + wide, y + height), color(kColorHighlight));
                _gdi.text(*dc, x, y, one, color(selected ? kColorHighlightText : kColorWindowText));
                x += wide;
                if (i + 1 == c.caret)
                    caret = x;
            }
            if (focused)
                _gdi.fill(*dc, Rect(caret, y, caret + 1, y + height), color(kColorWindowText));
        }
        endPaint(block.at());
        return 0;
    }
    case win16::kSetFocus:
        redraw(window);
        notify(window, kEditFocused);
        return 0;
    case kKillFocus:
        redraw(window);
        notify(window, kEditUnfocused);
        return 0;
    case kLeftDown:
    case kLeftDouble:
    case kMouseMove: {
        if (message == kMouseMove && _capture != window)
            return 0;
        if (message != kMouseMove) {
            setFocus(window);
            setCapture(window);
        }
        const uint16_t handle = contextFor(window, false);
        Win16Gdi::DeviceContext *dc = _gdi.context(handle);
        if (!dc)
            return 0;
        if (c.font)
            dc->state.font = c.font;
        int at = first(*dc);
        int x = kTextMargin;
        for (; at < length; ++at) {
            const int wide = _gdi.measure(*dc, w->text.substr(size_t(at), 1)).x;
            if (x + wide / 2 > signedWord(data))
                break;
            x += wide;
        }
        releaseContext(handle);
        c.caret = at;
        if (message == kLeftDown)
            c.anchor = at;
        if (message == kLeftDouble) {
            c.anchor = 0;
            c.caret = length;
        }
        redraw(window);
        return 0;
    }
    case kLeftUp:
        if (_capture == window)
            setCapture(0);
        return 0;
    case kKeyDown:
        editKey(*w, uint8_t(word));
        return 0;
    case kCharacter:
        if (word == kKeyBackspace) {
            if (c.caret == c.anchor)
                c.anchor = std::max(0, c.caret - 1);
            editInsert(window, "");
        } else if (word >= kKeySpace) {
            editInsert(window, std::string(1, char(word)));
        }
        return 0;
    case kGetSelection:
        return wordPair(std::min(c.caret, c.anchor), std::max(c.caret, c.anchor));
    case kSetSelection:
        c.anchor = std::clamp(int(data & 0xffff), 0, length);
        c.caret = std::clamp(int(data >> 16), 0, length);
        redraw(window);
        return 1;
    case kLimitText:
        c.limit = word ? word : 0x7fff;
        return 0;
    default:
        return defaultProcedure(window, message, word, data);
    }
}

// Lists.

int Win16User::lineHeight(const Window &w) {
    const uint16_t handle = _gdi.createContext();
    Win16Gdi::DeviceContext *dc = _gdi.context(handle);
    if (w.control->font)
        dc->state.font = w.control->font;
    const int height = _gdi.measure(*dc, "X").y;
    _gdi.deleteContext(handle);
    return std::max(height, 1);
}

int Win16User::listLines(const Window &w) {
    return std::max(1, w.client.height() / lineHeight(w));
}

// Keeps the selection in sight, and tells its parent if the player did it.
void Win16User::selectListItem(uint16_t window, int item, bool tell) {
    Window *w = find(window);
    Control &c = *w->control;
    c.selected = item >= 0 && item < int(c.items.size()) ? item : -1;
    if (c.selected >= 0) {
        const int lines = listLines(*w);
        c.top = std::clamp(c.top, std::max(0, c.selected - lines + 1), c.selected);
        setScroll(window, 1, std::nullopt, c.top, true);
    }
    redraw(window);
    if (tell && w->style & kListNotifies)
        notify(window, kListSelected);
}

uint32_t Win16User::listProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    enum {
        kAddString = kUser + 1,
        kInsertString,
        kDeleteString,
        kResetContent = kUser + 5,
        kSetCurrent = kUser + 7,
        kGetSelected,
        kGetCurrent,
        kGetItem,
        kGetItemLength,
        kGetCount,
        kSelectString,
    };
    Window *w = find(window);
    if (!w)
        return 0;
    if (!w->control)
        w->control = std::make_unique<Control>();
    Control &c = *w->control;
    const int count = int(c.items.size());
    const bool valid = word < count;
    const auto changed = [&] {
        const int most = std::max(0, int(c.items.size()) - listLines(*w));
        c.top = std::min(c.top, most);
        setScroll(window, 1, std::array{0, most}, c.top, true);
        redraw(window);
    };
    switch (message) {
    case kCreate:
        w->scrollBars[1].most = 0;
        setPosition(window, 0, {}, kNoMove | kNoSize | kNoOrder | kNoActivate | kFrameChanged | kNoRedraw);
        return 0;
    case kGetDialogCode:
        return kWantsArrows | kWantsCharacters;
    case win16::kSetFont:
        c.font = word;
        return 0;
    case kGetFont:
        return c.font;
    case kAddString:
    case kInsertString: {
        const std::string s = _cpu.string(data);
        auto at = c.items.end();
        if (message == kInsertString && word <= count)
            at = c.items.begin() + word;
        else if (message == kAddString && w->style & kListSorts)
            at = std::ranges::upper_bound(c.items, text::toUpper(s), {},
                                          [](const std::string &i) { return text::toUpper(i); });
        const auto index = uint32_t(at - c.items.begin());
        c.items.insert(at, s);
        changed();
        return index;
    }
    case kDeleteString:
        if (!valid)
            return kListError;
        c.items.erase(c.items.begin() + word);
        c.selected = c.selected == word ? -1 : c.selected - int(c.selected > word);
        changed();
        return uint32_t(c.items.size());
    case kResetContent:
        c.items.clear();
        c.selected = -1;
        c.top = 0;
        changed();
        return 0;
    case kSetCurrent:
        selectListItem(window, signedWord(word), false);
        return valid ? word : kListError;
    case kGetSelected:
        return valid ? c.selected == word : kListError;
    case kGetCurrent:
        return uint32_t(c.selected);
    case kGetItem: {
        if (!valid)
            return kListError;
        const std::string &s = c.items[word];
        if (uint8_t *to = _cpu.at(data, uint32_t(s.size() + 1)))
            std::copy_n(s.c_str(), s.size() + 1, to);
        return uint32_t(s.size());
    }
    case kGetItemLength:
        return valid ? uint32_t(c.items[word].size()) : kListError;
    case kGetCount:
        return uint32_t(count);
    case kSelectString: { // the next that starts so, after one, all around
        const std::string start = text::toUpper(_cpu.string(data));
        for (int i = 1; i <= count; ++i) {
            const int at = (std::max(-1, signedWord(word)) + i) % count;
            if (text::toUpper(c.items[size_t(at)]).starts_with(start)) {
                selectListItem(window, at, false);
                return uint32_t(at);
            }
        }
        return kListError;
    }
    case win16::kSize:
        changed();
        return 0;
    case kPaint: {
        Block block(_process, 32);
        const uint16_t handle = beginPaint(window, block.at());
        if (Win16Gdi::DeviceContext *dc = _gdi.context(handle)) {
            if (c.font)
                dc->state.font = c.font;
            const int height = lineHeight(*w);
            for (int i = c.top, y = 0; i < count && y < w->client.height(); ++i, y += height) {
                const bool selected = i == c.selected;
                if (selected)
                    _gdi.fill(*dc, Rect(0, y, w->client.width(), y + height), color(kColorHighlight));
                _gdi.text(*dc, 2, y, c.items[size_t(i)], color(selected ? kColorHighlightText : kColorWindowText));
            }
        }
        endPaint(block.at());
        return 0;
    }
    case kLeftDown:
    case kLeftDouble:
    case kMouseMove: {
        if (message == kMouseMove && _capture != window)
            return 0;
        if (message != kMouseMove) {
            setFocus(window);
            if (!find(window))
                return 0;
            setCapture(window);
        }
        const int item = c.top + signedWord(data >> 16) / lineHeight(*w);
        if (item != c.selected && item >= 0 && item < count)
            selectListItem(window, item, true);
        if (message == kLeftDouble && find(window) && w->style & kListNotifies)
            notify(window, kListDoubleClicked);
        return 0;
    }
    case kLeftUp:
        if (_capture == window)
            setCapture(0);
        return 0;
    case kKeyDown: {
        const int lines = listLines(*w);
        int to = std::max(c.selected, 0);
        switch (word) {
        case kKeyUpArrow:
        case kKeyLeft:
            to = c.selected - 1;
            break;
        case kKeyDownArrow:
        case kKeyRight:
            to = c.selected + 1;
            break;
        case kKeyPageUp:
            to -= lines - 1;
            break;
        case kKeyPageDown:
            to += lines - 1;
            break;
        case kKeyHome:
            to = 0;
            break;
        case kKeyEnd:
            to = count - 1;
            break;
        default:
            return 0;
        }
        to = std::clamp(to, 0, std::max(count - 1, 0));
        if (count && to != c.selected)
            selectListItem(window, to, true);
        return 0;
    }
    case kCharacter: // the next that starts with it
        for (int i = 1; i <= count; ++i) {
            const int at = (std::max(c.selected, 0) + i) % count;
            const std::string &s = c.items[size_t(at)];
            if (!s.empty() && std::toupper(uint8_t(s[0])) == std::toupper(word)) {
                selectListItem(window, at, true);
                break;
            }
        }
        return 0;
    case kVScroll: {
        const int lines = listLines(*w);
        int top = c.top;
        switch (word) { // SB_
        case 0:
            --top;
            break;
        case 1:
            ++top;
            break;
        case 2:
            top -= lines - 1;
            break;
        case 3:
            top += lines - 1;
            break;
        case 4:
        case 5:
            top = int(data & 0xffff);
            break;
        default:
            return 0;
        }
        c.top = std::clamp(top, 0, std::max(0, count - lines));
        setScroll(window, 1, std::nullopt, c.top, true);
        redraw(window);
        updateWindow(window);
        return 0;
    }
    default:
        return defaultProcedure(window, message, word, data);
    }
}

// Scroll bars by themselves.
uint32_t Win16User::scrollBarProcedure(uint16_t window, uint16_t message, uint16_t word, uint32_t data) {
    constexpr uint32_t kDownwards = 1; // SBS_VERT
    Window *w = find(window);
    if (!w)
        return 0;
    const bool down = w->style & kDownwards;
    switch (message) {
    case kGetDialogCode:
        return kWantsArrows;
    case kEraseBackground:
        return 1;
    case kPaint: {
        Block block(_process, 32);
        const uint16_t handle = beginPaint(window, block.at());
        if (Win16Gdi::DeviceContext *dc = _gdi.context(handle))
            drawScrollBar(*dc, Rect(0, 0, w->client.width(), w->client.height()), down, w->scrollBars[0],
                          !(w->style & kDisabled) && w->scrollBars[0].most > w->scrollBars[0].least);
        endPaint(block.at());
        return 0;
    }
    case kLeftDown:
    case kLeftDouble:
        trackScrollBar(window, down ? 3 : 2,
                       Point(signedWord(data) + w->client.left, signedWord(data >> 16) + w->client.top));
        return 0;
    default:
        return defaultProcedure(window, message, word, data);
    }
}

} // namespace reluva::x86
