// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/project.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace reluva::platformer {

namespace {

// [player]'s keys and the fields they set, with the range each may have.
struct TuningKey {
    const char *key;
    int Tuning::*field;
    int min;
    int max;
};
const TuningKey kTuningKeys[] = {
    {"walk", &Tuning::walk, 1, 256},
    {"air", &Tuning::air, 1, 256},
    {"jump", &Tuning::jump, 1, 512},
    {"jump_hold", &Tuning::jumpHold, 0, 120},
    {"coyote", &Tuning::coyote, 0, 60},
    {"jump_buffer", &Tuning::jumpBuffer, 0, 60},
    {"gravity", &Tuning::gravity, 1, 64},
    {"max_fall", &Tuning::maxFall, 1, 256},
    {"pogo", &Tuning::pogo, 1, 512},
    {"pogo_high", &Tuning::pogoHigh, 1, 512},
    {"pogo_hold", &Tuning::pogoHold, 0, 120},
    {"climb", &Tuning::climb, 1, 256},
    {"slide", &Tuning::slide, 1, 256},
    {"shot", &Tuning::shot, 1, 512},
    {"shot_ticks", &Tuning::shotTicks, 1, 600},
    {"conveyor", &Tuning::conveyor, 0, 256},
    {"spring", &Tuning::spring, 1, 512},
    {"swim", &Tuning::swim, 1, 256},
    {"water_walk", &Tuning::waterWalk, 1, 256},
    {"water_gravity", &Tuning::waterGravity, 0, 64},
    {"water_fall", &Tuning::waterFall, 1, 256},
};

// [view]'s, the same way.
struct ViewKey {
    const char *key;
    int ViewTuning::*field;
    int min;
    int max;
};
const ViewKey kViewKeys[] = {
    {"lead", &ViewTuning::lead, 0, 160},
    {"lead_turn", &ViewTuning::leadTurn, 0, 240},
    {"lead_speed", &ViewTuning::leadSpeed, 1, 32},
    {"zone", &ViewTuning::zone, 0, 100},
    {"stand_at", &ViewTuning::standAt, 0, 100},
    {"settle", &ViewTuning::settle, 1, 60},
    {"top", &ViewTuning::top, 0, 50},
    {"bottom", &ViewTuning::bottom, 0, 50},
    {"fast_fall", &ViewTuning::fastFall, 1, 256},
    {"fall_shows", &ViewTuning::fallShows, 0, 200},
    {"look_after", &ViewTuning::lookAfter, 1, 240},
    {"look_up", &ViewTuning::lookUp, 0, 200},
    {"look_down", &ViewTuning::lookDown, 0, 200},
    {"look_speed", &ViewTuning::lookSpeed, 1, 32},
};

// [easy]'s, [normal]'s and [hard]'s keys, the same way.
struct SkillKey {
    const char *key;
    int SkillTuning::*field;
    int min;
    int max;
};
const SkillKey kSkillKeys[] = {
    {"extra_lives", &SkillTuning::extraLives, -98, 98},     {"extra_ammo", &SkillTuning::extraAmmo, -99, 99},
    {"enemy_speed", &SkillTuning::enemySpeed, 25, 400},     {"extra_shots", &SkillTuning::extraShots, -49, 49},
    {"dart_interval", &SkillTuning::dartInterval, 25, 400},
};

// The sections of each Skill, in its order.
const char *const kSkillSections[] = {"easy", "normal", "hard"};

int skillSection(const std::string &name) {
    for (int i = 0; i < 3; ++i)
        if (name == kSkillSections[i])
            return i;
    return -1;
}

} // namespace

bool isProjectText(std::string_view text) {
    std::vector<TextSection> sections;
    if (splitSections(text, sections, 1u << 20))
        return false;
    for (const TextSection &section : sections) {
        if (section.name != "game")
            continue;
        for (const std::string &line : section.lines) {
            std::string key;
            std::string value;
            if (keyValue(line, key, value) && key == "engine")
                return value == "platformer";
        }
    }
    return false;
}

Error parseProject(std::string_view text, Project &out) {
    out = Project();
    if (!isProjectText(text))
        return Error::fail("it isn't a platformer game's game.ini (its [game] has no engine=platformer)");
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections, 1u << 20))
        return err;
    Project p;
    for (const TextSection &section : sections) {
        // Another's lines are kept as they are, whatever they hold, as a level's are.
        const int skill = skillSection(section.name);
        if (section.name != "game" && section.name != "player" && section.name != "view" && skill < 0) {
            p.unused.addSection(section);
            continue;
        }
        for (size_t i = 0; i < section.lines.size(); ++i) {
            const int line = section.lineNumbers[i];
            std::string key;
            std::string value;
            if (!keyValue(section.lines[i], key, value))
                return Error::fail(text::format("line %d: a setting is key=value", line));
            bool good = true;
            if (section.name == "game") {
                const auto file = [&](std::string &field) {
                    field = value;
                    return value.empty() || plainFileName(value);
                };
                if (key == "title")
                    p.title = value;
                else if (key == "author")
                    p.author = value;
                else if (key == "start")
                    good = file(p.start) && !value.empty();
                else if (key == "lives")
                    good = parseNumber(value, p.lives, 0, 99);
                else if (key == "extra_life")
                    good = parseNumber(value, p.extraLife, 0, 100000000);
                else if (key == "drops_for_life")
                    good = parseNumber(value, p.dropsForLife, 0, 10000);
                else if (key == "ammo")
                    good = parseNumber(value, p.ammo, 0, 99);
                else if (key == "goal_count")
                    good = parseNumber(value, p.goalCount, 0, 1000);
                else if (key == "goal_name")
                    p.goalName = value;
                else if (key == "title_music")
                    good = file(p.titleMusic);
                else if (key == "map_music")
                    good = file(p.mapMusic);
                else if (key == "editor")
                    p.editor = value != "0";
                else if (key == "time_bonus")
                    good = parseNumber(value, p.timeBonus, 0, 10000);
                else if (key == "secret_bonus")
                    good = parseNumber(value, p.secretBonus, 0, 1000000);
                else if (key == "items_bonus")
                    good = parseNumber(value, p.itemsBonus, 0, 1000000);
                else if (key == "demo_wait")
                    good = parseNumber(value, p.demoWait, 0, 3600);
                else if (key != "engine")
                    p.unused.addKey(section.name, section.lines[i]);
            } else if (section.name == "player") {
                const auto t = std::find_if(std::begin(kTuningKeys), std::end(kTuningKeys),
                                            [&](const TuningKey &k) { return key == k.key; });
                if (t == std::end(kTuningKeys))
                    p.unused.addKey(section.name, section.lines[i]);
                else
                    good = parseNumber(value, p.tuning.*t->field, t->min, t->max);
            } else if (section.name == "view") {
                const auto v = std::find_if(std::begin(kViewKeys), std::end(kViewKeys),
                                            [&](const ViewKey &k) { return key == k.key; });
                if (v == std::end(kViewKeys))
                    p.unused.addKey(section.name, section.lines[i]);
                else
                    good = parseNumber(value, p.view.*v->field, v->min, v->max);
            } else {
                const auto k = std::find_if(std::begin(kSkillKeys), std::end(kSkillKeys),
                                            [&](const SkillKey &k) { return key == k.key; });
                if (k == std::end(kSkillKeys))
                    p.unused.addKey(section.name, section.lines[i]);
                else
                    good = parseNumber(value, p.skills[size_t(skill)].*k->field, k->min, k->max);
            }
            if (!good)
                return Error::fail(
                    text::format("line %d: \"%s\" isn't a value %s can have", line, value.c_str(), key.c_str()));
        }
    }
    out = std::move(p);
    return Error::success();
}

std::string writeProject(const Project &p) {
    std::string out = "# A game made with Reluva's platformer engine (docs/engines/platformer/formats/game-ini.md).\n"
                      "[game]\nengine=platformer\n";
    out += "title=" + p.title + "\n";
    if (!p.author.empty())
        out += "author=" + p.author + "\n";
    out += "start=" + p.start + "\n";
    out += text::format("lives=%d\nextra_life=%d\ndrops_for_life=%d\nammo=%d\n", p.lives, p.extraLife, p.dropsForLife,
                        p.ammo);
    out += text::format("goal_count=%d\ngoal_name=%s\n", p.goalCount, p.goalName.c_str());
    if (!p.titleMusic.empty())
        out += "title_music=" + p.titleMusic + "\n";
    if (!p.mapMusic.empty())
        out += "map_music=" + p.mapMusic + "\n";
    out += std::string("editor=") + (p.editor ? "1" : "0") + "\n";
    out += text::format("time_bonus=%d\nsecret_bonus=%d\nitems_bonus=%d\n", p.timeBonus, p.secretBonus, p.itemsBonus);
    if (p.demoWait != Project().demoWait)
        out += text::format("demo_wait=%d\n", p.demoWait);
    out += p.unused.keysOf("game");
    const Tuning defaults;
    std::string player;
    for (const TuningKey &t : kTuningKeys)
        if (p.tuning.*t.field != defaults.*t.field)
            player += text::format("%s=%d\n", t.key, p.tuning.*t.field);
    player += p.unused.keysOf("player");
    if (!player.empty())
        out += "\n[player]\n" + player;
    const ViewTuning viewDefaults;
    std::string view;
    for (const ViewKey &v : kViewKeys)
        if (p.view.*v.field != viewDefaults.*v.field)
            view += text::format("%s=%d\n", v.key, p.view.*v.field);
    view += p.unused.keysOf("view");
    if (!view.empty())
        out += "\n[view]\n" + view;
    for (size_t i = 0; i < p.skills.size(); ++i) {
        std::string skill;
        for (const SkillKey &k : kSkillKeys)
            if (p.skills[i].*k.field != kSkillDefaults[i].*k.field)
                skill += text::format("%s=%d\n", k.key, p.skills[i].*k.field);
        skill += p.unused.keysOf(kSkillSections[i]);
        if (!skill.empty())
            out += std::string("\n[") + kSkillSections[i] + "]\n" + skill;
    }
    return out + p.unused.writeSections();
}

Error loadProject(const std::filesystem::path &dir, Project &out) {
    const auto file = fs::findFile(dir, kProjectFile);
    std::string text;
    if (!file || !readText(*file, text, 1u << 20))
        return Error::fail(std::string("The game's ") + kProjectFile + " can't be read");
    if (Error err = parseProject(text, out))
        return Error::fail(std::string(kProjectFile) + ": " + err.message);
    return Error::success();
}

std::vector<std::string> badlyNamedFiles(const std::filesystem::path &gameDir) {
    const struct {
        const char *folder;
        bool (*read)(const std::filesystem::path &);
    } kinds[] = {
        {kLevelsFolder, [](const std::filesystem::path &f) { return text::toLower(f.extension().string()) == ".lvl"; }},
        {kMusicFolder, [](const std::filesystem::path &f) { return hasExtensionOf(f, kMusicExtensions); }},
        {"", [](const std::filesystem::path &f) { return text::toLower(f.extension().string()) == ".png"; }}};
    std::vector<std::string> bad;
    for (const auto &kind : kinds) {
        const auto dir = kind.folder[0] ? fs::findDirectory(gameDir, kind.folder) : std::optional(gameDir);
        if (!dir)
            continue;
        std::vector<std::string> files;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator(*dir, ec)) {
            const std::string name = entry.path().filename().string();
            if (entry.is_regular_file(ec) && kind.read(entry.path()) && !plainFileName(name))
                files.push_back((kind.folder[0] ? std::string(kind.folder) + "/" : std::string()) + name);
        }
        std::stable_sort(files.begin(), files.end());
        bad.insert(bad.end(), files.begin(), files.end());
    }
    return bad;
}

std::string badFileName(const std::string &file) {
    // Short enough for the editor's status line beside a level's name.
    return file + " can't be used: up to 64 letters, digits, -, _ and dots, no dot first or two together";
}

} // namespace reluva::platformer
