// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/pages/describe.h"

#include "common/fs.h"
#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/formats/delta.h"
#include "engines/jedi/formats/film.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/formats/level.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/formats/model.h"
#include "engines/jedi/formats/music.h"
#include "engines/jedi/formats/objects.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/formats/sound.h"
#include "engines/jedi/formats/sprite.h"

#include <cmath>
#include <cstdio>

namespace reluva::jedi {

namespace {

using Bytes = std::vector<uint8_t>;
using Describe = Error (*)(const Bytes &, std::string &, Checksum &);

// "3 rooms", "1 room".
std::string some(size_t count, const char *one, const char *many = nullptr) {
    return std::to_string(count) + " " + (count == 1 ? one : many ? many : std::string(one) + "s");
}

std::string size(int w, int h) {
    return std::to_string(w) + "x" + std::to_string(h);
}

void addPicture(Checksum &sum, const Picture &picture) {
    sum.add(picture.w);
    sum.add(picture.h);
    sum.add(picture.pixels);
}

void addSettings(Checksum &sum, const std::vector<Setting> &settings) {
    for (const Setting &s : settings) {
        sum.add(s.name);
        for (const std::string &value : s.values)
            sum.add(value);
    }
}

Error describeBitmap(const Bytes &data, std::string &line, Checksum &sum) {
    Bitmap bm;
    if (Error err = parseBitmap(data, bm))
        return err;
    for (const Bitmap::Part &part : bm.parts) {
        addPicture(sum, part.picture);
        sum.add(part.flags);
    }
    sum.add(bm.rate);
    const Bitmap::Part &first = bm.parts.front();
    line = size(first.picture.w, first.picture.h) + (first.seeThrough() ? ", see-through" : "");
    if (bm.parts.size() > 1)
        line += ", " + some(bm.parts.size(), "picture") +
                (bm.rate == 0 ? ", a switch" : ", " + std::to_string(bm.rate) + " a second");
    return Error::success();
}

Error describePalette(const Bytes &data, std::string &line, Checksum &sum) {
    Palette palette;
    if (Error err = parsePalette(data, palette))
        return err;
    sum.add(Bytes(palette.data(), palette.data() + 768));
    line = "256 colours";
    return Error::success();
}

Error describePartialPalette(const Bytes &data, std::string &line, Checksum &sum) {
    PartialPalette palette;
    if (Error err = parsePartialPalette(data, palette))
        return err;
    sum.add(palette.first);
    for (const Color &c : palette.colors) {
        sum.add(c.r);
        sum.add(c.g);
        sum.add(c.b);
    }
    line = some(palette.colors.size(), "colour") + " from " + std::to_string(palette.first);
    return Error::success();
}

Error describeColormap(const Bytes &data, std::string &line, Checksum &sum) {
    Colormap map;
    if (Error err = parseColormap(data, map))
        return err;
    sum.add(Bytes(map.shades.begin(), map.shades.end()));
    sum.add(Bytes(map.falloff.begin(), map.falloff.end()));
    line = std::to_string(Colormap::kLevels) + " strengths of light";
    return Error::success();
}

template<Error (*Parse)(const Bytes &, Font &)>
Error describeFont(const Bytes &data, std::string &line, Checksum &sum) {
    Font font;
    if (Error err = Parse(data, font))
        return err;
    sum.add(font.height);
    sum.add(font.baseline);
    sum.add(font.first);
    for (const Font::Glyph &glyph : font.glyphs) {
        sum.add(glyph.w);
        sum.add(glyph.pixels);
    }
    line = some(font.glyphs.size(), "character") + " from " + std::to_string(font.first) + ", " +
           std::to_string(font.height) + " high";
    return Error::success();
}

void addFrame(Checksum &sum, const SpriteFrame &frame) {
    sum.add(frame.x);
    sum.add(frame.y);
    sum.add(frame.flipped);
    sum.add(frame.cell);
}

Error describeStillSprite(const Bytes &data, std::string &line, Checksum &sum) {
    StillSprite sprite;
    if (Error err = parseStillSprite(data, sprite))
        return err;
    addFrame(sum, sprite.frame);
    addPicture(sum, sprite.cell);
    line = size(sprite.cell.w, sprite.cell.h) + (sprite.frame.flipped ? ", flipped" : "");
    return Error::success();
}

Error describeSprite(const Bytes &data, std::string &line, Checksum &sum) {
    Sprite sprite;
    if (Error err = parseSprite(data, sprite))
        return err;
    for (const Sprite::Action &action : sprite.actions) {
        sum.add(action.width);
        sum.add(action.height);
        sum.add(action.rate);
        for (const int view : action.views)
            sum.add(view);
    }
    for (const std::vector<int> &sequence : sprite.sequences)
        for (const int frame : sequence)
            sum.add(frame);
    for (const SpriteFrame &frame : sprite.frames)
        addFrame(sum, frame);
    for (const Picture &cell : sprite.cells)
        addPicture(sum, cell);
    line = some(sprite.actions.size(), "action") + ", " + some(sprite.sequences.size(), "sequence") + ", " +
           some(sprite.frames.size(), "frame") + ", " + some(sprite.cells.size(), "picture");
    return Error::success();
}

void addDelta(Checksum &sum, const Delta &delta) {
    for (const int n : {delta.left, delta.top, delta.right, delta.bottom})
        sum.add(n);
    for (const Delta::Run &run : delta.runs) {
        sum.add(run.x);
        sum.add(run.y);
        sum.add(run.count);
    }
    sum.add(delta.pixels);
}

std::string size(const Delta &delta) {
    return size(delta.right - delta.left + 1, delta.bottom - delta.top + 1);
}

Error describeDelta(const Bytes &data, std::string &line, Checksum &sum) {
    Delta delta;
    if (Error err = parseDelta(data, delta))
        return err;
    addDelta(sum, delta);
    line = size(delta) + " at " + std::to_string(delta.left) + ", " + std::to_string(delta.top);
    return Error::success();
}

Error describeAnimation(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<Delta> frames;
    if (Error err = parseAnimation(data, frames))
        return err;
    for (const Delta &frame : frames)
        addDelta(sum, frame);
    line = some(frames.size(), "picture") + (frames.empty() ? "" : ", the first " + size(frames[0]));
    return Error::success();
}

Error describeSound(const Bytes &data, std::string &line, Checksum &sum) {
    audio::Sound sound;
    if (Error err = parseSound(data, sound))
        return err;
    sum.add(sound.rate);
    sum.add(sound.loopStart);
    sum.add(sound.loopEnd);
    for (const int16_t sample : sound.samples)
        sum.add(sample);
    if (sound.samples.empty()) {
        line = "silent";
        return Error::success();
    }
    char text[96];
    std::snprintf(text, sizeof(text), "%d Hz, %.2f s%s", sound.rate, double(sound.frames()) / sound.rate,
                  sound.loopEnd ? ", loops" : "");
    line = text;
    return Error::success();
}

Error describeMusic(const Bytes &data, std::string &line, Checksum &sum) {
    audio::MidiTracks music;
    if (Error err = parseMusic(data, music))
        return err;
    size_t messages = 0;
    bool cutShort = false;
    sum.add(music.division);
    for (const audio::MidiTrack &track : music.tracks) {
        sum.add(track.ticks);
        for (const audio::MidiTrack::Event &e : track.events) {
            for (const int n : {int(e.tick), int(e.status), int(e.data1), int(e.data2)})
                sum.add(n);
            sum.add(e.body);
        }
        messages += track.events.size();
        cutShort = cutShort || track.cutShort;
    }
    line = some(music.tracks.size(), "track") + ", " + some(messages, "message") + (cutShort ? ", cut short" : "");
    return Error::success();
}

Error describeFilm(const Bytes &data, std::string &line, Checksum &sum) {
    Film film;
    if (Error err = parseFilm(data, film))
        return err;
    sum.add(film.length);
    for (const Film::Part &part : film.parts) {
        sum.add(part.file);
        sum.add(int(part.kind));
        for (const Film::Command &command : part.commands) {
            sum.add(command.frame);
            sum.add(command.code);
            for (const int value : command.values)
                sum.add(value);
        }
    }
    line = some(size_t(film.length), "frame") + ", " + some(film.parts.size(), "part");
    return Error::success();
}

void addSurface(Checksum &sum, const Level::Surface &surface) {
    sum.add(surface.texture);
    sum.add(surface.x);
    sum.add(surface.y);
}

Error describeLevel(const Bytes &data, std::string &line, Checksum &sum) {
    Level level;
    if (Error err = parseLevel(data, level))
        return err;
    for (const std::string &text : {level.name, level.palette, level.music})
        sum.add(text);
    sum.add(level.parallaxX);
    sum.add(level.parallaxY);
    for (const std::string &texture : level.textures)
        sum.add(texture);
    size_t walls = 0;
    size_t secrets = 0;
    for (const Level::Sector &s : level.sectors) {
        sum.add(s.name);
        for (const int n : {s.number, s.light, s.floorHeight, s.ceilingHeight, s.secondHeight, s.flags[0], s.flags[1],
                            s.flags[2], s.layer})
            sum.add(n);
        addSurface(sum, s.floor);
        addSurface(sum, s.ceiling);
        for (const Level::Vertex &v : s.vertices) {
            sum.add(v.x);
            sum.add(v.z);
        }
        for (const Level::Wall &w : s.walls) {
            for (const int n : {w.left, w.right, w.adjoin, w.mirror, w.flags[0], w.flags[1], w.flags[2], w.light})
                sum.add(n);
            for (const Level::Surface *surface : {&w.middle, &w.top, &w.bottom, &w.sign})
                addSurface(sum, *surface);
        }
        walls += s.walls.size();
        secrets += (s.flags[0] & Level::kSectorSecret) != 0;
    }
    line = some(level.sectors.size(), "sector") + ", " + some(walls, "wall") + ", " +
           some(level.textures.size(), "texture") + ", " + some(secrets, "secret sector");
    return Error::success();
}

Error describeObjects(const Bytes &data, std::string &line, Checksum &sum) {
    LevelObjects objects;
    if (Error err = parseObjects(data, objects))
        return err;
    for (const auto *names : {&objects.models, &objects.sprites, &objects.frames, &objects.sounds})
        for (const std::string &name : *names)
            sum.add(name);
    for (const LevelObjects::Object &o : objects.objects) {
        sum.add(o.kind);
        for (const int n : {o.data, o.x, o.y, o.z, o.pitch, o.yaw, o.roll, o.difficulty})
            sum.add(n);
        addSettings(sum, o.settings);
    }
    line = some(objects.objects.size(), "object") + ", " + some(objects.models.size(), "model") + ", " +
           some(objects.sprites.size(), "sprite") + ", " + some(objects.frames.size(), "frame") + ", " +
           some(objects.sounds.size(), "sound");
    return Error::success();
}

Error describeScript(const Bytes &data, std::string &line, Checksum &sum) {
    LevelScript script;
    if (Error err = parseScript(data, script))
        return err;
    size_t machines = 0;
    size_t triggers = 0;
    for (const LevelScript::Item &item : script.items) {
        sum.add(item.kind);
        sum.add(item.name);
        sum.add(item.wall);
        addSettings(sum, item.settings);
        for (const LevelScript::Part &part : item.parts) {
            sum.add(part.kind);
            sum.add(part.type);
            addSettings(sum, part.settings);
            ++(part.kind == "TRIGGER" ? triggers : machines);
        }
    }
    line = some(script.items.size(), "item") + ", " + some(machines, "machine") + ", " + some(triggers, "trigger");
    return Error::success();
}

Error describeGoals(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<Goal> goals;
    if (Error err = parseGoals(data, goals))
        return err;
    for (const Goal &goal : goals) {
        sum.add(goal.number);
        sum.add(goal.isItem);
        sum.add(goal.value);
    }
    line = some(goals.size(), "goal");
    return Error::success();
}

Error describeModel(const Bytes &data, std::string &line, Checksum &sum) {
    Model model;
    if (Error err = parseModel(data, model))
        return err;
    sum.add(model.name);
    for (const std::string &texture : model.textures)
        sum.add(texture);
    size_t vertices = 0;
    size_t polygons = 0;
    for (const Model::Part &part : model.parts) {
        sum.add(part.name);
        sum.add(part.texture);
        for (const Model::Vertex &v : part.vertices)
            for (const Fixed n : {v.x, v.y, v.z})
                sum.add(n);
        for (const Model::TexturePoint &p : part.texturePoints) {
            sum.add(p.u);
            sum.add(p.v);
        }
        for (const Model::Polygon &p : part.polygons) {
            for (int i = 0; i < p.corners; ++i) {
                sum.add(p.vertices[size_t(i)]);
                sum.add(p.textured ? p.texturePoints[size_t(i)] : -1);
            }
            sum.add(p.color);
            sum.add(int(p.shading));
        }
        vertices += part.vertices.size();
        polygons += part.polygons.size();
    }
    line = some(model.parts.size(), "part") + ", " + some(vertices, "vertex", "vertices") + ", " +
           some(polygons, "polygon") + ", " + some(model.textures.size(), "texture");
    return Error::success();
}

Error describeVue(const Bytes &data, std::string &line, Checksum &sum) {
    Vue vue;
    if (Error err = parseVue(data, vue))
        return err;
    std::vector<std::string> names;
    for (const Vue::Transform &t : vue.transforms) {
        sum.add(t.name);
        for (const Fixed n : t.turn)
            sum.add(n);
        for (const Fixed n : t.place)
            sum.add(n);
        if (names.empty() || names.back() != t.name)
            names.push_back(t.name);
    }
    for (const Vue::Camera &c : vue.cameras)
        for (const float n : c)
            sum.add(std::lround(n * 1000));
    line = some(vue.transforms.size(), "place");
    if (!names.empty())
        line += ", the first of " + names.front();
    if (!vue.cameras.empty())
        line += ", " + some(vue.cameras.size(), "place") + " of the camera";
    return Error::success();
}

Error describeMessages(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<Message> messages;
    if (Error err = parseMessages(data, messages))
        return err;
    for (const Message &m : messages) {
        sum.add(m.number);
        sum.add(m.priority);
        sum.add(m.text);
    }
    line = some(messages.size(), "message");
    return Error::success();
}

Error describeLevelList(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<LevelEntry> levels;
    if (Error err = parseLevelList(data, levels))
        return err;
    for (const LevelEntry &level : levels) {
        sum.add(level.title);
        sum.add(level.file);
    }
    line = some(levels.size(), "level");
    return Error::success();
}

// The cut scenes and the briefings, told apart by their first word.
Error describeList(const Bytes &data, std::string &line, Checksum &sum) {
    if (std::vector<CutScene> scenes; !parseCutScenes(data, scenes)) {
        for (const CutScene &s : scenes) {
            sum.add(s.archive);
            sum.add(s.film);
            for (const int n : {s.number, s.speed, s.next, s.skip, s.music, s.volume})
                sum.add(n);
        }
        line = some(scenes.size(), "cut scene");
        return Error::success();
    }
    std::vector<Briefing> briefings;
    if (Error err = parseBriefings(data, briefings))
        return err;
    for (const Briefing &b : briefings)
        for (const std::string &text : {b.level, b.archive, b.background, b.palette})
            sum.add(text);
    line = some(briefings.size(), "briefing");
    return Error::success();
}

Error describeMusicList(const Bytes &data, std::string &line, Checksum &sum) {
    std::vector<MusicSequence> sequences;
    if (Error err = parseMusicSequences(data, sequences))
        return err;
    size_t cues = 0;
    for (const MusicSequence &s : sequences) {
        sum.add(s.number);
        for (const MusicSequence::Cue &cue : s.cues) {
            sum.add(cue.music);
            for (const int n : {int(cue.fromPart), cue.from, int(cue.toPart), cue.to})
                sum.add(n);
        }
        cues += s.cues.size();
    }
    line = some(sequences.size(), "sequence") + ", " + some(cues, "cue");
    return Error::success();
}

struct Kind {
    const char *name;
    Describe describe;
};

constexpr Kind kKinds[] = {
    {"bm", describeBitmap},
    {"pal", describePalette},
    {"cmp", describeColormap},
    {"fnt", describeFont<parseFont>},
    {"fme", describeStillSprite},
    {"wax", describeSprite},
    {"voc", describeSound},
    {"lev", describeLevel},
    {"o", describeObjects},
    {"inf", describeScript},
    {"gol", describeGoals},
    {"3do", describeModel},
    {"vue", describeVue},
    {"msg", describeMessages},
    {"lvl", describeLevelList},
    {"lst", describeList},
    {"txt", describeMusicList},
    {"delt", describeDelta},
    {"anim", describeAnimation},
    {"pltt", describePartialPalette},
    {"font", describeFont<parseMenuFont>},
    {"voic", describeSound},
    {"film", describeFilm},
    {"gmd", describeMusic},
};

const Kind *findKind(std::string_view name) {
    for (const Kind &kind : kKinds)
        if (name == kind.name)
            return &kind;
    return nullptr;
}

} // namespace

std::string kindOf(std::string_view name) {
    const size_t dot = name.rfind('.');
    return dot == std::string_view::npos ? "" : fs::toLower(name.substr(dot + 1));
}

bool isKnownKind(std::string_view kind) {
    return findKind(kind) != nullptr;
}

Error describeFile(std::string_view name, const std::vector<uint8_t> &data, std::string &line, Checksum &sum) {
    line.clear();
    const Kind *kind = findKind(kindOf(name));
    return kind ? kind->describe(data, line, sum) : Error::fail("a kind that isn't known");
}

} // namespace reluva::jedi
