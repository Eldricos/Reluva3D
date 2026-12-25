// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/ui/stage.h"

#include "common/text.h"

namespace reluva::familyfeud {

Key Stage::key(Asked asked, std::optional<TuneId> music) {
    while (true) {
        const Key key = rawKey(asked);
        if (key != kSoundKey || left())
            return key;
        _sound = !_sound;
        if (music && _sound)
            play(*music);
        else if (music)
            _host.silence();
    }
}

void Stage::dropKeys() {
    while (pressed(Asked::kAnything))
        continue;
}

void Stage::waitForAnyKey(std::optional<TuneId> music) {
    screen.writeSmall(message(Message::kAnyKey), Ink::kYellow, 1, 200);
    dropKeys();
    (void)key(Asked::kAnything, music);
}

char Stage::choose(const std::string &keys, int x, int y, int shownFor, std::optional<TuneId> music) {
    screen.cursor(x, y);
    char chosen = 0;
    do {
        const Key pressed = key(Asked::kChoice, music);
        if (left())
            return keys.front();
        chosen = pressed < 128 ? text::toUpper(std::string(1, char(pressed)))[0] : '\0';
    } while (keys.find(chosen) == std::string::npos);
    if (!music)
        play(TuneId::kKey);
    screen.cursor(x, y, Ink::kBlack);
    screen.letter(chosen, Ink::kYellow, x, y);
    wait(shownFor);
    return chosen;
}

// On two lines if it's long, cut at a space (0x5b16).
void Stage::ask(const Question &question) {
    constexpr size_t kLine = 37;
    const std::string asked = _program.openers()[size_t(question.opener)] + question.text;
    const size_t cut = asked.size() > kLine ? asked.rfind(' ', kLine) : std::string::npos;
    screen.write(asked.substr(0, cut), Ink::kYellow, 1, 186);
    if (cut != std::string::npos)
        screen.write(asked.substr(cut + 1), Ink::kYellow, 1, 196);
}

// (0x5666)
void Stage::sayUsed() {
    clearQuestion();
    screen.write(message(Message::kUsed), Ink::kYellow, 1, 196);
    wait(36);
    screen.clearLine(1, 211, 196);
}

// Two routines in the original, the same but for the clock (0x411a, 0x439d).
bool Stage::type(TypedLine &line, int y, int *seconds) {
    constexpr int kWaitsPerSecond = 16;
    dropKeys();
    play(TuneId::kAsk);
    wait(4);
    screen.cursor(1, y);
    if (!seconds) {
        while (!left()) {
            const Key pressed = key(Asked::kLine);
            if (pressed == kReturnKey) {
                line.finish();
                return true;
            }
            edit(line, pressed, y);
        }
        return false;
    }
    clearClock();
    for (int remaining = *seconds * kWaitsPerSecond; remaining >= 0 && !left(); --remaining) {
        if (remaining % kWaitsPerSecond == 0)
            showTime(remaining / kWaitsPerSecond);
        if (const auto typed = pressed(Asked::kLine)) {
            if (*typed == kReturnKey) {
                line.finish();
                *seconds = remaining / kWaitsPerSecond;
                return true;
            }
            if (*typed == kSoundKey)
                _sound = !_sound;
            else
                edit(line, *typed, y);
        }
        wait(1);
    }
    return false;
}

void Stage::edit(TypedLine &line, Key key, int y) {
    const int x = 1 + int(line.text().size()) * 9;
    if (key == kBackspaceKey) {
        if (!line.takeBack())
            return;
        screen.cursor(x, y, Ink::kBlack);
        screen.cursor(x - 9, y);
    } else if (key < 128 && line.type(char(key))) {
        screen.cursor(x, y, Ink::kBlack);
        screen.letter(line.text().back(), Ink::kYellow, x, y);
        screen.cursor(x + 9, y);
    }
}

void Stage::showTime(int seconds) {
    // Only the digits that change are cleared (0x4489).
    if (seconds == 29 || seconds == 19 || seconds == 9)
        screen.clearLine(34, 51, 85);
    else
        screen.clearLine(43, 52, 85);
    play(TuneId::kSecond);
    screen.write((seconds < 10 ? "0:0" : "0:") + std::to_string(seconds), Ink::kYellow, 18, 85);
}

} // namespace reluva::familyfeud
