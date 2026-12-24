// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/model.h"

#include "common/text.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>

namespace reluva::starfighter {

namespace {

using namespace text;

float number(const std::string &s) {
    return std::strtof(s.c_str(), nullptr);
}
int whole(const std::string &s) {
    return int(std::strtol(s.c_str(), nullptr, 10));
}
bool isTrue(const std::string &s) {
    return equalsIgnoreCase(s, "true");
}

std::vector<std::string> linesOf(std::string_view text) {
    std::vector<std::string> lines = split(text, '\n');
    for (std::string &line : lines)
        line = trim(line);
    return lines;
}

std::vector<std::string> wordsOf(const std::string &line) {
    std::vector<std::string> words = split(line, ' ');
    std::erase(words, "");
    return words;
}

class ModelReader {
public:
    ModelReader(std::string_view text, Model &out) : _lines(linesOf(text)), _out(out) {}

    Error read() {
        static const std::set<std::string> kVersions = {"1.1", "1.2", "1.3", "1.4", "1.5", "1.6"};
        if (_lines.size() < 2 || _lines[0] != "MODEL" || !kVersions.contains(_lines[1]))
            return Error::fail("isn't a MODEL 1.1 to 1.6 file");
        _at = 2;
        return node(-1, 0);
    }

private:
    bool atEnd() const { return _at >= _lines.size() || _lines[_at].empty(); }

    Error wrong() const { return Error::fail("line " + std::to_string(_at + 1) + " isn't a model's"); }

    Error node(int parent, int depth) {
        static const std::map<std::string, Model::Kind> kKinds = {{"Group", Model::Kind::kGroup},
                                                                  {"Model", Model::Kind::kMesh},
                                                                  {"File", Model::Kind::kFile},
                                                                  {"Camera", Model::Kind::kCamera},
                                                                  {"Light", Model::Kind::kLight}};
        constexpr int kDeepest = 100; // the game's go to about 10
        if (atEnd() && parent >= 0)
            return Error::success();
        const std::vector<std::string> words = atEnd() ? std::vector<std::string>() : wordsOf(_lines[_at]);
        const auto kind = words.empty() ? kKinds.end() : kKinds.find(words[0]);
        if (kind == kKinds.end() || words.size() < 9 || depth > kDeepest)
            return wrong();
        Model::Node made;
        made.kind = kind->second;
        made.name = words[1];
        made.parent = parent;
        made.rest.position = {number(words[2]), number(words[3]), number(words[4])};
        made.rest.turn = turnOfAngles({number(words[5]), number(words[6]), number(words[7])});
        ++_at;
        int children = 0;
        if (made.kind == Model::Kind::kFile) {
            made.file = words[8];
        } else {
            children = whole(words[8]);
            made.values.assign(words.begin() + 9, words.end());
        }
        if (made.kind == Model::Kind::kMesh) {
            for (int left = words.size() > 9 ? whole(words[9]) : 0; left > 0; --left) {
                const std::vector<std::string> detail =
                    _at < _lines.size() ? wordsOf(_lines[_at]) : std::vector<std::string>();
                if (detail.size() != 3)
                    return wrong();
                made.details.push_back({detail[0] == "null" ? "" : detail[0], number(detail[1]), number(detail[2])});
                ++_at;
            }
        }
        // One of the game's (aatcom.mdl) has it seven times over.
        while (!atEnd() && _lines[_at].starts_with("USERDATA")) {
            const std::vector<std::string> notes = wordsOf(_lines[_at++]);
            for (int left = notes.size() > 1 ? whole(notes[1]) : 0; left > 0 && _at < _lines.size(); --left)
                if (std::string note = _lines[_at++]; !note.empty())
                    made.notes.push_back(std::move(note));
        }
        const int self = int(_out.nodes.size());
        _out.nodes.push_back(std::move(made));
        for (; children > 0 && !atEnd(); --children)
            if (Error err = node(self, depth + 1))
                return err;
        return Error::success();
    }

    std::vector<std::string> _lines;
    Model &_out;
    size_t _at = 0;
};

// A note's numbers: `scroll=.5,1` gives .5 and 1.
std::vector<float> numbersOf(const std::string &note) {
    std::vector<float> out;
    if (const size_t eq = note.find('='); eq != note.npos)
        for (const std::string &part : split(std::string_view(note).substr(eq + 1), ','))
            out.push_back(number(part));
    return out;
}

void readNote(const std::string &note, Material &out) {
    const std::string lower = toLower(note);
    const std::vector<float> n = numbersOf(lower);
    if (lower == "twosided" || lower == "doublesided=true") {
        out.twoSided = true;
    } else if (lower.starts_with("scroll=")) {
        out.scrollU = !n.empty() ? n[0] : 0;
        out.scrollV = n.size() > 1 ? n[1] : 0;
    } else if (lower.starts_with("animatetexture=") && n.size() >= 3 && n[0] >= 1 && n[1] >= 1) {
        out.columns = int(n[0]);
        out.rows = int(n[1]);
        out.framesPerSecond = n[2];
    }
}

} // namespace

Error readModel(std::string_view text, Model &out) {
    out = {};
    if (Error err = ModelReader(text, out).read()) {
        out = {};
        return err;
    }
    return Error::success();
}

Error readMaterial(std::string_view text, Material &out) {
    out = {};
    const std::vector<std::string> lines = linesOf(text);
    if (lines.size() < 2 || lines[0] != "MATERIAL" || (lines[1] != "1.2" && lines[1] != "1.3"))
        return Error::fail("isn't a MATERIAL 1.2 or 1.3 file");
    // How a picture is put on, its map, and from 1.3 how strongly.
    const size_t layerWords = lines[1] == "1.2" ? 2 : 3;
    std::map<std::string, Material::Layer> maps;
    bool notes = false;
    for (size_t i = 2; i < lines.size(); ++i) {
        const std::string &line = lines[i];
        if (line.empty())
            continue;
        if (notes) {
            out.notes.push_back(line);
            readNote(line, out);
            continue;
        }
        // One space between words: a map without a picture has two.
        const std::vector<std::string> words = split(line, ' ');
        if (words[0] == "map" && words.size() >= 6) {
            Material::Layer &map = maps[words[1]];
            map.picture = words[2];
            map.textureSet = size_t(std::max(0, whole(words[3])));
            map.clampU = whole(words[4]) != 0;
            map.clampV = whole(words[5]) != 0;
        } else if (words[0] == "diffuse" && words.size() >= 5) {
            out.red = uint8_t(whole(words[1]));
            out.green = uint8_t(whole(words[2]));
            out.blue = uint8_t(whole(words[3]));
            for (size_t w = 5;
                 w + layerWords <= words.size() && out.layers.size() < size_t(std::max(0, whole(words[4])));
                 w += layerWords) {
                Material::Layer layer = maps[words[w + 1]];
                layer.blend = words[w];
                if (layerWords == 3)
                    layer.strength = number(words[w + 2]);
                out.layers.push_back(std::move(layer));
            }
        } else if (words[0] == "material" && words.size() >= 6) {
            out.selfLit = isTrue(words[2]);
            out.additive = isTrue(words[3]);
            out.flatShaded = isTrue(words[4]);
            out.wireFrame = isTrue(words[5]);
        } else if (words[0] == "USERDATA") {
            notes = true;
        }
    }
    return Error::success();
}

} // namespace reluva::starfighter
