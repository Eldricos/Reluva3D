// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/mission.h"

#include "common/bytes.h"

#include <algorithm>

namespace reluva::xwing {

namespace {

constexpr size_t kTeams = 10;
// A goal's points are in these (0x4d1b51).
constexpr int kPoints = 250;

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

Mission::Trigger trigger(const uint8_t *p) {
    return {p[0], p[1], p[2], p[3], int16_t(readLE16(p + 4))};
}

// Two of 6 bytes each, and at 14 whether one's enough (0x4d1b80).
Mission::Triggers triggers(const uint8_t *p) {
    return {trigger(p), trigger(p + 6), p[14] != 0};
}

// Whether a condition isn't always so, nor never: what fills a goal not used.
bool asks(int condition) {
    return condition != 0 && condition != 10;
}

// Minutes, then seconds.
int minutes(const uint8_t *p) {
    return p[0] * 60 + p[1];
}

Mission::Order order(const uint8_t *p) {
    Mission::Order o;
    o.command = p[0];
    o.throttle = p[1];
    o.variables = {p[2], p[3], p[4]};
    // The first pair comes last, and in the other each kind is apart from its number.
    o.targets = {{{{p[0xc], p[0xd]}, {p[0xe], p[0xf]}, p[0x10] != 0}, {{p[6], p[8]}, {p[7], p[9]}, p[0xa] != 0}}};
    for (size_t w = 0; w < o.path.size(); ++w)
        o.path[w] = point(p + 0x14 + w * 8);
    return o;
}

Mission::Group group(const uint8_t *p) {
    constexpr size_t kName = 20;
    constexpr size_t kOrderSize = 0x94;
    constexpr size_t kGoals = 8;
    constexpr size_t kGoalSize = 80;
    Mission::Group g;
    g.name = field(p, kName);
    g.cargo = field(p + 0x28, kName);
    g.craft = p[0x6b];
    g.count = p[0x6c];
    g.side = p[0x70];
    g.team = p[0x71];
    g.warhead = p[0x6e];
    g.beam = p[0x6f];
    g.countermeasure = p[0xdc7];
    g.skill = p[0x72];
    g.waves = p[0x7a];
    g.player = p[0x7d];
    g.difficulty = p[0x87];
    g.arrival = {triggers(p + 0x88), triggers(p + 0x98)};
    g.eitherArrival = p[0xa8] != 0;
    g.arrivalDelay = minutes(p + 0xaa);
    g.departure = triggers(p + 0xac);
    g.departureDelay = minutes(p + 0xbc);
    for (size_t r = 0; r < kRegions; ++r)
        for (size_t i = 0; i < kOrders; ++i)
            g.orders[r][i] = order(p + 0xca + (r * kOrders + i) * kOrderSize);
    for (size_t i = 0; i < kGoals; ++i)
        if (const uint8_t *from = p + 0xb0a + i * kGoalSize; from[0] <= 3 && asks(from[1])) {
            Mission::Group::Goal goal;
            goal.kind = Mission::GoalKind(from[0]);
            goal.condition = from[1];
            goal.amount = from[2];
            goal.points = int8_t(from[3]) * kPoints;
            for (size_t t = 0; t < kTeams; ++t)
                goal.teams |= uint32_t(from[4 + t] == 1) << t;
            g.goals.push_back(goal);
        }
    for (size_t i = 0; i < g.starts.size(); ++i) {
        g.starts[i] = point(p + 0xd8a + i * 8);
        g.startRegions[i] = p[0xdaa + i];
    }
    return g;
}

// How many values each of a briefing's events takes (0x5eec90); -1 for no event.
int eventValues(int what) {
    constexpr std::array<int8_t, 32> kValues = {-1, 0, -1, 0, 1, 1, 2, 2, 0, 1, 1, 1, 1, 1, 1, 1,
                                                1,  0, 4,  4, 4, 4, 4, 4, 4, 4, 3, 2, 3, 2, 1, 1};
    constexpr int kEnd = 34;
    if (what == kEnd)
        return 0;
    return what >= 0 && what < int(kValues.size()) ? kValues[size_t(what)] : -1;
}

// `size` bytes: 5 words, the fourth of them how many words of events follow.
bool readEvents(const uint8_t *p, size_t size, std::vector<Mission::Briefing::Event> &out) {
    constexpr size_t kFirst = 5;
    const size_t end = kFirst + readLE16(p + 6);
    if (end > size / 2)
        return false;
    for (size_t i = kFirst; i < end;) {
        if (i + 2 > end)
            return false;
        Mission::Briefing::Event e{readLE16(p + i * 2), readLE16(p + i * 2 + 2), {}};
        const int values = eventValues(e.what);
        i += 2;
        if (values < 0 || i + size_t(values) > end)
            return false;
        for (int v = 0; v < values; ++v, ++i)
            e.values.push_back(int16_t(readLE16(p + i * 2)));
        out.push_back(std::move(e));
    }
    return true;
}

} // namespace

// 0x4d64c0
int delaySeconds(int code) {
    if (code < 20)
        return code;
    return code < 196 ? code * 5 - 80 : code * 10 - 1060;
}

// As the game's flight reads it, from 0x420308 on.
Error parseMission(const std::vector<uint8_t> &data, Mission &out) {
    constexpr int kVersion = 18;
    constexpr size_t kHeader = 0x23ea;
    constexpr size_t kGroup = 0xe3e;
    constexpr size_t kMessage = 0xa0;
    constexpr size_t kGoal = 0x7a;
    constexpr int kGoalKinds = 3;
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
    m.type = header[0x23a6];
    m.timeLimit = header[0x23a8];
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
            m.messages.push_back({number,
                                  field(p, 64),
                                  {triggers(p + 0x5a), triggers(p + 0x6a)},
                                  p[0x8b] != 0,
                                  delaySeconds(p[0x8a]),
                                  p[0x8c]});
    }
    for (size_t t = 0; t < kTeams; ++t)
        for (int i = 0, goals = parts.word(); i < goals; ++i)
            if (const uint8_t *p = parts.take(kGoal); p && i < kGoalKinds) {
                const Mission::TeamGoal goal{
                    Mission::GoalKind(i), {triggers(p), triggers(p + 16)}, p[49] != 0, int8_t(p[51]) * kPoints};
                if (asks(goal.when[0].first.condition))
                    m.teamGoals[t].push_back(goal);
            }
    for (size_t t = 0; t < kTeams; ++t)
        if (parts.word())
            if (const uint8_t *p = parts.take(kTeam))
                m.teams[t] = field(p, 18);
    // Its events have more room in the missions marked 0x62: all the game has.
    const size_t events = header[0x23ad] == 0x62 ? 0x320a : 0xc8a;
    for (Mission::Briefing &b : m.briefings) {
        if (const uint8_t *p = parts.take(events); p && !readEvents(p, events, b.events))
            return Error::fail("a briefing's events are damaged");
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
                g.goalTexts.push_back(std::move(text));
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
