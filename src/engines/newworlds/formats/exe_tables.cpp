// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/exe_tables.h"

#include <algorithm>
#include <cstring>

namespace reluva::newworlds {

namespace {

// Arrays whose record size the walk can't tell from the objects alone.
constexpr uint32_t kScriptNodeSize = 0x170;
constexpr uint32_t kOrderSize = 0xe4;
constexpr uint32_t kStartObjectSize = 0x30;
constexpr uint32_t kSceneSize = 0x3c;
constexpr uint32_t kOfficerSize = 0x20;
constexpr uint32_t kResearchSize = 0x48;
constexpr uint32_t kOutcomeEntrySize = 0x0c;
constexpr int kSides = 7;
constexpr int kAlignments = 6;

} // namespace

Error ExeTables::load(const std::filesystem::path &path) {
    _calls.clear();
    _builders.clear();
    _builtAddresses.clear();
    if (Error err = _exe.load(path))
        return err;
    const ExeImage::Section *text = _exe.section(".text");
    if (!text)
        return Error::fail(path.filename().string() + ": no .text section");
    std::vector<X86Copy> copies;
    std::vector<X86Store> stores;
    _calls = x86ScanCalls(_exe, text->va, text->va + text->size, &copies, &stores);
    _stored.clear();
    for (const X86Store &st : stores)
        _stored.emplace(st.address, st.value);

    for (size_t i = 0; i < _calls.size(); ++i) {
        const X86Call &c = _calls[i];
        if (c.self.kind != X86Value::Kind::kImm || _exe.inCode(c.self.v) || !_exe.mapped(c.self.v))
            continue;
        // A copy constructor given a local record: the object is a copy of that record.
        if (c.args.size() == 1 && c.args[0].kind == X86Value::Kind::kStack && c.args[0].object >= 0) {
            _builders[c.self.v] = c.args[0].object;
            continue;
        }
        auto [it, added] = _builders.emplace(c.self.v, int(i));
        if (!added && _calls[size_t(it->second)].args.empty() && !c.args.empty())
            it->second = int(i);
    }
    for (const X86Copy &cp : copies)
        if (cp.object >= 0)
            _builders.emplace(cp.address, cp.object);
    _builtAddresses.reserve(_builders.size());
    for (const auto &[addr, call] : _builders)
        _builtAddresses.push_back(addr);
    std::sort(_builtAddresses.begin(), _builtAddresses.end());
    return Error::success();
}

const X86Call *ExeTables::builder(uint32_t addr) const {
    auto it = _builders.find(addr);
    return it == _builders.end() ? nullptr : &_calls[size_t(it->second)];
}

std::vector<const X86Call *> ExeTables::table(uint32_t addr, int count, uint32_t stride) const {
    std::vector<const X86Call *> out;
    if (addr == 0 || count <= 0)
        return out;
    if (stride == 0 && count > 1) {
        auto it = std::upper_bound(_builtAddresses.begin(), _builtAddresses.end(), addr);
        if (it == _builtAddresses.end())
            return out;
        stride = *it - addr;
    }
    for (int i = 0; i < count; ++i)
        if (const X86Call *c = builder(addr + uint32_t(i) * stride))
            out.push_back(c);
    return out;
}

bool ExeTables::imm(const X86Call &c, size_t i, uint32_t &out) {
    if (i >= c.args.size() || c.args[i].kind != X86Value::Kind::kImm)
        return false;
    out = c.args[i].v;
    return true;
}

uint32_t ExeTables::immOr(const X86Call &c, size_t i, uint32_t fallback) {
    uint32_t v;
    return imm(c, i, v) ? v : fallback;
}

std::vector<std::pair<int, uint32_t>> ExeTables::stockUnits(const X86Call &stock) const {
    // Its arguments copy units built just before: each a (material, kg) pair.
    // Costs are passed the same way.
    std::vector<std::pair<int, uint32_t>> out;
    std::vector<int> seen;
    for (const X86Value &a : stock.args) {
        if (a.kind != X86Value::Kind::kField || a.v != 0 || a.object < 0)
            continue;
        const X86Call &unit = _calls[size_t(a.object)];
        if (unit.target != builders::kStockUnit || std::find(seen.begin(), seen.end(), a.object) != seen.end())
            continue;
        seen.push_back(a.object);
        const uint32_t material = immOr(unit, 0);
        const uint32_t kg = immOr(unit, 1);
        if (material != 0)
            out.push_back({int(material), kg});
    }
    // The chain is passed newest first; give it in the order it was built.
    std::reverse(out.begin(), out.end());
    return out;
}

std::vector<ExeLevel> ExeTables::levels() const {
    std::vector<ExeLevel> out;
    for (const X86Call &c : _calls) {
        if (c.target != builders::kLevel || c.args.size() < 13)
            continue;
        ExeLevel lv;
        lv.record = &c;
        lv.address = c.self.kind == X86Value::Kind::kImm ? c.self.v : 0;
        lv.name = _exe.wstr(immOr(c, 0));
        lv.map = immOr(c, 1);
        lv.planet = int(immOr(c, 2));
        for (int a = 0; a < kAlignments; ++a)
            lv.strings[size_t(a)] = immOr(c, size_t(4 + a));

        // Briefings: a table of one Briefing object per alignment.
        if (const uint32_t briefings = immOr(c, 12); briefings && _exe.mapped(briefings))
            for (int a = 0; a < kAlignments; ++a)
                if (const X86Call *b = builder(_exe.u32(briefings + uint32_t(4 * a)));
                    b && b->target == builders::kBriefing)
                    lv.briefing[size_t(a)] = table(immOr(*b, 0), int(immOr(*b, 1)), kSceneSize);

        // Sides: the level data's table of 7 side setups.
        const X86Call *data = builder(immOr(c, 3));
        const uint32_t races = data && data->target == builders::kLevelData ? immOr(*data, 2) : 0;
        for (int slot = 0; races && slot < kSides; ++slot) {
            const uint32_t addr = _exe.u32(races + uint32_t(4 * slot));
            const X86Call *s = addr ? builder(addr) : nullptr;
            if (!s || s->target != builders::kSideSetup)
                continue;
            ExeSide side;
            side.slot = slot;
            side.address = addr;
            side.setup = s;
            side.orders = table(immOr(*s, 0), int(immOr(*s, 1)), kOrderSize);
            side.scriptNodes = table(immOr(*s, 2), int(immOr(*s, 3)), kScriptNodeSize);
            side.startObjects = table(immOr(*s, 4), int(immOr(*s, 5)), kStartObjectSize);
            if (const uint32_t sel = immOr(*s, 6); sel)
                for (uint32_t i = 0, n = immOr(*s, 7); i < n && i < 256; ++i)
                    side.selectionSets.push_back(_exe.wstr(_exe.u32(sel + 4 * i)));
            side.startUnlocks = immOr(*s, 10);
            side.research = table(immOr(*s, 12), int(immOr(*s, 13)), kResearchSize);
            if (const X86Call *p = builder(immOr(*s, 14)); p && p->target == builders::kStances) {
                side.hasStances = true;
                for (int k = 0; k < kSides; ++k) {
                    side.stance[size_t(k)] = int(immOr(*p, size_t(2 * k)));
                    side.tolerance[size_t(k)] = int(immOr(*p, size_t(2 * k + 1)));
                }
            }
            if (const X86Call *st = builder(immOr(*s, 15)); st && st->target == builders::kStock) {
                side.hasStock = true;
                side.stock = stockUnits(*st);
            }
            side.officers = table(immOr(*s, 17), int(immOr(*s, 18)), kOfficerSize);
            for (int k = 0; k < 2; ++k)
                if (const X86Call *l = builder(immOr(*s, size_t(19 + k))); l && l->target == builders::kList)
                    (k ? side.fail : side.pass) = table(immOr(*l, 1), int(immOr(*l, 0)), kOutcomeEntrySize);
            lv.sides.push_back(std::move(side));
        }
        out.push_back(std::move(lv));
    }
    return out;
}

uint32_t ExeTables::word(uint32_t addr) const {
    auto it = _stored.find(addr);
    return it != _stored.end() ? it->second : _exe.u32(addr);
}

std::vector<uint32_t> ExeTables::words(uint32_t addr, int count) const {
    std::vector<uint32_t> out;
    for (int i = 0; i < count; ++i)
        out.push_back(word(addr + uint32_t(4 * i)));
    return out;
}

std::vector<std::vector<uint32_t>> ExeTables::indexedTables(uint32_t addr, int count, int n) const {
    std::vector<std::vector<uint32_t>> out(size_t(count) + 1);
    for (int i = 1; i <= count; ++i)
        if (const uint32_t p = word(addr + uint32_t(4 * i)); p && _exe.mapped(p))
            out[size_t(i)] = words(p, n);
    return out;
}

std::vector<ExeBuildEntry> ExeTables::buildEntries() const {
    std::vector<ExeBuildEntry> out;
    for (const X86Call &c : _calls) {
        if (c.target != builders::kBuildEntry || c.args.size() < 7)
            continue;
        ExeBuildEntry e;
        e.address = c.self.kind == X86Value::Kind::kImm ? c.self.v : 0;
        e.name = _exe.cstr(immOr(c, 0));
        e.locks = int(immOr(c, 1));
        e.type = int(immOr(c, 2));
        for (size_t k = 0; k < 4; ++k)
            e.needs[k] = int(immOr(c, 3 + k));
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<ExeCost> ExeTables::costs() const {
    std::vector<ExeCost> out;
    for (const X86Call &c : _calls) {
        if (c.target != builders::kCost || c.args.size() < 2)
            continue;
        ExeCost e;
        e.type = int(immOr(c, 0));
        e.value = immOr(c, 1);
        e.units = stockUnits(c);
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<ExePlanet> ExeTables::planets() const {
    std::vector<ExePlanet> out;
    auto colour = [&](uint32_t addr, std::array<float, 3> &rgb) {
        for (size_t k = 0; k < 3; ++k) {
            const uint32_t bits = word(addr + uint32_t(4 * k));
            float f;
            std::memcpy(&f, &bits, sizeof f);
            rgb[k] = f;
        }
    };
    for (const X86Call &c : _calls) {
        if (c.target != builders::kPlanet || c.args.size() < 14)
            continue;
        ExePlanet p;
        p.record = &c;
        p.address = c.self.kind == X86Value::Kind::kImm ? c.self.v : 0;
        p.terrain = int(immOr(c, 0));
        p.sky = int(immOr(c, 1));
        for (size_t k = 0; k < 3; ++k)
            p.decor[k] = int(immOr(c, 2 + k));
        p.systemType = int(immOr(c, 5));
        p.systemModel = immOr(c, 6);
        for (size_t k = 0; k < 4; ++k)
            p.ambientSounds[k] = immOr(c, 7 + k);
        colour(immOr(c, 11), p.fog);
        colour(immOr(c, 12), p.ambient);
        colour(immOr(c, 13), p.diffuse);
        out.push_back(std::move(p));
    }
    return out;
}

} // namespace reluva::newworlds
