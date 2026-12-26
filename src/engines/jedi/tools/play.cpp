// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Jedi engine command that plays a mission without a window,
// from what the player's hands do and for how long.

#include "devtools/tool.h"
#include "engines/jedi/game/cheat_codes.h"
#include "engines/jedi/game/mission_view.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/pages/describe.h"
#include "engines/jedi/tools/shots.h"
#include "engines/jedi/world/mission.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using reluva::Error;
namespace jedi = reluva::jedi;

constexpr const char *kUsage =
    "usage: reluva-tool jedi play <install> <level> [--difficulty <1 to 3>] [--frame <ticks>] [--all]\n"
    "                             [--machines] [--objects] [--armed] [--dice <number>] [--shots <folder>]\n"
    "                             [--scale <1 to 16>] [--wide <columns>] [--between <pictures>]\n"
    "                             [--gob <file>] [--keys <file>] <keys>:<frames>...\n"
    "  level: its name, such as SECBASE\n"
    "  --frame: how many of the clock's ticks, 145 a second, there are to a frame; 4 otherwise\n"
    "  --all: tells of every frame, not only of the last one of each part\n"
    "  --machines: tells of each sector and wall that moves, and first of them all\n"
    "  --objects: tells of each object that comes, moves or goes, and first of them all\n"
    "  --armed: with every weapon, and all that there can be for them\n"
    "  --dice: the random number that the last one drawn is taken to be\n"
    "  --shots: where a picture goes at the end of each part, named by its number; the\n"
    "           player's shots then turn towards the enemies seen, as in the game\n"
    "  --scale: how many times as large as 320 by 200 the pictures are\n"
    "  --wide: how many columns the screen has, 320 as the original's\n"
    "  --between: how many more pictures there are on the way to each frame, all of which are then\n"
    "             written, as between-<number>\n"
    "  --gob: the player's own levels, which come before the game's\n"
    "  --keys: a file with more of what follows, parted by blanks\n"
    "  keys: f forward, b back, l and r turning left and right, L and R stepping aside, s speed, w slow,\n"
    "        c crouch, j jump, u use, U and D looking up and down, 1 and 2 firing, i and o the\n"
    "        map nearer and farther, - none; or @x,y,z,yaw, to be put there; or #sector,x,z,yaw, to\n"
    "        be put on a sector's floor, if there's room; or =weapon, by its number, to take it in hand;\n"
    "        or +act, which is headlight, goggles, mask, cleats, stow, map, layers, up, down or status,\n"
    "        or a cheat's word without its \"la\"\n";

bool parseKeys(const std::string &keys, jedi::PlayerControls &out, jedi::Automap::Controls &map) {
    struct Key {
        char letter;
        bool jedi::PlayerControls::*control;
    };
    constexpr Key kKeys[] = {
        {'f', &jedi::PlayerControls::forward},    {'b', &jedi::PlayerControls::back},
        {'l', &jedi::PlayerControls::turnLeft},   {'r', &jedi::PlayerControls::turnRight},
        {'L', &jedi::PlayerControls::stepLeft},   {'R', &jedi::PlayerControls::stepRight},
        {'s', &jedi::PlayerControls::run},        {'w', &jedi::PlayerControls::slow},
        {'c', &jedi::PlayerControls::crouch},     {'j', &jedi::PlayerControls::jump},
        {'u', &jedi::PlayerControls::use},        {'U', &jedi::PlayerControls::lookUp},
        {'D', &jedi::PlayerControls::lookDown},   {'1', &jedi::PlayerControls::fire},
        {'2', &jedi::PlayerControls::fireSecond},
    };
    for (const char c : keys) {
        const auto key = std::ranges::find(kKeys, c, &Key::letter);
        if (key != std::end(kKeys))
            out.*key->control = true;
        else if (c == 'i')
            map.zoomIn = true;
        else if (c == 'o')
            map.zoomOut = true;
        else if (c != '-')
            return false;
    }
    return !keys.empty();
}

/** Says what the mission asks to be heard and read. */
class Teller : public jedi::MissionHost {
public:
    int playSound(const std::string &sound) override {
        std::printf("  sound %s\n", sound.c_str());
        return 1;
    }
    int playSoundAt(const std::string &sound, const jedi::Vector3 &, bool) override {
        std::printf("  sound %s there\n", sound.c_str());
        return 1;
    }
    void showMessage(int number) override {
        std::printf("  message %d\n", number);
        view.words().show(number, clock);
    }
    void setMood(jedi::MissionMood mood) override {
        std::printf("  music %s\n", mood == jedi::MissionMood::kFight ? "fight" : "stalk");
    }

    jedi::MissionView view;
    uint32_t clock = 0;
};

/** Does what the word of a cheat says, but for those that end the mission. */
bool cheat(const std::string &word, jedi::Mission &mission, Teller &teller) {
    jedi::CheatCodes codes;
    std::optional<jedi::Cheat> found;
    for (const char c : "la" + word)
        found = codes.hear(uint32_t(c));
    if (!found)
        return false;
    const jedi::Automap &map = teller.view.map();
    if (found == jedi::Cheat::kGoToMap)
        return mission.putOnFloor(map.middle(), map.showsAllLayers() ? std::nullopt : std::optional(map.layer()));
    mission.cheat(*found);
    return true;
}

/** What's done at once, such as switching something on, to what the player has and to what's shown of it. */
bool act(const std::string &name, jedi::Mission &mission, Teller &teller) {
    struct Act {
        const char *name;
        void (*run)(jedi::Mission &, Teller &);
    };
    constexpr Act kActs[] = {
        {"headlight", [](jedi::Mission &m, Teller &) { m.gear().switchHeadlight(); }},
        {"goggles", [](jedi::Mission &m, Teller &) { m.gear().switchGoggles(); }},
        {"mask", [](jedi::Mission &m, Teller &) { m.gear().switchMask(); }},
        {"cleats", [](jedi::Mission &m, Teller &) { m.gear().switchCleats(); }},
        {"stow", [](jedi::Mission &m, Teller &) { m.weapon().stow(); }},
        {"map", [](jedi::Mission &m, Teller &t) { t.view.map().toggle(m); }},
        {"layers", [](jedi::Mission &, Teller &t) { t.showMessage(t.view.map().toggleLayers()); }},
        {"up", [](jedi::Mission &, Teller &t) { t.showMessage(t.view.map().changeLayer(1)); }},
        {"down", [](jedi::Mission &, Teller &t) { t.showMessage(t.view.map().changeLayer(-1)); }},
        {"status", [](jedi::Mission &, Teller &t) { t.view.status().slide(!t.view.status().isShown()); }},
    };
    const auto found = std::ranges::find(kActs, name, [](const Act &one) { return std::string_view(one.name); });
    if (found == std::end(kActs))
        return cheat(name, mission, teller);
    found->run(mission, teller);
    return true;
}

/** Tells what has changed in a scene's shape: at first, all of it. */
class Watcher {
public:
    explicit Watcher(const jedi::Scene &scene) : _before(scene.sectors) {
        for (jedi::SceneSector &sector : _before) {
            sector.light = -1;
            for (auto &vertex : sector.vertices)
                vertex.x = -1;
            for (jedi::SceneWall &wall : sector.walls)
                wall.signFrame = 0;
        }
    }

    void tell(const jedi::Scene &scene) {
        for (size_t i = 0; i < scene.sectors.size(); ++i) {
            const jedi::SceneSector &now = scene.sectors[i];
            jedi::SceneSector &was = _before[i];
            const bool isOther = now.floorHeight != was.floorHeight || now.ceilingHeight != was.ceilingHeight ||
                                 now.secondHeight != was.secondHeight || now.light != was.light;
            if (isOther)
                std::printf("  sector %zu %d %d %d %d\n", i, now.floorHeight, now.ceilingHeight, now.secondHeight,
                            now.light);
            for (size_t v = 0; v < now.vertices.size(); ++v)
                if (now.vertices[v].x != was.vertices[v].x || now.vertices[v].z != was.vertices[v].z)
                    std::printf("  vertex %zu %zu %d %d\n", i, v, now.vertices[v].x, now.vertices[v].z);
            for (size_t w = 0; w < now.walls.size(); ++w)
                if (now.walls[w].signFrame != was.walls[w].signFrame)
                    std::printf("  sign %zu %zu %d\n", i, w, now.walls[w].signFrame);
            was = now;
        }
    }

private:
    std::vector<jedi::SceneSector> _before;
};

/** Tells of a scene's objects that aren't as they were. */
class ObjectWatcher {
public:
    void tell(const jedi::Scene &scene) {
        _before.resize(scene.objects.size());
        for (size_t i = 0; i < scene.objects.size(); ++i) {
            const jedi::SceneObject &object = scene.objects[i];
            char now[160] = "";
            if (object.sector >= 0)
                std::snprintf(now, sizeof(now),
                              "type %x sector %d at %d %d %d yaw %d action %d frame %d radius %d height %d",
                              object.type, object.sector, object.place.x, object.place.y, object.place.z, object.yaw,
                              object.action, object.frame, object.radius, object.height);
            if (_before[i] != now)
                std::printf("  object %zu %s\n", i, now[0] ? now : "gone");
            _before[i] = now;
        }
    }

private:
    std::vector<std::string> _before;
};

jedi::Belongings armed() {
    jedi::Belongings all = jedi::Belongings::first();
    for (auto thing = size_t(jedi::Thing::kPistol); thing <= size_t(jedi::Thing::kCannon); ++thing)
        all.things[thing] = true;
    for (auto supply = size_t(jedi::Supply::kEnergy); supply <= size_t(jedi::Supply::kMissiles); ++supply)
        all.supplies[supply] = jedi::Belongings::kMost[supply];
    return all;
}

int cmdPlay(int argc, char **argv) {
    int difficulty = 1;
    int ticks = 4;
    jedi::ScreenSize on;
    int between = 0;
    bool tellsAll = false;
    bool tellsMachines = false;
    bool tellsObjects = false;
    bool isArmed = false;
    uint32_t dice = 0;
    std::filesystem::path shots;
    jedi::GameFiles::Places places;
    std::vector<std::string> parts;
    for (int i = 4; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--difficulty") && i + 1 < argc)
            difficulty = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--frame") && i + 1 < argc)
            ticks = std::max(std::atoi(argv[++i]), 1);
        else if (!std::strcmp(argv[i], "--shots") && i + 1 < argc)
            shots = argv[++i];
        else if (!std::strcmp(argv[i], "--scale") && i + 1 < argc)
            on.scale = std::clamp(std::atoi(argv[++i]), 1, 16);
        else if (!std::strcmp(argv[i], "--wide") && i + 1 < argc)
            on.width = std::clamp(std::atoi(argv[++i]), jedi::kScreenWidth, 4 * jedi::kScreenWidth) & ~1;
        else if (!std::strcmp(argv[i], "--between") && i + 1 < argc)
            between = std::clamp(std::atoi(argv[++i]), 0, 100);
        else if (!std::strcmp(argv[i], "--gob") && i + 1 < argc)
            places.playerGob = argv[++i];
        else if (!std::strcmp(argv[i], "--all"))
            tellsAll = true;
        else if (!std::strcmp(argv[i], "--machines"))
            tellsMachines = true;
        else if (!std::strcmp(argv[i], "--objects"))
            tellsObjects = true;
        else if (!std::strcmp(argv[i], "--armed"))
            isArmed = true;
        else if (!std::strcmp(argv[i], "--dice") && i + 1 < argc)
            dice = uint32_t(std::strtoul(argv[++i], nullptr, 0));
        else if (!std::strcmp(argv[i], "--keys") && i + 1 < argc) {
            std::ifstream file(argv[++i]);
            if (!file) {
                std::fprintf(stderr, "can't read %s\n", argv[i]);
                return 2;
            }
            parts.insert(parts.end(), std::istream_iterator<std::string>(file), {});
        } else
            parts.emplace_back(argv[i]);
    }
    if (argc < 4) {
        std::fprintf(stderr, "%s", kUsage);
        return 2;
    }
    jedi::GameFiles files;
    Error err = files.open(argv[2], places);
    jedi::Scene scene;
    jedi::LevelScript script;
    if (!err)
        err = jedi::loadMission(files, argv[3], difficulty, scene, script);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    Teller teller;
    if (!shots.empty())
        err = teller.view.open(files, on);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    jedi::Mission mission(std::move(scene), script, teller, isArmed ? armed() : jedi::Belongings::first());
    if (dice != 0)
        mission.setDice(jedi::Dice(dice));
    Watcher watcher(mission.scene());
    ObjectWatcher objects;
    const auto tellPlayer = [&mission](const std::string &when) {
        const jedi::SceneObject &body = mission.scene().objects[size_t(mission.state().object)];
        std::printf("%-6s %u sector %d at %d %d %d yaw %d height %d health %d shields %d weapon %d dice %x%s%s\n",
                    when.c_str(), mission.clock(), body.sector, body.place.x, body.place.y, body.place.z, body.yaw,
                    body.height, mission.player().health(), mission.player().shields(), mission.weapon().kind(),
                    mission.dice().last(), mission.state().dead ? " dead" : "",
                    mission.state().complete ? " complete" : "");
    };
    jedi::ShotSystem system;
    if (!shots.empty()) {
        jedi::GameSettings settings;
        settings.screenSize = 0; // the whole screen, which isn't what the game starts with
        teller.view.begin(mission, settings, between > 0);
    }
    const auto show = [&](const std::string &name) {
        system.setPalette(teller.view.colors().colors.data(), 0, 256);
        system.updateScreen(teller.view.picture());
        jedi::ShotSystem::write(shots / (name + ".png"), system.picture());
    };
    int drawn = 0;
    const auto draw = [&](const jedi::Automap::Controls &mapControls) {
        if (between == 0)
            return teller.view.draw(mission, mapControls);
        teller.view.take(mission, mapControls);
        for (int i = 1; i <= between + 1; ++i, ++drawn) {
            teller.view.drawBetween(mission, double(i) / (between + 1));
            show("between-" + std::to_string(drawn));
        }
    };
    if (tellsMachines)
        watcher.tell(mission.scene());
    if (tellsObjects)
        objects.tell(mission.scene());
    for (size_t part = 0; part < parts.size(); ++part) {
        const std::string &text = parts[part];
        double x = 0;
        double y = 0;
        double z = 0;
        int yaw = 0;
        if (std::sscanf(text.c_str(), "@%lf,%lf,%lf,%d", &x, &y, &z, &yaw) == 4) {
            const auto toFixed = [](double value) { return jedi::Fixed(value * jedi::kOne); };
            if (!mission.putPlayer({toFixed(x), toFixed(y), toFixed(z)}, yaw)) {
                std::fprintf(stderr, "outside the level: %s\n", text.c_str());
                return 2;
            }
            continue;
        }
        size_t sector = 0;
        if (std::sscanf(text.c_str(), "#%zu,%lf,%lf,%d", &sector, &x, &z, &yaw) == 4) {
            const auto &sectors = mission.scene().sectors;
            if (sector < sectors.size()) {
                const jedi::SceneSector &in = sectors[sector];
                const jedi::Vector3 place{jedi::Fixed(x * jedi::kOne), jedi::add(in.floorHeight, in.secondHeight),
                                          jedi::Fixed(z * jedi::kOne)};
                if (mission.scene().sectorAt(place) == int(sector))
                    mission.putPlayer(place, yaw);
            }
            continue;
        }
        if (text.starts_with('=')) {
            mission.wield(std::atoi(text.c_str() + 1));
            continue;
        }
        if (text.starts_with('+')) {
            if (!act(text.substr(1), mission, teller)) {
                std::fprintf(stderr, "no such act: %s\n%s", text.c_str(), kUsage);
                return 2;
            }
            continue;
        }
        const size_t colon = text.find(':');
        jedi::PlayerControls controls;
        jedi::Automap::Controls mapControls;
        if (colon == std::string::npos || !parseKeys(text.substr(0, colon), controls, mapControls)) {
            std::fprintf(stderr, "no such keys: %s\n%s", text.c_str(), kUsage);
            return 2;
        }
        for (int left = std::atoi(text.c_str() + colon + 1); left > 0; --left) {
            teller.clock = mission.clock() + uint32_t(ticks);
            mission.run(controls, ticks);
            if (!shots.empty())
                draw(mapControls);
            if (tellsMachines)
                watcher.tell(mission.scene());
            if (tellsObjects)
                objects.tell(mission.scene());
            if (tellsAll)
                tellPlayer("");
        }
        tellPlayer(std::to_string(part));
        if (shots.empty())
            continue;
        show(std::to_string(part));
    }
    return 0;
}

const Commands kCommands("jedi", {{"play",
                                   "<install> <level> [--difficulty <1 to 3>] [--frame <ticks>] [--all] [--machines] "
                                   "[--objects] [--armed] [--dice <number>] [--shots <folder>] <keys>:<frames>...",
                                   "play a mission from what the player's hands do", cmdPlay}});

} // namespace
