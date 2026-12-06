// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/game/original_save.h"

#include "common/zip.h"
#include "engines/stawayteam/formats/frame.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>

namespace reluva::stawayteam {

namespace {

Error readFile(const std::filesystem::path &path, std::string &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Error::fail(path.string() + ": can't be opened");
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return Error::success();
}

// A saved game's first four bytes when its text is compressed (0x5c7cf1),
// and the most text Reluva takes from one (the retail's are under 3 MB).
constexpr uint32_t kCompressedSave = 1001;
constexpr uint32_t kMostSaveText = 256u << 20;

uint32_t le32(const char *p) {
    return uint32_t(uint8_t(p[0])) | uint32_t(uint8_t(p[1])) << 8 | uint32_t(uint8_t(p[2])) << 16 |
           uint32_t(uint8_t(p[3])) << 24;
}

std::string text(const TextObject &o, std::string_view key) {
    const std::string *v = o.value(key);
    return v ? *v : std::string();
}

// The file beside `dsc` with its extension in either case, as Windows
// finds it whatever its case.
std::filesystem::path beside(const std::filesystem::path &dsc, const std::string &ext) {
    for (const std::string &e : {ext, [&] {
                                     std::string upper = ext;
                                     std::transform(upper.begin(), upper.end(), upper.begin(),
                                                    [](unsigned char c) { return char(std::toupper(c)); });
                                     return upper;
                                 }()}) {
        std::filesystem::path p = dsc;
        p.replace_extension(e);
        std::error_code ec;
        if (std::filesystem::exists(p, ec))
            return p;
    }
    std::filesystem::path p = dsc;
    return p.replace_extension(ext);
}

// An array's items' values as whole numbers, wherever they're kept: the
// save's arrays have no names for their items (0x40f8bf), so each is its
// element's key (CStarTrekSaveData's registration, 0x5b43c5).
std::vector<long> numbers(const TextObject *array) {
    std::vector<long> out;
    if (!array)
        return out;
    for (const TextField *item : array->items())
        out.push_back(std::strtol(item->value.c_str(), nullptr, 10));
    return out;
}

} // namespace

int originalMission(const std::string &choice) {
    int number = 0;
    return std::sscanf(choice.c_str(), "Mission %d", &number) == 1 ? number : 0;
}

Error readOriginalSave(const std::filesystem::path &dsc, SaveGame &out) {
    out = SaveGame{};
    std::string bytes;
    if (Error err = readFile(dsc, bytes))
        return err;
    TextObject description;
    if (Error err = readTextObject(bytes, description))
        return Error::fail(dsc.string() + ": " + err.message);
    if (description.className != "CSaveGameDescription")
        return Error::fail(dsc.string() + ": a " + description.className + ", not a saved game's description");
    // The name typed is its Mission Desc, the files' own SaveGameNN
    // (0x5c7aea, 0x555575); without one, the files'.
    out.name = text(description, "Mission Desc");
    if (out.name.empty())
        out.name = dsc.stem().string();
    out.missionTime = float(description.number("Mission Time").value_or(0.0));
    out.missionName = text(description, "Mission Name");
    out.campaign.mission = originalMission(text(description, "Mission"));
    // The total is the game's clock (0x5c7bc4), kept as each mission
    // starts (0x5c3966) and so the missions before with this one's;
    // Reluva's campaign keeps the missions done.
    out.campaign.time = std::max(0.0f, float(description.number("Total Time").value_or(0.0)) - out.missionTime);
    std::error_code ec;
    const auto written = std::filesystem::last_write_time(dsc, ec);
    if (!ec)
        out.savedAt = std::chrono::duration_cast<std::chrono::seconds>(
                          std::chrono::clock_cast<std::chrono::system_clock>(written).time_since_epoch())
                          .count();
    // The map's picture beside it, as the screen's depth names it: .frm16
    // in the game's 16 bits (0x4b32a0).
    std::string picture;
    Frame frame;
    if (!readFile(beside(dsc, ".frm16"), picture) &&
        !readFrame(reinterpret_cast<const uint8_t *>(picture.data()), picture.size(), frame))
        out.picture = frameImage(frame);
    out.original = dsc;
    return Error::success();
}

std::vector<std::pair<std::filesystem::path, SaveGame>> listOriginalSaves(const std::filesystem::path &folder) {
    std::vector<std::pair<std::filesystem::path, SaveGame>> saves;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (ext != ".dsc")
            continue;
        SaveGame save;
        if (!readOriginalSave(entry.path(), save))
            saves.emplace_back(entry.path(), std::move(save));
    }
    std::stable_sort(saves.begin(), saves.end(),
                     [](const auto &a, const auto &b) { return a.second.savedAt > b.second.savedAt; });
    return saves;
}

Error readOriginalGame(const std::filesystem::path &dsc, OriginalGame &out) {
    out = OriginalGame{};
    const std::filesystem::path sav = beside(dsc, ".sav");
    std::string bytes;
    if (Error err = readFile(sav, bytes))
        return err;
    // Compressed as the program writes it: 1001, the text's size, then the
    // text as a zlib stream (0x5c7cf1); without the 1001, the text itself,
    // as its reader takes it too (0x5c7fb4).
    if (bytes.size() >= 8 && le32(bytes.data()) == kCompressedSave) {
        const uint32_t size = le32(bytes.data() + 4);
        if (size > kMostSaveText)
            return Error::fail(sav.string() + ": its text's said to be " + std::to_string(size) + " bytes");
        std::vector<uint8_t> text;
        if (Error err = inflateZlib(reinterpret_cast<const uint8_t *>(bytes.data()) + 8, bytes.size() - 8, size, text))
            return Error::fail(sav.string() + ": " + err.message);
        bytes.assign(text.begin(), text.end());
    }
    // The maps' holder, the team's list, then the game's data, one after
    // another (0x4f76f0, 0x5b6f90).
    std::vector<TextObject> objects;
    if (Error err = readTextObjects(bytes, objects))
        return Error::fail(sav.string() + ": " + err.message);
    for (TextObject &o : objects) {
        if (o.className == "CLayerHolder") {
            // The map shown, by its place among the Layer fields, and each
            // map as its .zax holds it, an empty Layer for none (0x4f4400).
            const int shown = int(o.integer("Current Active Layer").value_or(-1));
            int layer = 0;
            for (TextField &f : o.fields) {
                if (f.key != "Layer")
                    continue;
                if (f.object) {
                    if (layer == shown)
                        out.shownMap = int(out.maps.size());
                    out.maps.push_back(std::shared_ptr<const TextObject>(std::move(f.object)));
                }
                ++layer;
            }
        } else if (o.className == "CStarTrekSaveData") {
            out.data = std::make_shared<const TextObject>(std::move(o));
        }
    }
    if (out.maps.empty() || !out.data)
        return Error::fail(sav.string() + ": no maps or no game data in it");
    if (out.shownMap < 0)
        out.shownMap = 0;
    return Error::success();
}

Campaign originalCampaign(const OriginalGame &game, const SaveGame &save, const std::vector<std::string> &items) {
    Campaign c = save.campaign;
    const TextObject &data = *game.data;
    if (const int mission = originalMission(text(data, "Current Mission")))
        c.mission = mission;
    c.score = int(data.integer("Score").value_or(0));
    // An item found is true at its place in the items' order (itemOrder),
    // as a new game's save, its flags each definition's Starts Discovered,
    // shows.
    const std::vector<long> found = numbers(data.object("Discovered Items"));
    c.discovered.clear();
    for (size_t i = 0; i < found.size() && i < items.size(); ++i)
        if (found[i])
            c.discovered.push_back(items[i]);
    // Rules.txt's banters played, by their places.
    const std::vector<long> banters = numbers(data.object("Banter Used"));
    c.banterUsed.clear();
    for (size_t i = 0; i < banters.size(); ++i)
        if (banters[i])
            c.banterUsed.push_back(int(i));
    return c;
}

std::vector<TeamMember> originalTeam(const OriginalGame &game, const std::vector<TeamMember> &roster) {
    std::vector<TeamMember> team;
    const TextObject &data = *game.data;
    const TextObject *saved = data.object("Roster");
    if (!saved)
        return team;
    std::vector<const TextObject *> officers;
    for (const TextField *item : saved->items())
        if (item->object)
            officers.push_back(item->object.get());
    // The officers on it by their places in the roster, Current Team Member
    // (0x5b43ef); Current Team holds the same as references to their parts
    // on the maps, not read back here.
    for (const long index : numbers(data.object("Current Team Member"))) {
        if (index < 0 || size_t(index) >= officers.size())
            continue;
        TeamMember m = readTeamMember(*officers[size_t(index)]);
        const auto known = std::find_if(roster.begin(), roster.end(), [&](const TeamMember &r) {
            return r.firstName == m.firstName && r.lastName == m.lastName;
        });
        if (known == roster.end())
            continue;
        TeamMember member = *known;
        member.inventory = m.inventory;
        member.attributes = m.attributes;
        team.push_back(std::move(member));
    }
    return team;
}

std::vector<std::string> originalChosen(const OriginalGame &game) {
    // CStarTrekNetSaveData's Selected List, a CCurrentSelectList, whose
    // Currently Selected each name one by Who Is Selected (0x5b1d04,
    // 0x5b2795); the first player's is this one's.
    std::vector<std::pair<long, std::string>> chosen;
    const TextObject *players = game.data->object("Net Player Info");
    const std::vector<const TextField *> each = players ? players->items() : std::vector<const TextField *>{};
    const TextObject *player = each.empty() ? nullptr : each.front()->object.get();
    const TextObject *list = player ? player->object("Selected List") : nullptr;
    const TextObject *selected = list ? list->object("Currently Selected") : nullptr;
    for (const TextField *item : selected ? selected->items() : std::vector<const TextField *>{}) {
        if (!item->object)
            continue;
        const std::string who = text(*item->object, "Who Is Selected");
        if (!who.empty())
            chosen.emplace_back(item->object->integer("Handle").value_or(0), who.substr(0, who.find(' ')));
    }
    std::stable_sort(chosen.begin(), chosen.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    std::vector<std::string> out;
    for (auto &[handle, id] : chosen)
        out.push_back(std::move(id));
    return out;
}

} // namespace reluva::stawayteam
