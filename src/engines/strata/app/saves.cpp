// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Saved games: a header to list them by, then the World's state
// (docs/engines/strata/formats/saves.md).

#include "engines/strata/app/saves.h"
#include "engines/strata/game/world_rules.h"

#include "common/save_replace.h"
#include "common/serializer.h"
#include "common/stream.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iterator>

namespace reluva::strata {

namespace {

constexpr char kMagic[8] = {'S', 'T', 'R', 'A', 'T', 'A', 'S', 'V'};
// 2: wall textures by name; 3: wall specials as trigger, action and key; 4: actors' states as places in their things;
// 5: where a special's mover goes, and whether monsters set it off; 6: endless lifts, elevators and paused movers;
// 7: a picture of the view in the header; 8: where a noise was made, and where a monster woken by one is going;
// 9: the episode's floors kept; 10: the character speaking; 11: the rules and every player, their frags, the items
// to come back, and who made each noise; 18 what players 2 on started the map with. Those after 11 are in
// docs/engines/strata/formats/saves.md. 6 on are read, as each differs from the next by fields left out.
constexpr uint32_t kVersion = kSaveVersion;
constexpr uint32_t kOldestVersion = kOldestSaveVersion;
constexpr int kMaxThumbnailHeight = 400;
constexpr const char *kExtension = ".ssav";
// More than a floor's state could come to, for a map of the most walls and things a map file may have.
constexpr uint32_t kMaxFloorBytes = 64u << 20;
constexpr uint32_t kMaxFloors = 64;

void syncBytes(Serializer &s, std::vector<uint8_t> &bytes) {
    uint32_t size = uint32_t(bytes.size());
    s.syncAsUint32(size);
    if (s.isLoading()) {
        if (size > kMaxFloorBytes || s.err()) {
            s.fail();
            return;
        }
        bytes.resize(size);
    }
    if (size)
        s.syncBytes(bytes.data(), size);
}

void syncFloors(Serializer &s, KeptFloors &floors) {
    uint32_t count = uint32_t(floors.left.size());
    s.syncAsUint32(count);
    if (s.isLoading()) {
        if (count > kMaxFloors || s.err()) {
            s.fail();
            return;
        }
        floors.left.resize(count);
    }
    for (auto &[name, bytes] : floors.left) {
        s.syncString(name);
        syncBytes(s, bytes);
    }
    syncBytes(s, floors.arrival);
}

void syncOthers(Serializer &s, std::vector<Inventory> &others) {
    uint8_t count = uint8_t(others.size());
    s.syncAsByte(count);
    if (s.isLoading()) {
        if (count >= kMaxPlayers) {
            s.fail();
            return;
        }
        others.resize(count);
    }
    for (Inventory &inv : others)
        syncInventory(s, inv);
}

void syncHeader(Serializer &s, SaveHeader &h) {
    s.syncString(h.label);
    s.syncString(h.map);
    s.syncString(h.mapTitle);
    s.syncString(h.project);
    s.syncAsInt(h.skill, 1);
    s.syncAsInt(h.episode, 2);
    s.syncAsUint32(h.ticks);
    s.syncAsInt(h.written, 8);
    if (s.version() < 7)
        return;
    int w = h.thumbnail.w;
    int ht = h.thumbnail.h;
    s.syncAsInt(w, 2);
    s.syncAsInt(ht, 2);
    if (s.isLoading()) {
        if (w < 0 || ht < 0 || w > kThumbnailWidth || ht > kMaxThumbnailHeight || (w == 0) != (ht == 0)) {
            s.fail();
            return;
        }
        h.thumbnail.create(w, ht);
    }
    if (!h.thumbnail.px.empty())
        s.syncBytes(h.thumbnail.px.data(), uint32_t(h.thumbnail.px.size()));
}

// The version of the save in `s`, after its magic: an error unless it's one this reads.
Error readVersion(Serializer &s, const std::filesystem::path &file) {
    uint32_t version = 0;
    s.syncAsUint32(version);
    if (version < kOldestVersion || version > kVersion)
        return Error::fail(file.filename().string() + " was saved by a version of Strata this one can't read");
    s.setVersion(version);
    return Error::success();
}

Error open(const std::filesystem::path &file, std::vector<uint8_t> &data) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail("can't open " + file.filename().string());
    data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (data.size() < sizeof kMagic + 4 || std::memcmp(data.data(), kMagic, sizeof kMagic) != 0)
        return Error::fail(file.filename().string() + " isn't a Strata saved game");
    return Error::success();
}

} // namespace

void syncInventory(Serializer &s, Inventory &inv) {
    s.syncAsInt(inv.health, 4);
    s.syncAsInt(inv.armor, 4);
    s.syncAsInt(inv.armorClass, 1);
    for (int &a : inv.ammo)
        s.syncAsInt(a, 4);
    for (int &a : inv.maxAmmo)
        s.syncAsInt(a, 4);
    for (size_t i = 0; i < inv.weapons.size(); ++i) {
        bool b = inv.weapons[i];
        s.syncAsBool(b);
        inv.weapons[i] = b;
    }
    s.syncAsBool(inv.backpack);
    s.syncAsInt(inv.weapon, 1);
    // A recording's version is its own, below this: it keeps no score.
    if (s.version() >= 13) {
        s.syncAsInt(inv.score, 4);
        s.syncAsInt(inv.lives, 1);
    }
    if (s.version() >= 14)
        syncPack(s, inv.pack);
    if (s.isLoading() && (inv.weapon < 0 || inv.weapon >= kWeapons || inv.armorClass < 0 || inv.armorClass > 2 ||
                          inv.score < 0 || inv.lives < 1))
        s.fail();
}

void syncPack(Serializer &s, std::vector<PackItem> &pack) {
    uint32_t kinds = uint32_t(pack.size());
    s.syncAsUint32(kinds);
    if (s.isLoading()) {
        if (kinds > uint32_t(rules::kPackKinds)) {
            s.fail();
            return;
        }
        pack.resize(kinds);
    }
    for (PackItem &item : pack) {
        s.syncString(item.type);
        s.syncAsInt(item.count, 1);
        if (s.isLoading() && (item.count < 1 || item.count > rules::kPackMost))
            s.fail();
    }
}

Frame thumbnailOf(const Frame &view) {
    Frame out;
    if (view.w <= 0 || view.h <= 0)
        return out;
    const int h = std::clamp(view.h * kThumbnailWidth / view.w, 1, kMaxThumbnailHeight);
    out.create(kThumbnailWidth, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < kThumbnailWidth; ++x)
            out.px[size_t(y) * size_t(kThumbnailWidth) + size_t(x)] =
                view.px[size_t(y * view.h / h) * size_t(view.w) + size_t(x * view.w / kThumbnailWidth)];
    return out;
}

bool validSaveId(const std::string &id) {
    if (id == kQuickSave || id == kAutoSave)
        return true;
    return id.size() == 5 && id.starts_with("slot") && id[4] >= '1' && id[4] < char('1' + kSaveSlots);
}

std::filesystem::path saveFile(const std::filesystem::path &saveDir, const std::string &id) {
    return saveDir / (id + kExtension);
}

std::vector<uint8_t> worldBytes(World &world) {
    MemoryWriteStream out;
    Serializer s(nullptr, &out);
    s.setVersion(kVersion);
    world.sync(s);
    return out.data();
}

Error worldFromBytes(const std::vector<uint8_t> &bytes, World &world, uint32_t version) {
    MemoryReadStream in(bytes);
    Serializer s(&in, nullptr);
    s.setVersion(version);
    world.sync(s);
    if (s.err())
        return Error::fail("the floor kept doesn't fit its map, changed since");
    return Error::success();
}

Error writeSave(const std::filesystem::path &saveDir, const std::string &id, const SaveHeader &header,
                const Inventory &start, World &world, uint32_t version, const KeptFloors &floors,
                const std::vector<Inventory> &others) {
    if (!validSaveId(id))
        return Error::fail("no save slot called " + id);
    if (version < kOldestVersion || version > kVersion)
        return Error::fail("no save version " + std::to_string(version));
    MemoryWriteStream out;
    out.write(kMagic, sizeof kMagic);
    out.writeUint32LE(version);
    Serializer s(nullptr, &out);
    s.setVersion(version);
    SaveHeader h = header;
    h.written =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    syncHeader(s, h);
    Inventory inv = start;
    syncInventory(s, inv);
    if (version >= 18) {
        std::vector<Inventory> kept = others;
        syncOthers(s, kept);
    }
    world.sync(s);
    if (version >= 9) {
        KeptFloors kept = floors;
        syncFloors(s, kept);
    }
    if (!replaceSaveFile(saveFile(saveDir, id), out.data()))
        return Error::fail("couldn't write the save in " + saveDir.string());
    return Error::success();
}

Error readSaveHeader(const std::filesystem::path &file, SaveHeader &out) {
    std::vector<uint8_t> data;
    if (Error e = open(file, data))
        return e;
    MemoryReadStream in(std::move(data));
    uint8_t magic[sizeof kMagic];
    in.read(magic, sizeof magic);
    Serializer s(&in, nullptr);
    if (Error e = readVersion(s, file))
        return e;
    syncHeader(s, out);
    if (s.err())
        return Error::fail(file.filename().string() + " is damaged");
    return Error::success();
}

Error readSave(const std::filesystem::path &file, SaveHeader &header, Inventory &start, World &world,
               KeptFloors *floors, std::vector<Inventory> *others) {
    std::vector<uint8_t> data;
    if (Error e = open(file, data))
        return e;
    MemoryReadStream in(std::move(data));
    uint8_t magic[sizeof kMagic];
    in.read(magic, sizeof magic);
    Serializer s(&in, nullptr);
    if (Error e = readVersion(s, file))
        return e;
    syncHeader(s, header);
    syncInventory(s, start);
    std::vector<Inventory> startedWith;
    if (s.version() >= 18)
        syncOthers(s, startedWith);
    world.sync(s);
    // As many as the world has players besides the first: a new game's for those an older save doesn't say.
    startedWith.resize(size_t(std::max(0, world.players() - 1)));
    if (others)
        *others = std::move(startedWith);
    KeptFloors kept;
    if (s.version() >= 9)
        syncFloors(s, kept);
    if (floors)
        *floors = std::move(kept);
    if (s.err())
        return Error::fail(file.filename().string() + " is damaged, or was saved with the map since changed");
    return Error::success();
}

std::vector<SavedGameInfo> listSaves(const std::filesystem::path &saveDir, const std::string &project) {
    std::vector<SavedGameInfo> out;
    std::vector<std::string> ids;
    for (int i = 1; i <= kSaveSlots; ++i)
        ids.push_back("slot" + std::to_string(i));
    ids.emplace_back(kQuickSave);
    ids.emplace_back(kAutoSave);
    for (const std::string &id : ids) {
        SaveHeader h;
        std::error_code ec;
        const auto file = saveFile(saveDir, id);
        if (!std::filesystem::is_regular_file(file, ec) || readSaveHeader(file, h) || h.project != project)
            continue;
        SavedGameInfo info;
        info.id = id;
        info.label = h.label.empty() ? h.mapTitle : h.label;
        if (id == kQuickSave)
            info.label = "Quicksave: " + info.label;
        else if (id == kAutoSave)
            info.label = "Start of " + h.mapTitle;
        info.modified = h.written;
        out.push_back(std::move(info));
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const SavedGameInfo &a, const SavedGameInfo &b) { return a.modified > b.modified; });
    return out;
}

} // namespace reluva::strata
