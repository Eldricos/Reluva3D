// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install, a DVD's image and the patches of its own,
// takes the engine through what the launcher does with them (Add Game,
// Import Game from each, starting it), and writes what happens into a
// record (counts, checksums:
// tests/support/record.h), compared with
// tests/engines/stlegacy/data/engine-record.txt.
//
//   reluva-tests stlegacy.engine [--update]
//
// The game isn't played yet, so starting it ends at once with the reason.
// Then each of the data viewer's pages, every item drawn, from files of
// each kind made up here, and the viewer as reluva-viewer runs it.

#include "audio/wav.h"
#include "common/events.h"
#include "common/headless_system.h"
#include "engines/registry.h"
#include "engines/stlegacy/pages/pages.h"
#include "engines/viewer_registry.h"
#include "image/dds.h"
#include "image/image.h"

#include "tests/common/data/tone440_ogg.h"
#include "tests/engines/stlegacy/fixtures.h"
#include "tests/support/iso_writer.h"
#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"
#include "tests/support/zip_writer.h"

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;

namespace {

void write(const std::filesystem::path &file, const std::string &text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// The files detection knows, some of the others, and the DirectX setup.
void makeInstall(const std::filesystem::path &dir) {
    write(dir / "Legacy.exe", "a program");
    write(dir / "NetworkManager.dll", "a library");
    write(dir / "db.pak", "a database");
    write(dir / "I AM AN ENGLISH FILE.txt", "a marker");
    write(dir / "Readme.txt", "the readme");
    write(dir / "Input.map", "keys");
    write(dir / "odf/ships/a.odf", "an object");
    write(dir / "Textures/DDS/weapon empty.dds", "a texture");
    write(dir / "odf/chunkgen/e.odf", "");
    write(dir / "DirectX/DXSETUP.exe", "Microsoft's");
    write(dir / "DirectX/dxnt.cab", "Microsoft's");
}

// A picture of 8 by 8 in four colours, as a DDS file of one level.
std::vector<uint8_t> makeTexture() {
    image::dds::Texture tex;
    tex.width = tex.height = 8;
    tex.format.flags = image::dds::PixelFormat::kRgb | image::dds::PixelFormat::kAlphaPixels;
    tex.format.bits = 32;
    tex.format.r = 0x00ff0000;
    tex.format.g = 0x0000ff00;
    tex.format.b = 0x000000ff;
    tex.format.a = 0xff000000;
    std::vector<uint8_t> pixels;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            const bool right = x >= 4;
            const bool down = y >= 4;
            pixels.insert(pixels.end(), {uint8_t(right ? 255 : 0), uint8_t(down ? 255 : 0), 128, 255});
        }
    return image::dds::write(tex, pixels);
}

// An install of one file or two of each kind the viewer shows, and of the
// cases it shows as unsupported: no db.pak, so the definitions are loose.
void makeViewerInstall(const std::filesystem::path &dir) {
    using namespace stlegacy::testing;
    writeBytes(dir / "M3D/F_Ship.M3D", makeModel(2.06f, stlegacy::M3dMesh::kNormals).data);
    Bytes old;
    old.raw("StarTrekDB").f32(1.2f).u16(0);
    writeBytes(dir / "M3D/Old.M3D", old.data);
    writeBytes(dir / "M3D/chunks/f_ship_root.m3d", makeChunkMaterials().data);
    writeBytes(dir / "M3D/chunks/f_ship_root1.m3d", makeChunkGeometry().data);
    writeBytes(dir / "Textures/DDS/hulltex.dds", makeTexture());
    writeBytes(dir / "Textures/DDS/plate.dds", makeTexture());
    writeBytes(dir / "Textures/DDS/FontTest_8a.dds", makeTexture());
    writeBytes(dir / "Textures/DDS/broken.dds", {'D', 'D', 'S', ' ', 1, 2, 3});
    image::Image tga;
    tga.w = 2;
    tga.h = 2;
    tga.rgba.assign(16, 200);
    writeBytes(dir / "Textures/RGB/pic.tga", image::encodeTga(tga, true));
    write(dir / "Sprites/test.spr", "sprite_table\n@reference 8\nhull hulltex 0 0 4 4 @anim fade\n"
                                    "lost gone 0 0 4 4\n");
    write(dir / "Sprites/FontTest_8.spr", "sprite_table\n@reference 8\n@animation t_uv\noffset 3 0.0 step\n"
                                          "@keyframes\n0 0\n2 0\n4 4\n@animation t_w\nwidth 3 0.0 step\n"
                                          "@keyframes\n2\n2\n3\npagea FontTest_8a 0 0 0 4 @anim=t_uv @anim=t_w\n");
    audio::Sound tone;
    tone.rate = 22050;
    tone.channels = 1;
    for (int i = 0; i < 2205; ++i)
        tone.samples.push_back(int16_t((i % 50 - 25) * 800));
    writeBytes(dir / "sounds/effects/tone.wav", audio::encodePcmWav(tone));
    write(dir / "sounds/effects/broken.wav", "RIFF");
    writeBytes(dir / "sounds/music/tone.ogg", std::vector<uint8_t>(std::begin(kTone440Ogg), std::end(kTone440Ogg)));
    write(dir / "Db/dbsound.csv", "//NAME,FILENAME\ntone_1,tone.wav,0.8,0\ntone_2,TONE.WAV,0.5,1\n");
    write(dir / "Db/dbmusic.csv", "//NAME,FILENAME\nmusic_1,tone.ogg,0.6,1,Low,All,None\n");
    writeBytes(dir / "animations/test.bik", makeMovie(3));
    write(dir / "animations/broken.bik", "not a movie");
    write(dir / "odf/ships/a.odf", "#include \"b.odf\"\nkey = 1\n");
    write(dir / "odf/ships/b.odf", "key = 2\nother = 3\n#include \"missing.odf\"\n");
    writeBytes(dir / "sol/made.sol", makeMap(3021, true).out.data);
    write(dir / "sol/broken.sol", "version [1] =\n3021\nBinaryMode [1] =\nfalse\n");
}

// The headless System with a player: keys at given times, each screen shown counted.
class PlayingSystem : public HeadlessSystem {
public:
    std::vector<std::pair<uint64_t, uint32_t>> keys;
    std::vector<std::string> titles;

    void setWindowTitle(const std::string &t) override {
        if (titles.empty() || titles.back() != t)
            titles.push_back(t);
    }
    bool pollEvent(Event &ev) override {
        if (_next >= keys.size() || keys[_next].first > getMillis())
            return false;
        ev = Event{};
        ev.type = EventType::kKeyDown;
        ev.key = keys[_next++].second;
        return true;
    }

private:
    size_t _next = 0;
};

// Each page, every item drawn and a key of its own pressed; then the viewer
// run as reluva-viewer runs it, Tab through every page and Esc. The 3D
// pages are recorded by what they say alone, as their pixels are drawn in
// floating point.
void viewerTest(test::Record &rec, const std::filesystem::path &dir) {
    makeViewerInstall(dir);
    stlegacy::ViewerData data;
    if (Error err = data.open(dir))
        return rec.fail("viewer.open", err.message);
    rec.add("viewer.tables", int64_t(data.tables.size()));
    Surface screen;
    screen.create(stlegacy::kViewerW, stlegacy::kViewerH, PixelFormat::kRGBA32);
    for (auto &page : stlegacy::makePages(data)) {
        const std::string name = page->name();
        const std::string step = "page." + name;
        const bool flat = name != "Models" && name != "Chunks";
        rec.add(step + ".items", int64_t(page->count()));
        test::Hash pixels;
        size_t firstShown = page->count();
        for (size_t i = 0; i < page->count(); ++i) {
            page->select(i);
            page->draw(screen);
            if (page->shown() && firstShown == page->count())
                firstShown = i;
            rec.add(step + (page->shown() ? ".shown" : ".not_shown"), page->status());
            if (flat)
                pixels.bytes(screen.pixels);
        }
        if (page->count() == 0)
            continue;
        if (flat)
            rec.add(step + ".drawn", pixels.hex());
        page->select(firstShown); // the first, when none is shown
        const uint32_t key = name == "Models"     ? uint32_t('n')
                             : name == "Chunks"   ? uint32_t('t')
                             : name == "Textures" ? uint32_t('a')
                             : name == "Sprites"  ? uint32_t('t')
                             : name == "Fonts"    ? uint32_t('+')
                             : name == "Movies"   ? uint32_t('.')
                             : name == "ODFs"     ? uint32_t('p')
                             : name == "Maps"     ? uint32_t('o')
                                                  : uint32_t(key::kSpace);
        rec.add(step + ".key", page->handleKey(key) ? "changed" : "unchanged");
        page->draw(screen);
        rec.add(step + ".after_key",
                flat ? page->status() + " " + test::Hash().bytes(screen.pixels).hex() : page->status());
        page->leave();
    }

    const MetaViewer *viewer = findViewer("stlegacy");
    if (!viewer)
        return rec.fail("viewer", "stlegacy's viewer isn't registered");
    PlayingSystem sys;
    for (uint64_t i = 0; i < 10; ++i)
        sys.keys.emplace_back(100 + i * 100, key::kTab);
    sys.keys.emplace_back(1200, key::kEscape);
    GameTarget target;
    target.engineId = "stlegacy";
    target.gameId = "stlegacy";
    target.description = "Made up";
    target.path = dir;
    const Error err = viewer->create(sys, target)->run();
    rec.add("viewer.result", err ? "error: " + err.message : std::string("ok"));
    rec.add("viewer.window", std::to_string(sys.width()) + "x" + std::to_string(sys.height()));
    rec.add("viewer.left", sys.getMillis() < 2000 ? "by Esc" : "late");
    rec.add("viewer.titles", int64_t(sys.titles.size()));
    rec.add("viewer.title", sys.titles.empty() ? std::string() : sys.titles.back());
}

std::string described(const std::vector<DetectedGame> &found) {
    std::string out;
    for (const DetectedGame &g : found)
        out += (out.empty() ? "" : "; ") + g.gameId + " " + g.description + " (" + g.language + ", " + g.platform + ")";
    return out;
}

void engineTest(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("stlegacy");
    if (!engine)
        return test::fail("stlegacy isn't registered");
    test::Record rec;
    std::filesystem::create_directories(tmp / "empty");
    rec.add("detect.empty", static_cast<int64_t>(engine->detect(tmp / "empty").size()));
    rec.add("import.empty", static_cast<int64_t>(engine->planImport(tmp / "empty").size()));

    const std::filesystem::path install = tmp / "install";
    makeInstall(install);
    const std::vector<DetectedGame> found = engine->detect(install);
    rec.add("detect.install", static_cast<int64_t>(found.size()));
    rec.add("detect.install.game", described(found));
    const GameTitleInfo title = engine->titleInfo("stlegacy", install);
    rec.add("title", title.name + "; version '" + title.version + "'; language '" + title.language + "'");

    const std::vector<ImportPlan> plans = engine->planImport(install);
    rec.add("import.plans", static_cast<int64_t>(plans.size()));
    if (plans.size() == 1) {
        const ImportPlan &plan = plans[0];
        rec.add("import.game", plan.game.description);
        test::Hash files;
        int64_t inDirectX = 0;
        for (const ImportPlan::File &f : plan.files) {
            files.text(f.to).i32(static_cast<int32_t>(f.size));
            inDirectX += f.to.rfind("DirectX/", 0) == 0 ? 1 : 0;
        }
        rec.add("import.files",
                std::to_string(plan.files.size()) + " " + std::to_string(plan.totalBytes()) + " " + files.hex());
        rec.add("import.directx", inDirectX);
        for (const std::string &note : plan.notes)
            rec.add("import.note", note);
        rec.add("import.labels", plan.addPatchLabel + "|" + plan.addFolderLabel + "|" + plan.incomplete);
        const Error copied = runImport(plan, tmp / "game", nullptr);
        rec.add("imported", copied ? copied.message : "ok");
        rec.add("imported.detect", described(engine->detect(tmp / "game")));
        rec.add("imported.verify", engine->verifyGameFiles("stlegacy", tmp / "game") ? "fails" : "passes");
    }

    // Import Game from the DVD's image: its files out of the setup's cabinets.
    std::vector<test::IsoEntry> disc;
    for (auto &[name, bytes] : stlegacy::testing::makeDvd())
        disc.push_back({name, bytes});
    test::writeFile(tmp / "dvd/stl.iso", test::makeIsoImage(disc, "Star Trek Legacy"));
    const std::vector<ImportPlan> fromDvd = engine->planImport(tmp / "dvd");
    rec.add("dvd.plans", static_cast<int64_t>(fromDvd.size()));
    if (fromDvd.size() == 1) {
        const ImportPlan &plan = fromDvd[0];
        rec.add("dvd.game", plan.game.description + " (" + plan.game.language + ")");
        test::Hash files;
        for (const ImportPlan::File &f : plan.files)
            files.text(f.to).i32(static_cast<int32_t>(f.size));
        rec.add("dvd.files",
                std::to_string(plan.files.size()) + " " + std::to_string(plan.totalBytes()) + " " + files.hex());
        for (const std::string &note : plan.notes)
            rec.add("dvd.note", note);
        rec.add("dvd.labels", plan.addPatchLabel + "|" + plan.addFolderLabel + "|" + plan.incomplete);
        const Error copied = runImport(plan, tmp / "from-dvd", nullptr);
        rec.add("dvd.imported", copied ? copied.message : "ok");
        test::Hash contents;
        for (const stlegacy::testing::DvdFile &f : stlegacy::testing::dvdFiles()) {
            std::ifstream in(tmp / "from-dvd" / f.path, std::ios::binary);
            contents.text(f.path).text(std::string(std::istreambuf_iterator<char>(in), {}));
        }
        rec.add("dvd.imported.files", contents.hex());
        rec.add("dvd.imported.detect", described(engine->detect(tmp / "from-dvd")));
        rec.add("dvd.imported.verify", engine->verifyGameFiles("stlegacy", tmp / "from-dvd") ? "fails" : "passes");

        // Both patches added, as Import Game's Add Patch... does: their files over the DVD's.
        ImportPlan patched = plan;
        for (const char *version : {"1.1", "1.2"}) {
            const std::filesystem::path exe = tmp / ("patch" + std::string(version) + ".exe");
            test::writeFile(exe, stlegacy::testing::makePatch(version));
            std::string message;
            rec.add(std::string("dvd.patch.") + version,
                    engine->addToImport(patched, exe, message) ? "added" : message);
        }
        rec.add("dvd.patched.game", patched.game.description);
        test::Hash patchedFiles;
        for (const ImportPlan::File &f : patched.files)
            patchedFiles.text(f.to).i32(static_cast<int32_t>(f.size));
        rec.add("dvd.patched.files", std::to_string(patched.files.size()) + " " + std::to_string(patched.totalBytes()) +
                                         " " + patchedFiles.hex());
        rec.add("dvd.patched.note", patched.notes.back());
        rec.add("dvd.patched.labels", patched.addPatchLabel + "|" + patched.addFolderLabel);
        const Error patchedCopy = runImport(patched, tmp / "patched", nullptr);
        rec.add("dvd.patched.imported", patchedCopy ? patchedCopy.message : "ok");
    }

    // Started, it says why it can't be played, and the launcher shows that.
    HeadlessSystem system;
    GameTarget target;
    target.engineId = "stlegacy";
    target.gameId = "stlegacy";
    target.description = found.empty() ? "" : found[0].description;
    target.path = install;
    const Error ran = engine->create(system, target)->run();
    rec.add("run", ran ? ran.message : "ran");
    // With Developer: Native Game on, the native game's skeleton, which
    // stops at the made-up install's db.pak, not a real one.
    target.settings["native_game"] = "1";
    const Error native = engine->create(system, target)->run();
    rec.add("run.native", native ? native.message : "ran");

    viewerTest(rec, tmp / "viewer");

    rec.check(RELUVA_SOURCE_DIR "/tests/engines/stlegacy/data/engine-record.txt", "stlegacy.engine",
              "tests/engines/stlegacy/engine.cpp");
}

// A whole install passes Verify Game Files, and one without db.pak fails.
void verifyTest(const std::filesystem::path &tmp) {
    makeInstall(tmp / "install");
    test::checkVerifyGameFiles("stlegacy", "stlegacy", tmp / "install", "db.pak");
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.engine",
                                        {
                                            {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                            {"verify game files", verifyTest},
                                        });
