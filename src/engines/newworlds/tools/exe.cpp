// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's New Worlds commands for its executable (STNW.exe): the calls in its code, and its tables checked against Reluva's.

#include "devtools/tool.h"

#include "audio/decode.h"
#include "audio/wav.h"
#include "common/system.h"
#include "engines/newworlds/game/ai_data.h"
#include "engines/newworlds/game/briefing_data.h"
#include "engines/newworlds/formats/bytes.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/game/colony.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/formats/exe_image.h"
#include "engines/newworlds/formats/exe_tables.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/game/ground.h"
#include "engines/newworlds/render/ground_textures.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/ui/mission_ui.h"
#include "engines/newworlds/render/model_render.h"
#include "engines/newworlds/render/model_textures.h"
#include "engines/newworlds/formats/paths.h"
#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/start_data.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/pages/viewers.h"
#include "engines/newworlds/formats/x86_calls.h"
#include "graphics/font.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::newworlds::bytes::asFloat;

std::string describeValue(const reluva::newworlds::ExeImage &exe, const reluva::newworlds::X86Value &v) {
    using K = reluva::newworlds::X86Value::Kind;
    char buf[64];
    switch (v.kind) {
    case K::kUnknown:
        return "?";
    case K::kStack:
        std::snprintf(buf, sizeof buf, "&s%u", v.v);
        return v.object >= 0 ? std::string(buf) + "=#" + std::to_string(v.object) : buf;
    case K::kInPlace:
        return "{#" + std::to_string(v.object) + "}";
    case K::kField:
        return "#" + std::to_string(v.object) + "+" + std::to_string(v.v);
    case K::kImm:
        break;
    }
    std::snprintf(buf, sizeof buf, "%#x", v.v);
    std::string out = v.v < 10 ? std::to_string(v.v) : buf;
    if (!exe.inCode(v.v) && exe.looksLikeCstr(v.v, 3))
        out += " \"" + exe.cstr(v.v, 60) + "\"";
    else if (!exe.inCode(v.v) && exe.looksLikeWstr(v.v, 2))
        out += " L\"" + exe.wstr(v.v, 60) + "\"";
    return out;
}

bool loadExe(const char *path, reluva::newworlds::ExeImage &exe) {
    if (reluva::Error err = exe.load(path)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return false;
    }
    return true;
}

int cmdExeCalls(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool exe-calls <STNW.exe> [from] [to]\n");
        return 2;
    }
    reluva::newworlds::ExeImage exe;
    if (!loadExe(argv[2], exe))
        return 1;
    const auto *text = exe.section(".text");
    if (!text) {
        std::fprintf(stderr, "no .text section\n");
        return 1;
    }
    const uint32_t from = argc > 3 ? uint32_t(parseNumber(argv[3])) : text->va;
    const uint32_t to = argc > 4 ? uint32_t(parseNumber(argv[4])) : text->va + text->size;
    const auto calls = reluva::newworlds::x86ScanCalls(exe, from, to);
    for (size_t i = 0; i < calls.size(); ++i) {
        const auto &c = calls[i];
        std::printf("#%zu %08x call %08x this=%s", i, c.site, c.target, describeValue(exe, c.self).c_str());
        for (const auto &a : c.args)
            std::printf(" | %s", describeValue(exe, a).c_str());
        std::printf("\n");
    }
    return 0;
}

int cmdExeLengths(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool exe-lengths <STNW.exe> <from> <to>\n");
        return 2;
    }
    reluva::newworlds::ExeImage exe;
    if (!loadExe(argv[2], exe))
        return 1;
    const uint32_t to = uint32_t(parseNumber(argv[4]));
    for (uint32_t at = uint32_t(parseNumber(argv[3])); at < to;) {
        const int n = reluva::newworlds::x86Length(exe.data(at), exe.available(at));
        std::printf("%x %d\n", at, n);
        at += uint32_t(n > 0 ? n : 1);
    }
    return 0;
}

// JSON for exe-dump.
struct Json {
    std::string out;
    static std::string quote(const std::string &s) {
        std::string q = "\"";
        for (unsigned char c : s) {
            if (c == '"' || c == '\\') {
                q += '\\';
                q += char(c);
            } else if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\u%04x", c);
                q += buf;
            } else {
                q += char(c);
            }
        }
        return q + "\"";
    }
    static std::string hex(uint32_t v) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "\"0x%x\"", v);
        return buf;
    }
};

std::string jsonArg(const reluva::newworlds::ExeTables &t, const reluva::newworlds::X86Value &v, int depth);

std::string jsonCall(const reluva::newworlds::ExeTables &t, const reluva::newworlds::X86Call *c, int depth = 0) {
    if (!c)
        return "null";
    std::string s = "{\"at\":" + Json::hex(c->site) + ",\"ctor\":" + Json::hex(c->target) + ",\"args\":[";
    for (size_t i = 0; i < c->args.size(); ++i)
        s += (i ? "," : "") + jsonArg(t, c->args[i], depth + 1);
    return s + "]}";
}

std::string jsonArg(const reluva::newworlds::ExeTables &t, const reluva::newworlds::X86Value &v, int depth) {
    using K = reluva::newworlds::X86Value::Kind;
    const auto &exe = t.exe();
    const auto *obj = v.object >= 0 ? &t.calls()[size_t(v.object)] : nullptr;
    switch (v.kind) {
    case K::kUnknown:
        return "null";
    case K::kInPlace:
        return depth < 4 ? "{\"obj\":" + jsonCall(t, obj, depth) + "}" : "{\"obj\":null}";
    case K::kStack:
        return obj && depth < 4 ? "{\"ref\":" + jsonCall(t, obj, depth) + "}" : "{\"local\":true}";
    case K::kField:
        return "{\"field\":" + std::to_string(v.v) + ",\"of\":" + (depth < 4 ? jsonCall(t, obj, depth) : "null") + "}";
    case K::kImm:
        break;
    }
    if (!exe.inCode(v.v) && exe.looksLikeCstr(v.v, 2))
        return "{\"s\":" + Json::quote(exe.cstr(v.v, 4096)) + "}";
    if (!exe.inCode(v.v) && exe.looksLikeWstr(v.v, 2))
        return "{\"w\":" + Json::quote(exe.wstr(v.v, 4096)) + "}";
    return std::to_string(int64_t(int32_t(v.v)) < 0 && int32_t(v.v) > -65536 ? int64_t(int32_t(v.v)) : int64_t(v.v));
}

std::string jsonCalls(const reluva::newworlds::ExeTables &t, const std::vector<const reluva::newworlds::X86Call *> &v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i)
        s += (i ? ",\n      " : "\n      ") + jsonCall(t, v[i]);
    return s + "]";
}

int cmdExeDump(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool exe-dump <STNW.exe> [level name filter]\n");
        return 2;
    }
    reluva::newworlds::ExeTables t;
    if (reluva::Error err = t.load(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const std::string filter = argc > 3 ? argv[3] : "";
    std::string s = "{\"levels\":[";
    bool firstLevel = true;
    for (const auto &lv : t.levels()) {
        if (!filter.empty() && lv.name.find(filter) == std::string::npos)
            continue;
        s += firstLevel ? "\n" : ",\n";
        firstLevel = false;
        s += "{\"name\":" + Json::quote(lv.name) + ",\"address\":" + Json::hex(lv.address) +
             ",\"map\":" + Json::hex(lv.map) + ",\"planet\":" + std::to_string(lv.planet) + ",\"strings\":[";
        for (size_t a = 0; a < lv.strings.size(); ++a)
            s += (a ? "," : "") + Json::hex(lv.strings[a]);
        s += "],\n \"record\":" + jsonCall(t, lv.record) + ",\n \"briefing\":{";
        bool firstB = true;
        for (size_t a = 0; a < lv.briefing.size(); ++a) {
            if (lv.briefing[a].empty())
                continue;
            s += std::string(firstB ? "" : ",") + "\n  \"" + std::to_string(a) + "\":" + jsonCalls(t, lv.briefing[a]);
            firstB = false;
        }
        s += "},\n \"sides\":[";
        for (size_t i = 0; i < lv.sides.size(); ++i) {
            const auto &sd = lv.sides[i];
            s += std::string(i ? "," : "") + "\n  {\"slot\":" + std::to_string(sd.slot) +
                 ",\"address\":" + Json::hex(sd.address) + ",\"startUnlocks\":" + Json::hex(sd.startUnlocks);
            if (sd.hasStances) {
                s += ",\"stance\":[";
                for (int k = 0; k < 7; ++k)
                    s += (k ? "," : "") + std::to_string(sd.stance[size_t(k)]);
                s += "],\"tolerance\":[";
                for (int k = 0; k < 7; ++k)
                    s += (k ? "," : "") + std::to_string(sd.tolerance[size_t(k)]);
                s += "]";
            }
            if (sd.hasStock) {
                s += ",\"stock\":[";
                for (size_t k = 0; k < sd.stock.size(); ++k)
                    s += (k ? "," : "") + std::string("[") + std::to_string(sd.stock[k].first) + "," +
                         std::to_string(sd.stock[k].second) + "]";
                s += "]";
            }
            s += ",\n   \"selectionSets\":[";
            for (size_t k = 0; k < sd.selectionSets.size(); ++k)
                s += (k ? "," : "") + Json::quote(sd.selectionSets[k]);
            s += "],\n   \"setup\":" + jsonCall(t, sd.setup);
            s += ",\n   \"startObjects\":" + jsonCalls(t, sd.startObjects);
            s += ",\n   \"orders\":" + jsonCalls(t, sd.orders);
            s += ",\n   \"scriptNodes\":" + jsonCalls(t, sd.scriptNodes);
            s += ",\n   \"research\":" + jsonCalls(t, sd.research);
            s += ",\n   \"officers\":" + jsonCalls(t, sd.officers);
            s += ",\n   \"pass\":" + jsonCalls(t, sd.pass);
            s += ",\n   \"fail\":" + jsonCalls(t, sd.fail) + "}";
        }
        s += "]}";
    }
    s += "\n],\n";

    namespace A = reluva::newworlds::exeaddr;
    auto ints = [](const std::vector<uint32_t> &v, bool hex) {
        std::string r = "[";
        for (size_t i = 0; i < v.size(); ++i)
            r += (i ? "," : "") + (hex ? Json::hex(v[i]) : std::to_string(int32_t(v[i])));
        return r + "]";
    };
    auto tables = [&](const std::vector<std::vector<uint32_t>> &v, bool hex) {
        std::string r = "[";
        for (size_t i = 0; i < v.size(); ++i)
            r += (i ? ",\n  " : "\n  ") + (v[i].empty() ? std::string("null") : ints(v[i], hex));
        return r + "]";
    };
    auto rgb = [](const std::array<float, 3> &c) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "[%.4f,%.4f,%.4f]", c[0], c[1], c[2]);
        return std::string(buf);
    };
    s += "\"levelFlow\":[";
    for (int i = 0; i < A::kLevelFlowCount; ++i)
        s += (i ? ",\n  " : "\n  ") + ints(t.words(A::kLevelFlow + uint32_t(48 * i), 12), false);
    s += "],\n\"portraitsSmall\":" + ints(t.words(A::kPortraitsSmall, A::kActorTypes), true);
    s += ",\n\"portraitsLarge\":" + ints(t.words(A::kPortraitsLarge, A::kActorTypes), true);
    s += ",\n\"tileSets\":" + tables(t.indexedTables(A::kTileSets, A::kTerrains, A::kTileSlots), true);
    s += ",\n\"skySets\":" + tables(t.indexedTables(A::kSkySets, A::kSkies, 2), true);
    s += ",\n\"decorModels\":" + tables(t.indexedTables(A::kDecorModels, A::kTerrains, A::kDecorSlots), true);
    s += ",\n\"decorShadows\":" + tables(t.indexedTables(A::kDecorShadows, A::kTerrains, A::kDecorSlots), true);
    s += ",\n\"decorLowDetail\":" + tables(t.indexedTables(A::kDecorLowDetail, A::kTerrains, A::kDecorSlots), true);
    s += ",\n\"dialogSlots\":[";
    for (int i = 0; i < A::kDialogSlotCount; ++i)
        s += (i ? "," : "") + ints(t.words(A::kDialogSlots + uint32_t(20 * i), 5), false);
    s += "],\n\"planets\":[";
    const auto planets = t.planets();
    for (size_t i = 0; i < planets.size(); ++i) {
        const auto &p = planets[i];
        s += std::string(i ? ",\n  " : "\n  ") + "{\"address\":" + Json::hex(p.address) +
             ",\"terrain\":" + std::to_string(p.terrain) + ",\"sky\":" + std::to_string(p.sky) + ",\"decor\":[" +
             std::to_string(p.decor[0]) + "," + std::to_string(p.decor[1]) + "," + std::to_string(p.decor[2]) +
             "],\"systemType\":" + std::to_string(p.systemType) + ",\"systemModel\":" + Json::hex(p.systemModel) +
             ",\"ambientSounds\":" + ints({p.ambientSounds.begin(), p.ambientSounds.end()}, true) +
             ",\"fog\":" + rgb(p.fog) + ",\"ambient\":" + rgb(p.ambient) + ",\"diffuse\":" + rgb(p.diffuse) + "}";
    }
    s += "],\n\"buildEntries\":[";
    const auto entries = t.buildEntries();
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto &e = entries[i];
        s += std::string(i ? ",\n  " : "\n  ") + "{\"address\":" + Json::hex(e.address) +
             ",\"name\":" + Json::quote(e.name) + ",\"locks\":" + std::to_string(e.locks) +
             ",\"type\":" + std::to_string(e.type) + ",\"needs\":[" + std::to_string(e.needs[0]) + "," +
             std::to_string(e.needs[1]) + "," + std::to_string(e.needs[2]) + "," + std::to_string(e.needs[3]) + "]}";
    }
    s += "],\n\"costs\":[";
    const auto costs = t.costs();
    for (size_t i = 0; i < costs.size(); ++i) {
        const auto &c = costs[i];
        s += std::string(i ? ",\n  " : "\n  ") + "{\"type\":" + std::to_string(c.type) +
             ",\"value\":" + std::to_string(c.value) + ",\"units\":[";
        for (size_t k = 0; k < c.units.size(); ++k)
            s += (k ? "," : "") + std::string("[") + std::to_string(c.units[k].first) + "," +
                 std::to_string(c.units[k].second) + "]";
        s += "]}";
    }
    s += "]}\n";
    std::fwrite(s.data(), 1, s.size(), stdout);
    return 0;
}

// "Federation Level 01" -> "F1", "Joint Level 04" -> "J4"; empty for the others.
std::string missionCode(const std::string &levelName) {
    static const std::pair<const char *, char> kPrefixes[] = {
        {"Federation Level ", 'F'}, {"Klingon Level ", 'K'}, {"Romulan Level ", 'R'}, {"Joint Level ", 'J'}};
    for (const auto &[prefix, letter] : kPrefixes)
        if (levelName.rfind(prefix, 0) == 0) {
            const int n = std::atoi(levelName.c_str() + std::strlen(prefix));
            return n > 0 ? std::string(1, letter) + std::to_string(n) : "";
        }
    return "";
}

int cmdExeCheck(int argc, char **argv) {
    namespace nw = reluva::newworlds;
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool exe-check <STNW.exe> [file.cat...]\n");
        return 2;
    }
    nw::ExeTables t;
    if (reluva::Error err = t.load(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    static const char kRace[] = {'F', 'K', 'R'};
    int checked = 0;
    int differences = 0;
    auto differ = [&](const std::string &what) {
        ++differences;
        std::printf("%s\n", what.c_str());
    };
    for (const auto &lv : t.levels()) {
        const std::string m = missionCode(lv.name);
        if (m.empty())
            continue;
        for (const auto &sd : lv.sides) {
            const std::string where = m + " slot " + std::to_string(sd.slot);
            // Stances.
            if (sd.hasStances) {
                ++checked;
                const nw::SideInfo *info = nw::sideInfo(m, sd.slot);
                if (!info) {
                    differ(where + ": stances: Reluva has no row");
                } else {
                    for (int k = 0; k < 7; ++k) {
                        if (info->stance[size_t(k)] != sd.stance[size_t(k)])
                            differ(where + ": stance toward slot " + std::to_string(k) + " is " +
                                   std::to_string(sd.stance[size_t(k)]) + ", Reluva " +
                                   std::to_string(info->stance[size_t(k)]));
                        if (info->tolerance[size_t(k)] != sd.tolerance[size_t(k)])
                            differ(where + ": tolerance toward slot " + std::to_string(k) + " is " +
                                   std::to_string(sd.tolerance[size_t(k)]) + ", Reluva " +
                                   std::to_string(info->tolerance[size_t(k)]));
                    }
                }
            }
            // Starting stock, for the player sides.
            if (sd.slot < 3 && sd.hasStock) {
                ++checked;
                nw::Stock stock{};
                if (!nw::startStock(m, kRace[sd.slot], stock)) {
                    differ(where + ": starting stock: Reluva has none");
                } else {
                    std::array<int64_t, nw::kMaterials> want{};
                    for (const auto &[material, kg] : sd.stock)
                        if (material >= 1 && material <= nw::kMaterials)
                            want[size_t(material - 1)] += kg;
                    for (int k = 0; k < nw::kMaterials; ++k) {
                        const int64_t have = int64_t(stock[size_t(k)]) * nw::unitsPerMaterial(k);
                        if (have != want[size_t(k)])
                            differ(where + ": starting " + nw::materialName(k) + " is " +
                                   std::to_string(want[size_t(k)]) + " kg, Reluva " + std::to_string(have));
                    }
                }
            }
        }
        // Briefing steps, per alignment.
        for (int a = 0; a < 3; ++a) {
            const auto &scenes = lv.briefing[size_t(a)];
            if (scenes.empty())
                continue;
            ++checked;
            const std::string where = m + " " + kRace[a] + " briefing";
            const auto rows = nw::briefingRows(m, kRace[a]);
            if (rows.size() != scenes.size()) {
                differ(where + ": " + std::to_string(scenes.size()) + " steps, Reluva " + std::to_string(rows.size()));
                continue;
            }
            for (size_t i = 0; i < rows.size(); ++i) {
                const auto &sc = *scenes[i];
                const std::string step = where + " step " + std::to_string(i + 1);
                std::string clip = t.exe().cstr(nw::ExeTables::immOr(sc, 1));
                for (char &c : clip)
                    c = char(std::tolower(static_cast<unsigned char>(c)));
                if (clip.size() > 4 && clip.compare(clip.size() - 4, 4, ".mp3") == 0)
                    clip.resize(clip.size() - 4);
                if (clip == "nospeech")
                    clip.clear();
                std::string have = rows[i]->clip;
                for (char &c : have)
                    c = char(std::tolower(static_cast<unsigned char>(c)));
                if (clip != have)
                    differ(step + ": clip " + (clip.empty() ? "(none)" : clip) + ", Reluva " +
                           (have.empty() ? "(none)" : have));
                if (int(nw::ExeTables::immOr(sc, 0)) != rows[i]->minimum)
                    differ(step + ": minimum " + std::to_string(nw::ExeTables::immOr(sc, 0)) + ", Reluva " +
                           std::to_string(rows[i]->minimum));
                if ((nw::ExeTables::immOr(sc, 14) != 0) != rows[i]->hold)
                    differ(step + ": hold " + std::to_string(nw::ExeTables::immOr(sc, 14)) + ", Reluva " +
                           (rows[i]->hold ? "1" : "0"));
                if (int(nw::ExeTables::immOr(sc, 3)) != rows[i]->textSlot ||
                    int(nw::ExeTables::immOr(sc, 4)) != rows[i]->sceneSlot)
                    differ(step + ": dialog slots " + std::to_string(nw::ExeTables::immOr(sc, 3)) + "/" +
                           std::to_string(nw::ExeTables::immOr(sc, 4)) + ", Reluva " +
                           std::to_string(rows[i]->textSlot) + "/" + std::to_string(rows[i]->sceneSlot));
                if (nw::ExeTables::immOr(sc, 2) != rows[i]->page)
                    differ(step + ": page " + std::to_string(nw::ExeTables::immOr(sc, 2)) + ", Reluva " +
                           std::to_string(rows[i]->page));
            }
        }
    }
    // The level flow: what follows each level, for each player alignment.
    // Level numbers as STNW.exe's level-code parser gives them (0x4be6a0).
    static const char *const kLevelNumbers[] = {"",    "F1",  "K1", "R1",  "F2",  "K2",  "R2", "F3",   "J1", "J2",
                                                "J3",  "K7",  "J4", "F8",  "K8",  "R8",  "R9", "J6",   "J7", "F12",
                                                "K12", "R12", "J8", "F14", "K14", "R14", "J9", "Test", "E1", "E2",
                                                "E3",  "C1",  "",   "",    "",    "C4",  "C5", "C6",   "C7", "C8"};
    const int levelCount = int(sizeof kLevelNumbers / sizeof kLevelNumbers[0]);
    for (int n = 1; n < levelCount; ++n) {
        if (!*kLevelNumbers[n])
            continue;
        ++checked;
        const auto row = t.words(nw::exeaddr::kLevelFlow + uint32_t(48 * n), 12);
        for (int a = 0; a < 3; ++a) {
            const uint32_t next = row[size_t(6 + a)];
            const std::string want = next > 0 && int(next) < levelCount ? kLevelNumbers[next] : "";
            const std::string have = nw::nextLevel(kLevelNumbers[n], kRace[a]);
            if (want != have)
                differ(std::string(kLevelNumbers[n]) + " as " + kRace[a] + ": next level " +
                       (want.empty() ? "(none)" : want) + ", Reluva " + (have.empty() ? "(none)" : have));
        }
    }
    // Small portraits, given the archives to name the executable's ids.
    std::map<uint32_t, std::string> stems;
    for (int i = 3; i < argc; ++i) {
        nw::CatArchive cat;
        if (cat.open(argv[i]))
            continue;
        for (const auto &e : cat.entries()) {
            std::string stem = e.name.substr(e.name.rfind('/') + 1);
            stems[e.id] = stem.substr(0, stem.rfind('.'));
        }
    }
    if (!stems.empty()) {
        ++checked;
        const auto ids = t.words(nw::exeaddr::kPortraitsSmall, nw::exeaddr::kActorTypes);
        for (int type = 0; type < nw::exeaddr::kActorTypes; ++type) {
            const std::string have = nw::portraitOf(type);
            if (have.empty())
                continue;
            const auto it = stems.find(ids[size_t(type)]);
            const std::string want = it == stems.end() ? "(none)" : it->second;
            if (want != have)
                differ("type " + std::to_string(type) + ": small portrait " + want + ", Reluva " + have);
        }
    }
    std::printf("%d tables checked, %d differences\n", checked, differences);
    return differences ? 1 : 0;
}

const Commands kCommands(
    "newworlds",
    {
        {"exe-calls", "<STNW.exe> [from] [to]",
         "every direct call in the code (or in from..to), with the object it builds and its arguments", cmdExeCalls},
        {"exe-lengths", "<STNW.exe> <from> <to>", "the address of each instruction on a straight walk", cmdExeLengths},
        {"exe-dump", "<STNW.exe> [level name filter]",
         "every level's tables as JSON: sides, stances and tolerances, stock, objects, orders, script nodes, briefings...",
         cmdExeDump},
        {"exe-check", "<STNW.exe> [file.cat...]",
         "compare Reluva's tables (stances, starting stock, briefing steps, level flow; portraits, given the GUI archives) with the executable's",
         cmdExeCheck},
    });

} // namespace
