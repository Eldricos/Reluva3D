// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/objects.h"

#include "common/fs.h"

namespace reluva::jedi {

namespace {

// 16384 to a turn, but for the constant the game keeps, which has too few
// places (0xe0cf9).
constexpr double kAnglesPerDegree = 45.5111;

int toAngle(float degrees) {
    return int16_t(int64_t(double(degrees) * kAnglesPerDegree));
}

bool has(std::string_view line, std::string_view text) {
    return line.find(text) != std::string_view::npos;
}

// Hands `take` each setting from the line after SEQ to SEQEND.
template<typename Take>
void readSequence(TextLines &lines, Take take) {
    while (lines.next()) {
        std::vector<std::string> parts = words(lines.text());
        if (parts[0] == "SEQEND")
            return;
        std::string name = std::move(parts[0]);
        parts.erase(parts.begin());
        take(Setting{std::move(name), std::move(parts)});
    }
}

} // namespace

Error parseObjects(const std::vector<uint8_t> &data, LevelObjects &out) {
    out = {};
    TextLines lines(data, Comments::kC);
    int major = 0;
    int minor = 0;
    lines.next();
    if (!LineScan(lines.text()).is("O").number(major).is(".").number(minor).ok() || major != 1 || minor != 1)
        return lines.fail("not O 1.1");

    struct List {
        const char *heading;
        const char *keyword;
        std::vector<std::string> &names;
    };
    const List lists[] = {{"PODS", "POD:", out.models},
                          {"SPRS", "SPR:", out.sprites},
                          {"FMES", "FME:", out.frames},
                          {"SOUNDS", "SOUND:", out.sounds}};
    int expected = -1;
    bool sequence = false; // whether the last object may still have one
    while (lines.next()) {
        const std::string_view line = lines.text();
        int count = 0;
        if (expected < 0) {
            for (const List &list : lists)
                if (LineScan(line).is(list.heading).number(count).ok()) {
                    std::string name;
                    for (int i = 0; i < count; ++i) {
                        if (!lines.next() || !LineScan(lines.text()).is(list.keyword).word(name).ok())
                            return lines.fail(std::string("no ") + list.keyword);
                        list.names.push_back(name);
                    }
                    break;
                }
            if (LineScan(line).is("OBJECTS").number(count).ok())
                expected = count;
            continue;
        }

        if (sequence && has(line, "SEQ")) {
            readSequence(lines, [&](Setting s) { out.objects.back().settings.push_back(std::move(s)); });
            sequence = false;
            continue;
        }
        if (int(out.objects.size()) == expected)
            break;
        LevelObjects::Object o;
        float pitch = 0;
        float yaw = 0;
        float roll = 0;
        LineScan scan(line);
        scan.is("CLASS:").word(o.kind).is("DATA:").number(o.data);
        scan.is("X:").fixed(o.x).is("Y:").fixed(o.y).is("Z:").fixed(o.z);
        scan.is("PCH:").number(pitch).is("YAW:").number(yaw).is("ROL:").number(roll).is("DIFF:").number(o.difficulty);
        // The game takes one with nothing after PCH.
        sequence = scan.read() > 5;
        if (!sequence)
            continue;
        o.pitch = toAngle(pitch);
        o.yaw = toAngle(yaw);
        o.roll = toAngle(roll);
        out.objects.push_back(std::move(o));
    }
    if (expected < 0)
        return lines.fail("no OBJECTS");
    if (int(out.objects.size()) < expected)
        return lines.fail(std::to_string(out.objects.size()) + " objects, not " + std::to_string(expected));
    return Error::success();
}

Error parseScript(const std::vector<uint8_t> &data, LevelScript &out) {
    out = {};
    TextLines lines(data, Comments::kC);
    float version = 0;
    lines.next();
    if (!LineScan(lines.text()).is("INF").number(version).ok() || version != 1.0f)
        return lines.fail("not INF 1.0");
    int count = -1;
    while (count < 0 && lines.next())
        LineScan(lines.text()).is("ITEMS").number(count);
    if (count < 0)
        return lines.fail("no ITEMS");
    // The count is only the most there may be: the game's own files give
    // more than they have.
    while (int(out.items.size()) < count && lines.next()) {
        LevelScript::Item item;
        LineScan scan(lines.text());
        scan.is("ITEM:").word(item.kind).is("NAME:").word(item.name).is("NUM:").number(item.wall);
        if (scan.read() == 0)
            continue;
        if (!lines.next() || !has(lines.text(), "SEQ"))
            return lines.fail("no SEQ");
        readSequence(lines, [&](Setting s) {
            if (s.name == "CLASS:") {
                LevelScript::Part part;
                if (!s.values.empty())
                    part.kind = s.values[0];
                if (s.values.size() > 1)
                    part.type = s.values[1];
                item.parts.push_back(std::move(part));
            } else {
                (item.parts.empty() ? item.settings : item.parts.back().settings).push_back(std::move(s));
            }
        });
        out.items.push_back(std::move(item));
    }
    return Error::success();
}

Error parseGoals(const std::vector<uint8_t> &data, std::vector<Goal> &out) {
    constexpr int kMostGoals = 10;
    out.clear();
    TextLines lines(data, Comments::kHash);
    int major = 0;
    int minor = 0;
    lines.next();
    if (!LineScan(lines.text()).is("GOL").number(major).is(".").number(minor).ok() || major != 1 || minor != 0)
        return lines.fail("not GOL 1.0");
    while (lines.next()) {
        Goal goal;
        std::string kind;
        // Anything else is passed over, as in the game.
        if (!LineScan(lines.text()).is("GOAL:").number(goal.number).word(kind).number(goal.value).ok() ||
            goal.number < 0 || goal.number >= kMostGoals)
            continue;
        kind = fs::toLower(kind);
        if (kind != "item:" && kind != "trig:")
            continue;
        goal.isItem = kind == "item:";
        out.push_back(goal);
    }
    return Error::success();
}

} // namespace reluva::jedi
