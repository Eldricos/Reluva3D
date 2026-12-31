// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/scene/scene_object.h"

#include "engines/tgb/scene/image_map.h"
#include "engines/tgb/scene/scene.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <sstream>

namespace reluva::tgb {

namespace {

constexpr int kLayers = 32;
// As small as one gets, by what a size of 0 becomes.
constexpr float kLeastSize = 0.0002f;

std::vector<float> numbersIn(const std::string &text) {
    std::vector<float> numbers;
    std::istringstream words(text);
    for (std::string word; words >> word;)
        numbers.push_back(textNumber(word));
    return numbers;
}

// The numbers a function is given, in one argument or in one each.
std::vector<float> numbersIn(const Arguments &arguments) {
    std::string all;
    for (const std::string &argument : arguments)
        all += argument + " ";
    return numbersIn(all);
}

void warn(const Machine &machine, const std::string &text) {
    machine.log(Machine::Tone::kWarning, text);
}

template<typename T>
Fields::Field spotField(Spot (*read)(const T &), void (*write)(T &, Spot)) {
    constexpr int kDigits = 3;
    return {[read](const Object &object, std::string_view) {
                return spotText(read(static_cast<const T &>(object)), kDigits);
            },
            [read, write](Object &object, std::string_view, const std::string &value) {
                T &as = static_cast<T &>(object);
                write(as, textSpot(value, read(as)));
            }};
}

template<typename T>
Fields::Field numberField(float (*read)(const T &), void (*write)(T &, float)) {
    return {[read](const Object &object, std::string_view) { return numberText(read(static_cast<const T &>(object))); },
            [write](Object &object, std::string_view, const std::string &value) {
                write(static_cast<T &>(object), textNumber(value));
            }};
}

std::array<float, 4> blendOf(const std::vector<float> &numbers, std::array<float, 4> otherwise) {
    otherwise[3] = 1;
    std::copy_n(numbers.begin(), std::min(numbers.size(), otherwise.size()), otherwise.begin());
    return otherwise;
}

} // namespace

Spot textSpot(std::string_view text, Spot otherwise) {
    const std::vector<float> numbers = numbersIn(std::string(text));
    if (!numbers.empty())
        otherwise.x = numbers[0];
    if (numbers.size() > 1)
        otherwise.y = numbers[1];
    return otherwise;
}

std::string spotText(Spot spot, int digits) {
    return fixedText(spot.x, digits) + " " + fixedText(spot.y, digits);
}

void SceneObject::describe(Fields &fields) {
    using Self = SceneObject;
    fields.add("visible", &Self::_isVisible);
    fields.add("enabled", &Self::_isEnabled);
    fields.add("useMouseEvents", &Self::_usesMouse);
    fields.add("position", spotField<Self>([](const Self &o) { return o._placement.middle; },
                                           [](Self &o, Spot to) { o.moveTo(to); }));
    fields.add("size", spotField<Self>([](const Self &o) { return o._placement.size; },
                                       [](Self &o, Spot size) { o.setSize(size); }));
    fields.add("rotation", numberField<Self>([](const Self &o) { return o._placement.degrees; },
                                             [](Self &o, float degrees) { o.turn(degrees); }));
    fields.add("layer",
               {[](const Object &o, std::string_view) { return integerText(static_cast<const Self &>(o)._layer); },
                [](Object &o, std::string_view, const std::string &value) {
                    static_cast<Self &>(o).setLayer(textInteger(value));
                }});
    const auto addFlip = [&fields](const char *name, bool Placement::*side) {
        fields.add(name, {[side](const Object &o, std::string_view) {
                              return std::string(static_cast<const Self &>(o)._placement.*side ? "1" : "0");
                          },
                          [side](Object &o, std::string_view, const std::string &value) {
                              static_cast<Self &>(o)._placement.*side = textTruth(value);
                          }});
    };
    addFlip("flipX", &Placement::flipX);
    addFlip("flipY", &Placement::flipY);
    fields.add("scenegraph", {[](const Object &o, std::string_view) {
                                  const Scene *const scene = static_cast<const Self &>(o)._scene;
                                  return integerText(scene ? scene->id() : 0);
                              },
                              [](Object &, std::string_view, const std::string &) {}});
    fields.add("blendColor", {[](const Object &o, std::string_view) {
                                  std::string text;
                                  for (const float part : static_cast<const Self &>(o)._blend)
                                      text += (text.empty() ? "" : " ") + numberText(part);
                                  return text;
                              },
                              [](Object &o, std::string_view, const std::string &value) {
                                  Self &as = static_cast<Self &>(o);
                                  as._blend = blendOf(numbersIn(value), as._blend);
                              }});
    fields.add("collisionPolyList", {[](const Object &o, std::string_view) {
                                         std::string text;
                                         for (const Spot corner : static_cast<const Self &>(o)._outline)
                                             text += (text.empty() ? "" : " ") + spotText(corner, 3);
                                         return text;
                                     },
                                     [](Object &o, std::string_view, const std::string &value) {
                                         const std::vector<float> numbers = numbersIn(value);
                                         std::vector<Spot> outline;
                                         for (size_t n = 0; n + 1 < numbers.size(); n += 2)
                                             outline.push_back({numbers[n], numbers[n + 1]});
                                         static_cast<Self &>(o)._outline = std::move(outline);
                                     }});
}

void SceneObject::setSize(Spot size) {
    _placement.size = {std::max(size.x, kLeastSize), std::max(size.y, kLeastSize)};
}

void SceneObject::turn(float degrees) {
    constexpr float kWhole = 360;
    const float turned = std::fmod(degrees, kWhole);
    _placement.degrees = turned < 0 ? turned + kWhole : turned;
}

void SceneObject::flip(bool x, bool y) {
    _placement.flipX = x;
    _placement.flipY = y;
}

std::array<Spot, 2> SceneObject::area() const {
    Spot least = _placement.toRoom({-1, -1});
    Spot most = least;
    for (const Spot own : {Spot{1, -1}, Spot{1, 1}, Spot{-1, 1}}) {
        const Spot corner = _placement.toRoom(own);
        least = {std::min(least.x, corner.x), std::min(least.y, corner.y)};
        most = {std::max(most.x, corner.x), std::max(most.y, corner.y)};
    }
    return {least, most};
}

void SceneObject::setLayer(int layer) {
    if (layer < 0 || layer >= kLayers)
        warn(machine(), "t2dSceneObject::setLayer() - Invalid Layer '" + integerText(layer) + "' (0-31).");
    else
        _layer = layer;
}

bool SceneObject::isUnder(Spot place) const {
    if (!_isVisible || !_isEnabled || !_usesMouse || _outline.size() < 3)
        return false;
    // Inside is where an odd number of its lines are to the right. So its top
    // line is in it and its bottom one isn't, as in the original.
    bool isInside = false;
    Spot from = _placement.toRoom(_outline.back());
    for (const Spot corner : _outline) {
        const Spot to = _placement.toRoom(corner);
        if ((from.y > place.y) != (to.y > place.y)) {
            const float across = from.x + (to.x - from.x) * (place.y - from.y) / (to.y - from.y);
            isInside = isInside != (place.x < across);
        }
        from = to;
    }
    return isInside;
}

void SceneObject::mount(const SceneObject &on) {
    _mountedOn = on.id();
    moveTo(on._placement.middle);
}

uint32_t SceneObject::mountedOn() const {
    return machine().objects().find(_mountedOn) ? _mountedOn : 0;
}

void SceneObject::advance(float seconds) {
    (void)seconds;
    if (!_mountedOn)
        return;
    if (const auto *const on = dynamic_cast<const SceneObject *>(machine().objects().find(_mountedOn)))
        moveTo(on->_placement.middle);
    else
        dismount();
}

void SceneObject::onRemove(Machine &machine) {
    FieldObject::onRemove(machine);
    _scene = nullptr;
}

Colour SceneObject::tint() const {
    const auto part = [this](size_t n) { return uint8_t(std::clamp(_blend[n], 0.0f, 1.0f) * 255 + 0.5f); };
    return {part(0), part(1), part(2), part(3)};
}

void StaticSprite::describe(Fields &fields) {
    SceneObject::describe(fields);
    fields.add("imageMap",
               {[](const Object &o, std::string_view) { return static_cast<const StaticSprite &>(o)._imageMapGiven; },
                [](Object &o, std::string_view, const std::string &value) {
                    static_cast<StaticSprite &>(o).setImageMap(value);
                }});
    fields.add("frame", {[](const Object &o, std::string_view) {
                             return integerText(static_cast<const StaticSprite &>(o)._frame);
                         },
                         [](Object &o, std::string_view, const std::string &value) {
                             static_cast<StaticSprite &>(o).setFrame(textInteger(value));
                         }});
}

void StaticSprite::setImageMap(const std::string &name) {
    const ImageMap *const map = findImageMap(machine(), name);
    if (!map) {
        warn(machine(), "t2dStaticSprite::setImageMap() - t2dImageMapDatablock Datablock is invalid! (" + name + ")");
        return;
    }
    _imageMap = map->id();
    _imageMapGiven = name;
    _frame = 0;
}

std::string StaticSprite::imageMap() const {
    const ImageMap *const map = shown();
    return map && map->name() ? *map->name() : std::string();
}

const ImageMap *StaticSprite::shown() const {
    return dynamic_cast<const ImageMap *>(machine().objects().find(_imageMap));
}

void StaticSprite::setFrame(int frame) {
    const ImageMap *const map = shown();
    // Every picture has the first, without having to be read for it.
    if (map && (!frame || (frame > 0 && uint32_t(frame) < map->frameCount(machine(), interface().resources()))))
        _frame = frame;
    else if (map)
        warn(machine(), "t2dStaticSprite::setFrame() - Invalid Frame #" + integerText(frame) +
                            " for t2dImageMapDatablock Datablock! (" + integerText(id()) + ")");
    else
        warn(machine(),
             "t2dStaticSprite::setFrame() - Cannot set Frame without existing t2dImageMapDatablock Datablock!");
}

void StaticSprite::draw(const SceneView &view) const {
    const ImageMap *const map = shown();
    if (!map)
        return;
    const ImageMap::Frame frame = map->frame(machine(), view.resources, uint32_t(_frame));
    if (frame.picture)
        view.painter.quad(*frame.picture, frame.part, view.camera.toScreen(view.window, placement()), tint());
}

namespace {

void addPlaceMethods(Interface &interface) {
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(SceneObject &, const Arguments &)> &run) {
        interface.addMethod<SceneObject>("t2dSceneObject", name, least, most, run);
    };
    Machine &machine = interface.machine();
    constexpr int kDigits = 6;
    add("getPosition", 0, 0,
        [](SceneObject &o, const Arguments &) -> Answer { return spotText(o.placement().middle, kDigits); });
    add("getPositionX", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.placement().middle.x; });
    add("getPositionY", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.placement().middle.y; });
    add("setPosition", 1, 2, [&machine](SceneObject &o, const Arguments &a) -> Answer {
        const std::vector<float> numbers = numbersIn(a);
        if (numbers.size() < 2)
            warn(machine, "t2dSceneObject::setPosition() - Invalid number of parameters!");
        else
            o.moveTo({numbers[0], numbers[1]});
        return {};
    });
    add("setPositionX", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.moveTo({textNumber(a[0]), o.placement().middle.y});
        return {};
    });
    add("setPositionY", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.moveTo({o.placement().middle.x, textNumber(a[0])});
        return {};
    });
    add("getSize", 0, 0,
        [](SceneObject &o, const Arguments &) -> Answer { return spotText(o.placement().size, kDigits); });
    // One number is for both ways.
    add("setSize", 1, 2, [](SceneObject &o, const Arguments &a) -> Answer {
        const std::vector<float> numbers = numbersIn(a);
        if (!numbers.empty())
            o.setSize({numbers[0], numbers.size() > 1 ? numbers[1] : numbers[0]});
        return {};
    });
    for (const char *const name : {"X", "Width"}) {
        const std::string rest = name[1] ? name : std::string("Size") + name;
        add("get" + rest, 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.placement().size.x; });
        add("set" + rest, 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
            o.setSize({textNumber(a[0]), o.placement().size.y});
            return {};
        });
    }
    for (const char *const name : {"Y", "Height"}) {
        const std::string rest = name[1] ? name : std::string("Size") + name;
        add("get" + rest, 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.placement().size.y; });
        add("set" + rest, 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
            o.setSize({o.placement().size.x, textNumber(a[0])});
            return {};
        });
    }
    add("getArea", 0, 0, [](SceneObject &o, const Arguments &) -> Answer {
        const std::array<Spot, 2> area = o.area();
        return spotText(area[0], kDigits) + " " + spotText(area[1], kDigits);
    });
    add("getRotation", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.placement().degrees; });
    add("setRotation", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.turn(textNumber(a[0]));
        return {};
    });
    // Nothing in the game turns by itself, and it only ever stops things.
    add("setAngularVelocity", 1, 1, [](SceneObject &, const Arguments &) -> Answer { return {}; });
    add("getFlip", 0, 0, [](SceneObject &o, const Arguments &) -> Answer {
        return std::string(o.placement().flipX ? "1" : "0") + (o.placement().flipY ? " 1" : " 0");
    });
    add("setFlip", 2, 2, [](SceneObject &o, const Arguments &a) -> Answer {
        o.flip(textTruth(a[0]), textTruth(a[1]));
        return {};
    });
    add("setFlipX", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.flip(textTruth(a[0]), o.placement().flipY);
        return {};
    });
    add("setFlipY", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.flip(o.placement().flipX, textTruth(a[0]));
        return {};
    });
}

void addLookMethods(Interface &interface) {
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(SceneObject &, const Arguments &)> &run) {
        interface.addMethod<SceneObject>("t2dSceneObject", name, least, most, run);
    };
    Machine &machine = interface.machine();
    add("getVisible", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.isVisible(); });
    add("setVisible", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.setVisible(textTruth(a[0]));
        return {};
    });
    add("getEnabled", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.isEnabled(); });
    add("setEnabled", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.setEnabled(textTruth(a[0]));
        return {};
    });
    add("getLayer", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.layer(); });
    add("setLayer", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.setLayer(textInteger(a[0]));
        return {};
    });
    add("getUseMouseEvents", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.usesMouse(); });
    add("setUseMouseEvents", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        o.setUsesMouse(textTruth(a[0]));
        return {};
    });
    add("getBlendAlpha", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.blend()[3]; });
    add("setBlendAlpha", 1, 1, [](SceneObject &o, const Arguments &a) -> Answer {
        std::array<float, 4> blend = o.blend();
        blend[3] = textNumber(a[0]);
        o.setBlend(blend);
        return {};
    });
    add("getBlendColor", 0, 0, [](SceneObject &o, const Arguments &) -> Answer {
        const std::array<float, 4> &blend = o.blend();
        return spotText({blend[0], blend[1]}, 6) + " " + spotText({blend[2], blend[3]}, 6);
    });
    add("setBlendColor", 1, 4, [](SceneObject &o, const Arguments &a) -> Answer {
        o.setBlend(blendOf(numbersIn(a), o.blend()));
        return {};
    });
    add("getSceneGraph", 0, 0,
        [](SceneObject &o, const Arguments &) -> Answer { return o.scene() ? int32_t(o.scene()->id()) : 0; });
    // Where on the other, and how it follows it, aren't looked at: the game
    // asks for its middle, at once.
    add("mount", 1, 8, [&machine](SceneObject &o, const Arguments &a) -> Answer {
        const auto *const on = dynamic_cast<const SceneObject *>(machine.objects().find(a[0]));
        if (on && on != &o)
            o.mount(*on);
        return on && on != &o;
    });
    add("dismount", 0, 0, [](SceneObject &o, const Arguments &) -> Answer {
        o.dismount();
        return {};
    });
    add("getIsMounted", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return o.mountedOn() != 0; });
    add("getMountedParent", 0, 0, [](SceneObject &o, const Arguments &) -> Answer { return int32_t(o.mountedOn()); });
}

} // namespace

void addSceneObjects(Interface &interface) {
    interface.addClass<SceneObject>("t2dSceneObject", "SimObject");
    // Only ever a scene's own, that is there and shows nothing.
    interface.addClass<SceneObject>("t2dTileMap", "t2dSceneObject");
    interface.addClass<StaticSprite>("t2dStaticSprite", "t2dSceneObject");
    addPlaceMethods(interface);
    addLookMethods(interface);
    const auto add = [&](std::string_view name, size_t arguments,
                         const std::function<Answer(StaticSprite &, const Arguments &)> &run) {
        interface.addMethod<StaticSprite>("t2dStaticSprite", name, arguments, arguments, run);
    };
    add("getImageMap", 0, [](StaticSprite &o, const Arguments &) -> Answer { return o.imageMap(); });
    add("setImageMap", 1, [](StaticSprite &o, const Arguments &a) -> Answer {
        o.setImageMap(a[0]);
        return {};
    });
    add("getFrame", 0, [](StaticSprite &o, const Arguments &) -> Answer { return o.frame(); });
    add("setFrame", 1, [](StaticSprite &o, const Arguments &a) -> Answer {
        o.setFrame(textInteger(a[0]));
        return {};
    });
}

} // namespace reluva::tgb
