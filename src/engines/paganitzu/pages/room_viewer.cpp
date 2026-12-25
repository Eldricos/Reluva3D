// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/pages/viewers.h"

#include "common/events.h"
#include "graphics/font.h"

namespace reluva::paganitzu {

RoomPage::RoomPage(const Part &part, const std::filesystem::path &dir) : _part(part.number) {
    std::vector<uint8_t> file;
    if (!readPartFile(part, dir, ".007", file) || _rooms.read(file))
        return;
    if (readPartFile(part, dir, ".012", file))
        readPictures(file, Display::kEga, _egaTiles);
    if (readPartFile(part, dir, ".013", file))
        readPictures(file, Display::kCga, _cgaTiles);
    for (size_t number = 0; number < _rooms.size(); ++number)
        if (_rooms.room(number))
            _numbers.push_back(number);
}

void RoomPage::handleKey(uint32_t key) {
    if (key == 'c')
        _display = _display == Display::kEga ? Display::kCga : Display::kEga;
    else if (key == 'n')
        _showsKinds = !_showsKinds;
}

void RoomPage::draw(Surface &screen) const {
    const size_t number = _numbers[_current];
    const Room &room = *_rooms.room(number);
    const Surface picture = drawRoom(_part, room, _display == Display::kEga ? _egaTiles : _cgaTiles);
    drawPicture(screen, picture, _display);
    if (_showsKinds) {
        constexpr int kSize = kCellSize * kViewerScale;
        const int left = (screen.w - kRoomColumns * kSize) / 2;
        const int top = (screen.h - kRoomRows * kSize) / 2;
        for (int cell = 0; cell < int(room.size()); ++cell)
            if (const int kind = room.at(size_t(cell)))
                font::drawText(screen, left + cell % kRoomColumns * kSize + 2, top + cell / kRoomColumns * kSize + 2,
                               std::to_string(kind), {255, 255, 255});
    }
    drawHeading(screen, "Room " + std::to_string(number));
    drawKeys(screen, "Left/Right: room  C: EGA or CGA  N: cells' numbers");
}

} // namespace reluva::paganitzu
