// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// D3DXCreateEffect and ID3DXEffect, from Microsoft's documentation of each
// method: the effect's text read for its parameters, techniques and passes
// (effect_text.h), its values kept, and Begin, BeginPass, EndPass and End
// told to the device. No shader is compiled and no state is set: a pass
// beginning is recorded by its names, for a renderer to read.

#include "common/log.h"
#include "emulation/x86/directx/d3d9.h"
#include "emulation/x86/directx/d3dx9_internal.h"
#include "emulation/x86/directx/effect_text.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstring>
#include <deque>
#include <map>

namespace reluva::x86::d3dx9 {

namespace {

constexpr uint32_t kTrue = 1;
// D3DX_PARAMETER_ flags
constexpr uint32_t kAnnotationFlag = 4;

bool sameName(const std::string &a, const std::string &b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(uint8_t(x)) == std::tolower(uint8_t(y));
           });
}

// An ID3DXBuffer: bytes in the process's memory, freed with it.
class Buffer : public ComObject {
public:
    Buffer(Shared &s, const std::string &text) : _s(s), _size(uint32_t(text.size() + 1)) {
        _address = s.process.memory().alloc(_size);
        if (_address)
            std::memcpy(s.process.cpu().pixels() + _address, text.c_str(), _size);
    }
    ~Buffer() override {
        if (_address)
            _s.process.memory().free(_address);
    }
    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        (void)c;
        const std::string_view m = iface.methods[size_t(index)].name;
        if (m == "GetBufferPointer")
            return _address;
        if (m == "GetBufferSize")
            return _address ? _size : 0;
        return std::nullopt;
    }
    const ComInterface *query(const std::string &iid) override { return iid == _s.buffer.iid ? &_s.buffer : nullptr; }

private:
    Shared &_s;
    uint32_t _size;
    uint32_t _address = 0;
};

// The scalar kinds values convert between, as SetFloat on an int asks.
enum class As { kBool, kInt, kFloat };

uint32_t convert(uint32_t word, As from, fx::Type to) {
    float f = 0;
    int32_t i = 0;
    switch (from) {
    case As::kFloat:
        f = std::bit_cast<float>(word);
        i = int32_t(f);
        break;
    case As::kInt:
        i = int32_t(word);
        f = float(i);
        break;
    case As::kBool:
        i = word != 0;
        f = float(i);
        break;
    }
    if (to == fx::Type::kFloat)
        return std::bit_cast<uint32_t>(f);
    if (to == fx::Type::kBool)
        return from == As::kFloat ? (f != 0 ? 1u : 0u) : (i != 0 ? 1u : 0u);
    return uint32_t(i);
}

uint32_t convertOut(uint32_t word, fx::Type from, As to) {
    const As as = from == fx::Type::kFloat ? As::kFloat : from == fx::Type::kBool ? As::kBool : As::kInt;
    return convert(word, as, to == As::kFloat ? fx::Type::kFloat : to == As::kBool ? fx::Type::kBool : fx::Type::kInt);
}

class Effect : public ComObject {
public:
    Effect(Shared &s, uint32_t device, fx::Effect fx, uint32_t number)
        : _s(s), _device(device), _fx(std::move(fx)), _number(number) {
        for (const fx::Variable &v : _fx.parameters) {
            _stores.push_back(v.value);
            _top.push_back(add(v, &_stores.back(), 0, false, false));
        }
        for (uint32_t t = 0; t < _fx.techniques.size(); ++t) {
            const fx::Technique &tech = _fx.techniques[t];
            Entry e;
            e.kind = Entry::kTechnique;
            e.technique = t;
            e.name = tech.name;
            e.annotations = annotations(tech.annotations);
            const uint32_t at = uint32_t(_entries.size());
            _entries.push_back(std::move(e));
            _techniques.push_back(at);
            for (uint32_t p = 0; p < tech.passes.size(); ++p) {
                Entry pass;
                pass.kind = Entry::kPass;
                pass.technique = t;
                pass.pass = p;
                pass.name = tech.passes[p].name;
                pass.annotations = annotations(tech.passes[p].annotations);
                _entries[at].members.push_back(uint32_t(_entries.size()));
                _entries.push_back(std::move(pass));
            }
        }
        // Handles are addresses in a block of the process's memory, one
        // byte an entry, so that none is a name's pointer.
        _base = s.process.memory().alloc(std::max<uint32_t>(uint32_t(_entries.size()), 1));
    }
    ~Effect() override {
        if (_base)
            _s.process.memory().free(_base);
        for (const auto &[text, address] : _texts)
            _s.process.memory().free(address);
    }
    bool made() const { return _base != 0; }

    const ComInterface *query(const std::string &iid) override {
        return iid == _s.effect.iid || iid == kBaseEffect ? &_s.effect : nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string_view m = iface.methods[size_t(index)].name;
        if (std::optional<uint32_t> r = describing(m, c))
            return r;
        if (std::optional<uint32_t> r = finding(m, c))
            return r;
        if (std::optional<uint32_t> r = values(m, c))
            return r;
        return running(m, c);
    }

private:
    static constexpr const char *kBaseEffect = "{017c18ac-103f-4417-8c51-6bf6ef1e56be}";

    struct Entry {
        enum Kind { kParameter, kTechnique, kPass } kind = kParameter;
        const fx::Variable *v = nullptr; // an element's is its array's
        bool element = false;
        bool annotation = false;
        std::vector<uint32_t> *store = nullptr;
        uint32_t offset = 0; // words into the store
        uint32_t words = 0;
        uint32_t technique = 0;
        uint32_t pass = 0;
        std::string name;
        std::string text;                  // a string's value
        std::vector<uint32_t> annotations; // entries
        std::vector<uint32_t> members;     // a struct's, an array's elements, or a technique's passes
        fx::Type type() const { return v ? v->type : fx::Type::kVoid; }
    };

    Shared &_s;
    uint32_t _device;
    fx::Effect _fx;
    uint32_t _number;
    std::deque<std::vector<uint32_t>> _stores; // each parameter's and annotation's values
    std::vector<Entry> _entries;
    std::vector<uint32_t> _top;             // the parameters' entries
    std::vector<uint32_t> _techniques;      // the techniques'
    std::map<std::string, uint32_t> _texts; // strings handed out, in the process's memory
    uint32_t _base = 0;
    std::optional<uint32_t> _current; // the technique set
    std::optional<uint32_t> _passes;  // between Begin and End
    std::optional<uint32_t> _pass;    // between BeginPass and EndPass
    uint32_t _stateManager = 0;

    uint32_t add(const fx::Variable &v, std::vector<uint32_t> *store, uint32_t offset, bool element, bool annotation) {
        const uint32_t each = v.cls == fx::Class::kObject ? 1 : v.components();
        Entry e;
        e.v = &v;
        e.element = element;
        e.annotation = annotation;
        e.store = store;
        e.offset = offset;
        e.words = each * (element ? 1 : std::max(v.elements, 1u));
        e.name = v.name;
        e.text = v.text;
        if (!element)
            e.annotations = annotations(v.annotations);
        const uint32_t at = uint32_t(_entries.size());
        _entries.push_back(std::move(e));
        std::vector<uint32_t> members;
        if (!element && v.elements > 0) {
            for (uint32_t i = 0; i < v.elements; ++i)
                members.push_back(add(v, store, offset + i * each, true, annotation));
        } else if (v.cls == fx::Class::kStruct) {
            uint32_t within = 0;
            for (const fx::Variable &m : v.members) {
                members.push_back(add(m, store, offset + within, false, annotation));
                within += (m.cls == fx::Class::kObject ? 1 : m.components()) * std::max(m.elements, 1u);
            }
        }
        _entries[at].members = std::move(members);
        return at;
    }

    std::vector<uint32_t> annotations(const std::vector<fx::Variable> &list) {
        std::vector<uint32_t> out;
        for (const fx::Variable &a : list) {
            _stores.push_back(a.value);
            out.push_back(add(a, &_stores.back(), 0, false, true));
        }
        return out;
    }

    uint32_t handle(uint32_t entry) const { return _base + entry; }
    uint32_t handle(std::optional<uint32_t> entry) const { return entry ? _base + *entry : 0; }

    // A handle's entry: one of ours, or else a name, which for parameters
    // may be a path ("light.colour", "lights[2]").
    std::optional<uint32_t> resolve(Cpu &c, uint32_t h, Entry::Kind kind) const {
        if (h >= _base && h < _base + _entries.size())
            return h - _base;
        if (!h || !c.valid(h, 1))
            return std::nullopt;
        const std::string name = c.string(h, 256);
        if (kind == Entry::kTechnique) {
            for (uint32_t t : _techniques)
                if (_entries[t].name == name)
                    return t;
            return std::nullopt;
        }
        return byPath(_top, name);
    }

    std::optional<uint32_t> byPath(const std::vector<uint32_t> &among, const std::string &path) const {
        size_t end = 0;
        while (end < path.size() && path[end] != '.' && path[end] != '[')
            ++end;
        const std::string first = path.substr(0, end);
        std::optional<uint32_t> found;
        for (uint32_t e : among)
            if (_entries[e].name == first && !_entries[e].element)
                found = e;
        if (!found)
            return std::nullopt;
        if (end < path.size() && path[end] == '[') {
            const size_t close = path.find(']', end);
            if (close == std::string::npos)
                return std::nullopt;
            const uint32_t i = uint32_t(std::strtoul(path.c_str() + end + 1, nullptr, 10));
            const Entry &e = _entries[*found];
            if (!e.v || !e.v->elements || i >= e.members.size())
                return std::nullopt;
            found = e.members[i];
            end = close + 1;
        }
        if (end >= path.size())
            return found;
        if (path[end] != '.')
            return std::nullopt;
        return byPath(_entries[*found].members, path.substr(end + 1));
    }

    // A string in the process's memory, made once.
    uint32_t text(const std::string &s) {
        if (const auto it = _texts.find(s); it != _texts.end())
            return it->second;
        const uint32_t at = _s.process.memory().alloc(uint32_t(s.size() + 1));
        if (at)
            std::memcpy(_s.process.cpu().pixels() + at, s.c_str(), s.size() + 1);
        _texts[s] = at;
        return at;
    }

    // GetDesc and the descriptions of a parameter, technique or pass.
    std::optional<uint32_t> describing(std::string_view m, Cpu &c) {
        if (m == "GetDesc") { // D3DXEFFECT_DESC: Creator, Parameters, Techniques, Functions
            if (!c.valid(c.arg(1), 16))
                return kInvalidCall;
            c.write32(c.arg(1), text("Reluva's D3DX9 effect reader"));
            c.write32(c.arg(1) + 4, uint32_t(_top.size()));
            c.write32(c.arg(1) + 8, uint32_t(_techniques.size()));
            c.write32(c.arg(1) + 12, _fx.functions);
            return kOk;
        }
        if (m == "GetParameterDesc") { // D3DXPARAMETER_DESC
            const std::optional<uint32_t> e = resolve(c, c.arg(1), Entry::kParameter);
            if (!e || _entries[*e].kind != Entry::kParameter || !c.valid(c.arg(2), 44))
                return kInvalidCall;
            const Entry &p = _entries[*e];
            const fx::Variable &v = *p.v;
            const uint32_t bytes = p.words * 4;
            const uint32_t words[11] = {text(p.name),
                                        v.semantic.empty() ? 0 : text(v.semantic),
                                        uint32_t(v.cls),
                                        uint32_t(v.type),
                                        v.rows,
                                        v.columns,
                                        p.element ? 0 : v.elements,
                                        uint32_t(p.annotations.size()),
                                        v.cls == fx::Class::kStruct ? uint32_t(v.members.size()) : 0,
                                        p.annotation ? kAnnotationFlag : 0,
                                        v.cls == fx::Class::kObject ? 4 * (p.words) : bytes};
            for (uint32_t i = 0; i < 11; ++i)
                c.write32(c.arg(2) + 4 * i, words[i]);
            return kOk;
        }
        if (m == "GetTechniqueDesc") { // D3DXTECHNIQUE_DESC: Name, Passes, Annotations
            const std::optional<uint32_t> e = resolve(c, c.arg(1), Entry::kTechnique);
            if (!e || _entries[*e].kind != Entry::kTechnique || !c.valid(c.arg(2), 12))
                return kInvalidCall;
            const Entry &t = _entries[*e];
            c.write32(c.arg(2), text(t.name));
            c.write32(c.arg(2) + 4, uint32_t(t.members.size()));
            c.write32(c.arg(2) + 8, uint32_t(t.annotations.size()));
            return kOk;
        }
        if (m == "GetPassDesc") {
            // D3DXPASS_DESC: Name, Annotations, and the shaders' code, which
            // isn't compiled, so null.
            const std::optional<uint32_t> e = resolve(c, c.arg(1), Entry::kPass);
            if (!e || _entries[*e].kind != Entry::kPass || !c.valid(c.arg(2), 16))
                return kInvalidCall;
            const Entry &p = _entries[*e];
            c.write32(c.arg(2), text(p.name));
            c.write32(c.arg(2) + 4, uint32_t(p.annotations.size()));
            c.write32(c.arg(2) + 8, 0);
            c.write32(c.arg(2) + 12, 0);
            return kOk;
        }
        if (m == "GetFunctionDesc")
            return kInvalidCall;
        return std::nullopt;
    }

    // The Get...By... methods: handles, 0 for none.
    std::optional<uint32_t> finding(std::string_view m, Cpu &c) {
        const auto parentMembers = [&](uint32_t parent) -> const std::vector<uint32_t> * {
            if (!parent)
                return &_top;
            const std::optional<uint32_t> e = resolve(c, parent, Entry::kParameter);
            return e && _entries[*e].kind == Entry::kParameter ? &_entries[*e].members : nullptr;
        };
        if (m == "GetParameter") { // (parent, index): a struct's member, or the effect's parameter
            const std::vector<uint32_t> *among = parentMembers(c.arg(1));
            return among && c.arg(2) < among->size() ? handle((*among)[c.arg(2)]) : 0;
        }
        if (m == "GetParameterByName") {
            const std::vector<uint32_t> *among = parentMembers(c.arg(1));
            if (!among || !c.valid(c.arg(2), 1))
                return 0;
            return handle(byPath(*among, c.string(c.arg(2), 256)));
        }
        if (m == "GetParameterBySemantic") { // the semantic matched ignoring case
            const std::vector<uint32_t> *among = parentMembers(c.arg(1));
            if (!among || !c.valid(c.arg(2), 1))
                return 0;
            const std::string semantic = c.string(c.arg(2), 256);
            for (uint32_t e : *among)
                if (_entries[e].v && !_entries[e].element && sameName(_entries[e].v->semantic, semantic))
                    return handle(e);
            return 0;
        }
        if (m == "GetParameterElement") {
            const std::optional<uint32_t> e = resolve(c, c.arg(1), Entry::kParameter);
            if (!e || !_entries[*e].v || _entries[*e].element || !_entries[*e].v->elements)
                return 0;
            return c.arg(2) < _entries[*e].members.size() ? handle(_entries[*e].members[c.arg(2)]) : 0;
        }
        if (m == "GetTechnique")
            return c.arg(1) < _techniques.size() ? handle(_techniques[c.arg(1)]) : 0;
        if (m == "GetTechniqueByName")
            return handle(resolve(c, c.arg(1), Entry::kTechnique));
        if (m == "GetPass" || m == "GetPassByName") {
            const std::optional<uint32_t> t = resolve(c, c.arg(1), Entry::kTechnique);
            if (!t || _entries[*t].kind != Entry::kTechnique)
                return 0;
            const std::vector<uint32_t> &passes = _entries[*t].members;
            if (m == "GetPass")
                return c.arg(2) < passes.size() ? handle(passes[c.arg(2)]) : 0;
            if (!c.valid(c.arg(2), 1))
                return 0;
            const std::string name = c.string(c.arg(2), 256);
            for (uint32_t p : passes)
                if (_entries[p].name == name)
                    return handle(p);
            return 0;
        }
        if (m == "GetFunction" || m == "GetFunctionByName")
            return 0;
        if (m == "GetAnnotation" || m == "GetAnnotationByName") {
            // (object, index or name): a parameter's, technique's or pass's.
            std::optional<uint32_t> e = resolve(c, c.arg(1), Entry::kParameter);
            if (!e)
                e = resolve(c, c.arg(1), Entry::kTechnique);
            if (!e)
                return 0;
            const std::vector<uint32_t> &list = _entries[*e].annotations;
            if (m == "GetAnnotation")
                return c.arg(2) < list.size() ? handle(list[c.arg(2)]) : 0;
            if (!c.valid(c.arg(2), 1))
                return 0;
            const std::string name = c.string(c.arg(2), 256);
            for (uint32_t a : list)
                if (_entries[a].name == name)
                    return handle(a);
            return 0;
        }
        return std::nullopt;
    }

    // The words of a parameter's value.
    uint32_t *word(Entry &e, uint32_t i) { return i < e.words ? &(*e.store)[e.offset + i] : nullptr; }

    // Words set in order from a list of `count` given at `from`.
    uint32_t setList(Cpu &c, Entry &e, uint32_t from, uint32_t count, As as) {
        if (count && !c.valid(from, uint64_t(count) * 4))
            return kInvalidCall;
        for (uint32_t i = 0; i < count && i < e.words; ++i)
            *word(e, i) = convert(c.read32(from + 4 * i), as, e.type());
        return kOk;
    }

    uint32_t getList(Cpu &c, Entry &e, uint32_t to, uint32_t count, As as) {
        if (count && !c.valid(to, uint64_t(count) * 4))
            return kInvalidCall;
        for (uint32_t i = 0; i < count; ++i)
            c.write32(to + 4 * i, i < e.words ? convertOut(*word(e, i), e.type(), as) : 0);
        return kOk;
    }

    // The rows and columns an element of a vector or matrix has, and its words.
    static uint32_t perElement(const Entry &e) { return e.v->cls == fx::Class::kObject ? 1 : e.v->components(); }

    // A D3DXVECTOR4 or D3DXMATRIX into element `n`: as many of its
    // components as the parameter has, by rows. `transpose` takes the
    // matrix's columns as rows.
    void setFloats(Cpu &c, Entry &e, uint32_t n, uint32_t from, bool matrix, bool transpose) {
        const uint32_t each = perElement(e);
        const uint32_t rows = matrix ? e.v->rows : 1;
        const uint32_t columns = matrix ? e.v->columns : std::min(each, 4u);
        for (uint32_t r = 0; r < rows; ++r)
            for (uint32_t col = 0; col < columns; ++col) {
                const uint32_t source = matrix ? (transpose ? col * 4 + r : r * 4 + col) : col;
                if (uint32_t *w = word(e, n * each + r * columns + col))
                    *w = convert(c.read32(from + 4 * source), As::kFloat, e.type());
            }
    }

    void getFloats(Cpu &c, Entry &e, uint32_t n, uint32_t to, bool matrix, bool transpose) {
        const uint32_t each = perElement(e);
        const uint32_t rows = matrix ? e.v->rows : 1;
        const uint32_t columns = matrix ? e.v->columns : std::min(each, 4u);
        for (uint32_t i = 0; i < (matrix ? 16u : 4u); ++i)
            c.write32(to + 4 * i, 0);
        for (uint32_t r = 0; r < rows; ++r)
            for (uint32_t col = 0; col < columns; ++col) {
                const uint32_t dest = matrix ? (transpose ? col * 4 + r : r * 4 + col) : col;
                if (const uint32_t *w = word(e, n * each + r * columns + col))
                    c.write32(to + 4 * dest, convertOut(*w, e.type(), As::kFloat));
            }
    }

    // Set... and Get...: a parameter's value.
    std::optional<uint32_t> values(std::string_view m, Cpu &c) {
        if (!(m.starts_with("Set") || m.starts_with("Get")) || m == "SetTechnique" || m == "SetStateManager" ||
            m == "GetStateManager" || m == "GetPool" || m == "GetCurrentTechnique" || m == "GetDevice")
            return std::nullopt;
        const std::optional<uint32_t> found = resolve(c, c.arg(1), Entry::kParameter);
        if (!found || _entries[*found].kind != Entry::kParameter)
            return kInvalidCall;
        Entry &e = _entries[*found];
        const bool set = m.starts_with("Set");
        const std::string_view what = m.substr(3);
        const uint32_t a = c.arg(2);
        const uint32_t count = c.arg(3);
        if (what == "Value" || what == "RawValue") { // (h, data, bytes), or (h, data, offset, bytes)
            const bool raw = what == "RawValue";
            const uint32_t offset = raw ? count : 0;
            const uint32_t bytes = raw ? c.arg(4) : count;
            if (!c.valid(a, bytes) || offset + uint64_t(bytes) > uint64_t(e.words) * 4)
                return kInvalidCall;
            // Byte by byte, the words being little-endian as the program's are.
            for (uint32_t i = 0; i < bytes; ++i) {
                uint32_t &w = (*e.store)[e.offset + (offset + i) / 4];
                const uint32_t shift = 8 * ((offset + i) % 4);
                if (set)
                    w = (w & ~(0xffu << shift)) | uint32_t(c.bytes()[a + i]) << shift;
                else
                    c.pixels()[a + i] = uint8_t(w >> shift);
            }
            return kOk;
        }
        if (what == "Bool" || what == "Int" || what == "Float") { // set (h, value); get (h, out*)
            const As as = what == "Bool" ? As::kBool : what == "Int" ? As::kInt : As::kFloat;
            if (!set)
                return getList(c, e, a, 1, as);
            *word(e, 0) = convert(a, as, e.type());
            return kOk;
        }
        if (what == "BoolArray" || what == "IntArray" || what == "FloatArray") {
            const As as = what == "BoolArray" ? As::kBool : what == "IntArray" ? As::kInt : As::kFloat;
            return set ? setList(c, e, a, count, as) : getList(c, e, a, count, as);
        }
        const bool transpose = what.find("Transpose") != std::string_view::npos;
        const bool pointers = what.find("Pointer") != std::string_view::npos;
        const bool matrix = what.starts_with("Matrix");
        if (what == "Vector" || what == "Matrix" || what == "MatrixTranspose") {
            if (!c.valid(a, matrix ? 64 : 16))
                return kInvalidCall;
            set ? setFloats(c, e, 0, a, matrix, transpose) : getFloats(c, e, 0, a, matrix, transpose);
            return kOk;
        }
        if (what.ends_with("Array")) { // (h, list, count): of vectors, matrices, or pointers to matrices
            const uint32_t elements = e.element ? 1 : std::max(e.v->elements, 1u);
            const uint32_t size = pointers ? 4 : matrix ? 64 : 16;
            if (count > elements || !c.valid(a, uint64_t(count) * size))
                return kInvalidCall;
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t at = pointers ? c.read32(a + 4 * i) : a + i * size;
                if (!c.valid(at, matrix ? 64 : 16))
                    return kInvalidCall;
                set ? setFloats(c, e, i, at, matrix, transpose) : getFloats(c, e, i, at, matrix, transpose);
            }
            return kOk;
        }
        if (what == "String") { // (h, text); (h, out*)
            if (set) {
                if (!c.valid(a, 1))
                    return kInvalidCall;
                e.text = c.string(a, 65536);
                return kOk;
            }
            if (e.type() != fx::Type::kString || !c.valid(a, 4))
                return kInvalidCall;
            c.write32(a, text(e.text));
            return kOk;
        }
        if (what == "Texture") { // the texture's pointer, kept without a reference (docs/common/x86/d3dx9.md)
            if (e.v->cls != fx::Class::kObject || e.type() < fx::Type::kTexture || e.type() > fx::Type::kTextureCube)
                return kInvalidCall;
            if (set) {
                *word(e, 0) = a;
                return kOk;
            }
            if (!c.valid(a, 4))
                return kInvalidCall;
            const uint32_t texture = *word(e, 0);
            if (texture)
                _s.call(c, texture, kAddRef, {});
            c.write32(a, texture);
            return kOk;
        }
        if (what == "PixelShader" || what == "VertexShader") { // none is compiled
            if (!c.valid(a, 4))
                return kInvalidCall;
            c.write32(a, 0);
            return kOk;
        }
        if (what == "ArrayRange")
            return kOk;
        return std::nullopt;
    }

    // Whether a pass's shaders' profiles are ones the device runs: any of
    // shader model 3 and below, as Direct3d9's card answers.
    bool valid(uint32_t technique) const {
        for (const fx::Pass &p : _fx.techniques[_entries[technique].technique].passes)
            for (const std::string *profile : {&p.vertexProfile, &p.pixelProfile})
                if (profile->size() > 3 && (*profile)[3] > '3')
                    return false;
        return true;
    }

    void record(const char *method, std::vector<uint32_t> args, const std::string &what) const {
        if (!_s.direct3d)
            return;
        Direct3d9::Call call;
        call.method = method;
        call.args = std::move(args);
        call.text = "effect " + std::to_string(_number) + (what.empty() ? "" : ": " + what);
        _s.direct3d->record(_device, std::move(call));
    }

    std::string techniqueName() const { return _current ? _entries[*_current].name : std::string(); }

    // ID3DXEffect's own methods.
    std::optional<uint32_t> running(std::string_view m, Cpu &c) {
        if (m == "GetPool") {
            if (c.valid(c.arg(1), 4))
                c.write32(c.arg(1), 0);
            return kOk;
        }
        if (m == "SetTechnique") {
            const std::optional<uint32_t> t = resolve(c, c.arg(1), Entry::kTechnique);
            if (!t || _entries[*t].kind != Entry::kTechnique)
                return kInvalidCall;
            _current = t;
            return kOk;
        }
        if (m == "GetCurrentTechnique")
            return handle(_current);
        if (m == "ValidateTechnique") {
            const std::optional<uint32_t> t = resolve(c, c.arg(1), Entry::kTechnique);
            if (!t || _entries[*t].kind != Entry::kTechnique)
                return kInvalidCall;
            return valid(*t) ? kOk : kFail;
        }
        if (m == "FindNextValidTechnique") { // (after, out*): the first valid after `after`, 0 for none
            if (!c.valid(c.arg(2), 4))
                return kInvalidCall;
            size_t from = 0;
            if (c.arg(1)) {
                const std::optional<uint32_t> t = resolve(c, c.arg(1), Entry::kTechnique);
                const auto it = t ? std::find(_techniques.begin(), _techniques.end(), *t) : _techniques.end();
                if (it == _techniques.end())
                    return kInvalidCall;
                from = size_t(it - _techniques.begin()) + 1;
            }
            c.write32(c.arg(2), 0);
            for (size_t i = from; i < _techniques.size(); ++i)
                if (valid(_techniques[i])) {
                    c.write32(c.arg(2), handle(_techniques[i]));
                    break;
                }
            return kOk;
        }
        if (m == "IsParameterUsed") // without compiling, every parameter may be
            return kTrue;
        if (m == "Begin") { // (pPasses, flags)
            if (!_current || _passes)
                return kInvalidCall;
            _passes = uint32_t(_entries[*_current].members.size());
            if (c.arg(1) && c.valid(c.arg(1), 4))
                c.write32(c.arg(1), *_passes);
            record("ID3DXEffect::Begin", {c.arg(2)}, techniqueName());
            return kOk;
        }
        if (m == "BeginPass") {
            if (!_passes || _pass || c.arg(1) >= *_passes)
                return kInvalidCall;
            _pass = c.arg(1);
            ++_s.totals.passesBegun;
            const Entry &pass = _entries[_entries[*_current].members[*_pass]];
            record("ID3DXEffect::BeginPass", {c.arg(1)}, techniqueName() + "." + pass.name);
            return kOk;
        }
        if (m == "CommitChanges") {
            if (!_pass)
                return kInvalidCall;
            record("ID3DXEffect::CommitChanges", {}, techniqueName());
            return kOk;
        }
        if (m == "EndPass") {
            if (!_pass)
                return kInvalidCall;
            _pass.reset();
            record("ID3DXEffect::EndPass", {}, techniqueName());
            return kOk;
        }
        if (m == "End") {
            if (!_passes)
                return kInvalidCall;
            _passes.reset();
            _pass.reset();
            record("ID3DXEffect::End", {}, techniqueName());
            return kOk;
        }
        if (m == "GetDevice") {
            if (!c.valid(c.arg(1), 4))
                return kInvalidCall;
            _s.call(c, _device, kAddRef, {});
            c.write32(c.arg(1), _device);
            return kOk;
        }
        if (m == "OnLostDevice" || m == "OnResetDevice")
            return kOk;
        if (m == "SetStateManager") {
            _stateManager = c.arg(1);
            return kOk;
        }
        if (m == "GetStateManager") {
            if (!c.valid(c.arg(1), 4))
                return kInvalidCall;
            c.write32(c.arg(1), _stateManager);
            return kOk;
        }
        log::warning("D3DX9: ID3DXEffect::%.*s isn't stood in for", int(m.size()), m.data());
        return m == "EndParameterBlock" ? 0 : kNotImplemented;
    }
};

// D3DXMACRO's {Name, Definition} pairs, to one whose Name is null.
std::vector<fx::Define> definesAt(Cpu &c, uint32_t at) {
    std::vector<fx::Define> out;
    for (; at && c.valid(at, 8) && c.read32(at) && out.size() < 1024; at += 8) {
        const uint32_t value = c.read32(at + 4);
        out.emplace_back(c.string(c.read32(at), 256), value ? c.string(value, 65536) : std::string());
    }
    return out;
}

} // namespace

void provideEffects(Shared &s, const std::string &dll) {
    Shared *shared = &s;
    // (pDevice, pSrcData, SrcDataLen, pDefines, pInclude, Flags, pPool,
    // ppEffect, ppCompilationErrors). Only text is read: a compiled
    // effect's binary isn't.
    s.process.provideStdcall(dll, "D3DXCreateEffect", 9, [shared](Cpu &c) -> uint32_t {
        Shared &s = *shared;
        const uint32_t device = c.arg(0);
        const uint32_t data = c.arg(1);
        const uint32_t size = c.arg(2);
        const uint32_t include = c.arg(4);
        const uint32_t out = c.arg(7);
        const uint32_t errors = c.arg(8);
        if (errors && c.valid(errors, 4))
            c.write32(errors, 0);
        if (!device || !data || !c.valid(out, 4) || !c.valid(data, size))
            return kInvalidCall;
        c.write32(out, 0);
        const std::string source(reinterpret_cast<const char *>(c.bytes() + data), size);
        // ID3DXInclude: Open(this, type, name, parent, ppData, pBytes) and
        // Close(this, data), stdcall, without IUnknown's.
        const fx::Include opener = [&](const std::string &name, bool system) -> std::optional<std::string> {
            if (!include || !c.valid(include, 4) || !c.valid(c.read32(include), 8))
                return std::nullopt;
            const uint32_t vtable = c.read32(include);
            const uint32_t scratch = s.process.memory().alloc(uint32_t(name.size() + 9));
            if (!scratch)
                return std::nullopt;
            std::memcpy(c.pixels() + scratch + 8, name.c_str(), name.size() + 1);
            c.write32(scratch, 0);
            c.write32(scratch + 4, 0);
            uint32_t r = 1;
            std::optional<std::string> text;
            if (!c.call(c.read32(vtable), {include, system ? 1u : 0u, scratch + 8, data, scratch, scratch + 4}, r) &&
                r == kOk) {
                const uint32_t at = c.read32(scratch);
                const uint32_t bytes = c.read32(scratch + 4);
                if (at && c.valid(at, bytes))
                    text = std::string(reinterpret_cast<const char *>(c.bytes() + at), bytes);
                uint32_t ignored = 0;
                if (at && c.call(c.read32(vtable + 4), {include, at}, ignored))
                    text.reset();
            }
            s.process.memory().free(scratch);
            return text;
        };
        std::string preprocessed;
        fx::Effect effect;
        Error e = fx::preprocess(source, definesAt(c, c.arg(3)), opener, preprocessed);
        if (!e)
            e = fx::parse(preprocessed, effect);
        if (e) {
            ++s.totals.effectsFailed;
            log::warning("D3DX9: D3DXCreateEffect: %s", e.message.c_str());
            if (errors && c.valid(errors, 4))
                c.write32(errors, s.com.hand(std::make_shared<Buffer>(s, e.message), s.buffer));
            return kFail;
        }
        auto made = std::make_shared<Effect>(s, device, std::move(effect), ++s.effects);
        if (!made->made())
            return kOutOfMemory;
        c.write32(out, s.com.hand(made, s.effect));
        ++s.totals.effects;
        return kOk;
    });
}

} // namespace reluva::x86::d3dx9
