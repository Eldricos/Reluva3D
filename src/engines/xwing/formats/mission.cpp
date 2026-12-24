// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/mission.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::xwing {

namespace {

constexpr size_t kTeams = 10;

// A string in a field of `size` bytes: to its first zero byte, or all of it.
std::string field(const uint8_t *p, size_t size) {
    return std::string(p, std::find(p, p + size, uint8_t(0)));
}

// Takes the file's parts one after the other. Once one is cut short, `ok`
// is false and the rest are empty.
class Parts {
public:
    explicit Parts(const std::vector<uint8_t> &data) : _p(data.data()), _left(data.size()) {}

    const uint8_t *take(size_t n) {
        if (n > _left) {
            ok = false;
            _left = 0;
            return nullptr;
        }
        const uint8_t *p = _p;
        _p += n;
        _left -= n;
        return p;
    }
    int word() {
        const uint8_t *p = take(2);
        return p ? readLE16(p) : 0;
    }
    // A length and that many characters.
    std::string counted() {
        const auto n = size_t(word());
        const uint8_t *p = take(n);
        return p ? field(p, n) : std::string();
    }
    // A zero byte for none, or a field of 64.
    std::string optional() {
        const uint8_t *p = take(1);
        if (!p || *p == 0)
            return {};
        const uint8_t *rest = take(63);
        return rest ? field(p, 64) : std::string();
    }
    size_t left() const { return _left; }

    bool ok = true;

private:
    const uint8_t *_p;
    size_t _left;
};

Mission::Point point(const uint8_t *p) {
    return {int16_t(readLE16(p)), int16_t(readLE16(p + 2)), int16_t(readLE16(p + 4)), readLE16(p + 6) != 0};
}

Mission::Group group(const uint8_t *p) {
    constexpr size_t kName = 20;
    constexpr size_t kOrderSize = 0x94;
    Mission::Group g;
    g.name = field(p, kName);
    g.cargo = field(p + 0x28, kName);
    g.craft = p[0x6b];
    g.count = p[0x6c];
    g.side = p[0x70];
    g.team = p[0x71];
    for (size_t r = 0; r < kRegions; ++r)
        for (size_t i = 0; i < kOrders; ++i) {
            const uint8_t *from = p + 0xca + (r * kOrders + i) * kOrderSize;
            Mission::Order &order = g.orders[r][i];
            order.command = from[0];
            for (size_t w = 0; w < order.path.size(); ++w)
                order.path[w] = point(from + 0x14 + w * 8);
        }
    for (size_t i = 0; i < g.starts.size(); ++i) {
        g.starts[i] = point(p + 0xd8a + i * 8);
        g.startRegions[i] = p[0xdaa + i];
    }
    return g;
}

} // namespace

// As the game's flight reads it, from 0x420308 on.
Error parseMission(const std::vector<uint8_t> &data, Mission &out) {
    constexpr int kVersion = 18;
    constexpr size_t kHeader = 0x23ea;
    constexpr size_t kGroup = 0xe3e;
    constexpr size_t kMessage = 0xa0;
    constexpr size_t kGoal = 0x7a;
    constexpr size_t kTeam = 0x1e5;
    constexpr size_t kIcon = 24;
    constexpr size_t kIcons = 192;
    constexpr size_t kTexts = 128;
    constexpr size_t kLongText = 0x1000;
    out = Mission();
    Parts parts(data);
    Mission m;
    m.version = parts.word();
    if (m.version != kVersion)
        return Error::fail("not a mission of X-Wing Alliance's");
    const int groups = parts.word();
    const int messages = parts.word();
    const uint8_t *header = parts.take(kHeader);
    if (!header)
        return Error::fail("its header is cut short");
    for (size_t i = 0; i < m.sides.size(); ++i)
        m.sides[i] = field(header + 0xe + i * 20, 20);
    for (size_t i = 0; i < m.regions.size(); ++i)
        m.regions[i] = field(header + 0x5e + i * 0x84, 0x84);
    for (int i = 0; i < groups; ++i)
        if (const uint8_t *p = parts.take(kGroup))
            m.groups.push_back(group(p));
    for (int i = 0; i < messages; ++i) {
        const int number = parts.word();
        if (const uint8_t *p = parts.take(kMessage))
            m.messages.push_back({number, field(p, 64)});
    }
    for (size_t t = 0; t < kTeams; ++t)
        parts.take(size_t(parts.word()) * kGoal);
    for (size_t t = 0; t < kTeams; ++t)
        if (parts.word())
            if (const uint8_t *p = parts.take(kTeam))
                m.teams[t] = field(p, 18);
    // Its events have more room in the missions marked 0x62: all the game has.
    const size_t events = header[0x23ad] == 0x62 ? 0x320a : 0xc8a;
    for (Mission::Briefing &b : m.briefings) {
        parts.take(events);
        parts.take(kIcons * kIcon);
        parts.take(kTeams);
        for (auto *texts : {&b.labels, &b.texts}) {
            for (size_t i = 0; i < kTexts && parts.ok; ++i)
                texts->push_back(parts.counted());
            while (!texts->empty() && texts->back().empty())
                texts->pop_back();
        }
    }
    // The designers' own notes, which the game passes over (0x420e5f).
    parts.take(0x8000);
    for (Mission::Group &g : m.groups)
        for (int i = 0; i < 8 * 3; ++i)
            if (std::string text = parts.optional(); !text.empty())
                g.goals.push_back(std::move(text));
    // The teams' goals' texts, and the orders': room for 192 groups, however many there are.
    for (size_t i = 0; i < kTeams * 7 * 4 * 3 + 192 * kRegions * kOrders && parts.ok; ++i)
        parts.optional();
    for (std::string *text : {&m.debriefing, &m.hints, &m.description})
        if (const uint8_t *p = parts.take(kLongText))
            *text = field(p, kLongText);
    if (!parts.ok)
        return Error::fail("it's cut short");
    if (parts.left() != 0)
        return Error::fail("more follows its end");
    out = std::move(m);
    return Error::success();
}

Error parseSkirmish(const std::vector<uint8_t> &data, Skirmish &out) {
    constexpr size_t kSize = 0x1448;
    constexpr size_t kSlots = 0x48;
    constexpr size_t kNames = 0x1304;
    constexpr size_t kField = 20; // a slot's bytes, and a name's
    out = Skirmish();
    if (data.size() != kSize)
        return Error::fail("not a skirmish");
    out.name = field(data.data(), 64);
    for (size_t i = 0; i < out.slots.size(); ++i) {
        if (readLE16(&data[kSlots + i * kField]) != i) {
            out = Skirmish();
            return Error::fail("not a skirmish");
        }
        out.slots[i].craft = readLE16(&data[kSlots + i * kField + 2]);
        out.slots[i].name = field(&data[kNames + i * kField], kField);
    }
    return Error::success();
}

} // namespace reluva::xwing
