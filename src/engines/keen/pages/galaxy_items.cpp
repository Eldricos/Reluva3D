// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the data viewer shows of episodes 4 and 5.

#include "audio/pc_speaker.h"
#include "engines/keen/dos_screen.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/text.h"
#include "engines/keen/pages/items.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::keen {

namespace {

using galaxy::Data;
using galaxy::ExtraKind;

using Files = std::shared_ptr<const Data>;

constexpr int kSheetColumns = 18; // as the tiles were drawn
constexpr int kTileSize = 16;

std::string size(int width, int height) {
    return std::to_string(width) + "x" + std::to_string(height);
}

void put(const Picture &from, int left, int top, Picture &to) {
    for (int y = 0; y < from.height; ++y)
        for (int x = 0; x < from.width; ++x) {
            const uint8_t pixel = from.at(x, y);
            if (!(pixel & kClear))
                to.pixels[size_t(top + y) * size_t(to.width) + size_t(left + x)] = pixel;
        }
}

Shown showLevel(const Data &data, const galaxy::Map &map) {
    Shown shown;
    const int width = map.width * kTileSize;
    const int height = map.height * kTileSize;
    shown.picture = {width, height, std::vector<uint8_t>(size_t(width) * size_t(height), 0)};
    for (size_t i = 0; i < map.back.size(); ++i) {
        const int left = int(i) % map.width * kTileSize;
        const int top = int(i) / map.width * kTileSize;
        put(data.graphics.tiles[map.back[i]], left, top, shown.picture);
        if (map.front[i] != 0)
            put(data.graphics.maskedTiles[map.front[i]], left, top, shown.picture);
        if (map.info[i] != 0)
            shown.labels.push_back({left, top, std::to_string(map.info[i])});
    }
    return shown;
}

ItemList listLevels(const Files &files) {
    ItemList list{"Levels", {}};
    for (const galaxy::Map &map : files->maps)
        list.items.push_back(look(std::to_string(map.number) + " " + map.name, size(map.width, map.height) + " tiles",
                                  [files, &map] { return showLevel(*files, map); }));
    return list;
}

std::string describeAnimation(int ticks, int next) {
    return ticks == 0 && next == 0 ? "" : ", then " + std::to_string(next) + " on after " + std::to_string(ticks);
}

std::string describe(const galaxy::FrontTile &tile) {
    std::string text = "does " + std::to_string(tile.behaviour);
    const std::pair<const char *, int> sides[] = {
        {"top", tile.top}, {"right", tile.right}, {"bottom", tile.bottom}, {"left", tile.left}};
    for (const auto &[side, blocks] : sides)
        if (blocks != 0)
            text += std::string(", ") + side + " " + std::to_string(blocks);
    return text + describeAnimation(tile.ticks, tile.next);
}

// All of some tiles, then each that's in the file by itself.
template<typename Describe>
ItemList listTiles(const Files &files, const std::string &name, const std::vector<Picture> &tiles, Describe describe) {
    ItemList list{name, {}};
    list.items.push_back(look("all", "", [files, &tiles] { return contactSheet(tiles, kSheetColumns); }));
    for (size_t i = 0; i < tiles.size(); ++i)
        if (!tiles[i].pixels.empty())
            list.items.push_back(
                look(std::to_string(i), describe(i), [files, &tile = tiles[i]] { return Shown{tile, {}}; }));
    return list;
}

ItemList listSprites(const Files &files) {
    ItemList list{"Sprites", {}};
    for (const galaxy::Sprite &sprite : files->graphics.sprites) {
        // Its places are in 16ths of a pixel.
        const auto pixels = [](int x, int y) { return std::to_string(x / 16) + "," + std::to_string(y / 16); };
        list.items.push_back(look(std::to_string(list.items.size()),
                                  size(sprite.picture.width, sprite.picture.height) + " at " +
                                      pixels(sprite.originX, sprite.originY) + ", touches from " +
                                      pixels(sprite.left, sprite.top) + " to " + pixels(sprite.right, sprite.bottom),
                                  [files, &sprite] { return Shown{sprite.picture, {}}; }));
    }
    return list;
}

Shown showFont(const galaxy::Font &font) {
    std::vector<Picture> letters;
    for (const galaxy::Font::Glyph &glyph : font.glyphs) {
        Picture &letter = letters.emplace_back(Picture{glyph.width, font.height, {}});
        for (const uint8_t pixel : glyph.pixels)
            letter.pixels.push_back(pixel ? 15 : kClear);
    }
    return contactSheet(letters, 32, false);
}

ItemList listPictures(const Files &files) {
    ItemList list{"Pictures", {}};
    const galaxy::Graphics &graphics = files->graphics;
    for (const galaxy::Font &font : graphics.fonts)
        list.items.push_back(look("font " + std::to_string(list.items.size()), std::to_string(font.height) + " high",
                                  [files, &font] { return showFont(font); }));
    for (const auto *glyphs : {&graphics.glyphs, &graphics.maskedGlyphs})
        list.items.push_back(look(glyphs == &graphics.glyphs ? "small tiles" : "small masked tiles", "",
                                  [files, glyphs] { return contactSheet(*glyphs, 16); }));
    for (size_t i = 0; i < graphics.pictures.size(); ++i) {
        const Picture &picture = graphics.pictures[i];
        if (!picture.pixels.empty())
            list.items.push_back(look("part " + std::to_string(galaxy::Graphics::kFirstPicture + i),
                                      size(picture.width, picture.height),
                                      [files, &picture] { return Shown{picture, {}}; }));
    }
    return list;
}

Shown showLetters(const galaxy::Extra &extra) {
    Shown shown;
    if (galaxy::readLetters(extra.bytes, shown.picture))
        return {};
    return shown;
}

// The stars on the black of space, as they are before they fly apart.
Shown showStars(const galaxy::Extra &extra) {
    constexpr int kWidth = 320;
    constexpr int kHeight = 200;
    constexpr int kUnits = 128; // to a pixel
    std::vector<galaxy::Star> stars;
    if (galaxy::readStars(extra.bytes, stars))
        return {};
    Shown shown;
    shown.picture = {kWidth, kHeight, std::vector<uint8_t>(size_t(kWidth) * kHeight, 0)};
    for (const galaxy::Star &star : stars)
        if (star.x < kWidth * kUnits && star.y < kHeight * kUnits)
            shown.picture.pixels[size_t(star.y / kUnits) * kWidth + size_t(star.x / kUnits)] = 15;
    return shown;
}

std::string describeDemo(const galaxy::Extra &extra) {
    galaxy::Demo demo;
    if (Error err = galaxy::readDemo(extra.bytes, demo))
        return err.message;
    int steps = 0;
    for (const galaxy::Demo::Keys &keys : demo.keys)
        steps += keys.steps;
    return "level " + std::to_string(demo.level) + " played for " + std::to_string(steps) + " steps";
}

void listTextPages(const Files &files, const galaxy::Extra &extra, ItemList &list) {
    const auto pages = std::make_shared<std::vector<galaxy::TextPage>>();
    const std::string name = "part " + std::to_string(extra.chunk);
    if (Error err = galaxy::layOutText(extra.bytes, files->graphics, *pages)) {
        list.items.push_back(look(name, err.message, [] { return Shown{}; }));
        return;
    }
    for (size_t i = 0; i < pages->size(); ++i)
        list.items.push_back(
            look(name, "page " + std::to_string(i + 1) + " of " + std::to_string(pages->size()), [files, pages, i] {
                return Shown{galaxy::drawPage((*pages)[i], files->graphics, files->program.layout().frame), {}};
            }));
}

// The texts, and all else that comes after the tiles.
ItemList listTexts(const Files &files) {
    ItemList list{"Texts and More", {}};
    for (const galaxy::Extra &extra : files->graphics.extras) {
        const std::string name = "part " + std::to_string(extra.chunk);
        switch (extra.kind) {
        case ExtraKind::kText:
            listTextPages(files, extra, list);
            break;
        case ExtraKind::kLetters:
            list.items.push_back(look(name, "giant letters", [files, &extra] { return showLetters(extra); }));
            break;
        case ExtraKind::kDosScreen:
            list.items.push_back(
                look(name, "text screen", [files, &extra] { return showDosScreen(readDosScreen(extra.bytes)); }));
            break;
        case ExtraKind::kStars:
            list.items.push_back(look(name, "stars", [files, &extra] { return showStars(extra); }));
            break;
        case ExtraKind::kDemo:
            list.items.push_back(look(name, describeDemo(extra), [] { return Shown{}; }));
            break;
        }
    }
    list.items.push_back(look("start screen", "", [files] { return showDosScreen(files->program.startScreen()); }));
    return list;
}

template<typename Sound>
ItemList listSounds(const Files &files, const std::string &name, const std::vector<Sound> &sounds) {
    ItemList list{name, {}};
    for (const Sound &sound : sounds) {
        Item &item = list.items.emplace_back();
        item.name = std::to_string(list.items.size() - 1);
        item.detail =
            "priority " + std::to_string(sound.priority) + ", " + std::to_string(sound.notes.size()) + " notes";
        item.sound = [files, &sound] { return std::make_shared<audio::Sound>(toSound(sound)); };
    }
    return list;
}

ItemList listSongs(const Files &files) {
    ItemList list{"Songs", {}};
    for (const galaxy::Song &song : files->audio.songs) {
        Item &item = list.items.emplace_back();
        item.name = std::to_string(list.items.size() - 1);
        item.detail =
            std::to_string(uint64_t(songTicks(song)) * galaxy::kSongClocks / audio::kPcTimerClock) + " seconds";
        item.music = [files, &song](int rate, int times) {
            return std::make_shared<galaxy::SongStream>(std::shared_ptr<const galaxy::Song>(files, &song), rate, times);
        };
    }
    return list;
}

} // namespace

Error listGalaxy(const std::filesystem::path &dir, int episode, std::vector<ItemList> &out) {
    const auto data = std::make_shared<Data>();
    if (Error err = galaxy::load(dir, episode, *data))
        return err;
    const Files files = data;
    const auto describeBack = [&](size_t i) {
        const galaxy::BackTile &tile = files->program.backTiles()[i];
        const std::string animation = describeAnimation(tile.ticks, tile.next);
        return animation.empty() ? animation : animation.substr(2);
    };
    const auto describeFront = [&](size_t i) { return describe(files->program.frontTiles()[i]); };
    out = {listLevels(files),
           listTiles(files, "Back Tiles", files->graphics.tiles, describeBack),
           listTiles(files, "Front Tiles", files->graphics.maskedTiles, describeFront),
           listSprites(files),
           listPictures(files),
           listTexts(files),
           listSounds(files, "Speaker Sounds", files->audio.speaker),
           listSounds(files, "AdLib Sounds", files->audio.adLib),
           listSongs(files)};
    return Error::success();
}

} // namespace reluva::keen
