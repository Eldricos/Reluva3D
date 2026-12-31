// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/demo.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>
#include <cstring>

namespace reluva::platformer {

namespace {

// Each press's letter in a run, in DemoPress's order.
constexpr const char kLetters[] = "LRUDJPSWIN";

} // namespace

Error parseDemo(std::string_view text, Demo &out) {
    out = Demo();
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections, 1u << 22))
        return err;
    Demo d;
    bool demo = false;
    for (const TextSection &s : sections) {
        for (size_t i = 0; i < s.lines.size(); ++i) {
            const std::string &line = s.lines[i];
            const auto bad = [&](const char *what) {
                return Error::fail(text::format("line %d: %s", s.lineNumbers[i], what));
            };
            if (s.name == "demo") {
                demo = true;
                std::string key;
                std::string value;
                if (!keyValue(line, key, value))
                    return bad("a value is key=value");
                if (key == "level" && !plainFileName(value))
                    return bad("the level is a file in levels/");
                if (key == "level")
                    d.level = value;
                else if (key == "episode" && !value.empty() && !enemyTypeName(value))
                    return bad("the episode is an episode's id");
                else if (key == "episode")
                    d.episode = value;
                else if (key == "skill" && !parseNumber(value, d.skill, 0, 2))
                    return bad("the skill is 0, 1 or 2");
                else if (key == "start") {
                    const size_t comma = value.find(',');
                    if (comma == std::string::npos || !parseNumber(value.substr(0, comma), d.startX, 0, 1 << 24) ||
                        !parseNumber(value.substr(comma + 1), d.startY, 0, 1 << 24))
                        return bad("the start is x,y in the world's units");
                    d.fromSpot = true;
                }
            } else if (s.name == "presses") {
                // <ticks> <letters>, or - for none held.
                std::vector<std::string> words;
                int count = 0;
                if (!splitWords(line, words) || words.size() != 2 || !parseNumber(words[0], count, 1, kMaxDemoTicks))
                    return bad("a run of presses is <ticks> <letters>");
                DemoTick bits = 0;
                for (const char c : words[1] == "-" ? std::string() : words[1]) {
                    const char *at = std::strchr(kLetters, c);
                    if (!at || c == 0)
                        return bad("the presses are L, R, U, D, J, P, S, W, I and N, or - for none");
                    bits |= DemoTick(1 << (at - kLetters));
                }
                if (int(d.ticks.size()) + count > kMaxDemoTicks)
                    return bad("the demo is longer than ten minutes");
                d.ticks.insert(d.ticks.end(), size_t(count), bits);
            }
        }
    }
    if (!demo || d.level.empty())
        return Error::fail("it doesn't say its level");
    out = std::move(d);
    return Error::success();
}

std::string writeDemo(const Demo &d) {
    std::string out = "# A demo of a Reluva platformer game (docs/engines/platformer/formats/demo.md).\n[demo]\n";
    if (!d.episode.empty())
        out += "episode=" + d.episode + "\n";
    out += "level=" + d.level + "\n" + text::format("skill=%d\n", d.skill);
    if (d.fromSpot)
        out += text::format("start=%d,%d\n", d.startX, d.startY);
    out += "\n[presses]\n";
    for (size_t i = 0; i < d.ticks.size();) {
        size_t run = 1;
        while (i + run < d.ticks.size() && d.ticks[i + run] == d.ticks[i])
            ++run;
        std::string letters;
        for (int b = 0; kLetters[b]; ++b)
            if (d.ticks[i] & (1 << b))
                letters += kLetters[b];
        out += text::format("%d %s\n", int(run), letters.empty() ? "-" : letters.c_str());
        i += run;
    }
    return out;
}

std::vector<std::string> demoFiles(const std::filesystem::path &gameDir) {
    std::vector<std::string> files;
    const auto dir = fs::findDirectory(gameDir, kDemosFolder);
    std::error_code ec;
    if (dir)
        for (const auto &entry : std::filesystem::directory_iterator(*dir, ec)) {
            const std::string name = entry.path().filename().string();
            if (entry.is_regular_file(ec) && text::toLower(entry.path().extension().string()) == ".txt" &&
                plainFileName(name))
                files.push_back(name);
        }
    std::stable_sort(files.begin(), files.end());
    return files;
}

} // namespace reluva::platformer
