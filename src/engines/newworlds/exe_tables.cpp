// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/exe_tables.h"

#include <algorithm>
#include <cstring>

namespace reluva::newworlds {

namespace {

// Arrays whose record size the walk can't tell from the objects alone.
constexpr uint32_t kDirectorSize = 0x170;
constexpr uint32_t kLobbyistSize = 0xe4;
constexpr uint32_t kConstructSize = 0x30;
constexpr uint32_t kSceneSize = 0x3c;
constexpr uint32_t kStaffSize = 0x20;
constexpr uint32_t kResearchSize = 0x48;
constexpr uint32_t kBindingSize = 0x0c;
constexpr int kSides = 7;
constexpr int kAlignments = 6;

} // namespace

Error ExeTables::load(const std::filesystem::path& path) {
    calls_.clear();
    builders_.clear();
    builtAddresses_.clear();
    if (Error err = exe_.load(path))
        return err;
    const ExeImage::Section* text = exe_.section(".text");
    if (!text)
        return Error::fail(path.filename().string() + ": no .text section");
    std::vector<X86Copy> copies;
    std::vector<X86Store> stores;
    calls_ = x86ScanCalls(exe_, text->va, text->va + text->size, &copies, &stores);
    stored_.clear();
    for (const X86Store& st : stores)
        stored_.emplace(st.address, st.value);

    for (size_t i = 0; i < calls_.size(); ++i) {
        const X86Call& c = calls_[i];
        if (c.self.kind != X86Value::Kind::Imm || exe_.inCode(c.self.v) || !exe_.mapped(c.self.v))
            continue;
        // A copy constructor given a local record: the object is a copy of that record.
        if (c.args.size() == 1 && c.args[0].kind == X86Value::Kind::Stack && c.args[0].object >= 0) {
            builders_[c.self.v] = c.args[0].object;
            continue;
        }
        auto [it, added] = builders_.emplace(c.self.v, int(i));
        if (!added && calls_[size_t(it->second)].args.empty() && !c.args.empty())
            it->second = int(i);
    }
    for (const X86Copy& cp : copies)
        if (cp.object >= 0)
            builders_.emplace(cp.address, cp.object);
    builtAddresses_.reserve(builders_.size());
    for (const auto& [addr, call] : builders_)
        builtAddresses_.push_back(addr);
    std::sort(builtAddresses_.begin(), builtAddresses_.end());
    return Error::success();
}

const X86Call* ExeTables::builder(uint32_t addr) const {
    auto it = builders_.find(addr);
    return it == builders_.end() ? nullptr : &calls_[size_t(it->second)];
}

std::vector<const X86Call*> ExeTables::table(uint32_t addr, int count, uint32_t stride) const {
    std::vector<const X86Call*> out;
    if (addr == 0 || count <= 0)
        return out;
    if (stride == 0 && count > 1) {
        auto it = std::upper_bound(builtAddresses_.begin(), builtAddresses_.end(), addr);
        if (it == builtAddresses_.end())
            return out;
        stride = *it - addr;
    }
    for (int i = 0; i < count; ++i)
        if (const X86Call* c = builder(addr + uint32_t(i) * stride))
            out.push_back(c);
    return out;
}

bool ExeTables::imm(const X86Call& c, size_t i, uint32_t& out) {
    if (i >= c.args.size() || c.args[i].kind != X86Value::Kind::Imm)
        return false;
    out = c.args[i].v;
    return true;
}

uint32_t ExeTables::immOr(const X86Call& c, size_t i, uint32_t fallback) {
    uint32_t v;
    return imm(c, i, v) ? v : fallback;
}

std::vector<std::pair<int, uint32_t>> ExeTables::stockUnits(const X86Call& stock) const {
    // Its arguments copy units built just before: each a (material, kg) pair.
    // Costs are passed the same way.
    std::vector<std::pair<int, uint32_t>> out;
    std::vector<int> seen;
    for (const X86Value& a : stock.args) {
        if (a.kind != X86Value::Kind::Field || a.v != 0 || a.object < 0)
            continue;
        const X86Call& unit = calls_[size_t(a.object)];
        if (unit.target != exector::StockUnit || std::find(seen.begin(), seen.end(), a.object) != seen.end())
            continue;
        seen.push_back(a.object);
        const uint32_t material = immOr(unit, 0), kg = immOr(unit, 1);
        if (material != 0)
            out.push_back({int(material), kg});
    }
    // The chain is passed newest first; give it in the order it was built.
    std::reverse(out.begin(), out.end());
    return out;
}

std::vector<ExeLevel> ExeTables::levels() const {
    std::vector<ExeLevel> out;
    for (const X86Call& c : calls_) {
        if (c.target != exector::Level || c.args.size() < 13)
            continue;
        ExeLevel lv;
        lv.record = &c;
        lv.address = c.self.kind == X86Value::Kind::Imm ? c.self.v : 0;
        lv.name = exe_.wstr(immOr(c, 0));
        lv.map = immOr(c, 1);
        lv.planet = int(immOr(c, 2));
        for (int a = 0; a < kAlignments; ++a)
            lv.strings[size_t(a)] = immOr(c, size_t(4 + a));

        // Briefings: a table of one Briefing object per alignment.
        if (const uint32_t briefings = immOr(c, 12); briefings && exe_.mapped(briefings))
            for (int a = 0; a < kAlignments; ++a)
                if (const X86Call* b = builder(exe_.u32(briefings + uint32_t(4 * a))); b && b->target == exector::Briefing)
                    lv.briefing[size_t(a)] = table(immOr(*b, 0), int(immOr(*b, 1)), kSceneSize);

        // Sides: the level data's table of 7 side setups.
        const X86Call* data = builder(immOr(c, 3));
        const uint32_t races = data && data->target == exector::LevelData ? immOr(*data, 2) : 0;
        for (int slot = 0; races && slot < kSides; ++slot) {
            const uint32_t addr = exe_.u32(races + uint32_t(4 * slot));
            const X86Call* s = addr ? builder(addr) : nullptr;
            if (!s || s->target != exector::SideSetup)
                continue;
            ExeSide side;
            side.slot = slot;
            side.address = addr;
            side.setup = s;
            side.lobbyists = table(immOr(*s, 0), int(immOr(*s, 1)), kLobbyistSize);
            side.directors = table(immOr(*s, 2), int(immOr(*s, 3)), kDirectorSize);
            side.constructs = table(immOr(*s, 4), int(immOr(*s, 5)), kConstructSize);
            if (const uint32_t sel = immOr(*s, 6); sel)
                for (uint32_t i = 0, n = immOr(*s, 7); i < n && i < 256; ++i)
                    side.selectionSets.push_back(exe_.wstr(exe_.u32(sel + 4 * i)));
            side.preTriggers = immOr(*s, 10);
            side.research = table(immOr(*s, 12), int(immOr(*s, 13)), kResearchSize);
            if (const X86Call* p = builder(immOr(*s, 14)); p && p->target == exector::Posture) {
                side.hasPosture = true;
                for (int k = 0; k < kSides; ++k) {
                    side.stance[size_t(k)] = int(immOr(*p, size_t(2 * k)));
                    side.tolerance[size_t(k)] = int(immOr(*p, size_t(2 * k + 1)));
                }
            }
            if (const X86Call* st = builder(immOr(*s, 15)); st && st->target == exector::Stock) {
                side.hasStock = true;
                side.stock = stockUnits(*st);
            }
            side.staff = table(immOr(*s, 17), int(immOr(*s, 18)), kStaffSize);
            for (int k = 0; k < 2; ++k)
                if (const X86Call* l = builder(immOr(*s, size_t(19 + k))); l && l->target == exector::List)
                    (k ? side.fail : side.pass) = table(immOr(*l, 1), int(immOr(*l, 0)), kBindingSize);
            lv.sides.push_back(std::move(side));
        }
        out.push_back(std::move(lv));
    }
    return out;
}

uint32_t ExeTables::word(uint32_t addr) const {
    auto it = stored_.find(addr);
    return it != stored_.end() ? it->second : exe_.u32(addr);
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
        if (const uint32_t p = word(addr + uint32_t(4 * i)); p && exe_.mapped(p))
            out[size_t(i)] = words(p, n);
    return out;
}

std::vector<ExeBuildEntry> ExeTables::buildEntries() const {
    std::vector<ExeBuildEntry> out;
    for (const X86Call& c : calls_) {
        if (c.target != exector::BuildEntry || c.args.size() < 7)
            continue;
        ExeBuildEntry e;
        e.address = c.self.kind == X86Value::Kind::Imm ? c.self.v : 0;
        e.name = exe_.cstr(immOr(c, 0));
        e.triggers = int(immOr(c, 1));
        e.type = int(immOr(c, 2));
        for (size_t k = 0; k < 4; ++k)
            e.needs[k] = int(immOr(c, 3 + k));
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<ExeCost> ExeTables::costs() const {
    std::vector<ExeCost> out;
    for (const X86Call& c : calls_) {
        if (c.target != exector::Cost || c.args.size() < 2)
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
    auto colour = [&](uint32_t addr, std::array<float, 3>& rgb) {
        for (size_t k = 0; k < 3; ++k) {
            const uint32_t bits = word(addr + uint32_t(4 * k));
            float f;
            std::memcpy(&f, &bits, sizeof f);
            rgb[k] = f;
        }
    };
    for (const X86Call& c : calls_) {
        if (c.target != exector::Planet || c.args.size() < 14)
            continue;
        ExePlanet p;
        p.record = &c;
        p.address = c.self.kind == X86Value::Kind::Imm ? c.self.v : 0;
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
