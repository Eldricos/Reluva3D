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
};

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
        if (section.name != "game" && section.name != "player") {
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
                else if (key != "engine")
                    p.unused.addKey(section.name, section.lines[i]);
            } else if (section.name == "player") {
                const auto t = std::find_if(std::begin(kTuningKeys), std::end(kTuningKeys),
                                            [&](const TuningKey &k) { return key == k.key; });
                if (t == std::end(kTuningKeys))
                    p.unused.addKey(section.name, section.lines[i]);
                else
                    good = parseNumber(value, p.tuning.*t->field, t->min, t->max);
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
    out += p.unused.keysOf("game");
    const Tuning defaults;
    std::string player;
    for (const TuningKey &t : kTuningKeys)
        if (p.tuning.*t.field != defaults.*t.field)
            player += text::format("%s=%d\n", t.key, p.tuning.*t.field);
    player += p.unused.keysOf("player");
    if (!player.empty())
        out += "\n[player]\n" + player;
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
        const char *extension;
    } kinds[] = {{kLevelsFolder, ".lvl"}, {kMusicFolder, ".mid"}, {"", ".png"}};
    std::vector<std::string> bad;
    for (const auto &kind : kinds) {
        const auto dir = kind.folder[0] ? fs::findDirectory(gameDir, kind.folder) : std::optional(gameDir);
        if (!dir)
            continue;
        std::vector<std::string> files;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator(*dir, ec)) {
            const std::string name = entry.path().filename().string();
            if (entry.is_regular_file(ec) && text::toLower(entry.path().extension().string()) == kind.extension &&
                !plainFileName(name))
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
