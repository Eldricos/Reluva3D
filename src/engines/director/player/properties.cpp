// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The properties scripts ask for and set: the player's, sprites' and members'.

#include "engines/director/formats/palette.h"
#include "engines/director/player/numbers.h"
#include "engines/director/player/player.h"

#include <algorithm>

namespace reluva::director {

namespace {

constexpr int kLoudest = 7; // of `the soundLevel`

} // namespace

bool Player::get(const Value &of, const std::string &property, Value &out) {
    if (of.isVoid())
        return getOwn(property, out);
    if (const auto *sprite = of.as<SpriteRef>())
        return getSprite(sprite->channel, property, out);
    if (const auto *member = of.as<MemberRef>())
        return getMember(*member, property, out);
    return false;
}

bool Player::set(const Value &of, const std::string &property, const Value &value) {
    if (const auto *sprite = of.as<SpriteRef>())
        return setSprite(sprite->channel, property, value);
    if (const auto *member = of.as<MemberRef>())
        return setMember(*member, property, value);
    if (!of.isVoid() || property != "soundlevel")
        return false;
    _soundLevel = std::clamp(value.number(), 0, kLoudest);
    if (_setup.mixer)
        _setup.mixer->setMasterVolume(_setup.masterVolume * _soundLevel / kLoudest);
    return true;
}

bool Player::getOwn(const std::string &property, Value &out) {
    if (property == "ticks") {
        // 60 to a second.
        out = int32_t(uint32_t(_sys.getMillis() * 60 / 1000));
    } else if (property == "frame") {
        out = _score->frame();
    } else if (property == "framelabel") {
        out = std::string();
        for (const Label &label : movie().labels())
            if (label.frame == _score->frame())
                out = label.name;
    } else if (property == "mousedown") {
        out = _mouseDown;
    } else if (property == "mouseup") {
        out = !_mouseDown;
    } else if (property == "mouseh") {
        out = _mouse.x;
    } else if (property == "mousev") {
        out = _mouse.y;
    } else if (property == "clickon") {
        out = _clickOn;
    } else if (property == "clickloc") {
        out = StagePoint{_clickedAt.x, _clickedAt.y};
    } else if (property == "freebytes") {
        constexpr int32_t kPlenty = 64 << 20;
        out = kPlenty;
    } else if (property == "soundlevel") {
        out = _soundLevel;
    } else {
        return false;
    }
    return true;
}

bool Player::getSprite(int channel, const std::string &property, Value &out) {
    const LiveSprite *live = _score->sprite(channel);
    if (!live) {
        _lingo.fail("there's no sprite " + std::to_string(channel));
        return true;
    }
    const Sprite &sprite = live->sprite;
    if (property == "castnum")
        out = sprite.empty() ? 0 : toNumber(sprite.what);
    else if (property == "member")
        out = sprite.what;
    else if (property == "membernum")
        out = sprite.what.member;
    else if (property == "castlibnum")
        out = sprite.what.cast;
    else if (property == "loch")
        out = sprite.x;
    else if (property == "locv")
        out = sprite.y;
    else if (property == "loc")
        out = StagePoint{sprite.x, sprite.y};
    else if (property == "visible")
        out = live->visible;
    else
        return false;
    return true;
}

bool Player::setSprite(int channel, const std::string &property, const Value &value) {
    const uint64_t now = _sys.getMillis();
    if (!_score->sprite(channel)) {
        _lingo.fail("there's no sprite " + std::to_string(channel));
    } else if (property == "member") {
        const auto *member = value.as<MemberRef>();
        _score->setMember(channel, member ? *member : fromNumber(value.number()), now);
    } else if (property == "loch") {
        _score->setX(channel, value.number());
    } else if (property == "locv") {
        _score->setY(channel, value.number());
    } else if (property == "loc") {
        const auto *point = value.as<StagePoint>();
        if (!point) {
            _lingo.fail("a sprite is put at what is no point");
            return true;
        }
        _score->setX(channel, point->x);
        _score->setY(channel, point->y);
    } else if (property == "visible") {
        _score->setVisible(channel, value.isTrue());
    } else {
        return false;
    }
    return true;
}

bool Player::getMember(MemberRef what, const std::string &property, Value &out) {
    if (property == "number") {
        out = toNumber(what);
        return true;
    }
    if (property == "membernum") {
        out = what.member;
        return true;
    }
    if (property == "castlibnum") {
        out = what.cast;
        return true;
    }
    const Movie::Found found = movie().find(what);
    if (!found.member) {
        _lingo.fail("there's no " + Value(what).text());
        return true;
    }
    if (property == "name") {
        out = found.member->name;
    } else if (property == "text" && found.member->kind == MemberKind::kField) {
        out = _score->painter().field(found).text;
    } else if (found.member->kind == MemberKind::kBitmap && (property == "picture" || property == "regpoint")) {
        const Picture &picture = _score->painter().pictures().get(found);
        if (property == "picture")
            out = PictureValue(std::make_shared<Surface>(picture.pixels));
        else
            out = StagePoint{picture.registrationX, picture.registrationY};
    } else if (found.member->kind == MemberKind::kFilmLoop && property == "regpoint") {
        const LoopArea size = _score->painter().ownSize(what);
        out = StagePoint{size.width / 2, size.height / 2};
    } else {
        return false;
    }
    return true;
}

bool Player::setMember(MemberRef what, const std::string &property, const Value &value) {
    const Movie::Found found = movie().find(what);
    if (!found.member) {
        _lingo.fail("there's no " + Value(what).text());
        return true;
    }
    if (found.member->kind == MemberKind::kField && property == "text") {
        Field &field = _score->painter().field(found);
        field.text = value.text();
        // All of the new text looks as the first of the old one did.
        if (field.styles.size() > 1)
            field.styles.resize(1);
    } else if (found.member->kind == MemberKind::kField && property == "forecolor") {
        constexpr int kMoviePalette = -101;
        for (TextStyle &style : _score->painter().field(found).styles)
            style.color = (*builtInPalette(kMoviePalette))[size_t(uint8_t(value.number()))];
    } else if (found.member->kind == MemberKind::kBitmap && property == "picture") {
        const auto *picture = value.as<PictureValue>();
        if (!picture)
            _lingo.fail("a member is given what is no picture");
        else
            _score->painter().pictures().set(found, **picture);
    } else {
        return false;
    }
    return true;
}

} // namespace reluva::director
