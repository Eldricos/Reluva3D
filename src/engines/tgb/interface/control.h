// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/fields.h"
#include "engines/tgb/interface/painter.h"
#include "engines/tgb/interface/profile.h"
#include "graphics/draw.h"

#include <cstdint>
#include <string>

namespace reluva::tgb {

class Interface;

/** The mouse, as a control is told of it. */
struct MouseInput {
    Point at; ///< On the canvas.
    int clicks = 0;
    uint16_t modifiers = 0; ///< keymod bits.
};

/** A key pressed, or a character typed. */
struct KeyInput {
    uint32_t key = 0;       ///< 0 for a character.
    uint16_t modifiers = 0; ///< keymod bits.
    char character = 0;     ///< In Windows' code page; 0 for a key.
};

/** GuiControl: a rectangle of the screen, and the controls in it. */
class Control : public FieldObject<SetObject> {
public:
    Control(Name className, const Fields &fields, Interface &interface);
    static void describe(Fields &fields);

    void setField(Machine &machine, Name name, std::string_view index, const std::string &value) override;
    void onAdd(Machine &machine) override;
    void onRemove(Machine &machine) override;

    /** Its profile, or the default one; null while there's neither. */
    const Profile *profile() const;
    Control *parent() const;
    /** Its member of a number, if that's a control. */
    Control *child(size_t index) const;

    /** Where it is in its parent, and its size. */
    ///@{
    Point position() const { return _position; }
    Point extent() const { return _extent; }
    ///@}
    /** Changes them, with those of the controls in it that go by its size. */
    virtual void resize(Point position, Point extent);
    /** Where its top left is on the canvas. */
    Point onCanvas() const;

    bool isVisible() const { return _isVisible; }
    virtual void setVisible(bool isVisible);
    bool isActive() const { return _isActive; }
    virtual void setActive(bool isActive);

    /** On the canvas, or in a control that is. The controls in it are told first. */
    ///@{
    bool isAwake() const { return _isAwake; }
    void wake();
    void sleep();
    ///@}

    /** Draws it and the controls in it, its top left at a place on the canvas. */
    virtual void draw(Painter &painter, Point at);
    /** The control that the mouse is on, at a point from its top left: one in it, or itself. Null for none. */
    virtual Control *controlAt(Point point);

    // What the player does.
    virtual void mouseDown(const MouseInput &mouse) { (void)mouse; }
    virtual void mouseUp(const MouseInput &mouse) { (void)mouse; }
    /** The mouse moved with its button down: on it, or wherever it is if it has the mouse. */
    virtual void mouseDragged(const MouseInput &mouse) { (void)mouse; }
    virtual void mouseMoved(const MouseInput &mouse) { (void)mouse; }
    virtual void mouseEntered() {}
    virtual void mouseLeft() {}
    /** False to offer it to the control that this one's in. */
    ///@{
    virtual bool mouseWheel(const MouseInput &mouse, int steps);
    virtual bool keyDown(const KeyInput &key);
    ///@}
    /** Whether it would take the keys. */
    virtual bool takesKeys() const;
    virtual void gotKeys() {}
    virtual void lostKeys() {} ///< To another control.
    /** What its `Accelerator` key does. */
    virtual void accelerated() {}

    /** Its value, as the scripts have it. */
    ///@{
    virtual std::string value() const;
    virtual void setValue(const std::string &value);
    ///@}

    /** Runs its `Command`. */
    void runCommand() { run(_command); }
    void runAltCommand() { run(_altCommand); }
    void run(const std::string &command);
    const std::string &accelerator() const { return _accelerator; }

    /** Its layer among the canvas's dialogs. */
    int layer = 0;
    /** What in it last had the keys, by its number, if it's right on the canvas. */
    uint32_t lastFocus = 0;

protected:
    bool leavesFirst() const override { return true; }
    void onMemberAdded(Object &object) override;
    void onMemberRemoved(Object &object) override;

    /** Once it's awake, and as it goes to sleep, before the scripts are told. */
    ///@{
    virtual void onWake() {}
    virtual void onSleep() {}
    ///@}
    /** One of the controls in it has a new place or size, or is new. */
    virtual void childResized(Control &child) { (void)child; }

    /** Draws what's behind it, by its profile: its colour, if it's opaque, and its border. */
    void drawBack(Painter &painter, const Rect &area) const;
    void drawChildren(Painter &painter, Point at);
    /** Draws a line of text in an area, by its profile's side, and in the middle down. */
    void drawText(Painter &painter, const Rect &area, const std::string &text, Colour colour) const;
    /** Tells the variable that its `Variable` names of its value. */
    void tellVariable(const std::string &value);
    Interface &interface() const { return _interface; }
    void setExtent(Point extent) { _extent = extent; }

private:
    void resizeWithParent(Point before, Point after);

    Interface &_interface;
    Name _class = nullptr;
    Name _superClass = nullptr;
    Point _position;
    Point _extent{64, 64};
    Point _leastExtent{8, 2};
    int _across = 0; // of the ways that `HorizSizing` has
    int _down = 0;   // and `VertSizing`
    bool _isVisible = true;
    bool _isActive = true;
    bool _isAwake = false;
    uint32_t _profile = 0;
    std::string _command;
    std::string _altCommand;
    std::string _accelerator;
    std::string _variable;
    std::string _tooltip;
    std::string _tooltipProfile;
    std::string _languageTable;
    int _hoverTime = 1000;
    bool _canSave = true;
    bool _canSaveOwnFields = false;
};

/** Draws a profile's border: a line, or one of its theme's. */
void drawBorder(Painter &painter, const Profile &profile, const Rect &area);
/** Draws a border that is one of a picture's sets of nine parts: corners, sides and middle. */
void drawNineParts(Painter &painter, const Profile &profile, const Rect &area, size_t set);

} // namespace reluva::tgb
