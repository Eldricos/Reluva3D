// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's Sounds page.

#include "engines/zero/pages/viewers.h"

#include "common/fs.h"
#include "common/log.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>

namespace reluva::zero {

SoundPage::SoundPage(ViewerContext &ctx) : Page(ctx) {
    std::vector<std::string> files = _ctx.catalog.files();
    files.push_back("Sound/common.bnk");
    for (const std::string &file : files) {
        const auto path = fs::findFile(_ctx.data, file);
        std::vector<Pack> packs;
        if (!path || findPacks(*path, packs))
            continue;
        for (Pack &pack : packs)
            if (pack.hasData && pack.kind != Pack::Kind::kFilms && !pack.items.empty())
                _packs.emplace_back(file, std::move(pack));
    }
}

void SoundPage::activate() {
    use2D();
    show();
}

void SoundPage::deactivate() {
    stop();
}

void SoundPage::stop() {
    _ctx.mixer.stop(_playing);
    _playing = audio::kNoSound;
}

void SoundPage::show() {
    stop();
    _item = 0;
    _info.clear();
    setTitle(_packs[_index].first);
}

void SoundPage::play() {
    stop();
    const Pack &pack = _packs[_index].second;
    auto sound = std::make_shared<audio::Sound>();
    if (Error err = loadPackSound(pack, pack.items[_item], *sound)) {
        _info = err.message;
        return;
    }
    char text[80];
    std::snprintf(text, sizeof text, "%d Hz, %s, %.2f s", sound->rate, sound->channels == 2 ? "stereo" : "mono",
                  double(sound->frames()) / double(sound->rate));
    _info = text;
    _playing = _ctx.mixer.play(std::move(sound), audio::SoundType::kEffects);
}

void SoundPage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown)
        return;
    const size_t last = _packs[_index].second.items.size() - 1;
    const size_t before = _item;
    if (ev.key == key::kUp)
        _item -= std::min<size_t>(_item, 1);
    else if (ev.key == key::kDown)
        _item = std::min(_item + 1, last);
    else if (ev.key == key::kSpace && _ctx.mixer.isPlaying(_playing))
        stop();
    else if (ev.key == key::kSpace || ev.key == key::kReturn)
        play();
    else
        Page::handleEvent(ev);
    if (_item != before)
        play();
}

void SoundPage::update(uint64_t) {
    std::fill(_ctx.screen.pixels.begin(), _ctx.screen.pixels.end(), uint8_t(0));
    const auto &[file, pack] = _packs[_index];
    char text[160];
    std::snprintf(text, sizeof text, "  (%zu/%zu)  %s 0x%08x, %zu sounds", _index + 1, _packs.size(),
                  pack.kind == Pack::Kind::kStream ? "stream" : "bank", unsigned(pack.name), pack.items.size());
    int y = 4;
    font::drawText(_ctx.screen, 4, y, file + text, {150, 200, 255});
    y += font::kLineHeight;
    font::drawText(_ctx.screen, 4, y, _info + (_ctx.mixer.isPlaying(_playing) ? "  (playing)" : ""), {230, 230, 230});
    y += font::kLineHeight * 2;
    const size_t rows = size_t((kScreenH - y) / font::kLineHeight);
    const size_t top = _item - std::min(_item, rows / 2);
    for (size_t i = top; i < std::min(top + rows, pack.items.size()); ++i) {
        const PackItem &item = pack.items[i];
        std::snprintf(text, sizeof text, "%5zu  0x%08x  %6d Hz  %7.2f s", i, unsigned(item.name), item.rate,
                      item.rate ? double(item.frames) / item.rate : 0.0);
        font::drawText(_ctx.screen, 4, y, text, i == _item ? Color{255, 255, 120} : Color{180, 180, 180});
        y += font::kLineHeight;
    }
    present();
}

} // namespace reluva::zero
