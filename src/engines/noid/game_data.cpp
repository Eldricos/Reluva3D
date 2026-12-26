// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game_data.h"

#include "common/fs.h"
#include "common/stream.h"
#include "engines/noid/formats/packed.h"

#include <utility>

namespace reluva::noid {

namespace {

// The pictures' files, in the order the viewer shows them.
constexpr const char *kPictureFiles[] = {
    "CREDITS.XYZ", "NTITLE.XYZ", "BNOID.XYZ",  "HELPSCR.XYZ",  "GROUND.XYZ",  "FLOOR0.XYZ", "FLOOR1.XYZ",
    "FLOOR2.XYZ",  "FLOOR3.XYZ", "FLOOR4.XYZ", "FLOOR5.XYZ",   "FLOOR6.XYZ",  "FLOOR7.XYZ", "FLOOR8.XYZ",
    "FLOOR9.XYZ",  "ROOF.XYZ",   "BACKGR.XYZ", "FONT.XYZ",     "PHONE.XYZ",   "KEYBOX.XYZ", "CLUEBOX.XYZ",
    "BONUS.XYZ",   "FINAL.XYZ",  "FINALD.XYZ", "GAMEOVER.XYZ", "COMPUTER.XYZ"};

class Loader {
public:
    explicit Loader(const std::filesystem::path &dir) : _dir(dir) {}

    // The file's bytes, unpacked if they're packed (PHONE.XYZ isn't).
    Error read(const char *name, std::vector<uint8_t> &out) {
        const auto path = fs::findFile(_dir, name);
        std::vector<uint8_t> bytes;
        if (!path)
            return named(name, Error::fail("isn't there"));
        if (!readFile(*path, bytes))
            return named(name, Error::fail("can't be read"));
        PackedHeader header;
        if (readPackedHeader(bytes, header))
            return named(name, unpack(bytes, out));
        out = std::move(bytes);
        return Error::success();
    }

    // The same, then `parse` on what's in it.
    template<typename Parse>
    Error load(const char *name, Parse parse) {
        std::vector<uint8_t> data;
        if (Error e = read(name, data))
            return e;
        return named(name, parse(data));
    }

    static Error named(const char *name, Error e) {
        return e ? Error::fail(std::string(name) + ": " + e.message) : std::move(e);
    }

private:
    std::filesystem::path _dir;
};

using Bytes = std::vector<uint8_t>;

Error readMusic(const Bytes &data, GameData &out) {
    std::vector<Bytes> parts;
    if (Error e = unpackBank(data, parts))
        return e;
    if (parts.size() != size_t(kSongs) + 1)
        return Error::fail("hasn't 13 songs");
    out.instruments = audio::readAdLibInstruments(parts[0]);
    for (size_t i = 1; i < parts.size(); ++i)
        if (Error e = audio::readAdLibSong(parts[i], out.songs.emplace_back()))
            return Error::fail("song " + std::to_string(i) + " is " + e.message);
    return Error::success();
}

} // namespace

const Picture *GameData::picture(const std::string &file, int index) const {
    for (const PictureFile &f : pictures)
        if (f.name == file)
            return index >= 0 && size_t(index) < f.pictures.size() ? &f.pictures[size_t(index)] : nullptr;
    return nullptr;
}

Error loadGameData(const std::filesystem::path &dir, GameData &out) {
    GameData data;
    Loader loader(dir);
    // The program first, so that another release is named as one.
    if (Error e = loader.load("NOID.EXE", [&](const Bytes &d) { return readProgram(d, data.tables); }))
        return e;
    for (const char *name : kPictureFiles) {
        PictureFile &file = data.pictures.emplace_back();
        file.name = name;
        if (Error e = loader.load(name, [&](const Bytes &d) { return readPictures(d, file.pictures); }))
            return e;
    }
    if (Error e = loader.load("MAN.XXZ", [&](const Bytes &d) { return readSprites(d, data.player); }))
        return e;
    if (Error e = loader.load("NOID.XXZ", [&](const Bytes &d) { return readSprites(d, data.noids); }))
        return e;
    if (Error e = loader.load("MDIDF.BIN", [&](const Bytes &d) { return readMusic(d, data); }))
        return e;
    if (Error e = loader.load("SOUNDS.SND", [&](const Bytes &d) { return readSpeakerSounds(d, data.effects); }))
        return e;
    if (Error e = loader.load("LAUGH2", [&](const Bytes &d) { return readSpeakerSounds(d, data.laughs); }))
        return e;
    out = std::move(data);
    return Error::success();
}

// The program does so with each file as it reads it (03be:0bd5).
void drawFor(GameData &data, Card card) {
    if (data.card != Card::kEga || card == Card::kEga)
        return;
    data.card = card;
    for (PictureFile &file : data.pictures)
        for (Picture &picture : file.pictures)
            toCga(picture);
    for (std::vector<Sprite> *sprites : {&data.player, &data.noids})
        for (Sprite &sprite : *sprites)
            toCga(sprite.picture);
}

void drawDoors(Picture &screen, const GameData &data, int floor, const Doors &doors) {
    // Every door, open ones too, on the floors that have them (068b:0001).
    if (floor == kStreet || floor == kRoof)
        return;
    for (size_t i = 0; i < size_t(kStoreys); ++i) {
        if (const Picture *p = data.picture("BACKGR.XYZ", doorPicture(true, doors.shutLeft[i])))
            copyPicture(screen, *p, kDoorLeftX, data.tables.doorY[i]);
        if (const Picture *p = data.picture("BACKGR.XYZ", doorPicture(false, doors.shutRight[i])))
            copyPicture(screen, *p, kDoorRightX, data.tables.doorY[i]);
    }
}

void drawFurniture(Picture &screen, const GameData &data, int floor) {
    for (const Furniture &thing : data.tables.floors[size_t(floor)].furniture) {
        // Two are drawn whole; the others are masks, after their pictures (07a8:000e).
        const Picture *p = data.picture("BACKGR.XYZ", thing.picture);
        if (thing.picture == 13 || thing.picture == 14) {
            if (p)
                copyPicture(screen, *p, thing.x, thing.y);
            continue;
        }
        if (p)
            maskPicture(screen, *p, thing.x, thing.y);
        if (const Picture *over = data.picture("BACKGR.XYZ", thing.picture - 1))
            addPicture(screen, *over, thing.x, thing.y);
    }
}

Picture drawFloor(const GameData &data, int floor, const Doors &doors) {
    Picture screen = Picture::blank(kScreenW, kScreenH, data.card);
    if (floor < 0 || floor >= kFloors)
        return screen;
    if (const Picture *p = data.picture(floorPictureFile(floor)))
        copyPicture(screen, *p, 0, 0);
    drawDoors(screen, data, floor, doors);
    drawFurniture(screen, data, floor);
    for (const Key &key : data.tables.floors[size_t(floor)].keys) {
        if (const Picture *mask = data.picture("BACKGR.XYZ", kKeyMask))
            maskPicture(screen, *mask, key.x, key.y);
        if (const Picture *p = data.picture("BACKGR.XYZ", kKeyPicture))
            addPicture(screen, *p, key.x, key.y);
    }
    return screen;
}

Picture drawFloor(const GameData &data, int floor) {
    if (floor < 0 || floor >= kFloors)
        return Picture::blank(kScreenW, kScreenH, data.card);
    Picture screen = drawFloor(data, floor, data.tables.floors[size_t(floor)].doors);
    if (const Picture *locked = data.picture("BACKGR.XYZ", kLockedDoorPicture); locked && floor == kLockedDoorFloor)
        copyPicture(screen, *locked, kDoorLeftX, data.tables.doorY[size_t(kLockedDoorStorey - 1)]);
    return screen;
}

} // namespace reluva::noid
