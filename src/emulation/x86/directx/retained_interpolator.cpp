// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Interpolators: calls of an object's methods kept as keys, and made again
// with what's between them.

#include "emulation/x86/directx/retained.h"

#include <algorithm>
#include <cmath>

namespace reluva::x86::rm {

namespace {

// D3DRMINTERPOLATION_
constexpr uint32_t kClosed = 0x2;
constexpr uint32_t kSpline = 0x8;
constexpr uint32_t kVertexColor = 0x40;
constexpr uint32_t kNearest = 0x100;

constexpr uint32_t kVertexSize = 36; // a D3DRMVERTEX: 8 floats and a colour

// The methods each kind of object's interpolator keeps, and what each
// argument is: f a float, i a whole number, c a colour, q where a
// quaternion is, v where vertices are, as many as the argument before
// says; = one that isn't blended, keys that differ in it being apart.
struct Kept {
    const char *kind;
    const char *method;
    const char *arguments;
};
constexpr Kept kKept[] = {{"Viewport", "SetFront", "f"},
                          {"Viewport", "SetBack", "f"},
                          {"Viewport", "SetField", "f"},
                          {"Viewport", "SetPlane", "ffff"},
                          {"Frame", "SetPosition", "=fff"},
                          {"Frame", "SetRotation", "=ffff"},
                          {"Frame", "SetVelocity", "=fff="},
                          {"Frame", "SetOrientation", "=ffffff"},
                          {"Frame", "SetColor", "c"},
                          {"Frame", "SetColorRGB", "fff"},
                          {"Frame", "SetSceneBackground", "c"},
                          {"Frame", "SetSceneBackgroundRGB", "fff"},
                          {"Frame", "SetSceneFogColor", "c"},
                          {"Frame", "SetSceneFogParams", "fff"},
                          {"Frame", "SetQuaternion", "=q"},
                          {"Mesh", "Translate", "fff"},
                          {"Mesh", "SetVertices", "===v"},
                          {"Mesh", "SetGroupColor", "=c"},
                          {"Mesh", "SetGroupColorRGB", "=fff"},
                          {"Light", "SetColor", "c"},
                          {"Light", "SetColorRGB", "fff"},
                          {"Light", "SetRange", "f"},
                          {"Light", "SetUmbra", "f"},
                          {"Light", "SetPenumbra", "f"},
                          {"Light", "SetConstantAttenuation", "f"},
                          {"Light", "SetLinearAttenuation", "f"},
                          {"Light", "SetQuadraticAttenuation", "f"},
                          {"Texture", "SetDecalSize", "ff"},
                          {"Texture", "SetDecalOrigin", "ii"},
                          {"Texture", "SetDecalTransparentColor", "c"},
                          {"Material", "SetPower", "f"},
                          {"Material", "SetSpecular", "fff"},
                          {"Material", "SetEmissive", "fff"}};

void addColor(std::vector<float> &to, uint32_t color) {
    for (const int shift : {16, 8, 0, 24})
        to.push_back(float(color >> shift & 255) / 255);
}

uint32_t colorAt(const std::vector<float> &from, size_t at) {
    return colorRgb(from[at], from[at + 1], from[at + 2], from[at + 3]);
}

// The four quaternions blended: two the shorter way round, or, with more
// of them in it, their sum made one unit long.
Quaternion blend(const std::vector<std::vector<float>> &values, const KeyWeights &w) {
    auto at = [&](size_t i) {
        const std::vector<float> &v = values[w.key[i]];
        return Quaternion{v[0], {v[1], v[2], v[3]}};
    };
    if (w.weight[0] == 0 && w.weight[3] == 0)
        return slerp(at(1), at(2), w.weight[2]);
    const Quaternion first = at(1);
    std::array<float, 4> sum{};
    for (size_t i = 0; i < 4; ++i) {
        const Quaternion q = at(i);
        const float weight = first.s * q.s + dot(first.v, q.v) < 0 ? -w.weight[i] : w.weight[i];
        sum[0] += q.s * weight;
        for (size_t k = 0; k < 3; ++k)
            sum[k + 1] += q.v[k] * weight;
    }
    const float length = std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2] + sum[3] * sum[3]);
    if (length == 0)
        return first;
    return {sum[0] / length, {sum[1] / length, sum[2] / length, sum[3] / length}};
}

} // namespace

std::vector<const ComInterface *> Interpolator::kinds() const {
    const Interfaces &f = s->interfaces;
    const std::string_view k = kind;
    if (k == "Frame")
        return {&f.frame, &f.frame2};
    if (k == "Texture")
        return {&f.texture, &f.texture2};
    return {k == "Viewport" ? &f.viewport : k == "Mesh" ? &f.mesh : k == "Light" ? &f.light : &f.material};
}

const ComInterface *Interpolator::query(const std::string &iid) {
    if (iid == s->interfaces.interpolator.iid || iid == kIidObject)
        return &s->interfaces.interpolator;
    for (const ComInterface *f : kinds())
        if (iid == f->iid)
            return f;
    return nullptr;
}

std::optional<uint32_t> Interpolator::method(std::string_view m, const ComInterface &iface, Cpu &c) {
    if (&iface != &s->interfaces.interpolator)
        return keep(m, iface, c);
    if (m == "SetIndex") {
        setIndex(asFloat(c.arg(1)));
        return kRmOk;
    }
    if (m == "GetIndex")
        return returnFloat(c, index);
    if (m == "AttachObject" || m == "DetachObject") {
        const auto o = s->com.shared<RmObject>(c.arg(1));
        if (!o || !takes(*o))
            return kRmErrBadObject;
        const auto at = std::find(attached.begin(), attached.end(), o);
        if (m == "DetachObject") {
            if (at == attached.end())
                return kRmErrNotFound;
            attached.erase(at);
        } else if (at == attached.end()) {
            attached.push_back(o);
        }
        return kRmOk;
    }
    if (m == "GetAttachedObjects")
        return s->giveArray(c.arg(1), s->interfaces.objectArray, nullptr, {attached.begin(), attached.end()});
    if (m == "Interpolate") { // (index, object or none for those attached, options)
        const auto o = s->com.shared<RmObject>(c.arg(2));
        if (c.arg(2) && (!o || !takes(*o)))
            return kRmErrBadObject;
        apply(asFloat(c.arg(1)), o, c.arg(3));
        return kRmOk;
    }
    return std::nullopt;
}

bool Interpolator::takes(RmObject &o) const {
    if (dynamic_cast<Interpolator *>(&o))
        return true;
    return o.query(kinds()[0]->iid) != nullptr;
}

void Interpolator::setIndex(float to) {
    if (_busy) // attached to itself, by way of others
        return;
    _busy = true;
    index = to;
    for (const auto &o : attached)
        if (auto *other = dynamic_cast<Interpolator *>(o.get()))
            other->setIndex(to);
    _busy = false;
}

uint32_t Interpolator::keep(std::string_view m, const ComInterface &iface, Cpu &c) {
    const auto *kept = std::find_if(std::begin(kKept), std::end(kKept),
                                    [&](const Kept &k) { return m == k.method && kind == std::string_view(k.kind); });
    if (kept == std::end(kKept))
        return kRmErrBadObject; // "An attempt to set a key of any unsupported method"
    Chain chain;
    chain.iface = &iface;
    chain.arguments = kept->arguments;
    while (std::string_view(iface.methods[chain.method].name) != m)
        ++chain.method;
    std::vector<float> value;
    for (int i = 0; kept->arguments[i]; ++i) {
        const uint32_t v = c.arg(i + 1);
        switch (kept->arguments[i]) {
        case '=':
            chain.same.push_back(v);
            break;
        case 'f':
            value.push_back(asFloat(v));
            break;
        case 'i':
            value.push_back(float(int32_t(v)));
            break;
        case 'c':
            addColor(value, v);
            break;
        case 'q':
            if (!c.valid(v, 16))
                return kRmErrBadValue;
            for (uint32_t k = 0; k < 4; ++k)
                value.push_back(asFloat(c.read32(v + 4 * k)));
            break;
        default: { // vertices
            const uint32_t count = chain.same.back();
            if (count > 1u << 20 || !c.valid(v, count * kVertexSize))
                return kRmErrBadValue;
            for (uint32_t at = v; at < v + count * kVertexSize; at += kVertexSize) {
                for (uint32_t k = 0; k < 8; ++k)
                    value.push_back(asFloat(c.read32(at + 4 * k)));
                addColor(value, c.read32(at + 32));
            }
        }
        }
    }
    auto it = std::find_if(chains.begin(), chains.end(), [&](const Chain &o) {
        return m == o.iface->methods[o.method].name && o.same == chain.same; // by a frame's either interface
    });
    if (it == chains.end())
        it = chains.insert(it, std::move(chain));
    it->keys.add(index, value);
    return kRmOk;
}

void Interpolator::apply(float at, const std::shared_ptr<RmObject> &object, uint32_t options) {
    if (_busy)
        return;
    _busy = true;
    // The span: every key's index, and the interpolator's own.
    float start = index;
    float end = index;
    for (const Chain &chain : chains) {
        start = std::min(start, chain.keys.times.front());
        end = std::max(end, chain.keys.times.back());
    }
    const float period = (options & kClosed) ? end - start : 0;
    const KeyBlend how = (options & kNearest)  ? KeyBlend::kNearest
                         : (options & kSpline) ? KeyBlend::kSpline
                                               : KeyBlend::kLinear;
    const std::vector<Chain> all = chains; // a call can keep more
    for (const auto &to : object ? std::vector{object} : attached) {
        if (auto *other = dynamic_cast<Interpolator *>(to.get()); other && !object) {
            other->apply(at, nullptr, options);
            continue;
        }
        for (const Chain &chain : all) {
            std::vector<float> times = chain.keys.times;
            // In a round, a key at its end is the next round's first.
            if (period > 0 && times.size() > 1 && times.back() == end)
                times.pop_back();
            call(chain, weighKeys(times, at, how, period), to, (options & kVertexColor) != 0);
        }
    }
    _busy = false;
}

void Interpolator::call(const Chain &chain, const KeyWeights &w, const std::shared_ptr<RmObject> &to,
                        bool vertexColors) const {
    const std::vector<std::vector<float>> &values = chain.keys.values;
    std::vector<float> now(values[w.key[1]].size(), 0.0f);
    for (size_t i = 0; i < 4; ++i)
        if (w.weight[i] != 0)
            for (size_t k = 0; k < now.size(); ++k)
                now[k] += values[w.key[i]][k] * w.weight[i];
    Cpu &c = s->cpu;
    std::vector<uint32_t> args{s->com.pointer(to, *chain.iface)};
    size_t at = 0;
    size_t same = 0;
    uint32_t memory = 0;
    for (const char *a = chain.arguments; *a; ++a) {
        if (*a == '=') {
            args.push_back(chain.same[same++]);
        } else if (*a == 'f') {
            args.push_back(bits(now[at++]));
        } else if (*a == 'i') {
            args.push_back(uint32_t(int32_t(std::lround(now[at++]))));
        } else if (*a == 'c') {
            args.push_back(colorAt(now, at));
            at += 4;
        } else if (*a == 'q') {
            memory = s->process.memory().alloc(16);
            writeQuaternion(c, memory, blend(values, w));
            args.push_back(memory);
        } else {
            const uint32_t count = chain.same.back();
            memory = s->process.memory().alloc(std::max(count, 1u) * kVertexSize);
            if (!memory)
                return;
            // Without VERTEXCOLOR the colours stay the key's before.
            const std::vector<float> &colors = vertexColors ? now : values[w.key[1]];
            for (uint32_t v = 0; v < count; ++v, at += 12) {
                for (uint32_t k = 0; k < 8; ++k)
                    c.write32(memory + v * kVertexSize + 4 * k, bits(now[at + k]));
                c.write32(memory + v * kVertexSize + 32, colorAt(colors, at + 8));
            }
            args.push_back(memory);
        }
    }
    s->call(c.read32(chain.iface->vtable + uint32_t(4 * chain.method)), args);
    if (memory)
        s->process.memory().free(memory);
}

} // namespace reluva::x86::rm
