// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/help.h"

#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/text.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace reluva::keen::galaxy {

namespace {

// Reads one; nothing if the file hasn't got it.
std::vector<TextPage> readText(const Game &game, size_t chunk) {
    std::vector<TextPage> pages;
    if (const Extra *extra = game.extra(chunk); !extra || layOutText(extra->bytes, game.data.graphics, pages))
        pages.clear();
    return pages;
}

// Shows it bit by bit where its pictures take their time (0x9216).
void showPage(Game &game, const TextPage &page, const std::string &number) {
    // It comes out in the frame's dark grey.
    constexpr uint8_t kNumberLetters = 8;
    const auto draw = [&](size_t parts) {
        const size_t frame = game.data.program.layout().frame;
        game.page.draw(drawPage(page, game.data.graphics, frame, !number.empty(), parts), 0, 0);
    };
    auto image = page.images.begin();
    for (size_t i = 0; i < page.order.size(); ++i) {
        if (page.order[i] != TextPage::Part::kImage)
            continue;
        if (const int ticks = (image++)->ticks) {
            draw(i);
            game.console.show(game.page);
            game.console.frames(ticks + 1);
        }
    }
    draw(page.order.size());
    Canvas canvas(game.console, game.data.graphics, game.page);
    canvas.setColor(kNumberLetters);
    canvas.write(0xda, 0xba, number);
    canvas.show();
}

// The text chosen; none to leave.
std::optional<size_t> chooseText(Game &game) {
    constexpr size_t kHeading = 6;
    constexpr int kHandLeft = 0x30;
    constexpr int kHandTop = 0x30;
    constexpr int kApart = 0x18;
    const size_t frame = game.data.program.layout().frame;
    Console &console = game.console;
    Canvas canvas(console, game.data.graphics, game.page);
    console.forgetKeys();
    while (true) {
        game.page.fill(0, 0, Page::kWidth, Page::kHeight, kPageColor);
        canvas.picture(frame, 0, 0);
        canvas.picture(frame + 1, 0, 8);
        canvas.picture(frame + 2, 0x138, 8);
        canvas.picture(frame + 4, 8, 0xc0);
        canvas.picture(kHeading, 0x60, 8);
        canvas.picture(game.episode.screens.helpHand, kHandLeft, kHandTop + int(game.helpLine) * kApart);
        canvas.show();
        console.untilKey();
        const uint8_t key = console.key();
        console.forgetKeys();
        if (key == scan::kUp && game.helpLine > 0)
            --game.helpLine;
        else if (key == scan::kDown && game.helpLine + 1 < game.episode.helpTexts.size())
            ++game.helpLine;
        else if (key == scan::kEscape)
            return std::nullopt;
        else if (key == scan::kEnter || key == console.keyChoice().jump || key == console.keyChoice().pogo)
            return game.episode.helpTexts[game.helpLine];
    }
}

void readPages(Game &game, const std::vector<TextPage> &pages) {
    Console &console = game.console;
    for (size_t at = 0; at < pages.size();) {
        showPage(game, pages[at],
                 game.words(game.episode.words.page) + std::to_string(at + 1) + game.words(game.episode.words.of) +
                     std::to_string(pages.size()));
        console.untilKey();
        const uint8_t key = console.key();
        console.forgetKeys();
        switch (key) {
        case scan::kUp:
        case scan::kPageUp:
        case scan::kLeft:
            at -= at > 0;
            break;
        case scan::kDown:
        case scan::kPageDown:
        case scan::kRight:
            at += at + 1 < pages.size();
            break;
        case scan::kEscape:
            return;
        default:
            break;
        }
    }
}

} // namespace

void showHelp(Game &game) {
    game.page.setPan(0, 0);
    if (game.episode.screens.helpSong >= 0)
        game.console.startSong(game.data.program.levelSong(game.episode.screens.helpSong));
    while (const auto text = chooseText(game))
        readPages(game, readText(game, *text));
    game.console.stopSong();
}

void showEnding(Game &game) {
    constexpr int kKeyFrames = 0x46;
    const Screens &screens = game.episode.screens;
    Console &console = game.console;
    game.page.setPan(0, 0);
    console.startSong(game.data.program.levelSong(screens.endingSong));
    Canvas canvas(console, game.data.graphics, game.page);
    for (const TextPage &page : readText(game, game.episode.endingText(game))) {
        console.setLight(Light::kNormal);
        showPage(game, page, "");
        console.forgetKeys();
        for (int frame = 0; !console.key(); ++frame) {
            if (frame % kKeyFrames == 0) {
                canvas.picture(screens.endingKey + size_t(frame / kKeyFrames % 2), 0x12a, 0xb8);
                canvas.show();
            }
            console.frames(1);
        }
    }
    console.forgetKeys();
    console.stopSong();
}

} // namespace reluva::keen::galaxy
