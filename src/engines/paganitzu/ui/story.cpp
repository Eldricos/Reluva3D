// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/story.h"

#include "audio/pc_speaker.h"
#include "engines/paganitzu/ui/title_look.h"

namespace reluva::paganitzu {

namespace {

constexpr int kReadingTicks = 547; // half a minute (0x495d)

/** Moves a logo there by so many pixels at a time; false once the player skips it. */
bool slideLogo(Scene &scene, const char *name, Point from, Point to, Point by) {
    constexpr int kStepUs = 1100; // about, on the PCs the game was made for
    constexpr int kStepAcrossUs = 2500;
    Console &console = scene.console();
    const Surface logo = scene.load(scene.art().opening, name);
    uint64_t next = console.clock();
    for (Point at = from; by.y ? at.y >= to.y : at.x >= to.x; at = {at.x + by.x, at.y + by.y}) {
        scene.put(logo, at);
        next += uint64_t(by.y ? kStepUs : kStepAcrossUs) * audio::kPcTimerClock / 1'000'000;
        console.waitForClock(next);
        if (console.isLeaving() || console.controls().take(Command::kBack))
            return false;
    }
    return true;
}

/** Shows a picture and all that's told over it; false once the player skips it. */
bool tell(Scene &scene, const StoryPicture &told) {
    constexpr int kGrain = 16;
    Console &console = scene.console();
    const Surface picture = scene.load(scene.art().opening, told.name);
    scene.appear(Reveal::kSpiral, picture, told.at);
    for (const int message : told.messages) {
        if (scene.screen().isCga()) {
            if (message != told.messages.front())
                scene.appear(Reveal::kScattered, picture, told.at);
            scene.screen().outlined(scene.art().messages.message(size_t(message)));
            if (console.isLeaving() || console.nextKey(kReadingTicks) == Console::Answer::kBack)
                return false;
            continue;
        }
        Painter &page = scene.page();
        page.clear();
        page.part(picture, told.onPage, told.at);
        page.outlined(scene.art().messages.message(size_t(message)));
        scene.showPage(told.turned, told.turnedAt, kGrain);
        if (console.isLeaving() || console.nextKey(kReadingTicks) == Console::Answer::kBack)
            return false;
    }
    return true;
}

} // namespace

// 0x05a5
void playStory(Scene &scene) {
    constexpr int kLogoX = 65;
    constexpr int kBottom = 190;
    constexpr int kRight = 319;
    constexpr int kLastLogoY = 130;
    const TitleLook &look = titleLook(scene.art().part);
    Console &console = scene.console();
    scene.screen().clear();
    console.setColors(Console::kOwnColors);
    console.setCgaColors(Console::CgaColors::kBright);
    if (slideLogo(scene, "P2APOEGA.PCC", {kLogoX, kBottom}, {kLogoX, 30}, {0, -1}) &&
        slideLogo(scene, "P2SOFEGA.PCC", {kLogoX, kBottom}, {kLogoX, 59}, {0, -1}) &&
        slideLogo(scene, "P2PROEGA.PCC", {kLogoX, kBottom}, {kLogoX, 90}, {0, -1}) &&
        slideLogo(scene, "P2PREEGA.PCC", {kRight, kLastLogoY}, {kLogoX, kLastLogoY}, {-3, 0}))
        scene.wait(1);
    console.controls().forget(); // the logos take every key, though only Escape does anything
    scene.wait(1);
    if (scene.art().part == 1) {
        scene.startAnew();
        scene.fadeIn();
    }
    for (const StoryPicture &told : look.story)
        if (!tell(scene, told))
            break;
    scene.startAnew();
}

} // namespace reluva::paganitzu
