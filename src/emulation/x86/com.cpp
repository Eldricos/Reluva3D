// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/com.h"

#include <algorithm>

#include <cstdio>
#include <cstdlib>

namespace reluva::x86 {

void ComHost::define(ComInterface &iface) {
    if (iface.vtable)
        return;
    Cpu &c = _process.cpu();
    _process.comInterfaces.emplace_back(iface.name, iface.iid);
    iface.vtable = _process.memory().alloc(uint32_t(iface.methods.size() * 4));
    for (size_t i = 0; i < iface.methods.size(); ++i) {
        const int index = int(i);
        const uint32_t pop = 4u * uint32_t(1 + iface.methods[i].args);
        const ComInterface *in = &iface;
        const uint32_t fn = c.addNative(iface.name + "::" + iface.methods[i].name, [this, in, index, pop](Cpu &cpu) {
            cpu.reg[Cpu::EAX] = dispatch(*in, index, cpu);
            return pop;
        });
        c.write32(iface.vtable + 4 * uint32_t(i), fn);
    }
}

uint32_t ComHost::pointer(const std::shared_ptr<ComObject> &object, const ComInterface &iface) {
    auto &mine = _byObject[object.get()];
    for (const auto &[i, p] : mine)
        if (i == &iface)
            return p;
    const uint32_t p = _process.memory().alloc(8);
    _process.cpu().write32(p, iface.vtable);
    _pointers[p] = {object, &iface};
    mine.push_back({&iface, p});
    return p;
}

uint32_t ComHost::hand(const std::shared_ptr<ComObject> &object, const ComInterface &iface) {
    object->refs = _byObject.count(object.get()) ? object->refs + 1 : 1;
    return pointer(object, iface);
}

ComObject *ComHost::object(uint32_t pointer) const {
    auto it = _pointers.find(pointer);
    return it == _pointers.end() ? nullptr : it->second.object.get();
}

void ComHost::release(ComObject *object) {
    auto found = _byObject.find(object);
    if (found == _byObject.end())
        return;
    // Freed lowest address first: where the heap puts later blocks depends
    // on the order.
    std::vector<uint32_t> gone;
    for (const auto &[i, p] : found->second)
        gone.push_back(p);
    _byObject.erase(found);
    std::sort(gone.begin(), gone.end());
    _last = nullptr;
    for (uint32_t p : gone) {
        _process.memory().free(p);
        // Last, and out of the map first: it may drop the object's last
        // reference, and that object others'.
        const auto last = _pointers.extract(p);
    }
}

void ComHost::unreference(ComObject &object) {
    if (object.refs > 0 && --object.refs == 0)
        release(&object);
}

const ComHost::Entry *ComHost::entry(uint32_t pointer) {
    if (!_last || _lastPointer != pointer) {
        const auto it = _pointers.find(pointer);
        if (it == _pointers.end())
            return nullptr;
        _lastPointer = pointer;
        _last = &it->second;
    }
    return _last;
}

uint32_t ComHost::dispatch(const ComInterface &iface, int index, Cpu &c) {
    const Entry *const called = entry(c.arg(0));
    if (!called) {
        c.abort(iface.name + "::" + iface.methods[size_t(index)].name + " called on something that isn't one");
        return kEFail;
    }
    if (uint32_t result; index > 2 && called->object->invokeQuick(iface.methods[size_t(index)].key, c, result))
        return result;
    std::shared_ptr<ComObject> object = called->object; // alive until this returns
    switch (index) {
    case 0: { // QueryInterface(iid, out)
        const uint32_t out = c.arg(2);
        const std::string iid = guid(c, c.arg(1));
        const ComInterface *other = object->query(iid);
        if (!other || !other->vtable) {
            const ComInterface *theirs = nullptr;
            if (std::shared_ptr<ComObject> part = object->aggregate(iid, theirs); part && theirs && theirs->vtable) {
                ++part->refs;
                c.write32(out, pointer(part, *theirs));
                return kSOk;
            }
            if (c.valid(out, 4))
                c.write32(out, 0);
            return kENoInterface;
        }
        ++object->refs;
        c.write32(out, pointer(object, *other));
        return kSOk;
    }
    case 1:
        return ++object->refs; // AddRef
    case 2:                    // Release
        if (object->refs > 0 && --object->refs == 0) {
            release(object.get());
            object.reset();
            if (released)
                released();
            return 0;
        }
        return object->refs;
    default: {
        std::optional<uint32_t> r = object->invoke(iface, index, c);
        if (!r) {
            c.abort(iface.name + "::" + iface.methods[size_t(index)].name + " isn't stood in for");
            return kENotImpl;
        }
        return *r;
    }
    }
}

std::string ComHost::guid(Cpu &c, uint32_t p) {
    if (!c.valid(p, 16))
        return "{}";
    char buf[40];
    std::snprintf(buf, sizeof buf, "{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", c.read32(p), c.read16(p + 4),
                  c.read16(p + 6), c.read8(p + 8), c.read8(p + 9), c.read8(p + 10), c.read8(p + 11), c.read8(p + 12),
                  c.read8(p + 13), c.read8(p + 14), c.read8(p + 15));
    return buf;
}

void ComHost::writeGuid(Cpu &c, uint32_t p, const std::string &g) {
    // {xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}
    if (g.size() != 38 || !c.valid(p, 16))
        return;
    auto hex = [&](size_t at, size_t n) { return uint32_t(std::strtoul(g.substr(at, n).c_str(), nullptr, 16)); };
    c.write32(p, hex(1, 8));
    c.write16(p + 4, uint16_t(hex(10, 4)));
    c.write16(p + 6, uint16_t(hex(15, 4)));
    c.write8(p + 8, uint8_t(hex(20, 2)));
    c.write8(p + 9, uint8_t(hex(22, 2)));
    for (int i = 0; i < 6; ++i)
        c.write8(p + 10 + uint32_t(i), uint8_t(hex(25 + 2 * size_t(i), 2)));
}

} // namespace reluva::x86
