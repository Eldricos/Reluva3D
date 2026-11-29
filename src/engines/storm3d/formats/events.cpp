// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/storm3d/formats/events.h"

#include <sstream>

namespace reluva::storm3d {

namespace {

// The text after a word on its line, its quotes taken off.
std::string quoted(const std::string &line) {
    const size_t a = line.find('"');
    const size_t b = line.rfind('"');
    return a == std::string::npos || b <= a ? std::string() : line.substr(a + 1, b - a - 1);
}

} // namespace

Error Events::parse(std::string_view text) {
    std::istringstream in{std::string(text)};
    std::string line;
    Event *at = nullptr;
    while (std::getline(in, line)) {
        // '#' starts a comment (0x43b490).
        if (const size_t hash = line.find('#'); hash != std::string::npos)
            line.erase(hash);
        std::istringstream words(line);
        std::string word;
        if (!(words >> word))
            continue;
        if (const size_t brace = word.find('{'); brace != std::string::npos) {
            at = &_events[word.substr(0, brace)];
            continue;
        }
        if (word == "}") {
            at = nullptr;
            continue;
        }
        if (!at)
            continue;
        if (word == "Sound") {
            std::string race;
            words >> race;
            if (race.size() > 2 && race.front() == '<' && race.back() == '>')
                at->sounds[race.substr(1, race.size() - 2)].push_back(quoted(line));
            else
                at->sound.push_back(quoted(line));
        } else if (word == "Text") {
            at->text = quoted(line);
        } else if (word == "TriggerInterval") {
            words >> at->interval;
        } else if (word == "SoundPriority") {
            words >> at->priority;
        } else if (word == "Global") {
            at->global = true;
        } else if (word == "SaveLocation") {
            at->saveLocation = true;
        } else if (word == "Marker") {
            // Named values in any order, each its default unless given (0x4831d0).
            Event::Marker m;
            std::string key;
            while (words >> key) {
                if (key == "radius")
                    words >> m.radius;
                else if (key == "shrink")
                    words >> m.shrink;
                else if (key == "time")
                    words >> m.time;
                else if (key == "color")
                    words >> m.colour[0] >> m.colour[1] >> m.colour[2];
            }
            at->marker = m;
        }
    }
    return Error::success();
}

const Events::Event *Events::find(const std::string &name) const {
    auto it = _events.find(name);
    return it == _events.end() ? nullptr : &it->second;
}

} // namespace reluva::storm3d
