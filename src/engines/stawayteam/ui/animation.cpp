// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/ui/animation.h"
#include "engines/stawayteam/ui/blend.h"

#include "common/text.h"
#include "engines/stawayteam/formats/binary_object.h"
#include "engines/stawayteam/formats/frame.h"
#include "engines/stawayteam/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace reluva::stawayteam {

namespace {

// The unnamed number after Always Visible: the index among the model's
// sequences of the one drawn after this, -1 for none; one that's Editor
// Only is passed over to the one after it (0x50f810, the six such in the
// game's models all editors' handles).
std::string nextInChain(const BinaryObject &model, const TextObject &sequence) {
    const auto indexAfter = [](const TextObject &o) {
        bool seen = false;
        for (const TextField &f : o.fields) {
            if (f.key == "Always Visible" || f.key == "Load/Always Visible")
                seen = true;
            else if (seen && f.key.empty())
                return std::atol(f.value.c_str());
        }
        return -1L;
    };
    long at = indexAfter(sequence);
    // Each step goes further on, so a chain can't come round on itself.
    for (size_t steps = 0; at >= 0 && size_t(at) < model.sequences.size() && steps < model.sequences.size(); ++steps) {
        const NamedSequence &s = model.sequences[size_t(at)];
        if (!s.sequence || s.sequence->object.integer("Editor Only").value_or(0) == 0)
            return s.name;
        at = indexAfter(s.sequence->object);
    }
    return "";
}

} // namespace

Error Animation::load(const Archive &data, const std::string &name, const std::string &sequence) {
    if (sequence.empty())
        return loadFile(data, "Cache/Sequences/" + name + ".seq16");
    return loadFrom(data, "Cache/Models/" + name + ".mdl16", sequence);
}

Error Animation::loadFile(const Archive &data, const std::string &path) {
    return loadFrom(data, path, "");
}

Error Animation::loadFrom(const Archive &data, const std::string &path, const std::string &sequence) {
    std::vector<uint8_t> bytes;
    if (Error err = data.read(path, bytes))
        return err;
    BinaryObject object;
    if (Error err = readBinaryObject(bytes.data(), bytes.size(), "", object))
        return Error::fail(path + ": " + err.message);
    const BinaryObject *seq = &object;
    if (!sequence.empty()) {
        seq = nullptr;
        // Whatever its case: Mission 13 lays its hostages out playing "dead",
        // the officers' models naming it "Dead", and the original shows them
        // lying (inferred).
        for (const NamedSequence &s : object.sequences)
            if (s.name == sequence && s.sequence)
                seq = s.sequence.get();
        for (const NamedSequence &s : object.sequences)
            if (!seq && text::equalsIgnoreCase(s.name, sequence) && s.sequence)
                seq = s.sequence.get();
        if (!seq)
            return Error::fail(path + " has no " + sequence);
    }
    if (!seq->sequence)
        return Error::fail(path + ": not a sequence");
    next = nextInChain(object, seq->object);
    fps = float(seq->object.number("Frames Per Second").value_or(15.0));
    onGround = seq->object.integer("Render On Ground").value_or(0) != 0;
    shadow = seq->object.integer("Is Shadow").value_or(0) != 0;
    sortingY = int(seq->object.integer("Sorting Y Offset").value_or(0));
    cuts.clear();
    if (const TextObject *lines = seq->object.object("Cutting Lines"))
        for (const TextField *c : lines->items())
            if (c->object)
                cuts.push_back({int(c->object->integer("Cut Offset").value_or(0)),
                                int(c->object->integer("Strip Sorting Y Offset").value_or(0))});
    // A rotation sequence keeps each direction's frames together, the
    // first direction's first (formats/binary-object.md).
    frames.clear();
    for (const auto &frame : seq->sequence->frames)
        frames.push_back(frame ? Picture{frameImage(*frame), frame->originX, frame->originY, frame->hits} : Picture{});
    moves = seq->sequence->frameExtra;
    // Its Trigger, an action for each of a direction's frames: the walks'
    // footsteps, a CAddFootstepNoiseAction in the footstep's action or
    // a noise action of their own.
    noises.clear();
    if (const TextObject *triggers = seq->object.object("Trigger")) {
        int frame = 0;
        for (const TextField *t : triggers->items()) {
            const TextObject *action = t->object ? t->object->object("Action") : nullptr;
            std::string sound;
            if (action && action->object("Footstep Noise")) {
                if (const TextField *s = action->field("Default Sound"); s && s->value != "!None.ogg")
                    sound = s->value;
                action = action->object("Footstep Noise");
            }
            if (action && action->number("Radius")) {
                Noise n;
                n.frame = frame;
                n.radius = float(action->number("Radius").value_or(0.0));
                n.age = float(action->number("Age").value_or(1.0));
                if (const TextField *a = action->field("Attribute"))
                    n.attribute = a->value;
                n.sound = sound;
                noises.push_back(n);
            }
            ++frame;
        }
    }
    const long count = seq->object.integer("Num Rotations").value_or(1);
    rotations = count > 0 && frames.size() % size_t(count) == 0 ? int(count) : 1;
    rotationOffset = float(seq->object.number("Rotational Offset").value_or(0.0));
    rotationRange = float(seq->object.number("Rotational Range").value_or(rotationRange));
    return Error::success();
}

const Animation::Picture *Animation::frame(int frame, int direction) const {
    const int per = perDirection();
    if (per == 0)
        return nullptr;
    const int d = ((direction % rotations) + rotations) % rotations;
    const Picture &p = frames[size_t(d * per + ((frame % per) + per) % per)];
    return p.image.w ? &p : nullptr;
}

const Animation::Picture *Animation::at(uint64_t ms, int offset, int direction) const {
    return frame(int(uint64_t(double(ms) * fps / 1000.0) % 1000000) + offset, direction);
}

float Animation::cycleDistance(int direction) const {
    const int per = perDirection();
    if (per == 0 || moves.size() != frames.size())
        return 0.0f;
    const int d = ((direction % rotations) + rotations) % rotations;
    const auto &m = moves[size_t(d * per)];
    return std::hypot(float(m[0]), float(m[1]));
}

bool Animation::cycleWay(int direction, float &x, float &y) const {
    const float length = cycleDistance(direction);
    if (length <= 0.0f)
        return false;
    const auto &m = moves[size_t(((direction % rotations) + rotations) % rotations * perDirection())];
    // The frames count across leftward (the Generic Male Body's walk going
    // left is 26 across), down as the map does.
    x = -float(m[0]) / length;
    y = float(m[1]) / length;
    return true;
}

float Animation::distanceAt(int direction, float frame) const {
    const int per = perDirection();
    const int d = ((direction % rotations) + rotations) % rotations;
    const auto along = [&](int k) {
        if (k <= 0)
            return 0.0f;
        if (k >= per)
            return cycleDistance(direction);
        const auto &m = moves[size_t(d * per + k)];
        return std::hypot(float(m[0]), float(m[1]));
    };
    const int k = std::clamp(int(frame), 0, per - 1);
    const float t = std::clamp(frame - float(k), 0.0f, 1.0f);
    return along(k) + (along(k + 1) - along(k)) * t;
}

float Animation::frameAt(int direction, float distance) const {
    const int per = perDirection();
    if (per == 0 || cycleDistance(direction) <= 0.0f)
        return 0.0f;
    for (int k = 0; k < per; ++k) {
        const float a = distanceAt(direction, float(k));
        const float b = distanceAt(direction, float(k + 1));
        if (distance < b || k == per - 1)
            return float(k) + (b > a ? std::clamp((distance - a) / (b - a), 0.0f, 1.0f) : 0.0f);
    }
    return 0.0f;
}

float Animation::walk(int direction, float &travelled, float seconds, float rate, float limit, float &used) const {
    const float cycle = cycleDistance(direction);
    const int per = perDirection();
    if (cycle <= 0.0f || per == 0 || rate <= 0.0f)
        return -1.0f;
    // Whole cycles count the cycle's distance each (0x5511d0).
    const auto total = [&](float frame) {
        const float cycles = std::floor(frame / float(per));
        return cycles * cycle + distanceAt(direction, frame - cycles * float(per));
    };
    const float from = frameAt(direction, travelled);
    const float start = total(from);
    float gone = total(from + seconds * rate) - start;
    used = seconds;
    if (gone > limit) {
        // As far as the limit: the frame it's reached at, and the time.
        gone = limit;
        const float at = start + limit;
        const float cycles = std::floor(at / cycle);
        const float frame = cycles * float(per) + frameAt(direction, at - cycles * cycle);
        used = std::clamp((frame - from) / rate, 0.0f, seconds);
    }
    travelled = std::fmod(travelled + gone, cycle);
    return gone;
}

int Animation::direction(float radians) const {
    const float turn = 6.28318531f;
    float a = std::fmod(radians, turn);
    if (a < 0)
        a += turn;
    return int(std::lround(a / turn * float(rotations))) % rotations;
}

image::Image cachePicture(const Archive &data, const std::string &name) {
    std::vector<uint8_t> bytes;
    Frame frame;
    if (data.read("Cache/" + name + ".frm16", bytes) || readFrame(bytes.data(), bytes.size(), frame))
        return {};
    return frameImage(frame);
}

void blitBy(Surface &screen, const Animation::Picture *p, int x, int y, float brightness, int opacity, int clipLeft,
            int clipRight) {
    if (!p)
        return;
    image::Image dim;
    if (brightness < 1.0f)
        dim = dimmed(p->image, brightness);
    const image::Image &whole = brightness < 1.0f ? dim : p->image;
    const int left = x - p->originX;
    const int from = int(std::clamp(int64_t(clipLeft) - left, int64_t(0), int64_t(whole.w)));
    const int to = int(std::clamp(int64_t(clipRight) - left, int64_t(0), int64_t(whole.w)));
    if (from == 0 && to == whole.w) {
        blit16(screen, whole, left, y - p->originY, opacity);
        return;
    }
    if (from >= to)
        return;
    image::Image part;
    part.w = to - from;
    part.h = whole.h;
    part.rgba.resize(size_t(part.w) * size_t(part.h) * 4);
    for (int row = 0; row < whole.h; ++row)
        std::memcpy(part.pixel(0, row), whole.pixel(from, row), size_t(part.w) * 4);
    blit16(screen, part, left + from, y - p->originY, opacity);
}

Animation::Picture warped(const Animation::Picture &p, const image::Image &noise, float amount) {
    Animation::Picture out = p;
    if (noise.w <= 0 || noise.h <= 0)
        return out;
    // Blended in 16 bits by the amount's 255ths (0x564d45); from 1 it's all
    // noise (0x564ee0). The noise is laid from the picture's origin
    // (0x564c07).
    const int all = std::clamp(int(std::lround(amount * 255.0f)), 0, 255);
    if (amount < 1.0f && (all >> 2) == 0)
        return out;
    for (int y = 0; y < out.image.h; ++y)
        for (int x = 0; x < out.image.w; ++x) {
            uint8_t *c = out.image.pixel(x, y);
            if (c[3] == 0)
                continue;
            const int u = ((x - p.originX) % noise.w + noise.w) % noise.w;
            const int v = ((y - p.originY) % noise.h + noise.h) % noise.h;
            const uint8_t *n = noise.pixel(u, v);
            if (amount >= 1.0f) {
                std::copy(n, n + 3, c);
                continue;
            }
            blend16(c, n, all);
        }
    return out;
}

float warpAmount(float seconds, float time, bool fadeIn) {
    // Fade In holds it for the first quarter (0x583a25, 0.25 at 0x617400).
    const float start = fadeIn ? time * 0.25f : 0.0f;
    if (time <= start || seconds <= start)
        return 1.0f;
    return 1.0f - std::min(1.0f, (seconds - start) / (time - start));
}

float warpShown(float seconds, float time, bool fadeIn, bool warpIn) {
    if (!fadeIn)
        return 1.0f;
    if (seconds >= time)
        return warpIn ? 1.0f : 0.0f;
    const float amount = warpAmount(seconds, time, true);
    return warpIn ? 1.0f - amount : amount;
}

} // namespace reluva::stawayteam
