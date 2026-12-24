// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/model.h"

#include "common/bytes.h"

#include <bit>
#include <map>

namespace reluva::xwing {

namespace {

constexpr int kVersion = -5;
constexpr size_t kHeader = 8;
constexpr size_t kNodeSize = 24;
constexpr int kMaxDepth = 16;
constexpr size_t kMaxNodes = 100000;

// What a node is, by its number in the file.
enum NodeType {
    kGroup = 0,
    kFaces = 1,
    kVertices = 3,
    kTextureName = 7,
    kNormals = 11,
    kTexVertices = 13,
    kTexture = 20,
    kDetails = 21,
    kHardpoint = 22,
    kMarkings = 24,
    kPart = 25,
    kAlpha = 26,
    kEngineGlow = 28,
};

float readFloat(const uint8_t *p) {
    return std::bit_cast<float>(readLE32(p));
}

Model::Vec3 readVec3(const uint8_t *p) {
    return {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
}

class Reader {
public:
    Reader(const std::vector<uint8_t> &data, Model &model) : _data(data), _model(model) {}

    bool read() {
        if (_data.size() < kHeader + 14 || int32_t(readLE32(_data.data())) != kVersion ||
            readLE32(&_data[4]) != _data.size() - kHeader)
            return false;
        _base = readLE32(&_data[kHeader]);
        const uint32_t count = readLE32(&_data[kHeader + 6]);
        const uint8_t *roots = at(readLE32(&_data[kHeader + 10]), uint64_t(count) * 4);
        if (!roots)
            return false;
        std::vector<uint32_t> meshes;
        for (uint32_t i = 0; i < count; ++i)
            if (const uint32_t root = readLE32(roots + size_t(i) * 4))
                meshes.push_back(root);
        // Faces name textures of other meshes, before or after their own.
        for (uint32_t root : meshes)
            if (!findTextures(root, 0))
                return false;
        for (uint32_t root : meshes) {
            Node node;
            if (!readNode(root, node))
                return false;
            // Five models have textures beside their meshes.
            if (node.type == kGroup && !readMesh(node))
                return false;
        }
        return true;
    }

private:
    struct Node {
        int type = 0;
        uint32_t name = 0;
        uint32_t count = 0;
        uint32_t data = 0;
        std::vector<uint32_t> children; // 0 for one that isn't there
    };

    // What a pointer in the file is to: they're from where it was built in memory.
    const uint8_t *at(uint32_t pointer, uint64_t size) const {
        const uint64_t offset = uint64_t(pointer) - _base + kHeader;
        if (pointer < _base || offset + size > _data.size())
            return nullptr;
        return _data.data() + offset;
    }

    bool readNode(uint32_t pointer, Node &out) {
        const uint8_t *p = at(pointer, kNodeSize);
        if (!p || ++_nodes > kMaxNodes)
            return false;
        out.name = readLE32(p);
        out.type = int(readLE32(p + 4));
        const uint32_t count = readLE32(p + 8);
        out.count = readLE32(p + 16);
        out.data = readLE32(p + 20);
        const uint8_t *children = count ? at(readLE32(p + 12), uint64_t(count) * 4) : nullptr;
        if (count && !children)
            return false;
        for (uint32_t i = 0; i < count; ++i)
            out.children.push_back(readLE32(children + size_t(i) * 4));
        return true;
    }

    bool findTextures(uint32_t pointer, int depth) {
        Node node;
        if (depth > kMaxDepth || !readNode(pointer, node))
            return false;
        if (node.type == kTexture && !_textures.contains(pointer) && !readTexture(pointer, node))
            return false;
        for (uint32_t child : node.children)
            if (child && !findTextures(child, depth + 1))
                return false;
        return true;
    }

    bool readTexture(uint32_t pointer, const Node &node) {
        constexpr uint64_t kTextureHeader = 24;
        const uint8_t *p = at(node.data, kTextureHeader);
        const uint8_t *name = at(node.name, 9);
        if (!p || !name)
            return false;
        Model::Texture t;
        t.name = text(name);
        const uint32_t w = readLE32(p + 16);
        const uint32_t h = readLE32(p + 20);
        // One has no pixels at all.
        if (w > 4096 || h > 4096)
            return false;
        t.w = int(w);
        t.h = int(h);
        const size_t size = size_t(w) * h;
        const uint8_t *pixels = at(node.data, kTextureHeader + size);
        if (!pixels)
            return false;
        pixels += kTextureHeader;
        t.pixels.assign(pixels, pixels + size);
        const uint32_t palette = readLE32(p);
        if (const auto known = _palettes.find(palette); known != _palettes.end()) {
            t.palette = known->second;
        } else {
            const uint8_t *colours = at(palette, sizeof(Model::Palette));
            if (!colours)
                return false;
            t.palette = _palettes[palette] = _model.palettes.size();
            Model::Palette &to = _model.palettes.emplace_back();
            for (size_t i = 0; i < to.size(); ++i)
                to[i] = readLE16(colours + i * 2);
        }
        for (uint32_t child : node.children) {
            Node alpha;
            if (!child)
                continue;
            if (!readNode(child, alpha))
                return false;
            if (alpha.type != kAlpha)
                continue;
            const uint8_t *values = at(alpha.data, size);
            if (!values)
                return false;
            t.alpha.assign(values, values + size);
        }
        _names.emplace(t.name, _model.textures.size());
        _textures[pointer] = _model.textures.size();
        _model.textures.push_back(std::move(t));
        return true;
    }

    static std::string text(const uint8_t *p) {
        const std::string all(p, p + 9);
        return all.c_str();
    }

    bool readMesh(const Node &root) {
        Model::Mesh mesh;
        std::vector<uint32_t> details;
        if (!readParts(root, mesh, details, 0))
            return false;
        // Read last: faces are checked against the vertices.
        for (uint32_t child : details)
            if (!readDetails(child, mesh))
                return false;
        _model.meshes.push_back(std::move(mesh));
        return true;
    }

    // A mesh's parts, some of them in groups within it.
    bool readParts(const Node &group, Model::Mesh &mesh, std::vector<uint32_t> &details, int depth) {
        if (depth > kMaxDepth)
            return false;
        for (uint32_t child : group.children) {
            Node node;
            if (!child)
                continue;
            if (!readNode(child, node))
                return false;
            const uint64_t count = node.count;
            switch (node.type) {
            case kGroup:
                if (!readParts(node, mesh, details, depth + 1))
                    return false;
                break;
            case kVertices:
            case kNormals: {
                const uint8_t *p = at(node.data, count * 12);
                if (!p)
                    return false;
                auto &to = node.type == kVertices ? mesh.vertices : mesh.normals;
                for (size_t i = 0; i < count; ++i)
                    to.push_back(readVec3(p + i * 12));
                break;
            }
            case kTexVertices: {
                const uint8_t *p = at(node.data, count * 8);
                if (!p)
                    return false;
                for (size_t i = 0; i < count; ++i)
                    mesh.texVertices.push_back({readFloat(p + i * 8), readFloat(p + i * 8 + 4)});
                break;
            }
            case kHardpoint: {
                const uint8_t *p = at(node.data, 16);
                if (!p)
                    return false;
                mesh.hardpoints.push_back({int(readLE32(p)), readVec3(p + 4)});
                break;
            }
            case kPart: {
                const uint8_t *p = at(node.data, 4);
                if (!p)
                    return false;
                mesh.type = int(readLE32(p));
                break;
            }
            case kEngineGlow:
                ++mesh.engineGlows;
                break;
            case kDetails:
                details.push_back(child);
                break;
            default:
                break;
            }
        }
        return true;
    }

    bool readDetails(uint32_t pointer, Model::Mesh &mesh) {
        Node node;
        if (!readNode(pointer, node))
            return false;
        const uint8_t *limits = at(node.data, uint64_t(node.count) * 4);
        if (!limits || node.children.size() > node.count)
            return false;
        for (size_t i = 0; i < node.children.size(); ++i) {
            Node shape;
            if (!node.children[i])
                continue;
            if (!readNode(node.children[i], shape))
                return false;
            Model::Detail detail;
            detail.limit = readFloat(limits + i * 4);
            // A texture is for the faces after it.
            std::vector<size_t> textures;
            for (uint32_t child : shape.children) {
                Node part;
                if (!child)
                    continue;
                if (!readNode(child, part))
                    return false;
                if (part.type == kFaces) {
                    Model::FaceGroup group;
                    group.textures = textures;
                    if (!readFaces(part, mesh, group))
                        return false;
                    detail.groups.push_back(std::move(group));
                } else if (part.type == kMarkings) {
                    textures.clear();
                    for (uint32_t marking : part.children) {
                        Node texture;
                        if (!marking)
                            continue;
                        if (!readNode(marking, texture) || !addTexture(marking, texture, textures))
                            return false;
                    }
                } else if (part.type == kTexture || part.type == kTextureName) {
                    textures.clear();
                    if (!addTexture(child, part, textures))
                        return false;
                }
            }
            mesh.details.push_back(std::move(detail));
        }
        return true;
    }

    bool addTexture(uint32_t pointer, const Node &node, std::vector<size_t> &out) {
        if (node.type == kTexture) {
            const auto found = _textures.find(pointer);
            if (found == _textures.end())
                return false;
            out.push_back(found->second);
            return true;
        }
        if (node.type != kTextureName)
            return true;
        const uint8_t *name = at(node.data, 9);
        if (!name)
            return false;
        if (const auto found = _names.find(text(name)); found != _names.end())
            out.push_back(found->second);
        else
            ++_model.missingTextures;
        return true;
    }

    bool readFaces(const Node &node, const Model::Mesh &mesh, Model::FaceGroup &out) {
        constexpr uint64_t kIndices = 64;
        constexpr uint64_t kNormal = 12;
        const uint8_t *p = at(node.data, 4 + node.count * (kIndices + kNormal));
        if (!p)
            return false;
        p += 4; // how many edges they have
        const uint8_t *normals = p + node.count * kIndices;
        for (size_t f = 0; f < node.count; ++f, p += kIndices) {
            Model::Face face;
            face.corners = int32_t(readLE32(p + 12)) < 0 ? 3 : 4;
            face.normal = readVec3(normals + f * kNormal);
            bool good = true;
            // Vertices, edges, texture vertices, normals: four of each.
            auto take = [&](size_t part, size_t limit, std::array<int, 4> &to) {
                to.fill(-1);
                for (size_t c = 0; c < size_t(face.corners); ++c) {
                    const uint32_t index = readLE32(p + part * 16 + c * 4);
                    good &= index < limit;
                    to[c] = int(index);
                }
            };
            take(0, mesh.vertices.size(), face.vertices);
            take(2, mesh.texVertices.size(), face.texVertices);
            take(3, mesh.normals.size(), face.normals);
            if (good)
                out.faces.push_back(face);
            else
                ++_model.badFaces;
        }
        return true;
    }

    const std::vector<uint8_t> &_data;
    Model &_model;
    uint32_t _base = 0;
    size_t _nodes = 0;
    std::map<uint32_t, size_t> _textures; // by their nodes
    std::map<uint32_t, size_t> _palettes;
    std::map<std::string, size_t> _names;
};

} // namespace

Error parseModel(const std::vector<uint8_t> &data, Model &out) {
    out = Model();
    Model model;
    if (!Reader(data, model).read())
        return Error::fail("not a model, or damaged");
    out = std::move(model);
    return Error::success();
}

} // namespace reluva::xwing
