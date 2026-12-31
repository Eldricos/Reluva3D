// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/events.h"
#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/interface/control.h"
#include "engines/tgb/interface/interface.h"

#include <algorithm>
#include <memory>
#include <string>

// The controls that show a picture.

namespace reluva::tgb {

namespace {

/** GuiBitmapCtrl: a picture made to fill the control, or over and over if it wraps. */
class PictureControl : public Control {
public:
    using Control::Control;

    static void describe(Fields &fields) {
        fields.add("bitmap", {[](const Object &object, std::string_view) {
                                  return static_cast<const PictureControl &>(object)._name;
                              },
                              [](Object &object, std::string_view, const std::string &value) {
                                  auto &control = static_cast<PictureControl &>(object);
                                  control.setPicture(control.machine().expandPath(value));
                              }});
        fields.add("wrap", &PictureControl::_isTiled);
    }

    void setPicture(const std::string &name) {
        _name = name;
        if (isAwake())
            load();
    }

    void draw(Painter &painter, Point at) override {
        drawPicture(painter, at, 255);
        drawChildren(painter, at);
    }

protected:
    void onWake() override {
        setActive(true); // as the buttons with pictures do
        load();
    }
    void onSleep() override { _picture = nullptr; }

    void drawPicture(Painter &painter, Point at, uint8_t opacity) {
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        if (_picture && _isTiled)
            painter.tiles(*_picture, area);
        else if (_picture)
            stretch(painter, *_picture, area, opacity);
        const Profile *const looks = profile();
        // Even one with a picture has its border drawn, on top of it.
        if (looks && _hasBorder)
            drawBorder(painter, *looks, area);
    }

    virtual void stretch(Painter &painter, const image::Image &picture, const Rect &area, uint8_t opacity) const {
        painter.picture(picture, area, opacity);
    }

    bool _isTiled = false;
    bool _hasBorder = true;

    void load() {
        _picture = interface().resources().picture(_name);
        if (!_picture && !_name.empty())
            machine().log(Machine::Tone::kWarning, "Could not locate texture: " + _name);
    }

    std::string _name;
    std::shared_ptr<const image::Image> _picture;
};

/** GuiChunkedBitmapCtrl: the same, for pictures too large for the graphics cards of its day. */
class LargePictureControl : public PictureControl {
public:
    LargePictureControl(Name className, const Fields &fields, Interface &interface)
        : PictureControl(className, fields, interface) {
        _hasBorder = false;
    }

    static void describe(Fields &fields) {
        PictureControl::describe(fields);
        fields.add("useVariable", &LargePictureControl::_usesVariable);
        fields.add("tile", &LargePictureControl::_isTiled);
    }

protected:
    void onWake() override { load(); }

    // In squares, each stretched by itself to where its edges come, rounded
    // down, so that it isn't quite what a whole one would be.
    void stretch(Painter &painter, const image::Image &picture, const Rect &area, uint8_t opacity) const override {
        constexpr int kSquare = 256;
        for (int top = 0; top < picture.h; top += kSquare)
            for (int left = 0; left < picture.w; left += kSquare) {
                const Rect part(left, top, std::min(left + kSquare, picture.w), std::min(top + kSquare, picture.h));
                const Rect to(area.left + part.left * area.width() / picture.w,
                              area.top + part.top * area.height() / picture.h,
                              area.left + part.right * area.width() / picture.w,
                              area.top + part.bottom * area.height() / picture.h);
                painter.picture(picture, part, to, opacity);
            }
    }

private:
    bool _usesVariable = false;
};

/**
 * GuiFadeinBitmapCtrl: a picture that comes out of black, stays and goes
 * back. Its field `done` is set once it's over, for a script to look at.
 */
class FadingPictureControl : public PictureControl {
public:
    using PictureControl::PictureControl;

    static void describe(Fields &fields) {
        fields.add("fadeinTime", &FadingPictureControl::_in);
        fields.add("waitTime", &FadingPictureControl::_wait);
        fields.add("fadeoutTime", &FadingPictureControl::_out);
        fields.add("done", &FadingPictureControl::_isDone);
    }

    void draw(Painter &painter, Point at) override {
        PictureControl::draw(painter, at);
        const int64_t passed = interface().time() - _start;
        const int64_t out = passed - _in - _wait;
        int64_t black = 0;
        if (passed < _in)
            black = 255 - passed * 255 / _in;
        else if (out >= 0)
            black = out < _out ? out * 255 / _out : 255;
        painter.fill(Rect(at.x, at.y, at.x + extent().x, at.y + extent().y), {0, 0, 0, uint8_t(black)});
        if (out >= _out)
            _isDone = true;
    }

    void mouseDown(const MouseInput &) override { machine().callMethod(*this, "click", {}); }
    bool keyDown(const KeyInput &) override {
        machine().callMethod(*this, "click", {});
        return true;
    }

protected:
    void onWake() override {
        PictureControl::onWake();
        _start = interface().time();
        _isDone = false; // some of the game's are saved as done
    }

private:
    int _in = 1000;
    int _wait = 2000;
    int _out = 1000;
    bool _isDone = false;
    uint32_t _start = 0;
};

} // namespace

void addPictures(Interface &interface) {
    interface.addClass<PictureControl>("GuiBitmapCtrl", "GuiControl");
    interface.addClass<LargePictureControl>("GuiChunkedBitmapCtrl", "GuiControl");
    interface.addClass<FadingPictureControl>("GuiFadeinBitmapCtrl", "GuiBitmapCtrl");
    for (const char *const name : {"GuiBitmapCtrl", "GuiChunkedBitmapCtrl"})
        interface.addMethod<PictureControl>(name, "setBitmap", 1, 1,
                                            [&interface](PictureControl &c, const Arguments &a) -> Answer {
                                                c.setPicture(interface.machine().expandPath(a[0]));
                                                return {};
                                            });
    interface.addMethod<Control>("GuiBitmapCtrl", "setValue", 2, 2,
                                 [](Control &, const Arguments &) -> Answer { return {}; });
}

} // namespace reluva::tgb
