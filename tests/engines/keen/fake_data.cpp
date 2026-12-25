// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "tests/engines/keen/fake_data.h"

#include "common/bytes.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/map_walk.h"
#include "engines/keen/galaxy/program.h"
#include "engines/keen/vorticons/episode.h"
#include "tests/support/lzexe_writer.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <utility>

namespace reluva::keen::test {

namespace {

using reluva::test::makePlainLzexe;
using reluva::test::writeFile;

// Where the readers look in each program (docs/engines/keen/formats/).
struct VorticonsPlaces {
    size_t size;
    size_t data;
    size_t tiles;
    size_t tileCount;
    size_t exitScreen;
    size_t sounds;
    size_t help;
    size_t story;
    size_t ending;
    size_t previews;
};
constexpr std::array<VorticonsPlaces, 3> kVorticons = {{
    {0x18684, 0x13050, 0x130f8, 611, 0x12080, 0, 0, 0, 0, 0},
    {0x1cd90, 0x17780, 0x17828, 689, 0x11780, 0x12730, 0x15bc0, 0x16ac0, 0x15840, 0x163a0},
    {0x1f080, 0x19820, 0x198c8, 715, 0x12ac0, 0x13a70, 0x179d0, 0x18bd0, 0x181a0, 0x184e0},
}};
struct GalaxyPlaces {
    size_t size;
    size_t graphicsHead;
    size_t graphicsDictionary;
    size_t audioHead;
    size_t audioDictionary;
    size_t mapHead;
    size_t startScreen;
    size_t chunks;
    size_t glyphs;
    size_t tiles;
    size_t tileCount;
    size_t maskedCount;
    size_t pictures;
    size_t sprites;
    size_t sounds;
    size_t songs;
};
constexpr std::array<GalaxyPlaces, 2> kGalaxy = {{
    {0x3d740, 0x21080, 0x358f6, 0x20df0, 0x354f6, 0x24830, 0x1fe40, 4751, 521, 523, 1296, 2916, 115, 397, 52, 6},
    {0x3e370, 0x21fc0, 0x362c4, 0x21c80, 0x35ec4, 0x25990, 0x20cd0, 4931, 448, 450, 1512, 2952, 93, 346, 64, 14},
}};
constexpr size_t kMaskedPictures = 3;
constexpr size_t kUnused = 0xffffff;

constexpr size_t kLightSwitch = 0x1e0; // a tile that the rules know by its number

// What the made-up texts of episodes 1 to 3 say.
const std::string kHelp = "~A HEADING\r\n\r\nSome words that go on for more than the window has room for, and "
                          "so are broken.\r\nThe same paragraph.\x1f\nThe end.\x1a";

Bytes makeSounds() {
    constexpr int kEntries = 4;
    Bytes notes;
    Bytes table = fromText(std::string("SND\0", 4));
    const std::array<const char *, kEntries> names = {"UPSND", "DOWNSND", "__UnNamed__", "__UnNamed__"};
    const auto start = [&] { return 16 * (kEntries + 1) + notes.size(); };
    Bytes entries;
    for (size_t i = 0; i < names.size(); ++i) {
        add16(entries, int(start()));
        entries.push_back(uint8_t(10 * (i + 1)));
        entries.push_back(8);
        addName(entries, names[i], 12);
        for (int note = 0; note < 20; ++note)
            add16(notes, i == 0 ? 3000 - note * 100 : note % 4 == 3 ? 0 : 1000 + note * 100);
        add16(notes, 0xffff);
    }
    add16(table, int(start()));
    add16(table, kEntries);
    addName(table, "", 8);
    add(table, entries);
    add(table, notes);
    return table;
}

/** How many of each thing there are to draw. */
struct Pictures {
    size_t tiles = 8;
    std::vector<int> widths = {24, 40}; // the pictures'
    std::vector<int> spriteHeights = {8, 24};
};

// EGAHEAD, EGALATCH and EGASPRIT.
void makeVorticonsGraphics(const std::filesystem::path &dir, int episode, const Pictures &counts = {}) {
    const std::string ending = ".CK" + std::to_string(episode);
    constexpr size_t kGlyphs = 256;
    std::array<Bytes, ega::kPlanes> latch;
    const auto addLatch = [&](const Picture &picture) {
        const Bytes planes = toPlanes(picture, Mask::kNone);
        const size_t size = planes.size() / latch.size();
        for (size_t plane = 0; plane < latch.size(); ++plane)
            latch[plane].insert(latch[plane].end(), planes.begin() + ptrdiff_t(plane * size),
                                planes.begin() + ptrdiff_t((plane + 1) * size));
    };
    for (size_t i = 0; i < kGlyphs; ++i)
        addLatch(makePicture(8, 8, int(i)));
    const size_t tilesAt = latch[0].size();
    for (size_t i = 0; i < counts.tiles; ++i)
        addLatch(makePicture(16, 16, int(i)));
    const size_t picturesAt = latch[0].size();
    Bytes pictures;
    for (const int width : counts.widths) {
        add16(pictures, width / 8);
        add16(pictures, 10);
        add32(pictures, latch[0].size() - picturesAt);
        addName(pictures, "PIC" + std::to_string(width), 8);
        addLatch(makePicture(width, 10, width));
    }
    std::array<Bytes, ega::kPlanes + 1> sprit;
    Bytes sprites;
    for (const int height : counts.spriteHeights) {
        for (auto &plane : sprit)
            plane.resize((plane.size() + 15) / 16 * 16);
        add16(sprites, 2);
        add16(sprites, height);
        add16(sprites, int(sprit[0].size() % 16));
        add16(sprites, int(sprit[0].size() / 16));
        for (const int edge : {1, 2, 14, height - 1})
            add16(sprites, edge * 256);
        addName(sprites, "TALL" + std::to_string(height), 16);
        sprites.resize(sprites.size() + 96);
        const Bytes planes = toPlanes(makePicture(16, height, height, true), Mask::kLast);
        const size_t size = planes.size() / sprit.size();
        for (size_t plane = 0; plane < sprit.size(); ++plane)
            sprit[plane].insert(sprit[plane].end(), planes.begin() + ptrdiff_t(plane * size),
                                planes.begin() + ptrdiff_t((plane + 1) * size));
    }
    Bytes head;
    add32(head, latch[0].size());
    add32(head, sprit[0].size());
    add32(head, 48);
    add32(head, 48 + pictures.size());
    add16(head, int(kGlyphs));
    add32(head, 0);
    add16(head, 0);
    add32(head, 0);
    add16(head, int(counts.tiles));
    add32(head, tilesAt);
    add16(head, int(pictures.size() / 16));
    add32(head, picturesAt);
    add16(head, int(sprites.size() / 128));
    add32(head, 0);
    add16(head, episode == 1 ? 3 : 0);
    add(head, pictures);
    add(head, sprites);
    writeFile(dir / ("EGAHEAD" + ending), head);
    Bytes latchFile;
    for (const Bytes &plane : latch)
        add(latchFile, plane);
    Bytes spritFile;
    for (const Bytes &plane : sprit)
        add(spritFile, plane);
    writeFile(dir / ("EGALATCH" + ending), episode == 1 ? packLzw(latchFile) : latchFile);
    writeFile(dir / ("EGASPRIT" + ending), episode == 1 ? packLzw(spritFile) : spritFile);
}

// A full-screen picture: its planes in runs, but for the first bytes.
Bytes makeScreen() {
    constexpr size_t kPlane = 8192;
    Bytes file;
    add32(file, kPlane * ega::kPlanes);
    for (int plane = 0; plane < ega::kPlanes; ++plane) {
        add(file, {0x83, 1, 2, 3, uint8_t(plane)});
        size_t left = kPlane - 4;
        while (left > 0) {
            const size_t run = left < 133 ? left : 130;
            add(file, {uint8_t(run - 3), uint8_t(0x0f << plane)});
            left -= run;
        }
    }
    return file;
}

// EGAGRAPH or AUDIO: chunks after one another, and where each starts.
struct ChunkFile {
    Bytes bytes;
    std::vector<size_t> offsets;

    void addUnused() { offsets.push_back(kUnused); }
    void addStored(const Bytes &chunk) {
        offsets.push_back(bytes.size());
        add(bytes, chunk);
    }
    void addChunk(const Bytes &chunk) {
        offsets.push_back(bytes.size());
        add32(bytes, chunk.size());
        add(bytes, packWithDictionary(chunk));
    }
};

Bytes makeFont() {
    constexpr int kHeight = 10;
    Bytes font;
    add16(font, kHeight);
    for (int c = 0; c < 256; ++c)
        add16(font, 770 + (c > ' ' ? kHeight : 0));
    for (int c = 0; c < 256; ++c)
        font.push_back(c < ' ' ? 0 : c == ' ' ? 7 : uint8_t(5 + c % 4));
    font.resize(770 + kHeight);
    for (int y = 0; y < kHeight; ++y)
        font.push_back(y % 2 ? 0xa8 : 0x50);
    return font;
}

Bytes makeLetters() {
    Bytes letters;
    add16(letters, 2);
    add16(letters, 40);
    add16(letters, 8);
    add16(letters, 8 + 8);
    for (const int run : {10, 20, 10, 0xffff, 0, 40, 0xffff})
        add16(letters, run);
    return letters;
}

const std::string kPages =
    "\r\n^P a page\r\n^G 20, 8, 6\r\n^c0Words beside a picture, more of them than one line has "
    "room for.\r\nA new line.\r\n^L 100,50\r\nLower.\r\n^P\r\n^B 30,40,50,60\r\n^T 60,16,7,35\r\n"
    "^CfWhite  words.\r\n^E\r\n";

// What a made-up game of episode 4 or 5 has.
struct GalaxyParts {
    size_t pictures = 2; // of each kind, with none for the rest
    size_t tiles = 4;    // of each layer
    int glyphs = 6;
    bool plainTiles = false; // each of one colour, so that what's on them shows
    Bytes demo = {1, 0, 4, 0, 30, 5, 10, 6, 99};
};

void makeEgaGraph(const GalaxyPlaces &at, int episode, const GalaxyParts &parts, ChunkFile &file) {
    using galaxy::ExtraKind;
    std::array<Bytes, 3> tables;
    for (size_t i = 0; i < at.pictures; ++i) {
        add16(tables[0], 4);
        add16(tables[0], 20);
    }
    for (size_t i = 0; i < kMaskedPictures; ++i) {
        add16(tables[1], 2);
        add16(tables[1], 6);
    }
    for (size_t i = 0; i < at.sprites; ++i)
        for (const int value : {2, 12, -32, 16, -16, 32, 200, 180, 4})
            add16(tables[2], value);
    for (const Bytes &table : tables)
        file.addChunk(table);
    for (int i = 0; i < 3; ++i)
        file.addChunk(makeFont());
    const auto addPictures = [&](size_t count, int width, int height, Mask mask) {
        for (size_t i = 0; i < count; ++i)
            if (i < parts.pictures)
                file.addChunk(toPlanes(makePicture(width, height, int(i), mask != Mask::kNone), mask));
            else
                file.addUnused();
    };
    addPictures(at.pictures, 32, 20, Mask::kNone);
    addPictures(kMaskedPictures, 16, 6, Mask::kFirst);
    addPictures(at.sprites, 16, 12, Mask::kFirst);
    const auto addGlyphs = [&](Mask mask) {
        Bytes glyphs;
        for (int i = 0; i < parts.glyphs; ++i)
            add(glyphs, toPlanes(makePicture(8, 8, i, mask != Mask::kNone), mask));
        Bytes packed = packWithDictionary(glyphs);
        packed.resize(packed.size() + 4);
        file.addStored(packed);
    };
    addGlyphs(Mask::kNone);
    addGlyphs(Mask::kFirst);
    const auto addTiles = [&](size_t count, Mask mask) {
        for (size_t i = 0; i < count; ++i)
            if (i < parts.tiles) {
                Picture tile = makePicture(16, 16, int(i), mask != Mask::kNone);
                if (parts.plainTiles)
                    std::fill(tile.pixels.begin(), tile.pixels.end(), uint8_t(mask == Mask::kNone ? i : i + 8));
                file.addStored(packWithDictionary(toPlanes(tile, mask)));
            } else {
                file.addUnused();
            }
    };
    addTiles(at.tileCount, Mask::kNone);
    addTiles(at.maskedCount, Mask::kFirst);

    Bytes stars;
    for (const int start : {100, 3, 200, -3})
        for (int i = 0; i < 4000; ++i)
            add16(stars, start * (i % 50));
    const auto addExtra = [&](ExtraKind kind) {
        file.addChunk(kind == ExtraKind::kText        ? fromText(kPages)
                      : kind == ExtraKind::kLetters   ? makeLetters()
                      : kind == ExtraKind::kDosScreen ? makeDosScreen('G')
                      : kind == ExtraKind::kStars     ? stars
                                                      : parts.demo);
    };
    using enum ExtraKind;
    const std::vector<ExtraKind> first = {kDosScreen, kLetters, kLetters, kDosScreen};
    if (episode == 4)
        std::for_each(first.begin(), first.end(), addExtra);
    for (int i = 0; i < 7; ++i)
        addExtra(kText);
    if (episode == 5) {
        std::for_each(first.begin(), first.end(), addExtra);
        addExtra(kStars);
    }
    for (int i = 0; i < 5; ++i)
        addExtra(kDemo);
}

void makeAudio(const GalaxyPlaces &at, ChunkFile &file) {
    for (size_t i = 0; i < at.sounds; ++i) {
        Bytes sound;
        add32(sound, 30);
        add16(sound, int(i));
        for (int note = 0; note < 30; ++note)
            sound.push_back(uint8_t(note % 7 == 6 ? 0 : 20 + note / 2));
        sound.push_back(0);
        file.addChunk(sound);
    }
    for (size_t i = 0; i < at.sounds; ++i) {
        Bytes sound;
        add32(sound, 30);
        add16(sound, int(i));
        add(sound, {0x21, 0x21, 0x10, 0, 0xf0, 0xf0, 0x7a, 0x7a, 0, 0, 0, 0, 0, 0, 0, 0, 4});
        for (int note = 0; note < 30; ++note)
            sound.push_back(uint8_t(note % 7 == 6 ? 0 : 60 + note * 4));
        sound.push_back(0);
        file.addChunk(sound);
    }
    // The recorded sounds are none, at an end past where the songs start.
    const size_t end = file.bytes.size();
    file.offsets.insert(file.offsets.end(), at.sounds, end + 10);
    for (size_t i = 0; i < at.songs; ++i) {
        Bytes song;
        add16(song, 0);
        const auto write = [&](int reg, int value, int ticks) {
            add(song, {uint8_t(reg), uint8_t(value)});
            add16(song, ticks);
        };
        for (const auto &[reg, value] : {std::pair(0x20, 0x21),
                                         {0x23, 0x21},
                                         {0x40, 0x10},
                                         {0x60, 0xf0},
                                         {0x63, 0xf0},
                                         {0x80, 0x7a},
                                         {0x83, 0x7a}})
            write(reg, value, 0);
        for (int note = 0; note < 4; ++note) {
            write(0xa0, 0x40 + note * 0x10 + int(i), 0);
            write(0xb0, 0x31, 50);
            write(0xb0, 0x11, 10);
        }
        writeLE16(song.data(), uint16_t(song.size() - 2));
        file.addChunk(song);
    }
}

// A level of episodes 4 and 5: the words of its back, front and info layers, row by row.
struct GalaxyLevel {
    int width = 0;
    std::array<std::vector<uint16_t>, 3> planes;
};

// Levels by their numbers, and where each one's header is; 0 for none.
Bytes makeGameMaps(const std::map<size_t, GalaxyLevel> &levels, std::vector<size_t> &headers) {
    Bytes file = fromText("TED5v1.0");
    for (const auto &[number, level] : levels) {
        const size_t cells = level.planes[0].size();
        std::array<size_t, 3> starts{};
        std::array<size_t, 3> sizes{};
        for (size_t plane = 0; plane < 3; ++plane) {
            Bytes runs;
            add16(runs, int(cells * 2));
            add(runs, packRlew(level.planes[plane], 0xabcd));
            starts[plane] = file.size();
            add16(file, int(runs.size()));
            for (size_t i = 0; i < runs.size(); i += 2)
                if (runs[i + 1] == 0xa7 || runs[i + 1] == 0xa8)
                    add(file, {0, runs[i + 1], runs[i]});
                else
                    add(file, {runs[i], runs[i + 1]});
            sizes[plane] = file.size() - starts[plane];
        }
        headers.resize(number + 1);
        headers[number] = file.size();
        for (const size_t start : starts)
            add32(file, start);
        for (const size_t size : sizes)
            add16(file, int(size));
        add16(file, level.width);
        add16(file, int(cells / size_t(level.width)));
        addName(file, "Level " + std::to_string(level.width), 16);
    }
    return file;
}

// What a tile does, as the program has it: its frames, behaviour, and top, right, bottom and left.
using TileWords = std::array<int, 6>;

// A whole game but for its pictures and levels.
void makeVorticonsProgram(const std::filesystem::path &dir, int episode,
                          const std::function<TileWords(size_t tile)> &info,
                          const std::vector<std::pair<uint16_t, std::string>> &words = {}) {
    const std::string ending = ".CK" + std::to_string(episode);
    const VorticonsPlaces &at = kVorticons[size_t(episode - 1)];
    Bytes image(at.size);
    for (size_t tile = 0; tile < at.tileCount; ++tile) {
        const TileWords words = info(tile);
        for (size_t list = 0; list < words.size(); ++list)
            writeLE16(&image[at.tiles + (list * at.tileCount + tile) * 2], uint16_t(words[list]));
    }
    put(image, at.exitScreen, makeDosScreen('V'));
    for (const auto &[place, text] : words)
        put(image, at.data + place, fromText(text));
    const Bytes sounds = makeSounds();
    const std::array<std::pair<const char *, size_t>, 4> texts = {
        {{"HELPTEXT", at.help}, {"STORYTXT", at.story}, {"ENDTEXT", at.ending}, {"PREVIEWS", at.previews}}};
    if (at.sounds)
        put(image, at.sounds, sounds);
    else
        writeFile(dir / ("SOUNDS" + ending), sounds);
    for (const auto &[name, place] : texts)
        if (place)
            put(image, place, fromText(kHelp));
        else
            writeFile(dir / (name + ending), fromText(kHelp));
    writeFile(dir / ("KEEN" + std::to_string(episode) + ".EXE"), makePlainLzexe(image));
    for (const char *screen : {"FINALE", "PREVIEW2", "PREVIEW3"})
        writeFile(dir / (screen + ending), makeScreen());
}

constexpr std::array<const char *, 19> kLevels = {"01", "02", "03", "04", "05", "06", "07", "08", "09", "10",
                                                  "11", "12", "13", "14", "15", "16", "80", "81", "90"};

} // namespace

void add16(Bytes &bytes, int value) {
    bytes.push_back(uint8_t(value));
    bytes.push_back(uint8_t(value >> 8));
}

void add32(Bytes &bytes, size_t value) {
    add16(bytes, int(value & 0xffff));
    add16(bytes, int(value >> 16));
}

void add(Bytes &bytes, const Bytes &more) {
    bytes.insert(bytes.end(), more.begin(), more.end());
}

void addName(Bytes &bytes, const std::string &name, size_t size) {
    add(bytes, fromText(name));
    bytes.resize(bytes.size() + size - name.size());
}

void put(Bytes &bytes, size_t at, const Bytes &more) {
    std::copy(more.begin(), more.end(), bytes.begin() + ptrdiff_t(at));
}

Bytes fromWords(const std::vector<uint16_t> &words) {
    Bytes bytes;
    for (const uint16_t word : words)
        add16(bytes, word);
    return bytes;
}

Bytes fromText(const std::string &text) {
    return {text.begin(), text.end()};
}

Picture makePicture(int width, int height, int first, bool masked) {
    Picture picture{width, height, {}};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const bool corner = (x == 0 || x == width - 1) && (y == 0 || y == height - 1);
            picture.pixels.push_back(masked && corner ? kClear : uint8_t((first + x + y * 3) % ega::kColors));
        }
    return picture;
}

Bytes toPlanes(const Picture &picture, Mask mask) {
    Bytes out;
    const auto plane = [&](uint8_t bit) {
        for (size_t i = 0; i < picture.pixels.size(); i += 8) {
            uint8_t byte = 0;
            for (size_t x = 0; x < 8; ++x)
                byte = uint8_t(byte << 1 | (picture.pixels[i + x] & bit ? 1 : 0));
            out.push_back(byte);
        }
    };
    if (mask == Mask::kFirst)
        plane(kClear);
    for (int i = 0; i < ega::kPlanes; ++i)
        plane(uint8_t(1 << i));
    if (mask == Mask::kLast)
        plane(kClear);
    return out;
}

Bytes packRlew(const std::vector<uint16_t> &words, uint16_t mark) {
    Bytes out;
    for (size_t i = 0; i < words.size();) {
        size_t run = 1;
        while (i + run < words.size() && words[i + run] == words[i])
            ++run;
        if (run > 3 || words[i] == mark) {
            for (const size_t word : {size_t(mark), run, size_t(words[i])})
                add16(out, int(word));
            i += run;
        } else {
            add16(out, words[i++]);
        }
    }
    return out;
}

Bytes packLzw(const Bytes &bytes) {
    constexpr int kMostBits = 12;
    Bytes out;
    add32(out, bytes.size());
    add16(out, kMostBits);
    uint32_t held = 0;
    int count = 0;
    size_t entries = 258;
    int bits = 9;
    for (size_t i = 0; i < bytes.size(); ++i) {
        // Every byte as itself, in as many bits as the reader's list has come to need.
        held = held << bits | bytes[i];
        for (count += bits; count >= 8; count -= 8)
            out.push_back(uint8_t(held >> (count - 8)));
        if (i > 0 && entries < size_t(1) << kMostBits)
            ++entries;
        if (entries >= (size_t(1) << bits) - 1 && bits < kMostBits)
            ++bits;
    }
    if (count > 0)
        out.push_back(uint8_t(held << (8 - count)));
    return out;
}

Bytes makeDosScreen(char letter) {
    Bytes screen = {0xfd, 0x00, 0xb8, 0x00, 0x00, 0xa0, 0x0f};
    for (int cell = 0; cell < 80 * 25; ++cell)
        add(screen, {uint8_t(cell < 80 ? letter : ' '), uint8_t(0x1e)});
    screen.push_back(0x1a);
    return screen;
}

Bytes makeDictionary() {
    // The bytes in pairs, then pairs of the pairs, and so on to one.
    Bytes dictionary;
    int next = 0;
    int from = 0;
    for (int count = 128; count > 0; count /= 2) {
        const int first = next;
        for (int i = 0; i < count; ++i, ++next)
            for (const int side : {0, 1})
                add16(dictionary, (count == 128 ? 0 : 256 + from) + i * 2 + side);
        from = first;
    }
    return dictionary;
}

Bytes packWithDictionary(const Bytes &bytes) {
    Bytes out;
    for (const uint8_t byte : bytes) {
        uint8_t turned = 0;
        for (int bit = 0; bit < 8; ++bit)
            turned = uint8_t(turned << 1 | (byte >> bit & 1));
        out.push_back(turned);
    }
    return out;
}

Bytes makeLevel(int width, const std::vector<uint16_t> &tiles, const std::vector<uint16_t> &objects) {
    std::vector<uint16_t> words(16);
    words[0] = uint16_t(width);
    words[1] = uint16_t(tiles.size() / size_t(width));
    words[2] = 2;
    const size_t plane = (tiles.size() + 7) / 8 * 8; // as the games' are, in whole paragraphs
    words[7] = uint16_t(plane * 2);
    words.insert(words.end(), tiles.begin(), tiles.end());
    words.resize(16 + plane);
    words.insert(words.end(), objects.begin(), objects.end());
    words.resize(16 + plane * 2);
    Bytes file;
    add32(file, words.size() * 2);
    add(file, packRlew(words, 0xfefe));
    return file;
}

void makeVorticons(const std::filesystem::path &dir, int episode) {
    makeVorticonsProgram(dir, episode, [](size_t tile) {
        const int t = int(tile);
        return TileWords{tile == 5 ? 2 : 1, t % 5, t * 2 % 5, t * 3 % 5, t * 4 % 5, 0};
    });
    makeVorticonsGraphics(dir, episode);
    for (const std::string level : kLevels)
        writeFile(dir / ("LEVEL" + level + ".CK" + std::to_string(episode)),
                  makeLevel(5, {1, 1, 1, 1, 1, 1, 5, 5, 5, 1, 2, 3, 4, 3, 2}, {0, 0, 0, 0, 0, 0, 255, 0, 7}));
}

Bytes makeLevel(const std::vector<std::string> &rows, const std::map<char, uint16_t> &objects) {
    std::vector<uint16_t> tiles;
    std::vector<uint16_t> starts;
    for (const std::string &row : rows)
        for (const char c : row) {
            const auto object = objects.find(c);
            starts.push_back(object == objects.end() ? 0 : object->second);
            tiles.push_back(uint16_t(object == objects.end() ? c : ' '));
        }
    return makeLevel(int(rows[0].size()), tiles, starts);
}

void makePlayable(const std::filesystem::path &dir, int episode) {
    const vorticons::Episode &rules = vorticons::episodeOf(episode);
    const vorticons::Words &words = rules.words();
    // A tile for each character, at its code.
    makeVorticonsProgram(
        dir, episode,
        [](size_t tile) {
            const auto touching = [](int behaviour) { return TileWords{1, behaviour, 0, 0, 0, 0}; };
            switch (tile) {
            case '#':
                return TileWords{1, 0, 1, 1, 1, 1};
            case '!':
                return touching(1);
            case 'D':
                return touching(2);
            case '$':
                return touching(6);
            case 'P':
                return touching(11);
            case 'r':
                return touching(15);
            case 'p':
                return touching(16);
            case 'E':
                return touching(17);
            case 'k':
                return touching(18);
            case 'S':
                return touching(22);
            case 'T':
                return touching(24);
            case 'B': // since taking it leaves the one before
                return touching(27);
            case '~': // in front of sprites
                return touching(-1);
            case kLightSwitch:
                return touching(25);
            default:
                return touching(0);
            }
        },
        {{words.menu, std::string("  begin\n\0  go on\n\0  3\n\0  4\n\0  5\n\0  6\n\0  7\n\0  8\n", 50)},
         {words.firstNames, "one"},
         {words.firstNames + 15, "two"},
         {words.firstNames + 30, "three"},
         {words.whichSave, "Which?"},
         {words.enterName, "Name:"}});
    Pictures counts;
    counts.tiles = rules.lastTile() + 1;
    counts.widths.assign(size_t(rules.pictures().last) + 1, 24);
    counts.spriteHeights.assign(rules.lastSprite() + 1, 24);
    // Shots are smaller than who shoots them.
    constexpr std::array<int, 3> kFirstShot = {108, 122, 102};
    std::fill_n(counts.spriteHeights.begin() + kFirstShot[size_t(episode - 1)], 4, 8);
    makeVorticonsGraphics(dir, episode, counts);
    const std::string ending = ".CK" + std::to_string(episode);
    const std::string wall(40, '#');
    const std::string air = "##" + std::string(36, ' ') + "##";
    std::vector<std::string> rows(20, air);
    for (const size_t row : {0, 1, 17, 18, 19})
        rows[row] = wall;
    const std::map<char, uint16_t> objects = {{'K', 255}, {'Y', 1}, {'G', 2}};
    for (const std::string level : kLevels)
        writeFile(dir / ("LEVEL" + level + ending), makeLevel(rows, objects));
    // The first has something of each kind on its floor, and the way out beyond them.
    rows[15] = "##    K         D            EE       ##";
    rows[16] = "##      $ p r k D  P  ~~     EE       ##";
    writeFile(dir / ("LEVEL01" + ending), makeLevel(rows, objects));
    rows[15] = "##    K                               ##";
    rows[16] = "##             !                      ##";
    writeFile(dir / ("LEVEL02" + ending), makeLevel(rows, objects));
    // The map: the first level, the second, which is in the way, and the ship.
    rows[15] = air;
    rows[16] = air;
    rows[8] = "##          K  1    2                 ##";
    rows[10] = "##    s                               ##";
    writeFile(dir / ("LEVEL80" + ending), makeLevel(rows, {{'K', 255}, {'1', 1}, {'2', 0x8002}, {'s', 0x14}}));
}

namespace {

// A whole game. `lists` is what the tiles do; `change` puts more in its program.
void writeGalaxy(const std::filesystem::path &dir, int episode, const GalaxyParts &parts,
                 const std::map<size_t, GalaxyLevel> &levels, const Bytes &lists,
                 const std::function<void(Bytes &)> &change) {
    const std::string ending = ".CK" + std::to_string(episode);
    const GalaxyPlaces &at = kGalaxy[size_t(episode - 4)];
    Bytes image(at.size);
    put(image, at.graphicsDictionary, makeDictionary());
    put(image, at.audioDictionary, makeDictionary());
    put(image, at.startScreen, makeDosScreen('G'));

    ChunkFile graphics;
    makeEgaGraph(at, episode, parts, graphics);
    graphics.offsets.push_back(graphics.bytes.size());
    for (size_t i = 0; i < graphics.offsets.size(); ++i)
        for (size_t byte = 0; byte < 3; ++byte)
            image[at.graphicsHead + i * 3 + byte] = uint8_t(graphics.offsets[i] >> byte * 8);
    writeFile(dir / ("EGAGRAPH" + ending), graphics.bytes);

    ChunkFile audio;
    makeAudio(at, audio);
    audio.offsets.push_back(audio.bytes.size());
    for (size_t i = 0; i < audio.offsets.size(); ++i)
        writeLE32(&image[at.audioHead + i * 4], uint32_t(audio.offsets[i]));
    writeFile(dir / ("AUDIO" + ending), audio.bytes);

    std::vector<size_t> headers;
    writeFile(dir / ("GAMEMAPS" + ending), makeGameMaps(levels, headers));
    Bytes mapHead;
    add16(mapHead, 0xabcd);
    for (size_t i = 0; i < 100; ++i)
        add32(mapHead, i < headers.size() && headers[i] ? headers[i] : i < 20 ? 0xffffffff : 0);
    add(mapHead, lists);
    put(image, at.mapHead, mapHead);
    change(image);
    writeFile(dir / ("KEEN" + std::to_string(episode) + "E.EXE"), makePlainLzexe(image));
}

// Layers from drawings: '#' is ground, '$' points, '!' deadly, and what's in
// `infos` starts something.
GalaxyLevel drawnLevel(const std::vector<std::string> &rows, const std::map<char, uint16_t> &infos) {
    GalaxyLevel level;
    level.width = int(rows[0].size());
    for (const std::string &row : rows)
        for (const char c : row) {
            const auto info = infos.find(c);
            level.planes[0].push_back(1);
            level.planes[1].push_back(c == '#' ? 1 : c == '$' ? 2 : c == '!' ? 3 : 0);
            level.planes[2].push_back(info == infos.end() ? 0 : info->second);
        }
    return level;
}

// A line of episode 4 or 5's table of states: how it's run is as the reader's Runs, and what it does by where the
// program has that, or 0.
struct MadeState {
    int at;
    int left;
    int right;
    int runs;
    bool pressed;
    int ticks;
    int move;
    uint32_t think;
    uint32_t contact;
    uint32_t draw;
    int next;
};

Bytes stateLine(const MadeState &state) {
    Bytes line;
    for (const int word : {state.left, state.right, state.runs, 0, int(state.pressed), state.ticks, state.move, 0})
        add16(line, word);
    for (const uint32_t place : {state.think, state.contact, state.draw}) {
        add16(line, int(place & 0xf));
        add16(line, int(place >> 4));
    }
    add16(line, state.next);
    return line;
}

} // namespace

void makeGalaxy(const std::filesystem::path &dir, int episode) {
    const GalaxyPlaces &at = kGalaxy[size_t(episode - 4)];
    std::map<size_t, GalaxyLevel> levels;
    for (const int width : {5, 3}) {
        GalaxyLevel &level = levels[levels.size()];
        level.width = width;
        for (size_t plane = 0; plane < 3; ++plane) {
            level.planes[plane].assign(size_t(width) * 4, plane == 0 ? 2 : 0);
            level.planes[plane][1] = plane == 2 ? 0xa701 : 1;
            level.planes[plane][2] = plane == 2 ? 0xabcd : 3;
        }
    }
    Bytes lists;
    for (size_t i = 0; i < at.tileCount * 2 + at.maskedCount * 7; ++i)
        lists.push_back(uint8_t(i % 11));
    writeGalaxy(dir, episode, {}, levels, lists, [](Bytes &) {});
}

void makePlayableGalaxy(const std::filesystem::path &dir, int episode) {
    const GalaxyPlaces &at = kGalaxy[size_t(episode - 4)];
    // The sides and the behaviours of ground, points and what's deadly.
    Bytes lists(at.tileCount * 2 + at.maskedCount * 7);
    for (size_t side = 0; side < 4; ++side)
        lists[at.tileCount * 2 + at.maskedCount * side + 1] = 1;
    const size_t behaviours = at.tileCount * 2 + at.maskedCount * 5;
    lists[behaviours + 2] = 21;
    lists[behaviours + 3] = 3;

    constexpr int kWidth = 40;
    const std::string wall(kWidth, '#');
    const std::string air = "##" + std::string(kWidth - 4, ' ') + "##";
    // One's way out is at its right.
    const std::string open = "##" + std::string(kWidth - 2, ' ');
    std::vector<std::string> rows(24, air);
    for (const size_t row : {0, 1, 21, 22, 23})
        rows[row] = wall;
    const std::map<char, uint16_t> infos = {{'K', 1}, {'M', 3}, {'1', 0xc001}, {'2', 0xc002}};
    std::map<size_t, GalaxyLevel> levels;
    rows[10] = "##    M  1    2                       ##";
    levels[0] = drawnLevel(rows, infos);
    for (const size_t row : {10, 17, 18, 19, 20})
        rows[row] = open;
    rows[20] = "##   K      $ $                         ";
    levels[1] = drawnLevel(rows, infos);
    rows[20] = "##   K         !!!!!!                   ";
    levels[2] = drawnLevel(rows, infos);
    rows[20] = "##   K                                  ";
    levels[19] = drawnLevel(rows, infos);

    // Keen's states at their places, in the ways that the test needs, with the program's functions for them.
    const galaxy::Episode &game = galaxy::episodeOf(episode);
    const auto place = [&](galaxy::Action action) {
        const auto found =
            std::ranges::find_if(game.actions, [&](const auto &function) { return function.does == action; });
        return found == game.actions.end() ? 0 : uint32_t(found->at);
    };
    namespace actions = galaxy::keen_actions;
    const galaxy::KeenStates &keen = game.keen;
    const uint32_t touch = uint32_t(game.contacts.front().at);
    const uint32_t standing = place(actions::drawStanding);
    const uint32_t inAir = place(actions::drawInAir);
    const uint32_t plain = place(galaxy::drawPlain);
    const uint32_t fly = place(actions::air);
    constexpr int kStateLine = 0x1e;
    std::vector<MadeState> states = {
        {keen.stand, 124, 125, 3, true, 4, 0, place(actions::stand), touch, standing, keen.stand},
        {keen.wait, 126, 126, 3, true, 60, 0, place(actions::stand), touch, standing, keen.stand},
        {keen.walk[0], 127, 128, 4, true, 6, 0x18, place(actions::walk), touch, place(actions::drawWalking),
         keen.walk[0]},
        {keen.jump, 129, 130, 2, false, 0, 0, fly, touch, inAir, keen.jump + kStateLine},
        {keen.jump + kStateLine, 129, 130, 2, false, 0, 0, fly, touch, inAir, keen.fall[0]},
        {keen.fall[0], 131, 132, 3, false, 50, 0, fly, touch, inAir, keen.fall[0]},
        {keen.shoot, 133, 134, 0, true, 9, 0, place(actions::shoot), touch, standing, keen.shoot + kStateLine},
        {keen.shoot + kStateLine, 133, 134, 0, true, 6, 0, 0, touch, standing, keen.stand},
        {keen.shot, 135, 135, 1, false, 6, 0x40, place(galaxy::flyShot), 0, place(galaxy::drawShot), keen.shot},
        {keen.burst, 136, 136, 0, false, 12, 0, 0, 0, plain, 0},
        {keen.die[0], 137, 137, 2, false, 100, 0, place(actions::die), 0, plain, keen.die[0]},
        {keen.die[1], 137, 137, 2, false, 100, 0, place(actions::die), 0, plain, keen.die[1]},
        {game.items.rising, 0, 0, 1, false, 20, 0, 0, 0, plain, 0},
        {game.map.stands, 0, 0, 3, false, 0x168, 0, place(galaxy::map_actions::stand), 0, plain, game.map.stands},
        {game.map.walks, 0, 0, 1, false, 4, 0x18, place(galaxy::map_actions::walk), 0, plain, game.map.walks},
        {game.scoreBox, 0, 0, 2, false, 0, 0, 0, 0, 0, 0},
        {game.demoBox, 129, 129, 2, false, 0, 0, 0, 0, 0, 0}};
    // A flag, which in episode 4 first flies to its place.
    const int flag = episode == 4 ? 0x15ee : 0x148a;
    states.push_back({flag, 138, 138, 0, false, 10, 0, 0, 0, plain, flag});
    if (episode == 4) {
        states.push_back({0x1666, 138, 138, 2, false, 6, 0, 0xe4b4, 0, plain, 0x1684});
        states.push_back({0x1684, 138, 138, 4, false, 60, 0, 0xe4df, 0, plain, flag});
    }
    const auto change = [&](Bytes &image) {
        const size_t data = episode == 4 ? 0x2ee70 : 0x30340;
        const size_t randomNumbers = episode == 4 ? 0x1ed32 : 0x1fcd2;
        for (const MadeState &state : states)
            put(image, data + size_t(state.at), stateLine(state));
        const galaxy::Words &words = game.words;
        for (const auto &[at, text] :
             {std::pair(words.newGame, "NEW"), {words.loadGame, "LOAD"}, {words.quit, "QUIT"}, {words.empty, "-"}})
            put(image, data + at, fromText(text));
        for (size_t i = 0; i < 256; ++i)
            image[randomNumbers + i] = uint8_t(i * 167);
        // The colours of the opening and the story, each as itself.
        for (const size_t colors :
             {game.screens.storyColors, game.screens.lettersColors, game.screens.whiteLettersColors})
            for (size_t i = 0; i < ega::kColors; ++i)
                image[data + colors + i] = uint8_t(i);
    };
    // A demo of the first level, in which he walks and jumps.
    const GalaxyParts parts = {.pictures = 400,
                               .tiles = 4,
                               .glyphs = 110,
                               .plainTiles = true,
                               .demo = {1, 0, 8, 0, 30, 9, 10, 0x19, 60, 9, 20, 5}};
    writeGalaxy(dir, episode, parts, levels, lists, change);
}

} // namespace reluva::keen::test
