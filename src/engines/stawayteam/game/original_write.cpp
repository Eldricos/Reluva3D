// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The original program's saves as Reluva writes them, for the program to
// load (docs/engines/stawayteam/systems/menus.md#writing-the-originals-saves).

#include "engines/stawayteam/formats/frame.h"
#include "engines/stawayteam/game/original_save.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>

namespace reluva::stawayteam {

namespace {

// A saved game's first four bytes when its text is compressed (0x5c7cf1).
constexpr uint32_t kCompressedSave = 1001;
// The picture's size, as the program's own saves have it.
constexpr int kPictureW = 129;
constexpr int kPictureH = 96;
// Banter Used's flags, one for each of Rules.txt's banters, as both of the
// program's saves have it; it grows as one past them is marked (0x5b49c0).
constexpr int kBanters = 14;

std::string number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

// An array of `count` items, counted as the program counts that one:
// Item Count, or Array Count.
TextObject &array(TextObject &o, const std::string &key, size_t count, bool arrayCount = false) {
    TextObject &a = addObject(o, key, "Array");
    addValue(a, arrayCount ? "Array Count" : "Item Count", std::to_string(count));
    return a;
}

// "0x0A3FA02C (CEntityBase)": the ID a reference names; empty if `value`
// isn't one.
std::string referenced(const std::string &value) {
    if (value.size() < 13 || value.compare(0, 2, "0x") != 0 || value[10] != ' ' || value[11] != '(' ||
        value.back() != ')')
        return {};
    for (size_t i = 2; i < 10; ++i)
        if (!std::isxdigit(static_cast<unsigned char>(value[i])))
            return {};
    return value.substr(0, 10);
}

void definedIds(const TextObject &o, std::set<std::string> &out) {
    for (const TextField &f : o.fields)
        if (f.object)
            definedIds(*f.object, out);
        else if (f.key == "Object ID")
            out.insert(f.value);
}

// Each reference to an object that's there, in the order they come; one to
// an object not written, nothing, as the program writes a reference to
// none. In a list it's taken out, with an update monitor's entry for a part
// not written: neither retail save has a list naming nothing.
void references(TextObject &o, const std::set<std::string> &defined, std::vector<std::string> &order,
                std::set<std::string> &seen) {
    const bool list = o.className == "Array";
    bool removed = false;
    for (auto it = o.fields.begin(); it != o.fields.end();) {
        TextField &f = *it;
        if (f.object) {
            references(*f.object, defined, order, seen);
            const std::string *part = f.object->value("Update Part");
            if (list && f.value == "CUpdateMonitorInfo" && part && part->empty()) {
                it = o.fields.erase(it);
                removed = true;
            } else {
                ++it;
            }
            continue;
        }
        const std::string id = referenced(f.value);
        if (!id.empty() && !defined.count(id)) {
            if (list) {
                it = o.fields.erase(it);
                removed = true;
                continue;
            }
            f.value.clear();
        } else if (!id.empty() && seen.insert(id).second) {
            order.push_back(id);
        }
        ++it;
    }
    if (removed)
        for (TextField &f : o.fields)
            if (f.key == "Item Count" || f.key == "Array Count")
                f.value = std::to_string(o.fields.size() - 1);
}

uint32_t adler32(const std::string &bytes) {
    uint32_t a = 1;
    uint32_t b = 0;
    for (const char c : bytes) {
        a = (a + uint8_t(c)) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

// A zlib stream of stored blocks: any inflater takes it, the program's as
// well (0x601910).
std::string storedZlib(const std::string &bytes) {
    std::string out = {char(0x78), char(0x01)};
    size_t at = 0;
    do {
        const size_t n = std::min<size_t>(bytes.size() - at, 0xffff);
        const bool last = at + n == bytes.size();
        out.push_back(char(last ? 1 : 0));
        out.push_back(char(n & 0xff));
        out.push_back(char(n >> 8));
        out.push_back(char(~n & 0xff));
        out.push_back(char((~n >> 8) & 0xff));
        out.append(bytes, at, n);
        at += n;
    } while (at < bytes.size());
    const uint32_t sum = adler32(bytes);
    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back(char(sum >> shift));
    return out;
}

image::Image scaled(const image::Image &from, int w, int h) {
    image::Image to;
    if (from.w <= 0 || from.h <= 0)
        return to;
    to.w = w;
    to.h = h;
    to.rgba.resize(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            std::copy_n(from.pixel(x * from.w / w, y * from.h / h), 4, to.pixel(x, y));
    return to;
}

Error writeBytes(const std::filesystem::path &path, const std::string &bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), std::streamsize(bytes.size()));
    return out ? Error::success() : Error::fail("can't write " + path.string());
}

std::string ownId(const TextObject &o) {
    const std::string *id = o.value("Object ID");
    return id ? *id : std::string();
}

} // namespace

void ObjectIds::avoid(const TextObject &o) {
    for (const TextField &f : o.fields)
        if (f.object) {
            avoid(*f.object);
        } else if (f.key == "Object ID") {
            const uint32_t id = uint32_t(std::strtoul(f.value.c_str(), nullptr, 16));
            if (id >= _next && id < 0xfffffff0u)
                _next = (id & ~0xfu) + 0x10;
        }
}

std::string ObjectIds::next() {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%08X", _next);
    _next += 0x10;
    return buf;
}

std::string ObjectIds::of(TextObject &o) {
    if (std::string id = ownId(o); !id.empty())
        return id;
    TextField f;
    f.key = "Object ID";
    f.value = next();
    o.fields.insert(o.fields.begin(), std::move(f));
    return o.fields.front().value;
}

std::string ObjectIds::ref(TextObject &o) {
    return of(o) + " (" + o.className + ")";
}

std::filesystem::path freeOriginalSavePath(const std::filesystem::path &folder) {
    for (int n = 1;; ++n) {
        char name[32];
        std::snprintf(name, sizeof name, "SaveGame%02d", n);
        std::error_code ec;
        bool taken = false;
        for (const char *ext : {".DSC", ".dsc", ".sav", ".SAV"})
            taken = taken || std::filesystem::exists(folder / (std::string(name) + ext), ec);
        if (!taken)
            return folder / (std::string(name) + ".DSC");
    }
}

Error writeOriginalGame(const std::filesystem::path &dsc, OriginalSaveOut &save) {
    // The maps' holder, the team's list and the game's data, one after
    // another (0x4f76f0, 0x5b6f90), the holder first naming where the
    // references' list begins, a number of fixed width put in after.
    TextObject holder;
    holder.className = "CLayerHolder";
    addValue(holder, "Referenced Object List Location", "0x00000000");
    addValue(holder, "Object ID", save.holderId);
    addValue(holder, "Current Active Layer", std::to_string(save.shownMap));
    for (std::unique_ptr<TextObject> &map : save.maps) {
        TextField &f = holder.fields.emplace_back();
        f.key = "Layer";
        f.value = map->className;
        f.object = std::move(map);
    }
    save.maps.clear();
    TextObject players;
    players.className = "CPlayerListHolder";
    addValue(players, "Object ID", save.playersId);
    TextObject &list = array(players, "Player", save.players.size());
    for (const std::string &ref : save.players)
        addValue(list, "Player", ref);
    if (!save.data)
        return Error::fail("no game data to save");

    std::set<std::string> defined;
    for (const TextObject *o : {&holder, &players, save.data.get()})
        definedIds(*o, defined);
    std::vector<std::string> referencedIds;
    std::set<std::string> seen;
    for (TextObject *o : {&holder, &players, save.data.get()})
        references(*o, defined, referencedIds, seen);

    std::string text = writeTextObject(holder) + writeTextObject(players) + writeTextObject(*save.data);
    char location[16];
    std::snprintf(location, sizeof location, "0x%08X", unsigned(text.size()));
    const std::string placeholder = "Referenced Object List Location=0x00000000";
    text.replace(text.find(placeholder) + placeholder.size() - 10, 10, location);
    text += "Referenced Objects\r\n{\r\n\t" + std::to_string(referencedIds.size()) + "\r\n";
    for (const std::string &id : referencedIds)
        text += "\t" + id + "\r\n";
    text += "}\r\n";

    std::string sav;
    for (const uint32_t v : {kCompressedSave, uint32_t(text.size())})
        for (int shift = 0; shift < 32; shift += 8)
            sav.push_back(char(v >> shift));
    sav += storedZlib(text);

    TextObject description;
    description.className = "CSaveGameDescription";
    addValue(description, "Version", "2");
    addValue(description, "Mission Time", number(save.missionTime));
    addValue(description, "Total Time", number(save.clock));
    addValue(description, "Mission", save.mission);
    addValue(description, "Mission Name", save.missionName);
    addValue(description, "Mission Desc", save.description);
    addValue(description, "Is In Game", "1");
    addValue(description, "Is Quick Save", "0");

    std::error_code ec;
    std::filesystem::create_directories(dsc.parent_path(), ec);
    std::filesystem::path path = dsc;
    if (Error err = writeBytes(path.replace_extension(".sav"), sav))
        return err;
    if (save.picture.w > 0) {
        const std::vector<uint8_t> frame = writeRawFrame(scaled(save.picture, kPictureW, kPictureH));
        if (Error err = writeBytes(path.replace_extension(".frm16"), std::string(frame.begin(), frame.end())))
            return err;
    }
    // The description last, as the load screen lists a save by it.
    return writeBytes(dsc, writeTextObject(description));
}

std::unique_ptr<TextObject> originalGameData(const OriginalGameState &state, ObjectIds &ids) {
    auto data = std::make_unique<TextObject>();
    data->className = "CStarTrekSaveData";
    addValue(*data, "Object ID", state.dataId);
    const auto refOf = [&](const std::string &member) {
        const auto it = state.on.find(member);
        return it == state.on.end() ? std::string() : it->second;
    };
    const auto rosterPlace = [&](const std::string &member) {
        for (size_t i = 0; i < state.roster.size(); ++i)
            if (state.roster[i].id == member)
                return int(i);
        return -1;
    };

    TextObject &team = array(*data, "Current Team", state.team.size());
    for (const std::string &member : state.team)
        addValue(team, "Team Member", refOf(member));

    // The roster as CTeamMemberInfos, the team with what they took.
    TextObject &roster = array(*data, "Roster", state.roster.size());
    for (const TeamMember &m : state.roster) {
        TextObject &info = addObject(roster, "Roster", "CTeamMemberInfo");
        ids.of(info);
        addValue(info, "First Name", m.firstName);
        addValue(info, "Last Name", m.lastName);
        addValue(info, "Rank", m.rank);
        addValue(info, "Field", m.field);
        addValue(info, "Portrait", m.portrait);
        addValue(info, "Is Available", m.available ? "1" : "0");
        addValue(info, "Character Script", m.characterScript);
        addValue(info, "Character Text", m.characterText);
        TextObject &attributes = array(info, "Attribute", m.attributes.size());
        for (const TeamMember::Attribute &a : m.attributes) {
            TextObject &attribute = addObject(attributes, "Attribute", "CTeamMemberAttribute");
            ids.of(attribute);
            addValue(attribute, "Name", a.name);
            addValue(attribute, "Value", std::to_string(a.value));
        }
        TextObject &inventory = array(info, "Inventory", m.inventory.size());
        for (const TeamMember::Item &item : m.inventory) {
            TextObject &held = addObject(inventory, "Inventory Item", "CStarTrekInventoryItemHolder");
            ids.of(held);
            addValue(held, "Inventory Definition", item.name);
            addValue(held, "Count", std::to_string(item.count));
        }
    }

    TextObject &info = addObject(*data, "Info String", "CSlowText");
    ids.of(info);
    addValue(info, "Text Speed", "90");
    addValue(info, "Text Len", "0");
    addValue(info, "Text", "");
    addValue(info, "Cur Pos", "0");
    addValue(info, "Last Pos", "0");
    addValue(*data, "Info Icon", "0");
    addValue(*data, "Info Time", "0");
    addValue(*data, "Tricorder String", "");
    ids.of(addObject(*data, "Noise Manager", "CNoiseManager"));
    addValue(*data, "Listening State", "0");
    addValue(*data, "Mission Time", number(state.missionTime));
    addValue(*data, "Current Mission", state.mission);
    addValue(*data, "Next Mission", state.nextMission.empty() ? state.mission : state.nextMission);

    // The objectives as they stand, each as written with its status,
    // whether it's shown and its count.
    if (state.objectiveManager) {
        TextObject &manager = *data->fields
                                   .emplace_back(TextField{"Current Objectives", state.objectiveManager->className,
                                                           copyTextObject(*state.objectiveManager)})
                                   .object;
        ids.of(manager);
        manager.fields.erase(std::remove_if(manager.fields.begin(), manager.fields.end(),
                                            [](const TextField &f) { return f.key == "Objectives"; }),
                             manager.fields.end());
        TextObject &list = array(manager, "Objectives", 0);
        size_t count = 0;
        for (const Objective &o : state.objectives) {
            if (!o.source)
                continue;
            TextField &f =
                list.fields.emplace_back(TextField{"Objective", o.source->className, copyTextObject(*o.source)});
            static const char *const kStatus[] = {"Disabled", "Incomplete", "Complete", "Failed"};
            setValue(*f.object, "Mission Status", kStatus[int(o.status)]);
            setValue(*f.object, "Display Status", o.visible ? "Visible" : "Hidden");
            if (o.needed > 0)
                setValue(*f.object, "Current Count", std::to_string(o.count));
            // Whom by name, "$instigator" having been made one (0x50c270).
            for (const char *key : {"WhoToProtect", "WhoToRescue"})
                if (f.object->value(key) && !o.who.empty())
                    setValue(*f.object, key, o.who);
            ++count;
        }
        list.fields.front().value = std::to_string(count);
    }

    TextObject &discovered = array(*data, "Discovered Items", state.discovered.size());
    for (const bool found : state.discovered)
        addValue(discovered, "Is Discovered", found ? "1" : "0");
    array(*data, "Next Mission Items", 0);
    for (const char *key : {"Initial Team", "Current Team Member"}) {
        TextObject &places = array(*data, key, state.team.size());
        for (const std::string &member : state.team)
            addValue(places, key, std::to_string(rosterPlace(member)));
    }

    // The player's choice, each by their Handle in the order chosen
    // (0x5b1d04, 0x5b2795).
    TextObject &net = array(*data, "Net Player Info", 1, true);
    TextObject &player = addObject(net, "Array Item", "CStarTrekNetSaveData");
    ids.of(player);
    TextObject &selectList = addObject(player, "Selected List", "CCurrentSelectList");
    ids.of(selectList);
    TextObject &selected = array(selectList, "Currently Selected", state.chosen.size(), true);
    for (size_t i = 0; i < state.chosen.size(); ++i) {
        TextObject &select = addObject(selected, "Array Item", "CSelectInfo");
        ids.of(select);
        addValue(select, "Who Is Selected", refOf(state.chosen[i]));
        addValue(select, "Handle", std::to_string(i));
        addValue(select, "Inventory Handle", "-1");
    }
    addValue(selectList, "Player ID", "0");
    array(player, "Selection Group", 0);
    addValue(player, "Cur Alert", "");
    addValue(player, "Vision State", "0");
    addValue(player, "Vision Cone", "");

    TextObject &moves = addObject(*data, "Move List", "CCurrentMoveList");
    ids.of(moves);
    TextObject &moving = array(moves, "Currently Move", state.team.size(), true);
    for (const std::string &member : state.team) {
        TextObject &move = addObject(moving, "Array Item", "CMoveInfo");
        ids.of(move);
        addValue(move, "Who Is Moving", refOf(member));
        addValue(move, "Handle", "-1");
        addValue(move, "Timeout", "-1");
    }
    TextObject &temporary = addObject(*data, "Temporary Entity Manager", "CTemporaryEntityManager");
    ids.of(temporary);
    // In the order chosen: a chosen officer's Handle is their ring's place.
    std::vector<const OriginalRing *> held;
    for (const std::string &member : state.chosen)
        for (const OriginalRing &ring : state.rings)
            if (ring.member == member)
                held.push_back(&ring);
    TextObject &rings = array(temporary, "Temporary Entities", held.size());
    for (const OriginalRing *ringOf : held) {
        const OriginalRing &ring = *ringOf;
        TextObject &entity = addObject(rings, "Temporary Entity", "CTemporaryEntity");
        addValue(entity, "Object ID", ring.id);
        addValue(entity, "Temporary Part", ring.part);
        addValue(entity, "Ref Count", "1");
        addValue(entity, "Active Count", "0");
        addValue(entity, "Sequence", "Walk");
    }
    addValue(*data, "Game Script", "");
    const std::vector<int> &used = state.campaign.banterUsed;
    const int banters = std::max(kBanters, used.empty() ? 0 : *std::max_element(used.begin(), used.end()) + 1);
    TextObject &banter = array(*data, "Banter Used", size_t(banters));
    for (int i = 0; i < banters; ++i)
        addValue(banter, "Banter Used", std::find(used.begin(), used.end(), i) != used.end() ? "1" : "0");
    addValue(*data, "Simulation Time", number(state.clock));
    addValue(*data, "Score", std::to_string(state.campaign.score));
    return data;
}

} // namespace reluva::stawayteam
