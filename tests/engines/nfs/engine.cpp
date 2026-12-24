// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Need for Speed III as a whole, without the game's files: the basic engine
// test, run by ctest and CI. It makes an install of its own in miniature,
// laid out as the game's installer lays it out and with a copy of the CD
// beside it (the music and movies), its files written here: a track's
// .frd, a car's .viv holding its model and pictures, the front end's
// pictures, strings and font, a sound bank, a movie. The executable is a
// stand-in, not a program, so the Play page says it can't start the game.
//
// It finds the game as the launcher does, then plays it in its data
// viewer: every page, a few keys on each, Tab to the next, back to the
// launcher at the end. The format readers read the same files on their
// own. What happens goes into a record (counts, and checksums of the
// screens, the titles and what each reader found), compared with
// tests/engines/nfs/data/engine-record.txt. The game itself, run as
// reluva runs it, is checked to start on the Play page alone and to say
// why it can't go on.
//
//   reluva-tests nfs.engine [--update]

#include "audio/sound.h"
#include "common/headless_system.h"
#include "engines/nfs/formats/bnk.h"
#include "engines/nfs/nfs3/formats/frd.h"
#include "engines/nfs/formats/cockpit.h"
#include "engines/nfs/nfs3/formats/mad.h"
#include "engines/nfs/formats/text_table.h"
#include "engines/nfs/formats/viv.h"
#include "engines/nfs/game_files.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"
#include "tests/engines/nfs/fixtures.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::nfs;
using namespace reluva::nfs::nfs3;
using namespace reluva::nfs::testing;
using test::Hash;

namespace {

// The headless System with a player: keys at given times. The clock moves
// on a millisecond at each look for input as well as at each wait, so a page
// that never waits (a 3D page without a renderer) still sees time pass. It
// keeps a checksum of every screen shown, by the page it was shown on.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    std::map<std::string, Hash> screens; // by window title
    std::map<std::string, int> shown;
    std::vector<std::string> titles;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        const std::string &t = titles.empty() ? std::string() : titles.back();
        screens[t].bytes(s.pixels);
        ++shown[t];
    }
    void setWindowTitle(const std::string &t) override {
        HeadlessSystem::setWindowTitle(t);
        if (titles.empty() || titles.back() != t)
            titles.push_back(t);
    }
    bool pollEvent(Event &ev) override {
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        HeadlessSystem::delayMillis(1);
        return false;
    }

private:
    size_t _next = 0;
};

Event keyDown(uint32_t k) {
    Event e;
    e.type = EventType::kKeyDown;
    e.key = k;
    return e;
}

void write(const stdfs::path &file, const Bytes &bytes) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

// A shape bank of two pictures: 8-bit with its palette, and 32-bit.
Bytes pictures() {
    Bytes indexed;
    putShapeHeader(indexed, 0x7b, 16 + 4, 2, 1, 0, 0, 0, 0);
    indexed.insert(indexed.end(), {1, 0, 0, 0});
    putShapeHeader(indexed, 0x2d, 0, 2, 1, 0, 0, 0, 0);
    put16(indexed, 0x7c00);
    put16(indexed, 0x8000 | 0x03e0);
    Bytes argb;
    putShapeHeader(argb, 0x7d, 0, 2, 2, 0, 0, 0, 0);
    argb.insert(argb.end(), {0x10, 0x20, 0x30, 0xff, 0x40, 0x50, 0x60, 0xff, 0x70, 0x80, 0x90, 0xff, 0, 0, 0, 0});
    return makeShapeBank({{"pal8", indexed}, {"argb", argb}});
}

// A string table of three strings.
Bytes strings() {
    Bytes b;
    put32(b, 12);
    put32(b, 13);
    put32(b, 19);
    b.push_back(0);
    putText(b, "Track", 6);
    putText(b, "Race", 5);
    return b;
}

// A sound bank with one 16-bit sound of a few hundred samples.
Bytes soundBank() {
    Bytes b = {'B', 'N', 'K', 'l', 2, 0, 1, 0};
    put32(b, 128);
    b.resize(12 + 4, 0);
    const Bytes pcm = ptHeader({{0x85, 400}, {0x88, 128}, {0x84, 22050}});
    putU32(b, 12, uint32_t(b.size() - 12));
    b.insert(b.end(), pcm.begin(), pcm.end());
    b.resize(128, 0);
    for (int i = 0; i < 400; ++i)
        put16(b, uint16_t(int16_t((i % 40 - 20) * 500)));
    return b;
}

// A movie of one key frame: four luma blocks, flat at three levels and one
// with a coefficient, then flat chroma (as nfs.unit.formats' movie).
Bytes movie() {
    MadBits bits;
    for (int dc : {10, -28, 0}) {
        bits.put(uint32_t(dc) & 0xff, 8);
        bits.code("10"); // the end of the block
    }
    bits.put(0, 8);
    bits.code("000001"); // escape
    bits.put(100, 10);
    bits.put(0, 6);
    bits.code("10");
    for (int i = 0; i < 2; ++i) {
        bits.put(0, 8);
        bits.code("10");
    }
    return madFrame('k', bits);
}

// The install, and the CD's files beside it (NFS3-CD, as findFolders looks
// for one).
void makeGame(const stdfs::path &root) {
    const stdfs::path install = root / "Need For Speed III";
    const stdfs::path cd = root / "NFS3-CD";
    write(install / "nfs3.exe", Bytes{'M', 'Z', 0, 0});
    write(install / "GameData/Tracks/trk000/tr00.frd", makeTrack());
    write(install / "GameData/CarModel/Diab/car.viv",
          makeViv({{"carp.txt", "Serial Number\n0\n"}, {"car00.tga", std::string()}}));
    const Bytes art = pictures();
    write(install / "FeData/art/title.fsh", art);
    write(install / "FeData/text/text.eng", strings());
    write(install / "GameData/Audio/SFX/sound.bnk", soundBank());
    write(cd / "nfs3.exe", Bytes{'M', 'Z', 0, 0});
    write(cd / "gamedata/audio/pc/alpirock.mus", Bytes(64, 0));
    write(cd / "fedata/movies/titleav.mad", movie());
}

// The format readers on the files made, on their own.
void readFormats(const stdfs::path &install, const stdfs::path &cd, test::Record &rec) {
    auto read = [](const stdfs::path &p) {
        std::ifstream in(p, std::ios::binary);
        return Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    Track track;
    if (Error err = parseTrack(read(install / "GameData/Tracks/trk000/tr00.frd"), track))
        rec.add("formats.frd", "error: " + err.message);
    else {
        Hash h;
        size_t vertices = 0;
        size_t polygons = 0;
        for (const auto &b : track.blocks) {
            for (const auto &v : b.vertices)
                h.f32(v[0]).f32(v[1]).f32(v[2]);
            vertices += b.vertices.size();
            polygons += b.polygons.size();
        }
        rec.add("formats.frd", std::to_string(track.blocks.size()) + " blocks, " + std::to_string(vertices) +
                                   " vertices, " + std::to_string(polygons) + " polygons " + h.hex());
    }
    VivArchive viv;
    if (Error err = viv.open(install / "GameData/CarModel/Diab/car.viv"))
        rec.add("formats.viv", "error: " + err.message);
    else {
        std::string names;
        for (const std::string &n : viv.list())
            names += (names.empty() ? "" : " ") + n;
        rec.add("formats.viv", names);
    }
    ShapeBank bank;
    if (Error err = parseShapeBank(read(install / "FeData/art/title.fsh"), bank))
        rec.add("formats.fsh", "error: " + err.message);
    else {
        Hash h;
        for (const Shape &s : bank.shapes) {
            image::Image img;
            if (!decodeShape(s, img))
                h.text(s.name).i32(img.w).i32(img.h).bytes(img.rgba);
        }
        rec.add("formats.fsh", std::to_string(bank.shapes.size()) + " pictures " + h.hex());
    }
    TextTable table;
    if (Error err = parseTextTable(read(install / "FeData/text/text.eng"), table))
        rec.add("formats.text", "error: " + err.message);
    else {
        Hash h;
        for (const std::string &s : table.strings)
            h.text(s);
        rec.add("formats.text", std::to_string(table.strings.size()) + " strings " + h.hex());
    }
    const Bytes bnk = read(install / "GameData/Audio/SFX/sound.bnk");
    SoundBank sounds;
    if (Error err = parseSoundBank(bnk, sounds))
        rec.add("formats.bnk", "error: " + err.message);
    else {
        Hash h;
        int decoded = 0;
        for (const auto &slot : sounds.slots) {
            audio::Sound s;
            if (slot && !decodeBankSound(bnk, *slot, s)) {
                ++decoded;
                h.i32(s.rate).bytes(s.samples.data(), s.samples.size() * 2);
            }
        }
        rec.add("formats.bnk",
                std::to_string(decoded) + " of " + std::to_string(sounds.slots.size()) + " sounds " + h.hex());
    }
    MadMovie mad;
    if (Error err = mad.open(read(cd / "fedata/movies/titleav.mad")))
        rec.add("formats.mad", "error: " + err.message);
    else {
        MadDecoder decoder;
        Hash h;
        int decoded = 0;
        for (size_t i = 0; i < mad.frames().size(); ++i)
            if (!mad.decodeFrame(decoder, i)) {
                ++decoded;
                Surface s;
                decoder.toSurface(s);
                h.bytes(s.pixels);
            }
        rec.add("formats.mad", std::to_string(decoded) + " of " + std::to_string(mad.frames().size()) + " frames, " +
                                   std::to_string(mad.width()) + "x" + std::to_string(mad.height()) + " " + h.hex());
    }
}

void engineTest(const stdfs::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("nfs");
    if (!engine)
        return test::fail("nfs isn't registered");
    const MetaViewer *viewer = findViewer("nfs");
    if (!viewer)
        return test::fail("nfs's viewer isn't registered");
    makeGame(tmp);
    const stdfs::path install = tmp / "Need For Speed III";

    // Found as the launcher finds it: in the install, and in the CD's copy.
    auto found = engine->detect(install);
    rec.add("detect.install", found.empty() ? "(none)" : found[0].gameId + " " + found[0].description);
    rec.add("detect.cd", int64_t(engine->detect(tmp / "NFS3-CD").size()));

    // What the engine finds there: the folders, and the files by kind.
    GameFolders folders = findFolders(install, {}, "nfs3.exe");
    rec.add("folders.cd", folders.cd.empty() ? "(none)" : folders.cd.lexically_relative(tmp).generic_string());
    GameFiles files;
    files.scan(folders);
    rec.add("files", int64_t(files.files().size()));
    rec.add("files.pictures", int64_t(files.withExtensions({".fsh", ".qfs"}).size()));
    rec.add("files.strings", int64_t(files.textTables().size()));

    readFormats(install, folders.cd, rec);

    // Without its CD the game won't start: the install alone isn't added,
    // the install with the CD beside it (or merged in, as an import has it) is.
    if (!engine->missingParts("nfs3", install, {}).empty())
        test::fail("the install with its CD beside it is said to need it");
    const stdfs::path alone = tmp / "alone" / "Need For Speed III";
    stdfs::create_directories(alone);
    stdfs::copy(install, alone, stdfs::copy_options::recursive);
    if (engine->missingParts("nfs3", alone, {}).empty())
        test::fail("the install without its CD isn't said to need it");
    if (!engine->missingParts("nfs3", alone, {{"cdpath", (tmp / "NFS3-CD").string()}}).empty())
        test::fail("the install with cdpath naming its CD is said to need it");
    if (!engine->missingParts("nfs3", tmp / "NFS3-CD", {}).empty())
        test::fail("the CD alone is said to need the CD");
    // NFS II SE's own reason, as no tracks are there, and not NFS III's.
    if (engine->missingParts("nfs2se", alone, {}).find("Need for Speed III") != std::string::npos)
        test::fail("NFS III's reason is given for NFS II SE");

    // Played in the viewer: each page in turn (Tab), with the keys its page
    // takes, then back to the launcher.
    // Played from the test's folder with the install named relative to it,
    // so the Info page, which shows the folders, draws the same on every
    // machine.
    struct InFolder {
        stdfs::path was = stdfs::current_path();
        explicit InFolder(const stdfs::path &dir) { stdfs::current_path(dir); }
        ~InFolder() { stdfs::current_path(was); }
    } inTmp(tmp);
    GameTarget target{"nfs3",
                      "nfs",
                      found.empty() ? "nfs3" : found[0].gameId,
                      "Need for Speed III",
                      "Need For Speed III",
                      tmp / "saves",
                      {},
                      {}};
    PlayingSystem sys;
    uint64_t at = 200;
    for (int page = 0; page < 12; ++page) {
        for (uint32_t k : {key::kDown, key::kRight, key::kSpace})
            sys.inputs.push_back({at += 50, keyDown(k)});
        sys.inputs.push_back({at += 200, keyDown(key::kTab)});
    }
    sys.inputs.push_back({at + 200, Event{EventType::kReturnToLauncher}});
    auto pages = viewer->create(sys, target);
    const Error err = pages->run();
    rec.add("run.result", err ? "error: " + err.message : std::string("ok"));
    rec.add("run.size", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
    std::string titles;
    for (const std::string &t : sys.titles) {
        if (titles.find(t) != std::string::npos)
            continue;
        titles += (titles.empty() ? "" : " / ") + t;
    }
    rec.add("run.titles", titles);
    for (const auto &[title, hash] : sys.screens)
        rec.add("run.screens " + title, std::to_string(sys.shown[title]) + " " + hash.hex());

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/nfs/data/engine-record.txt", "nfs.engine",
              "tests/engines/nfs/engine.cpp");

    // The game, as reluva runs it: the Play page alone, Tab going to the
    // game rather than to a viewer's page. The stand-in executable can't
    // start, which ends the run with why.
    // A copy of a race's music the game left (GameData/temp.mus) goes as
    // the page does; what else it wrote stays.
    const stdfs::path written = tmp / "saves" / "game";
    touch(written / "GameData" / "temp.mus");
    touch(written / "FeData" / "config" / "config.dat");
    PlayingSystem player;
    player.inputs.push_back({200, keyDown(key::kTab)});
    player.inputs.push_back({400, Event{EventType::kReturnToLauncher}});
    const Error gameErr = engine->create(player, target)->run();
    if (!gameErr || gameErr.message.find("Couldn't start the game") == std::string::npos)
        test::fail("the game's run: " + (gameErr ? gameErr.message : std::string("ok")));
    if (stdfs::exists(written / "GameData" / "temp.mus"))
        test::fail("the game's copy of a race's music is left in its save folder");
    if (!stdfs::exists(written / "FeData" / "config" / "config.dat"))
        test::fail("the game's settings went from its save folder");
    if (player.titles != std::vector<std::string>{"Reluva - Need for Speed III: Hot Pursuit"}) {
        std::string titles;
        for (const std::string &t : player.titles)
            titles += " [" + t + "]";
        test::fail("the game's window titles:" + titles);
    }
}

// NFS II SE's movie (dct.md): two 16x16 frames with no sound, each one
// macroblock of DC terms alone: Cr 40, Cb -40, the luma blocks 64, 0, -64
// and 0 (a reddish picture in four shades).
Bytes nfs2seMovie() {
    Bytes dct;
    for (int i = 0; i < 2; ++i) {
        dct.insert(dct.end(), {'m', 'T', 'C', 'D'});
        put32(dct, 16 + 18);
        put32(dct, 0);
        put16(dct, 16);
        put16(dct, 16);
        for (unsigned w : {5u, 0x3800u, 1u, 2u, 0xa2fu, 0x6210u, 0x2002u, 0xf020u, 0x200u})
            put16(dct, w);
    }
    return dct;
}

// NFS II SE: found as the launcher finds it, its folders and files, and
// the viewer's pages. Its program is a stand-in, not a program, so the
// game says it can't start it; without the CD's copy, it says where to
// put one.
void nfs2seTest(const stdfs::path &tmp) {
    test::Record rec;
    const MetaEngine *engine = findEngine("nfs");
    const MetaViewer *viewer = findViewer("nfs");
    if (!engine || !viewer)
        return test::fail("nfs or its viewer isn't registered");
    const stdfs::path install = tmp / "Need For Speed II SE";
    makeNfs2seInstall(install);
    makeNfs2seCd(tmp / "NFS2SE-CD");
    write(install / "GameData/Audio/SFX/sound.bnk", soundBank());
    write(tmp / "NFS2SE-CD/FEDATA/PC/MOVIES/CALAAV.DCT", nfs2seMovie());
    // The front end's strings, with their places (text.md).
    Bytes text;
    for (const auto &[x, offset] : {std::pair{168, 24}, std::pair{620, 29}}) {
        text.insert(text.end(), {18, 2, 2, 1});
        put16(text, unsigned(x));
        put16(text, 126);
        put32(text, uint32_t(offset));
    }
    putText(text, "game", 5);
    putText(text, "RACE", 5);
    write(install / "FeData/pc/text/TEXT.ENG", text);
    // The HUD's palette, and a pause screen's picture without one, which
    // the Textures page shows in it (fsh.md).
    Bytes palette;
    putShapeHeader(palette, 0x2a, 0, 2, 1, 0, 0, 0, 0);
    palette.insert(palette.end(), {0, 0, 0, 255, 0, 200, 255, 255});
    write(install / "GameData/DashHud/pc/HUD.FSH", makeShapeBank({{"!pal", palette}}));
    Bytes pause;
    putShapeHeader(pause, 0x7b, 0, 4, 2, 0, 0, 0, 0);
    pause.insert(pause.end(), {0, 1, 1, 0, 1, 0, 0, 1});
    write(install / "GameData/Pause/PAUSEEN.QFS", makeShapeBank({{"head", pause}}));

    auto found = engine->detect(install);
    rec.add("detect.install", found.empty() ? "(none)" : found[0].gameId + " " + found[0].description);
    found = engine->detect(tmp / "NFS2SE-CD");
    rec.add("detect.cd", found.empty() ? "(none)" : found[0].gameId + " " + found[0].description);
    const GameFolders folders = findFolders(install, {}, "nfs2sen.exe");
    rec.add("folders.cd", folders.cd.empty() ? "(none)" : folders.cd.lexically_relative(tmp).generic_string());
    rec.add("missing parts.with cd", engine->missingParts("nfs2se", install, {}));

    // Played from the test's folder, the install named relative to it, so
    // the Status page, which shows the folders, draws the same everywhere.
    struct InFolder {
        stdfs::path was = stdfs::current_path();
        explicit InFolder(const stdfs::path &dir) { stdfs::current_path(dir); }
        ~InFolder() { stdfs::current_path(was); }
    } inTmp(tmp);
    GameTarget target{"nfs2se", "nfs", "nfs2se", "Need for Speed II SE", "Need For Speed II SE", tmp / "saves", {}, {}};

    // The viewer: each page in turn, then back to the launcher.
    PlayingSystem sys;
    uint64_t at = 200;
    for (int page = 0; page < 8; ++page) {
        sys.inputs.push_back({at += 50, keyDown(key::kDown)});
        sys.inputs.push_back({at += 200, keyDown(key::kTab)});
    }
    sys.inputs.push_back({at + 200, Event{EventType::kReturnToLauncher}});
    const Error err = viewer->create(sys, target)->run();
    rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
    std::string titles;
    for (const std::string &t : sys.titles)
        if (titles.find(t) == std::string::npos)
            titles += (titles.empty() ? "" : " / ") + t;
    rec.add("viewer.titles", titles);
    for (const auto &[title, hash] : sys.screens)
        rec.add("viewer.screens " + title, std::to_string(sys.shown[title]) + " " + hash.hex());

    // The game: its Play page, which can't start the stand-in.
    PlayingSystem player;
    player.inputs.push_back({200, keyDown(key::kTab)});
    player.inputs.push_back({400, keyDown(key::kEscape)});
    const Error gameErr = engine->create(player, target)->run();
    rec.add("game.result", gameErr ? "error: " + gameErr.message : std::string("ok"));
    for (const auto &[title, hash] : player.screens)
        rec.add("game.screens " + title, std::to_string(player.shown[title]) + " " + hash.hex());

    // Without the CD's copy, the game says where its tracks are.
    stdfs::create_directories(tmp / "put away");
    stdfs::rename(tmp / "NFS2SE-CD", tmp / "put away/NFS2SE-CD");
    PlayingSystem noCd;
    const Error noCdErr = engine->create(noCd, target)->run();
    rec.add("game.without cd", noCdErr ? "error: " + noCdErr.message : std::string("ok"));
    // The launcher won't add the install alone, but Locate Game takes it
    // with cdpath= naming where the CD's copy went.
    rec.add("missing parts.without cd", engine->missingParts("nfs2se", install, {}));
    rec.add("missing parts.cdpath",
            engine->missingParts("nfs2se", install, {{"cdpath", (tmp / "put away/NFS2SE-CD").string()}}));

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/nfs/data/engine-record-nfs2se.txt", "nfs.engine",
              "tests/engines/nfs/engine.cpp");
}

// A music file of one segment, 16-bit PCM stereo, of two samples.
Bytes music() {
    auto chunk = [](Bytes &out, const char *tag, const Bytes &body) {
        out.insert(out.end(), tag, tag + 4);
        put32(out, uint32_t(8 + body.size()));
        out.insert(out.end(), body.begin(), body.end());
    };
    Bytes mus;
    chunk(mus, "SCHl", ptHeader({{0x82, 2}, {0x85, 2}}));
    Bytes count;
    put32(count, 1);
    chunk(mus, "SCCl", count);
    Bytes pcm;
    put32(pcm, 2);
    for (int v : {1, -1, 2, -2})
        put16(pcm, unsigned(v));
    chunk(mus, "SCDl", pcm);
    chunk(mus, "SCEl", {});
    return mus;
}

// Verify Game Files checks the release's files and every viv under GameData;
// in an import, with the CD's files in the same folder, its music and movies.
void verifyTest(const std::filesystem::path &tmp) {
    makeGame(tmp);
    const stdfs::path import = tmp / "import";
    stdfs::copy(tmp / "Need For Speed III", import, stdfs::copy_options::recursive);
    // The CD's files where an import puts them: in the install's own folders.
    const stdfs::path mus = import / "GameData/Audio/pc/alpirock.mus";
    const stdfs::path mad = import / "FeData/movies/titleav.mad";
    write(mus, music());
    write(mad, movie());
    test::checkVerifyGameFiles("nfs", "nfs3", tmp / "Need For Speed III", "nfs3.exe", "GameData/CarModel/Diab/car.viv");
    makeNfs2seInstall(tmp / "Need For Speed II SE");
    test::checkVerifyGameFiles("nfs", "nfs2se", tmp / "Need For Speed II SE", "nfs2sen.exe",
                               "GameData/Sim/CarData/CARDATA.VIV");

    const MetaEngine *engine = findEngine("nfs");
    if (!engine)
        return test::fail("nfs isn't registered");
    if (Error err = engine->verifyGameFiles("nfs3", import))
        return test::fail("a whole import fails Verify Game Files: " + err.message);
    write(mad, Bytes{'M', 'A', 'D', 'k'});
    write(mus, Bytes(64, 0));
    const Error err = engine->verifyGameFiles("nfs3", import);
    for (const char *named : {"titleav.mad", "alpirock.mus"})
        if (!err || err.message.find(named) == std::string::npos)
            test::fail(std::string("Verify Game Files doesn't name the damaged ") + named + ": " +
                       (err ? err.message : std::string("passed")));
}

} // namespace

static const reluva::test::Suite kSuite("nfs.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                            {"nfs2se", [](const std::filesystem::path &tmp) { nfs2seTest(tmp); }},
                                            {"verify game files", verifyTest},
                                        });
