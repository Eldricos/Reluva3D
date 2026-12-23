// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include <algorithm>

namespace reluva::x86::rm {

std::optional<uint32_t> RmObject::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (auto r = objectMethod(m, c))
        return r;
    return method(m, iface, c);
}

std::optional<uint32_t> RmObject::objectMethod(std::string_view m, Cpu &c) {
    if (m == "SetAppData") {
        appData = c.arg(1);
        return kRmOk;
    }
    if (m == "Clone") { // (outer, iid, out): a copy, as the interface asked for
        std::shared_ptr<RmObject> o = copy();
        if (!o)
            return kENotImpl;
        const ComInterface *f = o->query(ComHost::guid(c, c.arg(2)));
        if (!f || !c.valid(c.arg(3), 4))
            return kENoInterface;
        o->s = s;
        o->refs = 1;
        o->destroyCallbacks.clear();
        s->made++;
        c.write32(c.arg(3), s->com.pointer(o, *f));
        return kRmOk;
    }
    if (m == "GetAppData")
        return appData;
    if (m == "SetName") {
        name = c.arg(1) ? c.string(c.arg(1)) : "";
        return kRmOk;
    }
    if (m == "GetName" || m == "GetClassName") // (size*, buffer): the size with its NUL
        return giveText(c, c.arg(1), c.arg(2), m == "GetName" ? name : std::string(className()));
    if (m == "AddDestroyCallback") {
        destroyCallbacks.emplace_back(c.arg(1), c.arg(2));
        return kRmOk;
    }
    if (m == "DeleteDestroyCallback") {
        const std::pair<uint32_t, uint32_t> cb{c.arg(1), c.arg(2)};
        destroyCallbacks.erase(std::remove(destroyCallbacks.begin(), destroyCallbacks.end(), cb),
                               destroyCallbacks.end());
        return kRmOk;
    }
    return std::nullopt;
}

uint32_t giveText(Cpu &c, uint32_t size, uint32_t buffer, const std::string &t) {
    if (!c.valid(size, 4))
        return kRmErrBadValue;
    const uint32_t need = uint32_t(t.size() + 1);
    if (buffer) {
        if (c.read32(size) < need || !c.valid(buffer, need))
            return kRmErrBadValue;
        c.writeString(buffer, t, need);
    }
    c.write32(size, need);
    return kRmOk;
}

std::optional<uint32_t> RmArray::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "GetSize")
        return uint32_t(items.size());
    if (m == "GetElement") { // (index, out), AddRef'd
        if (c.arg(1) >= items.size() || !c.valid(c.arg(2), 4))
            return kRmErrBadValue;
        const std::shared_ptr<ComObject> &o = items[c.arg(1)];
        const ComInterface *f = element ? element : o->query(kIidVisual);
        c.write32(c.arg(2), f ? s->com.pointer(o, *f) : 0);
        if (f)
            o->refs++;
        return kRmOk;
    }
    return std::nullopt;
}

const ComInterface *Light::query(const std::string &iid) {
    return iid == s->interfaces.light.iid || iid == kIidObject ? &s->interfaces.light : nullptr;
}

std::optional<uint32_t> Light::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "SetType" || m == "SetColor") {
        (m == "SetType" ? type : color) = c.arg(1);
        return kRmOk;
    }
    if (m == "SetColorRGB") {
        color = colorRgb(asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
        return kRmOk;
    }
    if (m == "GetType" || m == "GetColor")
        return m == "GetType" ? type : color;
    float *values[] = {&range, &umbra, &penumbra, &constant, &linear, &quadratic};
    const char *names[] = {
        "Range", "Umbra", "Penumbra", "ConstantAttenuation", "LinearAttenuation", "QuadraticAttenuation"};
    for (size_t i = 0; i < 6; ++i) {
        if (m.substr(3) != names[i])
            continue;
        if (m.substr(0, 3) == "Set") {
            *values[i] = asFloat(c.arg(1));
            return kRmOk;
        }
        return returnFloat(c, *values[i]);
    }
    if (m == "SetEnableFrame") {
        enableFrame = c.arg(1);
        return kRmOk;
    }
    if (m == "GetEnableFrame") {
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), enableFrame);
        return kRmOk;
    }
    return std::nullopt;
}

const ComInterface *Material::query(const std::string &iid) {
    return iid == s->interfaces.material.iid || iid == kIidObject ? &s->interfaces.material : nullptr;
}

std::optional<uint32_t> Material::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "SetPower") {
        power = asFloat(c.arg(1));
        return kRmOk;
    }
    if (m == "GetPower")
        return returnFloat(c, power);
    if (m == "SetSpecular" || m == "SetEmissive") {
        (m == "SetSpecular" ? specular : emissive) = Vector{asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3))};
        return kRmOk;
    }
    if (m == "GetSpecular" || m == "GetEmissive") {
        const Vector &v = m == "GetSpecular" ? specular : emissive;
        for (int i = 0; i < 3; ++i)
            if (c.valid(c.arg(1 + i), 4))
                c.write32(c.arg(1 + i), bits(v[size_t(i)]));
        return kRmOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::rm
