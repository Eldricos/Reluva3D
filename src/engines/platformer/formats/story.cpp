// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/story.h"

#include "common/text.h"
#include "engines/platformer/formats/text_file.h"

#include <algorithm>
#include <cstdint>
#include <tuple>
#include <utility>

namespace reluva::platformer {

namespace {

const char *const kCueWords[] = {"sprite", "hide", "move", "pan", "slide", "type", "wait", "sound", "music", "turn"};

// The motion word a line begins, in brackets alone on its line; null for any other line.
const char *cueWord(const std::string &trimmed) {
    if (trimmed.size() < 3 || trimmed.front() != '[' || trimmed.back() != ']')
        return nullptr;
    for (const char *word : kCueWords) {
        const std::string w = word;
        if (trimmed.compare(1, w.size(), w) == 0 && (trimmed.size() == w.size() + 2 || trimmed[w.size() + 1] == ' '))
            return word;
    }
    return nullptr;
}

bool spriteName(const std::string &name) {
    return !name.empty() && name.size() <= 32 && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

bool placeNumber(const std::string &text, int &out) {
    return parseNumber(text, out, -kMaxStoryPlace, kMaxStoryPlace);
}

bool tickCount(const std::string &text, int &out) {
    return parseNumber(text, out, 1, kMaxStoryTicks);
}

// "in <ticks>" at words[at], or nothing there for at once.
bool takes(const std::vector<std::string> &words, size_t at, int &out) {
    out = 0;
    if (words.size() == at)
        return true;
    return words.size() == at + 2 && words[at] == "in" && tickCount(words[at + 1], out);
}

// A motion line's cue, `now` ticks into its page; what's wrong with it, or empty.
std::string parseCue(const std::string &word, const std::vector<std::string> &words, int now,
                     const std::vector<std::string> &placed, StoryCue &cue) {
    cue.at = now;
    const auto onPage = [&](const std::string &name) {
        return std::find(placed.begin(), placed.end(), name) != placed.end();
    };
    if (word == "sprite") {
        cue.kind = CueKind::kSprite;
        const bool flip = words.size() == 5 && words[4] == "flip";
        if ((words.size() != 4 && !flip) || !spriteName(words[0]) || !placeNumber(words[2], cue.x) ||
            !placeNumber(words[3], cue.y))
            return "a sprite is [sprite <name> <frame> <x> <y>], then flip to face left";
        cue.name = words[0];
        cue.flip = flip;
        for (const std::string &frame : text::split(words[1], ','))
            if (frame.empty())
                return "a sprite's frames are named with commas between them";
            else
                cue.frames.push_back(frame);
        return {};
    }
    if (word == "hide" || word == "move") {
        cue.kind = word == "hide" ? CueKind::kHide : CueKind::kMove;
        if (word == "hide" && words.size() != 1)
            return "a sprite is taken away by [hide <name>]";
        if (word == "move" && (words.size() < 4 || words[1] != "to" || !placeNumber(words[2], cue.x) ||
                               !placeNumber(words[3], cue.y) || !takes(words, 4, cue.ticks)))
            return "a move is [move <name> to <x> <y>], then in <ticks>";
        cue.name = words[0];
        if (!onPage(cue.name))
            return "no sprite " + cue.name + " is on the page before it";
        return {};
    }
    if (word == "pan") {
        cue.kind = CueKind::kPan;
        if (words.size() < 3 || words[0] != "to" || !placeNumber(words[1], cue.x) || !placeNumber(words[2], cue.y) ||
            !takes(words, 3, cue.ticks))
            return "a pan is [pan to <x> <y>], then in <ticks>";
        return {};
    }
    if (word == "slide") {
        cue.kind = CueKind::kSlide;
        const char *const sides[] = {"left", "right", "top", "bottom"};
        int side = -1;
        for (int i = 0; i < 4 && words.size() == 4; ++i)
            if (words[1] == sides[i])
                side = i;
        if (words.size() != 4 || words[0] != "from" || side < 0 || words[2] != "in" || !tickCount(words[3], cue.ticks))
            return "a slide is [slide from <left, right, top or bottom> in <ticks>]";
        cue.from = SlideFrom(side);
        return {};
    }
    if (word == "type") {
        cue.kind = CueKind::kType;
        cue.ticks = kStoryTypeTicks;
        if (words.size() > 1 || (words.size() == 1 && !tickCount(words[0], cue.ticks)))
            return "typing is [type], or [type <ticks a letter>]";
        return {};
    }
    if (word == "wait") {
        cue.kind = CueKind::kWait;
        if (words.size() != 1 || !tickCount(words[0], cue.ticks))
            return "a wait is [wait <ticks>]";
        if (cue.ticks > kMaxStoryTick - now)
            return text::format("a page's waits come to %d ticks at most", kMaxStoryTick);
        return {};
    }
    if (word == "sound") {
        cue.kind = CueKind::kSound;
        if (words.size() != 1)
            return "a sound is [sound <name>]";
        cue.name = words[0];
        return {};
    }
    if (word == "music") {
        cue.kind = CueKind::kMusic;
        if (words.size() > 1 || (words.size() == 1 && !plainFileName(words[0])))
            return "music is [music <file>], or [music] for none";
        cue.name = words.empty() ? std::string() : words[0];
        return {};
    }
    cue.kind = CueKind::kTurn;
    if (!words.empty())
        return "a page turns by itself at [turn]";
    return {};
}

// A value from `from` to `to`, `done` ticks of `of` along; there at once for none.
int along(int from, int to, int done, int of) {
    if (of <= 0 || done >= of)
        return to;
    return from + int((long long)(to - from) * std::max(done, 0) / of);
}

bool placeNamed(const std::string &name, PicturePlace &out) {
    const struct {
        const char *name;
        PicturePlace place;
    } kPlaces[] = {{"above", PicturePlace::kAbove},
                   {"left", PicturePlace::kLeft},
                   {"right", PicturePlace::kRight},
                   {"full", PicturePlace::kFull}};
    for (const auto &p : kPlaces)
        if (name == p.name) {
            out = p.place;
            return true;
        }
    return false;
}

// Blank lines at a page's ends aren't part of it: they only set the markup apart.
std::string trimmedLines(const std::vector<std::string> &lines) {
    size_t first = 0;
    size_t last = lines.size();
    while (first < last && text::trim(lines[first]).empty())
        ++first;
    while (last > first && text::trim(lines[last - 1]).empty())
        --last;
    std::string out;
    for (size_t i = first; i < last; ++i)
        out += (i > first ? "\n" : "") + lines[i];
    return out;
}

} // namespace

std::vector<StoryPage> parseStory(std::string_view text, std::vector<std::string> *problems, std::vector<int> *starts) {
    std::vector<StoryPage> pages;
    std::vector<int> begun;
    int start = 1;
    if (starts)
        starts->clear();
    StoryPage page;
    std::vector<std::string> lines;
    bool marked = false;             // the file has markup, so that its pages' ends are trimmed
    int now = 0;                     // ticks into the page the next motion line begins
    std::vector<std::string> placed; // the page's sprites so far, for its moves to name
    const auto finish = [&] {
        page.text = trimmedLines(lines);
        if (!page.text.empty() || !page.picture.empty() || !page.cues.empty()) {
            pages.push_back(page);
            begun.push_back(start);
        }
        page = {};
        lines.clear();
        now = 0;
        placed.clear();
    };
    int number = 0;
    for (std::string line : text::split(std::string(text), '\n')) {
        ++number;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::string trimmed = text::trim(line);
        if (trimmed == "[page]") {
            marked = true;
            finish();
            start = number;
            continue;
        }
        if (trimmed == "[picture]" || (trimmed.starts_with("[picture ") && trimmed.back() == ']')) {
            marked = true;
            std::vector<std::string> words;
            if (trimmed.size() > 10)
                splitWords(trimmed.substr(9, trimmed.size() - 10), words);
            PicturePlace where = PicturePlace::kAbove;
            if (words.empty() || words.size() > 2 || !plainFileName(words[0]) ||
                (words.size() == 2 && !placeNamed(words[1], where))) {
                if (problems)
                    problems->push_back(text::format("line %d: a picture is [picture <file>.png], then above, left, "
                                                     "right or full",
                                                     number));
                continue;
            }
            // A picture begins a page, unless nothing's on this one yet.
            if (!page.picture.empty() || !trimmedLines(lines).empty()) {
                finish();
                start = number;
            }
            page.picture = words[0];
            page.place = where;
            continue;
        }
        if (const char *word = cueWord(trimmed)) {
            const size_t length = std::char_traits<char>::length(word);
            std::vector<std::string> words;
            StoryCue cue;
            std::string wrong;
            if (!splitWords(trimmed.substr(length + 1, trimmed.size() - length - 2), words))
                wrong = "a quote isn't closed";
            else
                wrong = parseCue(word, words, now, placed, cue);
            // Shown as the text it was before these lines were markup, so that no older story loses a line.
            if (!wrong.empty()) {
                if (problems)
                    problems->push_back(text::format("line %d: ", number) + wrong + ", so it's shown as text");
                lines.push_back(line);
                continue;
            }
            marked = true;
            cue.line = number;
            if (cue.kind == CueKind::kWait)
                now += cue.ticks;
            if (cue.kind == CueKind::kSprite && std::find(placed.begin(), placed.end(), cue.name) == placed.end())
                placed.push_back(cue.name);
            page.cues.push_back(std::move(cue));
            continue;
        }
        lines.push_back(line);
    }
    if (!marked) {
        // As the game always read it, whole.
        if (text::trim(std::string(text)).empty())
            return {};
        if (starts)
            *starts = {1};
        // Its line breaks as the editor types them: \r\n as \n.
        std::string whole;
        whole.reserve(text.size());
        for (size_t at = 0; at < text.size(); ++at)
            if (!(text[at] == '\r' && at + 1 < text.size() && text[at + 1] == '\n'))
                whole += text[at];
        return {{{}, PicturePlace::kAbove, std::move(whole), {}}};
    }
    finish();
    if (starts)
        *starts = std::move(begun);
    return pages;
}

bool storyMarkupLine(std::string_view line) {
    const std::string t = text::trim(std::string(line));
    return t == "[page]" || t == "[picture]" || (t.starts_with("[picture ") && t.back() == ']') || cueWord(t);
}

StoryScene storyScene(const StoryPage &page, int ticks, int panX, int panY) {
    StoryScene scene;
    scene.panX = panX;
    scene.panY = panY;
    // Each sprite's frames, and the move it's on: from where, to where, from when, for how long.
    struct Moving {
        StorySprite shown;
        std::vector<std::string> frames;
        int placedAt = 0;
        int fromX = 0;
        int fromY = 0;
        int start = 0;
        int length = 0;
    };
    std::vector<Moving> sprites;
    const auto find = [&](const std::string &name) -> Moving * {
        for (Moving &m : sprites)
            if (m.shown.name == name)
                return &m;
        return nullptr;
    };
    const auto placeAt = [](const Moving &m, int t) {
        return std::pair{along(m.fromX, m.shown.x, t - m.start, m.length),
                         along(m.fromY, m.shown.y, t - m.start, m.length)};
    };
    int panFromX = panX;
    int panFromY = panY;
    int panStart = 0;
    int panLength = 0;
    bool typing = false;
    bool sliding = false;
    for (const StoryCue &cue : page.cues) {
        // The text isn't there till its typing begins, nor the picture till it slides in.
        if (cue.kind == CueKind::kType && !typing) {
            typing = true;
            scene.typed = 0;
        }
        if (cue.kind == CueKind::kSlide && !sliding) {
            sliding = true;
            scene.slideFrom = cue.from;
            scene.slideTicks = scene.slideLeft = cue.ticks;
        }
        if (cue.at > ticks)
            continue;
        switch (cue.kind) {
        case CueKind::kSprite: {
            Moving m;
            m.shown = {cue.name, {}, cue.x, cue.y, cue.flip};
            m.frames = cue.frames;
            m.placedAt = cue.at;
            m.fromX = cue.x;
            m.fromY = cue.y;
            if (Moving *was = find(cue.name))
                *was = std::move(m);
            else
                sprites.push_back(std::move(m));
            break;
        }
        case CueKind::kHide:
            std::erase_if(sprites, [&](const Moving &m) { return m.shown.name == cue.name; });
            break;
        case CueKind::kMove:
            if (Moving *m = find(cue.name)) {
                // From wherever its last move has it by now.
                std::tie(m->fromX, m->fromY) = placeAt(*m, cue.at);
                m->shown.x = cue.x;
                m->shown.y = cue.y;
                m->start = cue.at;
                m->length = cue.ticks;
            }
            break;
        case CueKind::kPan:
            panFromX = along(panFromX, scene.panX, cue.at - panStart, panLength);
            panFromY = along(panFromY, scene.panY, cue.at - panStart, panLength);
            scene.panX = cue.x;
            scene.panY = cue.y;
            panStart = cue.at;
            panLength = cue.ticks;
            break;
        case CueKind::kSlide:
            scene.slideFrom = cue.from;
            scene.slideTicks = cue.ticks;
            scene.slideLeft = std::max(0, cue.at + cue.ticks - ticks);
            break;
        case CueKind::kType:
            scene.typed = (ticks - cue.at) / std::max(1, cue.ticks);
            break;
        default:
            break;
        }
    }
    scene.panX = along(panFromX, scene.panX, ticks - panStart, panLength);
    scene.panY = along(panFromY, scene.panY, ticks - panStart, panLength);
    for (const Moving &m : sprites) {
        StorySprite shown = m.shown;
        std::tie(shown.x, shown.y) = placeAt(m, ticks);
        if (!m.frames.empty())
            shown.frame = m.frames[size_t((ticks - m.placedAt) / kStoryFrameTicks) % m.frames.size()];
        scene.sprites.push_back(std::move(shown));
    }
    return scene;
}

int storyEnd(const StoryPage &page, int letters) {
    int64_t end = 0;
    for (size_t i = 0; i < page.cues.size(); ++i) {
        const StoryCue &cue = page.cues[i];
        int64_t done = cue.at + (cue.kind == CueKind::kType ? int64_t(cue.ticks) * letters : cue.ticks);
        if (cue.kind == CueKind::kTurn)
            continue;
        // Cut short by the next line that does the same to the same: a sprite's, a pan, a slide, typing.
        for (size_t j = i + 1; j < page.cues.size(); ++j) {
            const StoryCue &next = page.cues[j];
            const bool sprite =
                cue.kind == CueKind::kMove && !next.name.empty() && next.name == cue.name &&
                (next.kind == CueKind::kMove || next.kind == CueKind::kSprite || next.kind == CueKind::kHide);
            if (sprite || (cue.kind != CueKind::kMove && cue.kind != CueKind::kWait && next.kind == cue.kind)) {
                done = std::min(done, int64_t(next.at));
                break;
            }
        }
        end = std::max(end, done);
    }
    return int(std::min(end, int64_t(kMaxStoryTick)));
}

int storyTurn(const StoryPage &page) {
    for (const StoryCue &cue : page.cues)
        if (cue.kind == CueKind::kTurn)
            return cue.at;
    return -1;
}

} // namespace reluva::platformer
