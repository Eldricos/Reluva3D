// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/developer_keys.h"

#include "common/developer.h"
#include "engines/keen/files.h"
#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/graphics.h"
#include "engines/keen/galaxy/world.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace reluva::keen::galaxy {

namespace {

constexpr size_t kPrefix = 1024; // bytes in a K

size_t sizeOf(const std::vector<Picture> &pictures) {
    size_t size = 0;
    for (const Picture &picture : pictures)
        size += picture.pixels.size();
    return size;
}

// What the game's pictures, texts and maps take in Reluva's memory, about.
size_t sizeOf(const Data &data) {
    const Graphics &graphics = data.graphics;
    size_t size = 0;
    for (const auto *pictures :
         {&graphics.pictures, &graphics.glyphs, &graphics.maskedGlyphs, &graphics.tiles, &graphics.maskedTiles})
        size += sizeOf(*pictures);
    for (const Sprite &sprite : graphics.sprites)
        size += sprite.picture.pixels.size();
    for (const Extra &extra : graphics.extras)
        size += extra.bytes.size();
    for (const Map &map : data.maps)
        size += (map.back.size() + map.front.size() + map.info.size()) * sizeof(uint16_t);
    return size;
}

void countObjects(World &world) {
    Game &game = world.game;
    int awake = 0;
    int asleep = 0;
    for (const Object *o = world.objects.first(); o; o = o->next)
        ++(o->activity == Activity::kAsleep ? asleep : awake);
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(18, 4);
    canvas.setY(canvas.y() + 7);
    canvas.print(game.words(game.episode.words.activeObjects) + std::to_string(awake));
    canvas.print(game.words(game.episode.words.inactiveObjects) + std::to_string(asleep));
    canvas.showAndWait(0);
}

// Its other two lines are of the original's own store of memory, which Reluva has none of.
void showMemory(Game &game) {
    const Words &words = game.episode.words;
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.open(16, 7);
    canvas.printCentred(game.words(words.memoryUsage));
    canvas.printCentred(game.words(words.memoryLine));
    canvas.print(game.words(words.memoryTotal) + std::to_string(sizeOf(game.data) / kPrefix) + "k");
    canvas.showAndWait(0);
}

// What the original's memory holds for a sprite: a copy for each place in 8 pixels that it's drawn at (0x1360e).
int bytesOf(const Sprite &sprite) {
    constexpr int kHeader = 0x18;
    constexpr int kPlanes = 5;
    constexpr int kParagraph = 16;
    const int columns = sprite.picture.width / 8;
    const int rows = sprite.picture.height;
    const int bytes = kHeader + kPlanes * rows * (columns + (columns + 1) * (sprite.shifts - 1));
    return (bytes + kParagraph - 1) / kParagraph * kParagraph;
}

// Goes through the sprites: up and down by one, Page Up and Page Down by ten, left and right by 2 pixels (0x6d39).
void lookThroughSprites(Game &game) {
    constexpr int kFew = 10;
    constexpr int kPlaces = 4;
    const Words &words = game.episode.words;
    const int first = game.firstSprite;
    const int last = first + int(game.data.graphics.sprites.size()) - 1;
    Console &console = game.console;
    int chunk = first;
    int place = 0;
    for (uint8_t key = 0; key != scan::kEscape;) {
        Canvas canvas(console, game.data.graphics, game.page);
        canvas.open(30, 17);
        canvas.printCentred(game.words(words.spriteTest));
        canvas.printCentred(game.words(words.spriteLine));
        const int top = canvas.y();
        canvas.print(game.words(words.spriteNames));

        constexpr int kNames = 56;
        constexpr int kNumbers = 40;
        Canvas::Area area = canvas.area();
        area.left += kNames;
        area.width -= kNames;
        area.top = top;
        canvas.setArea(area);
        const Sprite &sprite = game.sprite(chunk);
        for (const int number : {chunk, sprite.picture.width / 8, sprite.picture.height, sprite.originX, sprite.originY,
                                 sprite.left, sprite.top, sprite.right, sprite.bottom, sprite.shifts})
            canvas.print(std::to_string(number) + "\n");
        canvas.print(std::to_string(bytesOf(sprite)) + "=");

        area.left += kNumbers;
        area.width -= kNumbers;
        canvas.setArea(area);
        canvas.print(game.words(words.spriteShift) + std::to_string(place) + "\n");
        canvas.sprite(size_t(chunk), area.left + 16 + place * 2, canvas.y());
        canvas.show();

        console.forgetKeys();
        console.untilKey();
        key = console.key();
        switch (key) {
        case scan::kUp:
            ++chunk;
            break;
        case scan::kDown:
            --chunk;
            break;
        case scan::kPageUp:
            chunk += kFew;
            break;
        case scan::kPageDown:
            chunk -= kFew;
            break;
        case scan::kLeft:
            place = (place + kPlaces - 1) % kPlaces;
            break;
        case scan::kRight:
            place = (place + 1) % kPlaces;
            break;
        default:
            break;
        }
        chunk = std::clamp(chunk, first, last);
    }
}

// Draws a picture over another, for good.
void drawOver(Picture &picture, const Picture &over) {
    for (size_t i = 0; i < std::min(picture.pixels.size(), over.pixels.size()); ++i) {
        const uint8_t pixel = over.pixels[i];
        picture.pixels[i] = pixel & kClear ? uint8_t(picture.pixels[i] | (pixel & ~kClear)) : pixel;
    }
}

// Draws on each front tile what its sides are, with the tiles there are for
// that (0x7243). Those are front tiles too, so by their turn each has marks
// on itself. Some of them aren't in episode 4's file: the original draws
// what its memory holds in their place, and Reluva nothing.
void markTiles(World &world) {
    constexpr size_t kTops = 0x6b;
    constexpr size_t kRights = 0x72;
    constexpr size_t kBottoms = 0x73;
    constexpr size_t kLefts = 0x7a;
    std::vector<Picture> &tiles = world.markedTiles;
    if (tiles.empty())
        tiles = world.game.data.graphics.maskedTiles;
    for (size_t i = 0; i < tiles.size(); ++i) {
        const FrontTile &tile = world.level.tile(int(i));
        for (const auto &[side, marks] : {std::pair{tile.top, kTops}, std::pair{tile.bottom, kBottoms},
                                          std::pair{tile.right, kRights}, std::pair{tile.left, kLefts}})
            if (const size_t mark = marks + (side & 7); mark != marks && mark < tiles.size())
                drawOver(tiles[i], tiles[mark]);
    }
}

// Has a level played again from its start, and what's pressed in it kept (0x64a0).
void startRecording(World &world) {
    constexpr int kMost = 21;
    Game &game = world.game;
    const auto level = Canvas(game.console, game.data.graphics, game.page)
                           .askNumber(30, game.words(game.episode.words.recordFrom), kMost);
    if (!level || !game.hasLevel(*level))
        return;
    game.request.record = *level;
    world.leaving = Leaving::kReplay;
}

// Writes what was recorded, and has the level be done (0x6534).
void endRecording(World &world) {
    Game &game = world.game;
    constexpr int kMost = 9;
    const auto number = Canvas(game.console, game.data.graphics, game.page)
                            .askNumber(22, game.words(game.episode.words.saveDemo), kMost);
    if (number)
        writeWritten(game.saves, "DEMO" + std::to_string(*number) + ".CK" + std::to_string(game.data.episode),
                     packDemo(*game.recording));
    game.recording.reset();
    world.leaving = Leaving::kDone;
}

} // namespace

bool hearTestKeys(World &world) {
    if (!developerMode())
        return false;
    Game &game = world.game;
    const auto held = [&game](uint8_t key) { return game.console.keyboard().held(key); };
    if (held(scan::kB)) {
        constexpr int kMost = 15;
        if (const auto color = Canvas(game.console, game.data.graphics, game.page)
                                   .askNumber(24, game.words(game.episode.words.borderColor), kMost))
            game.console.setBorder(uint8_t(*color));
    } else if (held(scan::kC)) {
        countObjects(world);
    } else if (held(scan::kD)) {
        game.recording ? endRecording(world) : startRecording(world);
    } else if (held(scan::kM)) {
        showMemory(game);
    } else if (held(scan::kT)) {
        lookThroughSprites(game);
    } else if (held(scan::kY)) {
        markTiles(world);
    } else {
        return false;
    }
    return true;
}

void endFullRecording(World &world) {
    if (world.game.recording && world.game.recording->keys.size() >= Demo::kMost)
        endRecording(world);
}

void showPrompt(Game &game) {
    Console &console = game.console;
    // The original has the card show text; here its words are in the game's letters.
    constexpr uint8_t kGrey = 7;
    constexpr int kBlinkFrames = 16;
    const uint8_t border = console.border();
    console.setBorder(0);
    console.forgetKeys();
    for (bool cursor = true; console.key() != scan::kEscape; cursor = !cursor) {
        Page screen;
        Canvas canvas(console, game.data.graphics, screen);
        canvas.setColor(kGrey);
        const int x = canvas.write(0, 0, game.words(game.episode.words.prompt));
        if (cursor)
            canvas.across(x, x + 5, 8, kGrey);
        canvas.show();
        console.frames(kBlinkFrames);
    }
    console.setBorder(border);
}

} // namespace reluva::keen::galaxy
