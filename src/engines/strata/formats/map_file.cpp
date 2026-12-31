// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/formats/map_file.h"

#include "common/save_replace.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/world/specials.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>

namespace reluva::strata {

namespace {

// A line's words; a word in double quotes may hold spaces, \" and \\.
std::optional<std::vector<std::string>> words(std::string_view line) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r'))
            ++i;
        if (i >= line.size() || line[i] == '#')
            break;
        std::string word;
        bool quoted = false;
        while (i < line.size() && (quoted || (line[i] != ' ' && line[i] != '\t' && line[i] != '\r'))) {
            if (line[i] == '"') {
                quoted = !quoted;
                ++i;
                continue;
            }
            if (quoted && line[i] == '\\' && i + 1 < line.size()) {
                word += line[i + 1];
                i += 2;
                continue;
            }
            word += line[i++];
        }
        if (quoted)
            return std::nullopt;
        out.push_back(std::move(word));
    }
    return out;
}

std::string quote(std::string_view s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\')
            out += '\\';
        out += c == '\n' ? ' ' : c;
    }
    return out + "\"";
}

// A name as one word: in quotes if it has a space or anything else words() would split or drop.
std::string oneWord(std::string_view s) {
    const bool plain = !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
        return c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != '"' && c != '\\' && c != '#';
    });
    return plain ? std::string(s) : quote(s);
}

std::string number(float v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.3f", double(v));
    std::string s = buf;
    while (!s.empty() && s.back() == '0')
        s.pop_back();
    if (!s.empty() && s.back() == '.')
        s.pop_back();
    return s == "-0" ? "0" : s;
}

bool toFloat(const std::string &s, float &out) {
    const char *end = s.data() + s.size();
    const auto r = std::from_chars(s.data(), end, out);
    return r.ec == std::errc() && r.ptr == end && out > -1e7f && out < 1e7f;
}

bool toInt(const std::string &s, int &out) {
    const char *end = s.data() + s.size();
    const auto r = std::from_chars(s.data(), end, out);
    return r.ec == std::errc() && r.ptr == end;
}

struct Flag {
    const char *name;
    uint32_t bit;
};

const Flag kWallFlags[] = {
    {"impassable", wallflag::kImpassable},
    {"blockmonsters", wallflag::kBlockMonsters},
    {"blocksound", wallflag::kBlockSound},
    {"upperunpegged", wallflag::kUpperUnpegged},
    {"lowerunpegged", wallflag::kLowerUnpegged},
    {"secret", wallflag::kSecret},
    {"hidden", wallflag::kHidden},
    {"translucent", wallflag::kTranslucent},
    {"ladder", wallflag::kLadder},
};

const Flag kThingFlags[] = {
    {"easy", thingflag::kEasy},
    {"medium", thingflag::kMedium},
    {"hard", thingflag::kHard},
    {"ambush", thingflag::kAmbush},
};

template<size_t N>
std::string flagList(uint32_t flags, const Flag (&table)[N]) {
    std::string out;
    for (const Flag &f : table)
        if (flags & f.bit) {
            if (!out.empty())
                out += ',';
            out += f.name;
        }
    return out.empty() ? "none" : out;
}

template<size_t N>
bool parseFlags(const std::string &s, const Flag (&table)[N], uint32_t &out) {
    out = 0;
    if (s == "none")
        return true;
    size_t start = 0;
    while (start <= s.size()) {
        const size_t comma = s.find(',', start);
        const std::string name = s.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        bool known = false;
        for (const Flag &f : table)
            if (name == f.name) {
                out |= f.bit;
                known = true;
            }
        if (!known)
            return false;
        if (comma == std::string::npos)
            break;
        start = comma + 1;
    }
    return true;
}

class Parser {
public:
    Parser(TextureSet &textures, Level &out) : _textures(textures), _out(out) {}

    Error line(int number, const std::vector<std::string> &w) {
        _line = number;
        const std::string &kind = w[0];
        if (kind == "title" || kind == "music" || kind == "sky" || kind == "next" || kind == "secretnext") {
            if (w.size() != 2)
                return fail(kind + " takes one value");
            std::string &field = kind == "title"   ? _out.info.title
                                 : kind == "music" ? _out.info.music
                                 : kind == "sky"   ? _out.info.sky
                                 : kind == "next"  ? _out.info.next
                                                   : _out.info.secretNext;
            field = w[1];
            return Error::success();
        }
        if (kind == "par") {
            if (w.size() != 2 || !toInt(w[1], _out.info.par) || _out.info.par < 0)
                return fail("par takes a number of seconds");
            return Error::success();
        }
        if (kind == "message") {
            if (w.size() != 2)
                return fail("message takes its text, in quotes");
            _out.info.messages.push_back(w[1]);
            return Error::success();
        }
        if (kind == "vertex") {
            Vec2 v;
            if (w.size() != 3 || !toFloat(w[1], v.x) || !toFloat(w[2], v.y))
                return fail("vertex takes x and y");
            if (std::fabs(v.x) > kMaxCoordinate || std::fabs(v.y) > kMaxCoordinate)
                return fail("vertex further from 0 than " + std::to_string(int(kMaxCoordinate)));
            _out.vertices.push_back(v);
            return Error::success();
        }
        if (kind == "sector")
            return sector(w);
        if (kind == "wall")
            return wall(w);
        if (kind == "thing")
            return thing(w);
        // Something a later version writes: left out, so older maps still load.
        return Error::success();
    }

    Error finish() {
        for (size_t i = 0; i < _out.walls.size(); ++i) {
            const Wall &w = _out.walls[i];
            const int sectors = int(_out.sectors.size());
            if (w.front < 0 || w.front >= sectors || w.back < kNone || w.back >= sectors)
                return Error::fail("wall " + std::to_string(i) + " names a sector the map doesn't have");
        }
        return Error::success();
    }

private:
    Error fail(const std::string &what) const { return Error::fail("line " + std::to_string(_line) + ": " + what); }

    // Splits key=value words, from `first` on.
    bool pairs(const std::vector<std::string> &w, size_t first, std::vector<std::pair<std::string, std::string>> &out,
               std::string &bad) const {
        for (size_t i = first; i < w.size(); ++i) {
            const size_t eq = w[i].find('=');
            if (eq == std::string::npos || eq == 0) {
                bad = w[i];
                return false;
            }
            out.emplace_back(w[i].substr(0, eq), w[i].substr(eq + 1));
        }
        return true;
    }

    Error sector(const std::vector<std::string> &w) {
        std::vector<std::pair<std::string, std::string>> kv;
        std::string bad;
        if (!pairs(w, 1, kv, bad))
            return fail("not key=value: " + bad);
        Sector s;
        for (const auto &[k, v] : kv) {
            bool ok = true;
            if (k == "floor")
                ok = toFloat(v, s.floorZ);
            else if (k == "ceiling")
                ok = toFloat(v, s.ceilZ);
            else if (k == "floortex")
                s.floorTex = _textures.findOrAdd(v);
            else if (k == "ceiltex")
                s.ceilTex = _textures.findOrAdd(v);
            else if (k == "light")
                ok = toInt(v, s.light) && s.light >= 0 && s.light <= 255;
            else if (k == "lightfx")
                s.lightFx = lightFxFromName(v);
            else if (k == "damage")
                ok = toInt(v, s.damage) && s.damage >= 0 && s.damage <= 1000;
            else if (k == "secret")
                s.flags = v == "1" ? s.flags | sectorflag::kSecret : s.flags & ~sectorflag::kSecret;
            else if (k == "carry")
                s.flags = v == "1" ? s.flags | sectorflag::kCarry : s.flags & ~sectorflag::kCarry;
            else if (k == "water") {
                ok = toFloat(v, s.waterZ);
                s.flags |= sectorflag::kWater;
            } else if (k == "watertex")
                s.waterTex = _textures.findOrAdd(v);
            else if (k == "tag")
                ok = toInt(v, s.tag);
            else if (k == "floorx" || k == "floory" || k == "ceilx" || k == "ceily") {
                Vec2 &o = k[0] == 'f' ? s.floorOffset : s.ceilOffset;
                float &f = k.back() == 'x' ? o.x : o.y;
                ok = toFloat(v, f) && std::fabs(f) <= kMaxFlatOffset;
            } else if (k == "tint") {
                ok = (s.tint = tintNamed(v)) > 0;
            } else if (k == "fog") {
                ok = (s.fog = fogNamed(v)) > 0;
            } else if (k == "scrollx" || k == "scrolly") {
                int n = 0;
                ok = toInt(v, n) && std::abs(n) <= kMaxFlatScroll;
                (k.back() == 'x' ? s.floorScroll.x : s.floorScroll.y) = float(n);
            }
            if (!ok)
                return fail("sector's " + k + " can't be " + v);
        }
        // Water with no texture named is the engine's own.
        if ((s.flags & sectorflag::kWater) && s.waterTex == kNone)
            s.waterTex = _textures.find("WATER");
        _out.sectors.push_back(s);
        return Error::success();
    }

    Error wall(const std::vector<std::string> &w) {
        Wall wall;
        if (w.size() < 3 || !toInt(w[1], wall.v1) || !toInt(w[2], wall.v2))
            return fail("wall takes its two vertices first");
        const int vertices = int(_out.vertices.size());
        if (wall.v1 < 0 || wall.v1 >= vertices || wall.v2 < 0 || wall.v2 >= vertices || wall.v1 == wall.v2)
            return fail("wall's vertices aren't two of those before it");
        std::vector<std::pair<std::string, std::string>> kv;
        std::string bad;
        if (!pairs(w, 3, kv, bad))
            return fail("not key=value: " + bad);
        // Put on after special=, wherever they're written: it gives a trigger and key of its own, which these change.
        std::optional<Trigger> trigger;
        std::optional<KeyColor> key;
        float speed = 0;
        float wait = 0;
        std::optional<MoveTo> to;
        float by = 0;
        int monsters = 0;
        for (const auto &[k, v] : kv) {
            bool ok = true;
            Side &side = k[0] == 'b' && k.size() == 2 ? wall.backSide : wall.frontSide;
            if (k == "front")
                ok = toInt(v, wall.front);
            else if (k == "back")
                ok = toInt(v, wall.back);
            else if (k == "flags")
                ok = parseFlags(v, kWallFlags, wall.flags);
            else if (k == "special") {
                const std::optional<Special> named = specialNamed(v);
                ok = named.has_value();
                wall.special = named.value_or(Special());
            } else if (k == "trigger")
                ok = (trigger = triggerFromName(v)).has_value();
            else if (k == "key")
                ok = (key = keyFromName(v)).has_value();
            else if (k == "speed")
                ok = toFloat(v, speed) && speed != 0 && validSpeed(speed);
            else if (k == "wait")
                ok = toFloat(v, wait) && wait != 0 && validWait(wait);
            else if (k == "to")
                ok = (to = moveToFromName(v)).has_value() && *to != MoveTo::kOwn && *to != MoveTo::kBy;
            else if (k == "by")
                ok = toFloat(v, by) && by >= 1 && by <= kMaxSpecialBy;
            else if (k == "monsters")
                ok = toInt(v, monsters) && (monsters == 0 || monsters == 1);
            else if (k == "tag")
                ok = toInt(v, wall.tag);
            else if (k == "break")
                ok = toInt(v, wall.strength) && wall.strength >= 1 && wall.strength <= kMaxWallStrength;
            else if (k == "broken")
                wall.brokenTex = v == "-" ? kNone : _textures.findOrAdd(v);
            else if (k.size() == 2 && (k[0] == 'f' || k[0] == 'b')) {
                switch (k[1]) {
                case 'u':
                    side.upper = _textures.findOrAdd(v);
                    break;
                case 'm':
                    side.middle = _textures.findOrAdd(v);
                    break;
                case 'l':
                    side.lower = _textures.findOrAdd(v);
                    break;
                case 'x':
                    ok = toFloat(v, side.offsetX);
                    break;
                case 'y':
                    ok = toFloat(v, side.offsetY);
                    break;
                default:
                    break;
                }
            }
            if (!ok)
                return fail("wall's " + k + " can't be " + v);
        }
        if ((trigger || key || speed > 0 || wait > 0 || to || by > 0 || monsters) && !wall.special)
            return fail("wall has a trigger, key, speed, wait, to, by or monsters but no special");
        if (to && by > 0)
            return fail("wall's special goes to one place: to= or by=, not both");
        if (by > 0)
            to = MoveTo::kBy;
        if (to && !validMoveTo(wall.special.action, *to))
            return fail(std::string("wall's ") + actionName(wall.special.action) + " can't go to " +
                        (by > 0 ? "a distance" : moveToName(*to)));
        wall.special.trigger = trigger.value_or(wall.special.trigger);
        wall.special.key = key.value_or(wall.special.key);
        wall.special.speed = speed;
        wall.special.wait = wait;
        wall.special.to = to.value_or(MoveTo::kOwn);
        wall.special.by = by;
        wall.special.monsters = monsters != 0;
        _out.walls.push_back(wall);
        return Error::success();
    }

    Error thing(const std::vector<std::string> &w) {
        Thing t;
        if (w.size() < 4 || !toFloat(w[2], t.pos.x) || !toFloat(w[3], t.pos.y))
            return fail("thing takes its type, x and y first");
        t.type = w[1];
        std::vector<std::pair<std::string, std::string>> kv;
        std::string bad;
        if (!pairs(w, 4, kv, bad))
            return fail("not key=value: " + bad);
        for (const auto &[k, v] : kv) {
            bool ok = true;
            if (k == "angle")
                ok = toFloat(v, t.angle);
            else if (k == "flags")
                ok = parseFlags(v, kThingFlags, t.flags);
            else if (k == "tag")
                ok = toInt(v, t.tag);
            if (!ok)
                return fail("thing's " + k + " can't be " + v);
        }
        _out.things.push_back(t);
        return Error::success();
    }

    TextureSet &_textures;
    Level &_out;
    int _line = 0;
};

void writeSide(std::string &out, char which, const Side &side, const TextureSet &textures, bool always) {
    auto tex = [&](char part, int t) {
        if (always || t != kNone)
            out += std::string(" ") + which + part + "=" + oneWord(textures.name(t));
    };
    tex('u', side.upper);
    tex('m', side.middle);
    tex('l', side.lower);
    if (side.offsetX != 0)
        out += std::string(" ") + which + "x=" + number(side.offsetX);
    if (side.offsetY != 0)
        out += std::string(" ") + which + "y=" + number(side.offsetY);
}

} // namespace

Error parseMap(std::string_view text, TextureSet &textures, Level &out) {
    out = Level();
    Parser parser(textures, out);
    int lineNumber = 0;
    bool first = true;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos)
            end = text.size();
        const std::string_view line = text.substr(start, end - start);
        start = end + 1;
        ++lineNumber;
        const auto w = words(line);
        if (!w) {
            out = Level();
            return Error::fail("line " + std::to_string(lineNumber) + ": a quote isn't closed");
        }
        if (w->empty())
            continue;
        if (first) {
            if (w->size() != 2 || (*w)[0] != "strata-map" || (*w)[1] != "1") {
                out = Level();
                return Error::fail("not a Strata map (it doesn't start with \"" + std::string(kMapMagic) + "\")");
            }
            first = false;
            continue;
        }
        if (Error e = parser.line(lineNumber, *w)) {
            out = Level();
            return e;
        }
    }
    if (first)
        return Error::fail("empty: not a Strata map");
    if (Error e = parser.finish()) {
        out = Level();
        return e;
    }
    out.rebuild();
    return Error::success();
}

std::string writeMap(const Level &level, const TextureSet &textures) {
    std::string out = std::string(kMapMagic) + "\n";
    const MapInfo &info = level.info;
    out += "title " + quote(info.title) + "\n";
    if (!info.music.empty())
        out += "music " + quote(info.music) + "\n";
    out += "sky " + quote(info.sky) + "\n";
    if (!info.next.empty())
        out += "next " + quote(info.next) + "\n";
    if (!info.secretNext.empty())
        out += "secretnext " + quote(info.secretNext) + "\n";
    if (info.par)
        out += "par " + std::to_string(info.par) + "\n";
    for (const std::string &m : info.messages)
        out += "message " + quote(m) + "\n";

    out += "\n# vertices: x y\n";
    for (const Vec2 &v : level.vertices)
        out += "vertex " + number(v.x) + " " + number(v.y) + "\n";

    out += "\n# sectors, numbered from 0\n";
    for (const Sector &s : level.sectors) {
        out += "sector floor=" + number(s.floorZ) + " ceiling=" + number(s.ceilZ) +
               " floortex=" + oneWord(textures.name(s.floorTex)) + " ceiltex=" + oneWord(textures.name(s.ceilTex)) +
               " light=" + std::to_string(s.light);
        if (s.lightFx != LightFx::kNone)
            out += std::string(" lightfx=") + lightFxName(s.lightFx);
        if (s.damage)
            out += " damage=" + std::to_string(s.damage);
        if (s.flags & sectorflag::kSecret)
            out += " secret=1";
        if (s.flags & sectorflag::kCarry)
            out += " carry=1";
        if (s.flags & sectorflag::kWater)
            out += " water=" + number(s.waterZ) + " watertex=" + oneWord(textures.name(s.waterTex));
        if (s.tag)
            out += " tag=" + std::to_string(s.tag);
        const std::pair<const char *, float> moved[] = {{"floorx", s.floorOffset.x},  {"floory", s.floorOffset.y},
                                                        {"ceilx", s.ceilOffset.x},    {"ceily", s.ceilOffset.y},
                                                        {"scrollx", s.floorScroll.x}, {"scrolly", s.floorScroll.y}};
        for (const auto &[key, v] : moved)
            if (v != 0)
                out += std::string(" ") + key + "=" + number(v);
        if (s.tint)
            out += std::string(" tint=") + tintName(s.tint);
        if (s.fog)
            out += std::string(" fog=") + fogName(s.fog);
        out += "\n";
    }

    out += "\n# walls: v1 v2, the front sector on the left going from v1 to v2\n";
    for (const Wall &w : level.walls) {
        out += "wall " + std::to_string(w.v1) + " " + std::to_string(w.v2) + " front=" + std::to_string(w.front);
        if (w.back != kNone)
            out += " back=" + std::to_string(w.back);
        if (w.flags & wallflag::kSaved)
            out += " flags=" + flagList(w.flags & wallflag::kSaved, kWallFlags);
        if (const Special &sp = w.special) {
            out += std::string(" special=") + actionName(sp.action);
            if (sp.trigger != defaultTrigger(sp.action))
                out += std::string(" trigger=") + triggerName(sp.trigger);
            if (sp.key != KeyColor::kNone)
                out += std::string(" key=") + keyName(sp.key);
            if (sp.speed > 0)
                out += " speed=" + number(sp.speed);
            if (sp.wait > 0)
                out += " wait=" + number(sp.wait);
            if (sp.to == MoveTo::kBy)
                out += " by=" + number(sp.by);
            else if (sp.to != MoveTo::kOwn)
                out += std::string(" to=") + moveToName(sp.to);
            if (sp.monsters)
                out += " monsters=1";
        }
        if (w.tag)
            out += " tag=" + std::to_string(w.tag);
        if (w.strength > 0)
            out += " break=" + std::to_string(w.strength);
        if (w.brokenTex != kNone)
            out += " broken=" + oneWord(textures.name(w.brokenTex));
        writeSide(out, 'f', w.frontSide, textures, w.back == kNone);
        if (w.back != kNone)
            writeSide(out, 'b', w.backSide, textures, false);
        out += "\n";
    }

    out += "\n# things: type x y\n";
    for (const Thing &t : level.things) {
        out += "thing " + oneWord(t.type) + " " + number(t.pos.x) + " " + number(t.pos.y) + " angle=" + number(t.angle);
        if (t.flags != thingflag::kAllSkills)
            out += " flags=" + flagList(t.flags, kThingFlags);
        if (t.tag)
            out += " tag=" + std::to_string(t.tag);
        out += "\n";
    }
    return out;
}

Error loadMap(const std::filesystem::path &file, TextureSet &textures, Level &out) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Error::fail(file.filename().string() + ": can't be opened");
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (Error e = parseMap(text, textures, out))
        return Error::fail(file.filename().string() + ", " + e.message);
    out.script = readScript(file);
    return Error::success();
}

std::filesystem::path scriptFile(const std::filesystem::path &mapFile) {
    std::filesystem::path script = mapFile;
    script.replace_extension(kScriptFileExtension);
    return script;
}

std::string readScript(const std::filesystem::path &mapFile) {
    // Read whole: the world compiles it, and the checks say what's wrong with it.
    std::ifstream s(scriptFile(mapFile), std::ios::binary);
    return s ? std::string(std::istreambuf_iterator<char>(s), std::istreambuf_iterator<char>()) : std::string();
}

Error saveMap(const std::filesystem::path &file, const Level &level, const TextureSet &textures) {
    const std::string text = writeMap(level, textures);
    if (!replaceSaveFile(file, std::span(reinterpret_cast<const uint8_t *>(text.data()), text.size())))
        return Error::fail(file.filename().string() + ": can't be written");
    return Error::success();
}

Error loadPrefab(const std::filesystem::path &file, TextureSet &textures, Level &out) {
    if (Error e = loadMap(file, textures, out)) {
        out = Level();
        return e;
    }
    std::string wrong;
    if (out.sectors.empty())
        wrong = "it has no sectors";
    for (size_t s = 0; s < out.sectors.size() && wrong.empty(); ++s)
        if (out.sectors[s].walls.empty())
            wrong = "its sector " + std::to_string(s) + " has no walls";
    // A thing far out would drag the paste's box off the map with it.
    for (size_t t = 0; t < out.things.size() && wrong.empty(); ++t)
        if (std::fabs(out.things[t].pos.x) > kMaxCoordinate || std::fabs(out.things[t].pos.y) > kMaxCoordinate)
            wrong = "its thing " + std::to_string(t) + " is further from 0 than " + std::to_string(int(kMaxCoordinate));
    if (wrong.empty())
        return Error::success();
    out = Level();
    return Error::fail(file.filename().string() + ": " + wrong);
}

} // namespace reluva::strata
