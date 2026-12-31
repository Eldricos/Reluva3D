// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/scroll.h"

#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/interface/interface.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace reluva::tgb {

namespace {

/** GuiScrollCtrl: shows a part of what's in it, which its bars move over the rest. */
class ScrollControl : public Control {
public:
    ScrollControl(Name className, const Fields &fields, Interface &interface) : Control(className, fields, interface) {
        setExtent({200, 200});
    }

    static void describe(Fields &fields) {
        const std::vector<std::string> ways = {"alwaysOn", "alwaysOff", "dynamic"};
        fields.add("willFirstRespond", &ScrollControl::_takesFocus);
        fields.add("hScrollBar", &ScrollControl::_acrossWay, ways);
        fields.add("vScrollBar", &ScrollControl::_downWay, ways);
        fields.add("constantThumbHeight", &ScrollControl::_hasSameThumb);
        fields.add("childMargin", &ScrollControl::_margin);
    }

    /** The part of it that shows what's in it, from its top left. */
    Rect view() const {
        const Sizes sizes = measure();
        const int edge = border();
        return {edge + _margin.x, edge + _margin.y, extent().x - edge - _margin.x - (_hasDown ? sizes.bar : 0),
                extent().y - edge - _margin.y - (_hasAcross ? sizes.bar : 0)};
    }

    void resize(Point position, Point extent) override {
        Control::resize(position, extent);
        update();
    }

    void scrollTo(Point place) {
        const Rect area = view();
        const Point inside = contents();
        _place.x = std::clamp(place.x, 0, std::max(inside.x - area.width(), 0));
        _place.y = std::clamp(place.y, 0, std::max(inside.y - area.height(), 0));
        if (Control *const shown = child(0)) {
            _isPlacing = true;
            shown->resize({area.left - _place.x, area.top - _place.y}, shown->extent());
            _isPlacing = false;
        }
    }

    void draw(Painter &painter, Point at) override {
        const Profile *const looks = profile();
        if (!looks)
            return;
        const Rect area(at.x, at.y, at.x + extent().x, at.y + extent().y);
        drawBack(painter, area);
        if (_hasDown)
            drawBar(painter, at, false);
        if (_hasAcross)
            drawBar(painter, at, true);
        const std::vector<Rect> &parts = looks->themeParts();
        if (_hasDown && _hasAcross && parts.size() > kCorner) {
            const int right = area.right - border();
            const int bottom = area.bottom - border() - 1;
            painter.picture(*looks->theme(), parts[kCorner],
                            Rect(right - parts[kCorner].width(), bottom - parts[kCorner].height(), right, bottom));
        }
        const Rect before = painter.clip();
        Rect inside = view();
        inside.translate(at.x, at.y);
        inside.clip(before);
        painter.setClip(inside);
        if (!inside.isEmpty())
            drawChildren(painter, at);
        painter.setClip(before);
    }

    Control *controlAt(Point point) override { return view().contains(point) ? Control::controlAt(point) : this; }

    void mouseDown(const MouseInput &mouse) override {
        const Point at(mouse.at.x - onCanvas().x, mouse.at.y - onCanvas().y);
        for (const bool isAcross : {false, true}) {
            if (!(isAcross ? _hasAcross : _hasDown))
                continue;
            const Bar bar = measureBar(isAcross);
            const int along = isAcross ? at.x : at.y;
            const int over = isAcross ? at.y : at.x;
            if (over < bar.side || along < bar.start || along >= bar.end || !bar.canMove)
                continue;
            interface().canvas()->capture(*this);
            if (along < bar.trackStart)
                move(isAcross, -kStep);
            else if (along >= bar.trackEnd)
                move(isAcross, kStep);
            else if (along < bar.thumb)
                move(isAcross, -bar.shown);
            else if (along >= bar.thumb + bar.thumbLength)
                move(isAcross, bar.shown);
            else
                _held = {true, isAcross, along - bar.thumb};
            return;
        }
    }
    void mouseDragged(const MouseInput &mouse) override {
        if (!_held.isHeld)
            return;
        const Bar bar = measureBar(_held.isAcross);
        const int along = _held.isAcross ? mouse.at.x - onCanvas().x : mouse.at.y - onCanvas().y;
        const int room = bar.trackEnd - bar.trackStart - bar.thumbLength;
        if (room <= 0)
            return;
        const int place = (along - _held.offset - bar.trackStart) * (bar.length - bar.shown) / room;
        scrollTo(_held.isAcross ? Point(place, _place.y) : Point(_place.x, place));
    }
    void mouseUp(const MouseInput &) override {
        _held.isHeld = false;
        interface().canvas()->release();
    }
    bool mouseWheel(const MouseInput &mouse, int steps) override {
        if (!_hasDown)
            return Control::mouseWheel(mouse, steps);
        move(false, -steps * kStep);
        return true;
    }

protected:
    void onWake() override { update(); }
    void childResized(Control &) override {
        if (!_isPlacing)
            update();
    }

private:
    enum Way { kAlways, kNever, kIfNeeded };
    // Where its parts are among its theme's: three states of each.
    static constexpr size_t kUpArrow = 0;
    static constexpr size_t kDownArrow = 3;
    static constexpr size_t kDownThumb = 6;
    static constexpr size_t kDownTrack = 15;
    static constexpr size_t kLeftArrow = 18;
    static constexpr size_t kRightArrow = 21;
    static constexpr size_t kAcrossThumb = 24;
    static constexpr size_t kAcrossTrack = 33;
    static constexpr size_t kCorner = 36;
    static constexpr size_t kStates = 3;
    static constexpr size_t kOff = 2;

    static constexpr int kStep = 16; // an arrow's, or a step's of the wheel

    struct Sizes {
        int bar = 0;   // across it
        int arrow = 0; // along it
        int end = 0;   // an end of its thumb
    };
    struct Held {
        bool isHeld = false;
        bool isAcross = false;
        int offset = 0;
    };
    // A bar's places, along it but for `side`, from the control's top left.
    struct Bar {
        int side;
        int start;
        int trackStart;
        int thumb;
        int thumbLength;
        int trackEnd;
        int end;
        int length; // of all there is to show
        int shown;  // of it
        bool canMove;
    };

    int border() const {
        const Profile *const looks = profile();
        return looks ? looks->borderThickness : 0;
    }
    Sizes measure() const {
        const Profile *const looks = profile();
        if (!looks || looks->themeParts().size() <= kCorner - 1)
            return {};
        const std::vector<Rect> &parts = looks->themeParts();
        return {parts[kUpArrow].width(), parts[kUpArrow].height(), parts[kDownThumb].height()};
    }
    Point contents() const {
        const Control *const shown = child(0);
        return shown ? shown->extent() : Point();
    }

    void update() {
        const Point inside = contents();
        _hasAcross = _acrossWay == kAlways;
        _hasDown = _downWay == kAlways;
        // One bar takes room, for which the other may be needed.
        for (int times = 0; times < 2; times++) {
            const Rect area = view();
            _hasAcross |= _acrossWay == kIfNeeded && inside.x > area.width();
            _hasDown |= _downWay == kIfNeeded && inside.y > area.height();
        }
        // Where a script put what's in it is where it's scrolled to.
        const Rect area = view();
        const Control *const shown = child(0);
        scrollTo(shown ? Point(area.left - shown->position().x, area.top - shown->position().y) : Point());
    }

    void move(bool isAcross, int by) {
        scrollTo(isAcross ? Point(_place.x + by, _place.y) : Point(_place.x, _place.y + by));
    }

    Bar measureBar(bool isAcross) const {
        const Sizes sizes = measure();
        const Rect area = view();
        Bar bar{};
        bar.side = (isAcross ? extent().y - 1 : extent().x) - border() - sizes.bar;
        bar.start = border();
        bar.length = isAcross ? contents().x : contents().y;
        bar.shown = isAcross ? area.width() : area.height();
        // The one along the bottom is a pixel above it, and the other ends
        // on it; either is a pixel shorter while it can move.
        bar.end = isAcross ? extent().x - border() - (_hasDown ? sizes.bar : 0)
                           : extent().y - border() - (_hasAcross ? sizes.bar + 1 : 0);
        bar.end -= bar.length > bar.shown ? 1 : 0;
        bar.trackStart = bar.start + sizes.arrow;
        bar.trackEnd = bar.end - sizes.arrow;
        const int track = bar.trackEnd - bar.trackStart;
        bar.canMove = bar.length > bar.shown && track > 0;
        if (!bar.canMove)
            return bar;
        bar.thumbLength = _hasSameThumb ? 2 * sizes.end : std::max(bar.shown * (track + 1) / bar.length, 2 * sizes.end);
        const int place = isAcross ? _place.x : _place.y;
        bar.thumb = bar.trackStart + place * (track + 1 - bar.thumbLength) / (bar.length - bar.shown);
        return bar;
    }

    void drawBar(Painter &painter, Point at, bool isAcross) const {
        const Profile &looks = *profile();
        const std::shared_ptr<const image::Image> picture = looks.theme();
        const std::vector<Rect> &parts = looks.themeParts();
        if (!picture || parts.size() < kCorner)
            return;
        const Bar bar = measureBar(isAcross);
        const auto put = [&](size_t part, int start, int end) {
            if (end <= start)
                return;
            const Rect &from = parts[part];
            const int side = bar.side + (isAcross ? at.y : at.x);
            const Rect to = isAcross ? Rect(at.x + start, side, at.x + end, side + from.height())
                                     : Rect(side, at.y + start, side + from.width(), at.y + end);
            painter.picture(*picture, from, to);
        };
        const size_t state = bar.canMove ? 0 : kOff;
        const size_t track = isAcross ? kAcrossTrack : kDownTrack;
        const size_t thumb = isAcross ? kAcrossThumb : kDownThumb;
        put(track + state, bar.trackStart, bar.trackEnd);
        if (bar.canMove) {
            const int end = measure().end;
            const int foot = bar.thumb + bar.thumbLength;
            const size_t pressed = _held.isHeld && _held.isAcross == isAcross ? 1 : 0;
            put(thumb + pressed, bar.thumb, bar.thumb + end);
            put(thumb + kStates + pressed, bar.thumb + end, foot - end);
            put(thumb + 2 * kStates + pressed, foot - end, foot);
        }
        // Over the thumb, which goes a pixel under the last one.
        put((isAcross ? kLeftArrow : kUpArrow) + state, bar.start, bar.trackStart);
        put((isAcross ? kRightArrow : kDownArrow) + state, bar.trackEnd, bar.end);
    }

    bool _takesFocus = true;
    int _acrossWay = kAlways;
    int _downWay = kAlways;
    bool _hasSameThumb = false;
    Point _margin;
    Point _place; // how far it's scrolled
    bool _hasAcross = true;
    bool _hasDown = true;
    bool _isPlacing = false;
    Held _held;
};

/** GuiSliderCtrl: a number between two, by where its thumb is. */
class Slider : public Control {
public:
    using Control::Control;

    static void describe(Fields &fields) {
        fields.add("range", {[](const Object &object, std::string_view) {
                                 const auto &slider = static_cast<const Slider &>(object);
                                 return fixedText(double(slider._least), 3) + " " + fixedText(double(slider._most), 3);
                             },
                             [](Object &object, std::string_view, const std::string &value) {
                                 auto &slider = static_cast<Slider &>(object);
                                 slider._least = textNumber(value);
                                 const size_t space = value.find(' ');
                                 slider._most = space == std::string::npos ? 0 : textNumber(value.substr(space + 1));
                             }});
        fields.add("ticks", &Slider::_ticks);
        fields.add("value", &Slider::_value);
    }

    std::string value() const override { return numberText(double(_value)); }
    void setValue(const std::string &value) override { set(textNumber(value)); }

    void draw(Painter &painter, Point at) override {
        const Profile *const looks = profile();
        const std::shared_ptr<const image::Image> picture = looks ? looks->theme() : nullptr;
        if (!picture || looks->themeParts().size() < kParts)
            return;
        const std::vector<Rect> &parts = looks->themeParts();
        const auto put = [&](size_t part, int left, int right, int top) {
            painter.picture(*picture, parts[part], Rect(left, top, right, top + parts[part].height()));
        };
        const int right = at.x + extent().x;
        const int top = at.y + extent().y / 4;
        put(0, at.x, at.x + parts[0].width(), top);
        put(1, at.x + parts[0].width(), right - parts[2].width(), top);
        put(2, right - parts[2].width(), right, top);
        const float share = _most == _least ? 0.0F : (_value - _least) / (_most - _least);
        const int left = at.x + 1 + int(share * float(extent().x - kThumbRoom));
        put(kThumb + (_isOver ? 1 : 0), left, left + parts[kThumb].width(), at.y);
    }

    void mouseEntered() override { _isOver = true; }
    void mouseLeft() override { _isOver = false; }
    void mouseDown(const MouseInput &mouse) override {
        if (!isActive())
            return;
        interface().canvas()->capture(*this);
        _isHeld = true;
        setByMouse(mouse);
    }
    void mouseDragged(const MouseInput &mouse) override {
        if (_isHeld)
            setByMouse(mouse);
    }
    void mouseUp(const MouseInput &) override {
        if (!_isHeld)
            return;
        _isHeld = false;
        interface().canvas()->release();
        runCommand();
    }

private:
    static constexpr size_t kThumb = 3; // after the line's left end, middle and right end
    static constexpr size_t kParts = 5;
    static constexpr int kThumbRoom = 9; // that the thumb's left side can't go to
    static constexpr int kEnd = 5;       // from each end to where the mouse finds the least and the most

    void set(float value) {
        _value = std::clamp(value, std::min(_least, _most), std::max(_least, _most));
        tellVariable(this->value());
    }
    void setByMouse(const MouseInput &mouse) {
        const int room = extent().x - 2 * kEnd;
        if (room <= 0)
            return;
        const float share = float(mouse.at.x - onCanvas().x - kEnd) / float(room);
        set(_least + std::clamp(share, 0.0F, 1.0F) * (_most - _least));
        runAltCommand();
    }

    float _least = 0;
    float _most = 1;
    int _ticks = 10;
    float _value = 0.5F;
    bool _isOver = false;
    bool _isHeld = false;
};

} // namespace

bool isScroll(const Control &control) {
    return dynamic_cast<const ScrollControl *>(&control) != nullptr;
}

int scrollRoom(const Control &control) {
    const auto *const scroll = dynamic_cast<const ScrollControl *>(&control);
    return scroll ? scroll->view().width() : 0;
}

void addScrolling(Interface &interface) {
    interface.addClass<ScrollControl>("GuiScrollCtrl", "GuiControl");
    interface.addClass<Slider>("GuiSliderCtrl", "GuiControl");
    interface.addMethod<ScrollControl>("GuiScrollCtrl", "scrollToTop", 0, 0,
                                       [](ScrollControl &c, const Arguments &) -> Answer {
                                           c.scrollTo({0, 0});
                                           return {};
                                       });
    interface.addMethod<ScrollControl>("GuiScrollCtrl", "scrollToBottom", 0, 0,
                                       [](ScrollControl &c, const Arguments &) -> Answer {
                                           c.scrollTo({0, INT32_MAX});
                                           return {};
                                       });
}

} // namespace reluva::tgb
