// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The developers' mode the releases keep (GameInfo::developer): the code's
// box, F's frame rate, Ctrl's lists of the story's values, and the act a
// digit picks on the main menu. See
// docs/engines/awe/games/motoe/systems/developers.md.

#include "engines/awe/game/scene_page.h"

#include "engines/awe/game/story.h"

#include <cstdio>
#include <memory>
#include <string>

namespace reluva::awe {

bool ScenePage::developerKey(uint32_t key, bool ctrl) {
    const DeveloperMode *mode = _ctx.game ? &_ctx.game->developer : nullptr;
    if (!mode || !mode->code)
        return false;
    if (key == key::kF1 + 11) {
        // F12: the box the code is typed in (motoe.exe 0x4166ef).
        _yesNo = std::make_unique<YesNo>();
        _yesNo->text = interfaceText("code");
        _yesNo->kind = 3;
        draw();
        return true;
    }
    if (!_developer.on)
        return false;
    Developer &d = _developer;
    if (key == 'f') {
        // Before the game's own keys, Ctrl or not (0x41651f).
        d.fps = !d.fps;
        return true;
    }
    if (ctrl) {
        // The game's alone, but Orient Express's S goes on to its save
        // screen (0x416607; euts.exe 0x41948a).
        bool *list = key == 's'                    ? &d.texts
                     : key == 't'                  ? &d.numbers
                     : key == 'a'                  ? &d.animations
                     : key == 'c' && mode->oneList ? &d.conditions
                                                   : nullptr;
        if (list) {
            const bool was = *list;
            if (mode->oneList)
                d.numbers = d.texts = d.conditions = d.animations = false;
            *list = !was;
            return mode->oneList || key != 's';
        }
    }
    if (atMainMenu() && key < 128 && ((key >= '0' && key <= '9') || (key >= 'a' && key <= 'h'))) {
        // The act Play starts: a digit its number (0 the tenth), a to h its
        // letter (0x416725).
        const bool letters = _ctx.game->flow.actLetters;
        int major = 1;
        int minor = 1;
        if (!parseActName(_state.act, major, minor, letters))
            major = minor = 1;
        if (key <= '9')
            major = key == '0' ? 10 : int(key - '0');
        else if (letters)
            minor = int(key - 'a') + 1;
        _state.act = actName(major, minor);
    }
    return false;
}

void ScenePage::drawDeveloper() {
    // In fonts.txt's fourth style ("debug info") and fifth and sixth
    // colours ("debug text", "debug text with alpha"), as the game draws
    // them (motoe.exe 0x414e40; euts.exe 0x417be0).
    const DeveloperMode &mode = _ctx.game->developer;
    Developer &d = _developer;
    d.frames++;
    const auto &styles = _ctx.fonts->styles();
    const auto widthOf = [&](size_t font, const std::string &text) {
        return font < styles.size() ? styles[font].width(text) : 0;
    };
    const auto put = [&](size_t font, size_t colour, int x, int y, const std::string &text) {
        if (font < styles.size() && styles[font].font)
            _ctx.fonts->draw(_ctx.screen, styles[font], x, y, text, _ctx.fonts->colourAt(colour),
                             _ctx.fonts->alphaAt(colour));
    };
    const bool lists = d.numbers || d.texts || d.conditions || d.animations;
    if (d.fps && mode.fpsCentred)
        put(3, 4, (frameW() - widthOf(3, "100.00 fps")) / 2, 5, d.rate);
    else if (d.fps && !lists)
        put(3, 4, 5, 5, d.rate);
    // A row every 15 pixels from the top, a column 200 on past the foot.
    int x = 5;
    int y = 0;
    const auto row = [&](size_t colour, const std::string &text, int foot) {
        put(3, colour, x, y, text);
        if ((y += 15) >= foot)
            y = 0, x += 200;
    };
    if (d.numbers) {
        // Not the scenes' own (named by their files).
        for (const auto &[name, value] : _state.tags)
            if (name.find(_ctx.game->flow.scenes) == std::string::npos)
                row(4, name + " = " + std::to_string(value), 750);
    }
    if (d.texts)
        for (const auto &[name, text] : _state.texts)
            row(4, name + " = " + text, 590);
    if (d.conditions && _story) {
        // The act's conditions, those that hold in the faded colour
        // (euts.exe 0x425450).
        x = 5, y = 0;
        for (const auto &[clause, holds] : _story->conditions())
            row(holds ? 5 : 4, clause, 750);
    }
    if (d.animations) {
        // A column a character: its file's name, and under it the
        // animations playing, as wide as the name and 10 more.
        for (const Character &c : _characters) {
            if (!c.actor)
                continue;
            const std::string name = fileNameOf(c.name);
            put(3, 4, x, 10, name);
            int at = 25;
            for (const Animator::Slot &s : c.actor->animator().slots()) {
                put(3, 4, x, at, s.name);
                at += 15;
            }
            x += widthOf(3, name) + 10;
        }
    }
    // The build, across the top, while the frame rate isn't shown.
    if (!d.fps && mode.build)
        put(7, 12, (frameW() - widthOf(7, mode.build)) / 2, 5, mode.build);
}

} // namespace reluva::awe
