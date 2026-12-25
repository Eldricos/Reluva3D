// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the data viewer shows of episodes 1 to 3.

#include "engines/keen/pages/items.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/text.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>

namespace reluva::keen {

namespace {

using vorticons::Data;

using Files = std::shared_ptr<const Data>;

constexpr int kSheetColumns = 13; // as the tiles were drawn
constexpr int kTileSize = 16;
constexpr int kLetterSize = 8;
constexpr uint8_t kHighlight = 0x80;

std::string size(const Picture &picture) {
    return std::to_string(picture.width) + "x" + std::to_string(picture.height);
}

void put(const Picture &from, int left, int top, Picture &to) {
    for (int y = 0; y < from.height; ++y)
        std::copy_n(from.pixels.begin() + ptrdiff_t(y) * from.width, from.width,
                    to.pixels.begin() + ptrdiff_t(top + y) * to.width + left);
}

Shown showLevel(const Data &data, const vorticons::Level &level) {
    Shown shown;
    const int width = level.width * kTileSize;
    const int height = level.height * kTileSize;
    shown.picture = {width, height, std::vector<uint8_t>(size_t(width) * size_t(height), 0)};
    for (size_t i = 0; i < level.tiles.size(); ++i) {
        const int left = int(i) % level.width * kTileSize;
        const int top = int(i) / level.width * kTileSize;
        put(data.graphics.tiles[level.tiles[i]], left, top, shown.picture);
        if (level.objects[i] != 0)
            shown.labels.push_back({left, top, std::to_string(level.objects[i])});
    }
    return shown;
}

Shown showText(const Data &data, std::span<const uint8_t> text) {
    constexpr int kColumns = vorticons::kTextColumns + 2;
    const auto lines = vorticons::layOutText(text);
    Shown shown;
    const int width = kColumns * kLetterSize;
    const int height = int(lines.size()) * kLetterSize;
    shown.picture = {width, height, std::vector<uint8_t>(size_t(width) * size_t(height), 0)};
    for (size_t row = 0; row < lines.size(); ++row)
        for (int column = 0; column < kColumns; ++column) {
            const auto &line = lines[row];
            const size_t at = size_t(column - 1);
            const uint8_t letter = column > 0 && at < line.text.size() ? uint8_t(line.text[at]) : uint8_t(' ');
            put(data.graphics.glyphs[uint8_t(letter + (line.highlight ? kHighlight : 0))], column * kLetterSize,
                int(row) * kLetterSize, shown.picture);
        }
    return shown;
}

std::string describe(const vorticons::TileInfo &tile) {
    std::string text = "does " + std::to_string(tile.behaviour);
    if (tile.frames > 1)
        text += ", " + std::to_string(tile.frames) + " frames";
    const std::pair<const char *, int> sides[] = {
        {"top", tile.top}, {"right", tile.right}, {"bottom", tile.bottom}, {"left", tile.left}};
    for (const auto &[side, blocks] : sides)
        if (blocks != 0)
            text += std::string(", ") + side + " " + std::to_string(blocks);
    return text;
}

ItemList listLevels(const Files &files) {
    ItemList list{"Levels", {}};
    for (const auto &named : files->levels)
        list.items.push_back(
            look(named.name, std::to_string(named.level.width) + "x" + std::to_string(named.level.height) + " tiles",
                 [files, &level = named.level] { return showLevel(*files, level); }));
    return list;
}

ItemList listTiles(const Files &files) {
    ItemList list{"Tiles", {}};
    list.items.push_back(look("all", "", [files] { return contactSheet(files->graphics.tiles, kSheetColumns); }));
    for (size_t i = 0; i < files->graphics.tiles.size(); ++i)
        list.items.push_back(look(std::to_string(i), describe(files->program.tiles()[i]),
                                  [files, i] { return Shown{files->graphics.tiles[i], {}}; }));
    return list;
}

ItemList listSprites(const Files &files) {
    ItemList list{"Sprites", {}};
    for (const vorticons::Sprite &sprite : files->graphics.sprites)
        list.items.push_back(look(std::to_string(list.items.size()) + " " + sprite.name,
                                  size(sprite.picture) + ", touches from " + std::to_string(sprite.left) + "," +
                                      std::to_string(sprite.top) + " to " + std::to_string(sprite.right) + "," +
                                      std::to_string(sprite.bottom),
                                  [files, &sprite] { return Shown{sprite.picture, {}}; }));
    return list;
}

ItemList listPictures(const Files &files) {
    ItemList list{"Pictures", {}};
    list.items.push_back(look("letters", "", [files] { return contactSheet(files->graphics.glyphs, 16, false); }));
    for (const auto *pictures : {&files->screens, &files->graphics.pictures})
        for (const vorticons::NamedPicture &named : *pictures)
            list.items.push_back(
                look(named.name, size(named.picture), [files, &named] { return Shown{named.picture, {}}; }));
    return list;
}

ItemList listTexts(const Files &files) {
    ItemList list{"Texts", {}};
    for (const Data::Text &text : files->texts)
        list.items.push_back(look(text.name, std::to_string(text.bytes.size()) + " characters",
                                  [files, &text] { return showText(*files, text.bytes); }));
    list.items.push_back(look("exit screen", "", [files] { return showDosScreen(files->program.exitScreen()); }));
    return list;
}

ItemList listSounds(const Files &files) {
    ItemList list{"Sounds", {}};
    for (const vorticons::SoundEffect &sound : files->sounds) {
        Item &item = list.items.emplace_back();
        item.name = std::to_string(list.items.size()) + " " + sound.name;
        item.detail =
            "priority " + std::to_string(sound.priority) + ", " + std::to_string(sound.divisors.size()) + " notes";
        item.sound = [files, &sound] { return std::make_shared<audio::Sound>(toSound(sound)); };
    }
    return list;
}

} // namespace

Error listVorticons(const std::filesystem::path &dir, int episode, std::vector<ItemList> &out) {
    const auto data = std::make_shared<Data>();
    if (Error err = vorticons::load(dir, episode, *data))
        return err;
    const Files files = data;
    out = {listLevels(files),   listTiles(files), listSprites(files),
           listPictures(files), listTexts(files), listSounds(files)};
    return Error::success();
}

} // namespace reluva::keen
