// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/interface/fields.h"
#include "engines/tgb/interface/interface.h"
#include "engines/tgb/scene/placement.h"
#include "engines/tgb/script/object.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tgb {

class ImageMap;
class Scene;

/** Two numbers in a text, or `otherwise` for those it hasn't got. */
Spot textSpot(std::string_view text, Spot otherwise);
std::string spotText(Spot spot, int digits);

/** What a scene is drawn with. */
struct SceneView {
    Painter &painter;
    Resources &resources;
    const Camera &camera;
    Rect window; ///< On the screen.
};

/** t2dSceneObject: something in a scene, at a place and in one of its 32 layers. */
class SceneObject : public FieldObject<ScriptObject> {
public:
    SceneObject(Name className, const Fields &fields, Interface &interface)
        : FieldObject(className, fields), _interface(interface) {}
    static void describe(Fields &fields);

    /** The scene it's in; null for none. Only the scene sets it. */
    ///@{
    Scene *scene() const { return _scene; }
    void setScene(Scene *scene) { _scene = scene; }
    ///@}

    const Placement &placement() const { return _placement; }
    void moveTo(Spot middle) { _placement.middle = middle; }
    void setSize(Spot size);
    void turn(float degrees);
    void flip(bool x, bool y);
    /** The corners of the rectangle around it, turned as it is: the first and the last of its numbers. */
    std::array<Spot, 2> area() const;

    int layer() const { return _layer; }
    /** 0, in front, to 31; any other is refused, and logged. */
    void setLayer(int layer);
    bool isVisible() const { return _isVisible; }
    void setVisible(bool isVisible) { _isVisible = isVisible; }
    bool isEnabled() const { return _isEnabled; }
    void setEnabled(bool isEnabled) { _isEnabled = isEnabled; }
    bool usesMouse() const { return _usesMouse; }
    void setUsesMouse(bool uses) { _usesMouse = uses; }
    /** Red, green, blue and how much it covers, 1 for all, kept as set and held to 0-1 when drawn. */
    ///@{
    const std::array<float, 4> &blend() const { return _blend; }
    void setBlend(const std::array<float, 4> &blend) { _blend = blend; }
    ///@}

    /** Whether the mouse finds it at a place in the scene. */
    bool isUnder(Spot place) const;

    /** Goes to another object's middle, and keeps there as that moves, until it's gone. */
    void mount(const SceneObject &on);
    void dismount() { _mountedOn = 0; }
    /** 0 for none, or for one that's gone. */
    uint32_t mountedOn() const;

    /** Lets time pass, in seconds. */
    virtual void advance(float seconds);
    virtual void draw(const SceneView &view) const { (void)view; }

    void onRemove(Machine &machine) override;

protected:
    Interface &interface() const { return _interface; }
    /** Its blend, as a painter has it. */
    Colour tint() const;

private:
    Interface &_interface;
    Scene *_scene = nullptr;
    Placement _placement{{}, {10, 10}};
    std::vector<Spot> _outline{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    int _layer = 0;
    bool _isVisible = true;
    bool _isEnabled = true;
    bool _usesMouse = false;
    std::array<float, 4> _blend{1, 1, 1, 1};
    uint32_t _mountedOn = 0;
};

/** t2dStaticSprite: a picture. */
class StaticSprite : public SceneObject {
public:
    using SceneObject::SceneObject;
    static void describe(Fields &fields);

    /** By its name; an unknown one is logged, and leaves it as it was. */
    void setImageMap(const std::string &name);
    std::string imageMap() const; ///< The name it goes by now.
    /** One that its picture hasn't got is logged, and leaves it as it was. */
    void setFrame(int frame);
    int frame() const { return _frame; }

    void draw(const SceneView &view) const override;

private:
    /** What it shows; null if that's gone. */
    const ImageMap *shown() const;

    // Its number: the rooms of a day have pictures of the same names, and a
    // sprite keeps the one it was given.
    uint32_t _imageMap = 0;
    std::string _imageMapGiven;
    int _frame = 0;
};

/** Gives the scripts these classes. */
void addSceneObjects(Interface &interface);

} // namespace reluva::tgb
