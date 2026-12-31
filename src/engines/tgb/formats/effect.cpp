// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/formats/effect.h"

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <utility>

namespace reluva::tgb {

namespace {

// Reads an effect's parts, in the order the program writes them. Once
// something is wrong `error` says what, and stays.
class EffectReader {
public:
    explicit EffectReader(const std::vector<uint8_t> &file) : _in(file) {}

    Error read(Effect &effect) {
        const uint32_t start = _in.readUint32LE();
        if (start != 1)
            wrong("Not a particle effect");
        readObject();
        part(tagLE('2', 'D', 'P', 'F'), 2, "effect");
        readGraphs(effect.graphs);
        flag(); // whether it's shown
        const uint32_t emitters = _in.readUint32LE();
        for (uint32_t n = 0; n < emitters && !_wrong; n++)
            readEmitter(effect.emitters.emplace_back());
        skip(7); // whether it was playing when saved, for how long, and whether it was being stopped
        effect.ending = Effect::Ending(oneOf(4));
        effect.life = number();
        checkEnd();
        if (!_wrong && _in.pos() != _in.size())
            wrong("The effect goes on past its end");
        return _wrong ? Error::fail(_message) : Error::success();
    }

private:
    void wrong(const std::string &message) {
        if (!_wrong)
            _message = message;
        _wrong = true;
    }

    // To be called after reading values: they are 0 past the end.
    void checkEnd() {
        if (_in.err())
            wrong("The effect is cut short");
    }

    void skip(uint32_t bytes) {
        if (!_in.skip(bytes))
            wrong("The effect is cut short");
    }

    float number() { return std::bit_cast<float>(_in.readUint32LE()); }
    bool flag() { return _in.readByte() != 0; }
    std::string text() { return _in.readFixedString(_in.readByte()); }

    void part(uint32_t letters, uint32_t version, const char *what) {
        const uint32_t found = _in.readUint32LE();
        const uint32_t foundVersion = _in.readUint32LE();
        if (found != letters || foundVersion != version)
            wrong(std::string("The effect's ") + what + " isn't of version " + std::to_string(version));
    }

    // What every object of a room has. The room's script sets it all
    // again, so none is kept.
    void readObject() {
        part(tagLE('2', 'D', 'S', 'O'), 11, "object");
        skip(87);
        part(tagLE('2', 'D', 'P', 'M'), 5, "physics");
        const uint32_t corners = _in.readUint32LE();
        constexpr uint32_t kMostCorners = 1024;
        if (corners > kMostCorners)
            wrong("The effect's physics are damaged");
        skip(_wrong ? 0 : 141 + corners * 8);
        text(); // a material's name
        if (flag())
            wrong("The effect is fixed to another object, which isn't supported");
        checkEnd();
    }

    void readGraphs(std::vector<Graph> &graphs) {
        const uint32_t count = _in.readUint32LE();
        for (uint32_t n = 0; n < count && !_wrong; n++) {
            Graph &graph = graphs.emplace_back();
            graph.name = text();
            part(tagLE('2', 'D', 'G', 'F'), 2, "graph");
            for (float *value :
                 {&graph.repeats, &graph.scale, &graph.longest, &graph.least, &graph.greatest, &graph.normal})
                *value = number();
            const uint32_t points = _in.readUint32LE();
            for (uint32_t k = 0; k < points && !_in.err(); k++) {
                const float time = number();
                graph.points.push_back({time, number()});
            }
            checkEnd();
        }
        if (flag())
            text(); // the graph that was chosen in the editor
        checkEnd();
    }

    void readEmitter(Emitter &emitter) {
        part(tagLE('2', 'D', 'P', 'E'), 3, "emitter");
        readGraphs(emitter.graphs);
        emitter.name = text();
        skip(37); // a particle's corners, worked out from the pivot, and the emitter's age
        emitter.fixedAspect = flag();
        skip(8); // the fixed force's direction, worked out from its angle
        emitter.forceAngle = number();
        emitter.turned = Emitter::Turned(oneOf(3));
        emitter.alignedAngle = number();
        emitter.keepAligned = flag();
        emitter.randomAngle = number();
        emitter.randomArc = number();
        emitter.fixedAngle = number();
        emitter.shape = Emitter::Shape(oneOf(4));
        emitter.pivotX = number();
        emitter.pivotY = number();
        for (bool *value : {&emitter.usesEffectEmission, &emitter.turnsWithEmission, &emitter.intense, &emitter.single,
                            &emitter.movesWithEmitter, &emitter.turnsWithEmitter, &emitter.firstInFront})
            *value = flag();
        flag(); // written a second time: it's the last byte of the 37
        emitter.blended = flag();
        emitter.blendSource = _in.readUint32LE();
        emitter.blendTarget = _in.readUint32LE();
        flag(); // whether it's shown
        emitter.animated = flag();
        if (emitter.animated)
            wrong("The effect's particles are animated, which isn't supported");
        emitter.picture = text();
        emitter.frame = _in.readUint32LE();
        if (_in.readUint32LE() != 0)
            wrong("The effect was saved with particles in the air, which isn't supported");
        checkEnd();
    }

    uint32_t oneOf(uint32_t count) {
        const uint32_t value = _in.readUint32LE();
        if (value >= count)
            wrong("The effect is damaged");
        return value < count ? value : 0;
    }

    MemoryReadStream _in;
    bool _wrong = false;
    std::string _message;
};

std::string written(float value) {
    std::array<char, 32> text;
    std::snprintf(text.data(), text.size(), "%.6g", double(value));
    return text.data();
}

void listGraphs(const std::vector<Graph> &graphs, std::vector<std::string> &lines) {
    for (const Graph &graph : graphs) {
        std::string line = "  " + graph.name + ", " + written(graph.least) + " to " + written(graph.greatest) + ":";
        for (const Graph::Point &point : graph.points)
            line += " (" + written(point.time) + ", " + written(point.value) + ")";
        lines.push_back(std::move(line));
    }
}

} // namespace

float Graph::at(float time) const {
    if (points.empty())
        return normal;
    // Over its longest time it runs `repeats` times (0x4eab42).
    constexpr float kEnd = 0.0001f;
    const float run = std::fmod(std::clamp(time, 0.0f, longest) * repeats, longest + kEnd);
    const auto next =
        std::find_if(points.begin(), points.end(), [run](const Point &point) { return point.time >= run; });
    if (next == points.end())
        return points.back().value * scale;
    if (next == points.begin() || next->time == run)
        return next->value * scale;
    const Point &before = *(next - 1);
    const float part = (run - before.time) / (next->time - before.time);
    return (before.value * (1 - part) + next->value * part) * scale;
}

Error Effect::read(const std::vector<uint8_t> &file) {
    *this = {};
    const Error result = EffectReader(file).read(*this);
    if (result)
        *this = {};
    return result;
}

std::vector<std::string> listEffect(const Effect &effect) {
    constexpr std::array<const char *, 3> kTurned = {"aligned", "fixed", "random"};
    constexpr std::array<const char *, 4> kShapes = {"a point", "a line across", "a line down", "an area"};
    constexpr std::array<const char *, 4> kEndings = {"never", "starts again", "is deleted", "stops"};
    std::vector<std::string> lines = {
        std::string("Ending: ") + kEndings[size_t(effect.ending)] +
            (effect.ending == Effect::Ending::kNever ? "" : " after " + written(effect.life)),
        "The whole effect (time, value):"};
    listGraphs(effect.graphs, lines);
    for (const Emitter &emitter : effect.emitters) {
        lines.push_back(
            "Emitter " + emitter.name + ": picture " + emitter.picture + " frame " + std::to_string(emitter.frame) +
            ", from " + kShapes[size_t(emitter.shape)] + ", turned " + kTurned[size_t(emitter.turned)] +
            (emitter.fixedAspect ? ", as high as wide" : "") + (emitter.intense ? ", intense" : "") +
            (emitter.blended
                 ? ", blended " + std::to_string(emitter.blendSource) + " " + std::to_string(emitter.blendTarget)
                 : ""));
        listGraphs(emitter.graphs, lines);
    }
    return lines;
}

} // namespace reluva::tgb
