// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Zero command that opens every picture, model and map.

#include "devtools/tool.h"

#include "common/fs.h"
#include "engines/zero/formats/animations.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/formats/config.h"
#include "engines/zero/formats/foliage.h"
#include "engines/zero/formats/sky.h"
#include "engines/zero/formats/terrain.h"
#include "engines/zero/formats/texts.h"
#include "engines/zero/formats/textures.h"
#include "engines/zero/formats/water.h"
#include "engines/zero/formats/worlds.h"
#include "engines/zero/render/map_scene.h"
#include "engines/zero/swbf/files.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

class Opener {
public:
    explicit Opener(const Catalog &catalog) : _catalog(catalog) {}

    // Reads everything of a kind the catalog lists, and counts it.
    void open(uint32_t kind, const std::function<Error(const CatalogEntry &, const UcfbChunk &)> &read) {
        size_t count = 0;
        size_t bad = 0;
        LoadedChunk loaded;
        for (const CatalogEntry &entry : _catalog.entries()) {
            if (entry.tag != kind)
                continue;
            ++count;
            Error err = _catalog.load(entry, loaded);
            if (!err)
                err = read(entry, loaded.chunk());
            if (err) {
                ++bad;
                std::printf("%s: %s\n", _catalog.files()[entry.file].c_str(), err.message.c_str());
            }
        }
        _bad += bad;
        std::printf("%s %zu opened", tagText(kind).c_str(), count - bad);
        if (bad)
            std::printf(", %zu couldn't be", bad);
        std::printf("\n");
    }

    // Notes something named that no file has.
    void want(uint32_t kind, const std::string &name, size_t file) {
        if (!name.empty() && !_catalog.find(kind, name, file))
            _missing.insert(tagText(kind) + " " + name);
    }

    size_t bad() const { return _bad; }
    const std::set<std::string> &missing() const { return _missing; }

private:
    const Catalog &_catalog;
    size_t _bad = 0;
    std::set<std::string> _missing;
};

Error decodeAll(const Texture &texture, size_t &pictures) {
    Surface out;
    for (const TextureImage &image : texture.images)
        for (size_t face = 0; face < image.faces.size(); ++face)
            for (size_t level = 0; level < image.faces[face].size(); ++level)
                for (int slice = 0; slice < std::max(1, image.depth >> level); ++slice, ++pictures)
                    if (Error err = decodeTexture(image, face, level, slice, out))
                        return Error::fail(texture.name + ": " + err.message);
    return Error::success();
}

int cmdOpen(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero open <game folder>\n");
        return 2;
    }
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    if (Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder + " in " + argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    for (const std::string &problem : catalog.problems())
        std::printf("%s\n", problem.c_str());

    Opener opener(catalog);
    size_t pictures = 0;
    opener.open(tag("tex_"), [&](const CatalogEntry &, const UcfbChunk &chunk) {
        Texture texture;
        Error err = readTexture(chunk, texture);
        return err ? err : decodeAll(texture, pictures);
    });
    size_t characters = 0;
    opener.open(tag("font"), [&](const CatalogEntry &, const UcfbChunk &chunk) {
        Font font;
        Error err = readFont(chunk, font);
        characters += font.glyphs.size();
        for (const Texture &page : font.pages)
            if (!err)
                err = decodeAll(page, pictures);
        return err;
    });
    size_t texts = 0;
    opener.open(tag("Locl"), [&](const CatalogEntry &, const UcfbChunk &chunk) {
        Localization read;
        Error err = readLocalization(chunk, read);
        texts += read.texts.size();
        return err;
    });
    size_t bones = 0;
    opener.open(tag("skel"), [&](const CatalogEntry &, const UcfbChunk &chunk) {
        Skeleton skeleton;
        Error err = readSkeleton(chunk, skeleton);
        bones += skeleton.bones.size();
        return err;
    });
    size_t triangles = 0;
    opener.open(tag("modl"), [&](const CatalogEntry &entry, const UcfbChunk &chunk) {
        Model model;
        Error err = readModel(chunk, model);
        for (const ModelSegment &segment : model.segments) {
            triangles += segment.indices.size() / 3;
            for (const std::string &texture : segment.textures)
                opener.want(tag("tex_"), texture, entry.file);
        }
        return err;
    });
    size_t animations = 0;
    opener.open(tag("zaa_"), [&](const CatalogEntry &, const UcfbChunk &chunk) {
        AnimationSet set;
        Error err = readAnimations(chunk, set);
        animations += set.animations.size();
        return err;
    });
    opener.open(tag("bnd_"), [](const CatalogEntry &, const UcfbChunk &chunk) {
        ConfigItem settings;
        return readConfig(chunk, settings);
    });
    opener.open(tag("sky_"), [&](const CatalogEntry &entry, const UcfbChunk &chunk) {
        ConfigItem settings;
        Error err = readConfig(chunk, settings);
        const Sky sky = readSky(settings);
        for (const SkyDome &dome : sky.domes)
            opener.want(tag("modl"), dome.geometry, entry.file);
        for (const std::string &texture : {sky.farTexture, sky.farDetail})
            opener.want(tag("tex_"), texture, entry.file);
        return err;
    });
    std::map<size_t, std::vector<FoliageLayer>> growing; // by file
    opener.open(tag("prp_"), [&](const CatalogEntry &entry, const UcfbChunk &chunk) {
        ConfigItem settings;
        Error err = readConfig(chunk, settings);
        growing[entry.file] = readFoliageLayers(settings);
        return err;
    });
    std::map<size_t, WaterLook> waters; // by file
    opener.open(tag("fx__"), [&](const CatalogEntry &entry, const UcfbChunk &chunk) {
        ConfigItem settings;
        Error err = readConfig(chunk, settings);
        waters[entry.file] = readWaterLook(settings);
        return err;
    });
    size_t plants = 0;
    size_t coarse = 0;
    opener.open(tag("tern"), [&](const CatalogEntry &entry, const UcfbChunk &chunk) {
        Terrain terrain;
        Error err = readTerrain(chunk, terrain);
        for (const std::string &texture : terrain.textures)
            opener.want(tag("tex_"), texture, entry.file);
        if (!terrain.water.empty())
            opener.want(tag("tex_"), waters[entry.file].texture, entry.file);
        opener.want(tag("tex_"), terrain.detail, entry.file);
        coarse += terrain.far.indices.size() / 3;
        plants += placePlants(terrain.foliage, growing[entry.file]).size();
        return err;
    });
    size_t objects = 0;
    size_t shown = 0;
    opener.open(tag("wrld"), [&](const CatalogEntry &entry, const UcfbChunk &chunk) {
        World world;
        if (Error err = readWorld(chunk, world))
            return err;
        for (const WorldObject &object : world.objects) {
            ++objects;
            opener.want(tag("entc"), object.type, entry.file);
            const CatalogEntry *found = catalog.find(tag("entc"), object.type, entry.file);
            LoadedChunk loaded;
            ObjectClass type;
            if (!found)
                continue;
            if (Error err = catalog.load(*found, loaded))
                return err;
            if (Error err = readClass(loaded.chunk(), type))
                return err;
            const std::string geometry = geometryOf(object, type);
            shown += !geometry.empty();
            opener.want(tag("modl"), geometry, entry.file);
        }
        return Error::success();
    });
    for (const std::string &name : opener.missing())
        std::printf("missing: %s\n", name.c_str());
    std::printf("%zu pictures, %zu characters, %zu texts, %zu bones, %zu triangles, %zu animations\n", pictures,
                characters, texts, bones, triangles, animations);
    std::printf("%zu plants placed, and %zu triangles of coarse ground\n", plants, coarse);
    std::printf("%zu things placed, %zu with a model; %zu couldn't be opened, %zu missing\n", objects, shown,
                opener.bad(), opener.missing().size());
    return opener.bad() || !catalog.problems().empty() ? 1 : 0;
}

const Commands kCommands("zero",
                         {
                             {"open", "<game folder>",
                              "open every texture, font, text, model, animation, sky and map, and list what they "
                              "name that isn't there",
                              cmdOpen},
                         });

} // namespace
