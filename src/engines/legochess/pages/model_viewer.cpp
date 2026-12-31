// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's models and captures, in 3D.

#include "audio/decode.h"
#include "engines/legochess/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <utility>

namespace reluva::legochess {

using namespace page;

namespace {

constexpr Color kSky = {90, 110, 140};
// The captures' 30 frames a second (0x410296), for the other animations too.
constexpr double kFrameMs = 33.333;

// How many frames are due by `nowMs`, where the next is due at `nextMs`;
// one after a wait too long for playing.
size_t framesDue(uint64_t nowMs, double &nextMs) {
    constexpr double kLongest = 500;
    const auto now = double(nowMs);
    if (now - nextMs > kLongest)
        nextMs = now;
    size_t due = 0;
    for (; nextMs <= now; nextMs += kFrameMs)
        due++;
    return due;
}

void sayNo3D(System &sys, Surface &screen, const Error &e) {
    fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
    font::drawText(screen, 4, 4, "The models need 3D rendering, which isn't available: " + e.message, kError);
    sys.updateScreen(screen);
}

// Text down a 3D page's left, over the picture.
class Lines {
public:
    explicit Lines(Surface &overlay) : _overlay(overlay) {
        std::fill(overlay.pixels.begin(), overlay.pixels.end(), uint8_t(0));
    }
    void add(const std::string &text, Color color) {
        if (_y < _overlay.h - kRowH) {
            fillRect(_overlay, 0, _y - 2, 8 + int(text.size()) * font::kAdvance, kRowH, {0, 0, 0});
            font::drawText(_overlay, 4, _y, text, color);
        }
        _y += kRowH;
    }

private:
    Surface &_overlay;
    int _y = 4;
};

} // namespace

ModelPage::ModelPage(System &sys, Surface &screen, const GameData &data) : _sys(sys), _screen(screen), _data(data) {
    for (const std::string &name : data.names()) {
        const std::string ending = endingOf(name);
        if (ending == ".msh")
            _models.push_back(stemOf(name));
        else if (ending == ".ani")
            _animationPaths[normalizeArchiveName(data.modelOf(name))].push_back(stemOf(name));
    }
}

void ModelPage::activate() {
    if (Error e = _sys.init3D(kViewerW, kViewerH, _renderer)) {
        _renderer = nullptr;
        sayNo3D(_sys, _screen, e);
        return;
    }
    _scene = std::make_unique<Scene>(*_renderer, _data);
    _overlay.create(kViewerW, kViewerH, PixelFormat::kRGBA32);
    show(_current);
}

void ModelPage::deactivate() {
    _scene.reset();
    _renderer = nullptr;
}

void ModelPage::show(size_t index) {
    _current = index;
    _error.clear();
    _scene->clear();
    if (Error e = _scene->add(_models[index]))
        _error = e.message;
    gfx::Vec3 lo{};
    gfx::Vec3 hi{};
    if (_scene->bounds(lo, hi))
        _orbit.frame(lo, hi);
    animate(0);
}

void ModelPage::animate(size_t animation) {
    _animation = {};
    _changes = {};
    _frame = 0;
    const auto found = _animationPaths.find(normalizeArchiveName(_models[_current]));
    if (found == _animationPaths.end() || !_scene->size())
        return;
    _currentAnimation = animation % found->second.size();
    const std::string &path = found->second[_currentAnimation];
    const Mesh &mesh = _scene->model(0).mesh;
    std::vector<uint8_t> data;
    Error e = _data.read(path + ".ani", data);
    if (!e)
        e = _animation.parse(data, mesh.parts.size());
    if (!e && !_data.read(path + ".mod", data))
        e = _changes.parse(data, mesh);
    if (e)
        _error = path + ": " + e.message;
    _scene->restore(0);
    showFrame(0);
}

void ModelPage::showFrame(size_t frame) {
    if (!_animation.frames())
        return;
    // The faces keep what earlier frames gave them: going back starts again.
    size_t from = _frame + 1;
    if (frame < from) {
        _scene->restore(0);
        from = 0;
    }
    for (size_t i = from; i <= frame && i < _changes.frames.size(); i++)
        _scene->change(0, _changes.frames[i]);
    _scene->pose(0, _animation.nodes(frame));
    _frame = frame;
    _orbit.center = gfx::transformPoint(toRenderer(), _animation.bounds(frame).center);
}

void ModelPage::handleEvent(const Event &ev) {
    if (!_renderer || _orbit.handle(ev) || ev.type != EventType::kKeyDown)
        return;
    const size_t next = step(_current, _models.size(), ev.key);
    const size_t frames = _animation.frames();
    if (next != _current) {
        show(next);
    } else if (ev.key == 'a') {
        animate(_currentAnimation + 1);
    } else if (ev.key == 'i') {
        _showInfo = !_showInfo;
    } else if (ev.key == ' ') {
        _held = !_held;
    } else if (frames && (ev.key == ',' || ev.key == '.')) {
        _held = true;
        showFrame((_frame + (ev.key == '.' ? 1 : frames - 1)) % frames);
    }
}

void ModelPage::update(uint64_t nowMs) {
    if (!_renderer)
        return;
    const size_t due = framesDue(nowMs, _nextFrameMs);
    if (_animation.frames() && !_held && due)
        showFrame((_frame + due) % _animation.frames());
    gfx::Vec3 eye{};
    const gfx::Mat4 view = _orbit.viewProj(kViewerW, kViewerH, eye);
    _renderer->beginFrame(view, eye, kSky);
    _scene->draw(eye);

    Lines lines(_overlay);
    lines.add(_models[_current] + "  (" + std::to_string(_current + 1) + " of " + std::to_string(_models.size()) + ")",
              kText);
    if (!_error.empty())
        lines.add(_error, kError);
    if (_showInfo) {
        if (_scene->size())
            lines.add(std::to_string(_scene->model(0).mesh.parts.size()) + " parts, " +
                          std::to_string(_scene->triangles()) + " triangles",
                      kText);
        if (_animation.frames()) {
            const std::vector<std::string> &paths = _animationPaths[normalizeArchiveName(_models[_current])];
            lines.add(paths[_currentAnimation] + ".ani  (" + std::to_string(_currentAnimation + 1) + " of " +
                          std::to_string(paths.size()) + ")  frame " + std::to_string(_frame + 1) + " of " +
                          std::to_string(_animation.frames()),
                      kText);
        }
        for (const std::string &missing : _scene->missing())
            lines.add(missing, kError);
        drawKeys(_overlay, "Up/Down: model  A: animation  Space: hold  ,/.: frame  Drag, wheel: turn, nearer  I: hide");
    }
    _renderer->endFrame(&_overlay);
}

CapturePage::CapturePage(System &sys, Surface &screen, const GameData &data, audio::Mixer *mixer)
    : _sys(sys), _screen(screen), _data(data), _mixer(mixer) {
    // One folder has a second .cam, which the program doesn't ask for.
    for (const std::string &name : data.names())
        if (name.ends_with("/cut.cam"))
            _folders.push_back(folderOf(name));
}

void CapturePage::activate() {
    if (Error e = _sys.init3D(kViewerW, kViewerH, _renderer)) {
        _renderer = nullptr;
        sayNo3D(_sys, _screen, e);
        return;
    }
    _scene = std::make_unique<Scene>(*_renderer, _data);
    _overlay.create(kViewerW, kViewerH, PixelFormat::kRGBA32);
    show(_current);
}

void CapturePage::deactivate() {
    if (_mixer)
        for (const auto &[number, sound] : _playing)
            _mixer->stop(sound);
    _playing.clear();
    _actors.clear();
    _scene.reset();
    _renderer = nullptr;
}

void CapturePage::show(size_t index) {
    if (_mixer)
        for (const auto &[number, sound] : _playing)
            _mixer->stop(sound);
    _playing.clear();
    _current = index;
    _scene->clear();
    _faults.clear();
    _actors.clear();
    _camera = {};
    _cues = {};
    _names = {};
    _frame = 0;
    const std::string &folder = _folders[index];
    std::vector<uint8_t> data;
    const auto read = [&](const std::string &name, auto &into) {
        Error e = _data.read(folder + name, data);
        if (!e)
            e = into.parse(data);
        if (e)
            _faults.push_back(name + ": " + e.message);
    };
    read("cut.cam", _camera);
    read("cut.sfx", _cues);
    read("SFX.Pal", _names);
    if (Error e = _data.read(folder + "cut.obj", data))
        _faults.push_back(e.message);
    for (const std::string &object : parseObjectList(data)) {
        if (Error e = _scene->add(folder + object)) {
            _faults.push_back(e.message);
            continue;
        }
        Actor actor;
        actor.model = _scene->size() - 1;
        const Mesh &mesh = _scene->model(actor.model).mesh;
        Error e;
        if (!_data.read(folder + object + ".ani", data))
            e = actor.animation.parse(data, mesh.parts.size());
        if (!e && !_data.read(folder + object + ".mod", data))
            e = actor.changes.parse(data, mesh);
        if (e)
            _faults.push_back(object + ": " + e.message);
        _actors.push_back(std::move(actor));
    }
    showFrame(0);
    playCue(0);
    gfx::Vec3 lo{};
    gfx::Vec3 hi{};
    if (_scene->bounds(lo, hi))
        _orbit.frame(lo, hi);
}

void CapturePage::showFrame(size_t frame) {
    const bool back = frame <= _frame;
    for (const Actor &actor : _actors) {
        if (back)
            _scene->restore(actor.model);
        for (size_t i = back ? 0 : _frame + 1; i <= frame && i < actor.changes.frames.size(); i++)
            _scene->change(actor.model, actor.changes.frames[i]);
        if (const size_t frames = actor.animation.frames())
            _scene->pose(actor.model, actor.animation.nodes(std::min(frame, frames - 1)));
    }
    _frame = frame;
}

void CapturePage::playCue(size_t frame) {
    if (!_mixer || frame >= _cues.frames.size())
        return;
    const SoundCues::Cue &cue = _cues.frames[frame];
    using Action = SoundCues::Action;
    if (cue.action == Action::kNone)
        return;
    audio::SoundHandle &handle = _playing[cue.sound];
    const int volume = cue.volume * audio::kMaxVolume / 255;
    if (cue.action == Action::kVolume) {
        _mixer->setVolume(handle, volume);
        return;
    }
    _mixer->stop(handle);
    const SoundNames::Sound *name = _names.find(cue.sound);
    std::vector<uint8_t> data;
    auto sound = std::make_shared<audio::Sound>();
    if (cue.action == Action::kStop || !name || _data.read(_data.soundPath(*name), data) ||
        audio::decodeSound(data, *sound))
        return;
    handle = _mixer->play(sound, audio::SoundType::kEffects, volume, 0, cue.action == Action::kLoop);
}

void CapturePage::handleEvent(const Event &ev) {
    if (!_renderer || (_ownCamera && _orbit.handle(ev)) || ev.type != EventType::kKeyDown)
        return;
    const size_t next = step(_current, _folders.size(), ev.key);
    const size_t frames = _camera.frames.size();
    if (next != _current || ev.key == 'r') {
        show(next);
    } else if (ev.key == 'c') {
        _ownCamera = !_ownCamera;
    } else if (ev.key == 'i') {
        _showInfo = !_showInfo;
    } else if (ev.key == ' ') {
        _held = !_held;
    } else if (frames && (ev.key == ',' || ev.key == '.')) {
        _held = true;
        showFrame((_frame + (ev.key == '.' ? 1 : frames - 1)) % frames);
    }
}

void CapturePage::update(uint64_t nowMs) {
    if (!_renderer)
        return;
    const size_t frames = _camera.frames.size();
    for (size_t due = framesDue(nowMs, _nextFrameMs); due && !_held && _frame + 1 < frames; due--) {
        showFrame(_frame + 1);
        playCue(_frame);
    }
    gfx::Vec3 eye{};
    const gfx::Mat4 view = _ownCamera || !frames ? _orbit.viewProj(kViewerW, kViewerH, eye)
                                                 : cameraView(_camera.frames[_frame], kViewerW, kViewerH, eye);
    _renderer->beginFrame(view, eye, kSky);
    _scene->draw(eye);

    Lines lines(_overlay);
    lines.add(_folders[_current] + "  (" + std::to_string(_current + 1) + " of " + std::to_string(_folders.size()) +
                  ")  frame " + std::to_string(_frame + 1) + " of " + std::to_string(frames),
              kText);
    if (_showInfo) {
        lines.add(std::to_string(_actors.size()) + " models, " + std::to_string(_scene->triangles()) + " triangles",
                  kText);
        for (const std::string &fault : _faults)
            lines.add(fault, kError);
        for (const std::string &missing : _scene->missing())
            lines.add(missing, kError);
        drawKeys(_overlay,
                 "Up/Down: capture  Space: hold  ,/.: frame  R: again  C: the game's camera or yours  I: hide");
    }
    _renderer->endFrame(&_overlay);
}

} // namespace reluva::legochess
