// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy commands for the game's text-like data:
// db.pak, the object definitions, the XML, the C-like headers, config.cfg
// and the database's tables. Each reads every file of its kind, a line a
// file (-q: only the failures), then a summary; a line's hash is of what
// was read, so the output changes when a reader does, with nothing of the
// game's own text in it.

#include "common/fs.h"
#include "common/text.h"
#include "common/xml.h"
#include "devtools/tool.h"
#include "engines/stlegacy/formats/c_header.h"
#include "engines/stlegacy/formats/config.h"
#include "engines/stlegacy/formats/database.h"
#include "engines/stlegacy/formats/key_map.h"
#include "engines/stlegacy/formats/odf.h"
#include "engines/stlegacy/formats/pak.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/tools/listing.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace stl = reluva::stlegacy;
namespace text = reluva::text;
using namespace reluva::stlegacy::listing;

// Whether a loose file, read as the program reads one, gives an entry
// byte for byte: its text, its records' offsets and its includes.
bool rebuilds(const stl::Pak &pak, const stl::PakEntry &entry, const stl::OdfFile &loose) {
    if (loose.text.size() != entry.textSize || loose.text.compare(0, loose.text.size() - 1, pak.text(entry)) != 0)
        return false;
    if (loose.offsets.size() != entry.records.size())
        return false;
    for (size_t i = 0; i < loose.offsets.size(); ++i)
        if (loose.offsets[i].first != entry.records[i].keyOffset ||
            loose.offsets[i].second != entry.records[i].valueOffset)
            return false;
    // The builder drops the includes it can't find.
    std::vector<std::string> found;
    for (const std::string &inc : loose.includes)
        if (pak.find(inc) >= 0)
            found.push_back(inc);
    if (found.size() != entry.includes.size())
        return false;
    for (size_t i = 0; i < found.size(); ++i)
        if (!text::equalsIgnoreCase(found[i], pak.entries()[entry.includes[i]].name))
            return false;
    return true;
}

// db.pak's entries, each checked against the loose file it was made from.
int cmdPak(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "pak <game folder> [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    const stl::Pak *pak = files.pak();
    if (!pak) {
        std::printf("pak: no db.pak\n");
        return 1;
    }
    size_t records = 0;
    size_t includes = 0;
    size_t rebuilt = 0;
    size_t differ = 0;
    size_t packedOnly = 0;
    size_t foreignOwners = 0;
    std::map<std::string, int> names;
    for (size_t i = 0; i < pak->entries().size(); ++i) {
        const stl::PakEntry &e = pak->entries()[i];
        records += e.records.size();
        includes += e.includes.size();
        ++names[text::toLower(e.name)];
        Hash h;
        h.add(e.name);
        h.add(pak->text(e));
        for (const stl::PakRecord &r : e.records) {
            foreignOwners += r.owner != i;
            h.add(pak->key(r));
            h.add(pak->value(r));
        }
        for (const uint32_t inc : e.includes)
            h.add(inc);
        std::string match = "pak only";
        const std::vector<std::string> loose = files.findItems(e.name);
        if (loose.empty())
            ++packedOnly;
        for (const std::string &path : loose) {
            std::vector<uint8_t> data;
            stl::OdfFile odf;
            if (!files.read(path, data) && !stl::parseOdf(asText(data), odf) && rebuilds(*pak, e, odf)) {
                match = "made from " + path;
                break;
            }
            match = "differs from " + path;
        }
        if (match.rfind("made", 0) == 0)
            ++rebuilt;
        else if (!loose.empty())
            ++differ;
        report(opt, std::to_string(i) + " " + e.name,
               text::format("%zu records, %zu includes, %u bytes, %s, hash %s", e.records.size(), e.includes.size(),
                            e.textSize, match.c_str(), h.hex().c_str()),
               false);
    }
    size_t twice = 0;
    for (const auto &[name, n] : names)
        twice += n > 1;
    std::printf("pak: %zu entries, %zu records, %zu includes; %zu names packed more than once, %zu records "
                "owned by another entry; %zu made from their loose files, %zu differing, %zu with none\n",
                pak->entries().size(), records, includes, twice, foreignOwners, rebuilt, differ, packedOnly);
    return 0;
}

// What a value looks like, for the counts of the kinds the game uses: a
// trailing `//` comment and `;` aren't counted in it.
const char *valueKind(std::string_view raw) {
    std::string v = text::trim(raw);
    const size_t comment = v.find("//");
    if (comment != std::string::npos)
        v = text::trim(v.substr(0, comment));
    if (!v.empty() && v.back() == ';')
        v = text::trim(v.substr(0, v.size() - 1));
    if (v.empty())
        return "empty";
    if (v[0] == '"')
        return std::count(v.begin(), v.end(), '"') > 2 ? "strings" : "string";
    if (v.find_first_not_of("+-0123456789") == std::string::npos)
        return "integer";
    float f[4];
    if (stl::odfReals(v, f, 3, true) == 3)
        return "x,y,z";
    if (v.find_first_not_of("+-0123456789.eEfF \t") != std::string::npos)
        return "other";
    switch (stl::odfReals(v, f, 4, false)) {
    case 1:
        return "real";
    case 2:
        return "two numbers";
    case 3:
        return "three numbers";
    case 4:
        return "four or more numbers";
    default:
        return "other";
    }
}

// Every object definition read by name as the program reads it, then every
// loose file in ODF syntax read on its own; or, given a name, that object's
// records.
int cmdOdf(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "odf <game folder> [name] [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    if (opt.name) {
        stl::OdfObject obj;
        if (Error err = files.readOdf(opt.name, obj)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        std::printf("%s, from %s\n", opt.name, obj.fromPak ? "db.pak" : "loose files");
        for (const std::string &f : obj.files)
            std::printf("  read %s\n", f.c_str());
        for (const std::string &m : obj.missing)
            std::printf("  include not found: %s\n", m.c_str());
        for (const std::string &c : obj.cycles)
            std::printf("  include passed over, as it's being read already: %s\n", c.c_str());
        for (const stl::OdfRecord &r : obj.table.records())
            std::printf("%s = %s\n", r.key.c_str(), text::trim(r.value).c_str());
        return 0;
    }
    // Every name the program could open: the pak's, and each loose .odf the item cache finds.
    std::vector<std::string> objects;
    std::unordered_set<std::string> seen;
    if (files.pak())
        for (const stl::PakEntry &e : files.pak()->entries())
            if (seen.insert(text::toLower(e.name)).second)
                objects.push_back(e.name);
    std::vector<std::string> loose;
    for (const std::string &f : files.files()) {
        const bool odf = text::hasSuffixIgnoreCase(f, ".odf");
        const bool gui = text::equalsIgnoreCase(folderOf(f), "misc") && text::hasSuffixIgnoreCase(f, ".cfg");
        if (odf || gui)
            loose.push_back(f);
        if (odf && files.findItem(baseName(f)) && seen.insert(text::toLower(baseName(f))).second)
            objects.push_back(baseName(f));
    }
    // Each read twice: as the program does, then as it would with
    // g_bUsePackFile 0, from the loose files alone.
    size_t fromPak = 0;
    size_t keys = 0;
    size_t missing = 0;
    size_t cycles = 0;
    size_t failed = 0;
    size_t same = 0;
    size_t differ = 0;
    size_t looseOnlyFailed = 0;
    stl::GameFiles looseFiles = files;
    looseFiles.setUsesPak(false);
    for (const std::string &name : objects) {
        stl::OdfObject obj;
        if (Error err = files.readOdf(name, obj)) {
            ++failed;
            report(opt, name, err.message, true);
            continue;
        }
        Hash h;
        for (const stl::OdfRecord &r : obj.table.records()) {
            h.add(r.key);
            h.add(r.value);
        }
        fromPak += obj.fromPak;
        keys += obj.table.records().size();
        std::string line = text::format("%s, %zu files, %zu keys", obj.fromPak ? "db.pak" : "loose", obj.files.size(),
                                        obj.table.records().size());
        stl::OdfObject loose;
        if (looseFiles.readOdf(name, loose)) {
            ++looseOnlyFailed;
            line += ", no loose file";
        } else {
            missing += loose.missing.size();
            cycles += loose.cycles.size();
            const bool equal =
                loose.table.records().size() == obj.table.records().size() &&
                std::equal(loose.table.records().begin(), loose.table.records().end(), obj.table.records().begin(),
                           [](const auto &a, const auto &b) { return a.key == b.key && a.value == b.value; });
            ++(equal ? same : differ);
            line += equal ? ", the same from the loose files" : ", not the same from the loose files";
            if (!loose.missing.empty())
                line += text::format(" (%zu includes not found)", loose.missing.size());
            if (!loose.cycles.empty())
                line += text::format(" (%zu includes of itself)", loose.cycles.size());
        }
        report(opt, name, line + ", hash " + h.hex(), false);
    }
    const std::string objectSummary =
        text::format("%zu objects read (%zu from db.pak), %zu keys, %zu failed; from the loose files alone %zu the "
                     "same, %zu not, %zu not there, %zu includes not found, %zu of themselves",
                     objects.size() - failed, fromPak, keys, failed, same, differ, looseOnlyFailed, missing, cycles);
    size_t looseFailed = 0;
    size_t looseRecords = 0;
    size_t looseIncludes = 0;
    size_t cfgs = 0;
    std::map<std::string, size_t> kinds;
    for (const std::string &path : loose) {
        std::vector<uint8_t> data;
        stl::OdfFile odf;
        Error err = files.read(path, data);
        if (!err)
            err = stl::parseOdf(asText(data), odf);
        if (err) {
            ++looseFailed;
            report(opt, path, err.message, true);
            continue;
        }
        cfgs += text::hasSuffixIgnoreCase(path, ".cfg");
        looseRecords += odf.records.size();
        looseIncludes += odf.includes.size();
        Hash h;
        h.add(odf.text);
        for (const stl::OdfRecord &r : odf.records)
            if (r.key.rfind("/", 0) != 0)
                ++kinds[valueKind(r.value)];
        report(opt, path,
               text::format("%zu records, %zu includes, hash %s", odf.records.size(), odf.includes.size(),
                            h.hex().c_str()),
               false);
    }
    std::string census;
    for (const auto &[kind, n] : kinds)
        census += text::format("%s%s %zu", census.empty() ? "" : ", ", kind.c_str(), n);
    std::printf("odf values, but for keys starting '/': %s\n", census.c_str());
    std::printf("odf: %s; %zu files read (%zu .odf, %zu .cfg), %zu records, %zu includes, %zu failed\n",
                objectSummary.c_str(), loose.size() - looseFailed, loose.size() - looseFailed - cfgs, cfgs,
                looseRecords, looseIncludes, looseFailed);
    return failed || looseFailed ? 1 : 0;
}

struct XmlCounts {
    size_t elements = 0;
    size_t attributes = 0;
    int depth = 0;
};

void walk(const reluva::xml::Element &e, int depth, XmlCounts &counts, Hash &h) {
    ++counts.elements;
    counts.attributes += e.attributes.size();
    counts.depth = std::max(counts.depth, depth);
    h.add(e.name);
    for (const reluva::xml::Attribute &a : e.attributes) {
        h.add(a.name);
        h.add(a.value);
    }
    h.add(e.text);
    h.add(e.children.size());
    for (const reluva::xml::Element &c : e.children)
        walk(c, depth + 1, counts, h);
}

// Every XML file in the install; undeclared ones taken as Windows-1252, the
// code page the program's text is in.
int cmdXml(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "xml <game folder> [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    size_t read = 0;
    size_t failed = 0;
    size_t elements = 0;
    size_t declared = 0;
    std::map<std::string, size_t> roots;
    reluva::xml::ReadOptions options;
    options.defaultEncoding = "windows-1252";
    for (const std::string &path : files.files()) {
        if (!text::hasSuffixIgnoreCase(path, ".xml"))
            continue;
        std::vector<uint8_t> data;
        reluva::xml::Document doc;
        Error err = files.read(path, data);
        if (!err)
            err = reluva::xml::read(asText(data), doc, options);
        if (err) {
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        ++read;
        XmlCounts counts;
        Hash h;
        walk(doc.root, 1, counts, h);
        elements += counts.elements;
        declared += !doc.encoding.empty();
        ++roots[doc.root.name];
        report(opt, path,
               text::format("root %s, %zu elements, %zu attributes, %d deep, %s, hash %s", doc.root.name.c_str(),
                            counts.elements, counts.attributes, counts.depth,
                            doc.encoding.empty() ? "no encoding given" : doc.encoding.c_str(), h.hex().c_str()),
               false);
    }
    std::printf("xml: %zu read (%zu declaring their encoding), %zu roots of %zu names, %zu elements, %zu failed\n",
                read, declared, read, roots.size(), elements, failed);
    return failed ? 1 : 0;
}

// What the C-like headers declare: IParser's files, then the database's
// class headers.
int cmdHeaders(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "headers <game folder> [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    size_t declarations = 0;
    size_t classes = 0;
    size_t missing = 0;
    size_t warnings = 0;
    size_t failed = 0;
    size_t parsed = 0;
    size_t dbHeaders = 0;
    for (const std::string &path : files.files()) {
        const std::string folder = folderOf(path);
        const bool db = text::equalsIgnoreCase(folder, "DbHdrs") && text::hasSuffixIgnoreCase(path, ".h");
        const bool declared =
            !db &&
            (text::hasSuffixIgnoreCase(path, ".h") || text::hasSuffixIgnoreCase(path, ".aip") ||
             text::hasSuffixIgnoreCase(path, ".frm") || text::equalsIgnoreCase(path, "AI/strategic_AI_config.txt"));
        if (!db && !declared)
            continue;
        std::vector<uint8_t> data;
        if (Error err = files.read(path, data)) {
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        Hash h;
        if (db) {
            stl::DbHeader header;
            if (Error err = stl::parseDbHeader(asText(data), header)) {
                ++failed;
                report(opt, path, err.message, true);
                continue;
            }
            ++dbHeaders;
            size_t members = 0;
            for (const stl::DbClass &c : header.classes) {
                h.add(c.name);
                h.add(c.parent);
                for (const stl::DbMember &m : c.members) {
                    h.add(m.type);
                    h.add(m.name);
                    h.add(m.user);
                }
                members += c.members.size();
            }
            for (const stl::DbEnum &e : header.enums) {
                h.add(e.name);
                for (const std::string &v : e.values)
                    h.add(v);
            }
            classes += header.classes.size();
            report(opt, path,
                   text::format("%zu classes, %zu members, %zu enums, %zu includes (the program has none of them), "
                                "hash %s",
                                header.classes.size(), members, header.enums.size(), header.includes.size(),
                                h.hex().c_str()),
                   false);
            continue;
        }
        // An include is the including file's folder's, in any case.
        const stl::CIncludeReader include = [&](std::string_view name) -> std::optional<std::string> {
            std::vector<uint8_t> inc;
            const std::string rel = folder == "." ? std::string(name) : folder + "/" + std::string(name);
            if (files.read(rel, inc))
                return std::nullopt;
            return std::string(asText(inc));
        };
        stl::CDeclarations decl;
        if (Error err = stl::parseCDeclarations(asText(data), include, decl)) {
            ++failed;
            report(opt, path, err.message, true);
            continue;
        }
        ++parsed;
        size_t integers = 0;
        size_t reals = 0;
        size_t strings = 0;
        size_t arrays = 0;
        for (const stl::CVariable &v : decl.variables) {
            h.add(v.declared.type);
            h.add(v.declared.name);
            h.add(uint64_t(v.count));
            arrays += v.count > 0;
            for (const stl::CValue &value : v.values) {
                h.add(uint64_t(value.type));
                h.add(value.type == stl::CValue::Type::kString ? value.string
                                                               : text::format("%d %.17g", value.integer, value.real));
            }
            if (v.count == 0 && !v.values.empty()) {
                const stl::CValue::Type t = v.values[0].type;
                integers += t == stl::CValue::Type::kInteger;
                reals += t == stl::CValue::Type::kReal;
                strings += t == stl::CValue::Type::kString;
            }
        }
        for (const auto &[name, value] : decl.defines) {
            h.add(name);
            h.add(value.type == stl::CValue::Type::kString ? value.string : text::format("%.17g", value.number()));
        }
        for (const std::string &w : decl.warnings)
            h.add(w);
        declarations += decl.variables.size();
        missing += decl.missing.size();
        warnings += decl.warnings.size();
        report(opt, path,
               text::format("%zu variables (%zu integers, %zu reals, %zu strings, %zu arrays of structs), %zu "
                            "structs, %zu defines, %zu includes, %zu not found, %zu names not declared, hash %s",
                            decl.variables.size(), integers, reals, strings, arrays, decl.structs.size(),
                            decl.defines.size(), decl.includes.size(), decl.missing.size(), decl.warnings.size(),
                            h.hex().c_str()),
               false);
    }
    std::printf("headers: %zu read as declarations (%zu variables, %zu includes not found, %zu names not declared), "
                "%zu class headers (%zu classes), %zu failed\n",
                parsed, declarations, missing, warnings, dbHeaders, classes, failed);
    return failed ? 1 : 0;
}

// config.cfg and myconfig.cfg, as LConfig reads them.
int cmdConfig(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "config <game folder> [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    size_t found = 0;
    size_t unread = 0;
    for (const char *name : {"config.cfg", "myconfig.cfg"}) {
        const std::optional<std::string> path = files.findByName(name);
        if (!path) {
            report(opt, name, "not in the install", false);
            continue;
        }
        std::vector<uint8_t> data;
        if (Error err = files.read(*path, data)) {
            report(opt, *path, err.message, true);
            return 1;
        }
        ++found;
        const stl::ConfigFile config = stl::parseConfig(asText(data));
        std::map<stl::ConfigStatement::Kind, size_t> kinds;
        size_t integers = 0;
        size_t reals = 0;
        Hash h;
        for (const stl::ConfigStatement &s : config.statements) {
            ++kinds[s.kind];
            integers += s.number && s.integer;
            reals += s.number && !s.integer;
            h.add(uint64_t(s.kind));
            h.add(s.name);
            h.add(s.value);
            h.add(s.handler);
        }
        unread += config.unread.size();
        report(opt, *path,
               text::format("%zu settings (%zu integers, %zu reals), %zu += and *=, %zu handlers, %zu includes, %zu "
                            "lines not read, hash %s",
                            kinds[stl::ConfigStatement::Kind::kSet], integers, reals,
                            kinds[stl::ConfigStatement::Kind::kAdd] + kinds[stl::ConfigStatement::Kind::kMultiply],
                            kinds[stl::ConfigStatement::Kind::kHandler], kinds[stl::ConfigStatement::Kind::kInclude],
                            config.unread.size(), h.hex().c_str()),
               config.unread.size() > 0);
    }
    std::printf("config: %zu read, %zu lines not read; db.pak %s\n", found, unread,
                files.usesPak() ? "used"
                : files.pak()   ? "there but not used"
                                : "not there");
    return unread ? 1 : 0;
}

// The key maps the program reads, user.map when there is one, else
// input.map (0x4cc010): their bindings, and the keyboard's names Reluva
// has no key for.
int cmdKeys(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "keys <game folder> [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    size_t found = 0;
    size_t unread = 0;
    for (const char *name : {"user.map", "input.map"}) {
        const std::optional<std::string> path = files.findByName(name);
        if (!path) {
            report(opt, name, "not in the install", false);
            continue;
        }
        std::vector<uint8_t> data;
        if (Error err = files.read(*path, data)) {
            report(opt, *path, err.message, true);
            return 1;
        }
        ++found;
        const stl::KeyMap map = stl::parseKeyMap(asText(data));
        std::set<std::string> channels;
        std::map<std::string, size_t> devices;
        size_t inputs = 0;
        size_t noKey = 0;
        Hash h;
        for (const stl::KeyBinding &b : map.bindings) {
            channels.insert(text::toLower(b.channel));
            h.add(b.channel);
            for (const stl::KeyInput &in : b.inputs) {
                ++inputs;
                ++devices[text::toLower(in.device)];
                noKey += text::equalsIgnoreCase(in.device, "keyboard") && !stl::keyMapKey(in.input);
                h.add(uint64_t(in.held));
                h.add(in.device);
                h.add(in.input);
            }
        }
        std::string byDevice;
        for (const auto &[device, n] : devices)
            byDevice += text::format("%s%zu %s", byDevice.empty() ? "" : ", ", n, device.c_str());
        unread += map.unread.size();
        report(opt, *path,
               text::format("%zu bindings of %zu channels, %zu inputs (%s), %zu keys Reluva has none for, %zu "
                            "lines not read, hash %s",
                            map.bindings.size(), channels.size(), inputs, byDevice.c_str(), noKey, map.unread.size(),
                            h.hex().c_str()),
               false);
    }
    std::printf("keys: %zu read, %zu lines not read\n", found, unread);
    return found ? 0 : 1;
}

// The tables in Db/, each against the class its rows are objects of: the
// program's LDatabaseTyped<DbSoundInfo> and the like, made for each.
const std::pair<const char *, const char *> kTables[] = {
    {"dbsound.csv", "DbSoundInfo"}, {"dbmusic.csv", "DbMusicInfo"}, {"dbsoundgroups.csv", "DbSoundGroupInfo"}};

int cmdTables(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "tables <game folder> [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    std::vector<stl::DbClass> classes;
    std::vector<stl::DbEnum> enums;
    for (const std::string &path : files.files()) {
        if (!text::equalsIgnoreCase(folderOf(path), "DbHdrs") || !text::hasSuffixIgnoreCase(path, ".h"))
            continue;
        std::vector<uint8_t> data;
        stl::DbHeader header;
        if (files.read(path, data) || stl::parseDbHeader(asText(data), header))
            continue; // the headers command says why
        classes.insert(classes.end(), header.classes.begin(), header.classes.end());
        enums.insert(enums.end(), header.enums.begin(), header.enums.end());
    }
    size_t failed = 0;
    size_t rows = 0;
    for (const auto &[table, className] : kTables) {
        const std::optional<std::string> path = files.findByName(table);
        const stl::DbClass *cls = nullptr;
        for (const stl::DbClass &c : classes)
            cls = c.name == className ? &c : cls;
        std::vector<uint8_t> data;
        if (!path || !cls || files.read(*path, data)) {
            ++failed;
            report(opt, table, !path ? "not in the install" : "its class isn't declared", true);
            continue;
        }
        const stl::DbTable t = stl::parseDbTable(asText(data));
        std::vector<const stl::DbMember *> columns;
        for (const stl::DbMember &m : cls->members)
            if (!m.user)
                columns.push_back(&m);
        size_t wrongWidth = 0;
        size_t notFitting = 0;
        std::set<std::string> names;
        size_t twice = 0;
        Hash h;
        for (const stl::DbRow &r : t.rows) {
            twice += !names.insert(text::toLower(r.name)).second;
            wrongWidth += r.fields.size() != columns.size();
            h.add(r.name);
            for (size_t i = 0; i < r.fields.size(); ++i) {
                h.add(r.fields[i]);
                if (i < columns.size() && !stl::dbFieldFits(r.fields[i], *columns[i], enums))
                    ++notFitting;
            }
        }
        rows += t.rows.size();
        const bool bad = wrongWidth || notFitting || twice;
        failed += bad;
        report(opt, *path,
               text::format("%zu rows of %s (%zu columns), %zu of another width, %zu fields not of their member's "
                            "type, %zu names twice, hash %s",
                            t.rows.size(), className, cls->columns(), wrongWidth, notFitting, twice, h.hex().c_str()),
               bad);
    }
    std::printf("tables: %zu read, %zu rows, %zu failed\n", std::size(kTables) - failed, rows, failed);
    return failed ? 1 : 0;
}

const Commands kCommands(
    "stlegacy",
    {
        {"pak", "<game folder> [-q]",
         "db.pak's entries, each checked against the loose file it was made from, byte for byte", cmdPak},
        {"odf", "<game folder> [name] [-q]",
         "read every object definition by name as the program does (db.pak over the loose files), then every loose "
         "file in ODF syntax; with a name, that object's records",
         cmdOdf},
        {"xml", "<game folder> [-q]", "read every XML file", cmdXml},
        {"headers", "<game folder> [-q]",
         "read the C-like headers: the configuration's declarations and the database's classes", cmdHeaders},
        {"config", "<game folder> [-q]", "read config.cfg and myconfig.cfg, and say whether db.pak is used", cmdConfig},
        {"keys", "<game folder> [-q]", "read user.map and input.map, the keys' bindings", cmdKeys},
        {"tables", "<game folder> [-q]", "read the database's tables, each against its class", cmdTables},
    });

} // namespace
