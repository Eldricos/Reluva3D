// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/pictures.h"

#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/angles.h"

#include <algorithm>
#include <bit>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kInstance = 0x21f;
constexpr uint32_t kFlat = 0x221;
constexpr uint32_t kMaterial = 0x223;
constexpr uint32_t kLight = 0x225;
constexpr uint32_t kRender = 0x389;
constexpr uint32_t kStages = 0x3ac;

constexpr size_t kPart = 3;           // the words of one
constexpr uint32_t kBlendByAlpha = 2; // of RE3DBlendMode

float channelOf(uint32_t packed, int which) {
    return float(packed >> (8 * which) & 0xff);
}

// Red, green and blue go to 127 (0x8703f0 is white).
SceneColour colourOf(uint32_t packed) {
    return {channelOf(packed, 0) / 127, channelOf(packed, 1) / 127, channelOf(packed, 2) / 127,
            channelOf(packed, 3) / 255};
}

// Flat things are drawn in bytes: twice each number, so not quite white.
SceneColour paintOf(uint32_t packed) {
    const auto twice = [&](int which) { return std::min(1.0f, channelOf(packed, which) * 2 / 255); };
    return {twice(0), twice(1), twice(2), channelOf(packed, 3) / 255};
}

Model::Vec3 vectorOf(const uint32_t *words) {
    return {std::bit_cast<float>(words[0]), std::bit_cast<float>(words[1]), std::bit_cast<float>(words[2])};
}

Placed placedOf(const uint32_t *words) {
    Placed out;
    for (size_t r = 0; r < 3; ++r)
        out.rows[r] = vectorOf(words + 3 * r);
    out.place = vectorOf(words + 9);
    return out;
}

TextRect rectOf(const uint32_t *words) {
    return {int32_t(words[0]), int32_t(words[1]), int32_t(words[2]), int32_t(words[3])};
}

// A rectangle's corners, turned about its middle (0x696290).
std::vector<std::array<float, 2>> cornersOf(const TextRect &r, uint32_t angle) {
    const auto left = float(r[0]);
    const auto top = float(r[1]);
    const auto right = float(r[2]);
    const auto bottom = float(r[3]);
    std::vector<std::array<float, 2>> out = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
    if (!angle)
        return out;
    const float x = (left + right) / 2;
    const float y = (top + bottom) / 2;
    const float s = sineOf(int32_t(angle));
    const float c = cosineOf(int32_t(angle));
    for (std::array<float, 2> &p : out)
        p = {x + (p[0] - x) * c - (p[1] - y) * s, y + (p[0] - x) * s + (p[1] - y) * c};
    return out;
}

} // namespace

PictureCommands::PictureCommands(ScriptMachine &machine, Scene &scene) : _machine(machine), _scene(scene) {
    addStages();
    addLights();
    addMaterials();
    addFlats();
    addTexts();
    addInstances();
}

std::string PictureCommands::pathOf(uint32_t resource) const {
    const ScriptResource *r = _machine.templates().resource(resource);
    return r ? r->path() : std::string();
}

std::string PictureCommands::fileOf(uint32_t resource) const {
    const ScriptResource *r = _machine.templates().resource(resource);
    return r ? r->file : std::string();
}

void PictureCommands::addStages() {
    const auto nothing = [](ScriptCall &) {};
    // Starting and ending it, the debugging camera, the precision and the
    // fog that no menu has.
    for (const uint32_t command : {0xau, 0xbu, 0x50019u, 0x5001au, 0x50021u, 0x50027u, 0x5002fu, 0x50030u})
        _machine.setCommand(kStages, command, nothing);
    // The older way to say where the camera is, which the sounds go by.
    for (const uint32_t command : {0x140001u, 0x14000au})
        _machine.setCommand(kRender, command, nothing);
    _machine.setSystemVariable(kStages, 100, [] { return 1; }); // whether there's a 3D card

    _machine.setCommand(kStages, 0x50000,
                        [this](ScriptCall &c) { _scene.stage(c.integer(0)).order = c.integer(kPart); });
    _machine.setCommand(kStages, 0x5000a, [this](ScriptCall &c) { _scene.stage(c.integer(0)).active = c.bits(kPart); });
    _machine.setCommand(kStages, 0x5001e,
                        [this](ScriptCall &c) { _scene.stage(c.integer(0)).camera = placedOf(c.at(kPart)); });
    const auto lens = [this](uint32_t command, bool flat) {
        _machine.setCommand(kStages, command, [this, flat](ScriptCall &c) {
            Scene::Stage &s = _scene.stage(c.integer(0));
            s.flat = flat;
            // How wide it sees, or with false how high; without perspective in whole, else from the middle.
            s.width = c.number(2 * kPart) * (c.bits(kPart) ? 1 : Scene::kAspect) * (flat ? 1.0f : 2.0f);
        });
    };
    lens(0x50023, false);
    lens(0x50024, true);
    _machine.setCommand(kStages, 0x50028, [this](ScriptCall &c) {
        Scene::Stage &s = _scene.stage(c.integer(0));
        s.nearZ = c.number(kPart);
        s.farZ = c.number(2 * kPart);
    });
    _machine.setCommand(kStages, 0x50037,
                        [this](ScriptCall &c) { _scene.stage(c.integer(0)).extends = c.integer(kPart); });
    _machine.setCommand(kStages, 0x50046, [this](ScriptCall &c) {
        const Model::Vec3 at = _scene.stage(c.integer(0)).camera.place;
        std::transform(at.begin(), at.end(), c.at(kPart), [](float f) { return std::bit_cast<uint32_t>(f); });
    });
}

void PictureCommands::addLights() {
    const auto create = [this](uint32_t command, Scene::LightKind kind) {
        _machine.setCommand(kLight, command, [this, kind](ScriptCall &c) {
            Scene::Light l;
            l.kind = kind;
            l.on = c.bits(kPart);
            l.stages = {c.integer(2 * kPart)};
            l.colour = colourOf(c.bits(3 * kPart));
            if (kind != Scene::LightKind::kAmbient)
                l.place = vectorOf(c.at(4 * kPart));
            if (kind == Scene::LightKind::kOmni) {
                l.inner = c.number(5 * kPart);
                l.outer = c.number(6 * kPart);
            }
            give(c, 0, _scene.addLight(std::move(l)));
        });
    };
    create(0x0, Scene::LightKind::kAmbient);
    create(0x5, Scene::LightKind::kDirectional);
    create(0xa, Scene::LightKind::kOmni);
    _machine.setCommand(kLight, 0x50000, [this](ScriptCall &c) {
        if (Scene::Light *l = _scene.light(c.bits(0)))
            l->on = c.bits(kPart);
    });
    _machine.setCommand(kLight, 0x5000a, [this](ScriptCall &c) {
        if (Scene::Light *l = _scene.light(c.bits(0)))
            l->stages.push_back(c.integer(kPart));
    });
}

void PictureCommands::addMaterials() {
    _machine.setCommand(kMaterial, 0x5, [this](ScriptCall &c) {
        Scene::Material m;
        m.texture = fileOf(c.bits(kPart));
        give(c, 0, _scene.addMaterial(std::move(m)));
    });
    _machine.setCommand(kMaterial, 0xa, [this](ScriptCall &c) {
        Scene::Material m;
        m.colour = colourOf(c.bits(kPart));
        give(c, 0, _scene.addMaterial(std::move(m)));
    });
    _machine.setCommand(kMaterial, 0x50005, [this](ScriptCall &c) {
        if (Scene::Material *m = _scene.material(c.bits(0)))
            m->blended = c.bits(kPart) == kBlendByAlpha;
    });
}

void PictureCommands::addFlats() {
    using Kind = Scene::Group::Kind;
    _machine.setCommand(kFlat, 0x50000, [this](ScriptCall &c) { give(c, 0, _scene.addFlat(c.number(kPart))); });
    _machine.setCommand(kFlat, 0x5000a, [](ScriptCall &) {});
    const auto alloc = [this](uint32_t command, auto fill) {
        _machine.setCommand(kFlat, command, [this, fill](ScriptCall &c) {
            Scene::Group g;
            fill(c, g);
            *c.at(kPart) = uint32_t(_scene.addGroup(c.bits(0), std::move(g)));
        });
    };
    alloc(0xf0000, [](ScriptCall &c, Scene::Group &g) { g.shown = c.bits(2 * kPart); });
    alloc(0xf000a, [this](ScriptCall &c, Scene::Group &g) {
        g.shown = c.bits(2 * kPart);
        g.texture = fileOf(c.bits(3 * kPart));
    });
    alloc(0xf0014, [](ScriptCall &c, Scene::Group &g) {
        g.kind = Kind::kLine;
        g.shown = c.bits(2 * kPart);
    });
    alloc(0xf0028, [this](ScriptCall &c, Scene::Group &g) {
        g.kind = Kind::kText;
        g.shown = c.bits(2 * kPart);
        g.font = _scene.fontOf(pathOf(c.bits(4 * kPart)));
    });
    alloc(0x140082, [](ScriptCall &, Scene::Group &) {});

    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kFlat, command, [this, fill](ScriptCall &c) {
            if (Scene::Group *g = _scene.group(c.bits(0), c.integer(kPart))) {
                g->shown = true;
                fill(c, *g);
            }
        });
    };
    for (const uint32_t rectangle : {0xf003cu, 0xf0046u}) // plain, and with a texture
        change(rectangle, [](ScriptCall &c, Scene::Group &g) {
            g.corners = cornersOf(rectOf(c.at(2 * kPart)), c.bits(4 * kPart));
            g.colour = paintOf(c.bits(3 * kPart));
        });
    change(0xf005a, [](ScriptCall &c, Scene::Group &g) {
        const uint32_t *a = c.at(2 * kPart);
        const uint32_t *b = c.at(3 * kPart);
        g.corners = {{float(int32_t(a[0])), float(int32_t(a[1]))}, {float(int32_t(b[0])), float(int32_t(b[1]))}};
        g.colour = paintOf(c.bits(4 * kPart));
    });
    change(0xf0078, [](ScriptCall &c, Scene::Group &g) { g.shown = c.bits(2 * kPart); });
    _machine.setCommand(kFlat, 0x1400a0, [this](ScriptCall &c) {
        if (Scene::Group *g = _scene.group(c.bits(0), c.integer(kPart)))
            g->material = c.bits(2 * kPart);
    });
}

void PictureCommands::addTexts() {
    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kFlat, command, [this, fill](ScriptCall &c) {
            Scene::Group *g = _scene.group(c.bits(0), c.integer(kPart));
            const Scene::Font *font = g ? _scene.font(g->font) : nullptr;
            if (!font)
                return;
            g->shown = true;
            fill(c, *g, font->characters);
        });
    };
    change(0xf006e, [](ScriptCall &c, Scene::Group &g, const GameFont &font) {
        const uint32_t *at = c.at(3 * kPart);
        TextLayout how;
        how.scaleX = c.number(4 * kPart);
        how.scaleY = c.number(5 * kPart);
        g.text = layText(font, c.string(2 * kPart), float(int32_t(at[0])), float(int32_t(at[1])), how);
        g.colour = paintOf(c.bits(6 * kPart));
    });
    change(0xf0073, [](ScriptCall &c, Scene::Group &g, const GameFont &font) {
        const TextRect in = rectOf(c.at(4 * kPart));
        TextLayout how;
        how.scaleX = c.number(7 * kPart);
        how.scaleY = c.number(8 * kPart);
        if (c.bits(3 * kPart))
            how.wrapWidth = in[2] - in[0];
        if (c.bits(5 * kPart))
            how.clip = rectOf(c.at(6 * kPart));
        g.text = layText(font, c.string(2 * kPart), float(in[0]), float(in[1]), how);
        g.colour = paintOf(c.bits(9 * kPart));
    });
    _machine.setCommand(kFlat, 0xa0032, [this](ScriptCall &c) {
        Scene::Group g;
        g.kind = Scene::Group::Kind::kText;
        g.shown = true;
        g.font = _scene.fontOf(pathOf(c.bits(6 * kPart)));
        const uint32_t *at = c.at(2 * kPart);
        if (const Scene::Font *font = _scene.font(g.font)) {
            TextLayout how;
            how.scaleX = c.number(3 * kPart);
            how.scaleY = c.number(4 * kPart);
            g.text = layText(font->characters, c.string(kPart), float(int32_t(at[0])), float(int32_t(at[1])), how);
        }
        g.colour = paintOf(c.bits(5 * kPart));
        _scene.addGroup(c.bits(0), std::move(g));
    });
    _machine.setCommand(kFlat, 0xa0064, [this](ScriptCall &c) {
        uint32_t *out = c.at(0);
        const Scene::Font *font = _scene.font(_scene.fontOf(pathOf(c.bits(4 * kPart))));
        const auto size = font ? sizeOfText(font->characters, c.string(kPart), c.number(2 * kPart), c.number(3 * kPart))
                               : std::array<int32_t, 2>{};
        out[0] = uint32_t(size[0]);
        out[1] = uint32_t(size[1]);
    });
}

void PictureCommands::addInstances() {
    _machine.setCommand(kInstance, 0xf, [this](ScriptCall &c) {
        Scene::Instance i;
        i.shown = c.bits(kPart);
        i.stage = c.integer(2 * kPart);
        i.placed = placedOf(c.at(3 * kPart));
        i.model = _scene.modelOf(pathOf(c.bits(4 * kPart)));
        give(c, 0, _scene.addInstance(std::move(i)));
    });
    _machine.setCommand(kInstance, 0x14, [this](ScriptCall &c) {
        Scene::Instance i;
        i.shown = c.bits(kPart);
        i.stage = c.integer(2 * kPart);
        i.flat = c.bits(3 * kPart);
        give(c, 0, _scene.addInstance(std::move(i)));
    });
    const auto change = [this](uint32_t command, auto fill) {
        _machine.setCommand(kInstance, command, [this, fill](ScriptCall &c) {
            if (Scene::Instance *i = _scene.instance(c.bits(0)))
                fill(c, *i);
        });
    };
    change(0x50000, [](ScriptCall &c, Scene::Instance &i) { i.shown = c.bits(kPart); });
    change(0xf0014, [](ScriptCall &c, Scene::Instance &i) { i.frame = c.number(kPart); });
    change(0xf001e,
           [this](ScriptCall &c, Scene::Instance &i) { i.animation = _scene.animationOf(pathOf(c.bits(kPart))); });
    change(0x140005, [](ScriptCall &c, Scene::Instance &i) { i.materials[c.bits(kPart)] = c.bits(2 * kPart); });
    change(0x140014, [](ScriptCall &c, Scene::Instance &i) { i.testDepth = c.bits(kPart); });
    change(0x14001e, [](ScriptCall &c, Scene::Instance &i) { i.fade = c.number(kPart); });
}

void PictureCommands::collect(uint32_t type, std::set<uint32_t> &out) {
    for (const ScriptObject *o : _machine.objects()) {
        const auto [it, first] = _slots.try_emplace({o->is, type});
        if (first)
            it->second = o->is->slotsOf(type);
        for (const ScriptSlot &s : it->second) {
            const bool many = s.kind == kArray || s.kind == kStructureArray;
            const uint32_t from = s.offset + (many ? 1 : 0);
            const uint32_t count = many ? o->data[s.offset] : 1;
            for (uint32_t i = from; i < from + count && i < o->data.size(); ++i)
                out.insert(o->data[i]);
        }
    }
}

void PictureCommands::clearUnused() {
    std::set<uint32_t> instances;
    std::set<uint32_t> lights;
    std::set<uint32_t> flats;
    collect(kInstance, instances);
    collect(kLight, lights);
    collect(kFlat, flats);
    _scene.keepOnly(instances, lights, flats);
}

} // namespace reluva::gamepp
