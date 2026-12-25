// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/log.h"
#include "common/text.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/world/scene.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <utility>

namespace reluva::jedi {

namespace {

// The logic of the object the player is (0x1582e).
constexpr const char *kPlayerLogic = "PLAYER";

// How many of a sprite's pixels go to a distance of 1, as the game divides by it.
constexpr Fixed kSpritePixels = 10 * kOne;

/** A file read and taken apart, or the game's own for one that can't be. */
template<typename T, typename Parse>
Error readOr(const GameFiles &files, const std::string &name, const char *instead, Parse parse, T &out) {
    for (const std::string &file : {name, std::string(instead)}) {
        std::vector<uint8_t> data;
        Error err = files.read(file, data);
        if (!err)
            err = parse(data, out);
        if (!err)
            return err;
        log::warning("%s: %s", file.c_str(), err.message.c_str());
        out = T();
    }
    return Error::fail(name + " can't be read, nor can " + instead);
}

Error readTextures(const GameFiles &files, const std::vector<std::string> &names, std::vector<Bitmap> &out) {
    for (const std::string &name : names) {
        Bitmap bitmap;
        if (!name.empty())
            if (Error err = readOr(files, name, "DEFAULT.BM", parseBitmap, bitmap))
                return err;
        out.push_back(std::move(bitmap));
    }
    return Error::success();
}

Covering onWall(const Level::Surface &surface) {
    return {surface.texture, Fixed(uint32_t(surface.x) * 8), Fixed(uint32_t(surface.y) * 8)};
}

// 0x137d0
void takeShape(const Level &level, Scene &out) {
    for (const Level::Sector &from : level.sectors) {
        SceneSector sector;
        sector.light = std::clamp(from.light, 0, Colormap::kLevels - 1);
        sector.floorHeight = from.floorHeight;
        sector.ceilingHeight = from.ceilingHeight;
        sector.flags = from.flags[0];
        sector.floor = {from.floor.texture, from.floor.x, from.floor.y};
        sector.ceiling = {from.ceiling.texture, from.ceiling.x, from.ceiling.y};
        sector.vertices = from.vertices;
        for (const Level::Wall &w : from.walls) {
            SceneWall wall;
            wall.left = w.left;
            wall.right = w.right;
            wall.next = w.adjoin;
            wall.mirror = w.mirror;
            wall.middle = onWall(w.middle);
            wall.top = onWall(w.top);
            wall.bottom = onWall(w.bottom);
            wall.sign = onWall(w.sign);
            wall.flags = w.flags[0];
            wall.light = int16_t(w.light); // some have 65535 for -1
            const Level::Vertex &a = from.vertices[size_t(w.left)];
            const Level::Vertex &b = from.vertices[size_t(w.right)];
            // Halved first, so that a long wall's square fits (0x579bc).
            const Fixed dx = subtract(b.x, a.x) / 2;
            const Fixed dz = subtract(b.z, a.z) / 2;
            wall.length = squareRoot(add(multiply(dx, dx), multiply(dz, dz))) * 2 * 8;
            sector.walls.push_back(wall);
        }
        out.sectors.push_back(std::move(sector));
    }
    // Only now, as walls go by the sectors on both sides.
    for (size_t i = 0; i < level.sectors.size(); ++i)
        out.setHeights(int(i), level.sectors[i].floorHeight, level.sectors[i].ceilingHeight);
}

bool isPlayer(const LevelObjects::Object &object) {
    return std::ranges::any_of(object.settings, [](const Setting &setting) {
        const bool isLogic =
            text::equalsIgnoreCase(setting.name, "LOGIC:") || text::equalsIgnoreCase(setting.name, "TYPE:");
        return isLogic && !setting.values.empty() && text::equalsIgnoreCase(setting.values.front(), kPlayerLogic);
    });
}

bool isThere(int object, int agent) {
    return object >= 0 ? agent >= object : agent <= -object;
}

std::optional<SceneObject::Kind> kindOf(const std::string &kind) {
    if (kind == "SPRITE")
        return SceneObject::Kind::kSprite;
    if (kind == "FRAME")
        return SceneObject::Kind::kFrame;
    if (kind == "3D")
        return SceneObject::Kind::kModel;
    if (kind == "SPIRIT")
        return SceneObject::Kind::kUnseen;
    return std::nullopt; // SOUND and SAFE only mark a place
}

// How many there are of what an object of this kind may be.
size_t choicesOf(SceneObject::Kind kind, const Scene &scene) {
    switch (kind) {
    case SceneObject::Kind::kSprite:
        return scene.sprites.size();
    case SceneObject::Kind::kFrame:
        return scene.frames.size();
    case SceneObject::Kind::kModel:
        return scene.models.size();
    case SceneObject::Kind::kUnseen:
        break;
    }
    return std::numeric_limits<size_t>::max();
}

// 0x14aaf
Error placeObjects(const LevelObjects &from, int difficulty, Scene &out) {
    for (const LevelObjects::Object &o : from.objects) {
        const std::optional<SceneObject::Kind> kind = kindOf(o.kind);
        if (kind && size_t(std::max(o.data, 0)) >= choicesOf(*kind, out))
            return Error::fail("a " + o.kind + " is number " + std::to_string(o.data) +
                               " of its list, which is shorter");
        SceneObject object;
        object.place = {o.x, o.y, o.z};
        const int sector = kind && isThere(o.difficulty, difficulty) ? out.sectorAt(object.place) : -1;
        if (sector < 0)
            continue;
        object.kind = *kind;
        object.data = std::max(o.data, 0);
        object.yaw = o.yaw;
        object.turn = rotation(o.pitch, o.yaw, o.roll);
        if (isPlayer(o))
            out.start = {object.place, o.yaw, sector};
        out.objects.push_back(object);
        out.moveObject(int(out.objects.size()) - 1, sector);
    }
    return Error::success();
}

Error readObjects(const GameFiles &files, const LevelObjects &objects, Scene &out) {
    for (const std::string &name : objects.models) {
        Model model;
        std::vector<Bitmap> textures;
        if (Error err = readOr(files, name, "DEFAULT.3DO", parseModel, model))
            return err;
        if (Error err = readTextures(files, model.textures, textures))
            return err;
        out.models.push_back(toSceneModel(model, std::move(textures)));
        // 0x58160
        out.models.back().isGround = name.find('_') != std::string::npos;
    }
    for (const std::string &name : objects.sprites) {
        Sprite sprite;
        if (Error err = readOr(files, name, "DEFAULT.WAX", parseSprite, sprite))
            return err;
        out.sprites.push_back(toSceneSprite(sprite));
    }
    for (const std::string &name : objects.frames) {
        StillSprite sprite;
        if (Error err = readOr(files, name, "DEFAULT.FME", parseStillSprite, sprite))
            return err;
        out.frames.push_back(toSceneSprite(sprite));
    }
    return Error::success();
}

SceneFrame toSceneFrame(const SpriteFrame &from, const Picture &cell) {
    SceneFrame frame;
    frame.x = divide(-fromWhole(from.x), kSpritePixels);
    frame.y = divide(fromWhole(cell.h) + fromWhole(from.y), kSpritePixels);
    frame.w = divide(fromWhole(cell.w), kSpritePixels);
    frame.h = divide(fromWhole(cell.h), kSpritePixels);
    frame.flipped = from.flipped;
    frame.cell = from.cell;
    return frame;
}

// The normals are places, not directions, so that they turn as the vertices do.
Vector3 normalAt(const Vector3 &corner, const Vector3 &one, const Vector3 &other) {
    const Vector3 a = one - corner;
    const Vector3 b = other - corner;
    const Vector3 across{subtract(multiply(a.z, b.y), multiply(a.y, b.z)),
                         subtract(multiply(a.x, b.z), multiply(a.z, b.x)),
                         subtract(multiply(a.y, b.x), multiply(a.x, b.y))};
    return corner + normalized(across);
}

// The way out of each vertex is the mean of its polygons' (0x59870).
std::vector<Vector3> vertexNormals(const SceneModel &model) {
    std::vector<Vector3> normals;
    for (size_t i = 0; i < model.vertices.size(); ++i) {
        const Vector3 &vertex = model.vertices[i];
        Vector3 sum;
        int count = 0;
        for (const SceneModel::Polygon &polygon : model.polygons) {
            const auto last = polygon.vertices.begin() + polygon.corners;
            if (std::find(polygon.vertices.begin(), last, int(i)) == last)
                continue;
            sum = sum + (polygon.normal - model.vertices[size_t(polygon.vertices[1])]);
            ++count;
        }
        const Fixed n = fromWhole(count);
        normals.push_back(vertex + normalized({divide(sum.x, n), divide(sum.y, n), divide(sum.z, n)}));
    }
    return normals;
}

} // namespace

// 0x4bb90
SceneSprite toSceneSprite(const Sprite &sprite) {
    SceneSprite out;
    out.cells = sprite.cells;
    for (const SpriteFrame &frame : sprite.frames)
        out.frames.push_back(toSceneFrame(frame, sprite.cells[size_t(frame.cell)]));
    std::vector<bool> scaled(sprite.frames.size());
    for (const Sprite::Action &from : sprite.actions) {
        SceneSprite::Action action;
        action.rate = from.rate;
        for (size_t view = 0; view < from.views.size(); ++view) {
            const std::vector<int> &frames = sprite.sequences[size_t(from.views[view])];
            action.views[view] = frames;
            for (const int i : frames) {
                // A frame that actions share is the size of the first of them.
                if (scaled[size_t(i)])
                    continue;
                scaled[size_t(i)] = true;
                const SpriteFrame &frame = sprite.frames[size_t(i)];
                const Picture &cell = sprite.cells[size_t(frame.cell)];
                const Sprite::Action &first = sprite.actions.front();
                SceneFrame &placed = out.frames[size_t(i)];
                placed.x = divide(-fromWhole(toWhole(multiply(from.width, fromWhole(frame.x)))), kSpritePixels);
                placed.y = divide(add(multiply(fromWhole(cell.h), from.height),
                                      fromWhole(toWhole(multiply(from.height, fromWhole(frame.y))))),
                                  kSpritePixels);
                // Its own size goes by the first action whichever it's in.
                placed.w = divide(fromWhole(cell.w), divide(kSpritePixels, first.width));
                placed.h = divide(fromWhole(cell.h), divide(kSpritePixels, first.height));
            }
        }
        out.actions.push_back(std::move(action));
    }
    return out;
}

// 0x4bf14
SceneSprite toSceneSprite(const StillSprite &sprite) {
    SceneSprite out;
    out.cells = {sprite.cell};
    out.frames = {toSceneFrame(sprite.frame, sprite.cell)};
    out.actions.resize(1);
    out.actions.front().views.fill({0});
    return out;
}

// 0x580c8
SceneModel toSceneModel(const Model &model, std::vector<Bitmap> textures) {
    SceneModel out;
    out.textures = std::move(textures);
    bool lit = false;
    for (const Model::Part &part : model.parts) {
        const int first = int(out.vertices.size());
        for (const Model::Vertex &v : part.vertices)
            out.vertices.push_back({v.x, v.y, v.z});
        const Bitmap *texture = part.texture >= 0 ? &out.textures[size_t(part.texture)] : nullptr;
        for (const Model::Polygon &from : part.polygons) {
            SceneModel::Polygon polygon;
            polygon.corners = from.corners;
            polygon.color = from.color;
            polygon.shading = from.shading;
            polygon.texture = part.texture;
            for (size_t i = 0; i < size_t(from.corners); ++i) {
                polygon.vertices[i] = first + from.vertices[i];
                if (!from.textured || texture == nullptr || texture->parts.empty())
                    continue;
                const Model::TexturePoint &at = part.texturePoints[size_t(from.texturePoints[i])];
                const Picture &picture = texture->parts.front().picture;
                polygon.u[i] = multiply(at.u, fromWhole(picture.w));
                polygon.v[i] = multiply(at.v, fromWhole(picture.h));
            }
            const auto corner = [&](size_t i) { return out.vertices[size_t(polygon.vertices[i])]; };
            polygon.normal = normalAt(corner(1), corner(2), corner(0));
            if (from.shading == Shading::kVertices)
                out.dots = true;
            lit = lit || from.shading == Shading::kGouraud || from.shading == Shading::kGouraudTexture;
            out.polygons.push_back(polygon);
        }
    }
    if (lit)
        out.normals = vertexNormals(out);
    for (const Vector3 &vertex : out.vertices)
        out.radius = std::max(out.radius, squareRoot(dot(vertex, vertex)));
    return out;
}

Error loadScene(const GameFiles &files, const std::string &level, int difficulty, Scene &out) {
    out = Scene();
    const auto read = [&files](const std::string &name, auto parse, auto &to) {
        std::vector<uint8_t> data;
        Error err = files.read(name, data);
        if (!err)
            err = parse(data, to);
        return err ? Error::fail(name + ": " + err.message) : err;
    };
    Level shape;
    LevelObjects objects;
    if (Error err = read(level + ".LEV", parseLevel, shape))
        return err;
    if (Error err = read(level + ".O", parseObjects, objects))
        return err;
    if (Error err = readOr(files, shape.palette, "DEFAULT.PAL", parsePalette, out.palette))
        return err;
    if (Error err = readOr(files, level + ".CMP", "DEFAULT.CMP", parseColormap, out.colormap))
        return err;
    if (Error err = readTextures(files, shape.textures, out.textures))
        return err;
    if (Error err = readObjects(files, objects, out))
        return err;
    out.parallaxX = shape.parallaxX;
    out.parallaxY = shape.parallaxY;
    takeShape(shape, out);
    const Error err = placeObjects(objects, difficulty, out);
    return err ? Error::fail(level + ".O: " + err.message) : err;
}

} // namespace reluva::jedi
