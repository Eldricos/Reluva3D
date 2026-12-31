// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's pages in 3D: Holes and Models.

#include "engines/lithtech/pages/viewers.h"

#include "common/maths.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reluva::lithtech {

namespace {

constexpr float kFieldOfView = 1.0f; // radians, down the screen
constexpr float kNear = 2;
constexpr float kFar = 20000;
constexpr float kSpeed = 400; // units a second

// The keys that move, a bit each while held.
enum Move : uint32_t { kForward = 1, kBack = 2, kLeft = 4, kRight = 8, kUp = 16, kDown = 32, kFast = 64 };

uint32_t moveOf(uint32_t pressed) {
    switch (pressed) {
    case 'w':
        return kForward;
    case 's':
        return kBack;
    case 'a':
        return kLeft;
    case 'd':
        return kRight;
    case key::kSpace:
        return kUp;
    case 'c':
        return kDown;
    case key::kLShift:
    case key::kRShift:
        return kFast;
    default:
        return 0;
    }
}

class HolePage : public Page3D {
public:
    explicit HolePage(ViewContext &context) : Page3D(context, "Holes", {".DAT"}) {}

    void handle(const Event &event) override {
        const uint32_t move = moveOf(event.key);
        if (event.type == EventType::kKeyUp)
            _moves &= ~move;
        else if (event.type == EventType::kKeyDown && move)
            _moves |= move;
        else
            Page3D::handle(event);
    }

protected:
    void show() override {
        unload();
        setTitle();
        std::vector<uint8_t> data;
        World world;
        Error err = load(data);
        if (!err)
            err = readWorld(data, world);
        if (!err)
            err = make(world);
        _error = err.message;
        reset();
    }

    void unload() override {
        if (_mesh)
            _renderer->destroyMesh(std::exchange(_mesh, 0));
        if (_lightmaps)
            _renderer->destroyTexture(std::exchange(_lightmaps, 0));
        for (const Standing &model : _models)
            if (model.mesh)
                _renderer->destroyMesh(model.mesh);
        _models.clear();
        _scene = HoleScene{};
        Page3D::unload();
    }

    void key(uint32_t pressed) override {
        if (pressed == 'l')
            _lights = !_lights;
        else if (pressed == 't')
            _textured = !_textured;
        else if (pressed == 'h')
            _hidden = !_hidden;
        else if (pressed == 'r')
            reset();
    }

    void dragged(int across, int down) override {
        _yaw += float(across) * 0.005f;
        _pitch = std::clamp(_pitch - float(down) * 0.005f, -1.5f, 1.5f);
    }

    void drawFrame(uint64_t now, float seconds) override {
        const gfx::Vec3 forward{maths::cos(_pitch) * maths::sin(_yaw), maths::sin(_pitch),
                                -maths::cos(_pitch) * maths::cos(_yaw)};
        const gfx::Vec3 right{maths::cos(_yaw), 0, maths::sin(_yaw)};
        const auto held = [&](Move move) { return _moves & move ? 1.0f : 0.0f; };
        const float step = kSpeed * seconds * (_moves & kFast ? 4.0f : 1.0f);
        for (size_t i = 0; i < 3; ++i)
            _eye[i] += step * (forward[i] * (held(kForward) - held(kBack)) + right[i] * (held(kRight) - held(kLeft)));
        _eye[1] += step * (held(kUp) - held(kDown));

        const gfx::Mat4 lens = gfx::perspective(kFieldOfView, float(kViewerWidth) / float(kViewerHeight), kNear, kFar);
        const auto viewFrom = [&](const gfx::Vec3 &eye) {
            return gfx::multiply(lens, gfx::lookAlong(eye, forward, {0, 1, 0}));
        };
        _renderer->beginFrame(viewFrom(_scene.skyEye), _scene.skyEye, {0, 0, 0});
        if (_mesh) {
            draw(HoleLayer::kSky);
            draw(HoleLayer::kSkyClear);
            _renderer->setView(viewFrom(_eye), _eye);
            _renderer->clearDepth();
            draw(HoleLayer::kSolid);
            for (Standing &model : _models)
                drawModel(model, now);
            draw(HoleLayer::kClear);
            if (_hidden)
                draw(HoleLayer::kUnseen);
        }
        if (words())
            say(about());
    }

private:
    // A model and where it is in the scene's list.
    struct Standing {
        Model model;
        gfx::MeshId mesh = 0;
        size_t at = 0;
    };

    Error make(const World &world) {
        const auto sizeOf = [&](const std::string &path) {
            image::Image picture;
            return readPicture(_context.files, path, picture) ? TextureSize{} : TextureSize{picture.w, picture.h};
        };
        _scene = makeHole(world, sizeOf);
        _counted = std::to_string(world.objects.size()) + " objects, " + std::to_string(world.parts.size()) +
                   " parts, " + std::to_string(_scene.indices.size() / 3) + " triangles; " + world.info;
        if (Error err = _renderer->createMesh(_scene.vertices, _scene.indices, _mesh))
            return err;
        gfx::TextureParams plain;
        plain.clamp = true;
        plain.mipmaps = false;
        const image::Image &light = _scene.lightmaps;
        if (Error err = _renderer->createTexture(light.w, light.h, light.rgba.data(), plain, _lightmaps))
            return err;
        for (size_t i = 0; i < _scene.models.size(); ++i) {
            Standing standing;
            standing.at = i;
            std::vector<uint8_t> data;
            if (_context.files.read(_scene.models[i].model, data) || readModel(data, standing.model)) {
                _missing.push_back(_scene.models[i].model);
                continue;
            }
            const std::vector<gfx::Vertex> vertices = modelVertices(standing.model, poseModel(standing.model, 0, 0));
            std::vector<uint32_t> indices(vertices.size());
            for (size_t k = 0; k < indices.size(); ++k)
                indices[k] = uint32_t(k);
            if (Error err = _renderer->createMesh(vertices, indices, standing.mesh))
                return err;
            _models.push_back(std::move(standing));
        }
        return Error::success();
    }

    void reset() {
        _eye = _scene.start;
        _yaw = _scene.startYaw;
        _pitch = _scene.startPitch;
    }

    void draw(HoleLayer layer) {
        for (const HoleBatch &batch : _scene.batches) {
            if (batch.layer != layer)
                continue;
            gfx::DrawCall call;
            call.mesh = _mesh;
            call.firstIndex = batch.firstIndex;
            call.indexCount = batch.indexCount;
            const bool blended = layer != HoleLayer::kSky && layer != HoleLayer::kSolid;
            call.texture = _textured && layer != HoleLayer::kUnseen ? texture(batch.texture) : 0;
            if (blended) {
                call.state.src = gfx::Blend::kSrcAlpha;
                call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
                call.state.depthWrite = false;
                call.state.cull = gfx::Cull::kNone;
            }
            if (layer == HoleLayer::kUnseen)
                call.color = {1, 0.3f, 0.3f, 0.35f};
            _renderer->draw(call);
            if (blended || !batch.lit || !_lights)
                continue;
            call.texture = _lightmaps;
            call.texGen = gfx::TexGen::kUv2;
            call.state.src = gfx::Blend::kDstColor;
            call.state.dst = gfx::Blend::kZero;
            call.state.depthEqual = true;
            call.state.depthWrite = false;
            _renderer->draw(call);
        }
    }

    void drawModel(Standing &standing, uint64_t now) {
        const HoleModel &placed = _scene.models[standing.at];
        if (standing.model.animations[0].length > 0)
            if (_renderer->setMeshVertices(standing.mesh,
                                           modelVertices(standing.model, poseModel(standing.model, 0, uint32_t(now)))))
                standing.model.animations[0].length = 0; // it can't: left still
        gfx::DrawCall call;
        call.mesh = standing.mesh;
        call.indexCount = uint32_t(standing.model.triangles.size() * 3);
        call.model = placed.place;
        call.texture = _textured ? texture(placed.skin) : 0;
        call.state.cull = gfx::Cull::kNone;
        _renderer->draw(call);
    }

    std::vector<std::string> about() const {
        if (!_error.empty())
            return {file(), _error};
        char place[100];
        std::snprintf(place, sizeof place, "at %.0f %.0f %.0f, turned %.2f", double(_eye[0]), double(_eye[1]),
                      double(-_eye[2]), double(_yaw));
        std::vector<std::string> lines = {file(), _counted, place};
        for (const std::string &name : _missing)
            lines.push_back("not in the archive: " + name);
        return lines;
    }

    HoleScene _scene;
    gfx::MeshId _mesh = 0;
    gfx::TextureId _lightmaps = 0;
    std::vector<Standing> _models;
    std::string _error;
    std::string _counted;
    gfx::Vec3 _eye{};
    float _yaw = 0;
    float _pitch = 0;
    uint32_t _moves = 0;
    bool _lights = true;
    bool _textured = true;
    bool _hidden = false;
};

class ModelPage : public Page3D {
public:
    explicit ModelPage(ViewContext &context) : Page3D(context, "Models", {".ABC"}) {}

protected:
    void show() override {
        unload();
        setTitle();
        _animation = 0;
        _time = 0;
        std::vector<uint8_t> data;
        Error err = load(data);
        if (!err)
            err = readModel(data, _model);
        if (!err) {
            const std::vector<gfx::Vertex> vertices = posed();
            std::vector<uint32_t> indices(vertices.size());
            for (size_t i = 0; i < indices.size(); ++i)
                indices[i] = uint32_t(i);
            err = _renderer->createMesh(vertices, indices, _mesh);
            measure(vertices);
        }
        _error = err.message;
        _skin = findSkin();
        reset();
    }

    void unload() override {
        if (_mesh)
            _renderer->destroyMesh(std::exchange(_mesh, 0));
        _model = Model{};
        Page3D::unload();
    }

    void key(uint32_t pressed) override {
        const size_t n = _model.animations.size();
        if (pressed == 'p')
            _stopped = !_stopped;
        else if (pressed == 't')
            _textured = !_textured;
        else if (pressed == 'r')
            reset();
        else if (pressed == '+' || pressed == '=')
            wheel(1);
        else if (pressed == '-')
            wheel(-1);
        else if ((pressed == '[' || pressed == ']') && n > 0) {
            _animation = (_animation + (pressed == ']' ? 1 : n - 1)) % n;
            _time = 0;
        }
    }

    void dragged(int across, int down) override {
        _yaw += float(across) * 0.01f;
        _pitch = std::clamp(_pitch + float(down) * 0.01f, -1.5f, 1.5f);
    }
    void wheel(int turned) override {
        _distance = std::clamp(_distance * (turned > 0 ? 0.9f : 1.1f), _radius * 0.2f, _radius * 20);
    }

    void drawFrame(uint64_t /*now*/, float seconds) override {
        const gfx::Vec3 back{maths::cos(_pitch) * maths::sin(_yaw), maths::sin(_pitch),
                             maths::cos(_pitch) * maths::cos(_yaw)};
        const gfx::Vec3 eye{_middle[0] + back[0] * _distance, _middle[1] + back[1] * _distance,
                            _middle[2] + back[2] * _distance};
        const gfx::Mat4 lens =
            gfx::perspective(kFieldOfView, float(kViewerWidth) / float(kViewerHeight), _radius * 0.02f, _radius * 40);
        _renderer->beginFrame(gfx::multiply(lens, gfx::lookAlong(eye, {-back[0], -back[1], -back[2]}, {0, 1, 0})), eye,
                              {40, 44, 56});
        if (_mesh) {
            if (!_stopped && _model.animations[_animation].length > 0) {
                _time += seconds * 1000;
                if (_renderer->setMeshVertices(_mesh, posed()))
                    _stopped = true;
            }
            gfx::DrawCall call;
            call.mesh = _mesh;
            call.indexCount = uint32_t(_model.triangles.size() * 3);
            call.texture = _textured && !_skin.empty() ? texture(_skin) : 0;
            call.state.cull = gfx::Cull::kNone;
            call.rgbSource = gfx::ColorSource::kLighting;
            call.ambientLight = {0.6f, 0.6f, 0.6f};
            call.directedLight = {0.5f, 0.5f, 0.5f};
            call.lightDirection = {0.4f, 0.8f, 0.45f};
            _renderer->draw(call);
        }
        if (words())
            say(about());
    }

private:
    std::vector<gfx::Vertex> posed() const {
        return modelVertices(_model, poseModel(_model, _animation, uint32_t(_time)));
    }

    void measure(const std::vector<gfx::Vertex> &vertices) {
        gfx::Vec3 low{0, 0, 0};
        gfx::Vec3 high{0, 0, 0};
        for (size_t i = 0; i < vertices.size(); ++i)
            for (size_t c = 0; c < 3; ++c) {
                low[c] = i ? std::min(low[c], vertices[i].pos[c]) : vertices[i].pos[c];
                high[c] = i ? std::max(high[c], vertices[i].pos[c]) : vertices[i].pos[c];
            }
        _radius = 0.001f;
        for (size_t c = 0; c < 3; ++c) {
            _middle[c] = (low[c] + high[c]) / 2;
            _radius = std::max(_radius, high[c] - low[c]);
        }
    }

    void reset() {
        _yaw = 0.6f;
        _pitch = 0.3f;
        _distance = _radius * 1.6f;
    }

    // A model doesn't name its skin; the worlds do, and it has its name.
    std::string findSkin() const {
        const std::string &model = file();
        const size_t from = model.rfind('/');
        if (from == std::string::npos || model.find('/') == from)
            return {};
        const std::string ending = model.substr(from, model.rfind('.') - from) + ".DTX";
        const std::string own = "SKINS/" + model.substr(model.find('/') + 1, from - model.find('/') - 1);
        for (const std::string &folder : {own, std::string("TEXTURES/PUTT"), std::string("SKINS/DECOS")})
            if (_context.files.has(folder + ending))
                return folder + ending;
        return {};
    }

    std::vector<std::string> about() const {
        if (!_error.empty())
            return {file(), _error};
        const ModelAnimation &animation = _model.animations[_animation];
        std::vector<std::string> lines = {
            file(),
            std::to_string(_model.triangles.size()) + " triangles, " + std::to_string(_model.wholeVertices) +
                " vertices, " + std::to_string(_model.nodes.size()) + " nodes, " +
                std::to_string(_model.simpler.size()) + " simpler shapes",
            "animation " + std::to_string(_animation + 1) + "/" + std::to_string(_model.animations.size()) + ": " +
                animation.name + ", " + std::to_string(animation.keys.size()) + " keys, " +
                std::to_string(animation.length) + " ms",
            _skin.empty() ? "no skin of its name" : "skin " + _skin};
        return lines;
    }

    Model _model;
    gfx::MeshId _mesh = 0;
    std::string _skin;
    std::string _error;
    size_t _animation = 0;
    float _time = 0; // milliseconds
    gfx::Vec3 _middle{};
    float _radius = 1;
    float _distance = 1;
    float _yaw = 0;
    float _pitch = 0;
    bool _stopped = false;
    bool _textured = true;
};

} // namespace

std::unique_ptr<Page> makeHolePage(ViewContext &context) {
    return std::make_unique<HolePage>(context);
}

std::unique_ptr<Page> makeModelPage(ViewContext &context) {
    return std::make_unique<ModelPage>(context);
}

} // namespace reluva::lithtech
