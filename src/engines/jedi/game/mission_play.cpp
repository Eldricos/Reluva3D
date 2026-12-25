// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_play.h"

#include "engines/jedi/menus/mission_menu.h"
#include "engines/jedi/world/renderer.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace reluva::jedi {

namespace {

// How often the clock ticks: the PC's timer counts to 8192 for each.
constexpr double kTicksPerMilli = 1193182.0 / 8192 / 1000;
// The original shows no frame before the display has refreshed twice since the last.
constexpr int kLeastTicks = 2;

// How often a player who dies goes on from a safe place.
constexpr int kLives = 3;

// Where the words are, and how long they stay by whether they matter (0x1b874).
constexpr int kWordsLeft = 4;
constexpr int kWordsTop = 10;
constexpr int kMostImportant = 1;
constexpr uint32_t kLongWords = 0x48d;
constexpr uint32_t kShortWords = 0x1b4;

template<typename Parse, typename Out>
Error read(const GameFiles &files, const char *name, Parse parse, Out &out) {
    std::vector<uint8_t> data;
    Error err = files.read(name, data);
    if (!err)
        err = parse(data, out);
    return err ? Error::fail(std::string(name) + ": " + err.message) : err;
}

PartialPalette colorsOf(const Scene &scene) {
    PartialPalette out;
    const auto &colors = scene.palette.colors();
    out.colors.assign(colors.begin(), colors.end());
    return out;
}

/** What the original shows behind its menu: the picture in greys (0x4ead8). */
std::vector<uint8_t> greysOf(const std::vector<uint8_t> &pixels, const Scene &scene) {
    constexpr int kBlack = 63; // up to white, 31 entries before it, in every palette of the game
    std::vector<uint8_t> out;
    out.reserve(pixels.size());
    for (const uint8_t pixel : pixels) {
        const Color c = scene.palette.colors()[pixel];
        // Of the 6 bits a colour has on the card.
        out.push_back(uint8_t(kBlack - ((c.r >> 4) + (c.g >> 3) + (c.b >> 4)) / 2));
    }
    return out;
}

} // namespace

Error MissionWords::open(const GameFiles &files) {
    if (Error err = read(files, "TEXT.MSG", parseMessages, _messages))
        return err;
    return read(files, "GLOWING.FNT", parseFont, _font);
}

// 0x1b874
void MissionWords::show(int number, uint32_t clock) {
    const auto message = std::ranges::find(_messages, number, &Message::number);
    if (message == _messages.end() || message->text.empty() ||
        message->priority > (_shown ? _shown->priority : kLeastPriority))
        return;
    _shown = &*message;
    _until = clock + (message->priority <= kMostImportant ? kLongWords : kShortWords);
}

// 0x4dc53
void MissionWords::draw(Surface &screen, uint32_t clock) {
    if (!_shown)
        return;
    int x = kWordsLeft;
    int y = kWordsTop;
    for (const char c : _shown->text) {
        if (c == '\n') {
            x = kWordsLeft;
            y += _font.height + _font.lineGap;
        } else if (c == ' ') {
            x += _font.blankWidth;
        } else if (const Font::Glyph *glyph = _font.find(c)) {
            for (int row = 0; row < _font.height && y + row < screen.h; ++row)
                for (int column = 0; column < glyph->w && x + column < screen.w; ++column)
                    if (const uint8_t pixel = glyph->pixels[size_t(row) * size_t(glyph->w) + size_t(column)])
                        screen.row(y + row)[x + column] = pixel;
            x += glyph->w + _font.gap;
        }
    }
    if (clock > _until)
        _shown = nullptr;
}

MissionPlay::MissionPlay(System &system, const GameFiles &files, MenuScreen &screen, audio::Mixer *mixer,
                         PlayerFiles &player)
    : _system(system), _files(files), _screen(screen), _player(player), _sounds(mixer, files) {
}

Error MissionPlay::run(const std::string &level, Difficulty difficulty, Outcome &outcome) {
    Scene scene;
    LevelScript script;
    if (Error err = loadMission(_files, level, int(difficulty) + 1, scene, script))
        return err;
    if (Error err = _words.open(_files))
        return err;
    _picture.create(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8);
    _controls.set(_player.settings);
    _sounds.setVolume(_player.settings.soundVolume);
    Mission mission(std::move(scene), script, *this);
    _sounds.listenFrom(mission.player().camera());
    takeScreen(mission.scene());
    outcome = play(mission);
    _system.setRelativeMouse(false);
    return Error::success();
}

// 0x10bd1
MissionPlay::Outcome MissionPlay::play(Mission &mission) {
    SceneRenderer renderer(mission.scene());
    int lives = kLives;
    uint64_t started = _screen.now(); // when the clock was at 0, had it never stood still
    while (true) {
        bool asksMenu = false;
        for (Event event; _screen.poll(event);) {
            _controls.handle(event);
            if (event.type != EventType::kKeyDown || event.repeat)
                continue;
            if (!mission.state().dead) {
                asksMenu |= event.key == key::kEscape;
            } else if (event.key == key::kEscape || event.key == key::kSpace) { // 0x2f010
                if (lives == 0 || !mission.player().startAgain())
                    return Outcome::kDied;
                --lives;
            }
        }
        if (_screen.left())
            return Outcome::kLeft;
        if (asksMenu) {
            const uint64_t opened = _screen.now();
            if (Outcome outcome{}; !askMenu(mission, outcome))
                return outcome;
            started += _screen.now() - opened;
        }

        const auto clock = uint32_t(double(_screen.now() - started) * kTicksPerMilli);
        if (clock < _clock + kLeastTicks) {
            _screen.wait();
            continue;
        }
        const int ticks = int(clock - _clock);
        _clock = clock;
        mission.run(_controls.take(), ticks);
        const Camera eyes = mission.player().camera();
        _sounds.listenFrom(eyes);
        renderer.draw(eyes, _picture);
        _words.draw(_picture, _clock);
        _screen.present(_picture.pixels);
    }
}

void MissionPlay::takeScreen(const Scene &scene) {
    _screen.useColors(colorsOf(scene));
    _screen.showPointer(false);
    _system.setRelativeMouse(true);
}

bool MissionPlay::askMenu(const Mission &mission, Outcome &outcome) {
    _sounds.pause(true);
    _system.setRelativeMouse(false);
    _screen.useColors();
    _screen.showPointer(true);
    _screen.setBackdrop(greysOf(_picture.pixels, mission.scene()));
    bool changed = false;
    const MissionWish wish = MissionMenu(_screen, mission.state().complete).ask(_player.settings, changed);
    _screen.setBackdrop({});
    if (changed) {
        if (const Error err = _player.writeSettings())
            _system.showError("Star Wars: Dark Forces", err.message + "\n\nThe settings may be lost.");
        _controls.set(_player.settings);
        _sounds.setVolume(_player.settings.soundVolume);
    }
    // What was let go of meanwhile went to the menu.
    _controls.release();
    if (_screen.left() || wish == MissionWish::kQuit)
        outcome = Outcome::kLeft;
    else if (wish == MissionWish::kFinish)
        outcome = Outcome::kDone;
    else if (wish == MissionWish::kAbort)
        outcome = Outcome::kGivenUp;
    else {
        takeScreen(mission.scene());
        _sounds.pause(false);
        return true;
    }
    return false;
}

} // namespace reluva::jedi
