// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/sprite_table.h"

#include "common/text.h"
#include "engines/stlegacy/formats/odf.h"

namespace reluva::stlegacy {

namespace {

// The C library's isspace in its "C" locale.
bool isCSpace(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

bool startsWithIgnoreCase(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && text::equalsIgnoreCase(s.substr(0, prefix.size()), prefix);
}

// The file's lines, and the parser's place in them: a line, and a place
// in it from which words are read.
class Reader {
public:
    explicit Reader(std::string_view text) {
        size_t start = 0;
        while (start < text.size()) {
            size_t end = text.find('\n', start);
            if (end == std::string_view::npos)
                end = text.size();
            std::string_view line = text.substr(start, end - start);
            if (!line.empty() && line.back() == '\r')
                line.remove_suffix(1);
            _lines.push_back(line);
            start = end + 1;
        }
    }

    // The next line that isn't a comment, its leading blanks passed
    // (0x590100); false at the file's end.
    bool nextLine() {
        while (++_line < int(_lines.size())) {
            _rest = _lines[size_t(_line)];
            while (!_rest.empty() && isCSpace(_rest.front()))
                _rest.remove_prefix(1);
            if (_rest.empty() || _rest.front() != '#')
                return true;
        }
        _rest = {};
        return false;
    }

    // Blanks, then up to white space or '=', the character that ended it
    // passed too (0x590050).
    std::string_view word() {
        _wordStart = _rest;
        while (!_rest.empty() && isCSpace(_rest.front()))
            _rest.remove_prefix(1);
        size_t n = 0;
        while (n < _rest.size() && !isCSpace(_rest[n]) && _rest[n] != '=')
            ++n;
        const std::string_view out = _rest.substr(0, n);
        _rest.remove_prefix(n < _rest.size() ? n + 1 : n);
        return out;
    }

    // Back to where the last word started (0x590040).
    void unread() { _rest = _wordStart; }

    std::string_view rest() const { return _rest; }
    bool lineEmpty() const { return _rest.empty(); }
    int lineNumber() const { return _line + 1; }

private:
    std::vector<std::string_view> _lines;
    int _line = -1;
    std::string_view _rest;
    std::string_view _wordStart;
};

// "(%f,%f)" and "(%f,%f,%f)" (0x5901c0, 0x590200).
int parenReals(std::string_view word, float *out, int count) {
    if (word.empty() || word.front() != '(')
        return 0;
    return odfReals(word.substr(1), out, count, true);
}

struct ChannelName {
    const char *name;
    SpriteChannel channel;
};

const ChannelName kChannels[] = {
    {"draw", SpriteChannel::kDraw},        {"intensity", SpriteChannel::kIntensity},
    {"color", SpriteChannel::kColor},      {"sprite_color", SpriteChannel::kSpriteColor},
    {"offset", SpriteChannel::kOffset},    {"u_offset", SpriteChannel::kUOffset},
    {"v_offset", SpriteChannel::kVOffset}, {"width", SpriteChannel::kWidth},
    {"texture", SpriteChannel::kTexture},
};

const char *const kInterpolations[] = {"step", "linear", "tiled_linear", "blend", "exponential"};

// The settings 0x58c090 knows; any other it warns of.
const char *const kEmitterSettings[] = {
    "type",         "sprite",       "pixel",          "expansion_rate", "firing_period",      "velocity",
    "lifespan",     "cloud_radius", "particle_count", "spread_angle",   "min_start_distance", "max_start_distance",
    "max_particles"};

// Those 0x58bae0 refuses a second of.
const char *const kDecalOnce[] = {"basetexture",    "sparkanimation", "fireanimation1",
                                  "fireanimation2", "firetexture1",   "firetexture2"};

class Parser {
public:
    Parser(std::string_view text, SpriteTable &out) : _in(text), _out(out) {}

    Error run() {
        if (!_in.nextLine())
            return Error::success(); // the program reads an empty file as an empty table
        if (!startsWithIgnoreCase(_in.rest(), "sprite_table"))
            return Error::fail("not a sprite table: its first line isn't sprite_table");
        while (_in.nextLine()) {
            if (startsWithIgnoreCase(_in.rest(), "@include")) {
                include();
                continue;
            }
            line();
        }
        return Error::success();
    }

private:
    void problem(const std::string &message) { _out.problems.push_back({_in.lineNumber(), message}); }

    void add(SpriteItem::Kind kind, size_t index) { _out.order.push_back({kind, index}); }

    // strtok's second word, by blanks and LF (0x590511).
    void include() {
        std::string_view rest = _in.rest();
        size_t i = 0;
        const auto delimiter = [](char c) { return c == ' ' || c == '\t' || c == '\n'; };
        while (i < rest.size() && !delimiter(rest[i]))
            ++i;
        while (i < rest.size() && delimiter(rest[i]))
            ++i;
        size_t end = i;
        while (end < rest.size() && !delimiter(rest[end]))
            ++end;
        if (end == i) {
            problem("@include names no file");
            return;
        }
        _out.includes.emplace_back(rest.substr(i, end - i));
        add(SpriteItem::Kind::kInclude, _out.includes.size() - 1);
    }

    void line() {
        const std::string_view first = _in.word();
        if (first.empty())
            return;
        if (startsWithIgnoreCase(first, "@animation"))
            animation();
        else if (startsWithIgnoreCase(first, "@decalmaterial"))
            block(_out.decals, SpriteItem::Kind::kDecal, "@end");
        else if (startsWithIgnoreCase(first, "@sprite_node"))
            node();
        else if (startsWithIgnoreCase(first, "@emitter"))
            block(_out.emitters, SpriteItem::Kind::kEmitter, "@end_emitter");
        else if (startsWithIgnoreCase(first, "@referenceWidth"))
            _referenceWidth = odfInteger(_in.word());
        else if (startsWithIgnoreCase(first, "@referenceHeight"))
            _referenceHeight = odfInteger(_in.word());
        else if (startsWithIgnoreCase(first, "@reference"))
            _referenceWidth = _referenceHeight = odfInteger(_in.word());
        else if (startsWithIgnoreCase(first, "@tmate")) // 0x58deee compares six characters
            _material = std::string(_in.word());
        else if (startsWithIgnoreCase(first, "@skip"))
            return; // a colour key, or off: nothing a sprite keeps
        else {
            _in.unread();
            sprite();
        }
    }

    void sprite() {
        Sprite s;
        s.line = _in.lineNumber();
        s.referenceWidth = _referenceWidth;
        s.referenceHeight = _referenceHeight;
        s.material = _material;
        std::string_view fields[6];
        for (std::string_view &f : fields) {
            f = _in.word();
            s.fields += !f.empty();
        }
        s.name = std::string(fields[0]);
        s.texture = std::string(fields[1]);
        s.u = odfInteger(fields[2]);
        s.v = odfInteger(fields[3]);
        s.width = odfInteger(fields[4]);
        s.height = odfInteger(fields[5]);
        // Options: anything else is passed over.
        for (std::string_view w = _in.word(); !w.empty(); w = _in.word()) {
            if (text::equalsIgnoreCase(w, "@cursor"))
                s.flags |= Sprite::kCursor;
            else if (startsWithIgnoreCase(w, "@anim"))
                s.animations.emplace_back(_in.word());
            else if (startsWithIgnoreCase(w, "@effect"))
                s.effect = std::string(_in.word());
            else if (startsWithIgnoreCase(w, "@origin")) {
                float xy[2] = {};
                parenReals(_in.word(), xy, 2);
                s.flags |= Sprite::kOrigin;
                s.originX = xy[0];
                s.originY = xy[1];
            } else if (text::equalsIgnoreCase(w, "@tile_u"))
                s.flags |= Sprite::kTileU;
            else if (text::equalsIgnoreCase(w, "@tile_v"))
                s.flags |= Sprite::kTileV;
            else if (text::equalsIgnoreCase(w, "@snap_to_pixel"))
                s.flags |= Sprite::kSnapToPixel;
            else if (text::equalsIgnoreCase(w, "@overbright"))
                s.flags |= Sprite::kOverbright;
        }
        if (s.fields < 6)
            problem("sprite " + s.name + " has " + std::to_string(s.fields) + " of its six fields");
        _out.sprites.push_back(std::move(s));
        add(SpriteItem::Kind::kSprite, _out.sprites.size() - 1);
    }

    void animation() {
        SpriteAnimation a;
        a.line = _in.lineNumber();
        a.name = std::string(_in.word());
        if (!_in.nextLine()) {
            problem("animation " + a.name + " has no channel line");
            return;
        }
        const std::string_view channel = _in.word();
        a.keyCount = odfInteger(_in.word());
        if (a.keyCount < 2) {
            problem("animation " + a.name + " has fewer than two keys");
            return;
        }
        a.length = odfReal(_in.word());
        bool known = false;
        for (const ChannelName &c : kChannels)
            if (text::equalsIgnoreCase(channel, c.name)) {
                a.channel = c.channel;
                known = true;
            }
        if (!known) {
            problem("animation " + a.name + " changes " + std::string(channel) + ", which isn't a channel");
            return;
        }
        a.interpolation = std::string(_in.word());
        known = false;
        for (const char *i : kInterpolations)
            known |= text::equalsIgnoreCase(a.interpolation, i);
        if (!known) {
            problem("animation " + a.name + " has an interpolation that isn't one");
            return;
        }
        if (text::equalsIgnoreCase(a.interpolation, "exponential"))
            a.rate = odfReal(_in.word());
        for (;;) {
            if (!_in.nextLine()) {
                problem("animation " + a.name + " has no @keyframes");
                return;
            }
            const std::string_view w = _in.word();
            if (startsWithIgnoreCase(w, "@keyframes"))
                break;
            if (text::equalsIgnoreCase(w, "@auto")) {
                a.autoKeys = std::string(_in.word());
                bool pattern = false;
                for (const char *p : {"square", "row", "column", "scalar"})
                    pattern |= text::equalsIgnoreCase(a.autoKeys, p);
                if (!pattern) {
                    problem("animation " + a.name + " has an @auto pattern that isn't one");
                    return;
                }
            } else if (text::equalsIgnoreCase(w, "@noloop")) {
                a.noLoop = true;
            } else if (text::equalsIgnoreCase(w, "@realtime")) {
                a.realTime = true;
            } else if (text::equalsIgnoreCase(w, "@textureaddress")) {
                a.textureAddress = std::string(_in.word());
            }
        }
        if (a.autoKeys.empty() && spriteKeyKind(a.channel) != SpriteKeyKind::kNone && !keys(a))
            return;
        _out.animations.push_back(std::move(a));
        add(SpriteItem::Kind::kAnimation, _out.animations.size() - 1);
    }

    // One line a key, comments passed over and blank lines read as keys of 0 (0x58d4e0).
    bool keys(SpriteAnimation &a) {
        const SpriteKeyKind kind = spriteKeyKind(a.channel);
        for (int k = 0; k < a.keyCount; ++k) {
            if (!_in.nextLine()) {
                problem("animation " + a.name + " ends before its keys do");
                return false;
            }
            a.blankKeys += _in.lineEmpty();
            SpriteKey key;
            if (a.length != 0)
                key.time = odfReal(_in.word());
            switch (kind) {
            case SpriteKeyKind::kSwitch:
                key.value.push_back(odfInteger(_in.word()) != 0 ? 1.0f : 0.0f);
                break;
            case SpriteKeyKind::kColor: {
                float rgb[3] = {};
                parenReals(_in.word(), rgb, 3);
                key.value.assign(rgb, rgb + 3);
                break;
            }
            case SpriteKeyKind::kPoint: {
                const int32_t x = odfInteger(_in.word());
                key.value = {float(x), float(odfInteger(_in.word()))};
                break;
            }
            case SpriteKeyKind::kReal:
                key.value.push_back(odfReal(_in.word()));
                break;
            case SpriteKeyKind::kNone:
                break;
            }
            a.keys.push_back(std::move(key));
        }
        return true;
    }

    void node() {
        SpriteNode n;
        n.line = _in.lineNumber();
        n.name = std::string(_in.word());
        n.sprite = std::string(_in.word());
        n.animation = std::string(_in.word());
        parenReals(_in.word(), n.size, 2);
        parenReals(_in.word(), n.color, 3);
        n.kind = std::string(_in.word());
        _out.nodes.push_back(std::move(n));
        add(SpriteItem::Kind::kNode, _out.nodes.size() - 1);
    }

    void block(std::vector<SpriteBlock> &list, SpriteItem::Kind kind, std::string_view end) {
        SpriteBlock b;
        b.line = _in.lineNumber();
        b.name = std::string(_in.word());
        while (_in.nextLine()) {
            const std::string_view key = _in.word();
            if (text::equalsIgnoreCase(key, end)) {
                b.ended = true;
                break;
            }
            if (key.empty())
                continue;
            const std::string value(_in.word());
            if (kind == SpriteItem::Kind::kEmitter) {
                bool known = false;
                for (const char *k : kEmitterSettings)
                    known |= text::equalsIgnoreCase(key, k);
                if (!known)
                    problem("emitter " + b.name + " has a setting the program doesn't know: " + std::string(key));
            } else {
                for (const char *k : kDecalOnce)
                    if (text::equalsIgnoreCase(key, k))
                        for (const auto &[had, v] : b.settings)
                            if (text::equalsIgnoreCase(had, k))
                                problem("decal material " + b.name + " has a second " + k);
            }
            b.settings.emplace_back(std::string(key), value);
        }
        if (!b.ended)
            problem(std::string(kind == SpriteItem::Kind::kEmitter ? "emitter " : "decal material ") + b.name +
                    " has no " + std::string(end));
        list.push_back(std::move(b));
        add(kind, list.size() - 1);
    }

    Reader _in;
    SpriteTable &_out;
    int32_t _referenceWidth = 0;
    int32_t _referenceHeight = 0;
    std::string _material = "default";
};

} // namespace

SpriteKeyKind spriteKeyKind(SpriteChannel channel) {
    switch (channel) {
    case SpriteChannel::kDraw:
        return SpriteKeyKind::kSwitch;
    case SpriteChannel::kColor:
    case SpriteChannel::kSpriteColor:
        return SpriteKeyKind::kColor;
    case SpriteChannel::kOffset:
        return SpriteKeyKind::kPoint;
    case SpriteChannel::kIntensity:
    case SpriteChannel::kUOffset:
    case SpriteChannel::kVOffset:
    case SpriteChannel::kWidth:
        return SpriteKeyKind::kReal;
    case SpriteChannel::kTexture:
        return SpriteKeyKind::kNone;
    }
    return SpriteKeyKind::kNone;
}

const char *spriteChannelName(SpriteChannel channel) {
    for (const ChannelName &c : kChannels)
        if (c.channel == channel)
            return c.name;
    return "";
}

Error parseSpriteTable(std::string_view text, SpriteTable &out) {
    out = SpriteTable();
    return Parser(text, out).run();
}

} // namespace reluva::stlegacy
