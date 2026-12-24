// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/game/model_set.h"

#include "common/fs.h"
#include "engines/starfighter/formats/packfile.h"

#include <algorithm>
#include <set>

namespace reluva::starfighter {

namespace {

template<typename T>
const T *findIn(const std::map<std::string, T> &map, const std::string &name) {
    const auto it = map.find(fs::toLower(name));
    return it != map.end() ? &it->second : nullptr;
}

} // namespace

Error ModelSet::open(std::vector<uint8_t> packfile) {
    *this = {};
    Packfile pak;
    if (Error err = pak.open(std::move(packfile)))
        return err;
    std::map<std::string, Model> models;
    for (const Packfile::Entry &entry : pak.entries()) {
        const std::string name = fs::toLower(entry.name);
        std::vector<uint8_t> bytes;
        if (Error err = pak.read(entry, bytes))
            return err;
        const std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        Error err = Error::success();
        if (name.ends_with(".msh"))
            err = readMesh(bytes, _meshes[name]);
        else if (name.ends_with(".mtl"))
            err = readMaterial(text, _materials[name]);
        else if (name.ends_with(".ani"))
            err = readAnimation(bytes, _animations[name]);
        else if (name.ends_with(".mdl"))
            err = readModel(text, models[name]);
        if (err)
            return Error::fail(entry.name + ": " + err.message);
    }
    // The main one is the one no other stands for.
    std::set<std::string> used;
    for (const auto &[name, model] : models)
        for (const Model::Node &node : model.nodes)
            if (!node.file.empty())
                used.insert(fs::toLower(node.file));
    const auto main =
        std::find_if(models.begin(), models.end(), [&](const auto &item) { return !used.contains(item.first); });
    if (main == models.end())
        return Error::fail("it has no model");
    _stem = main->first.substr(0, main->first.size() - 4);
    return join(models, main->first, -1, 0);
}

Error ModelSet::join(const std::map<std::string, Model> &models, const std::string &name, int parent, int depth) {
    constexpr int kDeepest = 8; // the game's are one deep
    const Model *model = findIn(models, name);
    if (!model || depth > kDeepest)
        return Error::fail(name + " isn't in it");
    const int first = int(_model.nodes.size());
    // A file's root is placed by the node that stands for it: its own
    // placement is the one it had in the artist's scene.
    for (size_t i = 0; i < model->nodes.size(); ++i) {
        Model::Node node = model->nodes[i];
        node.parent = node.parent < 0 ? parent : node.parent + first;
        if (i == 0 && parent >= 0)
            node.rest = {};
        _model.nodes.push_back(std::move(node));
    }
    for (size_t i = 0; i < model->nodes.size(); ++i)
        if (model->nodes[i].kind == Model::Kind::kFile)
            if (Error err = join(models, model->nodes[i].file, first + int(i), depth + 1))
                return err;
    return Error::success();
}

const Mesh *ModelSet::mesh(const std::string &name) const {
    return findIn(_meshes, name);
}

const Material *ModelSet::material(const std::string &name) const {
    return findIn(_materials, name);
}

const Animation *ModelSet::animation(size_t node) const {
    return findIn(_animations, _stem + "-" + _model.nodes[node].name + ".ani");
}

std::vector<std::string> ModelSet::rangeNames() const {
    std::set<std::string> names;
    for (const auto &[file, animation] : _animations)
        for (const Animation::Range &range : animation.ranges)
            names.insert(range.name);
    return {names.begin(), names.end()};
}

float ModelSet::length() const {
    float longest = 0;
    for (const auto &[file, animation] : _animations)
        longest = std::max(longest, animation.length());
    return longest;
}

std::vector<Placement> ModelSet::placements(bool animated, float time) const {
    std::vector<Placement> out;
    out.reserve(_model.nodes.size());
    for (size_t i = 0; i < _model.nodes.size(); ++i) {
        const Model::Node &node = _model.nodes[i];
        const Animation *moves = animated ? animation(i) : nullptr;
        const Placement own = moves ? moves->at(time, node.rest) : node.rest;
        out.push_back(node.parent >= 0 ? out[size_t(node.parent)] * own : own);
    }
    return out;
}

size_t ModelSet::detailLevels() const {
    size_t most = 0;
    for (const Model::Node &node : _model.nodes)
        most = std::max(most, node.details.size());
    return most;
}

} // namespace reluva::starfighter
