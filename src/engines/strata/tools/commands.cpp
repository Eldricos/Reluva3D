// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Strata commands: making a project, checking its maps, and
// drawing a map from a place in it, for working on the engine and on
// games made with it.

#include "common/headless_system.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "engines/strata/app/content.h"
#include "engines/strata/content/paint.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/sounds.h"
#include "engines/strata/content/sprites.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/editor/checks.h"
#include "engines/strata/game/things.h"
#include "engines/strata/pack.h"
#include "engines/strata/game/world_rules.h"
#include "engines/strata/formats/map_file.h"
#include "engines/strata/project.h"
#include "engines/strata/render/renderer.h"
#include "engines/strata/starter/demo.h"
#include "engines/strata/tools/render_args.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::strata;

bool writePng(const Palette &palette, const Frame &frame, const char *path) {
    image::Image img;
    img.w = frame.w;
    img.h = frame.h;
    img.rgba.resize(size_t(frame.w) * size_t(frame.h) * 4);
    for (size_t i = 0; i < frame.px.size(); ++i) {
        const Color c = palette.colors()[frame.px[i]];
        img.rgba[i * 4] = c.r;
        img.rgba[i * 4 + 1] = c.g;
        img.rgba[i * 4 + 2] = c.b;
        img.rgba[i * 4 + 3] = 255;
    }
    const auto png = image::encodePng(img);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    if (!out) {
        std::fprintf(stderr, "couldn't write %s\n", path);
        return false;
    }
    return true;
}

// The map `name` of the project in `where`, or of the built-in demo when `where` is "demo".
bool loadNamedMap(const std::string &where, const std::string &name, TextureSet &textures, Level &out) {
    if (where == "demo") {
        for (auto &[mapName, level] : Demo::build(textures).maps)
            if (mapName == name) {
                out = std::move(level);
                return true;
            }
        std::fprintf(stderr, "the demo has no map %s\n", name.c_str());
        return false;
    }
    Project project;
    UnpackedPack unpacked;
    if (Error e = loadProject(where, project, unpacked)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    std::vector<std::string> warnings;
    textures.loadFolder(project.folder(kTexturesFolder), warnings);
    for (const std::string &w : warnings)
        std::fprintf(stderr, "%s\n", w.c_str());
    if (Error e = loadMap(project.mapFile(name), textures, out)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    return true;
}

// new <folder> [empty]: a project to start from, the demo's or one room.
int cmdNew(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool strata new <folder> [empty]\n");
        return 2;
    }
    const bool empty = argc > 3 && std::strcmp(argv[3], "empty") == 0;
    if (Error e = writeStarterProject(argv[2], empty)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::printf("made %s in %s\n", empty ? "an empty project" : "the demo project", argv[2]);
    return 0;
}

// render <project|demo> <map> <out.png> [x y z angle pitch] [w h]: the map seen from there.
int cmdRender(int argc, char **argv) {
    RenderArguments args;
    if (argc < 5 || !readRenderArguments(std::vector<std::string>(argv + 5, argv + argc), args)) {
        std::fprintf(stderr,
                     "usage: reluva-tool strata render <project folder|demo> <map> <out.png> "
                     "[x y z angle pitch [width height]], pitch from -1 to 1, the size from 1 to %d\n",
                     kMaxRenderSize);
        return 2;
    }
    Palette palette;
    TextureSet textures(palette);
    Level level;
    if (!loadNamedMap(argv[2], argv[3], textures, level))
        return 1;
    Camera cam;
    if (args.from) {
        cam = *args.from;
    } else {
        for (const Thing &t : level.things)
            if (t.type == "player1") {
                cam.pos = t.pos;
                cam.angle = radians(t.angle);
            }
    }
    cam.sector = level.sectorAt(cam.pos);
    if (!args.from && cam.sector != kNone)
        cam.z = level.sectors[size_t(cam.sector)].floorZ + rules::kViewHeight;
    Renderer renderer(palette, textures);
    Frame frame;
    frame.create(args.width, args.height);
    renderer.render(level, cam, {}, 0, frame);
    return writePng(palette, frame, argv[4]) ? 0 : 1;
}

// sprites <out.png> [scale]: every built-in sprite frame on one sheet, with its name.
int cmdSprites(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool strata sprites <out.png> [scale]\n");
        return 2;
    }
    constexpr int kCell = 128;
    constexpr int kColumns = 12;
    // No wider than render draws.
    constexpr int kMaxScale = kMaxRenderSize / (kCell * kColumns);
    const std::optional<float> read = argc > 3 ? readNumber(argv[3], 1, kMaxScale, true) : 2.0f;
    if (!read) {
        std::fprintf(stderr, "the scale is a whole number from 1 to %d\n", kMaxScale);
        return 2;
    }
    const int scale = int(*read);
    Palette palette;
    SpriteSet sprites(palette);
    const std::vector<std::string> names = sprites.names();
    const int rows = int(names.size() + kColumns - 1) / kColumns;
    Frame sheet;
    sheet.create(kCell * kColumns * scale, (kCell + 12) * rows * scale, rampIndex(kTeal, 4));
    for (size_t i = 0; i < names.size(); ++i) {
        const SpriteFrame &f = sprites.get(names[i]);
        const int cx = int(i % kColumns) * kCell * scale;
        const int cy = int(i / kColumns) * (kCell + 12) * scale;
        for (int x = 0; x < f.w && x < kCell; ++x)
            for (int y = 0; y < f.h && y < kCell; ++y)
                if (const uint8_t c = f.px[size_t(x * f.h + y)]; c != kTransparent)
                    for (int sy = 0; sy < scale; ++sy)
                        for (int sx = 0; sx < scale; ++sx)
                            sheet.row(cy + y * scale + sy)[cx + x * scale + sx] = c;
        paint::Pic label(kCell, 12, rampIndex(kTeal, 4));
        paint::text(label, 1, 2, names[i].substr(0, 20), rampIndex(kGray, 15));
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < kCell; ++x)
                for (int sy = 0; sy < scale; ++sy)
                    for (int sx = 0; sx < scale; ++sx)
                        sheet.row(cy + (kCell + y) * scale + sy)[cx + x * scale + sx] = label.at(x, y);
    }
    return writePng(palette, sheet, argv[2]) ? 0 : 1;
}

// A project's content as the game loads it, its warnings on stderr; Strata's own for "demo".
bool loadContent(const std::string &where, Content &content, UnpackedPack &unpacked) {
    if (where == "demo")
        return true;
    Project project;
    if (Error e = loadProject(where, project, unpacked)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    content.load(project);
    for (const std::string &w : content.warnings)
        std::fprintf(stderr, "%s\n", w.c_str());
    return true;
}

// things [project folder|demo]: every thing's and weapon's settings, as things.ini would set them.
int cmdThings(int argc, char **argv) {
    Content content;
    UnpackedPack unpacked;
    if (!loadContent(argc > 2 ? argv[2] : "demo", content, unpacked))
        return 1;
    std::fputs(content.things.settingsText(content.sounds.names()).c_str(), stdout);
    return 0;
}

// textures <out.png> [project folder|demo]: every texture on one sheet, each under its name.
int cmdTextures(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool strata textures <out.png> [project folder|demo]\n");
        return 2;
    }
    Content content;
    UnpackedPack unpacked;
    if (!loadContent(argc > 3 ? argv[3] : "demo", content, unpacked))
        return 1;
    constexpr int kCell = 128;
    constexpr int kLabel = 12;
    constexpr int kColumns = 8;
    const TextureSet &textures = content.textures;
    std::vector<int> shown;
    for (int i = 0; i < textures.size(); ++i)
        if (!textures[i].missing && textures[i].width > 0 && textures[i].height > 0)
            shown.push_back(i);
    const int rows = (int(shown.size()) + kColumns - 1) / kColumns;
    const uint8_t back = rampIndex(kTeal, 4);
    Frame sheet;
    sheet.create(kCell * kColumns, (kCell + kLabel) * std::max(rows, 1), back);
    for (size_t n = 0; n < shown.size(); ++n) {
        const Texture &t = textures[shown[n]];
        const int cx = int(n % kColumns) * kCell;
        const int cy = int(n / kColumns) * (kCell + kLabel);
        // One larger than a cell (the sky) is shown smaller, a whole number of its pixels to each of the sheet's.
        const int step = (std::max(t.width, t.height) + kCell - 1) / kCell;
        const uint8_t *px = t.pixels(0);
        for (int x = 0; x * step < t.width; ++x)
            for (int y = 0; y * step < t.height; ++y)
                if (const uint8_t c = px[size_t(x * step * t.height + y * step)]; c != kTransparent)
                    sheet.row(cy + y)[cx + x] = c;
        const std::string name = t.name + (t.frames.size() > 1 ? " *" : "") + (t.builtIn ? "" : " +");
        paint::Pic label(kCell, kLabel, back);
        paint::text(label, 1, 2, name.substr(0, 20), rampIndex(kGray, 15));
        for (int y = 0; y < kLabel; ++y)
            for (int x = 0; x < kCell; ++x)
                sheet.row(cy + kCell + y)[cx + x] = label.at(x, y);
    }
    return writePng(content.palette, sheet, argv[2]) ? 0 : 1;
}

// check <project folder|demo>: the project's problems and every map's, as the editor's Checks lists them.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool strata check <project folder|demo>\n");
        return 2;
    }
    CheckReport report;
    if (Error e = checkAll(argv[2], report)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    for (const std::string &line : report.lines)
        std::printf("%s\n", line.c_str());
    return report.errors > 0 ? 1 : 0;
}

// pack <project folder> <out.spak>: the game in one file, once the checks find no errors in it.
int cmdPack(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool strata pack <project folder> <out%s>\n", kPackExtension);
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    std::error_code ec;
    if (!std::filesystem::is_regular_file(dir / kProjectFile, ec)) {
        std::fprintf(stderr, "no %s in %s: pack a project's own folder\n", kProjectFile, argv[2]);
        return 1;
    }
    CheckReport report;
    if (Error e = checkAll(argv[2], report)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    if (report.errors > 0) {
        for (const std::string &line : report.lines)
            if (line.find("error: ") != std::string::npos)
                std::fprintf(stderr, "%s\n", line.c_str());
        std::fprintf(stderr, "not packed: the checks found %d error%s, which would spoil the game\n", report.errors,
                     report.errors == 1 ? "" : "s");
        return 1;
    }
    size_t count = 0;
    if (Error e = writePack(dir, argv[3], &count)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    const auto size = std::filesystem::file_size(argv[3], ec);
    std::printf("packed %zu files in %s (%llu KiB)\n", count, argv[3], (unsigned long long)(size / 1024));
    std::printf("to play it, put it in a folder of its own and add that folder to Reluva\n");
    return 0;
}

// unpack <pack.spak> <folder>: a pack's files back in a project folder, to edit them.
int cmdUnpack(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool strata unpack <pack%s> <new folder>\n", kPackExtension);
        return 2;
    }
    if (Error e = unpack(argv[2], argv[3])) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return 1;
    }
    std::printf("unpacked %s into %s\n", argv[2], argv[3]);
    return 0;
}

// plan <project folder|demo> <map> <out.png> [scale]: the map from above, as the editor draws it, in 8 bits.
int cmdPlan(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool strata plan <project folder|demo> <map> <out.png> [pixels a unit]\n");
        return 2;
    }
    const std::optional<float> read = argc > 5 ? readNumber(argv[5], 1.0f / 64, 16, false) : 0.5f;
    if (!read) {
        std::fprintf(stderr, "pixels a unit is a number from 1/64 (0.015625) to 16\n");
        return 2;
    }
    const float scale = *read;
    Palette palette;
    TextureSet textures(palette);
    Level level;
    if (!loadNamedMap(argv[2], argv[3], textures, level))
        return 1;
    const Box &b = level.bounds();
    const int margin = 16;
    if ((b.max.x - b.min.x) * scale + margin * 2 > kMaxRenderSize ||
        (b.max.y - b.min.y) * scale + margin * 2 > kMaxRenderSize) {
        std::fprintf(stderr, "at %g pixels a unit the plan would be wider or taller than %d pixels\n", double(scale),
                     kMaxRenderSize);
        return 2;
    }
    Frame f;
    f.create(int((b.max.x - b.min.x) * scale) + margin * 2, int((b.max.y - b.min.y) * scale) + margin * 2,
             rampIndex(Ramp::kGray, 2));
    auto at = [&](Vec2 p) {
        return Vec2{(p.x - b.min.x) * scale + float(margin), (b.max.y - p.y) * scale + float(margin)};
    };
    auto plot = [&](int x, int y, uint8_t c) {
        if (x >= 0 && y >= 0 && x < f.w && y < f.h)
            f.row(y)[x] = c;
    };
    for (const Wall &w : level.walls) {
        const Vec2 p0 = at(level.start(w));
        const Vec2 p1 = at(level.end(w));
        const uint8_t c = w.special      ? rampIndex(Ramp::kTeal, 26)
                          : w.twoSided() ? rampIndex(Ramp::kGray, 14)
                                         : rampIndex(Ramp::kGray, 30);
        const int steps = int(std::max(std::fabs(p1.x - p0.x), std::fabs(p1.y - p0.y))) + 1;
        for (int i = 0; i <= steps; ++i) {
            const float t = float(i) / float(steps);
            plot(int(p0.x + (p1.x - p0.x) * t), int(p0.y + (p1.y - p0.y) * t), c);
        }
    }
    ThingCatalog things;
    for (const Thing &t : level.things) {
        const Vec2 p = at(t.pos);
        const int d = things.find(t.type);
        uint8_t c = rampIndex(Ramp::kYellow, 28);
        if (d != kNone && things[d].kind == ThingKind::kMonster)
            c = rampIndex(Ramp::kRed, 28);
        else if (d != kNone && things[d].kind == ThingKind::kPlayerStart)
            c = rampIndex(Ramp::kGreen, 30);
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                plot(int(p.x) + dx, int(p.y) + dy, c);
    }
    return writePng(palette, f, argv[4]) ? 0 : 1;
}

// A system with no window that plays a script of events at its times,
// keeping pictures of the screen at others, at 60 frames a second.
class ScriptedSystem : public HeadlessSystem {
public:
    std::vector<std::pair<uint64_t, Event>> events;
    std::vector<std::pair<uint64_t, std::string>> shots;
    uint64_t quitAt = 0;
    int written = 0;

    bool pollEvent(Event &e) override {
        if (quitAt && getMillis() >= quitAt && !_quitSent) {
            _quitSent = true;
            e = {};
            e.type = EventType::kQuit;
            return true;
        }
        if (_next < events.size() && events[_next].first <= getMillis()) {
            e = events[_next++].second;
            return true;
        }
        return false;
    }
    void delayMillis(uint32_t) override { HeadlessSystem::delayMillis(16); }
    bool confirmQuit(const std::string &, bool, const std::string &) override { return true; }
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        while (_shot < shots.size() && shots[_shot].first <= getMillis()) {
            image::Image img;
            img.w = s.w;
            img.h = s.h;
            img.rgba.resize(size_t(s.w) * size_t(s.h) * 4);
            for (int y = 0; y < s.h; ++y)
                std::memcpy(img.rgba.data() + size_t(y) * size_t(s.w) * 4, s.row(y), size_t(s.w) * 4);
            for (size_t i = 3; i < img.rgba.size(); i += 4)
                img.rgba[i] = 255;
            const auto png = image::encodePng(img);
            std::ofstream out(shots[_shot].second, std::ios::binary);
            out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
            written += out ? 1 : 0;
            ++_shot;
        }
    }

private:
    size_t _next = 0;
    size_t _shot = 0;
    bool _quitSent = false;
};

Event keyEvent(EventType type, uint32_t k, uint16_t mods = 0) {
    Event e;
    e.type = type;
    e.key = k;
    e.mods = mods;
    return e;
}

// tour <project folder> <out folder>: the engine run through the title, a
// new game, the map, the menu and the editor, with a picture of each.
int cmdTour(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool strata tour <project folder> <out folder>\n");
        return 2;
    }
    const std::filesystem::path out = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    ScriptedSystem sys;
    uint64_t t = 1000;
    auto press = [&](uint32_t k, uint64_t hold = 80, uint16_t mods = 0) {
        sys.events.emplace_back(t, keyEvent(EventType::kKeyDown, k, mods));
        sys.events.emplace_back(t + hold, keyEvent(EventType::kKeyUp, k, mods));
        t += hold + 200;
    };
    auto shot = [&](const char *name) {
        sys.shots.emplace_back(t, (out / name).string());
        t += 100;
    };
    shot("1-title.png");
    press(key::kReturn); // New Game
    shot("2-skill.png");
    press(key::kReturn); // Standard issue
    t += 1500;
    shot("3-start.png");
    press('w', 1200);
    press(key::kRight, 400);
    shot("4-walk.png");
    press(key::kTab);
    shot("5-automap.png");
    press(key::kTab);
    press(key::kEscape);
    shot("6-menu.png");
    press(key::kEscape);
    sys.events.emplace_back(t, [] {
        Event e;
        e.type = EventType::kMouseDown;
        e.button = MouseButton::kLeft;
        e.mouseX = 640;
        e.mouseY = 400;
        return e;
    }());
    sys.events.emplace_back(t + 60, [] {
        Event e;
        e.type = EventType::kMouseUp;
        e.button = MouseButton::kLeft;
        e.mouseX = 640;
        e.mouseY = 400;
        return e;
    }());
    t += 600;
    shot("7-firing.png");
    sys.quitAt = t + 200;

    GameTarget target;
    target.engineId = "strata";
    target.gameId = "project";
    target.path = argv[2];
    target.savePath = out / "saves";
    const MetaEngine *engine = findEngine("strata");
    if (!engine)
        return 1;
    auto e = engine->create(sys, target);
    if (Error err = e->run()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }

    // The editor, from its start setting.
    ScriptedSystem ed;
    t = 500;
    ed.shots.emplace_back(t, (out / "8-editor.png").string());
    t += 300;
    ed.events.emplace_back(t, keyEvent(EventType::kKeyDown, key::kTab));
    t += 600;
    ed.shots.emplace_back(t, (out / "9-editor-3d.png").string());
    ed.quitAt = t + 200;
    target.settings["strata_start"] = "editor";
    auto e2 = engine->create(ed, target);
    if (Error err = e2->run()) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("wrote %d pictures in %s (%d and %d frames)\n", sys.written + ed.written, out.string().c_str(),
                sys.frames(), ed.frames());
    return 0;
}

const tool::Commands kCommands(
    "strata",
    {
        {"new", "<folder> [empty]", "make a project to start from: the demo game, or one room", cmdNew},
        {"render", "<project folder|demo> <map> <out.png> [x y z angle pitch [w h]]",
         "draw a map from the player's start, or from a place given", cmdRender},
        {"sprites", "<out.png> [scale]", "draw every built-in sprite on one sheet", cmdSprites},
        {"textures", "<out.png> [project folder|demo]",
         "draw every texture on one sheet, by name: * moves, + is the project's own", cmdTextures},
        {"things", "[project folder|demo]", "list every thing's and weapon's settings, as things.ini sets them",
         cmdThings},
        {"check", "<project folder|demo>", "list the project's problems and every map's, as the editor's Checks does",
         cmdCheck},
        {"pack", "<project folder> <out.spak>",
         "put the game in one file to play and hand out, once the checks find no errors", cmdPack},
        {"unpack", "<pack.spak> <new folder>", "put a pack's files back in a project folder to edit", cmdUnpack},
        {"plan", "<project folder|demo> <map> <out.png> [pixels a unit]",
         "draw a map from above: walls, openings, specials and things", cmdPlan},
        {"tour", "<project folder> <out folder>",
         "run a project through its title, a map and the editor, with pictures", cmdTour},
    });

} // namespace
