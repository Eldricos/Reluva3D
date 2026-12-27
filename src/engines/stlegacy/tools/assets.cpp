// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for the game's binary and
// graphic data: the sprite tables, the maps, the models and the
// textures. Each reads every file of its kind, a line a file (-q: only
// the failures), then summary lines that name nothing of the game's;
// given a file, it shows that one.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/formats/sprite_table.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/tools/listing.h"
#include "graphics/gfx3d.h"
#include "image/dds.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::stlegacy::listing;
using reluva::Error;
namespace stl = reluva::stlegacy;
namespace text = reluva::text;

std::string extensionOf(const std::string &path) {
    const size_t dot = path.rfind('.');
    return dot == std::string::npos ? "" : text::toLower(path.substr(dot));
}

// Sprite tables

struct SpriteFile {
    std::string path;
    stl::SpriteTable table;
    bool read = false;
};

// What the program's loads of sprite tables define, by kind, and how the
// names they use were found: defined before, only later, or nowhere.
class SpriteLoads {
public:
    SpriteLoads(const stl::GameFiles &files, std::map<std::string, SpriteFile> &tables)
        : _files(files), _tables(tables) {}

    // A table and those it includes, in the program's order; false when
    // it isn't in the install.
    bool load(const std::string &name) { return visit(name); }

    // Each name used before its definition, or never defined, with the file that used it.
    void finish(const Options &opt) {
        static const char *const kKinds[] = {"sprite", "animation", "sprite node", "emitter"};
        for (const auto &[kind, name, where] : _pending) {
            const bool after = _defined[kind].count(name) > 0;
            ++(after ? later : missing);
            report(opt, where,
                   text::format("%s %s %s", kKinds[kind], name.c_str(),
                                after ? "used before it's defined" : "used, and defined nowhere"),
                   false);
        }
        _pending.clear();
    }

    std::set<std::string> reached;
    std::vector<std::string> missingTextures;
    size_t texturesFound = 0;
    size_t texturesMissing = 0;
    std::map<std::string, size_t> textureKinds; // extension -> sprites and decals using one
    size_t used = 0;                            // names used and defined before
    size_t later = 0;                           // defined only after their use
    size_t missing = 0;                         // defined nowhere loaded
    size_t again = 0;                           // names defined a second time
    size_t cycles = 0;
    size_t notFound = 0;

private:
    enum Kind { kSprite, kAnimation, kNode, kEmitter };

    void define(Kind kind, const std::string &name) {
        if (!_defined[kind].insert(text::toLower(name)).second)
            ++again;
    }

    void use(Kind kind, const std::string &name) {
        const std::string key = text::toLower(name);
        if (_defined[kind].count(key))
            ++used;
        else
            _pending.push_back({kind, key, _chain.back()});
    }

    bool texture(const std::string &name) {
        const std::optional<std::string> path = _files.findTexture(name);
        ++(path ? texturesFound : texturesMissing);
        if (!path)
            missingTextures.push_back(_chain.back() + ": texture " + name);
        if (path)
            ++textureKinds[extensionOf(*path)];
        return bool(path);
    }

    bool visit(const std::string &name) {
        const std::optional<std::string> path = _files.findByName(name);
        if (!path) {
            ++notFound;
            return false;
        }
        const auto it = _tables.find(*path);
        if (it == _tables.end() || !it->second.read)
            return false;
        for (const std::string &c : _chain)
            if (c == *path) {
                ++cycles;
                return true;
            }
        reached.insert(*path);
        _chain.push_back(*path);
        const stl::SpriteTable &t = it->second.table;
        for (const stl::SpriteItem &item : t.order) {
            switch (item.kind) {
            case stl::SpriteItem::Kind::kInclude:
                visit(t.includes[item.index]);
                break;
            case stl::SpriteItem::Kind::kSprite: {
                const stl::Sprite &s = t.sprites[item.index];
                for (const std::string &a : s.animations)
                    use(kAnimation, a);
                // The program drops a sprite whose texture it can't find (0x58cc3c).
                if (texture(s.texture))
                    define(kSprite, s.name);
                break;
            }
            case stl::SpriteItem::Kind::kAnimation:
                define(kAnimation, t.animations[item.index].name);
                break;
            case stl::SpriteItem::Kind::kNode: {
                const stl::SpriteNode &n = t.nodes[item.index];
                if (!text::equalsIgnoreCase(n.kind, "light"))
                    use(kSprite, n.sprite);
                if (!text::equalsIgnoreCase(n.animation, "const"))
                    use(kAnimation, n.animation);
                define(kNode, n.name);
                break;
            }
            case stl::SpriteItem::Kind::kEmitter: {
                const stl::SpriteBlock &e = t.emitters[item.index];
                for (const auto &[key, value] : e.settings)
                    if (text::equalsIgnoreCase(key, "sprite"))
                        use(kNode, value);
                define(kEmitter, e.name);
                break;
            }
            case stl::SpriteItem::Kind::kDecal:
                for (const auto &[key, value] : t.decals[item.index].settings) {
                    const std::string k = text::toLower(key);
                    if (k == "basetexture" || k == "firetexture1" || k == "firetexture2")
                        texture(value);
                    else if (k == "sparkanimation" || k == "fireanimation1" || k == "fireanimation2")
                        use(kAnimation, value);
                }
                break;
            }
        }
        _chain.pop_back();
        return true;
    }

    const stl::GameFiles &_files;
    std::map<std::string, SpriteFile> &_tables;
    std::set<std::string> _defined[4];
    struct Use {
        Kind kind;
        std::string name;
        std::string where;
    };
    std::vector<Use> _pending;
    std::vector<std::string> _chain;
};

void hashTable(const stl::SpriteTable &t, Hash &h) {
    for (const std::string &i : t.includes)
        h.add(i);
    for (const stl::Sprite &s : t.sprites) {
        h.add(s.name);
        h.add(s.texture);
        for (const int32_t n : {s.u, s.v, s.width, s.height, s.referenceWidth, s.referenceHeight})
            h.add(uint64_t(uint32_t(n)));
        h.add(s.material);
        h.add(s.flags);
        for (const std::string &a : s.animations)
            h.add(a);
        h.add(s.effect);
        h.add(text::format("%.9g %.9g", s.originX, s.originY));
    }
    for (const stl::SpriteAnimation &a : t.animations) {
        h.add(a.name);
        h.add(uint64_t(a.channel));
        h.add(uint64_t(uint32_t(a.keyCount)));
        h.add(text::format("%.9g %.9g", a.length, a.rate));
        h.add(a.interpolation);
        h.add(a.autoKeys);
        h.add(a.textureAddress);
        h.add(uint64_t(a.noLoop) | uint64_t(a.realTime) << 1);
        for (const stl::SpriteKey &k : a.keys) {
            h.add(text::format("%.9g", k.time));
            for (const float v : k.value)
                h.add(text::format("%.9g", v));
        }
    }
    for (const stl::SpriteNode &n : t.nodes) {
        h.add(n.name);
        h.add(n.sprite);
        h.add(n.animation);
        h.add(text::format("%.9g %.9g %.9g %.9g %.9g", n.size[0], n.size[1], n.color[0], n.color[1], n.color[2]));
        h.add(n.kind);
    }
    for (const std::vector<stl::SpriteBlock> *list : {&t.emitters, &t.decals})
        for (const stl::SpriteBlock &b : *list) {
            h.add(b.name);
            for (const auto &[k, v] : b.settings) {
                h.add(k);
                h.add(v);
            }
            h.add(uint64_t(b.ended));
        }
}

void showTable(const stl::GameFiles &files, const std::string &path, const stl::SpriteTable &t) {
    std::printf("%s: %zu sprites, %zu animations, %zu sprite nodes, %zu emitters, %zu decal materials, %zu "
                "includes\n",
                path.c_str(), t.sprites.size(), t.animations.size(), t.nodes.size(), t.emitters.size(), t.decals.size(),
                t.includes.size());
    for (const stl::SpriteItem &item : t.order) {
        switch (item.kind) {
        case stl::SpriteItem::Kind::kInclude:
            std::printf("include %s%s\n", t.includes[item.index].c_str(),
                        files.findByName(t.includes[item.index]) ? "" : " (not in the install)");
            break;
        case stl::SpriteItem::Kind::kSprite: {
            const stl::Sprite &s = t.sprites[item.index];
            const std::optional<std::string> tex = files.findTexture(s.texture);
            std::printf("%d sprite %s: %s (%s) %d %d %d %d of %d x %d, material %s", s.line, s.name.c_str(),
                        s.texture.c_str(), tex ? tex->c_str() : "not found", s.u, s.v, s.width, s.height,
                        s.referenceWidth, s.referenceHeight, s.material.c_str());
            for (const std::string &a : s.animations)
                std::printf(", animation %s", a.c_str());
            if (s.flags)
                std::printf(", options %#x", s.flags);
            std::printf("\n");
            break;
        }
        case stl::SpriteItem::Kind::kAnimation: {
            const stl::SpriteAnimation &a = t.animations[item.index];
            std::printf("%d animation %s: %s, %d keys over %g s, %s%s%s, %zu keys read\n", a.line, a.name.c_str(),
                        stl::spriteChannelName(a.channel), a.keyCount, a.length, a.interpolation.c_str(),
                        a.autoKeys.empty() ? "" : ", made ", a.autoKeys.c_str(), a.keys.size());
            break;
        }
        case stl::SpriteItem::Kind::kNode: {
            const stl::SpriteNode &n = t.nodes[item.index];
            std::printf("%d sprite node %s: %s, %s, (%g,%g) (%g,%g,%g) %s\n", n.line, n.name.c_str(), n.sprite.c_str(),
                        n.animation.c_str(), n.size[0], n.size[1], n.color[0], n.color[1], n.color[2], n.kind.c_str());
            break;
        }
        case stl::SpriteItem::Kind::kEmitter:
        case stl::SpriteItem::Kind::kDecal: {
            const bool emitter = item.kind == stl::SpriteItem::Kind::kEmitter;
            const stl::SpriteBlock &b = emitter ? t.emitters[item.index] : t.decals[item.index];
            std::printf("%d %s %s:", b.line, emitter ? "emitter" : "decal material", b.name.c_str());
            for (const auto &[k, v] : b.settings)
                std::printf(" %s=%s", k.c_str(), v.c_str());
            std::printf("\n");
            break;
        }
        }
    }
    for (const stl::SpriteProblem &p : t.problems)
        std::printf("%d: %s\n", p.line, p.message.c_str());
}

// Every sprite table read on its own, then the program's loads of them:
// sprites.spr (0x479cee), gui_global.spr (0x4d2ef6), each interfaceSprites
// that an interface configuration or object names, and the fonts
// (Font%s%d.spr, 0x4681fa).
int cmdSpr(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "spr <game folder> [file] [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    if (opt.name) {
        const std::optional<std::string> path = files.findByName(opt.name);
        std::vector<uint8_t> data;
        stl::SpriteTable t;
        Error err = path ? files.read(*path, data) : Error::fail(std::string(opt.name) + ": not in the install");
        if (!err)
            err = stl::parseSpriteTable(asText(data), t);
        if (err) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        showTable(files, *path, t);
        return 0;
    }
    std::map<std::string, SpriteFile> tables;
    size_t failed = 0;
    size_t sprites = 0;
    size_t animations = 0;
    size_t keys = 0;
    size_t blankKeys = 0;
    size_t nodes = 0;
    size_t emitters = 0;
    size_t decals = 0;
    size_t includes = 0;
    size_t problems = 0;
    size_t shortLines = 0;
    std::vector<std::string> fonts;
    for (const std::string &path : files.files()) {
        if (extensionOf(path) != ".spr")
            continue;
        SpriteFile &f = tables[path];
        f.path = path;
        std::vector<uint8_t> data;
        Error err = files.read(path, data);
        if (!err)
            err = stl::parseSpriteTable(asText(data), f.table);
        if (err) {
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        f.read = true;
        const stl::SpriteTable &t = f.table;
        if (text::equalsIgnoreCase(baseName(path).substr(0, 4), "font"))
            fonts.push_back(baseName(path));
        sprites += t.sprites.size();
        animations += t.animations.size();
        for (const stl::SpriteAnimation &a : t.animations) {
            keys += a.keys.size();
            blankKeys += size_t(a.blankKeys);
        }
        for (const stl::Sprite &s : t.sprites)
            shortLines += s.fields < 6;
        nodes += t.nodes.size();
        emitters += t.emitters.size();
        decals += t.decals.size();
        includes += t.includes.size();
        problems += t.problems.size();
        Hash h;
        hashTable(t, h);
        report(opt, path,
               text::format("%zu sprites, %zu animations, %zu sprite nodes, %zu emitters, %zu decal materials, %zu "
                            "includes, %zu problems, hash %s",
                            t.sprites.size(), t.animations.size(), t.nodes.size(), t.emitters.size(), t.decals.size(),
                            t.includes.size(), t.problems.size(), h.hex().c_str()),
               false);
        for (const stl::SpriteProblem &p : t.problems)
            report(opt, text::format("%s:%d", path.c_str(), p.line), p.message, false);
    }

    // The interface's own tables, named by its configurations and objects.
    std::vector<std::string> interfaces;
    for (const std::string &path : files.files()) {
        const std::string ext = extensionOf(path);
        if (ext != ".odf" && !(ext == ".cfg" && text::equalsIgnoreCase(folderOf(path), "misc")))
            continue;
        std::vector<uint8_t> data;
        stl::OdfFile odf;
        if (files.read(path, data) || stl::parseOdf(asText(data), odf))
            continue;
        for (const stl::OdfRecord &r : odf.records)
            if (r.key == "interfacesprites")
                if (const std::optional<std::string> name = stl::odfQuoted(r.value))
                    interfaces.push_back(*name);
    }
    SpriteLoads loads(files, tables);
    size_t loadsDone = 0;
    std::vector<std::string> roots = {"sprites.spr", "gui_global.spr"};
    roots.insert(roots.end(), interfaces.begin(), interfaces.end());
    roots.insert(roots.end(), fonts.begin(), fonts.end());
    for (const std::string &root : roots)
        loadsDone += loads.load(root);
    loads.finish(opt);
    for (const std::string &m : loads.missingTextures)
        report(opt, m, "not found", false);
    size_t unreached = 0;
    for (const auto &[path, f] : tables)
        if (f.read && !loads.reached.count(path)) {
            ++unreached;
            report(opt, path, "loaded by none of the program's loads", false);
        }
    std::string kinds;
    for (const auto &[ext, n] : loads.textureKinds)
        kinds += text::format("%s%zu %s", kinds.empty() ? "" : ", ", n, ext.c_str());
    std::printf("spr loads: %zu of %zu roots (%zu named by the interface's settings, %zu fonts), %zu tables "
                "reached, %zu loaded by none, %zu roots not found, %zu includes of themselves\n",
                loadsDone, roots.size(), interfaces.size(), fonts.size(), loads.reached.size(), unreached,
                loads.notFound, loads.cycles);
    std::printf("spr textures: %zu found (%s), %zu not found; names used: %zu defined before, %zu only after, %zu "
                "nowhere; %zu defined again\n",
                loads.texturesFound, kinds.c_str(), loads.texturesMissing, loads.used, loads.later, loads.missing,
                loads.again);
    std::printf("spr: %zu read, %zu sprites (%zu with fewer than six fields), %zu animations (%zu keys, %zu of "
                "them blank lines), %zu sprite nodes, %zu emitters, %zu decal materials, %zu includes, %zu "
                "problems, %zu failed\n",
                tables.size() - failed, sprites, shortLines, animations, keys, blankKeys, nodes, emitters, decals,
                includes, problems, failed);
    return failed ? 1 : 0;
}

// Maps

void showMap(const std::string &path, const stl::SolMap &m) {
    std::printf("%s: version %d, %zu records (%zu read by name)\n", path.c_str(), m.version, m.records.size(),
                m.namedRecords);
    std::printf("type %s, name %s, file %s, script %s, rules %s, star date %g\n", m.type.c_str(), m.name.c_str(),
                m.fileName.c_str(), m.scriptFile.c_str(), m.ruleFile.c_str(), m.starDate);
    std::printf("extent from (%g,%g,%g), size (%g,%g,%g); game type %#x, %d players, map %d; %d start locations\n",
                m.minExtent[0], m.minExtent[1], m.minExtent[2], m.size[0], m.size[1], m.size[2], m.gameType, m.players,
                m.mapId, m.startLocations);
    for (size_t i = 0; i < m.slots.size(); ++i) {
        const stl::SolStartSlot &s = m.slots[i];
        std::printf("slot %zu: %s at (%g,%g,%g), team %d, race %s, name %s, colour %s\n", i, s.type.c_str(),
                    s.position[0], s.position[1], s.position[2], s.lockedTeam, s.lockedRace.c_str(), s.teamName.c_str(),
                    s.color.c_str());
    }
    std::printf("background %s, starfield %s, race %s; %d objects\n", m.backgroundArt.c_str(), m.starfieldOdf.c_str(),
                m.raceName.c_str(), m.objectCount);
    for (const stl::SolObject &o : m.objects)
        std::printf("object %s: %s, entity %#x, team %d, at (%g,%g,%g), %zu records\n", o.label.c_str(), o.odf.c_str(),
                    o.entityId, o.team, o.position[0], o.position[1], o.position[2], o.recordCount);
    if (m.missionClass)
        std::printf("mission %s, script %s, rules %s\n", m.missionClass->c_str(), m.missionScript.c_str(),
                    m.missionRules.c_str());
}

void hashMap(const stl::SolMap &m, Hash &h) {
    h.add(uint64_t(uint32_t(m.version)));
    for (const std::string *s : {&m.description, &m.type, &m.guid, &m.name, &m.fullPath, &m.fileName, &m.creator,
                                 &m.scriptFile, &m.ruleFile, &m.backgroundArt, &m.starfieldOdf, &m.raceName})
        h.add(*s);
    for (const int32_t n : {m.saveGameType, m.descriptionVersion, m.offLimit, m.startLocations, m.gameType, m.players,
                            m.mapId, m.entitySequence, m.objectCount})
        h.add(uint64_t(uint32_t(n)));
    h.add(m.timeStamp);
    h.add(uint64_t(m.mapUnits) | uint64_t(m.lockedTeams) << 1 | uint64_t(m.lockedResources) << 2 |
          uint64_t(m.extentFlag) << 3);
    h.addBytes(m.minExtent, sizeof m.minExtent);
    h.addBytes(m.size, sizeof m.size);
    h.addBytes(&m.starDate, sizeof m.starDate);
    h.addBytes(&m.defaultTime, sizeof m.defaultTime);
    h.addBytes(&m.latinumCollect, sizeof m.latinumCollect);
    h.addBytes(m.extent, sizeof m.extent);
    h.addBytes(&m.backgroundIntensity, sizeof m.backgroundIntensity);
    h.addBytes(m.starfieldTransform, sizeof m.starfieldTransform);
    h.addBytes(&m.starfieldIntensity, sizeof m.starfieldIntensity);
    h.addBytes(&m.starfieldColor, sizeof m.starfieldColor);
    for (const stl::SolStartSlot &s : m.slots) {
        for (const std::string *t : {&s.type, &s.lockedRace, &s.teamName, &s.color})
            h.add(*t);
        h.add(uint64_t(uint32_t(s.lockedTeam)));
        h.addBytes(s.position, sizeof s.position);
        for (const float f : {s.latinum, s.metal, s.crew, s.dilithium})
            h.addBytes(&f, sizeof f);
    }
    for (const auto &[name, n] : m.loadBar) {
        h.add(name);
        h.add(uint64_t(uint32_t(n)));
    }
    for (const stl::SolObject &o : m.objects) {
        h.add(o.odf);
        h.add(o.label);
        h.add(o.entityId);
        h.add(uint64_t(uint32_t(o.team)));
        h.addBytes(o.position, sizeof o.position);
        h.addBytes(o.transform, sizeof o.transform);
        h.add(o.recordCount);
    }
    if (m.missionClass) {
        h.add(*m.missionClass);
        h.add(m.missionScript);
        h.add(m.missionRules);
    }
    for (const stl::SolRecord &r : m.records) {
        h.add(r.type);
        h.add(r.size);
    }
}

// Every map, its objects' definitions found as the program finds them,
// and the mission's DLLs it names.
int cmdMaps(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "maps <game folder> [map] [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    if (opt.name) {
        std::string name = opt.name;
        if (name.find('.') == std::string::npos)
            name += ".sol";
        const std::optional<std::string> path = files.findByName(name);
        std::vector<uint8_t> data;
        stl::SolMap m;
        Error err = path ? files.read(*path, data) : Error::fail(name + ": not in the install");
        if (!err)
            err = stl::readSol(data, m);
        if (err) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        showMap(*path, m);
        return 0;
    }
    std::unordered_map<std::string, bool> odfs; // lowercased name -> found
    std::map<int32_t, size_t> versions;
    std::map<int32_t, size_t> gameTypes;
    std::map<std::string, size_t> missionClasses;
    size_t read = 0;
    size_t failed = 0;
    size_t records = 0;
    size_t named = 0;
    size_t objects = 0;
    size_t unresolved = 0;
    size_t dlls = 0;
    size_t dllsMissing = 0;
    size_t noMission = 0;
    size_t labelsTwice = 0;
    for (const std::string &path : files.files()) {
        if (extensionOf(path) != ".sol")
            continue;
        std::vector<uint8_t> data;
        stl::SolMap m;
        Error err = files.read(path, data);
        if (!err)
            err = stl::readSol(data, m);
        if (err) {
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        ++read;
        ++versions[m.version];
        records += m.records.size();
        named += m.namedRecords;
        objects += m.objects.size();
        size_t notFound = 0;
        std::set<std::string> labels;
        for (const stl::SolObject &o : m.objects) {
            const std::string key = text::toLower(o.odf);
            auto it = odfs.find(key);
            if (it == odfs.end()) {
                stl::OdfObject obj;
                it = odfs.emplace(key, !files.readOdf(o.odf, obj)).first;
            }
            if (!it->second) {
                ++notFound;
                report(opt, path, "object definition " + o.odf + " not found", false);
            }
            labelsTwice += !labels.insert(text::toLower(o.label)).second;
        }
        unresolved += notFound;
        std::string mission = "no mission found";
        if (m.missionClass) {
            ++missionClasses[*m.missionClass];
            ++gameTypes[m.gameType];
            mission = "mission " + *m.missionClass;
            for (const std::string *dll : {&m.missionScript, &m.missionRules})
                if (!dll->empty()) {
                    ++dlls;
                    if (!files.findByName(*dll)) {
                        ++dllsMissing;
                        mission += ", " + *dll + " not in the install";
                    }
                }
        } else {
            ++noMission;
            ++gameTypes[m.gameType];
        }
        Hash h;
        hashMap(m, h);
        report(opt, path,
               text::format("version %d, %zu records (%zu by name), game type %#x, %d players, map %d, %zu objects "
                            "(%zu definitions not found), %s, hash %s",
                            m.version, m.records.size(), m.namedRecords, m.gameType, m.players, m.mapId,
                            m.objects.size(), notFound, mission.c_str(), h.hex().c_str()),
               false);
    }
    std::string byVersion;
    for (const auto &[v, n] : versions)
        byVersion += text::format("%s%zu of %d", byVersion.empty() ? "" : ", ", n, v);
    std::string byType;
    for (const auto &[t, n] : gameTypes)
        byType += text::format("%s%zu %#x", byType.empty() ? "" : ", ", n, t);
    size_t odfsFound = 0;
    for (const auto &[name, found] : odfs)
        odfsFound += found;
    std::printf("maps by version: %s; by game type: %s\n", byVersion.c_str(), byType.c_str());
    std::printf("maps objects: %zu, of %zu definitions (%zu found), %zu not found; %zu labels twice in a map; %zu "
                "missions found (%zu classes), %zu not; %zu DLLs named, %zu not in the install\n",
                objects, odfs.size(), odfsFound, unresolved, labelsTwice, read - noMission, missionClasses.size(),
                noMission, dlls, dllsMissing);
    std::printf("maps: %zu read, %zu records, %zu of them by name, %zu failed\n", read, records, named, failed);
    return failed ? 1 : 0;
}

// Models

bool inChunks(const std::string &path) {
    return text::equalsIgnoreCase(folderOf(path), "M3D/chunks");
}

std::string stem(const std::string &path) {
    const std::string name = baseName(path);
    const size_t dot = name.rfind('.');
    return text::toLower(dot == std::string::npos ? name : name.substr(0, dot));
}

// A chunk file's material file's name: the geometry of `<name>%i.m3d`
// (0x558f44) is its name less the fewest digits that leave one that's there.
std::optional<std::string> chunkMaterialOf(const std::string &name, const std::set<std::string> &chunks) {
    for (size_t end = name.size(); end > 0 && name[end - 1] >= '0' && name[end - 1] <= '9';) {
        --end;
        if (chunks.count(name.substr(0, end)))
            return name.substr(0, end);
    }
    return std::nullopt;
}

void hashMesh(const stl::M3dMesh &m, Hash &h) {
    h.add(m.flags);
    for (const stl::M3dTexture &t : m.oldTextures) {
        h.add(t.name);
        h.add(t.flags);
    }
    h.addBytes(m.positions.data(), m.positions.size() * sizeof(float));
    h.addBytes(m.normals.data(), m.normals.size() * sizeof(float));
    h.addBytes(m.texcoords.data(), m.texcoords.size() * sizeof(float));
    for (const stl::M3dFaceGroup &g : m.groups) {
        h.add(g.faces);
        h.add(g.material);
        for (const stl::M3dTexture &t : g.textures) {
            h.add(t.name);
            h.add(t.flags);
        }
        h.add(g.effect);
        h.add(g.extra);
        h.addBytes(g.vertices.data(), g.vertices.size() * sizeof(stl::M3dVertex));
        h.addBytes(g.indices.data(), g.indices.size() * sizeof(uint32_t));
        h.addBytes(g.tangents.data(), g.tangents.size() * sizeof(float));
        h.addBytes(g.treeMin, sizeof g.treeMin);
        h.addBytes(g.treeMax, sizeof g.treeMax);
        h.add(uint64_t(g.treeNodes) << 32 | g.treeFaces);
        h.add(uint64_t(uint16_t(g.treeRoot)));
        h.add(uint64_t(uint32_t(g.chunkMaterial)));
    }
    h.add(m.cull);
}

void hashModel(const stl::M3dModel &m, Hash &h) {
    h.add(uint64_t(m.magic));
    h.addBytes(&m.version, sizeof m.version);
    for (const stl::M3dOldTexture &t : m.oldTextures) {
        h.add(t.name);
        h.add(t.file);
        h.add(t.value);
        h.addBytes(t.bytes, sizeof t.bytes);
    }
    for (const stl::M3dMaterial &x : m.materials) {
        h.add(x.name);
        h.addBytes(x.ambient, sizeof x.ambient);
        h.addBytes(x.diffuse, sizeof x.diffuse);
        h.addBytes(x.specular, sizeof x.specular);
        h.addBytes(&x.power, sizeof x.power);
        h.add(uint64_t(x.model) << 32 | x.flags);
    }
    for (const stl::M3dNode &n : m.nodes) {
        h.add(n.name);
        h.add(uint64_t(n.id) << 16 | n.type);
        h.add(uint64_t(uint32_t(n.parent)));
        h.addBytes(n.transform, sizeof n.transform);
        h.add(n.lightType);
        h.addBytes(n.lightColor, sizeof n.lightColor);
        h.addBytes(n.lightValues, sizeof n.lightValues);
        h.add(n.text);
        if (n.mesh >= 0)
            hashMesh(m.meshes[size_t(n.mesh)], h);
    }
    for (const stl::M3dChannel &c : m.channels) {
        h.add(c.name);
        h.add(uint64_t(c.id) << 32 | uint64_t(c.keys) << 16 | uint64_t(c.storedKind) << 8 | c.hasTimes);
        h.addBytes(&c.length, sizeof c.length);
        h.addBytes(c.values.data(), c.values.size() * sizeof(float));
        h.addBytes(c.times.data(), c.times.size() * sizeof(float));
    }
    h.add(m.nextNodeId);
    for (const stl::M3dAnimationRef &r : m.animationRefs) {
        h.add(r.type);
        h.add(r.node);
        h.add(r.channel);
        h.add(r.value);
    }
}

void hashChunkFile(const stl::M3dChunkFile &f, Hash &h) {
    h.add(uint64_t(f.magic));
    h.addBytes(&f.version, sizeof f.version);
    for (const stl::M3dChunkMaterial &m : f.materials) {
        h.add(m.name);
        for (const stl::M3dTexture &t : m.textures) {
            h.add(t.name);
            h.add(t.flags);
        }
        h.add(m.effect);
        h.add(m.extra);
    }
    h.add(f.tail);
    h.addBytes(f.vectorA, sizeof f.vectorA);
    h.addBytes(f.vectorB, sizeof f.vectorB);
    h.addBytes(&f.valueA, sizeof f.valueA);
    h.addBytes(&f.valueB, sizeof f.valueB);
    for (const stl::M3dChunk &c : f.chunks) {
        h.add(c.inherit);
        hashMesh(c.mesh, h);
    }
}

const char *magicName(stl::M3dMagic m) {
    switch (m) {
    case stl::M3dMagic::kStarTrekDb:
        return "StarTrekDB";
    case stl::M3dMagic::kStorm3d:
        return "Storm3D_SW";
    case stl::M3dMagic::kMad3d:
        return "Mad3D_SW";
    }
    return "?";
}

// The levels of detail: `lod<n>` nodes under a node named "geometry"
// (which the loader makes a level-of-detail control, 0x576370).
size_t levelsOfDetail(const stl::M3dModel &m) {
    const int geometry = stl::m3dFindNode(m, "geometry");
    if (geometry < 0)
        return 0;
    size_t n = 0;
    for (const int c : stl::m3dChildren(m, geometry))
        n += text::equalsIgnoreCase(m.nodes[size_t(c)].name.substr(0, 3), "lod");
    return n;
}

// The hardpoints: the children of the node named "hardpoints" (0x6d9848).
size_t hardpoints(const stl::M3dModel &m) {
    const int node = stl::m3dFindNode(m, "hardpoints");
    return node < 0 ? 0 : stl::m3dChildren(m, node).size();
}

void showMesh(const stl::GameFiles &files, const stl::M3dMesh &m, const char *indent, bool chunk) {
    std::printf("%s%zu positions, %zu normals, %zu coordinates, %zu triangles, flags %#x\n", indent,
                m.positions.size() / 3, m.normals.size() / 3, m.texcoords.size() / 2, stl::m3dTriangles(m), m.flags);
    for (const stl::M3dTexture &t : m.oldTextures)
        std::printf("%s  texture %s%s\n", indent, t.name.c_str(), files.findTexture(t.name) ? "" : " (not found)");
    for (const stl::M3dFaceGroup &g : m.groups) {
        if (chunk)
            std::printf("%s  %u faces, %zu vertices, material %d", indent, g.faces, g.vertices.size(), g.chunkMaterial);
        else
            std::printf("%s  %u faces, %zu vertices, material %s, effect %s", indent, g.faces, g.vertices.size(),
                        g.material.c_str(), g.effect.c_str());
        static const char *const kSlots[] = {"diffuse", "normal", "specular", "detail", "glow"};
        for (size_t i = 0; i < g.textures.size(); ++i)
            if (!g.textures[i].name.empty())
                std::printf(", %s %s%s", i < 5 ? kSlots[i] : "texture", g.textures[i].name.c_str(),
                            files.findTexture(g.textures[i].name) ? "" : " (not found)");
        std::printf("\n");
    }
}

void showNode(const stl::GameFiles &files, const stl::M3dModel &m, int node, int depth) {
    const stl::M3dNode &n = m.nodes[size_t(node)];
    const std::string indent(size_t(depth) * 2, ' ');
    std::printf("%s%s (type %u)%s%s at (%g,%g,%g)\n", indent.c_str(), n.name.c_str(), n.type, n.text.empty() ? "" : " ",
                n.text.c_str(), n.transform[9], n.transform[10], n.transform[11]);
    if (n.mesh >= 0)
        showMesh(files, m.meshes[size_t(n.mesh)], (indent + "  ").c_str(), false);
    for (const int c : stl::m3dChildren(m, node))
        showNode(files, m, c, depth + 1);
}

int showModel(const stl::GameFiles &files, const std::string &path, const std::vector<uint8_t> &data) {
    if (inChunks(path)) {
        std::set<std::string> chunks;
        for (const std::string &p : files.files())
            if (inChunks(p))
                chunks.insert(stem(p));
        const bool geometry = chunkMaterialOf(stem(path), chunks).has_value();
        stl::M3dChunkFile f;
        if (Error err = stl::readM3dChunkFile(data, geometry, f)) {
            std::fprintf(stderr, "%s: %s\n", path.c_str(), err.message.c_str());
            return 1;
        }
        std::printf("%s: chunk %s file, %s %g\n", path.c_str(), geometry ? "geometry" : "material", magicName(f.magic),
                    double(f.version));
        for (const stl::M3dChunkMaterial &m : f.materials) {
            std::printf("material %s, effect %s", m.name.c_str(), m.effect.c_str());
            for (const stl::M3dTexture &t : m.textures)
                if (!t.name.empty())
                    std::printf(", %s%s", t.name.c_str(), files.findTexture(t.name) ? "" : " (not found)");
            std::printf("\n");
        }
        for (size_t i = 0; i < f.chunks.size(); ++i) {
            std::printf("chunk %zu%s:\n", i, f.chunks[i].inherit ? " (inherit)" : "");
            showMesh(files, f.chunks[i].mesh, "  ", true);
        }
        return 0;
    }
    stl::M3dModel m;
    if (Error err = stl::readM3d(data, m)) {
        std::fprintf(stderr, "%s: %s\n", path.c_str(), err.message.c_str());
        return 1;
    }
    std::printf("%s: %s %g, %zu materials, %zu nodes, %zu meshes, %zu channels, %zu animation references, %zu "
                "levels of detail, %zu hardpoints\n",
                path.c_str(), magicName(m.magic), double(m.version), m.materials.size(), m.nodes.size(),
                m.meshes.size(), m.channels.size(), m.animationRefs.size(), levelsOfDetail(m), hardpoints(m));
    for (size_t i = 0; i < m.nodes.size(); ++i)
        if (m.nodes[i].parent < 0)
            showNode(files, m, int(i), 0);
    for (const stl::M3dChannel &c : m.channels)
        std::printf("channel %s: %u keys over %g s, kind %u\n", c.name.c_str(), c.keys, double(c.length), c.kind);
    for (const stl::M3dAnimationRef &r : m.animationRefs)
        std::printf("animation %s on %s, type %u\n", r.channel.c_str(), r.node.c_str(), r.type);
    return 0;
}

// The sprite node a model's node names: its name to its first '_', by
// strtok (0x58b589), so that "whitestrobe_2" is a "whitestrobe".
std::string spriteNodeName(const std::string &node) {
    const size_t start = node.find_first_not_of('_');
    if (start == std::string::npos)
        return {};
    const size_t end = node.find('_', start);
    return text::toLower(node.substr(start, end == std::string::npos ? std::string::npos : end - start));
}

// The names the sprite tables define, whichever loads them.
struct SpriteNames {
    std::set<std::string> nodes;
    std::set<std::string> emitters;
    std::set<std::string> animations;
};

SpriteNames spriteNames(const stl::GameFiles &files) {
    SpriteNames out;
    for (const std::string &path : files.files()) {
        if (extensionOf(path) != ".spr")
            continue;
        std::vector<uint8_t> data;
        stl::SpriteTable t;
        if (files.read(path, data) || stl::parseSpriteTable(asText(data), t))
            continue;
        for (const stl::SpriteNode &n : t.nodes)
            out.nodes.insert(text::toLower(n.name));
        for (const stl::SpriteBlock &e : t.emitters)
            out.emitters.insert(text::toLower(e.name));
        for (const stl::SpriteAnimation &a : t.animations)
            out.animations.insert(text::toLower(a.name));
    }
    return out;
}

struct TextureCheck {
    const stl::GameFiles &files;
    const Options &opt;
    std::unordered_map<std::string, bool> known; // lowercased name -> found
    size_t uses = 0;
    size_t missingUses = 0;

    void check(const std::string &path, const std::string &name) {
        if (name.empty())
            return;
        ++uses;
        const std::string key = text::toLower(name);
        auto it = known.find(key);
        if (it == known.end())
            it = known.emplace(key, files.findTexture(name).has_value()).first;
        if (!it->second) {
            ++missingUses;
            report(opt, path, "texture " + name + " not found", false);
        }
    }
    void mesh(const std::string &path, const stl::M3dMesh &m) {
        for (const stl::M3dTexture &t : m.oldTextures)
            check(path, t.name);
        for (const stl::M3dFaceGroup &g : m.groups)
            for (const stl::M3dTexture &t : g.textures)
                check(path, t.name);
    }
    size_t missing() const {
        size_t n = 0;
        for (const auto &[name, found] : known)
            n += !found;
        return n;
    }
};

// Every model and chunk file, each texture they name, the sprite tables'
// names their nodes use, and every object definition's model.
int cmdModels(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "models <game folder> [model] [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    if (opt.name) {
        std::optional<std::string> path = files.findModel(opt.name);
        if (!path)
            path = files.findByName(std::string(opt.name) + ".m3d");
        std::vector<uint8_t> data;
        Error err = path ? files.read(*path, data) : Error::fail(std::string(opt.name) + ": not in the install");
        if (err) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        return showModel(files, *path, data);
    }
    const SpriteNames sprites = spriteNames(files);
    TextureCheck textures{files, opt, {}, 0, 0};
    std::set<std::string> chunkNames;
    for (const std::string &path : files.files())
        if (extensionOf(path) == ".m3d" && inChunks(path))
            chunkNames.insert(stem(path));
    std::map<std::string, size_t> versions;
    std::map<std::string, size_t> refused;
    std::set<std::string> nodeNames;
    std::map<std::string, size_t> chunkMaterialCounts;
    size_t models = 0;
    size_t failed = 0;
    size_t refusedCount = 0;
    size_t pastEnd = 0;
    size_t nodes = 0;
    size_t meshes = 0;
    size_t triangles = 0;
    size_t channels = 0;
    size_t refs = 0;
    size_t opaque = 0;
    size_t badIndices = 0;
    size_t withLods = 0;
    size_t withHardpoints = 0;
    size_t spriteNodes = 0;
    size_t spriteNodesMissing = 0;
    size_t emitters = 0;
    size_t emittersMissing = 0;
    size_t refsMissing = 0;
    std::vector<std::pair<std::string, std::vector<uint8_t>>> geometryFiles;
    size_t chunkMaterials = 0;
    size_t chunkGeometry = 0;
    size_t chunks = 0;
    size_t chunkGroups = 0;
    size_t chunkDefault = 0;
    size_t chunkPast = 0;
    for (const std::string &path : files.files()) {
        if (extensionOf(path) != ".m3d")
            continue;
        std::vector<uint8_t> data;
        if (Error err = files.read(path, data)) {
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        Hash h;
        if (inChunks(path)) {
            const std::optional<std::string> material = chunkMaterialOf(stem(path), chunkNames);
            stl::M3dChunkFile f;
            if (Error err = stl::readM3dChunkFile(data, material.has_value(), f)) {
                ++failed;
                report(opt, path, err.message, true);
                continue;
            }
            ++versions[text::format("%g", double(f.version))];
            hashChunkFile(f, h);
            opaque += f.opaqueBytes;
            badIndices += f.badIndices;
            for (const stl::M3dChunkMaterial &m : f.materials)
                for (const stl::M3dTexture &t : m.textures)
                    textures.check(path, t.name);
            if (!material) {
                ++chunkMaterials;
                chunkMaterialCounts[stem(path)] = f.materials.size();
                report(opt, path,
                       text::format("chunk materials %g, %zu materials, tail %u, hash %s", double(f.version),
                                    f.materials.size(), f.tail, h.hex().c_str()),
                       false);
                continue;
            }
            ++chunkGeometry;
            chunks += f.chunks.size();
            size_t tris = 0;
            for (const stl::M3dChunk &c : f.chunks)
                tris += stl::m3dTriangles(c.mesh);
            report(opt, path,
                   text::format("chunk geometry %g, %zu chunks, %zu triangles, %zu opaque bytes, %zu bad indices, "
                                "hash %s",
                                double(f.version), f.chunks.size(), tris, f.opaqueBytes, f.badIndices, h.hex().c_str()),
                   false);
            geometryFiles.emplace_back(*material, std::move(data));
            continue;
        }
        stl::M3dModel m;
        if (Error err = stl::readM3d(data, m)) {
            // The program refuses these versions too (0x58e5a0; a magic that
            // isn't one leaves the version 0); and as
            // Reluva reads as it does, its reads would run past the end of
            // a file cut short.
            if (m.version != 0 && (m.version < stl::kM3dOldest || m.version > stl::kM3dNewest)) {
                ++refusedCount;
                report(opt, path, "unsupported: " + err.message, false);
                continue;
            }
            if (m.cutShort) {
                ++pastEnd;
                report(opt, path, "unsupported: " + err.message + ", as the program would read it", false);
                continue;
            }
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        ++models;
        ++versions[text::format("%g", double(m.version))];
        hashModel(m, h);
        size_t tris = 0;
        for (const stl::M3dMesh &x : m.meshes) {
            tris += stl::m3dTriangles(x);
            textures.mesh(path, x);
        }
        for (const stl::M3dNode &n : m.nodes) {
            // Chunk sets are named <model>_<node> (inferred from the names).
            nodeNames.insert(stem(path) + "_" + text::toLower(n.name));
            if (n.type == stl::kM3dSprite) {
                ++spriteNodes;
                if (!sprites.nodes.count(spriteNodeName(n.name))) {
                    ++spriteNodesMissing;
                    report(opt, path, "sprite node " + n.name + " in no sprite table", false);
                }
            } else if (n.type == stl::kM3dEmitter) {
                ++emitters;
                if (!sprites.emitters.count(text::toLower(n.text))) {
                    ++emittersMissing;
                    report(opt, path, "emitter " + n.text + " in no sprite table", false);
                }
            }
        }
        for (const stl::M3dAnimationRef &r : m.animationRefs)
            if (stl::m3dFindNode(m, r.node) < 0 || !sprites.animations.count(text::toLower(r.channel))) {
                ++refsMissing;
                report(opt, path, "animation " + r.channel + " on " + r.node + " not found", false);
            }
        const size_t lods = levelsOfDetail(m);
        const size_t points = hardpoints(m);
        withLods += lods > 0;
        withHardpoints += points > 0;
        nodes += m.nodes.size();
        meshes += m.meshes.size();
        triangles += tris;
        channels += m.channels.size();
        refs += m.animationRefs.size();
        opaque += m.opaqueBytes;
        badIndices += m.badIndices;
        report(opt, path,
               text::format("%s %g, %zu materials, %zu nodes, %zu meshes, %zu triangles, %zu levels of detail, %zu "
                            "hardpoints, %zu channels, %zu animation references, %zu opaque bytes, %zu bad indices, "
                            "hash %s",
                            magicName(m.magic), double(m.version), m.materials.size(), m.nodes.size(), m.meshes.size(),
                            tris, lods, points, m.channels.size(), m.animationRefs.size(), m.opaqueBytes, m.badIndices,
                            h.hex().c_str()),
               false);
    }
    // Each geometry chunk's materials, by index into its material file's.
    for (const auto &[material, data] : geometryFiles) {
        stl::M3dChunkFile f;
        stl::readM3dChunkFile(data, true, f);
        const size_t count = chunkMaterialCounts.count(material) ? chunkMaterialCounts[material] : 0;
        for (const stl::M3dChunk &c : f.chunks)
            for (const stl::M3dFaceGroup &g : c.mesh.groups) {
                ++chunkGroups;
                chunkDefault += g.chunkMaterial < 0;
                chunkPast += g.chunkMaterial >= 0 && size_t(g.chunkMaterial) >= count;
            }
    }
    size_t chunkSetsNamed = 0;
    for (const auto &[name, n] : chunkMaterialCounts)
        chunkSetsNamed += nodeNames.count(name) > 0;

    // Each object definition's model: its baseName, else its own name
    // (0x4c886f), for those no other includes, by their class.
    std::map<std::string, stl::OdfObject> odfs;
    std::set<std::string> included;
    for (const std::string &path : files.files()) {
        if (extensionOf(path) != ".odf" || odfs.count(stem(path)))
            continue;
        stl::OdfObject odf;
        if (files.readOdf(baseName(path), odf))
            continue;
        for (size_t i = 1; i < odf.files.size(); ++i)
            included.insert(stem(odf.files[i]));
        odfs.emplace(stem(path), std::move(odf));
    }
    size_t leaves = 0;
    size_t modelsFound = 0;
    std::map<std::string, std::pair<size_t, size_t>> byClassLabel; // class -> found, not found
    for (const auto &[name, odf] : odfs) {
        const std::string *label = odf.table.find("classLabel");
        if (!label || included.count(name))
            continue;
        ++leaves;
        std::string model = name;
        if (const std::string *base = odf.table.find("baseName"))
            model = stl::odfQuoted(*base).value_or(*base);
        const bool found = files.findModel(model).has_value();
        modelsFound += found;
        auto &counts = byClassLabel[text::toLower(stl::odfQuoted(*label).value_or(*label))];
        ++(found ? counts.first : counts.second);
    }
    std::string byVersion;
    for (const auto &[v, n] : versions)
        byVersion += text::format("%s%zu of %s", byVersion.empty() ? "" : ", ", n, v.c_str());
    std::string byClass;
    for (const auto &[c, n] : byClassLabel)
        byClass += text::format("%s%s %zu of %zu", byClass.empty() ? "" : ", ", c.c_str(), n.first, n.first + n.second);
    std::printf("models by version: %s\n", byVersion.c_str());
    std::printf(
        "models: %zu read, %zu refused for their version, %zu cut short, %zu nodes, %zu meshes, %zu triangles, %zu "
        "channels, %zu animation references (%zu not found), %zu with levels of detail, %zu with "
        "hardpoints\n",
        models, refusedCount, pastEnd, nodes, meshes, triangles, channels, refs, refsMissing, withLods, withHardpoints);
    std::printf("models sprites: %zu sprite nodes (%zu in no sprite table), %zu emitters (%zu in no sprite "
                "table)\n",
                spriteNodes, spriteNodesMissing, emitters, emittersMissing);
    std::printf(
        "models chunks: %zu material files (%zu named <model>_<node> for a model's node), %zu geometry files, %zu chunks, "
        "%zu face groups (%zu with the default material, %zu with an index past their material file's)\n",
        chunkMaterials, chunkSetsNamed, chunkGeometry, chunks, chunkGroups, chunkDefault, chunkPast);
    std::printf("models textures: %zu names (%zu not found), %zu uses (%zu not found); %zu opaque bytes, %zu bad "
                "indices\n",
                textures.known.size(), textures.missing(), textures.uses, textures.missingUses, opaque, badIndices);
    std::printf("models of object definitions: %zu with a class that none includes, %zu models found; by class: "
                "%s\n",
                leaves, modelsFound, byClass.c_str());
    std::printf("models: %zu failed\n", failed);
    return failed ? 1 : 0;
}

// Textures

const char *typeName(reluva::gfx::TextureType t) {
    return t == reluva::gfx::TextureType::kCube ? "cube" : t == reluva::gfx::TextureType::kVolume ? "volume" : "2D";
}

const char *formatName(reluva::gfx::TextureFormat f) {
    using reluva::gfx::TextureFormat;
    return f == TextureFormat::kBc1   ? "BC1"
           : f == TextureFormat::kBc2 ? "BC2"
           : f == TextureFormat::kBc3 ? "BC3"
                                      : "RGBA8";
}

// A file's format as its header names it: a FourCC, else A8R8G8B8 and the
// like by its channels' masks, or the bits and masks where it's none of
// those.
std::string headerFormat(const reluva::image::dds::PixelFormat &f) {
    namespace dds = reluva::image::dds;
    if (f.flags & dds::PixelFormat::kFourCC) {
        std::string s;
        for (int i = 0; i < 4; ++i)
            s += char(f.fourCC >> (8 * i) & 0xff);
        return s;
    }
    const bool alpha = f.flags & dds::PixelFormat::kAlphaPixels;
    if (f.bits == 32 && f.r == 0xff0000 && f.g == 0xff00 && f.b == 0xff)
        return alpha && f.a == 0xff000000u ? "A8R8G8B8" : "X8R8G8B8";
    return text::format("%u-bit %#x %#x %#x %#x", f.bits, f.r, f.g, f.b, alpha ? f.a : 0u);
}

// Whether a DXT1 texture has a block of three colours that uses its
// fourth code: a texel of DXT1's one-bit alpha, transparent.
bool hasOneBitAlpha(const reluva::image::dds::TextureData &t) {
    if (t.desc.format != reluva::gfx::TextureFormat::kBc1)
        return false;
    for (const std::vector<uint8_t> &level : t.levels)
        for (size_t at = 0; at + 8 <= level.size(); at += 8) {
            const uint8_t *b = &level[at];
            if ((b[0] | b[1] << 8) > (b[2] | b[3] << 8))
                continue;
            for (int i = 0; i < 16; ++i)
                if ((b[4 + i / 4] >> (2 * (i % 4)) & 3) == 3)
                    return true;
        }
    return false;
}

std::string counts(const std::map<std::string, size_t> &m) {
    std::string out;
    for (const auto &[name, n] : m)
        out += text::format("%s%s %zu", out.empty() ? "" : ", ", name.c_str(), n);
    return out.empty() ? "none" : out;
}

int cmdTextures(int argc, char **argv) {
    namespace dds = reluva::image::dds;
    Options opt;
    if (!parseOptions(argc, argv, "textures <game folder> [file] [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    std::map<std::string, size_t> byHeader;
    std::map<std::string, size_t> byType;
    std::map<std::string, size_t> byFormat;
    std::map<int, size_t> byLevels;
    size_t read = 0;
    size_t failed = 0;
    size_t levels = 0;
    size_t bytes = 0;
    size_t oneBit = 0;
    size_t chains = 0;
    for (const std::string &path : files.files()) {
        if (extensionOf(path) != ".dds" || (opt.name && !text::equalsIgnoreCase(baseName(path), opt.name)))
            continue;
        std::vector<uint8_t> data;
        dds::Texture t;
        dds::TextureData tex;
        Error err = files.read(path, data);
        if (!err)
            err = dds::read(data, t);
        if (!err)
            err = dds::toTexture(data, t, tex);
        if (err) {
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        ++read;
        const reluva::gfx::TextureDesc &d = tex.desc;
        const std::string header = headerFormat(t.format);
        ++byHeader[header];
        ++byType[typeName(d.type)];
        ++byFormat[formatName(d.format)];
        ++byLevels[d.levels];
        const bool transparent = hasOneBitAlpha(tex);
        oneBit += transparent;
        const auto largest = unsigned(std::max({d.width, d.height, d.depth}));
        chains += d.levels == int(std::bit_width(largest));
        Hash h;
        size_t size = 0;
        for (const std::vector<uint8_t> &l : tex.levels) {
            h.addBytes(l.data(), l.size());
            size += l.size();
        }
        levels += tex.levels.size();
        bytes += size;
        report(opt, path,
               text::format("%s %s %dx%dx%d, %d levels, as %s%s, %zu bytes, hash %s", typeName(d.type), header.c_str(),
                            d.width, d.height, d.depth, d.levels, formatName(d.format),
                            transparent ? " with one-bit alpha" : "", size, h.hex().c_str()),
               false);
    }
    std::printf("textures by header: %s\n", counts(byHeader).c_str());
    std::printf("textures by type: %s; as the renderer's: %s\n", counts(byType).c_str(), counts(byFormat).c_str());
    std::string levelCounts;
    for (const auto &[n, files] : byLevels)
        levelCounts += text::format("%s%d: %zu", levelCounts.empty() ? "" : ", ", n, files);
    std::printf("textures by levels: %s (%zu with every level to 1 x 1)\n", levelCounts.c_str(), chains);
    std::printf("textures: %zu read, %zu levels, %zu bytes, %zu of DXT1 with one-bit alpha, %zu failed\n", read, levels,
                bytes, oneBit, failed);
    return failed ? 1 : 0;
}

const Commands kCommands("stlegacy",
                         {
                             {"spr", "<game folder> [file] [-q]",
                              "read every sprite table, then the program's loads of them, checking each texture and "
                              "name they use; with a file, that table",
                              cmdSpr},
                             {"maps", "<game folder> [map] [-q]",
                              "read every map: its description, start slots, settings and objects, each object's "
                              "definition found; with a map, that one",
                              cmdMaps},
                             {"models", "<game folder> [model] [-q]",
                              "read every model and chunk file, checking the textures, sprite nodes and emitters "
                              "they name and each object definition's model; with a model, its node tree",
                              cmdModels},
                             {"textures", "<game folder> [file] [-q]",
                              "read every DDS file as the renderer's texture: its type, format and levels, blocks "
                              "kept as they're stored; with a file's name, that one",
                              cmdTextures},
                         });

} // namespace
