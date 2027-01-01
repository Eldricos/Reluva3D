// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/models.h"

#include "engines/gamepp/commands/values.h"
#include "engines/gamepp/formats/script_libraries.h"

#include <algorithm>
#include <functional>
#include <limits>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kInstance = 0x21f;
constexpr uint32_t kObject = 0x220;
constexpr uint32_t kMotion = 0x222;
constexpr uint32_t kMaterial = 0x223;
constexpr uint32_t kModelFile = 0x30c;
constexpr uint32_t kAnimationFile = 0x311;
constexpr uint32_t kTextureFile = 0x31b;
constexpr uint32_t kShapes = 0x3ac;

// The events that draw a script's shapes, as the project numbers them.
enum : int32_t { kEventNewFrame = 12, kEventCorners = 13, kEventLines = 14 };
constexpr uint32_t kListNumber = 10; // of such an event's values

// So that one command can't ask for more than there could be.
constexpr uint32_t kMostParts = 1024;
constexpr uint32_t kMostCorners = 65536;

} // namespace

ModelCommands::ModelCommands(ScriptMachine &machine, Scene &scene) : _machine(machine), _scene(scene) {
    addObjects();
    addMotions();
    addInstances();
    addPlaces();
    addShapes();
    addMaterials();
}

std::string ModelCommands::pathOf(uint32_t resource) const {
    const ScriptResource *r = _machine.templates().resource(resource);
    return r ? r->path() : std::string();
}

void ModelCommands::addObjects() {
    const auto create = [this](uint32_t command, auto fill) {
        _machine.setCommand(kObject, command, [this, fill](ScriptCall &c) {
            Scene::Object o;
            fill(c, o);
            const uint32_t number = _scene.addObject(std::move(o));
            _drawings[number].by = c.frame.object->id;
            *c.at(0) = number;
        });
    };
    create(0x50000, [this](ScriptCall &c, Scene::Object &o) { o.model = _scene.modelOf(pathOf(c.bits(kPart))); });
    create(0x5000a, [](ScriptCall &, Scene::Object &) {});
    // Each part has corners and lines of its own; the materials may be fewer (0x62aa30).
    create(0x5000f, [](ScriptCall &c, Scene::Object &o) {
        const uint32_t parts = std::min(c.bits(kPart), kMostParts);
        const uint32_t materials = std::min(c.bits(2 * kPart), kMostParts);
        o.corners.resize(parts);
        o.lines.resize(parts);
        o.materials.resize(materials);
        for (uint32_t i = 0; i < parts; ++i)
            o.parts.push_back({i, i, i < materials ? i : 0});
    });
    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kObject, command, [this, fill](ScriptCall &c) {
            if (Scene::Object *o = _scene.object(c.bits(0)))
                fill(c, *o);
        });
    };
    change(0xa0000, [](ScriptCall &c, Scene::Object &o) { o.parts.resize(std::min(c.bits(kPart), kMostParts)); });
    change(0xc0000, [](ScriptCall &c, Scene::Object &o) { o.corners.resize(std::min(c.bits(kPart), kMostParts)); });
    change(0xd0000, [](ScriptCall &c, Scene::Object &o) { o.lines.resize(std::min(c.bits(kPart), kMostParts)); });
    change(0xe0000, [](ScriptCall &c, Scene::Object &o) { o.materials.resize(std::min(c.bits(kPart), kMostParts)); });
    const auto changePart = [&](uint32_t command, uint32_t Scene::Object::Part::*what) {
        change(command, [what](ScriptCall &c, Scene::Object &o) {
            if (const uint32_t part = c.bits(kPart); part < o.parts.size())
                o.parts[part].*what = c.bits(2 * kPart);
        });
    };
    changePart(0xc000a, &Scene::Object::Part::corners);
    changePart(0xd000a, &Scene::Object::Part::lines);
    changePart(0xe000a, &Scene::Object::Part::material);
    change(0xe0014, [](ScriptCall &c, Scene::Object &o) {
        const uint32_t which = c.bits(kPart);
        if (which < kMostParts && which >= o.materials.size())
            o.materials.resize(which + 1);
        if (which < o.materials.size())
            o.materials[which] = c.bits(2 * kPart);
    });
    const auto drawnBy = [this](uint32_t command, std::string Drawing::*event) {
        _machine.setCommand(kObject, command, [this, event](ScriptCall &c) {
            const std::vector<Script::Name> &names = c.frame.routine->owner->script().names;
            const uint32_t name = c.words.size() > kPart ? c.words[kPart] : 0;
            _drawings[c.bits(0)].*event = name < names.size() ? names[name].name : std::string();
        });
    };
    drawnBy(0x140000, &Drawing::newFrame);
    drawnBy(0x140005, &Drawing::corners);
    drawnBy(0x14000a, &Drawing::lines);
}

void ModelCommands::addMotions() {
    using Kind = Scene::Motion::Kind;
    _machine.setCommand(kMotion, 0x50000, [this](ScriptCall &c) {
        Scene::Motion m;
        m.of[0].animation = _scene.animationOf(pathOf(c.bits(kPart)));
        *c.at(0) = _scene.addMotion(m);
    });
    _machine.setCommand(kMotion, 0x5000a, [this](ScriptCall &c) { *c.at(0) = _scene.addMotion({}); });
    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kMotion, command, [this, fill](ScriptCall &c) {
            if (Scene::Motion *m = _scene.motion(c.bits(0)))
                fill(c, *m);
        });
    };
    change(0xa0000, [](ScriptCall &, Scene::Motion &m) { m.kind = Kind::kFirst; });
    change(0xa0005, [](ScriptCall &, Scene::Motion &m) { m.kind = Kind::kSecond; });
    change(0xa000a, [](ScriptCall &, Scene::Motion &m) { m.kind = Kind::kBlend; });
    // Each starts at the instance's own frame again.
    const auto fromFile = [&](uint32_t command, size_t to) {
        change(command, [this, to](ScriptCall &c, Scene::Motion &m) {
            m.of[to] = {.animation = _scene.animationOf(pathOf(c.bits(kPart)))};
        });
    };
    fromFile(0xf0005, 0);
    fromFile(0xf0037, 1);
    change(0xf0000, [](ScriptCall &, Scene::Motion &m) { m.of[0] = {}; });
    change(0xf0032, [](ScriptCall &, Scene::Motion &m) { m.of[1] = {}; });
    const auto fromOther = [&](uint32_t command, size_t to, size_t from) {
        change(command, [this, to, from](ScriptCall &c, Scene::Motion &m) {
            const Scene::Motion *other = _scene.motion(c.bits(kPart));
            m.of[to] = other ? other->of[from] : Scene::Motion::Source();
        });
    };
    fromOther(0xf000f, 0, 0);
    fromOther(0xf0014, 0, 1);
    fromOther(0xf0041, 1, 0);
    fromOther(0xf0046, 1, 1);
    change(0x140000, [](ScriptCall &c, Scene::Motion &m) { m.much = c.number(kPart); });
    const auto frames = [&](uint32_t command, size_t of) {
        change(command, [of](ScriptCall &c, Scene::Motion &m) {
            m.of[of].faster = c.number(kPart);
            m.of[of].later = c.number(2 * kPart);
        });
    };
    frames(0x14000a, 0);
    frames(0x140014, 1);
}

void ModelCommands::addInstances() {
    _machine.setCommand(kInstance, 0x0, [this](ScriptCall &c) { *c.at(0) = _scene.addInstance({}); });
    _machine.setCommand(kInstance, 0xa, [this](ScriptCall &c) {
        Scene::Instance i;
        i.shown = c.bits(kPart);
        i.stage = c.integer(2 * kPart);
        i.placed = placedOf(c.at(3 * kPart));
        i.object = c.bits(4 * kPart);
        *c.at(0) = _scene.addInstance(std::move(i));
    });
    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kInstance, command, [this, fill](ScriptCall &c) {
            if (Scene::Instance *i = _scene.instance(c.bits(0)))
                fill(c, *i);
        });
    };
    change(0x5000a, [](ScriptCall &c, Scene::Instance &i) { i.stage = c.integer(kPart); });
    change(0xa000a, [](ScriptCall &c, Scene::Instance &i) { i.placed = placedOf(c.at(kPart)); });
    change(0xa000f, [](ScriptCall &, Scene::Instance &i) { i.placed = {}; });
    change(0xf0000, [](ScriptCall &c, Scene::Instance &i) { i.object = c.bits(kPart); });
    change(0xf0019, [](ScriptCall &c, Scene::Instance &i) { i.motion = c.bits(kPart); });
    change(0xf0023, [](ScriptCall &, Scene::Instance &i) { i.animation = i.motion = 0; });
    change(0xf0032, [](ScriptCall &c, Scene::Instance &i) { i.further.resize(std::min(c.bits(kPart), kMostParts)); });
    change(0xf003c, [this](ScriptCall &c, Scene::Instance &i) {
        if (const uint32_t which = c.bits(kPart); which < i.further.size())
            i.further[which] = {c.number(2 * kPart), _scene.modelOf(pathOf(c.bits(3 * kPart)))};
    });
    change(0x140000, [this](ScriptCall &c, Scene::Instance &i) {
        const Scene::Object *object = _scene.object(i.object);
        const Model *model = _scene.modelOf(i);
        *c.at(kPart) = uint32_t(model ? model->materials.size() : object ? object->materials.size() : 0);
    });
    change(0x140041, [](ScriptCall &c, Scene::Instance &i) { i.light = c.number(kPart); });
    // The order of what's drawn at the same depth, which is always 0.
    for (const uint32_t command : {0x140023u, 0x140025u})
        change(command, [](ScriptCall &, Scene::Instance &) {});
    change(0x140028, [](ScriptCall &c, Scene::Instance &i) { i.measured = c.bits(kPart); });
    // What the last picture drew of it, from 0x7553b5 on; here it's worked out when it's asked for.
    change(0x14002d, [this](ScriptCall &c, Scene::Instance &i) {
        const auto bounds = i.measured ? _scene.boundsOf(i, c.integer(kPart)) : std::nullopt;
        *c.at(2 * kPart) = bounds.has_value();
        for (size_t k = 0; k < 4; ++k)
            c.at(3 * kPart)[k] = uint32_t(bounds ? int32_t((*bounds)[k]) : 0);
    });
}

void ModelCommands::addPlaces() {
    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kInstance, command, [this, fill](ScriptCall &c) {
            if (Scene::Instance *i = _scene.instance(c.bits(0)))
                fill(c, *i);
        });
    };
    // A mount is worked out whenever it's asked for, as the original does once something has changed.
    change(0xc0000, [](ScriptCall &, Scene::Instance &) {});
    change(0xc0005, [this](ScriptCall &c, Scene::Instance &i) {
        putVector(c.at(2 * kPart), _scene.mountOf(i, c.bits(kPart)).place);
    });
    change(0xc000a,
           [this](ScriptCall &c, Scene::Instance &i) { putPlaced(c.at(2 * kPart), _scene.mountOf(i, c.bits(kPart))); });
    change(0xc0014, [this](ScriptCall &c, Scene::Instance &i) {
        const Model *model = _scene.modelOf(i);
        if (!model)
            return;
        for (const Model::Mount &m : model->mounts)
            if (m.number == c.bits(kPart)) {
                i.turns[m.joint] = placedOf(c.at(2 * kPart));
                return;
            }
    });

    // Reading ahead, which nothing here is slow enough to need.
    const auto nothing = [](ScriptCall &) {};
    _machine.setCommand(kModelFile, 0x5, nothing);
    _machine.setCommand(kTextureFile, 0x0, nothing);
    // The number the line gives is the mount's own.
    _machine.setCommand(kModelFile, 0xf, [](ScriptCall &c) { *c.at(kPart + 1) = c.words[kPart]; });
    _machine.setCommand(kModelFile, 0x34, [this](ScriptCall &c) {
        const Model *model = _scene.model(_scene.modelOf(pathOf(c.bits(0))));
        if (!model)
            return;
        Model::Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::max()};
        Model::Vec3 high{-low[0], -low[1], -low[2]};
        const std::vector<JointPose> rest = poseOf(*model, {});
        for (const Model::Part &part : model->parts)
            for (const PlacedVertex &v : placeVertices(*model, part, rest))
                for (size_t k = 0; k < 3; ++k) {
                    low[k] = std::min(low[k], v.place[k]);
                    high[k] = std::max(high[k], v.place[k]);
                }
        // Each side goes so much of the way across, which for the 1.05 that
        // scripts give turns the box inside out and a tenth larger (0x5db25e).
        const Model::Vec3 inwards = vectorOf(c.at(kPart));
        for (size_t k = 0; k < 3; ++k) {
            const float by = (high[k] - low[k]) * inwards[k];
            low[k] += by;
            high[k] -= by;
        }
        // Round the bottom, then round the top (0x5db440).
        constexpr size_t kCorners = 8;
        uint32_t *out = c.at(2 * kPart);
        const uint32_t count = rowsAt(c, out, 3, kCorners);
        for (size_t i = 0; i < count; ++i) {
            const bool right = i % 4 == 1 || i % 4 == 2;
            const bool ahead = i % 4 >= 2;
            putVector(out + 3 * i, {right ? high[0] : low[0], i >= 4 ? high[1] : low[1], ahead ? high[2] : low[2]});
        }
    });
    _machine.setCommand(kAnimationFile, 0x0, [](ScriptCall &) {}); // ready for the card, which here it always is
    _machine.setCommand(kAnimationFile, 0x5, [this](ScriptCall &c) {
        const Animation *a = _scene.animation(_scene.animationOf(pathOf(c.bits(0))));
        *c.at(kPart) = a ? uint32_t(a->frames.size()) : 0;
    });
}

uint32_t ModelCommands::rowsAt(const ScriptCall &call, const uint32_t *from, uint32_t stride, uint32_t most) {
    const std::vector<uint32_t> &data = call.frame.object->data;
    const uint32_t *end = data.data() + data.size();
    if (std::less<>()(from, data.data()) || !std::less<>()(from, end))
        return std::min(most, 1u);
    return uint32_t(std::min<size_t>(most, size_t(end - from) / stride));
}

void ModelCommands::addShapes() {
    _machine.setCommand(kShapes, 0xf0000, [this](ScriptCall &c) { _changed = c.bits(0); });
    _machine.setCommand(kShapes, 0xf000a, [this](ScriptCall &c) { _count = std::min(c.bits(0), kMostCorners); });
    // The first part says whether there's one for each, or one for all (0x5afeb0).
    const auto corners = [this](uint32_t command, size_t first, uint32_t stride, auto add) {
        _machine.setCommand(kShapes, command, [this, first, stride, add](ScriptCall &c) {
            if (!_corners)
                return;
            const uint32_t *from = c.at(first + kPart);
            const uint32_t rows = rowsAt(c, from, stride, c.bits(first) ? _count : 1);
            for (uint32_t i = 0; i < rows; ++i)
                add(*_corners, from + size_t(i) * stride);
        });
    };
    corners(0xf000f, 0, 3, [](ShapeCorners &s, const uint32_t *v) { s.places.push_back(vectorOf(v)); });
    corners(0xf0011, 0, 1, [](ShapeCorners &s, const uint32_t *v) { s.colours.push_back(colourOf(*v)); });
    corners(0xf0013, kPart, 3, [](ShapeCorners &s, const uint32_t *v) {
        s.uvs.push_back({std::bit_cast<float>(v[0]), std::bit_cast<float>(v[1])});
    });
    const auto lines = [this](uint32_t command, auto add) {
        _machine.setCommand(kShapes, command, [this, add](ScriptCall &c) {
            if (!_lines)
                return;
            const uint32_t *from = c.at(kPart);
            add(*_lines, std::span(from, rowsAt(c, from, 1, std::min(c.bits(0), kMostCorners))));
        });
    };
    const auto append = [](std::vector<uint16_t> &to, std::span<const uint32_t> from) {
        for (const uint32_t i : from)
            to.push_back(uint16_t(i));
    };
    lines(0xf001f, [append](ShapeLines &s, std::span<const uint32_t> of) { append(s.lines, of); });
    lines(0xf0020, [append](ShapeLines &s, std::span<const uint32_t> of) { append(s.triangles, of); });
    lines(0xf0021, [](ShapeLines &s, std::span<const uint32_t> of) {
        for (size_t i = 0; i + 3 < of.size(); i += 4)
            for (const size_t k : {0, 1, 2, 0, 2, 3})
                s.triangles.push_back(uint16_t(of[i + k]));
    });
    lines(0xf0028, [](ShapeLines &s, std::span<const uint32_t> of) {
        for (const uint32_t i : of)
            s.sprites.push_back({.corner = i});
    });
    lines(0xf0032, [](ShapeLines &s, std::span<const uint32_t> of) {
        for (const uint32_t i : of)
            s.ribbons.push_back({.corner = i});
    });
    const auto each = [this](uint32_t command, auto list, auto set) {
        _machine.setCommand(kShapes, command, [this, list, set](ScriptCall &c) {
            if (!_lines)
                return;
            auto &all = _lines->*list;
            const uint32_t *from = c.at(kPart);
            const uint32_t rows = rowsAt(c, from, 1, c.bits(0) ? uint32_t(all.size()) : 1);
            for (size_t i = 0; rows && i < all.size(); ++i)
                set(all[i], from[std::min<size_t>(i, rows - 1)]);
        });
    };
    // As high as wide, unless that's given too.
    each(0xf0029, &ShapeLines::sprites,
         [](ShapeLines::Sprite &s, uint32_t v) { s.width = s.height = std::bit_cast<float>(v); });
    each(0xf002a, &ShapeLines::sprites, [](ShapeLines::Sprite &s, uint32_t v) { s.height = std::bit_cast<float>(v); });
    each(0xf002d, &ShapeLines::sprites, [](ShapeLines::Sprite &s, uint32_t v) { s.angle = int32_t(v); });
    each(0xf0033, &ShapeLines::ribbons, [](ShapeLines::End &e, uint32_t v) { e.width = std::bit_cast<float>(v); });
    each(0xf0035, &ShapeLines::ribbons, [](ShapeLines::End &e, uint32_t v) { e.across = std::bit_cast<float>(v); });
}

void ModelCommands::addMaterials() {
    _machine.setCommand(kMaterial, 0x0, [this](ScriptCall &c) { *c.at(0) = _scene.addMaterial({}); });
    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kMaterial, command, [this, fill](ScriptCall &c) {
            if (Scene::Material *m = _scene.material(c.bits(0)))
                fill(c, *m);
        });
    };
    change(0x50019, [](ScriptCall &c, Scene::Material &m) { m.bothSides = c.bits(kPart); });
    change(0xa0000, [](ScriptCall &c, Scene::Material &m) { m.ambient = colourOf(c.bits(kPart)); });
    change(0xa0005, [](ScriptCall &c, Scene::Material &m) { m.colour = colourOf(c.bits(kPart)); });
    change(0xa000a, [](ScriptCall &, Scene::Material &) {}); // the shine, which isn't drawn
    change(0xa000f, [](ScriptCall &c, Scene::Material &m) { m.emissive = colourOf(c.bits(kPart)); });
    change(0xa0014, [](ScriptCall &c, Scene::Material &m) { m.isLit = c.bits(kPart); });
    change(0x5000f, [](ScriptCall &, Scene::Material &) {}); // whether it has the shine
    change(0xf0008, [](ScriptCall &c, Scene::Material &m) { m.slide = {c.number(kPart), c.number(2 * kPart)}; });
    change(0xf0000, [this](ScriptCall &c, Scene::Material &m) {
        const ScriptResource *r = _machine.templates().resource(c.bits(kPart));
        m.texture = r ? r->file : std::string();
    });
}

void ModelCommands::draw(Scene::Object &object, Drawing &drawing) {
    ScriptObject *by = _machine.object(drawing.by);
    if (!by)
        return;
    _changed = drawing.newFrame.empty();
    if (!_changed)
        _machine.drawingEvent(*by, drawing.newFrame, kEventNewFrame, {});
    if (!_changed) {
        // As the box round a unit goes once it's no longer chosen.
        std::ranges::fill(object.corners, ShapeCorners{});
        std::ranges::fill(object.lines, ShapeLines{});
        return;
    }
    for (size_t i = 0; i < object.corners.size(); ++i) {
        object.corners[i] = {};
        _corners = &object.corners[i];
        _count = 0;
        _machine.drawingEvent(*by, drawing.corners, kEventCorners, {{kListNumber, {kInt, {uint32_t(i)}}}});
    }
    _corners = nullptr;
    for (size_t i = 0; i < object.lines.size(); ++i) {
        object.lines[i] = {};
        _lines = &object.lines[i];
        _machine.drawingEvent(*by, drawing.lines, kEventLines, {{kListNumber, {kInt, {uint32_t(i)}}}});
    }
    _lines = nullptr;
}

void ModelCommands::drawShapes() {
    std::set<uint32_t> shown;
    _scene.eachShown([&](const Scene::Instance &i) { shown.insert(i.object); });
    std::erase_if(_drawings, [this](const auto &d) { return !_scene.object(d.first); });
    for (const uint32_t number : shown)
        if (const auto it = _drawings.find(number); it != _drawings.end())
            if (Scene::Object *object = _scene.object(number))
                draw(*object, it->second);
}

} // namespace reluva::gamepp
