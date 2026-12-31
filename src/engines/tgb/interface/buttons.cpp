// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/interface/control.h"
#include "engines/tgb/interface/interface.h"

#include <algorithm>
#include <memory>
#include <string>

namespace reluva::tgb {

namespace {

/** GuiButtonCtrl: a button that does its `Command`, or stays down until it's pressed again. */
class Button : public Control {
public:
    enum Kind { kPush, kToggle, kRadio };

    Button(Name className, const Fields &fields, Interface &interface) : Control(className, fields, interface) {
        setExtent({140, 30});
    }

    static void describe(Fields &fields) {
        fields.add("text", &Button::_text);
        fields.add("textID", &Button::_textId);
        fields.add("groupNum", &Button::_groupNumber);
        fields.add("buttonType", &Button::_kind, {"PushButton", "ToggleButton", "RadioButton"});
    }

    void draw(Painter &painter, Point at) override {
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        drawPlain(painter, area);
        drawText(painter, area, text(), textColourNow());
        drawChildren(painter, at);
    }

    const std::string &text() const { return _text; }
    /** Of texts that differ only in capitals, all show the first that the scripts had: "add" for "Add". */
    void setText(const std::string &text) { _text = *machine().names().add(text); }

    std::string value() const override { return _isOn ? "1" : "0"; }
    void setValue(const std::string &value) override {
        _isOn = _kind != kPush && textTruth(value);
        tellVariable(this->value());
    }

    /** What a press and letting go do. */
    void click() {
        if (!isActive())
            return;
        if (_kind == kToggle)
            _isOn = !_isOn;
        else if (_kind == kRadio)
            turnOnAlone();
        if (_kind != kPush)
            tellVariable(value());
        const uint32_t self = id();
        machine().callMethod(*this, "onClick", {});
        // A script may have deleted it by now.
        if (machine().objects().find(self) == this)
            runCommand();
    }
    void accelerated() override { click(); }

    void mouseDown(const MouseInput &) override {
        if (!isActive())
            return;
        if (const Profile *const looks = profile()) {
            if (looks->takesKeys)
                interface().canvas()->setFocus(this);
            interface().playSound(looks->soundDown);
        }
        interface().canvas()->capture(*this);
        _isDown = true;
    }
    void mouseUp(const MouseInput &) override {
        if (!isActive() || !_isDown)
            return;
        interface().canvas()->release();
        _isDown = false;
        if (_isOver)
            click();
    }
    void mouseEntered() override {
        _isOver = true;
        if (const Profile *const looks = profile(); looks && isActive() && !_isDown)
            interface().playSound(looks->soundOver);
    }
    void mouseLeft() override { _isOver = false; }

    void setActive(bool isActive) override {
        Control::setActive(isActive);
        if (!isActive)
            _isDown = false;
    }

protected:
    enum State { kNormal, kPressed, kLit, kOff };

    void onSleep() override { _isDown = _isOver = false; }

    State state() const {
        if (!isActive())
            return kOff;
        if ((_isDown && _isOver) || _isOn)
            return kPressed;
        return _isOver ? kLit : kNormal;
    }
    Colour textColourNow() const {
        const Profile *const looks = profile();
        if (!looks)
            return {};
        const int colour = !isActive() ? Profile::kTextOff : _isOver ? Profile::kTextOver : Profile::kText;
        return looks->fontColours[size_t(colour)];
    }
    bool isOn() const { return _isOn; }

    void drawPlain(Painter &painter, const Rect &area) const {
        const Profile *const looks = profile();
        if (!looks || !looks->border)
            return;
        if (looks->border < 0) {
            drawNineParts(painter, *looks, area, size_t(state()));
            return;
        }
        const bool isLit = isActive() && (_isOver || _isOn);
        painter.fill(Rect(area.left + 1, area.top + 1, area.right - 1, area.bottom - 1),
                     isLit ? looks->fillOver : looks->fill);
        painter.frame(area, isLit ? looks->borderColourOver : looks->borderColour);
    }

private:
    void turnOnAlone() {
        if (const Control *const outer = parent())
            for (Object *const object : outer->members())
                if (auto *const other = dynamic_cast<Button *>(object);
                    other && other->_kind == kRadio && other->_groupNumber == _groupNumber)
                    other->_isOn = false;
        _isOn = true;
    }

    std::string _text;
    std::string _textId;
    int _groupNumber = -1;
    int _kind = kPush;
    bool _isOn = false;
    bool _isDown = false;
    bool _isOver = false;
};

/** GuiCheckBoxCtrl: a box to tick, with a text beside it. */
class CheckBox : public Button {
public:
    CheckBox(Name className, const Fields &fields, Interface &interface) : Button(className, fields, interface) {
        Button::setText("Button");
        setField(interface.machine(), interface.machine().names().add("buttonType"), "", "ToggleButton");
    }

    static void describe(Fields &fields) { fields.add("useInactiveState", &CheckBox::_showsOff); }

    void draw(Painter &painter, Point at) override {
        constexpr int kGap = 2;
        constexpr size_t kOffPart = 2;
        const Profile *const looks = profile();
        if (!looks)
            return;
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        const std::shared_ptr<const image::Image> picture = looks->theme();
        const std::vector<Rect> &parts = looks->themeParts();
        const size_t part = !isActive() ? kOffPart : isOn() ? 1 : 0;
        int across = 0;
        if (picture && part < parts.size()) {
            const Rect &box = parts[part];
            const int top = at.y + (extent().y - box.height()) / 2;
            painter.picture(*picture, box, Rect(at.x, top, at.x + box.width(), top + box.height()));
            across = box.width() + kGap;
        }
        drawText(painter, Rect(area.left + across, area.top, area.right, area.bottom), text(), textColourNow());
        drawChildren(painter, at);
    }

private:
    bool _showsOff = false;
};

/** GuiBitmapButtonCtrl: a button with a picture for each of its states, `_h`, `_d` and `_i` after its name. */
class PictureButton : public Button {
public:
    using Button::Button;

    static void describe(Fields &fields) {
        fields.add("bitmap", {[](const Object &object, std::string_view) {
                                  return static_cast<const PictureButton &>(object)._name;
                              },
                              [](Object &object, std::string_view, const std::string &value) {
                                  auto &button = static_cast<PictureButton &>(object);
                                  button.setPicture(button.machine().expandPath(value));
                              }});
    }

    void setPicture(const std::string &name) {
        _name = name;
        if (isAwake())
            load();
    }

    void draw(Painter &painter, Point at) override {
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        const image::Image *const picture = pictureNow();
        if (picture)
            painter.picture(*picture, area);
        if (_showsText) {
            if (!picture)
                drawPlain(painter, area);
            drawText(painter, area, text(), textColourNow());
        }
        drawChildren(painter, at);
    }

protected:
    // One that was turned off comes back on: the game never does it itself.
    void onWake() override {
        setActive(true);
        load();
    }
    void onSleep() override {
        Button::onSleep();
        for (auto &picture : _pictures)
            picture = nullptr;
    }

    bool _showsText = false;

private:
    const image::Image *pictureNow() const {
        const State now = state();
        const std::shared_ptr<const image::Image> &picture = _pictures[now];
        return picture ? picture.get() : _pictures[kNormal].get();
    }

    void load() {
        constexpr std::string_view kEnds[] = {"", "_d", "_h", "_i"};
        Resources &resources = interface().resources();
        for (const State state : {kNormal, kLit, kPressed, kOff}) {
            const std::string name = _name + std::string(kEnds[state]);
            _pictures[state] = _name.empty() ? nullptr : resources.picture(name);
            if (state == kNormal && !_pictures[state] && !_name.empty())
                _pictures[state] = resources.picture(_name + "_n");
            if (!_pictures[state] && !_name.empty())
                machine().log(Machine::Tone::kWarning, "Could not locate texture: " + name);
        }
    }

    std::string _name;
    std::shared_ptr<const image::Image> _pictures[4];
};

/** GuiBitmapButtonTextCtrl: the same with its text over it, and drawn plain without a picture. */
class PictureTextButton : public PictureButton {
public:
    PictureTextButton(Name className, const Fields &fields, Interface &interface)
        : PictureButton(className, fields, interface) {
        _showsText = true;
    }
    static void describe(Fields &fields) { (void)fields; }
};

} // namespace

void addButtons(Interface &interface) {
    interface.addClass<Button>("GuiButtonCtrl", "GuiControl");
    interface.addClass<CheckBox>("GuiCheckBoxCtrl", "GuiButtonCtrl");
    interface.addClass<PictureButton>("GuiBitmapButtonCtrl", "GuiButtonCtrl");
    interface.addClass<PictureTextButton>("GuiBitmapButtonTextCtrl", "GuiBitmapButtonCtrl");
    interface.addMethod<Button>("GuiButtonCtrl", "performClick", 0, 0, [](Button &b, const Arguments &) -> Answer {
        b.click();
        return {};
    });
    interface.addMethod<Button>("GuiButtonCtrl", "setText", 1, 1, [](Button &b, const Arguments &a) -> Answer {
        b.setText(a[0]);
        return {};
    });
    interface.addMethod<Button>("GuiButtonCtrl", "getText", 0, 0,
                                [](Button &b, const Arguments &) -> Answer { return b.text(); });
    interface.addMethod<PictureButton>("GuiBitmapButtonCtrl", "setBitmap", 1, 1,
                                       [&interface](PictureButton &b, const Arguments &a) -> Answer {
                                           b.setPicture(interface.machine().expandPath(a[0]));
                                           return {};
                                       });
}

} // namespace reluva::tgb
