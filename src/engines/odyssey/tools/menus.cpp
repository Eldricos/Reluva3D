// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that reads every menu's layout of an
// install, looks for each picture and font it names, and draws it in the
// window it's made for, as the data viewer's menus page does.

#include "backends/platform/sdl3/sdl_system.h"
#include "audio/mixer.h"
#include "common/fs.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/game/main_menu.h"
#include "engines/odyssey/game/chargen_menu.h"
#include "engines/odyssey/game/area_play.h"
#include "engines/odyssey/game/loading_screen.h"
#include "engines/odyssey/kotor/names.h"
#include "engines/odyssey/game/options_menu.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/chargen.h"
#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/game_ini.h"
#include "engines/odyssey/kotor/options.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/pages/viewers.h"
#include "engines/odyssey/render/scene.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// The pictures a control names, and its parts', with what names them.
void picturesOf(const odyssey::GUIControl &c, std::map<std::string, std::string> &pictures,
                std::set<std::string> &fonts, const std::string &where) {
    auto add = [&](const std::string &name) {
        if (!name.empty())
            pictures.emplace(fs::toLower(name), where + " " + c.tag);
    };
    for (const std::optional<odyssey::GUIBorder> *b :
         {&c.border, &c.highlight, &c.selected, &c.highlightSelected, &c.progress})
        if (*b) {
            add((*b)->corner);
            add((*b)->edge);
            add((*b)->fill);
        }
    if (c.thumb)
        add(c.thumb->image);
    if (c.dir)
        add(c.dir->image);
    if (c.text && !c.text->font.empty())
        fonts.insert(fs::toLower(c.text->font));
    for (const odyssey::GUIControl &p : c.protoItem)
        picturesOf(p, pictures, fonts, where);
    for (const odyssey::GUIControl &s : c.scrollBar)
        picturesOf(s, pictures, fonts, where);
}

int cmdMenus(int argc, char **argv) {
    const bool hash = argc == 4 && std::strcmp(argv[3], "-hash") == 0;
    if (argc != 3 && !hash) {
        std::fprintf(stderr, "usage: reluva-tool odyssey menus <game folder> [-hash]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    std::string ini;
    if (const std::optional<std::filesystem::path> p = fs::findFile(root, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    odyssey::kotor::Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    odyssey::TalkTable talk;
    const std::optional<std::filesystem::path> tlk = fs::findFile(root, "dialog.tlk");
    const bool talking = tlk && !talk.open(*tlk);

    odyssey::GUIPictures pictures(resources);
    odyssey::GUIPainter painter(pictures, talking ? &talk : nullptr);
    std::map<int32_t, size_t> kinds;
    std::map<std::string, std::string> named;
    std::set<std::string> fonts;
    std::vector<std::string> failures;
    size_t layouts = 0;
    Md5 drawn;
    for (const odyssey::ResourceName &r : odyssey::resourcesOf(resources, {odyssey::resourceTypeOf("gui")})) {
        std::vector<uint8_t> bytes;
        odyssey::GFF gff;
        odyssey::GUILayout layout;
        if (Error err = resources.read(r.resref, r.type, bytes);
            err || (err = gff.read(bytes)) || (err = layout.read(gff))) {
            failures.push_back(r.resref + ": " + err.message);
            continue;
        }
        ++layouts;
        picturesOf(layout.panel(), named, fonts, r.resref);
        for (const odyssey::GUIControl &c : layout.controls()) {
            ++kinds[c.type];
            picturesOf(c, named, fonts, r.resref);
        }
        const odyssey::GUIExtent &p = layout.panel().extent;
        Surface screen;
        screen.create(std::max(640, p.left + p.width), std::max(480, p.top + p.height), PixelFormat::kRGBA32);
        const bool small = screen.w == 640 && screen.h == 480;
        painter.draw(screen, layout, small ? odyssey::GUIPlacement::kCentred640 : odyssey::GUIPlacement::kAsGiven);
        if (hash) {
            drawn.update(r.resref.data(), r.resref.size());
            drawn.update(screen.pixels.data(), screen.pixels.size());
        }
    }
    size_t missing = 0;
    for (const auto &[name, where] : named)
        if (!pictures.get(name).read) {
            ++missing;
            std::printf("missing picture: %s (%s)\n", name.c_str(), where.c_str());
        }
    size_t noGlyphs = 0;
    for (const std::string &f : fonts)
        if (pictures.get(f).glyphs.empty()) {
            ++noGlyphs;
            std::printf("missing font: %s\n", f.c_str());
        }
    std::string counts;
    for (const auto &[type, n] : kinds)
        counts += (counts.empty() ? "" : ", ") + std::to_string(n) + " of type " + std::to_string(type);
    std::printf("controls: %s\n", counts.c_str());
    // Reluva's table of the keys the controls menu changes, against the game's.
    std::vector<uint8_t> keymapBytes;
    odyssey::TwoDA keymap;
    if (Error err = resources.read("keymap", odyssey::resourceTypeOf("2da"), keymapBytes);
        err || (err = keymap.parse(keymapBytes)))
        failures.push_back("keymap.2da: " + err.message);
    else if (const std::string problems = odyssey::kotor::checkControlTable(keymap); !problems.empty())
        failures.push_back("keymap.2da: " + problems);
    std::printf("keys: %zu actions the menu changes\n", odyssey::kotor::controlTable().size());

    // Character creation's classes, each class's recommended scores costing
    // the 30 points exactly, as the ability screen's Recommended spends them.
    std::vector<odyssey::kotor::CreationClass> classes;
    {
        std::vector<uint8_t> bytes;
        odyssey::TwoDA classTable;
        odyssey::TwoDA skillTable;
        Error err = resources.read("classes", odyssey::resourceTypeOf("2da"), bytes);
        if (!err)
            err = classTable.parse(bytes);
        if (!err)
            err = resources.read("skills", odyssey::resourceTypeOf("2da"), bytes);
        if (!err)
            err = skillTable.parse(bytes);
        if (!err)
            err = odyssey::kotor::creationClasses(classTable, skillTable, classes);
        if (err)
            failures.push_back("character creation: " + err.message);
    }
    std::string classNames;
    for (const odyssey::kotor::CreationClass &c : classes) {
        odyssey::kotor::AbilityPoints points;
        points.recommend(c);
        if (points.remaining() != 0)
            failures.push_back(c.label + "'s recommended scores leave " + std::to_string(points.remaining()) +
                               " points");
        odyssey::kotor::SkillPoints skills(c, points.score(odyssey::kotor::Ability::kInt));
        classNames += (classNames.empty() ? "" : ", ") + c.label + " (" + std::to_string(skills.remaining()) +
                      " skill points, " + std::to_string(c.recommendedSkills.size()) + " skills recommended)";
    }
    std::printf("classes: %s\n", classNames.c_str());

    // A Quick Character made, by clicks on a 640 x 480 window's screens:
    // the male Soldier, Quick Character, the portrait as offered, a name,
    // and Play.
    odyssey::CharacterCreation creation;
    if (Error err = creation.open(resources, painter, 640, 480, 1)) {
        failures.push_back("character creation: " + err.message);
    } else {
        odyssey::CreationResult r = odyssey::CreationResult::kOpen;
        auto click = [&](int x, int y) {
            Event ev;
            ev.mouseX = x;
            ev.mouseY = y;
            ev.button = MouseButton::kLeft;
            for (const EventType t : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
                ev.type = t;
                if (r == odyssey::CreationResult::kOpen)
                    r = creation.event(ev);
            }
        };
        click(276, 224);
        click(455, 126);
        click(474, 161);
        click(184, 424);
        click(474, 191);
        Event typed;
        typed.type = EventType::kTextInput;
        std::snprintf(typed.text, sizeof(typed.text), "Tester");
        creation.event(typed);
        click(192, 424);
        click(474, 222);
        const odyssey::NewCharacter &c = creation.character();
        if (r != odyssey::CreationResult::kDone)
            failures.push_back("character creation didn't end, on " + creation.layoutNames());
        std::string made =
            c.name + ", class " + std::to_string(c.classRow) + ", sex " + std::to_string(c.sex) + ", abilities";
        for (const int v : c.abilities)
            made += " " + std::to_string(v);
        made += ", skills";
        for (const int v : c.skills)
            made += " " + std::to_string(v);
        made += ", feats";
        for (const int v : c.feats)
            made += " " + std::to_string(v);
        std::printf("character: %s\n", made.c_str());
        // Four names from each of the names' letters, from a set seed.
        std::mt19937 random(1);
        std::string names;
        for (const char *file : {"humanm", "humanf", "humanl"}) {
            std::vector<uint8_t> bytes;
            odyssey::LetterTable letters;
            if (resources.read(file, odyssey::resourceTypeOf("ltr"), bytes) || letters.read(bytes)) {
                failures.push_back(std::string(file) + ".ltr doesn't read");
                continue;
            }
            names += std::string(names.empty() ? "" : "; ") + file + ":";
            for (int i = 0; i < 4; ++i)
                names += " " + odyssey::kotor::makeName(letters, random, {});
        }
        std::printf("names: %s\n", names.c_str());
        // A Custom Character's skill and feat steps, each with its
        // tutorial window, then the same steps again without.
        if (Error err = creation.open(resources, painter, 640, 480, 1)) {
            failures.push_back("character creation: " + err.message);
        } else {
            r = odyssey::CreationResult::kOpen;
            std::string tutorials;
            auto seen = [&] { tutorials += (tutorials.empty() ? "" : ", ") + creation.layoutNames(); };
            click(276, 224);
            click(455, 155);
            click(474, 145);
            click(184, 424);
            click(474, 175);
            click(253, 424);
            click(474, 207);
            seen();
            click(318, 363);
            seen();
            click(181, 424);
            click(253, 424);
            click(474, 239);
            seen();
            click(318, 331);
            seen();
            click(320, 424);
            click(474, 207);
            seen();
            click(253, 424);
            click(474, 239);
            seen();
            std::printf("tutorials: %s\n", tutorials.c_str());
        }
        // Strength lowered below 8, and the skills' OK with points left:
        // the complaint closed, the question cancelled, then answered OK.
        if (Error err = creation.open(resources, painter, 640, 480, 1)) {
            failures.push_back("character creation: " + err.message);
        } else {
            r = odyssey::CreationResult::kOpen;
            std::string limits;
            auto seen = [&] { limits += (limits.empty() ? "" : ", ") + creation.layoutNames(); };
            click(276, 224);
            click(455, 155);
            click(474, 145);
            click(184, 424);
            click(474, 175);
            click(238, 159);
            seen();
            click(318, 265);
            seen();
            click(181, 424);
            click(253, 424);
            click(474, 207);
            click(318, 363);
            click(253, 424);
            seen();
            click(318, 320);
            seen();
            click(253, 424);
            click(318, 296);
            seen();
            std::printf("limits: %s\n", limits.c_str());
        }
        odyssey::LoadingScreen loading;
        odyssey::LoadingHints hints;
        if (Error err = resources.loadModule(odyssey::kFirstModule))
            failures.push_back(std::string(odyssey::kFirstModule) + ": " + err.message);
        else if (Error err2 = loading.open(resources, painter, odyssey::HintKind::kGameplay, hints))
            failures.push_back("the loading screen: " + err2.message);
        else
            std::printf("loading: %s, picture %s, music %s, hint %u\n", odyssey::kFirstModule,
                        loading.picture().c_str(), loading.music().c_str(), loading.hint());
        resources.unloadModule();
    }
    // The Options menu by clicks on a 640 x 480 window: Feedback's
    // Tutorial Popups turned off, 1024 x 768 chosen on Screen
    // Resolution, and Advanced Graphics' Cancel and OK.
    odyssey::OptionsMenu options;
    if (Error err = options.open(resources, painter, odyssey::kotor::GameOptions(), {}, 640, 480)) {
        failures.push_back("the options menu: " + err.message);
    } else {
        auto press = [&](int x, int y) {
            Event ev;
            ev.mouseX = x;
            ev.mouseY = y;
            ev.button = MouseButton::kLeft;
            for (const EventType t : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
                ev.type = t;
                options.event(ev);
            }
        };
        Event escape;
        escape.type = EventType::kKeyDown;
        escape.key = key::kEscape;
        std::string seen;
        press(191, 174);
        seen += odyssey::optionsLayout(options.screen());
        press(196, 153);
        seen += std::string(", tutorial popups ") + std::to_string(options.options().get("tutorial_popups"));
        options.event(escape);
        press(191, 264);
        press(180, 166);
        seen += std::string(", ") + odyssey::optionsLayout(options.screen());
        press(224, 199);
        const auto [w, h] = options.resolution();
        seen += ", " + std::to_string(w) + " x " + std::to_string(h) + ", back on " +
                odyssey::optionsLayout(options.screen());
        // Advanced: anti-aliasing stepped up, then Cancel; again, then OK.
        auto antiAliasing = [&] { return std::to_string(options.options().get("anti_aliasing")); };
        press(180, 369);
        press(285, 139);
        seen += ", " + std::string(odyssey::optionsLayout(options.screen())) + " anti-aliasing " + antiAliasing();
        press(326, 421);
        seen += ", cancelled " + antiAliasing();
        press(180, 369);
        press(285, 139);
        press(453, 421);
        seen += ", kept " + antiAliasing() + " on " + odyssey::optionsLayout(options.screen());
        std::printf("options: %s\n", seen.c_str());
    }
    for (const std::string &f : failures)
        std::printf("failure: %s\n", f.c_str());
    std::printf("menus: %zu layouts, %zu pictures named (%zu missing), %zu fonts (%zu without glyphs), %zu failures\n",
                layouts, named.size(), missing, fonts.size(), noGlyphs, failures.size());
    if (hash)
        std::printf("drawn: %s\n", drawn.hexDigest().c_str());
    return failures.empty() ? 0 : 1;
}

// The main menu drawn in a window's renderer, the pointer moved to (x, y)
// first, `ms` let pass, and the frame written out with the menu's overlay
// over it, as the window would show them.
int cmdMainMenu(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(
            stderr,
            "usage: reluva-tool odyssey mainmenu <game folder> <width>x<height> <out.png> "
            "[move:<x>,<y> | click:<x>,<y> | wheel:<n> | type:<text> | key | hold:<key>:<ms> | options | "
            "run:<script>[@<tag>] | talk:<conversation>[@<tag>] | open:<tag> | try:<tag> | kill:<tag> | use:<tag> | walk:<x>,<y> | go:<module>[@<tag>] | ms:<n> | bare]...\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    int width = 0;
    int height = 0;
    if (std::sscanf(argv[3], "%dx%d", &width, &height) != 2 || width <= 0 || height <= 0) {
        std::fprintf(stderr, "%s isn't a size\n", argv[3]);
        return 2;
    }
    std::string ini;
    if (const std::optional<std::filesystem::path> p = fs::findFile(root, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    odyssey::kotor::Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    odyssey::TalkTable talk;
    const std::optional<std::filesystem::path> tlk = fs::findFile(root, "dialog.tlk");
    const bool talking = tlk && !talk.open(*tlk);
    SdlSystem window;
    gfx::Renderer3D *renderer = nullptr;
    if (Error err = window.init(); err || (err = window.init3D(width, height, renderer))) {
        std::fprintf(stderr, "no window's renderer (run it under a display, or xvfb-run): %s\n", err.message.c_str());
        return 1;
    }
    odyssey::TextureCache textures(resources, *renderer);
    odyssey::GUIPictures pictures(resources);
    odyssey::GUIPainter painter(pictures, talking ? &talk : nullptr);
    odyssey::MainMenu menu;
    if (Error err = menu.open(resources, painter, *renderer, textures, width, height)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    Surface overlay;
    overlay.create(width, height, PixelFormat::kRGBA32);
    float seconds = 0;
    bool bare = false;
    odyssey::OptionsMenu options;
    bool inOptions = false;
    odyssey::CharacterCreation creation;
    bool creating = false;
    odyssey::CreationResult created = odyssey::CreationResult::kOpen;
    odyssey::LoadingScreen loading;
    odyssey::LoadingHints hints;
    bool inLoading = false;
    odyssey::AreaPlay play;
    // A mixer heard by no one, so that the area's sounds can be counted.
    audio::Mixer mixer(44100);
    play.setMixer(&mixer);
    play.setPainter(&painter);
    bool playing = false;
    std::string module = odyssey::kFirstModule;
    std::string arriving;
    // Each event to the screen in front, New Game opening character creation.
    auto send = [&](const Event &e) {
        if (playing) {
            play.event(e);
        } else if (inLoading) {
            if (e.type == EventType::kKeyDown || e.type == EventType::kMouseUp) {
                inLoading = false;
                if (Error err = play.open(resources, talking ? &talk : nullptr, *renderer, module, width, height,
                                          odyssey::kotor::controlKeys(odyssey::kotor::GameIni(ini)),
                                          {creation.character().portrait,
                                           creation.character().classRow,
                                           {creation.character().skills.begin(), creation.character().skills.end()},
                                           creation.character().name},
                                          arriving))
                    std::fprintf(stderr, "%s\n", err.message.c_str());
                else
                    playing = true;
            }
        } else if (inOptions) {
            inOptions = !options.event(e);
        } else if (creating) {
            created = creation.event(e);
            creating = created == odyssey::CreationResult::kOpen;
            if (created == odyssey::CreationResult::kDone) {
                if (Error err = resources.loadModule(odyssey::kFirstModule))
                    std::fprintf(stderr, "%s\n", err.message.c_str());
                else if (Error err2 = loading.open(resources, painter, odyssey::HintKind::kGameplay, hints))
                    std::fprintf(stderr, "%s\n", err2.message.c_str());
                else
                    inLoading = true;
                loading.setProgress(100);
            }
        } else if (menu.event(e) == odyssey::MainMenuChoice::kNewGame) {
            if (Error err = creation.open(resources, painter, width, height, 1))
                std::fprintf(stderr, "%s\n", err.message.c_str());
            else
                creating = true;
        }
    };
    // As the game does, the next module's loading screen once a door to it opens.
    // go:<module>[@<tag>] goes there at once, as a door to it would.
    std::optional<odyssey::AreaPlay::Transition> going;
    const auto changeModule = [&] {
        if (!playing || (!play.transition() && !going))
            return;
        const odyssey::AreaPlay::Transition next = going ? *going : *play.transition();
        going.reset();
        // The party and the globals go on to the next module (inferred: they're the game's, not the module's).
        if (const std::optional<odyssey::World::Kept> kept = play.kept())
            play.carry(*kept);
        play.close();
        playing = false;
        module = next.module;
        arriving = next.arriving;
        std::printf("module: %s, arriving at %s\n", module.c_str(), arriving.c_str());
        if (Error err = resources.loadModule(module))
            std::fprintf(stderr, "%s\n", err.message.c_str());
        else if (Error err2 = loading.open(resources, painter, odyssey::HintKind::kGameplay, hints))
            std::fprintf(stderr, "%s\n", err2.message.c_str());
        else
            inLoading = true;
        loading.setProgress(100);
    };
    for (int i = 5; i < argc; ++i) {
        changeModule();
        const std::string step = argv[i];
        Event ev;
        if (step == "bare") {
            bare = true;
        } else if (step == "options") {
            if (Error err = options.open(resources, painter, odyssey::kotor::GameOptions(odyssey::kotor::GameIni(ini)),
                                         odyssey::kotor::controlKeys(odyssey::kotor::GameIni(ini)), width, height)) {
                std::fprintf(stderr, "%s\n", err.message.c_str());
                return 1;
            }
            options.setResolution(width, height);
            inOptions = true;
        } else if (step.rfind("click:", 0) == 0 &&
                   std::sscanf(step.c_str() + 6, "%d,%d", &ev.mouseX, &ev.mouseY) == 2) {
            ev.button = MouseButton::kLeft;
            for (const EventType t : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
                ev.type = t;
                send(ev);
            }
        } else if (step.rfind("wheel:", 0) == 0) {
            ev.type = EventType::kMouseWheel;
            ev.wheelY = std::atoi(step.c_str() + 6);
            send(ev);
        } else if (step.rfind("type:", 0) == 0) {
            ev.type = EventType::kTextInput;
            std::snprintf(ev.text, sizeof(ev.text), "%s", step.c_str() + 5);
            send(ev);
        } else if (step.rfind("move:", 0) == 0 && std::sscanf(step.c_str() + 5, "%d,%d", &ev.mouseX, &ev.mouseY) == 2) {
            ev.type = EventType::kMouseMove;
            send(ev);
        } else if (step == "key") {
            ev.key = key::kSpace;
            for (const EventType t : {EventType::kKeyDown, EventType::kKeyUp}) {
                ev.type = t;
                send(ev);
            }
        } else if (step.rfind("hold:", 0) == 0 && step.size() > 7 && step[6] == ':') {
            // A key held while the time passes, a 20th of a second a step.
            ev.key = uint32_t(uint8_t(step[5]));
            ev.type = EventType::kKeyDown;
            send(ev);
            for (int ms = std::atoi(step.c_str() + 7); ms > 0; ms -= 50)
                play.update(float(std::min(ms, 50)) / 1000.0f);
            ev.type = EventType::kKeyUp;
            send(ev);
        } else if (step.rfind("run:", 0) == 0) {
            // run:<script>, or run:<script>@<tag> to run it as that object.
            const std::string what = step.substr(4);
            const size_t at = what.find('@');
            const std::string script = what.substr(0, at);
            const std::string self = at == std::string::npos ? std::string() : what.substr(at + 1);
            std::printf("run: %s, %s\n", what.c_str(), play.runScript(script, self) ? "ran" : "not run");
        } else if (step.rfind("talk:", 0) == 0) {
            // talk:<conversation>, or talk:<conversation>@<tag> for that object's.
            const std::string what = step.substr(5);
            const size_t at = what.find('@');
            const std::string owner = at == std::string::npos ? std::string() : what.substr(at + 1);
            std::printf("talk: %s, %s\n", what.c_str(),
                        play.startConversation(what.substr(0, at), owner) ? "started" : "not started");
        } else if (step.rfind("use:", 0) == 0) {
            std::printf("use: %s, %s\n", step.c_str() + 4, play.useTagged(step.substr(4)) ? "found" : "none");
        } else if (step.rfind("walk:", 0) == 0) {
            float x = 0;
            float y = 0;
            const bool read = std::sscanf(step.c_str() + 5, "%f,%f", &x, &y) == 2;
            const bool going = read && play.walkTo(x, y);
            std::printf("walk: %s, %s", step.c_str() + 5, going ? "by" : "no floor");
            for (const odyssey::PathPoints::Place &p : play.route())
                std::printf(" %.2f %.2f", p[0], p[1]);
            std::printf("\n");
        } else if (step.rfind("go:", 0) == 0) {
            const std::string where = step.substr(3);
            const size_t at = where.find('@');
            going = odyssey::AreaPlay::Transition{where.substr(0, at),
                                                  at == std::string::npos ? std::string() : where.substr(at + 1)};
            changeModule();
        } else if (step.rfind("kill:", 0) == 0) {
            std::printf("kill: %s, %d creatures\n", step.c_str() + 5, play.kill(step.substr(5)));
        } else if (step.rfind("open:", 0) == 0) {
            std::printf("open: %s, %d doors\n", step.c_str() + 5, play.openDoor(step.substr(5)));
        } else if (step.rfind("try:", 0) == 0) {
            std::printf("try: %s, %d doors opened\n", step.c_str() + 4, play.tryDoor(step.substr(4)));
        } else if (step.rfind("ms:", 0) == 0) {
            seconds += float(std::atoi(step.c_str() + 3)) / 1000.0f;
            // Played a 20th of a second a step, as the held keys are.
            // A script's films are named, not played.
            if (playing)
                for (int ms = std::atoi(step.c_str() + 3); ms > 0; ms -= 50) {
                    play.update(float(std::min(ms, 50)) / 1000.0f);
                    for (const std::string &film : play.takeFilms())
                        std::printf("film: %s\n", film.c_str());
                    for (const odyssey::AreaPlay::Voice &v : play.takeVoices()) {
                        std::printf("voice: %s, %.2f seconds", v.resref.c_str(), double(v.seconds));
                        if (v.lipKeys)
                            std::printf(", %zu lip keys on %s's talk", v.lipKeys, v.talkFrom.c_str());
                        std::printf("\n");
                    }
                }
        } else {
            std::fprintf(stderr, "%s isn't a step\n", step.c_str());
            return 2;
        }
    }
    renderer->captureNextFrame();
    if (playing) {
        play.draw();
        std::fill(overlay.pixels.begin(), overlay.pixels.end(), uint8_t(0));
        play.drawOverlay(overlay);
    } else if (creating || inLoading) {
        renderer->beginFrame(gfx::identity(), {0, 0, 0}, {0, 0, 0});
        std::fill(overlay.pixels.begin(), overlay.pixels.end(), uint8_t(0));
        if (inLoading)
            loading.draw(overlay);
        else
            creation.draw(overlay);
    } else {
        menu.draw(*renderer, overlay, seconds, !inOptions);
        if (inOptions)
            options.draw(overlay);
    }
    renderer->endFrame(&overlay);
    image::Image img;
    img.w = renderer->width();
    img.h = renderer->height();
    if (!renderer->takeCapture(img.rgba) || img.w != overlay.w || img.h != overlay.h) {
        std::fprintf(stderr, "the frame couldn't be read back\n");
        return 1;
    }
    for (int y = 0; y < img.h && !bare; ++y)
        for (int x = 0; x < img.w; ++x) {
            const uint8_t *o = overlay.row(y) + x * 4;
            uint8_t *p = img.pixel(x, y);
            for (int k = 0; k < 3; ++k)
                p[k] = uint8_t((o[k] * o[3] + p[k] * (255 - o[3])) / 255);
            p[3] = 255;
        }
    const std::vector<uint8_t> png = image::encodePng(img);
    std::ofstream out(argv[4], std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    static const std::string kNothing;
    const std::string &under = inLoading   ? kNothing
                               : inOptions ? options.hovered()
                               : creating  ? creation.hovered()
                                           : menu.hovered();
    const std::string shown = playing     ? "area " + play.area()->area()
                              : inOptions ? odyssey::optionsLayout(options.screen())
                              : inLoading ? std::string("loadscreen")
                              : creating  ? creation.layoutNames()
                                          : menu.layoutName();
    std::printf("mainmenu: %s, %dx%d, under the pointer: %s\n", shown.c_str(), width, height,
                under.empty() ? "nothing" : under.c_str());
    if (playing) {
        const odyssey::CameraPlace &c = play.camera();
        std::printf("camera: at %.2f %.2f %.2f, looking %.2f %.2f %.2f\n", c.eye[0], c.eye[1], c.eye[2], c.forward[0],
                    c.forward[1], c.forward[2]);
        for (size_t i = 0; i < play.followers(); ++i)
            std::printf("follower %zu: at %.2f %.2f %.2f\n", i, play.followerFeet(i)[0], play.followerFeet(i)[1],
                        play.followerFeet(i)[2]);
        std::printf("sounds: %zu playing, %zu started\n", play.sounds().playing(), play.sounds().started());
        if (const odyssey::InGameMenu *m = play.menu(); m && m->page() == odyssey::MenuPage::kEquipment) {
            std::printf("menu: equipment, slot %d, %zu fit", m->slot(), m->fitting().size());
            for (const auto &[slot, item] : m->equipment().worn)
                std::printf(", %s in %d", item.name.c_str(), slot);
            std::printf("\n");
        }
        if (const odyssey::InGameMenu *m = play.menu(); m && m->page() == odyssey::MenuPage::kInventory) {
            std::printf("menu: inventory, %zu items", m->inventory().items.size());
            for (size_t i = 0; i < m->inventory().items.size(); ++i)
                std::printf("%s %s", i == 0 ? ":" : ",", m->inventory().items[i].name.c_str());
            std::printf("; selected %d\n", m->selected());
        } else if (m && m->page() == odyssey::MenuPage::kMessages) {
            std::printf("menu: messages, %zu feedback", m->messages().feedback.size());
            for (size_t i = 0; i < m->messages().feedback.size(); ++i)
                std::printf("%s %s", i == 0 ? ":" : ",", m->messages().feedback[i].c_str());
            std::printf("; showing %s\n", m->showingFeedback() ? "feedback" : "dialog");
        } else if (m && m->page() == odyssey::MenuPage::kMap) {
            std::printf("map: %s, %zu notes", m->map().areaName.c_str(), m->map().notes.size());
            for (size_t i = 0; i < m->map().notes.size(); ++i)
                std::printf("%s %s at %.0f %.0f", i == 0 ? ":" : ",", m->map().notes[i].text.c_str(),
                            m->map().notes[i].at[0], m->map().notes[i].at[1]);
            std::printf("; shown %d\n", m->note());
        }
        if (const odyssey::TutorialWindows *t = play.tutorials(); t && t->isOpen())
            std::printf("tutorial: row %d, message %d\n", t->row(), t->message());
        if (const odyssey::ContainerScreen *box = play.containerScreen()) {
            std::string rows;
            for (const odyssey::ContainerItem &item : box->items())
                rows += ", " + item.name + " (" + item.icon + ")";
            std::printf("container: %s, %zu items%s\n", box->title().c_str(), box->items().size(), rows.c_str());
        }
        if (const odyssey::Area *area = play.area())
            for (size_t i = 0; i < area->placeables().size(); ++i)
                if (area->placeableRest(int(i)) == "open")
                    std::printf("placeable: %s, %s\n", area->placeables()[i].tag.c_str(),
                                area->placeableRest(int(i)).c_str());
        for (const auto &[tag, name] : play.scriptAnimations())
            std::printf("animation: %s, %s\n", tag.c_str(), name.c_str());
        for (const auto &[tag, at] : play.walkers())
            std::printf("moving: %s at %.2f %.2f\n", tag.c_str(), at[0], at[1]);
        std::string had;
        for (const std::string &item : play.inventory())
            had += " " + item;
        std::printf("inventory:%s\n", had.empty() ? " none" : had.c_str());
        if (const odyssey::PartyScreen *party = play.partyScreen()) {
            std::string in;
            for (const int npc : party->chosen())
                in += " " + std::to_string(npc);
            std::printf("party selection: chosen%s, shown %d, message %d\n", in.empty() ? " none" : in.c_str(),
                        party->selected(), party->message() == 0xffffffff ? -1 : int(party->message()));
        }
        const gfx::Vec3 &f = play.feet();
        std::printf("player: at %.2f %.2f %.2f\n", f[0], f[1], f[2]);
        for (const odyssey::Area::Door &d : play.area()->doors())
            if (d.open)
                std::printf("open: %s, sound %s\n", d.tag.c_str(), d.openSound.c_str());
        // The scripts run since the door was opened, or since the first
        // trigger was crossed, and their faults.
        if (const odyssey::World *w = play.world()) {
            bool shown = false;
            for (const std::string &line : w->log()) {
                shown = shown || line.find(" as door ") != std::string::npos ||
                        line.find(" as trigger ") != std::string::npos;
                if (shown)
                    std::printf("script: %s\n", line.c_str());
            }
            for (const auto &[name, n] : w->notWritten())
                std::printf("not written: %s, %zu\n", name.c_str(), n);
        }
    }
    if (created == odyssey::CreationResult::kDone) {
        const odyssey::NewCharacter &c = creation.character();
        std::printf("created: %s, class %d, sex %d, portrait %d, abilities", c.name.c_str(), c.classRow, c.sex,
                    c.portrait);
        for (const int a : c.abilities)
            std::printf(" %d", a);
        std::printf(", skills");
        for (const int k : c.skills)
            std::printf(" %d", k);
        std::printf(", feats");
        for (const int f : c.feats)
            std::printf(" %d", f);
        std::printf("\n");
    }
    return out ? 0 : 1;
}

const Commands kCommands(
    "odyssey",
    {
        {"mainmenu",
         "<game folder> <width>x<height> <out.png> [move:<x>,<y> | click:<x>,<y> | wheel:<n> | type:<text> | key | hold:<key>:<ms> | "
         "options | run:<script>[@<tag>] | talk:<conversation>[@<tag>] | open:<tag> | try:<tag> | kill:<tag> | use:<tag> | walk:<x>,<y> | go:<module>[@<tag>] | ms:<n> | bare]...",
         "draw the main menu in a window's renderer (under a display, or xvfb-run), "
         "the pointer moved, clicks given, text typed and time let pass as the steps say, and write the frame; "
         "New Game clicked opens character creation, and its character is printed once made; "
         "a key after Play plays the first module, a key held the time given; "
         "options opens the Options menu, bare leaves the menu's layout off; in play, run runs a script, "
         "open opens doors and use uses a placeable by tag, walk runs the player to a place by the path points, "
         "and go goes to a module, arriving at the tag",
         cmdMainMenu},
        {"menus", "<game folder> [-hash]",
         "read every menu's layout, look for each picture and font it names, and "
         "draw it in the window it's made for; -hash gives the pictures drawn as a "
         "checksum",
         cmdMenus},
    });

} // namespace
