// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/model.h"

#include "common/fs.h"

#include <algorithm>

namespace reluva::jedi {

namespace {

// The game takes no larger model (0x58311, 0x583bc).
constexpr int kMostVertices = 500;
constexpr int kMostPolygons = 400;

bool toShading(const std::string &name, Shading &out) {
    static const std::pair<const char *, Shading> kNames[] = {
        {"flat", Shading::kFlat},       {"vertex", Shading::kVertices},        {"texture", Shading::kTexture},
        {"gouraud", Shading::kGouraud}, {"gourtex", Shading::kGouraudTexture}, {"plane", Shading::kPlane},
    };
    const std::string wanted = fs::toLower(name);
    for (const auto &[known, shading] : kNames)
        if (wanted == known) {
            out = shading;
            return true;
        }
    return false;
}

/** Reads a model's lines as the game does (0x580c8): a list goes on until a line that isn't of it. */
class ModelReader {
public:
    ModelReader(const std::vector<uint8_t> &data, Model &out) : _lines(data, Comments::kHash), _out(out) {}

    Error read() {
        float version = 0;
        if (!next().is("3DO").number(version).ok() || version < 1.2f)
            return _lines.fail("not 3DO 1.2 or later");
        if (!next().is("3DONAME").word(_out.name).ok())
            return _lines.fail("no 3DONAME");
        int parts = 0;
        int vertices = 0;
        int polygons = 0;
        int textures = 0;
        std::string palette;
        if (!next().is("OBJECTS").number(parts).ok())
            return _lines.fail("no OBJECTS");
        if (!next().is("VERTICES").number(vertices).ok() || vertices > kMostVertices)
            return _lines.fail("no VERTICES, or too many");
        if (!next().is("POLYGONS").number(polygons).ok() || polygons > kMostPolygons)
            return _lines.fail("no POLYGONS, or too many");
        if (!next().is("PALETTE").word(palette).ok())
            return _lines.fail("no PALETTE");
        if (!next().is("TEXTURES").number(textures).ok())
            return _lines.fail("no TEXTURES");
        std::string name;
        while (next().is("TEXTURE:").word(name).ok())
            _out.textures.push_back(fs::toLower(name) == "<notexture>" ? "" : name);
        // The count is only the most there may be: _8X32.3DO gives two more
        // than it has, which the game leaves empty (0x59092).
        for (int i = 0; i < parts && !_lines.text().empty(); ++i) {
            Model::Part part;
            if (Error err = readPart(part))
                return err;
            _out.parts.push_back(std::move(part));
        }
        return Error::success();
    }

private:
    LineScan line() const { return LineScan(_lines.text()); }
    LineScan next() {
        _lines.next();
        return line();
    }

    Error readPart(Model::Part &part) {
        if (!line().is("OBJECT").word(part.name).ok())
            return _lines.fail("no OBJECT");
        int number = 0;
        if (!next().is("TEXTURE").number(part.texture).ok())
            return _lines.fail("no TEXTURE");
        if (part.texture < -1 || part.texture >= int(_out.textures.size()))
            return _lines.fail("a texture that isn't there");
        if (!next().is("VERTICES").number(number).ok())
            return _lines.fail("no VERTICES");
        Model::Vertex v;
        while (next().number(number).is(":").fixed(v.x).fixed(v.y).fixed(v.z).ok())
            part.vertices.push_back(v);

        int corners = 3;
        if (!line().is("TRIANGLES").number(number).ok()) {
            corners = 4;
            if (!line().is("QUADS").number(number).ok())
                return _lines.fail("no TRIANGLES or QUADS");
        }
        Model::Polygon polygon;
        while (corneredLine(corners, polygon.vertices, &polygon.color)) {
            std::string shading;
            polygon.corners = corners;
            if (!lastWord(shading) || !toShading(shading, polygon.shading))
                return _lines.fail("not a shading");
            if (!allThere(polygon, polygon.vertices, part.vertices.size()))
                return _lines.fail("a vertex that isn't there");
            part.polygons.push_back(polygon);
        }
        if (line().is("TEXTURE").is("VERTICES").ok())
            return readTexturePoints(part, corners);
        if (part.texture != -1 && !_out.textures[size_t(part.texture)].empty())
            return _lines.fail("no TEXTURE VERTICES");
        return Error::success();
    }

    // The points on the texture, then each polygon's corners among them.
    Error readTexturePoints(Model::Part &part, int corners) {
        int number = 0;
        float u = 0;
        float v = 0;
        while (next().number(number).is(":").number(u).number(v).ok())
            part.texturePoints.push_back({toPoint(u), toPoint(v)});
        if (!line().is("TEXTURE").is(corners == 3 ? "TRIANGLES" : "QUADS").number(number).ok())
            return _lines.fail(corners == 3 ? "no TEXTURE TRIANGLES" : "no TEXTURE QUADS");
        std::array<int, 4> points{};
        for (size_t i = 0; corneredLine(corners, points, nullptr); ++i) {
            if (i >= part.polygons.size())
                return _lines.fail("no polygon for these");
            Model::Polygon &polygon = part.polygons[i];
            polygon.texturePoints = points;
            polygon.textured = true;
            if (!allThere(polygon, points, part.texturePoints.size()))
                return _lines.fail("a texture point that isn't there");
        }
        return Error::success();
    }

    // The next line as "number: a b c [d] [colour]", where it is one.
    bool corneredLine(int corners, std::array<int, 4> &out, int *color) {
        int number = 0;
        LineScan scan = next().number(number).is(":");
        for (int i = 0; i < corners; ++i)
            scan.number(out[size_t(i)]);
        if (color)
            scan.number(*color);
        return scan.ok();
    }

    bool lastWord(std::string &out) const {
        const std::vector<std::string> parts = words(_lines.text());
        // A comment may follow it.
        const auto comment = std::find_if(parts.begin(), parts.end(), [](const auto &w) { return w.front() == '#'; });
        if (comment == parts.begin())
            return false;
        out = *(comment - 1);
        return true;
    }

    static bool allThere(const Model::Polygon &polygon, const std::array<int, 4> &indices, size_t count) {
        return std::all_of(indices.begin(), indices.begin() + polygon.corners,
                           [&](int i) { return i >= 0 && size_t(i) < count; });
    }

    // Kept on the texture: a place at or past its far edge is just short of
    // it (0x58c73).
    static Fixed toPoint(float value) {
        constexpr float kJustShort = 0x1.fffffcp-1f;
        return Fixed(double(value >= 1.0f ? kJustShort : std::max(value, 0.0f)) * 65536.0);
    }

    TextLines _lines;
    Model &_out;
};

} // namespace

Error parseModel(const std::vector<uint8_t> &data, Model &out) {
    out = {};
    return ModelReader(data, out).read();
}

Error parseVue(const std::vector<uint8_t> &data, Vue &out) {
    out = {};
    TextLines lines(data, Comments::kNone);
    while (lines.next()) {
        Vue::Transform t;
        LineScan scan(lines.text());
        scan.is("transform").word(t.name);
        for (Fixed &n : t.turn)
            scan.fixed(n);
        for (Fixed &n : t.place)
            scan.fixed(n);
        if (scan.ok())
            out.transforms.push_back(std::move(t));
        Vue::Camera c{};
        LineScan camera(lines.text());
        camera.is("camera");
        for (float &n : c)
            camera.number(n);
        if (camera.ok())
            out.cameras.push_back(c);
    }
    if (out.transforms.empty() && out.cameras.empty())
        return Error::fail("nothing in it moves");
    return Error::success();
}

} // namespace reluva::jedi
