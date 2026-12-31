// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/control.h"

#include <cstdint>
#include <memory>

namespace reluva::tgb {

/** The whole screen: what fills it, and the dialogs over that; and who the player's keys and mouse go to. */
class Canvas : public Control {
public:
    Canvas(Name className, const Fields &fields, Interface &interface) : Control(className, fields, interface) {}

    // What's shown.
    /** Puts away all there is, and shows a control as large as the screen. */
    void setContent(Control &control);
    /** What fills the screen; null for nothing. */
    Control *content() const { return child(0); }
    /** Shows a dialog over what's there, or moves it if it is: over those of its layer, and under those of higher ones. */
    void pushDialog(Control &control, int layer);
    void popDialog(Control &control);
    /** Puts away the dialogs of a layer. */
    void popLayer(int layer);

    void draw(Painter &painter, Point at) override;

    // The mouse pointer.
    void setPointer(const PointerObject &pointer) { _pointer = pointer.id(); }
    /** Null for none. */
    const PointerObject *pointer() const;
    void showPointer(bool isShown) { _isPointerShown = isShown; }
    bool isPointerShown() const { return _isPointerShown; }
    Point mouse() const { return _mouse.at; }
    /** The last that was told of it. */
    const MouseInput &lastMouse() const { return _mouse; }
    /** Where a script has put the mouse, until it's asked for. */
    void setMouse(Point at) { _mouse.at = at; }

    // What the player does. Places are on the canvas.
    void onMouseMoved(const MouseInput &mouse);
    void onMouseDown(const MouseInput &mouse);
    void onMouseUp(const MouseInput &mouse);
    void onMouseWheel(const MouseInput &mouse, int steps);
    /** False for one that nothing here took. */
    bool onKey(const KeyInput &key);
    /** The window is another program's now. */
    void onLeft();

    /** The control that the keys go to; null for none. */
    ///@{
    Control *focus() const { return find(_focus); }
    void setFocus(Control *control);
    ///@}
    /** The control that has the mouse until its button is let go. */
    ///@{
    void capture(Control &control) { _captured = control.id(); }
    void release() { _captured = 0; }
    ///@}
    bool isOver(const Control &control) const { return _over == control.id(); }
    /** Nothing is to go to a control, or to one in it. */
    void forget(const Control &control);

private:
    Control *find(uint32_t id) const;
    Control *controlUnder(Point point);
    void updateOver();
    void putAway(Control &control);
    bool moveFocus(bool isBack);
    bool accelerate(const KeyInput &key);

    uint32_t _pointer = 0;
    bool _isPointerShown = true;
    MouseInput _mouse;
    bool _isPressed = false;
    uint32_t _over = 0;
    uint32_t _captured = 0;
    uint32_t _focus = 0;
};

/** The first control that Tab stops at in one, itself included; null for none. */
Control *firstTabStop(Control &control);

/** Whether a control, which may be null, is another or somewhere in it. */
bool isWithin(const Control *control, const Control &outer);

} // namespace reluva::tgb
