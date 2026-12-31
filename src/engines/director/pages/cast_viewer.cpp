// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/bitmap.h"
#include "engines/director/formats/field.h"
#include "engines/director/formats/sound.h"
#include "engines/director/pages/viewers.h"

#include <utility>

namespace reluva::director {

namespace {

constexpr uint64_t kLoopFrameMillis = 1000 / 15; // the boards' tempo

} // namespace

CastPage::CastPage(std::vector<std::filesystem::path> files, audio::Mixer *mixer)
    : _files(std::move(files)), _mixer(mixer) {
}

size_t CastPage::open(size_t file) {
    clear();
    _file = file;
    _heading = _files[file].filename().string();
    if (Error err = _cast.open(_files[file])) {
        _heading += " " + err.message;
        return 0;
    }
    _painter = std::make_unique<Painter>([this](MemberRef what, const Cast * /*own*/) {
        const Member *member = what.cast == -1 ? _cast.find(what.member) : nullptr;
        return member ? Movie::Found{&_cast, member} : Movie::Found{};
    });
    return _cast.members().size();
}

void CastPage::clear() {
    leave();
    _picture = {};
    _loop = {};
    _sound.reset();
    _text.set({});
}

void CastPage::select(size_t index) {
    clear();
    const Member &member = _cast.members()[index];
    _heading = _files[_file].filename().string() + "  " + std::to_string(member.number) + "  " + kindName(member.kind) +
               "  " + member.name;
    if (Error err = show(member))
        _heading += "  " + err.message;
    if (member.script)
        _heading += "  script " + std::to_string(member.script);
    _begin = true;
}

Error CastPage::show(const Member &member) {
    if (member.kind == MemberKind::kBitmap) {
        Bitmap bitmap;
        if (Error err = readBitmap(member.details, _cast.media(member, "BITD"), bitmap))
            return err;
        if (!toFullColor(bitmap, _picture))
            return Error::fail("has a palette that isn't known");
        _heading += "  " + std::to_string(bitmap.width) + "x" + std::to_string(bitmap.height) + ", " +
                    std::to_string(bitmap.depth) + " bits";
    } else if (member.kind == MemberKind::kFilmLoop) {
        if (Error err = _loop.read(_cast.media(member, "SCVW")))
            return err;
        _heading += "  " + std::to_string(_loop.frames().size()) + " frames";
    } else if (member.kind == MemberKind::kField) {
        Field field;
        if (Error err = readField(_cast.media(member, "STXT"), field))
            return err;
        _text.set({field.text});
    } else if (member.kind == MemberKind::kSound) {
        auto sound = std::make_shared<audio::Sound>();
        if (Error err = readSound(_cast.media(member, "sndH"), _cast.media(member, "sndS"), *sound))
            return err;
        _heading += "  " + std::to_string(sound->rate) + " Hz, " + std::to_string(sound->sourceBits) + " bits";
        _sound = std::move(sound);
    } else if (member.kind == MemberKind::kDigitalVideo) {
        _heading += "  is " + member.outside;
    }
    return Error::success();
}

void CastPage::handleKey(uint32_t key) {
    if (key == key::kSpace)
        _begin = true;
}

void CastPage::leave() {
    if (_mixer && _playing != audio::kNoSound)
        _mixer->stop(_playing);
    _playing = audio::kNoSound;
}

void CastPage::draw(Surface &screen, uint64_t now) {
    if (_begin) {
        leave();
        _began = now;
        if (_mixer && _sound)
            _playing = _mixer->play(_sound, audio::SoundType::kEffects);
        _begin = false;
    }
    if (!_loop.frames().empty()) {
        // Its places are the stage's.
        const size_t frame = size_t((now - _began) / kLoopFrameMillis) % _loop.frames().size();
        _picture.create(kViewerWidth, kViewerHeight - 2 * kHeadingHeight, PixelFormat::kRGBA32);
        outline(_painter->paint(_loop.frames()[frame], {}, _picture), _picture);
    }
    drawPicture(screen, _picture);
    _text.draw(screen);
    drawHeading(screen, _heading);
    drawKeys(screen, "Left/Right: member  Enter: next file  Space: play again");
}

} // namespace reluva::director
