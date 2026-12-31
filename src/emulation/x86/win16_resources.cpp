// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The resources in a program's file, as KERNEL's functions give them.

#include "emulation/x86/win16.h"

#include "common/text.h"

#include <algorithm>
#include <charconv>

namespace reluva::x86 {

// As FindResource takes one: a number where the selector is 0, or a string,
// which may be a number too, as `#12`.
NeImage::Id Win16Process::resourceId(FarPointer at) const {
    NeImage::Id id;
    if (!(at >> 16)) {
        id.number = uint16_t(at);
        return id;
    }
    id.name = _cpu.string(at);
    if (id.name.starts_with('#')) {
        std::from_chars(id.name.data() + 1, id.name.data() + id.name.size(), id.number);
        id.name.clear();
    }
    return id;
}

const NeLoader::Module *Win16Process::moduleFor(uint16_t instance) {
    return instance ? _loader.moduleOf(instance) : _program;
}

// Its number in the module's list, from 1; 0 if there's none.
uint16_t Win16Process::findResource(uint16_t instance, const NeImage::Id &type, const NeImage::Id &id) {
    const NeLoader::Module *m = moduleFor(instance);
    if (!m)
        return 0;
    const auto same = [](const NeImage::Id &a, const NeImage::Id &b) {
        return a.number == b.number && text::equalsIgnoreCase(a.name, b.name);
    };
    const auto &all = m->image.resources;
    const auto found =
        std::ranges::find_if(all, [&](const NeImage::Resource &r) { return same(r.type, type) && same(r.id, id); });
    return found == all.end() ? uint16_t(0) : uint16_t(found - all.begin() + 1);
}

std::vector<uint8_t> Win16Process::resource(uint16_t instance, uint16_t type, FarPointer name) {
    NeImage::Id wanted;
    wanted.number = type;
    const uint16_t number = findResource(instance, wanted, resourceId(name));
    if (!number)
        return {};
    const NeLoader::Module &m = *moduleFor(instance);
    const NeImage::Resource &r = m.image.resources[number - 1u];
    return {m.file.begin() + r.offset, m.file.begin() + r.offset + r.size};
}

// One that's loaded already is the same block of memory.
uint16_t Win16Process::loadResource(uint16_t instance, uint16_t number) {
    const NeLoader::Module *m = moduleFor(instance);
    if (!m || !number || number > m->image.resources.size())
        return 0;
    for (auto &[handle, loaded] : _resources)
        if (loaded.module == m && loaded.number == number) {
            ++loaded.uses;
            return handle;
        }
    const NeImage::Resource &r = m->image.resources[number - 1u];
    const uint16_t handle = globalAlloc(std::max<uint32_t>(r.size, 1), kMovable);
    if (!handle)
        return 0;
    std::copy_n(m->file.begin() + r.offset, r.size, _cpu.memory().begin() + _cpu.descriptor(handle).base);
    _resources[handle] = {m, number, 1};
    return handle;
}

void Win16Process::provideResources() {
    provide("KERNEL", 60, "FindResource", {2, 4, 4}, [this](const Arguments &a) -> uint32_t {
        return findResource(a.word(0), resourceId(a.dword(2)), resourceId(a.dword(1)));
    });
    provide("KERNEL", 61, "LoadResource", {2, 2},
            [this](const Arguments &a) -> uint32_t { return loadResource(a.word(0), a.word(1)); });
    provide("KERNEL", 62, "LockResource", {2},
            [this](const Arguments &a) -> uint32_t { return globalSize(a.word(0)) ? farPointer(a.word(0), 0) : 0; });
    // 0 once it's gone, which it is when everyone who loaded it has freed it.
    provide("KERNEL", 63, "FreeResource", {2}, [this](const Arguments &a) -> uint32_t {
        const auto found = _resources.find(a.word(0));
        if (found != _resources.end() && --found->second.uses)
            return 1;
        return !globalFree(a.word(0));
    });
}

} // namespace reluva::x86
