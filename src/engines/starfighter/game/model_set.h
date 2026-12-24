// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/starfighter/formats/animation.h"
#include "engines/starfighter/formats/mesh.h"
#include "engines/starfighter/formats/model.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::starfighter {

/** A model's packfile (.pmdl) read whole, its parts put together. */
class ModelSet {
public:
    /** Reads one; fails with the name of the file in it that's wrong. */
    Error open(std::vector<uint8_t> packfile);

    /** The tree, with what each kFile node stands for hung under it. */
    const Model &model() const { return _model; }
    /** Null for one that isn't in the packfile. */
    ///@{
    const Mesh *mesh(const std::string &name) const;
    const Material *material(const std::string &name) const;
    ///@}
    /** A node's animation; null for none. */
    const Animation *animation(size_t node) const;
    /** The names of the parts' ranges, each once, in the order of the names. */
    std::vector<std::string> rangeNames() const;
    /** The longest animation's length, in seconds. */
    float length() const;

    /** Where each node is, at `time` in seconds if `animated`, else at rest. */
    std::vector<Placement> placements(bool animated, float time) const;
    /** How many levels of detail the node with the most has. */
    size_t detailLevels() const;

    size_t meshCount() const { return _meshes.size(); }
    size_t materialCount() const { return _materials.size(); }
    size_t animationCount() const { return _animations.size(); }

private:
    Error join(const std::map<std::string, Model> &models, const std::string &name, int parent, int depth);

    std::string _stem; // what the files' names start with, in lower case
    Model _model;
    std::map<std::string, Mesh> _meshes; // each by name in lower case
    std::map<std::string, Material> _materials;
    std::map<std::string, Animation> _animations;
};

} // namespace reluva::starfighter
