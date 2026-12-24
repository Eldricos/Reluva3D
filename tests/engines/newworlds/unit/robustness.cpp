// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// New Worlds' unit tests: every reader of the game's files and of a
// savestate fed broken input (cut short, bytes and words overwritten, and
// the inputs fuzzing once crashed them on): each must give an Error or a
// result, never crash or hang. The inputs are made up, built here.
//
//   reluva-tests newworlds.unit.robustness

#include "audio/decode.h"
#include "audio/sound.h"
#include "audio/wav.h"
#include "engines/newworlds/formats/arf.h"
#include "engines/newworlds/formats/cat_archive.h"
#include "engines/newworlds/formats/fif.h"
#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/gmf.h"
#include "engines/newworlds/formats/levels.h"
#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/formats/string_table.h"
#include "engines/newworlds/formats/texture.h"
#include "engines/newworlds/game/economy.h"
#include "engines/newworlds/game/mission_script.h"
#include "engines/newworlds/game/mission_sim.h"
#include "engines/newworlds/game/savestate.h"
#include "engines/newworlds/game/world.h"
#include "engines/newworlds/render/star_system.h"

#include "tests/engines/newworlds/fixtures.h"
#include "tests/support/test.h"

#include <array>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#ifdef _MSC_VER
#include <stdlib.h>
#endif

using namespace reluva;
using namespace reluva::newworlds;
using namespace reluva::newworlds::testing;

namespace {

// Which input is being read, said if reading it brings the test down
// rather than failing a check: an exception, abort(), or (Visual Studio's
// C library) a call given an argument it refuses, which ends the program.
struct Reading {
    std::string testCase;
    const char *what = "";
    const char *how = "the good input";
    size_t at = 0;
    uint32_t value = 0;
};
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): what the abort handlers say, set as each input is read
Reading g_reading;

void sayReading() {
    std::fprintf(stderr, "while reading %s (%s): %s at %zu, 0x%x\n", g_reading.what, g_reading.testCase.c_str(),
                 g_reading.how, g_reading.at, g_reading.value);
    std::fflush(stderr);
}

extern "C" void onAbort(int) {
    sayReading();
}

#ifdef _MSC_VER
void onBadArgument(const wchar_t *, const wchar_t *, const wchar_t *, unsigned, uintptr_t) {
    std::fprintf(stderr, "a C library call was given an argument it refuses\n");
    sayReading();
    std::abort();
}
#endif

void reading(const char *what, const char *how, size_t at = 0, uint32_t value = 0) {
    g_reading.what = what, g_reading.how = how, g_reading.at = at, g_reading.value = value;
}

// A case of this suite, run so that whatever stops it says where. (Its
// name is its folder's: the runner gives each case one, named after it.)
using CaseFn = void (*)(const std::filesystem::path &);
template<CaseFn Run>
void guarded(const std::filesystem::path &tmp) {
    const std::string name = tmp.filename().string();
    g_reading = Reading{};
    g_reading.testCase = name;
    g_reading.what = g_reading.testCase.c_str();
    std::signal(SIGABRT, onAbort);
#ifdef _MSC_VER
    _set_invalid_parameter_handler(onBadArgument);
#endif
    try {
        Run(tmp);
    } catch (const std::exception &e) {
        sayReading();
        test::fail(name + ": threw " + e.what());
    }
    std::signal(SIGABRT, SIG_DFL);
}

// Bytes from hex digits (a short input written out in full).
std::vector<uint8_t> fromHex(std::string_view hex) {
    std::vector<uint8_t> out;
    auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (size_t i = 0; i + 1 < hex.size(); i += 2)
        out.push_back(uint8_t(digit(hex[i]) << 4 | digit(hex[i + 1])));
    return out;
}

// `good` spoiled the ways a reader of it is likeliest to trip on, each
// given to `read` (true: it read it): cut to each length, each byte set to
// 0x00, 0x7f, 0x80 or 0xff, each 4-byte word to 0, 0x7fffffff, 0x80000000
// or 0xffffffff. Every `stride`-th place only, for long inputs. The good
// input must read, and the empty one mustn't (unless `emptyReads`).
// Returns how many spoiled inputs were read.
template<class Read>
int spoil(const char *what, const std::vector<uint8_t> &good, Read read, size_t stride = 1, bool emptyReads = false) {
    reading(what, "the good input");
    if (!read(good))
        test::fail(std::string(what) + ": the good input doesn't read");
    reading(what, "nothing");
    if (read({}) != emptyReads)
        test::fail(std::string(what) + (emptyReads ? ": nothing doesn't read" : ": nothing reads"));
    int readOk = 0;
    for (size_t n = 1; n < good.size(); n += stride) {
        reading(what, "cut to", n);
        readOk += read(std::vector<uint8_t>(good.begin(), good.begin() + long(n)));
    }
    for (size_t at = 0; at < good.size(); at += stride)
        for (uint8_t v : {0x00, 0x7f, 0x80, 0xff}) {
            reading(what, "byte set", at, v);
            std::vector<uint8_t> b = good;
            b[at] = v;
            readOk += read(b);
        }
    for (size_t at = 0; at + 4 <= good.size(); at += stride)
        for (uint32_t v : {0u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
            reading(what, "word set", at, v);
            std::vector<uint8_t> b = good;
            set32(b, at, v);
            readOk += read(b);
        }
    return readOk;
}

void putFloat(std::vector<uint8_t> &b, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    put32(b, v);
}

// As the formats tests build them (unit/formats.cpp).
std::vector<uint8_t> mdlBytes() {
    std::vector<uint8_t> b;
    auto name = [&](const char *n, uint32_t v) {
        char buf[32] = {};
        std::snprintf(buf, sizeof buf, "%s", n);
        b.insert(b.end(), buf, buf + 32);
        put32(b, v);
    };
    char title[32] = "testmetamodel";
    b.insert(b.end(), title, title + 32);
    put32(b, 3);
    name("main", 0);
    name("turret_1", 1);
    name("terminate", 0xffffffffu);
    put32(b, 0x150);
    put32(b, 0x009a0300);
    put32(b, 1);
    name("gun_muzzle_1", 0);
    name("terminate", 0xffffffffu);
    for (int list = 0; list < 2; ++list) {
        put32(b, 0);
        name("terminate", 0xffffffffu);
    }
    put32(b, 0);
    put32(b, 2);
    name("normal", 0);
    name("low detail", 1);
    name("terminate", 0xffffffffu);
    return b;
}

std::vector<uint8_t> arfBytes() {
    std::vector<uint8_t> b;
    put32(b, 2);
    for (int part = 0; part < 2; ++part) {
        for (float f : {0.f, 0.f, -1.f, 0.f, 1.f, 0.f, 1.f, 0.f, 0.f, 1.f})
            putFloat(b, f);
        b.push_back(0x1c);
        b.push_back(0);
        put32(b, 12);
        putFloat(b, float(part));
        putFloat(b, 2);
        putFloat(b, 52);
    }
    return b;
}

// Three glyphs from 32, in a 4 x 4 image.
std::vector<uint8_t> fifBytes() {
    std::vector<uint8_t> b(std::begin("FONTPROP"), std::end("FONTPROP") - 1);
    b.insert(b.end(), {32, 0, 3, 0});
    put32(b, 2);
    put32(b, 4);
    put32(b, 0);
    for (uint32_t v : {0u, 0u, 2u, 4u, 2u, 0u, 1u, 4u, 0u, 0u, 0u, 0u})
        put32(b, v);
    return b;
}

void testCat(const std::filesystem::path &tmp) {
    Builder builder;
    builder.add(sampleItems());
    const std::filesystem::path file = tmp / "spoilt.cat";
    // (Every third place: each input is a file of its own.)
    spoil(
        "cat", builder.build(),
        [&](const std::vector<uint8_t> &bytes) {
            std::ofstream(file, std::ios::binary | std::ios::trunc)
                .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
            CatArchive cat;
            if (cat.open(file))
                return false;
            std::vector<uint8_t> out;
            for (const CatEntry &e : cat.entries()) {
                (void)cat.read(e, out);
                cat.find(e.name);
                cat.findById(e.id);
            }
            return true;
        },
        3);
}

void testStringTable(const std::filesystem::path &) {
    spoil("stb", makeTable({{1, " 'Et Tu?'"}, {22, "~STELLAR CARTOGRAPHY~"}, {5, ""}}),
          [](const std::vector<uint8_t> &bytes) {
              StringTable t;
              if (t.parse(bytes))
                  return false;
              for (const StringTable::String &s : t.strings())
                  t.find(s.id);
              return true;
          });
}

void testTexture(const std::filesystem::path &) {
    auto read = [](const std::vector<uint8_t> &bytes) {
        Texture t;
        return !decodeTexture(bytes, t);
    };
    spoil("lbp", textureBytes(4, 3), read);
    spoil("lbp, keyed", textureBytes(5, 3, 1, 1), read);
}

// The geo readers, and what reads a model further: its tile sides, a star
// system laid out from it.
bool readGeo(const std::vector<uint8_t> &bytes) {
    GeoModel geo;
    if (parseGeo(bytes, geo))
        return false;
    for (int r = 0; r < 4; ++r)
        tileSides(geo, r);
    const StarSystemLayout layout = readStarSystem(geo);
    starSystemTextures(layout, "ice");
    missionBody(layout);
    return true;
}

void testGeo(const std::filesystem::path &) {
    spoil("geo", triangleGeo(), readGeo);
    spoil("geo, two parts", triangleGeo(false, true, true), readGeo);
    // Fuzzing's: the one-part triangle with its counts and a float moved
    // about, whose error message once read past a cut-short part's bounds.
    const std::vector<uint8_t> cutBounds = fromHex(
        "000000000200000003000000000000000000000000000000000000000000000000000000000000000000000000000000010000000000"
        "804700000000000000000000000000000000000000000000000002000000000000000000804700000000000000000000000000000000"
        "000000000000000000000000030000000000000002000000000000000000804700000000001e00000000000000000000000000000000"
        "000000000000010000000000802847000000000000000000000000000000000000000000010005bc0000000000000000000000000000"
        "0000000000000000000000000100");
    CHECK(cutBounds.size() == 230);
    GeoModel geo;
    CHECK(bool(parseGeo(cutBounds, geo)));
}

void testGmf(const std::filesystem::path &) {
    spoil("gmf", tinyGmf(), [](const std::vector<uint8_t> &bytes) {
        GmfMap map;
        if (parseGmf(bytes, map))
            return false;
        // (Round its edge, and a little past: a map claiming to be huge
        // isn't walked whole.)
        for (int y = -1; y <= 2 * map.height && y < 16; ++y)
            for (int x = -1; x <= 2 * map.width && x < 16; ++x)
                tileAt(map, x, y);
        return true;
    });
}

void testMdl(const std::filesystem::path &) {
    spoil("mdl", mdlBytes(), [](const std::vector<uint8_t> &bytes) {
        MdlModel m;
        return !parseMdl(bytes, m);
    });
}

void testArf(const std::filesystem::path &) {
    spoil("arf", arfBytes(), [](const std::vector<uint8_t> &bytes) {
        std::vector<PartTransform> frame;
        const bool ok = !parseArf(bytes, frame);
        PartTransform t;
        for (size_t at = 0; at < bytes.size() + 2; ++at)
            readTransform(bytes, at, t);
        return ok;
    });
}

void testFif(const std::filesystem::path &) {
    spoil("fif", fifBytes(), [](const std::vector<uint8_t> &bytes) {
        GameFont font;
        return !parseFif(bytes, font);
    });
    // The font read, its image spoilt.
    GameFont font;
    CHECK(!parseFif(fifBytes(), font));
    spoil("fbp", textureBytes(4, 4), [&](const std::vector<uint8_t> &bytes) {
        GameFont f = font;
        return !setFontImage(bytes, f);
    });
}

// A sound as the game's archives hold them, read as the engine reads them
// (audio::decodeSound), and written again as a WAV.
void testSound(const std::filesystem::path &) {
    std::vector<uint8_t> wav;
    auto text = [&](const char *s) { wav.insert(wav.end(), s, s + 4); };
    auto wavHeader = [&](uint32_t rate, uint32_t dataBytes) {
        wav.clear();
        text("RIFF");
        put32(wav, 36 + dataBytes);
        text("WAVE");
        text("fmt ");
        put32(wav, 16);
        put16(wav, 1); // PCM, stereo, 16-bit
        put16(wav, 2);
        put32(wav, rate);
        put32(wav, rate * 4);
        put16(wav, 4);
        put16(wav, 16);
        text("data");
        put32(wav, dataBytes);
    };
    wavHeader(22050, 64);
    for (int i = 0; i < 32; ++i)
        put16(wav, uint16_t(i * 1000));
    spoil("wav", wav, [](const std::vector<uint8_t> &bytes) {
        audio::Sound s;
        if (audio::decodeSound(bytes, s))
            return false;
        audio::encodePcmWav(s);
        return true;
    });
    // Fuzzing's: a rate whose bytes a second overflowed as the sound was
    // written again; and its data chunk longer than the file.
    wavHeader(0x25002b11u, 0x00562280u);
    set32(wav, 28, 0);
    wav.resize(598, 0);
    audio::Sound s;
    if (!audio::decodeSound(wav, s))
        audio::encodePcmWav(s);
}

void testLevels(const std::filesystem::path &) {
    const std::string good =
        "// format comment\r\nF1,2,Power Corrupts\r\n// J1,6,Defiant\r\nJ1,3,Into the Arena\r\n\r\n"
        "//C9,2,(Bonus) \"Slaver's Run\"  \r\nF2,two,Bad\n";
    auto read = [](std::string_view text) {
        std::vector<Level> levels;
        std::vector<std::string> skipped;
        (void)parseLevelList(text, levels);
        const bool ok = !parseLevelList(text, levels, &skipped);
        for (const Level &l : levels)
            levelForMap(levels, "map/" + l.shortName + ".gmf");
        return ok;
    };
    spoil(
        "level.dat", std::vector<uint8_t>(good.begin(), good.end()),
        [&](const std::vector<uint8_t> &bytes) {
            return read(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()));
        },
        1, true);
    // Fuzzing's: a player count far past an int's, in a comment with a
    // NUL and a control character in it: no level, nothing said. On a line
    // of its own it's no level either: the list fails, or with `skipped`
    // the line is left out; commented out, it's a comment.
    const std::string huge = "C2," + std::string(90, '6') + "2,(Bo\x13u,Defi,Bad\n";
    const std::string overflow = std::string("// format\x7f\0\0/", 13) + huge;
    CHECK(overflow.size() == 123);
    std::vector<Level> levels;
    std::vector<std::string> skipped;
    CHECK(!parseLevelList(overflow, levels, &skipped) && levels.empty() && skipped.empty());
    CHECK(parseLevelList(huge, levels) && levels.empty());
    CHECK(!parseLevelList(huge, levels, &skipped) && levels.empty() && skipped.size() == 1);
    skipped.clear();
    CHECK(!parseLevelList("//" + huge, levels, &skipped) && levels.empty() && skipped.empty());
}

// A mission script (game/mission_script.h): cut, with characters put in
// and numbers made huge; any that reads is played through its walkthrough.
void testScripts(const std::filesystem::path &) {
    const std::string good = "mission T F\nsite base 8 16\nzone gate 1 2 3 4\nobjective 5\nobjective 6 hidden\n"
                             "lose 9 destroyed hub\non built-all yard*2 gen|adv\n  say command \"Built at "
                             "{site:base}.\"\n  complete 5\n  reveal 6\n  timer t 10\non timer t\n  complete 6\n"
                             "on all-completed\n  win\n";
    auto play = [](std::string_view text) {
        std::vector<MissionScript> scripts;
        if (parseMissionScripts(text, scripts, "spoilt.nws"))
            return false;
        for (const MissionScript &m : scripts) {
            MissionRun run(m, nullptr);
            double waited = 0;
            for (const ScriptEvent &e : run.walkthrough()) {
                run.walk(e, waited);
                if (run.finished())
                    break;
            }
            for (int i = 0; i < 100 && !run.finished() && run.nextTimer() >= 0; ++i)
                run.advance(run.nextTimer());
        }
        return true;
    };
    std::vector<MissionScript> s;
    CHECK(!parseMissionScripts(good, s) && s.size() == 1);
    CHECK(play(good));
    const std::vector<std::string> kPuts = {
        "", "\"", "\n", " ", std::string(1, '\0'), "\xff", "*", "|", "{", "99999999999999999999", "-1"};
    int readOk = 0;
    for (size_t n = 0; n < good.size(); ++n) {
        reading("a mission script", "cut to", n);
        readOk += play(good.substr(0, n));
    }
    for (size_t at = 0; at < good.size(); ++at)
        for (size_t p = 0; p < kPuts.size(); ++p) {
            const std::string &put = kPuts[p];
            reading("a mission script", "text put", at, uint32_t(p));
            std::string t = good;
            t.replace(at, 1, put);
            readOk += play(t);
        }
    CHECK(readOk > 0);
    // Ones a reader of numbers and quotes could trip on.
    for (const char *bad : {
             "mission T F\nsite base 99999999999999999999 1\n",
             "mission T F\nobjective 99999999999999999999\n",
             "mission T F\nzone z 1 2\n",
             "mission T F\non start\n  timer t 1e400\n",
             "mission T F\non start\n  timer t -5\n",
             "mission T F\non built yard*99999999999\n  win\n",
             "mission T F\non start\n  say command \"never closed\n",
             "mission T F\non start\n  say command \"{site:\"\n",
             "mission T F\non start\n  say command \"{99999999999}\"\n",
             "mission T\n",
             "mission\n",
             "mission T FKR\n",
             "on start\n  win\n",
             "mission T F\r\non start\r\n  win\r\n",
         }) {
        reading("a mission script", bad);
        play(bad);
    }
}

// The savestate's reader: a made-up state of every kind of value
// (savestate.h) loaded from spoilt bytes; what loads saves and loads back
// the same.
enum class Kind : uint8_t { kA, kB, kC };
struct Thing {
    int id = 0;
    float x = 0;
    Kind kind = Kind::kA;
    Kind checked = Kind::kA;
    std::vector<std::string> names;
    std::optional<double> maybe;
    const int *entry = nullptr;
};
const std::vector<int> kTable{1, 2, 3};
void syncState(save::Serializer &s, Thing &t) {
    s(t.id)(t.x)(t.kind)(t.names)(t.maybe);
    save::syncEnum(s, t.checked, Kind::kC);
    save::syncIndex(s, t.entry, kTable);
}
struct State {
    std::vector<Thing> things;
    std::map<int, std::vector<bool>> flags;
    std::map<std::string, std::deque<int64_t>> queues;
    std::set<uint16_t> ids;
    std::unique_ptr<Thing> owned;
    std::array<std::pair<int, float>, 3> pairs{};
    std::vector<uint8_t> blob;
    uint8_t grid[2][3] = {};
    bool flag = false;
    double clock = 0;
};
void syncState(save::Serializer &s, State &v) {
    s(v.things)(v.flags)(v.queues)(v.ids)(v.owned)(v.pairs)(v.blob)(v.grid)(v.flag)(v.clock);
}

void testSavestate(const std::filesystem::path &) {
    State st;
    st.things.resize(2);
    st.things[0].names = {"one", "two"};
    st.things[0].maybe = 2.5;
    st.things[1].checked = Kind::kC;
    st.things[1].entry = &kTable[2];
    st.flags[3] = {true, false, true};
    st.queues["q"] = {1, -2, 3};
    st.ids = {7, 9};
    st.owned = std::make_unique<Thing>();
    st.blob = {1, 2, 3, 4};
    st.flag = true;
    st.clock = 12.5;
    save::Serializer out = save::Serializer::saver();
    out(st);
    spoil("savestate", out.take(), [](const std::vector<uint8_t> &bytes) {
        save::Serializer in = save::Serializer::loader(bytes);
        State loaded;
        in(loaded);
        if (!in.ok())
            return false;
        save::Serializer again = save::Serializer::saver();
        again(loaded);
        const std::vector<uint8_t> saved = again.take();
        save::Serializer back = save::Serializer::loader(saved);
        State reloaded;
        back(reloaded);
        CHECK(back.ok() && back.atEnd());
        return true;
    });
    // Counts that the bytes can't back fail before they cost memory.
    std::vector<uint8_t> huge;
    put32(huge, 0xfffffff0u);
    save::Serializer in = save::Serializer::loader(huge);
    std::vector<std::vector<int>> nested;
    in(nested);
    CHECK(!in.ok() && nested.empty());
}

// A mission's play loaded from a spoilt savestate (MissionSim::syncState)
// on a made-up flat map: a huge unit number, an enum out of its range,
// cut short. What loads plays on a second.
void testMissionState(const std::filesystem::path &) {
    auto sim = [] {
        Terrain t;
        t.width = t.height = 128;
        t.moveClass.assign(size_t(t.width) * size_t(t.height), 1);
        t.heightAt = [](float, float) { return 0.0f; };
        ColonyMap map;
        map.depositKind = [](int bx, int by) { return (bx + by) % 9 == 0 ? 1 : 0; };
        map.depositAmount = [](int, int) { return 500; };
        return std::make_unique<MissionSim>("F1", 'F', t, map, 64, 64, MissionSim::placedColony("F1", 'F'));
    };
    auto played = sim();
    played->advance(20);
    save::Serializer out = save::Serializer::saver();
    played->syncState(out);
    const std::vector<uint8_t> good = out.take();
    CHECK(!good.empty());
    auto load = [&](const std::vector<uint8_t> &bytes) {
        auto s = sim();
        save::Serializer in = save::Serializer::loader(bytes);
        s->syncState(in);
        if (!in.ok())
            return false;
        s->advance(0.05);
        return true;
    };
    CHECK(load(good));
    CHECK(!load({}));
    // (Each spoilt input is a mission started again: a few hundred places,
    // spread over the whole state.)
    const size_t stride = good.size() / 200 + 1;
    for (size_t at = 0; at < good.size(); at += stride) {
        reading("a mission's savestate", "cut to", at);
        load(std::vector<uint8_t>(good.begin(), good.begin() + long(at)));
        for (uint32_t v : {0x80000000u, 0x7fffffffu, 0xffffffffu})
            if (at + 4 <= good.size()) {
                reading("a mission's savestate", "word set", at & ~size_t(3), v);
                std::vector<uint8_t> b = good;
                set32(b, at & ~size_t(3), v);
                load(b);
            }
    }
}

} // namespace

static const reluva::test::Suite kSuite("newworlds.unit.robustness", {
                                                                         {"cat", guarded<testCat>},
                                                                         {"string table", guarded<testStringTable>},
                                                                         {"lbp", guarded<testTexture>},
                                                                         {"geo", guarded<testGeo>},
                                                                         {"gmf", guarded<testGmf>},
                                                                         {"mdl", guarded<testMdl>},
                                                                         {"arf", guarded<testArf>},
                                                                         {"fif", guarded<testFif>},
                                                                         {"sound", guarded<testSound>},
                                                                         {"level.dat", guarded<testLevels>},
                                                                         {"mission scripts", guarded<testScripts>},
                                                                         {"savestate", guarded<testSavestate>},
                                                                         {"mission state", guarded<testMissionState>},
                                                                     });
