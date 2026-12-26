// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for the game's binary and
// graphic data: the sprite tables and the maps. Each reads every file of
// its kind, a line a file (-q: only the failures), then summary lines
// that name nothing of the game's; given a file, it shows that one.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/formats/sol.h"
#include "engines/stlegacy/formats/sprite_table.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/tools/listing.h"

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
                         });

} // namespace
