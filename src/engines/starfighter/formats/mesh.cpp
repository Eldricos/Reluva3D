// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/mesh.h"

#include "common/text.h"
#include "engines/starfighter/formats/data_reader.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace reluva::starfighter {

namespace {

// Version 1.2: the same numbers in the same order, in text.
class TextReader {
public:
    explicit TextReader(std::string text) : _text(std::move(text)) {
        std::replace(_text.begin(), _text.end(), ',', ' ');
        _in.str(_text);
    }
    std::string textTo(std::string_view) {
        std::string line;
        std::getline(_in >> std::ws, line);
        return text::trim(line);
    }
    uint8_t byte() { return uint8_t(number()); }
    uint16_t word() { return uint16_t(number()); }
    float number() {
        std::string word;
        _in >> word;
        return std::strtof(word.c_str(), nullptr);
    }
    // Each number takes a character at least.
    bool has(size_t count, size_t) const { return count <= _text.size(); }
    bool ok() const { return !_in.fail(); }
    bool finished() {
        std::string more;
        return ok() && !(_in >> more);
    }

private:
    std::string _text;
    std::istringstream _in;
};

template<typename Reader>
Vector readVector(Reader &in) {
    Vector v;
    v.x = in.number();
    v.y = in.number();
    v.z = in.number();
    return v;
}

template<typename Reader>
bool readPart(Reader &in, Mesh::Part &out) {
    out.material = in.textTo("\r\n");
    const size_t points = in.word();
    if (!in.has(points, 12))
        return false;
    out.points.resize(points);
    for (Vector &v : out.points)
        v = readVector(in);
    const size_t colors = in.word();
    if ((colors != 0 && colors != points) || !in.has(colors, 4))
        return false;
    out.colors.resize(colors);
    for (auto &color : out.colors)
        for (uint8_t &c : color)
            c = in.byte();
    const size_t normals = in.word();
    if ((normals != 0 && normals != points) || !in.has(normals, 12))
        return false;
    out.normals.resize(normals);
    for (Vector &v : out.normals)
        v = readVector(in);
    const size_t sets = in.word();
    if (points != 0 && !in.has(sets, points * 8))
        return false;
    out.textures.resize(points != 0 ? sets : 0);
    for (auto &set : out.textures) {
        set.resize(points);
        for (auto &at : set) {
            at.u = in.number();
            at.v = in.number();
        }
    }
    const size_t triangles = in.word();
    if (!in.has(triangles, 6))
        return false;
    out.triangles.resize(triangles);
    for (auto &triangle : out.triangles)
        for (uint16_t &corner : triangle) {
            corner = in.word();
            if (corner >= points)
                return false;
        }
    return in.ok();
}

template<typename Reader>
bool readParts(Reader &in, Mesh &out) {
    for (size_t left = in.word(); left > 0; --left)
        if (!readPart(in, out.parts.emplace_back()))
            return false;
    return in.finished();
}

} // namespace

Error readMesh(std::span<const uint8_t> data, Mesh &out) {
    out = {};
    DataReader in(data);
    const std::string mark = in.textTo("\r\n");
    const std::string version = in.textTo("\r\n");
    if (mark != "MESH" || (version != "2.0" && version != "1.2"))
        return Error::fail("isn't a MESH 1.2 or 2.0 file");
    bool good = false;
    if (version == "2.0") {
        good = readParts(in, out);
    } else {
        const size_t start = mark.size() + version.size() + 4;
        TextReader text(std::string(data.begin() + std::ptrdiff_t(start), data.end()));
        good = readParts(text, out);
    }
    if (good)
        return Error::success();
    out = {};
    return Error::fail("the mesh is damaged");
}

} // namespace reluva::starfighter
