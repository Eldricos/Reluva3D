// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5's unit tests: the files in the game's archives, each built here
// with contents of the tests' own.
//
//   reluva-tests factor5.unit.formats

#include "engines/factor5/formats/bitmap.h"
#include "engines/factor5/formats/landscape.h"
#include "engines/factor5/formats/level.h"
#include "engines/factor5/formats/materials.h"
#include "engines/factor5/formats/model.h"
#include "engines/factor5/formats/motion.h"
#include "engines/factor5/formats/picture.h"
#include "engines/factor5/formats/recording.h"
#include "engines/factor5/formats/script.h"
#include "engines/factor5/formats/song.h"
#include "engines/factor5/formats/sound.h"
#include "engines/factor5/formats/text.h"

#include "common/bytes.h"
#include "tests/support/test.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;
using namespace reluva::factor5;

namespace {

namespace stdfs = std::filesystem;

/** A file being built: numbers little-endian unless they say otherwise. */
struct Builder {
    std::vector<uint8_t> data;

    size_t size() const { return data.size(); }
    void u8(unsigned v) { data.push_back(uint8_t(v)); }
    void u16(unsigned v) {
        u8(v & 0xff);
        u8(v >> 8 & 0xff);
    }
    void u32(size_t v) {
        u16(unsigned(v & 0xffff));
        u16(unsigned(v >> 16 & 0xffff));
    }
    void be16(unsigned v) {
        u8(v >> 8 & 0xff);
        u8(v & 0xff);
    }
    void be32(size_t v) {
        be16(unsigned(v >> 16 & 0xffff));
        be16(unsigned(v & 0xffff));
    }
    void f32(float v) { u32(std::bit_cast<uint32_t>(v)); }
    void floats(std::initializer_list<float> values) {
        for (const float v : values)
            f32(v);
    }
    void zeros(size_t count) { data.resize(data.size() + count); }
    void bytes(std::initializer_list<unsigned> values) {
        for (const unsigned v : values)
            u8(v);
    }
    /** Text in a field of `size` bytes, or its own length. */
    void text(const std::string &s, size_t size = 0) {
        data.insert(data.end(), s.begin(), s.end());
        if (size > s.size())
            zeros(size - s.size());
    }
    void put32(size_t at, size_t v) { writeLE32(&data[at], uint32_t(v)); }
};

bool pixelIs(const image::Image &img, int x, int y, std::initializer_list<int> rgba) {
    return std::equal(rgba.begin(), rgba.end(), img.pixel(x, y));
}

bool near(float a, float b) {
    return std::fabs(a - b) < 0.001f;
}

/** Two languages of two strings; each string's chain its own, or a language's one. */
std::vector<uint8_t> makeText(bool own) {
    const std::vector<std::vector<std::string>> languages = {{"\\ONE\\First", "\\TWO\\Second."}, {"Erste", "Zweite"}};
    Builder b;
    b.u16(2);
    b.u16(2);
    b.zeros(12);
    for (size_t l = 0; l < languages.size(); ++l) {
        const size_t start = b.size();
        b.put32(4 + l * 4, start);
        b.zeros(4);
        uint8_t key = kTextKey;
        for (size_t s = 0; s < 2; ++s) {
            writeLE16(&b.data[start + s * 2], uint16_t(b.size() - start));
            std::string text = languages[l][s];
            text.push_back('\0');
            if (text.size() % 2)
                text.push_back('*');
            if (own)
                key = kTextKey;
            for (const char c : text)
                b.u8(key = uint8_t(uint8_t(c) ^ key));
        }
    }
    b.put32(12, b.size());
    return b.data;
}

void testText(const stdfs::path &) {
    for (const bool own : {false, true}) {
        std::vector<uint8_t> data = makeText(own);
        TextTable table;
        CHECK(!parseText(data, table));
        CHECK(table.languages.size() == 2);
        CHECK(table.languages[0][0].tag == "ONE" && table.languages[0][0].text == "First");
        CHECK(table.languages[0][1].tag == "TWO" && table.languages[0][1].text == "Second.");
        CHECK(table.languages[1][0].tag.empty() && table.languages[1][1].text == "Zweite");
        data.resize(data.size() - 4);
        CHECK(parseText(data, table));
    }
    TextTable table;
    CHECK(parseText({}, table));
}

void testPicture(const stdfs::path &) {
    // 3 by 2 in 16 colours: two pixels to a byte across the end of a row.
    Builder b;
    b.bytes({0, 0, 0, 0});
    b.u16(3);
    b.u16(2);
    b.u32(0);
    for (unsigned i = 0; i < 16; ++i)
        b.bytes({i, i * 2, i * 3});
    b.bytes({0x12, 0x3f, 0x45});
    image::Image img;
    PixelLayout layout;
    CHECK(!parsePicture(b.data, img, layout));
    CHECK(img.w == 3 && img.h == 2);
    CHECK(pixelIs(img, 0, 0, {1, 2, 3, 255}));
    CHECK(pixelIs(img, 0, 1, {15, 30, 45, 255}));
    CHECK(pixelIs(img, 2, 1, {5, 10, 15, 255}));
    b.u8(0);
    CHECK(parsePicture(b.data, img, layout));

    // True colour with its alpha, and 16 bits a pixel.
    Builder color;
    color.bytes({3, kPixelAlpha, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 10, 20, 30, 40});
    CHECK(!parsePicture(color.data, img, layout));
    CHECK(pixelIs(img, 0, 0, {10, 20, 30, 40}));
    Builder sixteen;
    sixteen.bytes({2, kPixelAlpha, 0, 0, 2, 0, 1, 0, 0, 0, 0, 0});
    sixteen.u16(31u << 11);
    sixteen.u16(63u << 5);
    CHECK(!parsePicture(sixteen.data, img, layout));
    CHECK(pixelIs(img, 0, 0, {255, 0, 0, 255}));
    CHECK(pixelIs(img, 1, 0, {0, 255, 0, 255}));
}

/** A sprite's record and what it points to, places from its own start. */
Builder makeSprite(unsigned code, unsigned flags, uint32_t key, const std::vector<uint8_t> &pixels,
                   const std::vector<uint8_t> &palette, const std::string &name) {
    Builder b;
    b.u32(kPictureRecordSize + palette.size());
    b.zeros(28);
    b.u32(palette.empty() ? 0 : kPictureRecordSize);
    b.u32(kPictureRecordSize + palette.size() + pixels.size());
    b.u16(2);
    b.u16(1);
    b.bytes({1, 1, code, flags});
    b.u32(key);
    b.data.insert(b.data.end(), palette.begin(), palette.end());
    b.data.insert(b.data.end(), pixels.begin(), pixels.end());
    b.text(name);
    b.u8(0);
    return b;
}

void testSprites(const stdfs::path &) {
    Builder file;
    const auto add = [&file](const Builder &sprite) {
        while (file.size() % 4)
            file.u8(0);
        file.u32(sprite.size());
        file.data.insert(file.data.end(), sprite.data.begin(), sprite.data.end());
    };
    std::vector<uint8_t> palette(48);
    palette[3] = 200;
    palette[6] = 100;
    add(makeSprite(0, kPixelKey, 0xff0000c8, {0x12}, palette, "keyed"));
    add(makeSprite(4, kPixelAlpha, 0, {0x5f, 0xf0}, {}, "two planes"));
    add(makeSprite(2, kPixelAlphaPlane4, 0, {0, 0, 0xff, 0xff, 0x3c}, {}, "nibbles"));
    add(makeSprite(2, kPixelAlphaPlane8, 0, {0, 0, 0xff, 0xff, 7, 9}, {}, "bytes"));
    std::vector<NamedPicture> sprites;
    CHECK(!parseSprites(file.data, sprites));
    CHECK(sprites.size() == 4);
    CHECK(sprites[0].name == "keyed");
    CHECK(pixelIs(sprites[0].image, 0, 0, {200, 0, 0, 0}));
    CHECK(pixelIs(sprites[0].image, 1, 0, {100, 0, 0, 255}));
    CHECK(pixelIs(sprites[1].image, 0, 0, {85, 85, 85, 255}));
    CHECK(pixelIs(sprites[1].image, 1, 0, {255, 255, 255, 0}));
    CHECK(pixelIs(sprites[2].image, 0, 0, {0, 0, 0, 51}));
    CHECK(pixelIs(sprites[2].image, 1, 0, {255, 255, 255, 204}));
    CHECK(pixelIs(sprites[3].image, 1, 0, {255, 255, 255, 9}));
    file.data.resize(file.size() - 20);
    CHECK(parseSprites(file.data, sprites));
    CHECK(parseSprites({}, sprites));
}

void testMaterials(const stdfs::path &) {
    Builder b;
    b.u32(2);
    b.u32(8 + 2 * kMaterialSize);
    for (const unsigned kind : {1u, 2u}) {
        b.u16(kind);
        b.u16(0);
        b.zeros(12);
        b.u32(10);
        b.text(kind == 1 ? "hull" : "plain", 16);
    }
    b.u32(1);
    const size_t record = b.size();
    b.u32(record + kPictureRecordSize);
    b.zeros(32);
    b.u32(record + kPictureRecordSize + 2);
    b.u16(2);
    b.u16(1);
    b.bytes({1, 1, 5, 3});
    b.u32(0);
    b.bytes({7, 8});
    b.text("grey");
    b.u8(0);
    MaterialSet set;
    CHECK(!parseMaterials(b.data, set));
    CHECK(set.materials.size() == 2);
    CHECK(set.materials[0].name == "hull" && set.materials[0].texture == 0);
    CHECK(set.materials[1].name == "plain" && set.materials[1].texture == -1);
    CHECK(set.textures.size() == 1 && set.textures[0].name == "grey");
    CHECK(pixelIs(set.textures[0].image, 1, 0, {8, 8, 8, 255}));
    b.data[10] = 1; // a texture that isn't there
    CHECK(parseMaterials(b.data, set));
}

/** A model of two nodes, the second turned a quarter about the up axis, with one mesh of two faces. */
Builder makeModel() {
    Builder b;
    b.u32(1);
    b.u32(0);
    const size_t header = b.size();
    b.text("made", 16);
    b.zeros(kModelHeaderSize - 16);
    const auto here = [&b, header](size_t field) { b.put32(header + field, b.size()); };

    here(20);
    b.u16(2);
    b.u16(1);
    const size_t nodeList = b.size();
    b.zeros(16);
    here(24);
    b.u16(2);
    b.u16(1);
    const size_t meshList = b.size() + 4;
    b.zeros(12);
    here(40);
    b.text("turret", 9);
    b.u8(1);
    b.zeros(2);
    here(44);
    const size_t meshName = b.size();
    b.u32(0);
    b.text("gun", 8);
    b.u32(0);
    here(48);
    b.text("zf", 7);
    b.u8(2);
    for (const float x : {1.0f, 2.0f})
        b.floats({x, 0, 0, 0, 0, 1, 0, 1, 0});
    b.zeros(4);

    size_t first = 0;
    for (size_t i = 0; i < 2; ++i) {
        const size_t node = b.size();
        first = i == 0 ? node : first;
        b.put32(nodeList + i * 8, 0x80 + i);
        b.put32(nodeList + i * 8 + 4, node);
        b.zeros(8);
        b.u32(i == 0 ? 0 : first);
        b.zeros(68);
        b.floats({0, 0, i == 0 ? 0.0f : 1.0f});
        b.floats({2, 2, 2});
        if (i == 0)
            b.floats({0, 0, 0, 0}); // no turn at all
        else
            b.floats({0.70710678f, 0, 0.70710678f, 0});
        b.floats({10, 0, 0});
    }

    const size_t mesh = b.size();
    b.put32(meshList, mesh);
    b.put32(meshName, mesh);
    b.zeros(20);
    b.u32(4);
    b.u32(1);
    b.u32(0);
    b.zeros(12);
    b.zeros(kModelMeshSize - 44);
    b.put32(mesh + 36, b.size());
    for (unsigned i = 0; i < 4; ++i) {
        b.u16(i * 256);
        b.u16(0);
        b.u16(0);
        b.u16(0);
    }
    b.put32(mesh + 40, b.size());
    b.zeros(8);
    b.put32(mesh + 32, b.size());
    b.zeros(8);
    b.u32(b.size() + 8);
    b.u32(2);
    // A flat triangle in one colour, with a normal and no texture.
    b.u32(0x40);
    b.bytes({0x47, 0x61, 12, 7});
    b.u16(0);
    b.u16(3);
    for (const unsigned v : {0u, 1u, 2u, 0u})
        b.u16(v);
    b.u32(0);
    b.bytes({9, 8, 7, 255});
    // A textured quad with a colour at each corner.
    b.u32(0x1c);
    b.bytes({0x49, 0x51, 12, 13});
    b.u16(0);
    b.u16(1);
    for (const unsigned v : {3u, 2u, 1u, 0u})
        b.u16(v);
    for (unsigned c = 1; c <= 4; ++c)
        b.bytes({c, c, c, 255});
    for (const int uv : {0, 4096, -4096, 8192}) {
        b.u16(unsigned(uv) & 0xffff);
        b.u16(0);
    }
    return b;
}

void testModel(const stdfs::path &) {
    const Builder b = makeModel();
    std::vector<Model> models;
    CHECK(!parseModels(b.data, models));
    CHECK(models.size() == 1);
    const Model &model = models[0];
    CHECK(model.name == "made" && model.nodes.size() == 2);
    CHECK(model.nodes[0].meshes.empty() && model.nodes[0].parent == -1);
    CHECK(model.nodes[1].name == "turret" && model.nodes[1].parent == 0);
    CHECK(model.points.size() == 2 && model.points[1].name == "zf");
    CHECK(near(model.points[1].position[0], 2) && near(model.points[1].up[1], 1));
    CHECK(model.nodes[1].meshes.size() == 1);
    const Model::Mesh &mesh = model.nodes[1].meshes[0];
    CHECK(mesh.name == "gun" && mesh.vertices.size() == 4 && mesh.normals.size() == 1);
    CHECK(mesh.faces.size() == 2);
    const Model::Face &flat = mesh.faces[0];
    CHECK(flat.corners == 3 && flat.hasNormals && !flat.textured && flat.material == 3);
    CHECK(flat.vertices[2] == 2 && flat.colors[2][0] == 9);
    const Model::Face &quad = mesh.faces[1];
    CHECK(quad.corners == 4 && !quad.hasNormals && quad.textured && quad.material == 1);
    CHECK(quad.vertices[0] == 3 && quad.colors[3][1] == 4 && quad.uv[2][0] == -4096);

    // A point one along the turret: doubled and turned about the turret's
    // pivot, then moved; and doubled again by the node it hangs from.
    const Vector at = placeInModel(model, 1, {1, 0, 0});
    CHECK(near(at[0], 26) && near(at[1], 0) && near(at[2], -2));

    // Cut anywhere, it's an error and never read past.
    for (size_t size = 0; size < b.size(); size += 4)
        CHECK(parseModels(std::span(b.data).first(size), models));
    Builder empty;
    empty.zeros(8);
    CHECK(!parseModels(empty.data, models));
    CHECK(models.empty());
}

void testLandscape(const stdfs::path &) {
    Builder b;
    b.zeros(12);
    b.floats({0.5f, 0.05f, 0.5f});
    b.u16(2);
    b.u16(1);
    b.zeros(8);
    b.u16(2);
    b.u16(1);
    b.u16(1);
    b.u16(0);
    b.put32(32, b.size());
    b.u32(1);
    b.zeros(8);
    b.floats({200, 100, 50, 0, 0, 1, 0, 0});
    b.put32(28, b.size());
    for (unsigned t = 0; t < 2; ++t) {
        b.u16(t);
        b.bytes({0, t, uint8_t(-1)});
        for (unsigned i = 0; i < 25; ++i)
            b.u8(t * 50 + i);
    }
    Landscape land;
    CHECK(!parseLandscape(b.data, land));
    CHECK(land.w == 2 && land.h == 1 && land.tiles.size() == 2 && land.textures == 1);
    CHECK(land.tiles[1].high == -1);
    CHECK(land.lights.size() == 1 && near(land.lights[0].color[1], 100) && near(land.lights[0].place[1], 1));
    CHECK(land.heightAt(0, 0) == 50);
    CHECK(land.heightAt(3, 4) == 73);
    CHECK(land.heightAt(4, 0) == 0); // the edge is the next tile's
    CHECK(land.heightAt(8, 4) == 24);
    b.data[kLandscapeHeader] = 2; // a tile that isn't there
    CHECK(parseLandscape(b.data, land));

    Builder list;
    list.u32(4);
    list.u32(9);
    std::vector<uint32_t> textures;
    CHECK(parseTextureList(list.data, textures));
    list.u32(0xffff);
    CHECK(!parseTextureList(list.data, textures));
    CHECK(textures == std::vector<uint32_t>({4, 9}));

    Builder pictures;
    pictures.zeros(kLandscapeTextureSize);
    pictures.data[0] = 0x10;
    pictures.data[2048 + 3] = 77;
    std::vector<image::Image> images;
    CHECK(!parseLandscapeTextures(pictures.data, images));
    CHECK(images.size() == 1 && images[0].w == 64 && images[0].h == 64);
    CHECK(pixelIs(images[0], 0, 0, {77, 0, 0, 255}));
    pictures.u8(0);
    CHECK(parseLandscapeTextures(pictures.data, images));
}

/** A .BM picture 3 by 2 from its packed pixels. */
std::vector<uint8_t> makeBitmap(uint32_t depth, std::initializer_list<unsigned> packed) {
    Builder b;
    b.text("BM  ");
    b.zeros(kBitmapPixels - 4);
    b.put32(kBitmapDepth, depth);
    b.put32(kBitmapWidth, 3);
    b.put32(kBitmapWidth + 4, 2);
    b.put32(kBitmapWidth + 8, packed.size());
    b.bytes(packed);
    for (unsigned i = 0; i < 256; ++i)
        b.bytes({i, 255 - i, 0, 255});
    return b.data;
}

void testBitmap(const stdfs::path &) {
    // Four of colour 5, over the end of the first row, then two as they are.
    image::Image img;
    CHECK(!parseBitmap(makeBitmap(8, {3 << 1 | 1, 5, 1 << 1, 6, 7}), img));
    CHECK(img.w == 3 && img.h == 2);
    CHECK(pixelIs(img, 0, 1, {5, 250, 0, 255}));
    CHECK(pixelIs(img, 2, 1, {7, 248, 0, 255}));
    CHECK(!parseBitmap(makeBitmap(32, {5 << 1 | 1, 1, 2, 3, 4}), img));
    CHECK(pixelIs(img, 2, 1, {3, 2, 1, 4}));
    CHECK(parseBitmap(makeBitmap(8, {6 << 1 | 1, 5}), img));           // more than the picture
    CHECK(parseBitmap(makeBitmap(8, {4 << 1 | 1, 5}), img));           // less
    CHECK(parseBitmap(makeBitmap(8, {5 << 1 | 1, 5, 0}), img));        // something left over
    CHECK(parseBitmap(makeBitmap(24, {5 << 1 | 1, 1, 2, 3, 4}), img)); // not a depth it has
}

void testSounds(const stdfs::path &) {
    Builder b;
    b.text("SAUD");
    b.be32(28);
    b.text("SD6M");
    b.be32(6);
    b.u16(0x8000);
    b.u16(0xffff);
    b.u16(0);
    b.text("SHDR");
    b.be32(4);
    b.u16(22050);
    b.u16(0);
    b.data.resize(8 + 28);
    b.data[7] = 26;
    b.data.resize(8 + 26);
    audio::Sound sound;
    CHECK(!parseFrontEndSound(b.data, sound));
    CHECK(sound.rate == 22050 && sound.channels == 1);
    CHECK(sound.samples == std::vector<int16_t>({0, 32767, -32768}));
    b.data.pop_back();
    CHECK(parseFrontEndSound(b.data, sound));

    Builder list;
    for (const unsigned id : {4u, 9u}) {
        list.u32(id);
        list.u32(id == 4 ? 0 : 4);
        list.u16(8000);
        list.bytes({0, 60});
        list.u32(2);
        list.u32(id == 4 ? 0 : 1);
        list.u32(id == 4 ? 0 : 1);
    }
    std::vector<Sample> samples;
    CHECK(parseSampleList(list.data, samples));
    list.u32(0xffffffff);
    CHECK(!parseSampleList(list.data, samples));
    CHECK(samples.size() == 2 && samples[1].id == 9 && samples[1].key == 60);
    Builder pcm;
    for (const unsigned v : {1u, 2u, 3u, 0xffffu})
        pcm.u16(v);
    CHECK(!readSample(samples[1], pcm.data, sound));
    CHECK(sound.samples == std::vector<int16_t>({3, -1}));
    CHECK(sound.loopStart == 1 && sound.loopEnd == 2);
    CHECK(!readSample(samples[0], pcm.data, sound));
    CHECK(sound.loopEnd == 0);
    pcm.data.pop_back();
    CHECK(readSample(samples[1], pcm.data, sound));

    // Two silent frames, then one of sound, its fields from each word's
    // lowest bit up; the second clip isn't there.
    Builder speech;
    speech.be32(2);
    speech.be32(12);
    speech.be32(0x01000000 | 68);
    speech.text("MORT");
    speech.be16(3);
    speech.be16(8000);
    speech.be32(14);
    speech.be32(1 | 1u << 1); // silence, two frames; sound, one frame, and its first ratios
    speech.zeros(40);
    std::vector<SpeechClip> clips;
    CHECK(!parseSpeech(speech.data, clips));
    CHECK(clips.size() == 2);
    CHECK(clips[0].frames == 3 && clips[0].rate == 8000 && clips[0].size == 56 && !clips[0].flagged);
    CHECK(clips[1].size == 0 && clips[1].flagged);
    CHECK(!readSpeech(clips[0], speech.data, sound));
    CHECK(sound.rate == 8000 && sound.channels == 1 && sound.frames() == 480);
    CHECK(sound.samples[319] == 0 && sound.samples[320] != 0);
    CHECK(!readSpeech(clips[1], speech.data, sound) && sound.frames() == 0);
    clips[0].frames = 5; // more than there's data for
    CHECK(readSpeech(clips[0], speech.data, sound));
    speech.data[12] = 'm';
    CHECK(parseSpeech(speech.data, clips));
}

void testSong(const stdfs::path &) {
    Builder b;
    b.zeros(16);
    b.u32(120);
    b.u32(0);
    b.put32(0, b.size());
    const size_t tracks = b.size();
    b.zeros(kSongTracks * 4);
    b.put32(8, b.size());
    const size_t channels = b.size();
    b.zeros(kSongTracks);
    b.data[channels + 2] = 7;
    b.put32(tracks + 8, b.size());
    b.u32(0);
    b.bytes({33, 100, 0, 0});
    b.u16(0);
    b.u16(0);
    b.u32(960);
    b.bytes({0xff, 0, 0, 0});
    b.u16(0xfffe); // back to the start
    b.u16(0);
    const size_t pattern = b.size();
    b.u32(8);
    b.zeros(8);
    b.u32(48);
    b.u16(24);
    b.bytes({60, 90});
    b.u32(50);
    b.u16(0);
    b.bytes({0x80 | 64, 0x80 | 7});
    b.u32(60);
    b.u16(0);
    b.bytes({0x90, 1});
    b.u32(60);
    b.u16(0);
    b.bytes({0xff, 0xff});
    b.put32(4, b.size());
    b.u32(pattern);
    b.put32(12, b.size());
    b.u32(480);
    b.u32(140);
    b.u32(0xffffffff);
    Song song;
    CHECK(!parseSong(b.data, song));
    CHECK(song.tracks.size() == 1);
    const Song::Track &track = song.tracks[0];
    CHECK(track.number == 2 && track.channel == 7 && track.loops && track.end == 960);
    CHECK(track.regions.size() == 1 && track.regions[0].program == 33 && track.regions[0].volume == 100);
    CHECK(song.patterns.size() == 1 && song.patterns[0].size() == 3);
    const auto &events = song.patterns[0];
    CHECK(events[0].kind == Song::Event::Kind::kNote && events[0].number == 60 && events[0].length == 24);
    CHECK(events[1].kind == Song::Event::Kind::kControl && events[1].number == 7 && events[1].value == 64);
    CHECK(events[2].kind == Song::Event::Kind::kOther);
    CHECK(song.tempos.size() == 2 && song.tempos[0].beats == 120 && song.tempos[1].beats == 140);
    for (size_t size = 0; size < b.size(); size += 4)
        CHECK(parseSong(std::span(b.data).first(size), song));
}

void testRecording(const stdfs::path &) {
    Builder b;
    b.be32(std::bit_cast<uint32_t>(0.05f));
    b.be16(0x8000);
    b.bytes({0xfe, 80});
    std::vector<RecordedFrame> frames;
    CHECK(!parseRecording(b.data, frames));
    CHECK(frames.size() == 1 && near(frames[0].seconds, 0.05f));
    CHECK(frames[0].buttons == 0x8000 && frames[0].stickX == -2 && frames[0].stickY == 80);
    b.u8(0);
    CHECK(parseRecording(b.data, frames));
}

/** The start every record of a level has. */
void levelRecord(Builder &b, uint32_t kind, size_t index, size_t size, size_t name, std::initializer_list<float> at) {
    b.u32(kind);
    b.u32(index);
    b.u32(size);
    b.u32(name);
    b.floats(at);
}

// An object with a name and a path of three points; the other lists empty.
void testLevel(const stdfs::path &) {
    Builder b;
    b.zeros(kLevelHeader);
    b.put32(0, 1);
    b.put32(4, b.size());
    b.u32(4);
    levelRecord(b, 0x01000002, 0, 64, 56, {1, 2, 3});
    b.floats({0, 90, 0});
    b.floats({2, 2, 2});
    b.zeros(4);
    b.text("tower", 8);
    b.put32(20, b.size());
    b.put32(24, 1);
    b.put32(28, b.size());
    b.u32(4);
    levelRecord(b, 0x30008, 0, 80, 0, {10, 0, 10});
    b.u32(3);
    b.u32(40);
    b.f32(25);
    b.floats({0, 0, 0, 5, 0, 0, 5, 0, 20});
    b.f32(0.5f);
    b.put32(52, b.size());
    b.put32(60, b.size());
    b.put32(64, kLevelNameTable);
    b.put32(68, b.size());
    b.zeros(kLevelNameTable);

    Level level;
    CHECK(!parseLevel(b.data, level));
    const auto &objects = level.of(Level::List::kObjects);
    CHECK(objects.size() == 1 && objects[0].kind == 0x01000002 && objects[0].name == "tower");
    CHECK(near(objects[0].position[2], 3) && near(objects[0].rotation[1], 90) && near(objects[0].scale[0], 2));
    CHECK(level.of(Level::List::kPlaces).empty() && level.of(Level::List::kPaths).size() == 1);
    CHECK(level.paths.size() == 1 && level.paths[0].points.size() == 3 && near(level.paths[0].length, 25));
    CHECK(near(level.paths[0].points[2][2], 20) && level.paths[0].knots == std::vector<float>{0.5f});
    for (size_t size = 0; size < b.size(); size += 4)
        CHECK(parseLevel(std::span(b.data).first(size), level));
    b.put32(kLevelHeader + 4, 0x30002); // a path's kind among the objects
    CHECK(parseLevel(b.data, level));
}

// Two parts: one still, one turning over two keys.
void testMotion(const stdfs::path &) {
    Builder b;
    b.u32(1);
    b.u32(12);
    b.u32(0);
    b.u32(kMotionHeader);
    b.zeros(10);
    b.u16(2);
    const size_t values = kMotionHeader + 2 * kMotionPartSize;
    const size_t turns = values + 4 + 6;
    const size_t positions = turns + 16;
    for (const unsigned keys : {0u, 2u}) {
        b.u32(keys);
        b.u32(keys ? 4 : 0);
        b.u32(values);
        b.u32(0);
        b.u32(values + 4);
        b.u32(turns);
        b.u32(positions);
    }
    for (const unsigned v : {0u, 4096u, 4096u, 4096u, 8192u, 0u, 0u, 0u, 4096u, 4096u, 0u, 0u, 0u, 256u, 0xff80u, 0u})
        b.u16(v);
    Motion motion;
    CHECK(!parseMotion(b.data, motion));
    CHECK(motion.parts.size() == 2 && motion.parts[0].times.empty() && motion.parts[0].turns.size() == 1);
    const Motion::Part &part = motion.parts[1];
    CHECK(part.times == std::vector<float>({0, 1}) && part.turns.size() == 2 && part.positions.size() == 1);
    CHECK(near(part.turns[0][3], 1) && near(part.turns[1][0], 1) && near(part.scale[2], 2));
    CHECK(near(part.positions[0][0], 1) && near(part.positions[0][1], -0.5f));
    for (size_t size = 0; size < b.size(); size += 2)
        CHECK(parseMotion(std::span(b.data).first(size), motion));
}

void testScript(const stdfs::path &) {
    Builder b;
    b.u32(8);
    b.u32(0);
    b.u32(32);
    b.zeros(4);
    b.text("mission", 16);
    b.u32(kMissionScriptMagic);
    b.u32(48);
    b.u32(48 + 4);
    b.zeros(36);
    b.bytes({1, 2, 3, 4}); // the program
    b.u32(8);
    b.u32(0xffffffff);
    b.u32(2);
    b.text("start", 8);
    b.put32(12, b.size() - 32);
    MissionScript script;
    CHECK(!parseMissionScript(b.data, script));
    CHECK(script.name == "mission" && script.program == std::vector<uint8_t>({1, 2, 3, 4}));
    CHECK(script.symbols.size() == 1 && script.symbols[0].name == "start" && script.symbols[0].offset == 2);
    for (size_t size = 0; size < b.size(); size += 4)
        CHECK(parseMissionScript(std::span(b.data).first(size), script));
    b.put32(84, 200); // a symbol past the end
    CHECK(parseMissionScript(b.data, script));
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.formats", {
                                                                    {"text", testText},
                                                                    {"pictures", testPicture},
                                                                    {"sprites", testSprites},
                                                                    {"materials", testMaterials},
                                                                    {"models", testModel},
                                                                    {"landscape", testLandscape},
                                                                    {"the front end's bitmaps", testBitmap},
                                                                    {"sounds", testSounds},
                                                                    {"songs", testSong},
                                                                    {"recorded flights", testRecording},
                                                                    {"levels' objects", testLevel},
                                                                    {"motions", testMotion},
                                                                    {"mission scripts", testScript},
                                                                });
