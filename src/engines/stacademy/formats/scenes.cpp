// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/scenes.h"

#include <cctype>
#include <cstdlib>
#include <sstream>

namespace reluva::stacademy {

namespace {

std::string nextLine(std::istringstream &in) {
    std::string line;
    std::getline(in, line);
    while (!line.empty() && std::isspace(uint8_t(line.back())))
        line.pop_back();
    line.erase(0, line.find_first_not_of(" \t"));
    return line;
}

std::vector<float> numbers(const std::string &line) {
    std::vector<float> out;
    const char *p = line.c_str();
    for (char *end = nullptr;; p = end) {
        const float value = std::strtof(p, &end);
        if (end == p)
            return out;
        out.push_back(value);
    }
}

} // namespace

Error readScene(const uint8_t *data, size_t size, Scene &out) {
    out = {};
    std::istringstream in(std::string(reinterpret_cast<const char *>(data), size));
    if (nextLine(in) != "LWSC" || nextLine(in) != "1")
        return Error::fail("not a LightWave scene");
    while (in) {
        const std::string line = nextLine(in);
        const size_t space = line.find(' ');
        const std::string word = line.substr(0, space);
        const std::string rest = space == std::string::npos ? "" : line.substr(space + 1);
        SceneObject *object = out.objects.empty() ? nullptr : &out.objects.back();
        if (word == "FirstFrame") {
            out.firstFrame = std::atoi(rest.c_str());
        } else if (word == "LastFrame") {
            out.lastFrame = std::atoi(rest.c_str());
        } else if (word == "FramesPerSecond") {
            out.framesPerSecond = std::strtof(rest.c_str(), nullptr);
        } else if (word == "LoadObject") {
            out.objects.emplace_back();
            out.objects.back().file = rest;
        } else if (word == "AddNullObject") {
            out.objects.emplace_back();
            out.objects.back().name = rest;
        } else if (word == "ParentObject" && object) {
            object->parent = std::atoi(rest.c_str()) - 1;
        } else if (word == "ObjectMotion" && object) {
            // How many values a key has (9), how many keys, then for each its
            // values and a line of its frame and how it's reached.
            if (std::atoi(nextLine(in).c_str()) != 9)
                return Error::fail("a scene with a motion that can't be read");
            const int count = std::atoi(nextLine(in).c_str());
            for (int i = 0; i < count; ++i) {
                const std::vector<float> values = numbers(nextLine(in));
                const std::vector<float> frame = numbers(nextLine(in));
                if (values.size() < 9 || frame.empty())
                    return Error::fail("a scene with a motion that can't be read");
                SceneKey key;
                key.frame = int(frame[0]);
                for (size_t c = 0; c < 3; ++c) {
                    key.position[c] = values[c];
                    key.angles[c] = values[c + 3];
                    key.scale[c] = values[c + 6];
                }
                object->keys.push_back(key);
            }
        } else if (word == "AddLight") {
            break; // the objects are all before the lights
        }
    }
    for (SceneObject &object : out.objects)
        if (object.parent < -1 || object.parent >= int(out.objects.size()))
            return Error::fail("a scene with an object that hangs from none of its own");
    return Error::success();
}

} // namespace reluva::stacademy
