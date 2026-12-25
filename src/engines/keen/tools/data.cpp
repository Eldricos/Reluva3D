// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Commander Keen commands for what's in a game's files.

#include "audio/wav.h"
#include "common/md5.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/keen/dos_screen.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/text.h"
#include "engines/keen/pages/items.h"
#include "engines/keen/releases.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/text.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// A line of what was read: how many of what, and a digest of it all.
class Line {
public:
    explicit Line(std::string name) : _name(std::move(name)) {}
    ~Line() { std::printf("%-12s %-64s %s\n", _name.c_str(), _text.c_str(), _md5.hexDigest().c_str()); }
    Line(const Line &) = delete;
    Line &operator=(const Line &) = delete;

    void say(const std::string &text) { _text += (_text.empty() ? "" : ", ") + text; }
    void count(size_t n, const char *what) { say(std::to_string(n) + " " + what); }
    void add(const std::vector<uint8_t> &bytes) { _md5.update(bytes.data(), bytes.size()); }
    void add(const std::string &text) { _md5.update(text.data(), text.size()); }
    // Numbers, two bytes each whatever the system's order.
    void add(const std::vector<uint16_t> &words) {
        for (const uint16_t word : words)
            number(word);
    }
    void number(int value) {
        const uint8_t bytes[2] = {uint8_t(value), uint8_t(value >> 8)};
        _md5.update(bytes, sizeof bytes);
    }
    void add(const keen::Picture &picture) {
        number(picture.width);
        number(picture.height);
        add(picture.pixels);
    }
    void add(const std::vector<keen::Picture> &pictures) {
        for (const keen::Picture &picture : pictures)
            add(picture);
    }

private:
    std::string _name;
    std::string _text;
    Md5 _md5;
};

std::string size(int width, int height) {
    return std::to_string(width) + "x" + std::to_string(height);
}

void addScreen(Line &line, std::span<const uint8_t> screen) {
    line.count(screen.empty() ? 0 : 1, "text screen");
    line.add(std::vector<uint8_t>(screen.begin(), screen.end()));
}

void checkVorticons(const keen::vorticons::Data &data) {
    {
        Line line("program");
        line.count(data.program.tiles().size(), "tiles' behaviour");
        for (const auto &tile : data.program.tiles())
            for (const int value : {tile.frames, tile.behaviour, tile.top, tile.right, tile.bottom, tile.left})
                line.number(value);
        addScreen(line, data.program.exitScreen());
    }
    {
        Line line("EGALATCH");
        line.count(data.graphics.glyphs.size(), "letters");
        line.count(data.graphics.tiles.size(), "tiles");
        line.count(data.graphics.pictures.size(), "pictures");
        line.add(data.graphics.glyphs);
        line.add(data.graphics.tiles);
        for (const auto &picture : data.graphics.pictures) {
            line.add(picture.name);
            line.add(picture.picture);
        }
    }
    {
        Line line("EGASPRIT");
        line.count(data.graphics.sprites.size(), "sprites");
        for (const auto &sprite : data.graphics.sprites) {
            line.add(sprite.name);
            line.add(sprite.picture);
            for (const int value : {sprite.left, sprite.top, sprite.right, sprite.bottom})
                line.number(value);
        }
    }
    for (const auto &level : data.levels) {
        Line line(level.name);
        line.say(size(level.level.width, level.level.height));
        line.count(size_t(std::count_if(level.level.objects.begin(), level.level.objects.end(),
                                        [](uint16_t object) { return object != 0; })),
                   "objects");
        line.add(level.level.tiles);
        line.add(level.level.objects);
    }
    for (const auto &screen : data.screens) {
        Line line(screen.name);
        line.say(size(screen.picture.width, screen.picture.height));
        line.add(screen.picture);
    }
    {
        Line line("sounds");
        line.count(data.sounds.size(), "sounds");
        size_t notes = 0;
        for (const auto &sound : data.sounds) {
            line.add(sound.name);
            line.number(sound.priority);
            line.add(sound.divisors);
            notes += sound.divisors.size();
        }
        line.count(notes, "notes");
    }
    for (const auto &text : data.texts) {
        Line line(text.name);
        const auto lines = keen::vorticons::layOutText(text.bytes);
        line.count(text.bytes.size(), "characters");
        line.count(lines.size(), "lines");
        for (const auto &one : lines)
            line.add(one.text + (one.highlight ? "~" : "") + "\n");
    }
}

// How many of some pictures are in the file at all.
size_t present(const std::vector<keen::Picture> &pictures) {
    return size_t(std::count_if(pictures.begin(), pictures.end(),
                                [](const keen::Picture &picture) { return !picture.pixels.empty(); }));
}

Error checkExtra(const keen::galaxy::Extra &extra, const keen::galaxy::Graphics &graphics) {
    using keen::galaxy::ExtraKind;
    Line line("part " + std::to_string(extra.chunk));
    line.add(extra.bytes);
    switch (extra.kind) {
    case ExtraKind::kText: {
        std::vector<keen::galaxy::TextPage> pages;
        if (Error err = keen::galaxy::layOutText(extra.bytes, graphics, pages))
            return err;
        size_t words = 0;
        for (const auto &page : pages) {
            for (const auto &word : page.words) {
                line.number(word.x);
                line.number(word.y);
            }
            words += page.words.size();
        }
        line.say("text");
        line.count(pages.size(), "pages");
        line.count(words, "words");
        break;
    }
    case ExtraKind::kLetters: {
        keen::Picture letters;
        if (Error err = keen::galaxy::readLetters(extra.bytes, letters))
            return err;
        line.say("giant letters");
        line.say(size(letters.width, letters.height));
        line.add(letters);
        break;
    }
    case ExtraKind::kDosScreen:
        addScreen(line, keen::readDosScreen(extra.bytes));
        break;
    case ExtraKind::kStars: {
        std::vector<keen::galaxy::Star> stars;
        if (Error err = keen::galaxy::readStars(extra.bytes, stars))
            return err;
        line.count(stars.size(), "stars");
        break;
    }
    case ExtraKind::kDemo: {
        keen::galaxy::Demo demo;
        if (Error err = keen::galaxy::readDemo(extra.bytes, demo))
            return err;
        size_t steps = 0;
        for (const auto &keys : demo.keys)
            steps += keys.steps;
        line.say("recording of level " + std::to_string(demo.level));
        line.count(steps, "steps");
        break;
    }
    }
    return Error::success();
}

Error checkGalaxy(const keen::galaxy::Data &data) {
    const auto &graphics = data.graphics;
    {
        Line line("program");
        line.count(data.program.backTiles().size() + data.program.frontTiles().size(), "tiles' behaviour");
        for (const auto &tile : data.program.backTiles())
            for (const int value : {int(tile.ticks), int(tile.next)})
                line.number(value);
        for (const auto &tile : data.program.frontTiles())
            for (const int value : {int(tile.top), int(tile.right), int(tile.bottom), int(tile.left), int(tile.next),
                                    int(tile.behaviour), int(tile.ticks)})
                line.number(value);
        addScreen(line, data.program.startScreen());
    }
    {
        Line line("fonts");
        for (const auto &font : graphics.fonts) {
            line.say(std::to_string(font.height) + " high");
            for (const auto &glyph : font.glyphs) {
                line.number(glyph.width);
                line.add(glyph.pixels);
            }
        }
    }
    {
        Line line("pictures");
        line.count(present(graphics.pictures), "pictures");
        line.count(graphics.maskedPictures, "of them masked");
        line.add(graphics.pictures);
    }
    {
        Line line("sprites");
        size_t drawn = 0;
        for (const auto &sprite : graphics.sprites) {
            line.add(sprite.picture);
            for (const int value :
                 {sprite.originX, sprite.originY, sprite.left, sprite.top, sprite.right, sprite.bottom, sprite.shifts})
                line.number(value);
            drawn += !sprite.picture.pixels.empty();
        }
        line.count(drawn, "sprites");
    }
    {
        Line line("tiles");
        line.count(graphics.glyphs.size(), "small");
        line.count(graphics.maskedGlyphs.size(), "small masked");
        line.count(present(graphics.tiles), "back");
        line.count(present(graphics.maskedTiles), "front");
        for (const auto *tiles : {&graphics.glyphs, &graphics.maskedGlyphs, &graphics.tiles, &graphics.maskedTiles})
            line.add(*tiles);
    }
    for (const auto &extra : graphics.extras)
        if (Error err = checkExtra(extra, graphics))
            return Error::fail("part " + std::to_string(extra.chunk) + " of EGAGRAPH: " + err.message);
    for (const auto &map : data.maps) {
        Line line("level " + std::to_string(map.number));
        line.say(size(map.width, map.height));
        line.add(map.name);
        line.add(map.back);
        line.add(map.front);
        line.add(map.info);
    }
    {
        Line line("sounds");
        line.count(data.audio.speaker.size(), "for the speaker");
        line.count(data.audio.adLib.size(), "for an AdLib");
        for (const auto &sound : data.audio.speaker) {
            line.number(sound.priority);
            line.add(sound.notes);
        }
        for (const auto &sound : data.audio.adLib) {
            line.number(sound.priority);
            line.number(sound.block);
            line.add(std::vector<uint8_t>(sound.instrument.begin(), sound.instrument.end()));
            line.add(sound.notes);
        }
    }
    for (size_t i = 0; i < data.audio.songs.size(); ++i) {
        Line line("song " + std::to_string(i));
        const auto &song = data.audio.songs[i];
        line.count(song.writes.size(), "writes");
        line.count(keen::galaxy::songTicks(song), "ticks");
        for (const auto &write : song.writes)
            for (const int value : {int(write.reg), int(write.value), int(write.ticks)})
                line.number(value);
    }
    return Error::success();
}

// An episode's number from a game's id (keen4), or 0.
int episodeOf(const std::string &id) {
    const auto &games = keen::games();
    for (size_t i = 0; i < games.size(); ++i)
        if (id == games[i].id)
            return int(i) + 1;
    return 0;
}

constexpr int kFirstGalaxy = 4;

int cmdCheck(int argc, char **argv) {
    const int episode = argc < 4 ? 0 : episodeOf(argv[3]);
    if (episode == 0) {
        std::fprintf(stderr, "usage: reluva-tool keen check <game folder> <game id>\n");
        return 2;
    }
    Error err;
    if (episode < kFirstGalaxy) {
        keen::vorticons::Data data;
        err = keen::vorticons::load(argv[2], episode, data);
        if (!err)
            checkVorticons(data);
    } else {
        keen::galaxy::Data data;
        err = keen::galaxy::load(argv[2], episode, data);
        if (!err)
            err = checkGalaxy(data);
    }
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    return err ? 1 : 0;
}

int cmdRegisters(int argc, char **argv) {
    const int episode = argc < 5 ? 0 : episodeOf(argv[3]);
    if (episode < kFirstGalaxy) {
        std::fprintf(stderr, "usage: reluva-tool keen registers <game folder> <keen4 or keen5> <song>\n");
        return 2;
    }
    keen::galaxy::Data data;
    if (Error err = keen::galaxy::load(argv[2], episode, data)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const auto song = size_t(parseNumber(argv[4]));
    if (song >= data.audio.songs.size()) {
        std::fprintf(stderr, "there are %zu songs, from 0\n", data.audio.songs.size());
        return 1;
    }
    size_t tick = 0;
    for (const auto &write : data.audio.songs[song].writes) {
        std::printf("%zu %02x %02x\n", tick, unsigned(write.reg), unsigned(write.value));
        tick += write.ticks;
    }
    return 0;
}

// A name to give a file: letters, digits and dashes.
std::string fileName(const std::string &text) {
    std::string name;
    for (const char c : text)
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
            name += c;
        else if (!name.empty() && name.back() != '-')
            name += '-';
    while (!name.empty() && name.back() == '-')
        name.pop_back();
    return name;
}

audio::Sound record(audio::Stream &stream) {
    constexpr int kAtOnce = 4096;
    audio::Sound sound;
    sound.rate = stream.rate();
    sound.channels = stream.stereo() ? 2 : 1;
    while (!stream.ended()) {
        const size_t before = sound.samples.size();
        sound.samples.resize(before + kAtOnce);
        sound.samples.resize(before + size_t(stream.read(&sound.samples[before], kAtOnce)));
    }
    return sound;
}

int cmdExport(int argc, char **argv) {
    const int episode = argc < 5 ? 0 : episodeOf(argv[3]);
    if (episode == 0) {
        std::fprintf(stderr, "usage: reluva-tool keen export <game folder> <game id> <new folder> [list]\n");
        return 2;
    }
    std::vector<keen::ItemList> lists;
    if (Error err = keen::listItems(argv[2], episode, lists)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const std::string wanted = argc > 5 ? argv[5] : "";
    size_t written = 0;
    for (const keen::ItemList &list : lists) {
        const std::string listName = fileName(list.name);
        if (!wanted.empty() && wanted != listName)
            continue;
        const std::filesystem::path folder = std::filesystem::path(argv[4]) / listName;
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
        for (size_t i = 0; i < list.items.size(); ++i) {
            const keen::Item &item = list.items[i];
            const std::string name = std::to_string(i) + "-" + fileName(item.name);
            constexpr int kRate = 44100;
            const keen::Shown shown = item.show ? item.show() : keen::Shown{};
            Bytes file;
            if (!shown.picture.pixels.empty())
                file = image::encodePng(keen::toImage(shown.picture));
            else if (item.sound)
                file = audio::encodePcmWav(*item.sound());
            else if (item.music)
                file = audio::encodePcmWav(record(*item.music(kRate, 1)));
            else
                continue;
            if (!writeFile(folder / (name + (item.show ? ".png" : ".wav")), file)) {
                std::fprintf(stderr, "%s can't be written to\n", folder.string().c_str());
                return 1;
            }
            ++written;
        }
    }
    std::printf("%zu files written\n", written);
    return written == 0 ? 1 : 0;
}

const Commands
    kCommands("keen",
              {
                  {"check", "<game folder> <game id>",
                   "read every file of a game to its end; print what's in each, and a digest of it", cmdCheck},
                  {"export", "<game folder> <game id> <new folder> [list]",
                   "write what the data viewer shows as pictures and sounds, all of it or one list (Songs)", cmdExport},
                  {"registers", "<game folder> <game id> <song>",
                   "a song of episode 4 or 5 as what's written to an AdLib: tick, register, value", cmdRegisters},
              });

} // namespace
