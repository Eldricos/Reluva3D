// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/events.h"
#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/interface/control.h"
#include "engines/tgb/interface/interface.h"

#include <algorithm>
#include <string>
#include <utility>

// The controls that show a line of text, and the one to write in.

namespace reluva::tgb {

namespace {

/** GuiTextCtrl: a line of text. */
class TextControl : public Control {
public:
    using Control::Control;

    static void describe(Fields &fields) {
        fields.add("text", {[](const Object &object, std::string_view) {
                                return static_cast<const TextControl &>(object)._text;
                            },
                            [](Object &object, std::string_view, const std::string &value) {
                                static_cast<TextControl &>(object).setText(value);
                            }});
        fields.add("textID", &TextControl::_textId);
        fields.add("maxLength", &TextControl::_mostCharacters);
    }

    virtual void setText(const std::string &text) { _text = text; }
    const std::string &text() const { return _text; }

    std::string value() const override { return _text; }
    void setValue(const std::string &value) override {
        setText(value);
        tellVariable(_text);
    }

    void draw(Painter &painter, Point at) override {
        const Profile *const looks = profile();
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        if (looks)
            drawText(painter, area, _text, looks->fontColours[isActive() ? Profile::kText : Profile::kTextOff]);
        drawChildren(painter, at);
    }

protected:
    std::string _text;
    int _mostCharacters = 1024;

private:
    std::string _textId;
};

/** GuiTextEditCtrl: a line of text that the player can write. */
class TextBox : public TextControl {
public:
    using TextControl::TextControl;

    static void describe(Fields &fields) {
        fields.add("validate", &TextBox::_validate);
        fields.add("escapeCommand", &TextBox::_escapeCommand);
        fields.add("historySize", &TextBox::_historySize);
        fields.add("password", &TextBox::_isSecret);
        fields.add("passwordMask", &TextBox::_mask);
        fields.add("tabComplete", &TextBox::_completesTab);
        fields.add("deniedSound", &TextBox::_deniedSound);
        fields.add("sinkAllKeyEvents", &TextBox::_keepsKeys);
    }

    void onAdd(Machine &machine) override {
        fitHeight();
        TextControl::onAdd(machine);
    }

    void setText(const std::string &text) override {
        _text = text;
        moveTo(int(_text.size()), false);
    }

    int cursor() const { return _cursor; }
    void moveTo(int place, bool selects) {
        _cursor = std::clamp(place, 0, int(_text.size()));
        if (!selects)
            _anchor = _cursor;
    }

    void draw(Painter &painter, Point at) override {
        const Profile *const looks = profile();
        const Font *const font = looks ? looks->font() : nullptr;
        if (!font)
            return;
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        if (looks->isOpaque)
            painter.fill(area, looks->fill);
        // It has all nine parts of its theme, whichever border that is.
        if (looks->border < 0)
            drawNineParts(painter, *looks, area, 0);
        else
            drawBorder(painter, *looks, area);

        const std::string shown = shownText();
        const int before = textWidth(*font, shown.substr(0, size_t(_cursor)));
        const bool hasKeys = interface().canvas() && interface().canvas()->focus() == this;
        const int room = area.width() - 2 * indent(*looks);
        // The text moves along so that the place to write is in the box.
        _scroll = hasKeys ? std::clamp(_scroll, std::max(before - room, 0), before) : 0;
        const int x = area.left + startOf(*font, *looks, shown) - _scroll;
        const int y = area.top + (area.height() - font->lineHeight) / 2;

        const Colour colour = looks->fontColours[isActive() ? Profile::kText : Profile::kTextOff];
        const auto first = size_t(std::min(_cursor, _anchor));
        const auto last = size_t(std::max(_cursor, _anchor));
        int next = painter.text(*font, x, y, shown.substr(0, first), colour);
        if (first != last) {
            const std::string selected = shown.substr(first, last - first);
            painter.fill(Rect(next, y, next + textWidth(*font, selected), y + font->lineHeight), looks->fillOver);
            next = painter.text(*font, next, y, selected, looks->fontColours[Profile::kTextOver]);
        }
        painter.text(*font, next, y, shown.substr(last), colour);
        if (hasKeys && first == last && isCursorLit()) {
            const int line = x + before;
            painter.fill(Rect(line, area.top + kCursorTop, line + 1, area.bottom - kCursorFoot), looks->cursorColour);
        }
        drawChildren(painter, at);
    }

    void mouseDown(const MouseInput &mouse) override {
        if (!isActive())
            return;
        Canvas &canvas = *interface().canvas();
        canvas.capture(*this);
        canvas.setFocus(this);
        moveTo(placeAt(mouse.at), (mouse.modifiers & keymod::kShift) != 0);
        if (mouse.clicks > 1)
            selectAll();
    }
    void mouseDragged(const MouseInput &mouse) override { moveTo(placeAt(mouse.at), true); }
    void mouseUp(const MouseInput &) override { interface().canvas()->release(); }

    void gotKeys() override { _since = interface().time(); }
    void lostKeys() override {
        _anchor = _cursor;
        run(_validate);
    }

    bool keyDown(const KeyInput &key) override {
        if (!isActive())
            return false;
        _since = interface().time();
        if (key.character)
            return type(std::string(1, key.character));
        const bool selects = (key.modifiers & keymod::kShift) != 0;
        if (key.modifiers & keymod::kCtrl)
            return keyWithControl(key.key);
        switch (key.key) {
        case key::kReturn:
        case key::kKpEnter:
            runAltCommand();
            return true;
        case key::kEscape:
            run(_escapeCommand);
            return true;
        case key::kLeft:
            moveTo(_cursor - 1, selects);
            return true;
        case key::kRight:
            moveTo(_cursor + 1, selects);
            return true;
        case key::kHome:
            moveTo(0, selects);
            return true;
        case key::kEnd:
            moveTo(int(_text.size()), selects);
            return true;
        case key::kDown:
            // Past the last of the lines written before, of which none are kept.
            setText("");
            return true;
        case key::kBackspace:
        case key::kDelete:
            if (_cursor == _anchor)
                moveTo(_cursor + (key.key == key::kDelete ? 1 : -1), true);
            if (_cursor != _anchor)
                replaceSelected("");
            return true;
        default:
            // What it writes comes after as a character, and is for nobody else.
            return key.key >= key::kSpace && key.key < key::kDelete;
        }
    }

private:
    static constexpr int kCursorTop = 3; // from the box's edges
    static constexpr int kCursorFoot = 2;
    static constexpr uint32_t kBlink = 500; // milliseconds

    void fitHeight() {
        const Profile *const looks = profile();
        const Font *const font = looks && looks->fitsHeight ? looks->font() : nullptr;
        if (font)
            setExtent({extent().x, font->lineHeight + 2 * looks->textOffset.y});
    }

    static int indent(const Profile &looks) { return looks.textOffset.x ? looks.textOffset.x : 3; }
    // From the box's left side to the text, which only goes where the profile
    // wants it while there's room.
    int startOf(const Font &font, const Profile &looks, const std::string &shown) const {
        const int width = textWidth(font, shown);
        int start = indent(looks);
        if (looks.justify == Profile::kRight)
            start = extent().x - start - width;
        else if (looks.justify == Profile::kCenter)
            start = (extent().x - width) / 2;
        return std::max(start, indent(looks));
    }

    bool isCursorLit() const { return (interface().time() - _since) / kBlink % 2 == 0; }

    std::string shownText() const {
        return _isSecret ? std::string(_text.size(), _mask.empty() ? '*' : _mask[0]) : _text;
    }

    int placeAt(Point mouse) const {
        const Profile *const looks = profile();
        const Font *const font = looks ? looks->font() : nullptr;
        if (!font)
            return 0;
        const int across = mouse.x - onCanvas().x - startOf(*font, *looks, shownText()) + _scroll;
        return int(charactersWithin(*font, shownText(), std::max(across, 0)));
    }

    void selectAll() {
        _anchor = 0;
        _cursor = int(_text.size());
    }

    bool keyWithControl(uint32_t key) {
        const auto first = size_t(std::min(_cursor, _anchor));
        const auto count = size_t(std::abs(_cursor - _anchor));
        if ((key == 'c' || key == 'x') && count && !_isSecret)
            machine().setVariable(kClipboard, _text.substr(first, count));
        if (key == 'x' && count && !_isSecret)
            replaceSelected("");
        if (key == 'v')
            type(machine().variable(kClipboard));
        return key == 'c' || key == 'x' || key == 'v';
    }

    bool type(const std::string &characters) {
        const Profile *const looks = profile();
        const bool isNumber = characters.find_first_not_of("0123456789.-") == std::string::npos;
        const size_t selected = size_t(std::abs(_cursor - _anchor));
        if (characters.empty() || (looks && looks->numbersOnly && !isNumber) ||
            _text.size() - selected + characters.size() > size_t(std::max(_mostCharacters, 0))) {
            interface().playSound(_deniedSound);
            return true;
        }
        replaceSelected(characters);
        return true;
    }

    void replaceSelected(const std::string &with) {
        const auto first = size_t(std::min(_cursor, _anchor));
        _text.replace(first, size_t(std::abs(_cursor - _anchor)), with);
        moveTo(int(first + with.size()), false);
        // The command still finds the text before in the variable.
        runCommand();
        tellVariable(_text);
    }

    static constexpr const char *kClipboard = "$Reluva::clipboard";

    std::string _validate;
    std::string _escapeCommand;
    int _historySize = 0;
    bool _isSecret = false;
    std::string _mask = "*";
    bool _completesTab = false;
    Name _deniedSound = nullptr;
    bool _keepsKeys = false;
    int _cursor = 0;
    int _anchor = 0; // the other end of what's selected
    int _scroll = 0;
    uint32_t _since = 0; // when the cursor began to blink
};

/** GuiWindowCtrl: a frame with a title, which the game's scripts neither move nor close. */
class Window : public TextControl {
public:
    Window(Name className, const Fields &fields, Interface &interface) : TextControl(className, fields, interface) {
        setExtent({100, 200});
    }

    static void describe(Fields &fields) {
        fields.add("resizeWidth", &Window::_canWiden);
        fields.add("resizeHeight", &Window::_canHeighten);
        fields.add("canMove", &Window::_canMove);
        fields.add("canClose", &Window::_canClose);
        fields.add("canMinimize", &Window::_canMinimize);
        fields.add("canMaximize", &Window::_canMaximize);
        fields.add("minSize", &Window::_leastSize);
        fields.add("closeCommand", &Window::_closeCommand);
    }

    void draw(Painter &painter, Point at) override {
        // Where its parts are among its theme's.
        constexpr size_t kCloseButton = 0;
        constexpr size_t kLargeButton = 3;
        constexpr size_t kSmallButton = 9;
        constexpr size_t kTop = 12;
        constexpr size_t kDimTop = 15;
        constexpr size_t kSides = 18;
        constexpr size_t kParts = 23;
        constexpr int kButtonIndent = 5;
        constexpr int kButtonGap = 2;
        const Profile *const looks = profile();
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        const std::shared_ptr<const image::Image> picture = looks ? looks->theme() : nullptr;
        const std::vector<Rect> none;
        const std::vector<Rect> &parts = looks ? looks->themeParts() : none;
        if (!picture || parts.size() < kParts)
            return;
        const auto put = [&](const Rect &part, const Rect &to) {
            if (!to.isEmpty())
                painter.picture(*picture, part, to);
        };
        // Dim if the keys go to something outside it.
        const Canvas *const canvas = interface().canvas();
        const Control *const focus = canvas ? canvas->focus() : nullptr;
        const Rect *const top = &parts[!focus || isWithin(focus, *this) ? kTop : kDimTop];
        const Rect *const sides = &parts[kSides];
        const int bar = area.top + top[2].height();
        const int foot = area.bottom - sides[3].height();
        put(top[0], Rect(area.left, area.top, area.left + top[0].width(), bar));
        put(top[1], Rect(area.right - top[1].width(), area.top, area.right, bar));
        put(top[2], Rect(area.left + top[0].width(), area.top, area.right - top[1].width(), bar));
        painter.fill(Rect(area.left + sides[0].width(), bar, area.right - sides[1].width(), foot), looks->fill);
        put(sides[0], Rect(area.left, bar, area.left + sides[0].width(), foot));
        put(sides[1], Rect(area.right - sides[1].width(), bar, area.right, foot));
        put(sides[2], Rect(area.left, foot, area.left + sides[2].width(), area.bottom));
        put(sides[3], Rect(area.left + sides[2].width(), foot, area.right - sides[4].width(), area.bottom));
        put(sides[4], Rect(area.right - sides[4].width(), foot, area.right, area.bottom));
        // Its buttons aren't more than drawn: the game's windows have none.
        int left = area.left + kButtonIndent;
        for (const auto &[isThere, part] : {std::pair(_canClose, kCloseButton), std::pair(_canMinimize, kSmallButton),
                                            std::pair(_canMaximize, kLargeButton)}) {
            const Rect &button = parts[part];
            if (isThere)
                put(button, Rect(left, area.top + kButtonIndent, left + button.width(),
                                 area.top + kButtonIndent + button.height()));
            left += button.width() + kButtonGap;
        }
        constexpr int kMargins = 6; // that the title keeps clear of
        if (const Font *const font = looks->font())
            painter.text(*font,
                         area.left + looks->textOffset.x + (area.width() - kMargins - textWidth(*font, _text)) / 2,
                         area.top + looks->textOffset.y, _text, looks->fontColours[Profile::kText]);
        drawChildren(painter, at);
    }

    void mouseDown(const MouseInput &) override {
        if (Canvas *const canvas = interface().canvas())
            if (Control *const first = firstTabStop(*this))
                canvas->setFocus(first);
    }

private:
    bool _canWiden = true;
    bool _canHeighten = true;
    bool _canMove = true;
    bool _canClose = true;
    bool _canMinimize = true;
    bool _canMaximize = true;
    Point _leastSize{50, 50};
    std::string _closeCommand;
};

} // namespace

void addTexts(Interface &interface) {
    interface.addClass<TextControl>("GuiTextCtrl", "GuiControl");
    interface.addClass<TextBox>("GuiTextEditCtrl", "GuiTextCtrl");
    interface.addClass<Window>("GuiWindowCtrl", "GuiTextCtrl");
    interface.addMethod<TextControl>("GuiTextCtrl", "setText", 1, 1, [](TextControl &c, const Arguments &a) -> Answer {
        c.setText(a[0]);
        return {};
    });
    interface.addMethod<TextBox>("GuiTextEditCtrl", "getText", 0, 0,
                                 [](TextBox &c, const Arguments &) -> Answer { return c.text(); });
    interface.addMethod<TextBox>("GuiTextEditCtrl", "getCursorPos", 0, 0,
                                 [](TextBox &c, const Arguments &) -> Answer { return c.cursor(); });
    interface.addMethod<TextBox>("GuiTextEditCtrl", "setCursorPos", 1, 1, [](TextBox &c, const Arguments &a) -> Answer {
        c.moveTo(textInteger(a[0]), false);
        return {};
    });
}

} // namespace reluva::tgb
