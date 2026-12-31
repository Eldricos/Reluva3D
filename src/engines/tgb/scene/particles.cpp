// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/scene/particles.h"

#include "common/maths.h"
#include "engines/tgb/scene/image_map.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace reluva::tgb {

namespace {

// For an effect without the graph, one that is `otherwise` at any time.
const Graph *graphOf(const std::vector<Graph> &graphs, std::string_view name, float otherwise = 0) {
    static const Graph kNothing;
    static const Graph kWhole = [] {
        Graph graph;
        graph.normal = 1;
        return graph;
    }();
    const auto found = std::find_if(graphs.begin(), graphs.end(), [name](const Graph &g) { return g.name == name; });
    if (found != graphs.end())
        return &*found;
    return otherwise != 0 ? &kWhole : &kNothing;
}

float held(float value, const Graph &graph) {
    return std::clamp(value, std::min(graph.least, graph.greatest), graph.greatest);
}

bool isZero(const Graph &graph) {
    return std::all_of(graph.points.begin(), graph.points.end(), [](const Graph::Point &p) { return p.value == 0; });
}

} // namespace

ParticleStream::ParticleStream(const Effect &effect, const Emitter &emitter, std::function<float()> random)
    : _emitter(emitter), _random(std::move(random)) {
    const auto own = [&](const std::string &name) { return graphOf(emitter.graphs, name); };
    const auto range = [&](const std::string &name) {
        return Range{own(name + "_base"), own(name + "_var"), graphOf(effect.graphs, name + "_scale", 1)};
    };
    _life = range("particlelife");
    _quantity = range("quantity");
    _width = range("sizex");
    _height = range("sizey");
    _speed = range("speed");
    const std::vector<Graph> &emission = emitter.usesEffectEmission ? effect.graphs : emitter.graphs;
    const auto emitted = [&](const std::string &name) {
        return Range{graphOf(emission, name + "_base"), graphOf(emission, name + "_var"), nullptr};
    };
    _force = emitted("emissionforce");
    _angle = emitted("emissionangle");
    _arc = emitted("emissionarc");
    const auto overLife = [&](const std::string &name) { return graphOf(emitter.graphs, name + "_life", 1); };
    _widthOverLife = overLife("sizex");
    _heightOverLife = overLife("sizey");
    _speedOverLife = overLife("speed");
    _red = overLife("red");
    _green = overLife("green");
    _blue = overLife("blue");
    _visibility = overLife("visibility");
    _effectVisibility = graphOf(effect.graphs, "visibility_scale", 1);
}

float ParticleStream::between(float from, float to) {
    return from + (to - from) * _random();
}

float ParticleStream::pick(const Range &range, float effectAge) {
    const float half = range.spread->at(effectAge) / 2;
    const float picked = range.base->at(effectAge) + between(-half, half);
    return held(range.share ? picked * range.share->at(effectAge) : picked, *range.base);
}

ParticleStream::Particle ParticleStream::make(float effectAge, Spot place) {
    constexpr float kRadian = 180 / 3.14159265358979f;
    Particle particle;
    particle.place = place;
    particle.life = pick(_life, effectAge);
    particle.fullSize.x = pick(_width, effectAge);
    particle.fullSize.y = _emitter.fixedAspect ? particle.fullSize.x : pick(_height, effectAge);
    particle.fullSpeed = pick(_speed, effectAge);
    const float force = pick(_force, effectAge);
    const float middle = pick(_angle, effectAge);
    const float half = pick(_arc, effectAge) / 2;
    // Clockwise from straight up.
    const float angle = between(middle - half, middle + half) / kRadian;
    particle.speed = {maths::sin(angle) * force, -maths::cos(angle) * force};
    update(particle, 0);
    return particle;
}

void ParticleStream::update(Particle &particle, float seconds) const {
    const float part = particle.life > 0 ? particle.age / particle.life : 0;
    particle.size.x = held(_widthOverLife->at(part) * particle.fullSize.x, *_width.base);
    particle.size.y =
        _emitter.fixedAspect ? particle.size.x : held(_heightOverLife->at(part) * particle.fullSize.y, *_height.base);
    const auto level = [](float value) { return uint8_t(std::clamp(value, 0.0f, 1.0f) * 255 + 0.5f); };
    particle.colour = {level(_red->at(part)), level(_green->at(part)), level(_blue->at(part)),
                       level(_visibility->at(part) * _effectVisibility->at(part))};
    const float speed = held(_speedOverLife->at(part) * particle.fullSpeed, *_speed.base);
    particle.place.x += particle.speed.x * speed * seconds;
    particle.place.y += particle.speed.y * speed * seconds;
}

// By the program's own way (0x4f8b22).
void ParticleStream::advance(float seconds, float effectAge, bool makesMore, Spot place) {
    for (Particle &particle : _particles)
        particle.age += seconds;
    std::erase_if(_particles, [](const Particle &particle) { return particle.age > particle.life; });
    for (Particle &particle : _particles)
        update(particle, seconds);
    if (!makesMore)
        return;
    _waiting += seconds;
    const float quantity = pick(_quantity, effectAge);
    const float count = std::floor(_waiting * quantity);
    if (count < 1)
        return;
    _waiting = std::max(0.0f, _waiting - count / quantity);
    for (int n = 0; n < int(count); n++)
        _particles.push_back(make(effectAge, place));
}

void ParticleStream::clear() {
    _particles.clear();
    restart();
}

std::string unsupportedPart(const Effect &effect, const Emitter &emitter) {
    if (emitter.turned != Emitter::Turned::kFixed || emitter.fixedAngle != 0)
        return "turned particles";
    if (emitter.shape != Emitter::Shape::kPoint)
        return "particles that don't come from a point";
    if (emitter.single || emitter.movesWithEmitter || emitter.turnsWithEmission)
        return "particles that go with their emitter";
    if (emitter.pivotX != 0.5f || emitter.pivotY != 0.5f)
        return "particles that aren't around their place";
    if (emitter.intense || !emitter.blended || emitter.firstInFront)
        return "another way of drawing";
    for (const char *const name : {"spin", "fixedforce", "randommotion"})
        for (const char *const part : {"_base", "_var"})
            if (!isZero(*graphOf(emitter.graphs, std::string(name) + part)))
                return name;
    return effect.ending == Effect::Ending::kNever ? "" : "an effect that ends";
}

void ParticleEffect::describe(Fields &fields) {
    SceneObject::describe(fields);
    fields.add(
        "effectFile",
        {[](const Object &o, std::string_view) { return static_cast<const ParticleEffect &>(o)._file; },
         [](Object &o, std::string_view, const std::string &value) { static_cast<ParticleEffect &>(o).load(value); }});
}

bool ParticleEffect::load(const std::string &name) {
    _file = machine().expandPath(name);
    _streams.clear();
    _isPlaying = false;
    const auto file = machine().files().read(_file);
    auto effect = std::make_unique<Effect>();
    const Error error = file ? effect->read({file->begin(), file->end()}) : Error::success();
    if (!file || error) {
        machine().log(Machine::Tone::kWarning, "t2dParticleEffect::loadEffect() - Could not Open File '" + _file +
                                                   "' for Effect Load." + (error ? " " + error.message : ""));
        return false;
    }
    _effect = std::move(effect);
    const auto random = [&machine = machine()] {
        return float(double(machine.nextRandom()) / std::numeric_limits<int32_t>::max());
    };
    for (const Emitter &emitter : _effect->emitters) {
        if (const std::string part = unsupportedPart(*_effect, emitter); !part.empty())
            machine().log(Machine::Tone::kWarning, _file + ": " + emitter.name + " has " + part + ", not supported");
        _streams.emplace_back(*_effect, emitter, random);
    }
    return true;
}

bool ParticleEffect::play(bool restarts) {
    if (_streams.empty() || !scene()) {
        machine().log(Machine::Tone::kWarning, _streams.empty()
                                                   ? "t2dParticleEffect::playEffect() - Cannot Play; no emitters!"
                                                   : "t2dParticleEffect::playEffect() - Cannot Play; not in a scene!");
        return false;
    }
    for (ParticleStream &stream : _streams)
        if (restarts)
            stream.clear();
        else
            stream.restart();
    _age = 0;
    _isPlaying = true;
    _isStopping = false;
    return true;
}

void ParticleEffect::stop(bool lets) {
    if (lets)
        _isStopping = true;
    else if (_isPlaying)
        end();
}

void ParticleEffect::end() {
    for (ParticleStream &stream : _streams)
        stream.clear();
    _age = 0;
    _isPlaying = false;
    _isStopping = false;
    machine().callMethod(*this, "onStopEffect", {});
}

void ParticleEffect::advance(float seconds) {
    SceneObject::advance(seconds);
    if (!_isPlaying)
        return;
    _age += seconds;
    bool isEmpty = true;
    for (ParticleStream &stream : _streams) {
        stream.advance(seconds, _age, !_isStopping, placement().middle);
        isEmpty = isEmpty && stream.particles().empty();
    }
    if (_isStopping && isEmpty)
        end();
}

void ParticleEffect::draw(const SceneView &view) const {
    for (size_t n = 0; n < _streams.size(); n++) {
        const Emitter &emitter = _effect->emitters[n];
        const ImageMap *const map = findImageMap(machine(), emitter.picture);
        if (!map)
            continue;
        const ImageMap::Frame frame = map->frame(machine(), view.resources, emitter.frame);
        if (!frame.picture)
            continue;
        for (const ParticleStream::Particle &particle : _streams[n].particles()) {
            const Placement placement{particle.place, particle.size};
            view.painter.quad(*frame.picture, frame.part, view.camera.toScreen(view.window, placement),
                              particle.colour);
        }
    }
}

void addParticles(Interface &interface) {
    interface.addClass<ParticleEffect>("t2dParticleEffect", "t2dSceneObject");
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(ParticleEffect &, const Arguments &)> &run) {
        interface.addMethod<ParticleEffect>("t2dParticleEffect", name, least, most, run);
    };
    add("loadEffect", 1, 1, [](ParticleEffect &o, const Arguments &a) -> Answer { return o.load(a[0]); });
    add("playEffect", 0, 1,
        [](ParticleEffect &o, const Arguments &a) -> Answer { return o.play(a.empty() || textTruth(a[0])); });
    // Whether the effect is deleted too, the second, isn't looked at: the game never asks for it.
    add("stopEffect", 0, 2, [](ParticleEffect &o, const Arguments &a) -> Answer {
        o.stop(a.empty() || textTruth(a[0]));
        return {};
    });
}

} // namespace reluva::tgb
