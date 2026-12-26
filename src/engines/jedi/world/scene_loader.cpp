// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/log.h"
#include "common/text.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/world/collision.h"
#include "engines/jedi/world/scene.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <utility>

namespace reluva::jedi {

namespace {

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

// Both sides of an opening let through the same, whichever says so (0x1482e).
void sharePassages(Scene &scene) {
    for (SceneSector &sector : scene.sectors) {
        for (SceneWall &wall : sector.walls) {
            if (wall.next < 0)
                continue;
            int &behind = scene.sectors[size_t(wall.next)].walls[size_t(wall.mirror)].flags[2];
            wall.flags[2] |= behind & Passage::kShared;
            behind |= wall.flags[2] & Passage::kShared;
        }
    }
}

// 0x137d0
void takeShape(const Level &level, Scene &out) {
    for (const Level::Sector &from : level.sectors) {
        SceneSector sector;
        sector.name = from.name;
        sector.light = fromWhole(from.light);
        sector.floorHeight = from.floorHeight;
        sector.ceilingHeight = from.ceilingHeight;
        sector.secondHeight = from.secondHeight;
        sector.flags = from.flags;
        sector.layer = from.layer;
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
            wall.flags = w.flags;
            wall.light = fromWhole(int16_t(w.light)); // some have 65535 for -1
            wall.home = from.vertices[size_t(w.left)];
            Scene::measureSpan(wall, sector, false);
            wall.length = wall.span * 8;
            sector.walls.push_back(wall);
        }
        out.sectors.push_back(std::move(sector));
    }
    sharePassages(out);
    // Only now, as walls go by the sectors on both sides.
    for (size_t i = 0; i < level.sectors.size(); ++i)
        out.setHeights(int(i), level.sectors[i].floorHeight, level.sectors[i].ceilingHeight);
}

/** What an object is by its logic. */
struct Logic {
    const char *name;
    uint32_t type;
};

constexpr uint32_t kFighter = SceneObject::kEnemy | SceneObject::kSmart;
constexpr Fixed kItemHeight = kOne / 4;
constexpr Fixed kMineHeight = 0x11999; // 1.1

// As the game's memory has them once a mission has started; most bits that
// say more of a kind of enemy are left out.
constexpr Logic kLogics[] = {
    {"PLAYER", SceneObject::kPlayer},
    {"SCENERY", SceneObject::kScenery},
    {"KEY", SceneObject::kGoesByPath},
    {"BARREL", kFighter},
    {"LAND_MINE", SceneObject::kMine},
    {"GENERATOR", SceneObject::kGenerator},
    {"MOUSEBOT", kFighter},
    {"TURRET", SceneObject::kEnemy},
    {"WELDER", SceneObject::kEnemy},
    {"REMOTE", SceneObject::kEnemy | SceneObject::kFlier},
    {"SEWER1", SceneObject::kEnemy},
    {"BOBA_FETT", kFighter},
    {"BOSSK", kFighter},
    {"COMMANDO", kFighter},
    {"D_TROOP1", kFighter},
    {"D_TROOP2", kFighter},
    {"D_TROOP3", kFighter},
    {"G_GUARD", kFighter},
    {"INT_DROID", kFighter},
    {"I_OFFICER", kFighter},
    {"I_OFFICER1", kFighter},
    {"I_OFFICER2", kFighter},
    {"I_OFFICER3", kFighter},
    {"I_OFFICER4", kFighter},
    {"I_OFFICER5", kFighter},
    {"I_OFFICERR", kFighter},
    {"I_OFFICERY", kFighter},
    {"I_OFFICERB", kFighter},
    {"KELL", kFighter},
    {"PROBE_DROID", kFighter},
    {"REE_YEES", kFighter},
    {"REE_YEES2", kFighter},
    {"STORM1", kFighter},
    {"TROOP", kFighter},
};

// Items, and whether machines can't crush them.
struct ItemLogic {
    const char *name;
    bool lasts = false;
};
constexpr ItemLogic kItems[] = {
    {"AUTOGUN"},     {"BATTERY"},        {"BLUE"},       {"CANNON"},      {"CLEATS"},
    {"CONCUSSION"},  {"DATATAPE", true}, {"DETONATOR"},  {"DETONATORS"},  {"DT_WEAPON", true},
    {"ENERGY"},      {"FUSION"},         {"GOGGLES"},    {"INVINCIBLE"},  {"LIFE"},
    {"MASK"},        {"MEDKIT"},         {"MINE"},       {"MINES"},       {"MISSILE"},
    {"MISSILES"},    {"MORTAR"},         {"NAVA", true}, {"PHRIK", true}, {"PILE"},
    {"PLANS", true}, {"PLASMA"},         {"POWER"},      {"RED"},         {"REVIVE"},
    {"RIFLE"},       {"SHELL"},          {"SHELLS"},     {"SHIELD"},      {"SUPERCHARGE"},
    {"YELLOW"},
};

// What an object with UPDATE does, in its FLAGS.
struct Spin {
    const char *name;
    int flag;
};
constexpr Spin kSpins[] = {{"D_PITCH:", 8}, {"D_YAW:", 0x10}, {"D_ROLL:", 0x20}};

/** Gives an object what its settings say. */
void takeSettings(const std::vector<Setting> &settings, SceneObject &out) {
    std::optional<Fixed> radius;
    std::optional<Fixed> height;
    std::array<int, std::size(kSpins)> spin{};
    int flags = -1;
    for (const Setting &setting : settings) {
        if (setting.values.empty())
            continue;
        std::string word = setting.values.front();
        // 0x8ac28
        for (size_t i = 0; i < std::size(kSpins); ++i)
            if (text::equalsIgnoreCase(setting.name, kSpins[i].name)) {
                Fixed degrees = 0;
                LineScan(word).fixed(degrees);
                spin[i] = int16_t(int64_t(degrees) * kFullTurn / 360 >> 16);
            }
        const auto isIt = [&word](const auto &logic) { return text::equalsIgnoreCase(logic.name, word); };
        if (text::equalsIgnoreCase(setting.name, "RADIUS:")) {
            LineScan(word).fixed(radius.emplace(0));
        } else if (text::equalsIgnoreCase(setting.name, "HEIGHT:")) {
            LineScan(word).fixed(height.emplace(0));
        } else if (text::equalsIgnoreCase(setting.name, "FLAGS:")) {
            LineScan(word).number(flags);
        } else if (text::equalsIgnoreCase(setting.name, "BOSS:")) {
            out.isBoss = true;
        } else if (text::equalsIgnoreCase(setting.name, "LOGIC:") || text::equalsIgnoreCase(setting.name, "TYPE:")) {
            if (text::equalsIgnoreCase(word, "ITEM") && setting.values.size() > 1)
                word = setting.values[1];
            if (text::equalsIgnoreCase(word, "UPDATE"))
                out.carried = false;
            if (text::equalsIgnoreCase(word, "ANIM"))
                out.isAnimated = true;
            if (const auto logic = std::ranges::find_if(kLogics, isIt); logic != std::end(kLogics)) {
                out.type |= logic->type;
                out.logic = logic->name;
                if (logic->type == SceneObject::kMine || logic->type == SceneObject::kGenerator) {
                    out.radius = 0;
                    out.height = logic->type == SceneObject::kMine ? kMineHeight : 0;
                }
            } else if (const auto item = std::ranges::find_if(kItems, isIt); item != std::end(kItems)) {
                out.type |= SceneObject::kItem;
                out.lasts = item->lasts;
                out.item = text::toUpper(word);
                height = kItemHeight;
            }
        }
    }
    constexpr int kFalls = 2;
    out.falls = !out.carried && (flags & kFalls);
    for (size_t i = 0; i < std::size(kSpins); ++i)
        if (!out.carried && (flags & kSpins[i].flag))
            out.spin[i] = spin[i];
    out.radius = radius.value_or(out.radius);
    out.height = height.value_or(out.height);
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

/** Both turns, the second one the other way about, rounded in the game's own order (0x89970). */
Matrix3 turnBack(const Matrix3 &a, const Matrix3 &b) {
    const auto row = [&b](const Vector3 &v) { return Vector3{dot(v, b.x), dot(v, b.y), dot(v, b.z)}; };
    return {row(a.x), row(a.y), row(a.z)};
}

/** Adds a file's steps for the object of a name, or for all (0x3051a). */
void addSteps(const Vue &vue, const std::string &name, ScenePath &out) {
    // The file's heights grow upwards: a quarter of a turn, as near as the
    // game's own angle for it comes.
    constexpr Matrix3 kUpright{{kOne, 0, 0}, {0, 1, 1 - kOne}, {0, kOne - 1, 1}};
    out.steps.push_back({.isStart = true});
    for (const Vue::Transform &t : vue.transforms) {
        if (name != "*" && !text::equalsIgnoreCase(t.name, name))
            continue;
        const std::array<Fixed, 9> &m = t.turn;
        const Matrix3 turn{{m[0], m[3], m[6]}, {m[1], m[4], m[7]}, {m[2], m[5], m[8]}};
        out.steps.push_back(
            {.turn = turnBack(turnBack(kUpright, turn), kUpright), .place = {t.place[0], -t.place[2], t.place[1]}});
    }
}

/** Reads what a generator's object says of those that come from it. */
SceneSource sourceOf(const std::vector<Setting> &settings, const SceneObject &object) {
    SceneSource out;
    out.kind = object.kind;
    out.data = object.data;
    for (const Setting &setting : settings) {
        const auto is = [&setting](const char *name) { return text::equalsIgnoreCase(setting.name, name); };
        int number = 0;
        if (!setting.values.empty())
            LineScan(setting.values.front()).number(number);
        if (is("LOGIC:") && setting.values.size() > 1) {
            const auto isIt = [&](const Logic &logic) { return text::equalsIgnoreCase(logic.name, setting.values[1]); };
            if (const auto logic = std::ranges::find_if(kLogics, isIt); logic != std::end(kLogics)) {
                out.logic = logic->name;
                out.type = logic->type;
            }
        } else if (is("MASTER:")) {
            out.isOn = false;
        } else if (is("DELAY:")) {
            out.delay = number;
        } else if (is("INTERVAL:")) {
            out.interval = number;
        } else if (is("MAX_ALIVE:")) {
            out.mostAlive = number;
        } else if (is("MIN_DIST:")) {
            out.nearest = fromWhole(number);
        } else if (is("MAX_DIST:")) {
            out.farthest = fromWhole(number);
        } else if (is("NUM_TERMINATE:")) {
            out.count = number;
        } else if (is("WANDER_TIME:")) {
            out.wanders = number;
        }
    }
    return out;
}

/** Reads the paths an object's settings name (0x2fe03). */
void takePath(const GameFiles &files, const std::vector<Setting> &settings, ScenePath &out) {
    for (const Setting &setting : settings) {
        const auto is = [&setting](const char *name) { return text::equalsIgnoreCase(setting.name, name); };
        if (is("PAUSE:")) {
            out.waits = true;
            continue;
        }
        if (setting.values.empty())
            continue;
        const std::string &word = setting.values.front();
        if (is("FRAME_RATE:")) {
            float rate = 0;
            constexpr double kTicks = 145.65; // to a second, here
            if (LineScan(word).number(rate).ok() && rate > 0)
                out.period = std::max(int(kTicks / rate), 1);
        } else if (is("VUE:") || is("VUE_APPEND:")) {
            Vue vue;
            std::vector<uint8_t> data;
            Error err = files.read(word, data);
            if (!err)
                err = parseVue(data, vue);
            if (err) {
                log::warning("%s: %s", word.c_str(), err.message.c_str());
                continue;
            }
            if (is("VUE:"))
                out.steps.clear();
            addSteps(vue, setting.values.size() > 1 ? setting.values[1] : "*", out);
        }
    }
}

// 0x14aaf
Error placeObjects(const GameFiles &files, const LevelObjects &from, int difficulty, Scene &out) {
    for (const LevelObjects::Object &o : from.objects) {
        const std::optional<SceneObject::Kind> kind = kindOf(o.kind);
        if (kind && size_t(std::max(o.data, 0)) >= choicesOf(*kind, out))
            return Error::fail("a " + o.kind + " is number " + std::to_string(o.data) +
                               " of its list, which is shorter");
        SceneObject object;
        object.place = {o.x, o.y, o.z};
        const bool isPlace = o.kind == "SAFE";
        const bool isSound = o.kind == "SOUND";
        const bool isKnown = kind || isPlace || isSound;
        const int sector = isKnown && isThere(o.difficulty, difficulty) ? out.sectorAt(object.place) : -1;
        if (sector < 0)
            continue;
        if (isSound) {
            if (out.firstSound < 0)
                out.firstSound = int(out.objects.size());
            continue;
        }
        if (isPlace) {
            out.safePlaces.push_back({object.place, o.yaw, sector});
            continue;
        }
        object.kind = *kind;
        object.data = std::max(o.data, 0);
        object.yaw = o.yaw;
        object.pitch = o.pitch;
        object.roll = o.roll;
        object.turn = rotation(o.pitch, o.yaw, o.roll);
        if (*kind == SceneObject::Kind::kSprite || *kind == SceneObject::Kind::kFrame) {
            const bool isSprite = *kind == SceneObject::Kind::kSprite;
            const SceneSprite &sprite = (isSprite ? out.sprites : out.frames)[size_t(object.data)];
            object.radius = sprite.radius;
            object.height = sprite.height;
        }
        takeSettings(o.settings, object);
        if (object.type & SceneObject::kPlayer)
            out.safePlaces.push_back(out.start = {object.place, o.yaw, sector, int(out.objects.size())});
        if (object.type & SceneObject::kGenerator) {
            out.sources[int(out.objects.size())] = sourceOf(o.settings, object);
            object.kind = SceneObject::Kind::kUnseen;
        }
        out.objects.push_back(object);
        out.moveObject(int(out.objects.size()) - 1, sector);
        if (object.type & SceneObject::kGoesByPath) {
            ScenePath path{.object = int(out.objects.size()) - 1};
            takePath(files, o.settings, path);
            if (std::ranges::any_of(path.steps, [](const ScenePath::Step &step) { return !step.isStart; }))
                out.paths.push_back(std::move(path));
        }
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

// What the program itself brings into a mission: shots (0x48584), blasts
// (0x4b7b0), items (0x30e8a) and a mousebot's remains (0x3a6e4).
void loadLooks(const GameFiles &files, Scene &scene) {
    constexpr const char *kModels[] = {"WRBOLT.3DO", "WGBOLT.3DO"};
    constexpr const char *kStills[] = {
        "WDET.FME",     "BULLET.FME",   "WMINE.FME",   "WLMINE.FME",  "IDATA.FME",    "IST-GUNI.FME", "IAUTOGUN.FME",
        "IMORTAR.FME",  "IFUSION.FME",  "ICONCUS.FME", "ICANNON.FME", "IENERGY.FME",  "IPOWER.FME",   "IPLAZMA.FME",
        "IDET.FME",     "IDETS.FME",    "ISHELL.FME",  "ISHELLS.FME", "IMINE.FME",    "IMINES.FME",   "IMSL.FME",
        "IMSLS.FME",    "IKEYR.FME",    "IKEYY.FME",   "IKEYB.FME",   "IGOGGLES.FME", "ICLEATS.FME",  "IMASK.FME",
        "IBATTERY.FME", "DET_CODE.FME", "ICHARGE.FME", "IMEDKIT.FME", "IPILE.FME",    "DEDMOUSE.FME"};
    constexpr const char *kMoving[] = {
        "WEMISS.WAX",  "WSHELL.WAX",  "WPLASMA.WAX", "WMSL.WAX",    "WDT3MSL.WAX", "WIDBALL.WAX", "BOBABALL.WAX",
        "EXPTINY.WAX", "DETEXP.WAX",  "EMISEXP.WAX", "MORTEXP.WAX", "CONCEXP.WAX", "MISSEXP.WAX", "PLASEXP.WAX",
        "BULLEXP.WAX", "MINEEXP.WAX", "SPLASH.WAX",  "GENEXP.WAX",  "IDPLANS.WAX", "IPHRIK.WAX",  "INAVA.WAX",
        "IDTGUN.WAX",  "IARMOR.WAX",  "IINVINC.WAX", "IREVIVE.WAX", "ILIFE.WAX",   "SPARK.WAX"};
    int missing = 0;
    const auto read = [&](const char *name, auto parse, auto &out) {
        std::vector<uint8_t> data;
        Error err = files.read(name, data);
        if (!err)
            err = parse(data, out);
        missing += err ? 1 : 0;
        return !err;
    };
    for (const char *name : kModels) {
        Model model;
        std::vector<Bitmap> textures;
        if (!read(name, parseModel, model) || readTextures(files, model.textures, textures))
            continue;
        scene.looks[name] = {SceneObject::Kind::kModel, int(scene.models.size())};
        scene.models.push_back(toSceneModel(model, std::move(textures)));
    }
    for (const char *name : kStills) {
        StillSprite sprite;
        if (!read(name, parseStillSprite, sprite))
            continue;
        scene.looks[name] = {SceneObject::Kind::kFrame, int(scene.frames.size())};
        scene.frames.push_back(toSceneSprite(sprite));
    }
    for (const char *name : kMoving) {
        Sprite sprite;
        if (!read(name, parseSprite, sprite))
            continue;
        scene.looks[name] = {SceneObject::Kind::kSprite, int(scene.sprites.size())};
        scene.sprites.push_back(toSceneSprite(sprite));
    }
    if (missing > 0)
        log::warning("%d of the pictures of shots, blasts and items can't be read, and won't be seen", missing);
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
        normals.push_back(vertex + normalized(Vector3{divide(sum.x, n), divide(sum.y, n), divide(sum.z, n)}));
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
    // 0x8a31c
    if (!sprite.actions.empty() && !out.actions.front().views.front().empty()) {
        const Sprite::Action &first = sprite.actions.front();
        const SpriteFrame &frame = sprite.frames[size_t(out.actions.front().views.front().front())];
        const Picture &cell = sprite.cells[size_t(frame.cell)];
        out.radius = divide(multiply(fromWhole(cell.w / 2), first.width), kSpritePixels);
        out.height = divide(multiply(fromWhole(cell.h), first.height), kSpritePixels);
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
    out.radius = divide(fromWhole(sprite.cell.w / 2), kSpritePixels);
    out.height = divide(fromWhole(sprite.cell.h), kSpritePixels);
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
    constexpr int kGlow = 30;
    out.takesGear = text::equalsIgnoreCase(level, "JABSHIP");
    out.glow = text::equalsIgnoreCase(level, "GROMAS") ? kGlow : 0;
    out.parallaxX = shape.parallaxX;
    out.parallaxY = shape.parallaxY;
    takeShape(shape, out);
    const Error err = placeObjects(files, objects, difficulty, out);
    return err ? Error::fail(level + ".O: " + err.message) : err;
}

Error loadMission(const GameFiles &files, const std::string &level, int difficulty, Scene &scene, LevelScript &script) {
    if (Error err = loadScene(files, level, difficulty, scene))
        return err;
    loadLooks(files, scene);
    if (scene.start.object < 0)
        return Error::fail(level + ".O: has no place for the player");
    std::vector<uint8_t> data;
    Error err = files.read(level + ".INF", data);
    if (!err)
        err = parseScript(data, script);
    return err ? Error::fail(level + ".INF: " + err.message) : err;
}

} // namespace reluva::jedi
