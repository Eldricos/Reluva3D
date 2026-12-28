// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/ne_loader.h"

#include "common/bytes.h"
#include "common/text.h"

#include <algorithm>
#include <array>

namespace reluva::x86 {

namespace {

constexpr uint16_t kOneData = 1;
constexpr uint16_t kDataPerInstance = 2;
constexpr uint16_t kLoadsItself = 0x800;
constexpr uint16_t kLinkErrors = 0x2000;
constexpr size_t kHeaderSize = 0x40;
constexpr uint32_t kThunkSize = 8;
constexpr uint32_t kMaxThunks = 1024;

std::string ordinalKey(uint16_t ordinal) {
    return "#" + std::to_string(ordinal);
}

uint16_t selectorOf(FarPointer p) {
    return uint16_t(p >> 16);
}

} // namespace

NeLoader::~NeLoader() {
    unload(0);
    if (_thunks)
        _memory.free(_thunks);
}

void NeLoader::addFunction(std::string_view module, uint16_t ordinal, std::string_view name, Cpu16::Native function) {
    const std::string m = text::toUpper(module);
    const std::string shown = m + "." + (name.empty() ? std::to_string(ordinal) : std::string(name));
    const FarPointer address = _cpu.addNative(shown, std::move(function));
    _native.insert(m);
    if (ordinal)
        _given[{m, ordinalKey(ordinal)}] = address;
    if (!name.empty())
        _given[{m, text::toUpper(name)}] = address;
}

void NeLoader::addValue(std::string_view module, uint16_t ordinal, std::string_view name, uint16_t value) {
    const std::string m = text::toUpper(module);
    _native.insert(m);
    if (ordinal)
        _given[{m, ordinalKey(ordinal)}] = farPointer(value, value);
    if (!name.empty())
        _given[{m, text::toUpper(name)}] = farPointer(value, value);
}

bool NeLoader::gives(std::string_view module) const {
    return _native.contains(text::toUpper(module));
}

Error NeLoader::load(std::vector<uint8_t> file, Module *&out) {
    out = nullptr;
    const size_t before = _modules.size();
    if (Error e = loadOne(std::move(file))) {
        unload(before);
        return e;
    }
    out = _modules[before].get();
    return Error::success();
}

// The module first, so that DLLs that import from it in turn find it.
Error NeLoader::loadOne(std::vector<uint8_t> file) {
    auto owned = std::make_unique<Module>();
    Module &m = *owned;
    if (Error e = parseNe(file, m.image))
        return e;
    m.file = std::move(file);
    m.name = text::toUpper(m.image.name);
    if (module(m.name))
        return Error::fail(m.name + " is loaded already");
    if (m.image.flags & kLinkErrors)
        return Error::fail(m.name + " was linked with errors");
    if (m.image.flags & kLoadsItself)
        return Error::fail(m.name + " loads itself, which isn't supported");
    _modules.push_back(std::move(owned));
    if (Error e = place(m))
        return e;
    for (const std::string &imported : m.image.modules) {
        const std::string name = text::toUpper(imported);
        std::vector<uint8_t> library;
        if (_native.contains(name) || module(name) || !readLibrary || !readLibrary(name, library))
            continue;
        if (Error e = loadOne(std::move(library)))
            return Error::fail(name + ": " + e.message);
    }
    for (size_t i = 1; i <= m.selectors.size(); ++i)
        if (Error e = relocate(m, uint16_t(i)))
            return e;
    fixPrologues(m);
    _order.push_back(&m);
    return Error::success();
}

Error NeLoader::place(Module &m) {
    const NeImage &image = m.image;
    const Error full = Error::fail("There isn't room for " + m.name);
    // Its header, for a handle that's a selector as Windows' is.
    m.handle = _memory.allocate(kHeaderSize);
    if (!m.handle)
        return full;
    const size_t header = readLE32(m.file.data() + 0x3c);
    std::copy_n(m.file.begin() + ptrdiff_t(header), kHeaderSize, _cpu.at(farPointer(m.handle, 0), kHeaderSize));
    if (image.autoData > image.segments.size())
        return Error::fail(m.name + "'s data segment isn't there");

    for (size_t i = 1; i <= image.segments.size(); ++i) {
        const NeImage::Segment &s = image.segments[i - 1];
        std::vector<uint8_t> bytes;
        if (Error e = readNeSegment(m.file, image, uint16_t(i), bytes))
            return e;
        uint32_t size = std::max(s.memorySize, uint32_t(bytes.size()));
        if (i == image.autoData) {
            // Its variables, then the stack, then the local heap.
            constexpr uint32_t kMost = 0xfffe;
            size += size & 1;
            const uint32_t stack = image.isLibrary() ? 0 : (image.stackSize + 1u) & ~1u;
            if (size + stack > kMost)
                return Error::fail(m.name + "'s data and stack are more than a segment");
            size += stack;
            m.stackTop = image.isLibrary() ? uint16_t(0) : uint16_t(size);
            m.heapSize = uint16_t(std::min<uint32_t>(image.heapSize, kMost - size));
            size += m.heapSize;
        }
        const uint16_t selector = _memory.allocate(size, !s.isData());
        if (!selector)
            return full;
        m.selectors.push_back(selector);
        if (!bytes.empty())
            std::ranges::copy(bytes, _cpu.at(farPointer(selector, 0), uint32_t(bytes.size())));
    }
    m.instance = image.autoData ? m.selectors[image.autoData - 1u] : m.handle;
    return Error::success();
}

// Fixups for x87 instructions are left alone: they're for making them
// interrupts, for an emulator, where there's no coprocessor.
Error NeLoader::relocate(Module &m, uint16_t number) {
    std::vector<NeRelocation> relocations;
    if (Error e = readNeRelocations(m.file, m.image, number, relocations))
        return e;
    for (const NeRelocation &r : relocations) {
        if (r.target == NeRelocation::Target::kFloatingPoint)
            continue;
        const FarPointer target = r.target == NeRelocation::Target::kInternal
                                      ? farPointer(m.selectors[r.segment - 1u], r.segmentOffset)
                                      : import(r);
        if (Error e = apply(r, target, m.selectors[number - 1u]))
            return Error::fail(m.name + "'s segment " + std::to_string(number) + ": " + e.message);
    }
    return Error::success();
}

Error NeLoader::apply(const NeRelocation &r, FarPointer target, uint16_t selector) {
    constexpr uint16_t kEnd = 0xffff;
    const uint32_t width = r.source == NeRelocation::Source::kPointer                 ? 4
                           : r.source == NeRelocation::Source::kLowByte && r.additive ? 1
                                                                                      : 2;
    uint16_t offset = r.offset;
    for (int steps = 0; steps < 0x10000; ++steps) {
        uint8_t *at = _cpu.at(farPointer(selector, offset), width);
        if (!at)
            return Error::fail("a relocation is past its end");
        const uint16_t next = width > 1 ? readLE16(at) : 0;
        const auto put = [&](uint8_t *where, uint16_t value) {
            writeLE16(where, uint16_t(value + (r.additive ? readLE16(where) : 0)));
        };
        switch (r.source) {
        case NeRelocation::Source::kLowByte:
            at[0] = uint8_t(target + (r.additive ? at[0] : 0));
            break;
        case NeRelocation::Source::kSegment:
            put(at, selectorOf(target));
            break;
        case NeRelocation::Source::kPointer:
            put(at, uint16_t(target));
            put(at + 2, selectorOf(target));
            break;
        case NeRelocation::Source::kOffset:
            put(at, uint16_t(target));
            break;
        }
        if (r.additive || next == kEnd)
            return Error::success();
        offset = next;
    }
    return Error::fail("a relocation's places never end");
}

// An exported function's first three bytes put DS in AX, for DS to be loaded
// from later. The loader makes them load the one data segment there is, or
// leave AX to a thunk (makeThunk()).
void NeLoader::fixPrologues(Module &m) {
    constexpr std::array<std::array<uint8_t, 3>, 2> kPreambles = {{{0x1e, 0x58, 0x90},   // push ds; pop ax; nop
                                                                   {0x8c, 0xd8, 0x90}}}; // mov ax, ds; nop
    if (!(m.image.flags & (kOneData | kDataPerInstance)))
        return;
    for (const NeImage::Entry &e : m.image.entries) {
        const FarPointer address = e.isExported() ? entryOf(m, e.ordinal) : 0;
        uint8_t *at = address ? _cpu.at(address, 3) : nullptr;
        if (!at ||
            std::ranges::none_of(kPreambles, [&](const auto &p) { return std::ranges::equal(p, std::span(at, 3)); }))
            continue;
        if (m.image.flags & kOneData) {
            at[0] = 0xb8; // mov ax, the segment
            writeLE16(at + 1, m.instance);
        } else {
            std::fill_n(at, 3, uint8_t(0x90));
        }
    }
}

FarPointer NeLoader::entryOf(const Module &m, uint16_t ordinal) const {
    const NeImage::Entry *e = m.image.entry(ordinal);
    return e && e->segment && e->segment <= m.selectors.size() ? farPointer(m.selectors[e->segment - 1u], e->offset)
                                                               : 0;
}

FarPointer NeLoader::procedure(std::string_view module, std::string_view name, uint16_t ordinal) {
    const Key key = {text::toUpper(module), name.empty() ? ordinalKey(ordinal) : text::toUpper(name)};
    if (const auto given = _given.find(key); given != _given.end())
        return given->second;
    const Module *m = this->module(module);
    if (!m)
        return 0;
    if (name.empty())
        return entryOf(*m, ordinal);
    for (const auto &[exported, number] : m->image.exportedAs)
        if (text::toUpper(exported) == key.second)
            return entryOf(*m, number);
    return 0;
}

FarPointer NeLoader::import(const NeRelocation &r) {
    if (const FarPointer found = procedure(r.module, r.name, r.ordinal))
        return found;
    const Key key = {text::toUpper(r.module), r.name.empty() ? ordinalKey(r.ordinal) : text::toUpper(r.name)};
    FarPointer &stub = _stubs[key];
    if (!stub) {
        const std::string shown = key.first + "." + (r.name.empty() ? std::to_string(r.ordinal) : r.name);
        _missing.push_back(shown);
        stub = _cpu.addNative(shown, [shown](Cpu16 &cpu) {
            cpu.abort(shown + " isn't supported");
            return uint16_t(0);
        });
    }
    return stub;
}

NeLoader::Module *NeLoader::module(std::string_view name) {
    const std::string wanted = text::toUpper(name);
    for (const auto &m : _modules)
        if (m->name == wanted)
            return m.get();
    return nullptr;
}

NeLoader::Module *NeLoader::moduleOf(uint16_t selector) {
    for (const auto &m : _modules)
        if (selector && (m->handle == selector || std::ranges::find(m->selectors, selector) != m->selectors.end()))
            return m.get();
    return nullptr;
}

void NeLoader::unload(size_t from) {
    for (size_t i = from; i < _modules.size(); ++i) {
        std::erase(_order, _modules[i].get());
        for (const uint16_t selector : _modules[i]->selectors)
            _memory.free(selector);
        if (_modules[i]->handle)
            _memory.free(_modules[i]->handle);
    }
    _modules.resize(from);
}

Error NeLoader::enter(const Module &program, uint16_t psp) {
    const NeImage &image = program.image;
    if (image.isLibrary())
        return Error::fail(program.name + " is a library");
    const auto selector = [&](uint16_t segment) {
        return segment && segment <= program.selectors.size() ? program.selectors[segment - 1u] : uint16_t(0);
    };
    const bool ownStack = image.stackSegment == image.autoData && !image.stackOffset;
    if (!_cpu.setSegment(Cpu16::SS, selector(image.stackSegment)) ||
        !_cpu.setSegment(Cpu16::CS, selector(image.codeSegment)))
        return Error::fail(program.name + " has no start or no stack");
    _cpu.setSegment(Cpu16::DS, program.instance);
    _cpu.setSegment(Cpu16::ES, psp);
    _cpu.reg = {};
    _cpu.set16(Cpu16::BX, image.stackSize);
    _cpu.set16(Cpu16::CX, program.heapSize);
    _cpu.set16(Cpu16::DI, program.instance);
    _cpu.set16(Cpu16::SP, ownStack ? program.stackTop : image.stackOffset);
    _cpu.ip = image.codeOffset;
    return Error::success();
}

Error NeLoader::initializeLibraries() {
    for (size_t i = 0; i < _order.size(); ++i) { // one may load others
        Module &m = *_order[i];
        if (m.initialized || !m.image.isLibrary())
            continue;
        m.initialized = true;
        const uint16_t code = m.image.codeSegment;
        if (!code)
            continue;
        if (code > m.selectors.size())
            return Error::fail(m.name + "'s start isn't there");
        const std::array<uint32_t, 8> registers = _cpu.reg;
        const uint16_t ds = _cpu.segment(Cpu16::DS);
        const uint16_t es = _cpu.segment(Cpu16::ES);
        _cpu.set16(Cpu16::AX, m.handle);
        _cpu.set16(Cpu16::DI, m.instance);
        _cpu.set16(Cpu16::CX, m.heapSize);
        _cpu.set16(Cpu16::SI, 0); // ES:SI, its command line: none
        _cpu.setSegment(Cpu16::ES, 0);
        if (m.image.autoData)
            _cpu.setSegment(Cpu16::DS, m.instance);
        uint32_t result = 0;
        const Error e = _cpu.call(farPointer(m.selectors[code - 1u], m.image.codeOffset), {}, result);
        _cpu.reg = registers;
        _cpu.setSegment(Cpu16::DS, ds);
        _cpu.setSegment(Cpu16::ES, es);
        if (e)
            return Error::fail(m.name + "'s start: " + e.message);
        if (!uint16_t(result))
            return Error::fail(m.name + " couldn't start");
    }
    return Error::success();
}

FarPointer NeLoader::makeThunk(FarPointer function, uint16_t instance) {
    if (!_thunks) {
        _thunks = _memory.allocate(kMaxThunks * kThunkSize, true);
        if (!_thunks)
            return 0;
        _thunkUsed.assign(kMaxThunks, false);
    }
    const auto free = std::ranges::find(_thunkUsed, false);
    if (free == _thunkUsed.end())
        return 0;
    *free = true;
    const FarPointer thunk = farPointer(_thunks, uint16_t((free - _thunkUsed.begin()) * kThunkSize));
    uint8_t *at = _cpu.at(thunk, kThunkSize);
    at[0] = 0xb8; // mov ax, instance
    writeLE16(at + 1, instance);
    at[3] = 0xea; // jmp far function
    writeLE32(at + 4, function);
    return thunk;
}

bool NeLoader::isThunk(FarPointer p) const {
    const uint32_t offset = p & 0xffff;
    return _thunks && selectorOf(p) == _thunks && offset % kThunkSize == 0 && offset / kThunkSize < kMaxThunks &&
           _thunkUsed[offset / kThunkSize];
}

bool NeLoader::freeThunk(FarPointer thunk) {
    if (!isThunk(thunk))
        return false;
    _thunkUsed[(thunk & 0xffff) / kThunkSize] = false;
    return true;
}

} // namespace reluva::x86
