// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that decodes every file of an install in
// the formats Reluva reads: each GFF, 2DA, talk table, texture, TXI,
// model, walkmesh, layout and visibility file, compiled script and
// nwscript.nss, in the archives and loose.

#include "common/fs.h"
#include "common/md5.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/bwm.h"
#include "engines/odyssey/formats/dlg.h"
#include "engines/odyssey/formats/jrl.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/lyt.h"
#include "engines/odyssey/formats/mdl.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/nwscript.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/tpc.h"
#include "engines/odyssey/formats/txi.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/formats/vis.h"
#include "engines/odyssey/formats/text.h"
#include "engines/odyssey/tools/checks.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::Md5;
namespace odyssey = reluva::odyssey;
namespace stdfs = std::filesystem;
using odyssey::tools::GFFCheck;
using odyssey::tools::InstallArchive;
using odyssey::tools::TableCounts;
using odyssey::tools::TalkTableCounts;

constexpr uint16_t kTwoDAType = 2017;
constexpr uint16_t kTLKType = 2018;
constexpr uint16_t kTGAType = 3;
constexpr uint16_t kTXIType = 2022;
constexpr uint16_t kTPCType = 3007;
constexpr uint16_t kMDLType = 2002;
constexpr uint16_t kMDXType = 3008;
constexpr uint16_t kWOKType = 2016;
constexpr uint16_t kDWKType = 2052;
constexpr uint16_t kPWKType = 2053;
constexpr uint16_t kLYTType = 3000;
constexpr uint16_t kVISType = 3001;
constexpr uint16_t kNSSType = 2009;
constexpr uint16_t kNCSType = 2010;

using Quat = std::array<double, 4>; // w, x, y, z
using Vec = std::array<double, 3>;

Quat times(const Quat &a, const Quat &b) {
    return {
        a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3], a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
        a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1], a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0]};
}

Vec turned(const Quat &q, const Vec &v) {
    const Quat r = times(times(q, {0, v[0], v[1], v[2]}), {q[0], -q[1], -q[2], -q[3]});
    return {r[1], r[2], r[3]};
}

// Of a skin's slots, those whose bind is what the nodes' rest places give:
// the bone's place in the model undone, after the mesh's.
size_t bindsMatchingRest(const odyssey::Model &m, size_t mesh) {
    const std::vector<odyssey::MDLNode> &nodes = m.nodes();
    std::vector<Quat> turn(nodes.size());
    std::vector<Vec> place(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
        const auto &o = nodes[i].orientation;
        const auto &p = nodes[i].position;
        const Quat q{o[0], o[1], o[2], o[3]};
        if (nodes[i].parent < 0) {
            turn[i] = q;
            place[i] = {p[0], p[1], p[2]};
            continue;
        }
        const size_t up = size_t(nodes[i].parent);
        turn[i] = times(turn[up], q);
        const Vec r = turned(turn[up], {p[0], p[1], p[2]});
        place[i] = {place[up][0] + r[0], place[up][1] + r[1], place[up][2] + r[2]};
    }
    const odyssey::MDLMesh &skin = *nodes[mesh].mesh;
    size_t matching = 0;
    for (size_t s = 0; s < skin.slotNodes.size(); ++s) {
        const uint16_t bone = skin.slotNodes[s];
        if (bone >= nodes.size())
            continue;
        const Quat undo{turn[bone][0], -turn[bone][1], -turn[bone][2], -turn[bone][3]};
        const Quat q = times(undo, turn[mesh]);
        const Vec t = turned(
            undo, {place[mesh][0] - place[bone][0], place[mesh][1] - place[bone][1], place[mesh][2] - place[bone][2]});
        // A quaternion and its negative are the same turn.
        double same = 0;
        double negated = 0;
        double moved = 0;
        for (size_t k = 0; k < 4; ++k) {
            same = std::max(same, std::fabs(q[k] - skin.slotTurns[s][k]));
            negated = std::max(negated, std::fabs(q[k] + skin.slotTurns[s][k]));
        }
        for (size_t k = 0; k < 3; ++k)
            moved = std::max(moved, std::fabs(t[k] - skin.slotMoves[s][k]));
        matching += std::min(same, negated) < 1e-3 && moved < 1e-3;
    }
    return matching;
}

class FormatsCheck {
public:
    explicit FormatsCheck(bool hash) : _hash(hash) {}

    // A file or resource's bytes, decoded if it's of a format Reluva reads:
    // a GFF by its signature, as gff-check finds one; a 2DA or a talk table
    // by its type.
    void decode(const std::string &name, uint16_t type, const std::vector<uint8_t> &data) {
        if (odyssey::isGFF(data.data(), data.size())) {
            if (!_gff.check(name, data))
                return;
            if (_hash)
                hashText(_gffMd5, name, odyssey::gffText(_gff.tree()));
            if (_gff.tree().kind() == "DLG ")
                readDialog(name);
            else if (_gff.tree().kind() == "JRL ")
                readJournal(name);
        } else if (type == kTwoDAType) {
            odyssey::TwoDA table;
            if (Error err = table.parse(data)) {
                ++_tables.failed;
                _failures.push_back(name + ": " + err.message);
                return;
            }
            const std::string resref = name.substr(name.rfind('/') + 1);
            _tables.add(table, reluva::text::toLower(resref.substr(0, resref.find('.'))));
            if (_hash)
                hashText(_twoDAMd5, name, odyssey::twoDAText(table));
        } else if (type == kTLKType) {
            odyssey::TalkTable tlk;
            if (Error err = tlk.load(data)) {
                _failures.push_back(name + ": " + err.message);
                return;
            }
            const TalkTableCounts counts(tlk);
            ++_talkTables;
            _strings += counts.strings;
            _withText += counts.withText;
            _withSound += counts.withSound;
            if (_hash) {
                std::string text =
                    "language " + std::to_string(tlk.language()) + ", " + std::to_string(tlk.size()) + " strings\n";
                for (uint32_t i = 0; i < tlk.size(); ++i)
                    text += odyssey::talkEntryText(std::to_string(i), tlk.entry(i));
                hashText(_tlkMd5, name, text);
            }
        } else if (type == kTPCType) {
            texture(name, data);
        } else if (type == kTGAType) {
            reluva::image::Image picture;
            if (Error err = reluva::image::decode(data, picture)) {
                _failures.push_back(name + ": " + err.message);
                return;
            }
            ++_pictures;
            if (_hash)
                hashPixels(_tgaMd5, name, picture);
        } else if (type == kMDLType || type == kMDXType) {
            // A model needs both its files: the MDX is in the same BIF, or in
            // the RIM of the same name with `dx` added, after it (mdl.md).
            const std::string resref = reluva::text::toLower(name.substr(name.rfind('/') + 1));
            const std::string key = resref.substr(0, resref.find('.'));
            auto &mine = type == kMDLType ? _mdl : _mdx;
            auto &other = type == kMDLType ? _mdx : _mdl;
            if (const auto it = other.find(key); it != other.end()) {
                const Pending found = std::move(it->second);
                other.erase(it);
                if (type == kMDLType)
                    model(name, data, found.bytes);
                else
                    model(found.name, found.bytes, data);
            } else {
                mine[key] = {name, data};
            }
        } else if (type == kWOKType || type == kPWKType || type == kDWKType) {
            odyssey::Walkmesh walkmesh;
            if (Error err = walkmesh.load(data)) {
                _failures.push_back(name + ": " + err.message);
                return;
            }
            ++_walkmeshes[type == kWOKType ? "wok" : type == kPWKType ? "pwk" : "dwk"];
            _walkFaces += walkmesh.faces.size();
            _walkEdges += walkmesh.edges.size();
        } else if (type == kLYTType) {
            odyssey::Layout layout;
            if (Error err = layout.parse(text(data))) {
                _failures.push_back(name + ": " + err.message);
                return;
            }
            ++_layouts;
            _rooms += layout.rooms.size();
            _tracks += layout.tracks.size();
            _obstacles += layout.obstacles.size();
            _doorHooks += layout.doorHooks.size();
        } else if (type == kVISType) {
            const odyssey::Visibility vis(text(data));
            ++_visFiles;
            _visRooms += vis.rooms.size();
            for (const auto &room : vis.rooms)
                _visSeen += room.sees.size();
        } else if (type == kNCSType) {
            script(name, data);
        } else if (type == kNSSType && resrefOf(name) == "nwscript") {
            if (Error err = _nwscript.parse(text(data))) {
                _failures.push_back(name + ": " + err.message);
                return;
            }
            ++_nwscriptFiles;
        } else if (type == kTXIType) {
            ++_txiFiles;
            _txiLines +=
                odyssey::TXI(std::string_view(reinterpret_cast<const char *>(data.data()), data.size())).lines().size();
        } else {
            ++_others;
        }
    }

    static std::string_view text(const std::vector<uint8_t> &data) {
        return {reinterpret_cast<const char *>(data.data()), data.size()};
    }

    static std::string resrefOf(const std::string &name) {
        const std::string resref = reluva::text::toLower(name.substr(name.rfind('/') + 1));
        return resref.substr(0, resref.find('.'));
    }

    // A compiled script, decoded to its last instruction.
    void script(const std::string &name, const std::vector<uint8_t> &data) {
        odyssey::NCSScript ncs;
        if (Error err = ncs.parse(data)) {
            _failures.push_back(name + ": " + err.message);
            return;
        }
        ++_scripts;
        _instructions += ncs.instructions().size();
        _scriptSizeFieldsOff += ncs.sizeField() != data.size();
        for (const odyssey::NCSInstruction &in : ncs.instructions())
            if (in.op == odyssey::NCSOp::kAction)
                ++_calls[{in.value, in.count}];
            else if (in.op == odyssey::NCSOp::kStoreState)
                ++_heldActions;
        if (_hash)
            hashText(_ncsMd5, name, odyssey::disassemble(ncs));
    }

    // The scripts' routine calls, against nwscript.nss's declarations.
    void printCalls() const {
        size_t calls = 0;
        size_t whole = 0;
        size_t defaulted = 0;
        std::set<int32_t> routines;
        for (const auto &[call, n] : _calls) {
            calls += n;
            routines.insert(call.first);
            const odyssey::NWScriptRoutine *r = _nwscript.routine(size_t(call.first));
            if (!r)
                continue;
            const size_t args = size_t(call.second);
            whole += args == r->parameters.size() ? n : 0;
            defaulted += args >= r->required() && args < r->parameters.size() ? n : 0;
        }
        const size_t fitting = calls - whole - defaulted;
        std::printf("ncs: %zu scripts, %zu instructions, %zu routine calls of %zu routines, %zu actions held, %zu "
                    "size fields not the file's%s\n",
                    _scripts, _instructions, calls, routines.size(), _heldActions, _scriptSizeFieldsOff,
                    _hash ? ("; md5 " + Md5(_ncsMd5).hexDigest()).c_str() : "");
        std::printf("nss: %zu nwscript.nss read, %zu routines, %zu constants; of the calls, %zu give every "
                    "parameter, %zu leave out defaults, %zu fit no declaration\n",
                    _nwscriptFiles, _nwscript.routines().size(), _nwscript.constants().size(), whole, defaulted,
                    fitting);
    }

    // An MDL and its MDX, read.
    void model(const std::string &name, const std::vector<uint8_t> &mdl, const std::vector<uint8_t> &mdx) {
        odyssey::Model m;
        if (Error err = m.load(mdl, mdx)) {
            _failures.push_back(name + ": " + err.message);
            return;
        }
        ++_models;
        _modelNodes += m.nodes().size();
        _animations += m.animations().size();
        std::string text = m.name() + " " + m.supermodel() + "\n";
        for (const odyssey::MDLNode &n : m.nodes()) {
            text += n.name + " " + std::to_string(n.flags) + " " + std::to_string(n.controllers.size()) + "\n";
            if (!n.mesh)
                continue;
            ++_meshes;
            _faces += n.mesh->faces.size();
            if (n.flags & odyssey::kMDLSkin) {
                _skinBones += n.mesh->slotNodes.size();
                _skinBonesAtRest += bindsMatchingRest(m, size_t(&n - m.nodes().data()));
                ++_skins;
                _skinsPast16 += n.mesh->slotNodes.size() > 16;
                for (const auto &bones : n.mesh->bones)
                    for (const int8_t b : bones)
                        if (b >= 0 &&
                            (size_t(b) >= n.mesh->slotNodes.size() || n.mesh->slotNodes[size_t(b)] >= m.nodes().size()))
                            ++_skinSlotsUnfilled;
            }
            text += n.mesh->texture + " " + n.mesh->lightmap + " " + std::to_string(n.mesh->faces.size()) + " " +
                    std::to_string(n.mesh->positions.size()) + "\n";
            if (_hash)
                for (const auto &p : n.mesh->positions)
                    _modelMd5.update(p.data(), sizeof(p));
        }
        for (const odyssey::MDLAnimation &a : m.animations()) {
            _animationNodes += a.nodes.size();
            for (const odyssey::MDLNode &n : a.nodes)
                for (const odyssey::MDLController &c : n.controllers)
                    for (const uint32_t bits : c.raw) {
                        ++_packed;
                        if (odyssey::unpackOrientation(bits)[3] == 0)
                            ++_packedLong;
                    }
            text += a.name + " " + std::to_string(a.nodes.size()) + " " + std::to_string(a.events.size()) + "\n";
        }
        if (_hash)
            hashText(_modelMd5, name, text);
    }

    // What's left once every file is read: a model whose MDX wasn't found
    // is read without one, which is right only if its MDL says it's empty.
    void finish() {
        for (const auto &[key, mdl] : _mdl)
            model(mdl.name, mdl.bytes, {});
        _mdl.clear();
        _lonelyMDX += _mdx.size();
        _mdx.clear();
    }

    // A TPC, every level of every layer decoded.
    void texture(const std::string &name, const std::vector<uint8_t> &data) {
        odyssey::TPC tpc;
        if (Error err = tpc.load(data)) {
            _failures.push_back(name + ": " + err.message);
            return;
        }
        ++_textures[odyssey::TPC::name(tpc.format())];
        if (tpc.cube())
            ++_cubes;
        else if (tpc.layers().size() > 1)
            ++_sheets;
        if (!tpc.text().empty()) {
            ++_texturesWithTXI;
            _txiLines += tpc.txi().lines().size();
        }
        reluva::image::Image level;
        for (size_t layer = 0; layer < tpc.layers().size(); ++layer)
            for (size_t l = 0; l < tpc.layers()[layer].size(); ++l) {
                if (Error err = tpc.decode(layer, l, level)) {
                    _failures.push_back(name + ": " + err.message);
                    return;
                }
                ++_levels;
                if (_hash)
                    hashPixels(_tpcMd5, name, level);
            }
    }

    void fail(const std::string &failure) { _failures.push_back(failure); }
    void countResource() { ++_resources; }
    void countFile() { ++_files; }

    // Prints the counts; false if anything failed.
    bool report(double seconds) const {
        std::printf("%-5s %6s %8s %9s %6s\n", "kind", "files", "structs", "fields", "same");
        size_t files = 0;
        size_t same = 0;
        for (const auto &[kind, c] : _gff.byKind()) {
            std::printf("%s %6zu %8zu %9zu %6zu\n", kind.c_str(), c.files, c.structs, c.fields, c.same);
            files += c.files;
            same += c.same;
        }
        const auto md5 = [&](const Md5 &m) { return _hash ? "; md5 " + Md5(m).hexDigest() : std::string(); };
        std::printf("gff: %zu files of %zu kinds, %zu structs, %zu fields, %zu written byte for byte%s\n", files,
                    _gff.byKind().size(), _gff.totals().structs, _gff.totals().fields, same, md5(_gffMd5).c_str());
        std::printf("2da: %d tables of %zu names, %llu rows, %llu columns, %llu cells%s\n", _tables.tables,
                    _tables.names.size(), static_cast<unsigned long long>(_tables.rows),
                    static_cast<unsigned long long>(_tables.columns), static_cast<unsigned long long>(_tables.cells),
                    md5(_twoDAMd5).c_str());
        std::printf("tlk: %d table%s, %llu strings, %llu with text, %llu with a sound%s\n", _talkTables,
                    _talkTables == 1 ? "" : "s", static_cast<unsigned long long>(_strings),
                    static_cast<unsigned long long>(_withText), static_cast<unsigned long long>(_withSound),
                    md5(_tlkMd5).c_str());
        std::string formats;
        size_t textures = 0;
        for (const auto &[format, n] : _textures) {
            formats += (formats.empty() ? "" : ", ") + std::to_string(n) + " " + format;
            textures += n;
        }
        std::printf("tpc: %zu textures (%s), %zu cube maps, %zu animated sheets, %zu levels decoded, %zu with a "
                    "TXI%s\n",
                    textures, formats.c_str(), _cubes, _sheets, _levels, _texturesWithTXI, md5(_tpcMd5).c_str());
        std::printf("tga: %zu pictures%s\n", _pictures, md5(_tgaMd5).c_str());
        std::printf("mdl: %zu models, %zu nodes, %zu meshes, %zu faces, %zu animations of %zu nodes; %zu MDX with no "
                    "MDL%s\n",
                    _models, _modelNodes, _meshes, _faces, _animations, _animationNodes, _lonelyMDX,
                    md5(_modelMd5).c_str());
        std::printf("mdl: %zu skins, %zu with more than 16 bones; %zu vertex bones with no node\n", _skins,
                    _skinsPast16, _skinSlotsUnfilled);
        std::printf("mdl: %zu skin bones, %zu with the bind their rest places give\n", _skinBones, _skinBonesAtRest);
        std::printf("mdl: %zu packed orientation keys, %zu of them with no room for w\n", _packed, _packedLong);
        std::printf("bwm: %zu WOK, %zu PWK, %zu DWK, %zu faces, %zu open edges\n", count(_walkmeshes, "wok"),
                    count(_walkmeshes, "pwk"), count(_walkmeshes, "dwk"), _walkFaces, _walkEdges);
        std::printf("lyt: %zu layouts, %zu rooms, %zu tracks, %zu obstacles, %zu door hooks\n", _layouts, _rooms,
                    _tracks, _obstacles, _doorHooks);
        std::printf("vis: %zu files, %zu rooms seeing %zu\n", _visFiles, _visRooms, _visSeen);
        std::printf("txi: %zu files, %zu keyword lines in them and the textures'\n", _txiFiles, _txiLines);
        std::printf(
            "dlg: %zu conversations, %zu entries, %zu replies, %zu starts, %zu links, %zu of them second ways\n",
            _dialogs, _entries, _replies, _starts, _links, _childLinks);
        std::printf(
            "jrl: %zu files, %zu quests, %zu entries, %zu of them ends; %zu conversations' lines name a quest\n",
            _journals, _quests, _questEntries, _questEnds, _questLines);
        printCalls();
        std::vector<std::string> failures = _failures;
        failures.insert(failures.end(), _gff.failures().begin(), _gff.failures().end());
        for (const std::string &f : failures)
            std::printf("failed: %s\n", f.c_str());
        std::printf("formats: %zu resources and %zu files, %zu GFF, %d 2DA, %d TLK, %zu TPC, %zu TGA, %zu TXI, "
                    "%zu MDL, %zu BWM, %zu LYT, %zu VIS, %zu NCS and %zu NSS decoded in %.1f s, %zu of other kinds; "
                    "%zu failures\n",
                    _resources, _files, files, _tables.tables, _talkTables, textures, _pictures, _txiFiles, _models,
                    count(_walkmeshes, "wok") + count(_walkmeshes, "pwk") + count(_walkmeshes, "dwk"), _layouts,
                    _visFiles, _scripts, _nwscriptFiles, seconds, _others, failures.size());
        return failures.empty();
    }

private:
    static size_t count(const std::map<std::string, size_t> &m, const char *key) {
        const auto it = m.find(key);
        return it == m.end() ? 0 : it->second;
    }

    static void hashPixels(Md5 &md5, const std::string &name, const reluva::image::Image &picture) {
        const std::string size = std::to_string(picture.w) + "x" + std::to_string(picture.h) + "\n";
        hashText(md5, name, size);
        md5.update(picture.rgba.data(), picture.rgba.size());
    }

    static void hashText(Md5 &md5, const std::string &name, const std::string &text) {
        md5.update(name.data(), name.size());
        md5.update("\n", 1);
        md5.update(text.data(), text.size());
    }

    bool _hash = false;
    void readDialog(const std::string &name) {
        odyssey::Dialog dialog;
        if (Error err = dialog.read(_gff.tree())) {
            _failures.push_back(name + ": " + err.message);
            return;
        }
        ++_dialogs;
        _entries += dialog.entries().size();
        _replies += dialog.replies().size();
        _starts += dialog.starts().size();
        for (const auto *nodes : {&dialog.entries(), &dialog.replies()})
            for (const odyssey::DialogNode &n : *nodes) {
                _links += n.links.size();
                _questLines += !n.quest.empty();
                for (const odyssey::DialogLink &l : n.links)
                    _childLinks += l.isChild;
            }
    }

    void readJournal(const std::string &name) {
        odyssey::Journal journal;
        if (Error err = journal.read(_gff.tree())) {
            _failures.push_back(name + ": " + err.message);
            return;
        }
        ++_journals;
        _quests += journal.quests().size();
        for (const odyssey::JournalQuest &q : journal.quests()) {
            _questEntries += q.entries.size();
            for (const odyssey::JournalEntry &e : q.entries)
                _questEnds += e.end;
        }
    }

    GFFCheck _gff;
    size_t _journals = 0;
    size_t _quests = 0;
    size_t _questEntries = 0;
    size_t _questEnds = 0;
    size_t _questLines = 0;
    size_t _dialogs = 0;
    size_t _entries = 0;
    size_t _replies = 0;
    size_t _starts = 0;
    size_t _links = 0;
    size_t _childLinks = 0;
    TableCounts _tables;
    int _talkTables = 0;
    uint64_t _strings = 0;
    uint64_t _withText = 0;
    uint64_t _withSound = 0;
    size_t _resources = 0;
    size_t _files = 0;
    size_t _others = 0;
    std::map<std::string, size_t> _textures; // by format
    size_t _cubes = 0;
    size_t _sheets = 0;
    size_t _levels = 0;
    size_t _texturesWithTXI = 0;
    size_t _pictures = 0;
    size_t _txiFiles = 0;
    size_t _txiLines = 0;
    Md5 _tpcMd5;
    struct Pending {
        std::string name;
        std::vector<uint8_t> bytes;
    };
    std::map<std::string, Pending> _mdl; // by resref, waiting for their MDX
    std::map<std::string, Pending> _mdx;
    size_t _models = 0;
    size_t _modelNodes = 0;
    size_t _meshes = 0;
    size_t _skins = 0;
    size_t _skinBones = 0;
    size_t _skinBonesAtRest = 0;
    size_t _skinsPast16 = 0;
    size_t _skinSlotsUnfilled = 0;
    size_t _faces = 0;
    size_t _animations = 0;
    size_t _animationNodes = 0;
    size_t _lonelyMDX = 0;
    size_t _packed = 0;
    size_t _packedLong = 0; // x, y and z at least unit length
    Md5 _modelMd5;
    std::map<std::string, size_t> _walkmeshes; // by kind
    size_t _walkFaces = 0;
    size_t _walkEdges = 0;
    size_t _layouts = 0;
    size_t _rooms = 0;
    size_t _tracks = 0;
    size_t _obstacles = 0;
    size_t _doorHooks = 0;
    size_t _visFiles = 0;
    size_t _visRooms = 0;
    size_t _visSeen = 0;
    size_t _scripts = 0;
    size_t _instructions = 0;
    size_t _heldActions = 0;
    size_t _scriptSizeFieldsOff = 0;
    std::map<std::pair<int32_t, int32_t>, size_t> _calls; // by routine and arguments
    Md5 _ncsMd5;
    odyssey::NWScript _nwscript;
    size_t _nwscriptFiles = 0;
    Md5 _tgaMd5;
    std::vector<std::string> _failures;
    Md5 _gffMd5;
    Md5 _twoDAMd5;
    Md5 _tlkMd5;
};

std::string relativeName(const stdfs::path &path, const stdfs::path &root) {
    return path.lexically_relative(root).generic_string();
}

void keyResources(const stdfs::path &root, const stdfs::path &path, FormatsCheck &check) {
    odyssey::KeyArchive key;
    if (Error err = key.open(path)) {
        check.fail(err.message);
        return;
    }
    std::vector<uint8_t> data;
    for (const odyssey::KeyFile::Resource &r : key.key().resources()) {
        check.countResource();
        const std::string name =
            relativeName(key.bifPath(r.bif()), root) + "/" + odyssey::resourceName(r.resref, r.type);
        if (Error err = key.read(r, data))
            check.fail(name + ": " + err.message);
        else
            check.decode(name, r.type, data);
    }
}

template<class A>
void archiveResources(const stdfs::path &root, const stdfs::path &path, FormatsCheck &check) {
    A archive;
    if (Error err = archive.open(path)) {
        check.fail(err.message);
        return;
    }
    std::vector<uint8_t> data;
    for (const typename A::Entry &e : archive.entries()) {
        check.countResource();
        const std::string name = relativeName(path, root) + "/" + odyssey::resourceName(e.resref, e.type);
        if (Error err = archive.read(e, data))
            check.fail(name + ": " + err.message);
        else
            check.decode(name, e.type, data);
    }
}

// A loose file, its type by its extension.
void looseFile(const stdfs::path &root, const stdfs::path &path, FormatsCheck &check) {
    check.countFile();
    const std::string name = relativeName(path, root);
    Bytes data;
    if (!readFile(path.string().c_str(), data)) {
        check.fail(name + ": can't be read");
        return;
    }
    std::string resref;
    uint16_t type = odyssey::kResourceTypeNone;
    if (!odyssey::parseResourceName(path.filename().string(), resref, type))
        type = odyssey::kResourceTypeNone;
    check.decode(name, type, data);
}

int cmdFormats(int argc, char **argv) {
    const bool hash = argc == 4 && std::strcmp(argv[3], "-hash") == 0;
    if (argc < 3 || argc > 4 || (argc == 4 && !hash)) {
        std::fprintf(stderr, "usage: reluva-tool odyssey formats <game folder> [-hash]\n");
        return 2;
    }
    const auto started = std::chrono::steady_clock::now();
    const stdfs::path root = argv[2];
    FormatsCheck check(hash);
    const std::vector<InstallArchive> archives = odyssey::tools::installArchives(root);
    if (archives.empty() || archives[0].kind != InstallArchive::Kind::kKey)
        check.fail(std::string(argv[2]) + " has no chitin.key");
    for (const InstallArchive &a : archives) {
        switch (a.kind) {
        case InstallArchive::Kind::kKey:
            keyResources(root, a.path, check);
            break;
        case InstallArchive::Kind::kERF:
            archiveResources<odyssey::ERFArchive>(root, a.path, check);
            break;
        case InstallArchive::Kind::kRIM:
            archiveResources<odyssey::RIMArchive>(root, a.path, check);
            break;
        }
    }
    // Override's files, top only as the game lists them, then the string
    // table, which the game opens by its path.
    std::vector<stdfs::path> loose;
    if (const std::optional<stdfs::path> override = reluva::fs::findDirectory(root, "override")) {
        std::error_code ec;
        for (const auto &entry : stdfs::directory_iterator(*override, ec))
            if (entry.is_regular_file())
                loose.push_back(entry.path());
        std::stable_sort(loose.begin(), loose.end(), [](const stdfs::path &a, const stdfs::path &b) {
            return reluva::fs::windowsNameLess(a.filename().string(), b.filename().string());
        });
    }
    if (const std::optional<stdfs::path> tlk = reluva::fs::findFile(root, "dialog.tlk"))
        loose.push_back(*tlk);
    else
        check.fail(std::string(argv[2]) + " has no dialog.tlk");
    for (const stdfs::path &p : loose)
        looseFile(root, p, check);
    check.finish();
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return check.report(seconds) ? 0 : 1;
}

const Commands kCommands("odyssey",
                         {
                             {"formats", "<game folder> [-hash]",
                              "decode every GFF, 2DA, talk table, texture, TGA, TXI, model, walkmesh, layout and "
                              "visibility file, compiled script and nwscript.nss of an install, in the archives the "
                              "archives command reads, in "
                              "Override and dialog.tlk: GFFs written back and read again, every level of every "
                              "texture decoded, each skin's binds checked against its rest pose; count each kind and "
                              "list every failure (-hash: an MD5 of each kind's text as its command prints it, or its "
                              "pixels or vertices)",
                              cmdFormats},
                         });

} // namespace
