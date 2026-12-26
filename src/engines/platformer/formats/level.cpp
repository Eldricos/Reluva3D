// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/level.h"

#include "common/text.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>

namespace reluva::platformer {

namespace {

const char *const kPlaneSections[kPlanes] = {"background", "foreground"};

std::string lineError(int line, const std::string &what) {
    return text::format("line %d: ", line) + what;
}

// A row of tile numbers: each "<tile>" or "<tile>*<count>" for a run.
Error parseRow(const std::string &line, int number, int width, int tiles, uint16_t *out) {
    std::vector<std::string> words;
    splitWords(line, words);
    int x = 0;
    for (const std::string &word : words) {
        const size_t star = word.find('*');
        int tile = 0;
        int count = 1;
        if (!parseNumber(std::string_view(word).substr(0, star), tile, 0, tiles - 1) ||
            (star != std::string::npos && !parseNumber(std::string_view(word).substr(star + 1), count, 1, width)))
            return Error::fail(lineError(number, "\"" + word + "\" isn't a tile of the tileset"));
        if (x + count > width)
            return Error::fail(lineError(number, "the row is longer than the level is wide"));
        std::fill_n(out + x, count, uint16_t(tile));
        x += count;
    }
    if (x != width)
        return Error::fail(lineError(number, "the row is shorter than the level is wide"));
    return Error::success();
}

std::string writeRow(const uint16_t *row, int width) {
    std::string out;
    for (int x = 0; x < width;) {
        int run = 1;
        while (x + run < width && row[x + run] == row[x])
            ++run;
        if (!out.empty())
            out += ' ';
        out += std::to_string(row[x]);
        if (run > 2) {
            out += '*' + std::to_string(run);
        } else if (run == 2) {
            out += ' ' + std::to_string(row[x]);
        }
        x += run;
    }
    return out;
}

bool propertyKey(std::string_view key) {
    return !key.empty() && key.size() <= 32 && std::all_of(key.begin(), key.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

Error parseObject(const std::string &line, int number, const Level &level, LevelObject &out) {
    std::vector<std::string> words;
    if (!splitWords(line, words))
        return Error::fail(lineError(number, "a quote isn't closed"));
    if (words.size() < 3 || !propertyKey(words[0]))
        return Error::fail(lineError(number, "an object is its type, then its x and y"));
    out.type = words[0];
    if (!parseNumber(words[1], out.x, 0, level.width - 1) || !parseNumber(words[2], out.y, 0, level.height - 1))
        return Error::fail(lineError(number, "the object isn't inside the level"));
    size_t at = 3;
    if (words.size() >= 5 && words[3].find('=') == std::string::npos) {
        if (!parseNumber(words[3], out.w, 1, level.width - out.x) ||
            !parseNumber(words[4], out.h, 1, level.height - out.y))
            return Error::fail(lineError(number, "the object's area isn't inside the level"));
        at = 5;
    }
    for (; at < words.size(); ++at) {
        std::string key;
        std::string value;
        if (!keyValue(words[at], key, value) || !propertyKey(key) || value.size() > 4096)
            return Error::fail(lineError(number, "\"" + words[at] + "\" isn't a property (key=value)"));
        if (!out.props.emplace(key, value).second)
            return Error::fail(lineError(number, "the property " + key + " is given twice"));
    }
    return Error::success();
}

const char *const kRepeatNames[] = {"both", "across", "none"};
const char *const kWeatherNames[kWeathers] = {"none", "rain", "snow", "leaves", "dust"};

} // namespace

const char *weatherName(Weather weather) {
    return kWeatherNames[std::clamp(int(weather), 0, kWeathers - 1)];
}

bool parseWeatherName(std::string_view name, Weather &out) {
    for (int i = 0; i < kWeathers; ++i)
        if (name == kWeatherNames[i]) {
            out = Weather(i);
            return true;
        }
    return false;
}

bool parseWeather(std::string_view value, LevelEffects &out) {
    std::vector<std::string> words;
    LevelEffects e = out;
    if (!splitWords(value, words) || words.empty() || !parseWeatherName(words[0], e.weather))
        return false;
    e.density = 100;
    e.behind = false;
    for (size_t i = 1; i < words.size(); ++i) {
        std::string key;
        std::string v;
        if (!keyValue(words[i], key, v))
            return false;
        if (key == "density" && parseNumber(v, e.density, 1, kMaxDensity))
            continue;
        if (key == "layer" && (v == "front" || v == "back")) {
            e.behind = v == "back";
            continue;
        }
        return false;
    }
    out = e;
    return true;
}

bool parseDark(std::string_view value, LevelEffects &out) {
    std::vector<std::string> words;
    LevelEffects e = out;
    if (!splitWords(value, words) || words.empty() || !parseNumber(words[0], e.dark, 0, 100))
        return false;
    e.light = LevelEffects().light;
    for (size_t i = 1; i < words.size(); ++i) {
        std::string key;
        std::string v;
        if (!keyValue(words[i], key, v) || key != "light" || !parseNumber(v, e.light, 0, kMaxLight))
            return false;
    }
    out = e;
    return true;
}

std::string writeWeather(const LevelEffects &e) {
    if (e.weather == Weather::kNone && e.density == 100 && !e.behind)
        return {};
    std::string out = weatherName(e.weather);
    if (e.density != 100)
        out += " density=" + std::to_string(e.density);
    if (e.behind)
        out += " layer=back";
    return out;
}

std::string writeDark(const LevelEffects &e) {
    if (e.dark == 0 && e.light == LevelEffects().light)
        return {};
    std::string out = std::to_string(e.dark);
    if (e.light != LevelEffects().light)
        out += " light=" + std::to_string(e.light);
    return out;
}

uint32_t levelSeed(std::string_view file) {
    uint32_t seed = 1;
    for (const char c : file)
        seed = seed * 31 + uint8_t(c);
    return seed;
}

bool parseBackdrop(std::string_view value, Backdrop &out) {
    std::vector<std::string> words;
    if (!splitWords(value, words) || words.empty() || !plainFileName(words[0]))
        return false;
    Backdrop b;
    b.file = words[0];
    for (size_t i = 1; i < words.size(); ++i) {
        std::string key;
        std::string v;
        if (!keyValue(words[i], key, v))
            return false;
        bool good = false;
        if (key == "speed") {
            good = parseNumber(v, b.speed, 0, kMaxBackdropSpeed);
        } else if (key == "vspeed") {
            good = parseNumber(v, b.vspeed, 0, kMaxBackdropSpeed);
        } else if (key == "y") {
            good = parseNumber(v, b.y, -kMaxBackdropY, kMaxBackdropY);
        } else if (key == "anchor") {
            good = v == "top" || v == "bottom";
            b.bottom = v == "bottom";
        } else if (key == "repeat") {
            for (int r = 0; r < 3; ++r)
                if (v == kRepeatNames[r]) {
                    b.repeat = BackdropRepeat(r);
                    good = true;
                }
        }
        if (!good)
            return false;
    }
    out = std::move(b);
    return true;
}

std::string writeBackdrop(const Backdrop &b) {
    std::string out = quoteWord(b.file);
    const Backdrop fallback;
    if (b.speed != fallback.speed)
        out += " speed=" + std::to_string(b.speed);
    if (b.vspeed != fallback.vspeed)
        out += " vspeed=" + std::to_string(b.vspeed);
    if (b.bottom)
        out += " anchor=bottom";
    if (b.y != 0)
        out += " y=" + std::to_string(b.y);
    if (b.repeat != fallback.repeat)
        out += std::string(" repeat=") + kRepeatNames[int(b.repeat)];
    return out;
}

std::string LevelObject::prop(const std::string &key, const std::string &fallback) const {
    const auto it = props.find(key);
    return it == props.end() ? fallback : it->second;
}

int LevelObject::number(const std::string &key, int fallback) const {
    int value = 0;
    const auto it = props.find(key);
    return it != props.end() && parseNumber(it->second, value, -1000000000, 1000000000) ? value : fallback;
}

void Level::create(int w, int h) {
    width = w;
    height = h;
    for (auto &plane : planes)
        plane.assign(size_t(w) * size_t(h), 0);
    objects.clear();
}

void Level::resize(int w, int h, int dx, int dy) {
    Level old = *this;
    width = w;
    height = h;
    for (int p = 0; p < kPlanes; ++p) {
        planes[size_t(p)].assign(size_t(w) * size_t(h), 0);
        for (int y = 0; y < old.height; ++y)
            for (int x = 0; x < old.width; ++x)
                setTile(Plane(p), x + dx, y + dy, old.tile(Plane(p), x, y));
    }
    objects.clear();
    for (LevelObject object : old.objects) {
        object.x += dx;
        object.y += dy;
        if (!inside(object.x, object.y))
            continue;
        object.w = std::min(object.w, w - object.x);
        object.h = std::min(object.h, h - object.y);
        objects.push_back(std::move(object));
    }
}

const char *levelKindName(LevelKind kind) {
    return kind == LevelKind::kMap ? "map" : "level";
}

bool parseLevelKind(std::string_view name, LevelKind &out) {
    if (name == "map" || name == "level") {
        out = name == "map" ? LevelKind::kMap : LevelKind::kLevel;
        return true;
    }
    return false;
}

Error parseLevelParts(const std::vector<TextSection> &sections, Level &level, int tiles, bool planes) {
    const auto find = [&](const char *name) -> const TextSection * {
        for (const TextSection &s : sections)
            if (s.name == name)
                return &s;
        return nullptr;
    };
    for (int p = 0; planes && p < kPlanes; ++p) {
        const TextSection *plane = find(kPlaneSections[p]);
        if (!plane)
            return Error::fail(std::string("it has no [") + kPlaneSections[p] + "] section");
        if (int(plane->lines.size()) != level.height)
            return Error::fail(std::string("[") + kPlaneSections[p] + "] hasn't a row for each of the level's");
        for (int y = 0; y < level.height; ++y)
            if (Error err = parseRow(plane->lines[size_t(y)], plane->lineNumbers[size_t(y)], level.width, tiles,
                                     level.planes[size_t(p)].data() + size_t(y) * size_t(level.width)))
                return err;
    }
    if (const TextSection *objects = find("objects")) {
        if (objects->lines.size() > size_t(kMaxObjects))
            return Error::fail("it has more objects than a level can");
        for (size_t i = 0; i < objects->lines.size(); ++i) {
            LevelObject object;
            if (Error err = parseObject(objects->lines[i], objects->lineNumbers[i], level, object))
                return err;
            level.objects.push_back(std::move(object));
        }
    }
    return Error::success();
}

std::string writeLevelParts(const Level &level, bool planes) {
    std::string out;
    for (int p = 0; planes && p < kPlanes; ++p) {
        out += std::string("\n[") + kPlaneSections[p] + "]\n";
        for (int y = 0; y < level.height; ++y)
            out += writeRow(level.planes[size_t(p)].data() + size_t(y) * size_t(level.width), level.width) + "\n";
    }
    out += "\n[objects]\n";
    for (const LevelObject &object : level.objects) {
        out += object.type + " " + std::to_string(object.x) + " " + std::to_string(object.y);
        if (object.w != 1 || object.h != 1)
            out += " " + std::to_string(object.w) + " " + std::to_string(object.h);
        for (const auto &[key, value] : object.props)
            out += " " + key + "=" + quoteWord(value);
        out += "\n";
    }
    return out;
}

Error parseLevel(std::string_view text, Level &out, int tiles) {
    out = Level();
    std::vector<TextSection> sections;
    if (Error err = splitSections(text, sections))
        return err;
    const auto find = [&](const char *name) -> const TextSection * {
        for (const TextSection &s : sections)
            if (s.name == name)
                return &s;
        return nullptr;
    };
    const TextSection *props = find("level");
    if (!props)
        return Error::fail("it has no [level] section");
    Level level;
    for (size_t i = 0; i < props->lines.size(); ++i) {
        std::string key;
        std::string value;
        const int number = props->lineNumbers[i];
        if (!keyValue(props->lines[i], key, value))
            return Error::fail(lineError(number, "a property is key=value"));
        bool good = true;
        if (key == "name") {
            level.name = value;
        } else if (key == "kind") {
            good = parseLevelKind(value, level.kind);
        } else if (key == "width") {
            good = parseNumber(value, level.width, 1, kMaxLevelSize);
        } else if (key == "height") {
            good = parseNumber(value, level.height, 1, kMaxLevelSize);
        } else if (key == "music") {
            level.music = value;
            good = value.empty() || plainFileName(value);
        } else if (key == "sky") {
            good = parseColor(value, level.sky);
        } else if (key == "backdrop") {
            // Each one more layer, nearer than the last; an empty value is none.
            Backdrop b;
            if (!value.empty() && int(level.backdrops.size()) == kMaxBackdrops)
                return Error::fail(lineError(number, text::format("a level has at most %d backdrops", kMaxBackdrops)));
            good = value.empty() || parseBackdrop(value, b);
            if (good && !value.empty())
                level.backdrops.push_back(std::move(b));
        } else if (key == "next") {
            level.next = value;
            good = value.empty() || plainFileName(value);
        } else if (key == "final") {
            level.final = value == "1";
            good = value == "0" || value == "1";
        } else if (key == "par") {
            good = parseNumber(value, level.par, 0, kMaxPar);
        } else if (key == "weather") {
            good = parseWeather(value, level.effects);
        } else if (key == "dark") {
            good = parseDark(value, level.effects);
        } else {
            level.unused.addKey("level", props->lines[i]);
        }
        if (!good)
            return Error::fail(lineError(number, "\"" + value + "\" isn't a value " + key + " can have"));
    }
    if (level.width == 0 || level.height == 0)
        return Error::fail("[level] doesn't give its width and height");
    for (const TextSection &s : sections)
        if (s.name != "level" && s.name != kPlaneSections[kBackPlane] && s.name != kPlaneSections[kFrontPlane] &&
            s.name != "objects")
            level.unused.addSection(s);
    level.create(level.width, level.height);
    if (Error err = parseLevelParts(sections, level, tiles, true))
        return err;
    out = std::move(level);
    return Error::success();
}

std::string writeLevel(const Level &level) {
    std::string out = "# A level of a Reluva platformer game (docs/engines/platformer/formats/lvl.md).\n[level]\n";
    out += "name=" + level.name + "\n";
    out += std::string("kind=") + levelKindName(level.kind) + "\n";
    out += "width=" + std::to_string(level.width) + "\nheight=" + std::to_string(level.height) + "\n";
    out += "sky=" + formatColor(level.sky) + "\n";
    if (!level.music.empty())
        out += "music=" + level.music + "\n";
    for (const Backdrop &b : level.backdrops)
        out += "backdrop=" + writeBackdrop(b) + "\n";
    if (!level.next.empty())
        out += "next=" + level.next + "\n";
    if (level.final)
        out += "final=1\n";
    if (level.par > 0)
        out += "par=" + std::to_string(level.par) + "\n";
    if (const std::string weather = writeWeather(level.effects); !weather.empty())
        out += "weather=" + weather + "\n";
    if (const std::string dark = writeDark(level.effects); !dark.empty())
        out += "dark=" + dark + "\n";
    out += level.unused.keysOf("level");
    out += writeLevelParts(level, true);
    return out + level.unused.writeSections();
}

Error loadLevel(const std::filesystem::path &file, Level &out, int tiles) {
    std::string text;
    if (!readText(file, text))
        return Error::fail(file.filename().string() + " can't be read");
    if (Error err = parseLevel(text, out, tiles))
        return Error::fail(file.filename().string() + ": " + err.message);
    return Error::success();
}

LineKind levelLines(std::string_view section) {
    if (section == kPlaneSections[kBackPlane] || section == kPlaneSections[kFrontPlane])
        return LineKind::kRows;
    return section == "objects" ? LineKind::kObjects : LineKind::kKeys;
}

Error saveLevel(const std::filesystem::path &file, const Level &level, const std::filesystem::path &commentsFrom) {
    return writeKeepingComments(file, writeLevel(level), levelLines, commentsFrom);
}

} // namespace reluva::platformer
