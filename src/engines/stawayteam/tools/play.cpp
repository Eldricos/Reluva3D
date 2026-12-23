// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool stawayteam mission-play: the game played by a script, to
// compare a mission with a recording of the original
// (docs/engines/stawayteam/TESTING.md, "Playing a mission by a script").
// The script's lines run one after another; only `wait` lets time pass.

#include "devtools/tool.h"

#include "common/fs.h"
#include "engines/stawayteam/formats/text_object.h"
#include "engines/stawayteam/game/command.h"
#include "engines/stawayteam/tools/played_system.h"
#include "engines/stawayteam/ui/main_menu.h"
#include "engines/stawayteam/ui/map_screen.h"
#include "image/image.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stawayteam;
using namespace reluva::stawayteam::tools;
using reluva::tool::Commands;

// A script's line: its words, and its text after the first `skip` of them
// (a name with spaces in it).
struct Line {
    int number = 0;
    std::vector<std::string> words;
    std::string text;

    std::string rest(size_t skip) const {
        std::istringstream in(text);
        std::string word;
        for (size_t i = 0; i < skip; ++i)
            in >> word;
        std::string out;
        std::getline(in >> std::ws, out);
        return out;
    }
    float at(size_t i) const { return std::stof(words.at(i)); }
};

// Each command and the fewest words its line has, its name with them.
const std::map<std::string, size_t> kCommandWords = {
    {"mission", 2}, {"no-pause", 1},
    {"wait", 2},    {"key", 2},
    {"click", 3},   {"type", 2},
    {"shot", 2},    {"log", 2},
    {"follow", 2},  {"report", 1},
    {"camera", 3},  {"walk", 3},
    {"act", 3},     {"use", 5},
    {"attack", 1},  {"stun", 3},
    {"run", 2},     {"objective", 3},
    {"relay", 2},   {"activate", 2},
    {"win", 1},     {"freeze-enemies", 1},
};

// A key's code and place (a USB HID usage) by its name: a letter, a digit
// or one of the names below.
bool keyByName(const std::string &name, uint32_t &code, uint16_t &place) {
    static const std::map<std::string, std::pair<uint32_t, uint16_t>> kNamed = {
        {"space", {key::kSpace, 0x2c}},         {"return", {key::kReturn, 0x28}}, {"escape", {key::kEscape, 0x29}},
        {"backspace", {key::kBackspace, 0x2a}}, {"tab", {key::kTab, 0x2b}},
    };
    if (const auto it = kNamed.find(name); it != kNamed.end()) {
        code = it->second.first;
        place = it->second.second;
        return true;
    }
    if (name.size() != 1)
        return false;
    const char c = name[0];
    if (c >= 'a' && c <= 'z') {
        code = uint32_t(c);
        place = uint16_t(0x04 + (c - 'a'));
        return true;
    }
    if (c >= '1' && c <= '9') {
        code = uint32_t(c);
        place = uint16_t(0x1e + (c - '1'));
        return true;
    }
    if (c == '0') {
        code = '0';
        place = 0x27;
        return true;
    }
    return false;
}

const char *statusName(ObjectiveStatus status) {
    switch (status) {
    case ObjectiveStatus::kComplete:
        return "complete";
    case ObjectiveStatus::kFailed:
        return "failed";
    default:
        return "incomplete";
    }
}

class Player {
public:
    Player(Copy &copy, std::filesystem::path out, std::filesystem::path scripts)
        : _c(copy), _out(std::move(out)), _scripts(std::move(scripts)) {}

    void run(const Line &line);

private:
    // `f` on the shown map, on the game's thread; a note if there's none.
    void onMap(std::function<void(MapScreen &)> f) {
        _c.sys.call([this, f = std::move(f)] {
            if (MapScreen *map = _c.menu->shownMap())
                f(*map);
            else
                std::printf("t%d no map shown\n", _elapsed);
        });
    }
    // An action object, kept while the run lasts, as the map runs it later.
    const TextObject *keep(const std::string &text) {
        auto action = std::make_unique<TextObject>();
        if (readTextObject(text, *action)) {
            std::printf("t%d not an action: %s\n", _elapsed, text.c_str());
            return nullptr;
        }
        _actions.push_back(std::move(action));
        return _actions.back().get();
    }
    void runAction(const std::string &text, int instigator = -1) {
        if (const TextObject *action = keep(text))
            onMap([action, instigator](MapScreen &map) { map.runAction(action, instigator); });
    }
    void wait(int ms);
    void log(MapScreen &map);
    void report(MapScreen &map) const;
    void shot(const std::string &name);

    Copy &_c;
    std::filesystem::path _out;
    std::filesystem::path _scripts;
    std::deque<std::unique_ptr<TextObject>> _actions;
    int _elapsed = 0; // milliseconds the script has waited
    int _logEvery = 0;
    int _logged = 0;
    bool _follow = false;
    std::map<std::string, ObjectiveStatus> _statuses; // the objectives as last logged
};

void Player::wait(int ms) {
    // In steps, so the view follows and the log keeps its time.
    constexpr int kStep = 100;
    while (ms > 0) {
        const int step = std::min(ms, kStep);
        tools::wait(step);
        ms -= step;
        _elapsed += step;
        if (_follow)
            _c.sys.call([this] {
                MapScreen *map = _c.menu->shownMap();
                if (!map)
                    return;
                map->setPaused(false);
                if (!map->scripted() && !map->officers().empty())
                    map->moveCamera(map->officers()[0].x, map->officers()[0].y);
            });
        if (_logEvery > 0 && _elapsed - _logged >= _logEvery) {
            _logged = _elapsed;
            _c.sys.call([this] {
                if (MapScreen *map = _c.menu->shownMap())
                    log(*map);
            });
        }
    }
}

void Player::log(MapScreen &map) {
    std::printf("t%d clk %.2f cam %.0f,%.0f p%d say[%s]", _elapsed, map.missionTime(), map.cameraX(), map.cameraY(),
                int(map.paused()), map.dialogText().c_str());
    for (const auto &o : map.officers())
        std::printf(" | %s %.0f,%.0f h%.0f%s", map.team()[o.member].name().c_str(), o.x, o.y, o.health,
                    o.chosen ? " chosen" : "");
    std::printf("\n");
    for (const auto &objective : map.objectives()) {
        auto [it, added] = _statuses.emplace(objective.name, objective.status);
        if (added || it->second != objective.status)
            std::printf("t%d objective [%s] %s\n", _elapsed, objective.name.c_str(), statusName(objective.status));
        it->second = objective.status;
    }
}

void Player::report(MapScreen &map) const {
    std::printf("t%d report, mission clock %.2f\n", _elapsed, map.missionTime());
    for (size_t i = 0; i < map.officers().size(); ++i) {
        const auto &o = map.officers()[i];
        std::printf("  officer %zu %s at %.0f,%.0f health %.0f:", i, map.team()[o.member].name().c_str(), o.x, o.y,
                    o.health);
        for (const auto &item : o.items)
            std::printf(" [%s]", item.name.c_str());
        std::printf("\n");
    }
    for (const auto &objective : map.objectives())
        std::printf("  objective [%s] %s %d/%d\n", objective.name.c_str(), statusName(objective.status),
                    objective.count, objective.needed);
    for (const auto &e : map.enemies())
        std::printf("  enemy part %zu [%s] %s health %.0f at %.0f,%.0f\n", e.part, map.map().parts[e.part].name.c_str(),
                    e.state.c_str(), e.health, e.x, e.y);
}

void Player::shot(const std::string &name) {
    const std::filesystem::path path = _out / (name + ".png");
    _c.sys.call([this, path] {
        image::Image picture;
        picture.w = _c.screen.w;
        picture.h = _c.screen.h;
        picture.rgba.resize(size_t(picture.w) * size_t(picture.h) * 4);
        for (int y = 0; y < picture.h; ++y)
            std::copy_n(_c.screen.row(y), size_t(picture.w) * 4, picture.pixel(0, y));
        const std::vector<uint8_t> png = image::encodePng(picture);
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
        std::printf("t%d shot %s\n", _elapsed, path.string().c_str());
    });
}

void Player::run(const Line &line) {
    const std::string &what = line.words[0];
    if (what == "wait") {
        wait(std::stoi(line.words[1]));
    } else if (what == "key") {
        uint32_t code = 0;
        uint16_t place = 0;
        keyByName(line.words[1], code, place);
        uint16_t mods = 0;
        for (size_t i = 2; i < line.words.size(); ++i)
            mods |= line.words[i] == "alt" ? keymod::kAlt : line.words[i] == "ctrl" ? keymod::kCtrl : keymod::kShift;
        _c.sys.key(code, place, mods);
        // A key that types something types it, as the system does.
        if (code >= ' ' && code < 0x7f && !(mods & (keymod::kAlt | keymod::kCtrl))) {
            Event typed;
            typed.type = EventType::kTextInput;
            typed.text[0] = char(code);
            _c.sys.push(typed);
        }
    } else if (what == "click") {
        _c.sys.click(std::stoi(line.words[1]), std::stoi(line.words[2]));
    } else if (what == "type") {
        Event typed;
        typed.type = EventType::kTextInput;
        std::snprintf(typed.text, sizeof typed.text, "%s", line.rest(1).c_str());
        _c.sys.push(typed);
    } else if (what == "shot") {
        shot(line.words[1]);
    } else if (what == "log") {
        _logEvery = line.words[1] == "off" ? 0 : std::stoi(line.words[1]);
        _logged = _elapsed - _logEvery;
    } else if (what == "follow") {
        _follow = line.words[1] == "on";
    } else if (what == "report") {
        onMap([this](MapScreen &map) { report(map); });
    } else if (what == "camera") {
        const float x = line.at(1);
        const float y = line.at(2);
        onMap([x, y](MapScreen &map) { map.moveCamera(x, y); });
    } else if (what == "walk") {
        const float x = line.at(1);
        const float y = line.at(2);
        const int officer = line.words.size() > 3 ? std::stoi(line.words[3]) : -1;
        onMap([x, y, officer](MapScreen &map) {
            map.apply(officer >= 0 ? Command::choose(officer) : Command::chooseAll());
            map.apply(Command::order(x, y, true));
        });
    } else if (what == "act") {
        const float x = line.at(1);
        const float y = line.at(2);
        const int at = _elapsed;
        onMap([x, y, at](MapScreen &map) {
            std::printf("t%d act at %.0f,%.0f: %s\n", at, x, y,
                        map.apply(Command::actionClick(x, y)) ? "taken" : "nothing");
        });
    } else if (what == "use") {
        const int officer = line.words[1] == "all" ? -1 : std::stoi(line.words[1]);
        const float x = line.at(2);
        const float y = line.at(3);
        const std::string item = line.rest(4);
        const int at = _elapsed;
        onMap([officer, x, y, item, at](MapScreen &map) {
            const size_t who = officer < 0 ? 0 : size_t(officer);
            if (who >= map.officers().size())
                return;
            map.apply(officer < 0 ? Command::chooseAll() : Command::choose(officer));
            const auto &items = map.officers()[who].items;
            const auto it = std::find_if(items.begin(), items.end(), [&](const auto &i) { return i.name == item; });
            if (it == items.end()) {
                std::printf("t%d use: officer %zu has no [%s]\n", at, who, item.c_str());
                return;
            }
            map.apply(Command::chooseItem(int(who), int(it - items.begin())));
            std::printf("t%d use [%s] at %.0f,%.0f: %s\n", at, item.c_str(), x, y,
                        map.apply(Command::actionClick(x, y)) ? "taken" : "nothing");
        });
    } else if (what == "attack") {
        const bool stun = line.words.size() > 1 && line.words[1] == "stun";
        const int at = _elapsed;
        onMap([stun, at](MapScreen &map) {
            if (map.officers().empty())
                return;
            const auto &first = map.officers()[0];
            int nearest = -1;
            float distance = 0.0f;
            for (size_t i = 0; i < map.enemies().size(); ++i) {
                const auto &e = map.enemies()[i];
                const float d = std::hypot(e.x - first.x, e.y - first.y);
                if (e.alive() && (nearest < 0 || d < distance)) {
                    nearest = int(i);
                    distance = d;
                }
            }
            std::printf("t%d attack enemy %d, %.0f away\n", at, nearest, distance);
            if (nearest < 0)
                return;
            map.apply(Command::chooseAll());
            if (stun)
                map.apply(Command::plain(Command::Kind::kToggleStun));
            map.apply(Command::attack(nearest));
        });
    } else if (what == "stun") {
        const size_t part = size_t(std::stoul(line.words[1]));
        const float seconds = line.at(2);
        onMap([part, seconds](MapScreen &map) {
            for (size_t i = 0; i < map.enemies().size(); ++i)
                if (map.enemies()[i].part == part) {
                    ItemDefinition knock;
                    knock.stunDuration = seconds;
                    map.hurtEnemy(i, knock, 0, true);
                }
        });
    } else if (what == "run") {
        std::ifstream in(_scripts / line.words[1], std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        runAction(text, line.words.size() > 2 ? std::stoi(line.words[2]) : -1);
    } else if (what == "objective") {
        runAction("CSetMissionObjectiveStatusAction\n{\nObjective Name=" + line.rest(2) + "\nStatus=" + line.words[1] +
                  "\n}\n");
    } else if (what == "relay") {
        runAction("CTriggerRelayAction\n{\nRelay Name=" + line.rest(1) + "\n}\n");
    } else if (what == "activate") {
        runAction("CActivateAction\n{\nTarget Name=" + line.rest(1) + "\n}\n");
    } else if (what == "win") {
        onMap([](MapScreen &map) { map.runAction(map.progress()->mission.winAction); });
    } else if (what == "freeze-enemies") {
        // Held still as the game's own CPauseActorAction holds one, those
        // named after it left alone.
        std::vector<std::string> spared;
        std::istringstream names(line.rest(1));
        for (std::string name; std::getline(names, name, ',');)
            spared.push_back(name.substr(name.find_first_not_of(' ')));
        const TextObject *hold = keep("CPauseActorAction\n{\nTarget=$trigger\n}\n");
        onMap([hold, spared](MapScreen &map) {
            for (const auto &e : map.enemies()) {
                const std::string &name = map.map().parts[e.part].name;
                if (std::find(spared.begin(), spared.end(), name) == spared.end())
                    map.runAction(hold, -1, int(e.part));
            }
        });
    }
}

// Reads a script; false, saying why, if a line isn't one of the commands.
bool readScript(const std::filesystem::path &path, std::vector<Line> &out) {
    std::ifstream in(path);
    if (!in) {
        std::fprintf(stderr, "%s: can't be read\n", path.string().c_str());
        return false;
    }
    int number = 0;
    for (std::string text; std::getline(in, text);) {
        ++number;
        if (!text.empty() && text.back() == '\r')
            text.pop_back();
        if (const size_t hash = text.find('#'); hash != std::string::npos)
            text.erase(hash);
        Line line;
        line.number = number;
        line.text = text;
        std::istringstream words(text);
        for (std::string word; words >> word;)
            line.words.push_back(word);
        if (line.words.empty())
            continue;
        const auto it = kCommandWords.find(line.words[0]);
        uint32_t code = 0;
        uint16_t place = 0;
        if (it == kCommandWords.end() || line.words.size() < it->second ||
            (line.words[0] == "key" && !keyByName(line.words[1], code, place))) {
            std::fprintf(stderr, "%s:%d: not a command: %s\n", path.string().c_str(), number, text.c_str());
            return false;
        }
        out.push_back(std::move(line));
    }
    return true;
}

int cmdMissionPlay(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool stawayteam mission-play <game folder> <script> <output folder>\n");
        return 2;
    }
    const std::filesystem::path game = argv[2];
    const std::filesystem::path scriptPath = argv[3];
    const std::filesystem::path out = argv[4];
    std::vector<Line> script;
    if (!readScript(scriptPath, script))
        return 2;
    Copy c;
    const auto dat = fs::findFile(game, "DATA.dat");
    if (!dat || c.data.open(*dat)) {
        std::fprintf(stderr, "%s: no DATA.dat\n", argv[2]);
        return 1;
    }
    TextObject rules;
    std::vector<uint8_t> bytes;
    if (c.data.read("Rules.txt", bytes) || readTextObject(std::string(bytes.begin(), bytes.end()), rules)) {
        std::fprintf(stderr, "%s: no Rules.txt in DATA.dat\n", argv[2]);
        return 1;
    }
    std::error_code error;
    std::filesystem::create_directories(out / "saves", error);
    // What's set as the game starts.
    int mission = 1;
    for (const Line &line : script) {
        if (line.words[0] == "mission")
            mission = std::stoi(line.words[1]);
        else if (line.words[0] == "no-pause")
            c.options.pauseWhenHit = false;
    }
    c.screen.create(640, 480, PixelFormat::kRGBA32);
    c.menu = std::make_unique<MainMenu>(c.sys, c.screen, c.data, game, rules, c.options, nullptr, mission,
                                        out / "saves", out / "Save Game");
    c.thread = std::thread([&c] { c.menu->run(); });
    Player player(c, out, scriptPath.parent_path());
    for (const Line &line : script)
        player.run(line);
    // Its last calls run before it's stopped.
    tools::wait(300);
    Event quit;
    quit.type = EventType::kQuit;
    c.sys.push(quit);
    c.thread.join();
    return 0;
}

const Commands kCommands("stawayteam",
                         {
                             {"mission-play", "<game folder> <script> <output folder>",
                              "play the game by a script, logging the map and writing screenshots, to compare a "
                              "mission with a recording (docs/engines/stawayteam/TESTING.md)",
                              cmdMissionPlay},
                         });

} // namespace
