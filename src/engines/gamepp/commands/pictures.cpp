// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/pictures.h"

#include "engines/gamepp/commands/values.h"
#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/angles.h"
#include "engines/gamepp/script/members.h"

#include <algorithm>
#include <bit>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kInstance = 0x21f;
constexpr uint32_t kObject = 0x220;
constexpr uint32_t kFlat = 0x221;
constexpr uint32_t kMaterial = 0x223;
constexpr uint32_t kLight = 0x225;
constexpr uint32_t kRender = 0x389;
constexpr uint32_t kStages = 0x3ac;

// Of RE3DBlendMode.
constexpr uint32_t kBlendByAlpha = 2;
constexpr uint32_t kBlendByAdding = 4;

float channelOf(uint32_t packed, int which) {
    return float(packed >> (8 * which) & 0xff);
}

// Flat things are drawn in bytes: twice each number, so not quite white.
SceneColour paintOf(uint32_t packed) {
    const auto twice = [&](int which) { return std::min(1.0f, channelOf(packed, which) * 2 / 255); };
    return {twice(0), twice(1), twice(2), channelOf(packed, 3) / 255};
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

PictureCommands::PictureCommands(ScriptMachine &machine, Scene &scene)
    : _machine(machine), _scene(scene), _held(machine) {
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
    // Starting and ending it, the debugging camera, the precision, and the
    // fog, which the game never turns on in Direct3D.
    for (const uint32_t command : {0xau, 0xbu, 0x50021u, 0x50027u, 0x5002fu, 0x50030u})
        _machine.setCommand(kStages, command, nothing);
    // The older way to say where the camera is, which the sounds go by.
    for (const uint32_t command : {0x140001u, 0x14000au})
        _machine.setCommand(kRender, command, nothing);
    // Lights and colours of before, which the program ignores (0x58c5e0).
    for (const uint32_t command : {0x11000au, 0x11000fu, 0x110010u, 0x1e0000u, 0x1e000au})
        _machine.setCommand(kRender, command, nothing);
    _machine.setCommand(kRender, 0x1e0014, [this](ScriptCall &c) { _scene.setDetail(c.number(0)); });
    _machine.setCommand(kRender, 0x1e001e, [this](ScriptCall &c) { _scene.setTextureFrame(c.number(0)); });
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
    _machine.setCommand(kStages, 0x50019,
                        [this](ScriptCall &c) { _scene.stage(c.integer(0)).background = colourOf(c.bits(kPart)); });
    _machine.setCommand(kStages, 0x5001a, [this](ScriptCall &c) { _scene.stage(c.integer(0)).background.reset(); });
    _machine.setCommand(kStages, 0x5002f, [this](ScriptCall &c) { _scene.stage(c.integer(0)).fog = 0; });
    _machine.setCommand(kStages, 0x50030, [this](ScriptCall &c) {
        Scene::Stage &s = _scene.stage(c.integer(0));
        s.fog = c.number(2 * kPart) * 0.01f;
        const SceneColour colour = colourOf(c.bits(kPart));
        for (size_t k = 0; k < 3; ++k) {
            // Only the top four bits are kept, for both halves (0x77f830).
            constexpr uint32_t kTwice = 0x11;
            const auto bits = uint32_t(std::clamp(colour[k], 0.0f, 1.0f) * 255);
            s.fogColour[k] = float((bits >> 4) * kTwice) / 255;
        }
    });
    _machine.setCommand(kStages, 0x50037,
                        [this](ScriptCall &c) { _scene.stage(c.integer(0)).extends = c.integer(kPart); });
    _machine.setCommand(kStages, 0x5003c, [this](ScriptCall &c) {
        putVector(c.at(3 * kPart), _scene.convert(c.integer(0), vectorOf(c.at(kPart)), c.integer(2 * kPart)));
    });
    _machine.setCommand(kStages, 0x50046,
                        [this](ScriptCall &c) { putVector(c.at(kPart), _scene.stage(c.integer(0)).camera.place); });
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
    _machine.setCommand(kLight, 0x5000f, [this](ScriptCall &c) {
        if (Scene::Light *l = _scene.light(c.bits(0)))
            std::erase(l->stages, c.integer(kPart));
    });
    _machine.setCommand(kLight, 0xa0005, [this](ScriptCall &c) {
        if (Scene::Light *l = _scene.light(c.bits(0)))
            l->colour = colourOf(c.bits(kPart));
    });
    _machine.setCommand(kLight, 0xa0006, [this](ScriptCall &c) {
        if (Scene::Light *l = _scene.light(c.bits(0))) {
            l->colour = colourOf(c.bits(kPart));
            for (size_t i = 0; i < 3; ++i)
                l->colour[i] *= c.number(2 * kPart);
        }
    });
    // Where it is, or for a directional one where it shines to.
    for (const uint32_t command : {0xa0000u, 0xa000au})
        _machine.setCommand(kLight, command, [this](ScriptCall &c) {
            if (Scene::Light *l = _scene.light(c.bits(0)))
                l->place = vectorOf(c.at(kPart));
        });
    _machine.setCommand(kLight, 0xa000f, [this](ScriptCall &c) {
        if (Scene::Light *l = _scene.light(c.bits(0))) {
            l->inner = c.number(kPart);
            l->outer = c.number(2 * kPart);
        }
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
        if (Scene::Material *m = _scene.material(c.bits(0))) {
            m->blended = c.bits(kPart) == kBlendByAlpha || c.bits(kPart) == kBlendByAdding;
            m->adds = c.bits(kPart) == kBlendByAdding;
        }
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
    change(0xf0050, [](ScriptCall &c, Scene::Group &g) {
        g.corners = cornersOf(rectOf(c.at(2 * kPart)), c.bits(4 * kPart));
        g.colour = paintOf(c.bits(3 * kPart));
        for (size_t i = 0; i < g.part.size(); ++i)
            g.part[i] = c.number((5 + i) * kPart);
    });
    change(0xf005a, [](ScriptCall &c, Scene::Group &g) {
        const uint32_t *a = c.at(2 * kPart);
        const uint32_t *b = c.at(3 * kPart);
        g.corners = {{float(int32_t(a[0])), float(int32_t(a[1]))}, {float(int32_t(b[0])), float(int32_t(b[1]))}};
        g.colour = paintOf(c.bits(4 * kPart));
    });
    change(0xf0078, [](ScriptCall &c, Scene::Group &g) { g.shown = c.bits(2 * kPart); });
    _machine.setCommand(kFlat, 0x14008c, [this](ScriptCall &c) {
        if (Scene::Group *g = _scene.group(c.bits(0), c.integer(kPart)))
            g->sharing = c.integer(2 * kPart);
    });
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
        // Its rectangle then ends where the text does (0x692c1c).
        c.at(4 * kPart)[3] = uint32_t(in[1] + heightOfText(font, c.string(2 * kPart), how));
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
    // Back to the model's own.
    change(0x140001, [](ScriptCall &c, Scene::Instance &i) { i.materials.erase(c.bits(kPart)); });
    change(0x140002, [](ScriptCall &, Scene::Instance &i) { i.materials.clear(); });
    change(0x140005, [](ScriptCall &c, Scene::Instance &i) { i.materials[c.bits(kPart)] = c.bits(2 * kPart); });
    change(0x140016, [](ScriptCall &c, Scene::Instance &i) { i.backwards = c.bits(kPart); });
    change(0x140014, [](ScriptCall &c, Scene::Instance &i) { i.testDepth = c.bits(kPart); });
    change(0x14001e, [](ScriptCall &c, Scene::Instance &i) { i.fade = c.number(kPart); });
}

void PictureCommands::clearUnused(std::set<uint32_t> instances) {
    Scene::Kept kept;
    kept.instances = std::move(instances);
    _held.collect(kInstance, kept.instances);
    _held.collect(kLand, kept.instances);
    _held.collect(kSky, kept.instances, kSkyInstance);
    _held.collect(kLight, kept.lights);
    _held.collect(kFlat, kept.flats);
    _held.collect(kObject, kept.objects);
    _scene.keepOnly(std::move(kept));
}

} // namespace reluva::gamepp
