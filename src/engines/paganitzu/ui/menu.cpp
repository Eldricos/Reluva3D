// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/menu.h"

#include "common/log.h"
#include "common/random.h"
#include "engines/paganitzu/ui/boxes.h"

#include <array>
#include <cstddef>
#include <string>

namespace reluva::paganitzu {

/** The menu's messages, by their numbers in the part's file. */
struct MenuTexts {
    int items;
    int keys;
    int noSaving;
    int areYouSure;
    int toRestart;
    int toQuit;
    int soundEffects;
    int enterCode;
    int helpPage;
    int selectFile;
    int toSave;
    int toRestore;
    int saving;
    int loading;
    int saveError;
    int loadError;
};

namespace {

constexpr std::array<MenuTexts, 3> kTexts{{{.items = 1,
                                            .keys = 8,
                                            .noSaving = 10,
                                            .areYouSure = 15,
                                            .toRestart = 17,
                                            .toQuit = 18,
                                            .soundEffects = 19,
                                            .enterCode = 21,
                                            .helpPage = 30,
                                            .selectFile = 40,
                                            .toSave = 41,
                                            .toRestore = 47,
                                            .saving = 51,
                                            .loading = 52,
                                            .saveError = 53,
                                            .loadError = 58},
                                           {.items = 201,
                                            .keys = 208,
                                            .noSaving = 210,
                                            .areYouSure = 213,
                                            .toRestart = 215,
                                            .toQuit = 216,
                                            .soundEffects = 217,
                                            .enterCode = 219,
                                            .helpPage = 228,
                                            .selectFile = 240,
                                            .toSave = 241,
                                            .toRestore = 247,
                                            .saving = 251,
                                            .loading = 252,
                                            .saveError = 253,
                                            .loadError = 258},
                                           {.items = 190,
                                            .keys = 197,
                                            .noSaving = 199,
                                            .areYouSure = 204,
                                            .toRestart = 206,
                                            .toQuit = 207,
                                            .soundEffects = 208,
                                            .enterCode = 210,
                                            .helpPage = 219,
                                            .selectFile = 229,
                                            .toSave = 230,
                                            .toRestore = 236,
                                            .saving = 240,
                                            .loading = 241,
                                            .saveError = 242,
                                            .loadError = 247}}};

/** The items, by their lines' numbers. */
enum Item { kSave = 1, kLoad, kHelp, kSound, kRestart, kQuit, kReturn };

/** Answers' pictures, each of two tiles: dim, then lit. */
namespace answer {
constexpr int kQuit = 80;
constexpr int kOops = 84;
constexpr int kYes = 88;
constexpr int kNo = 92;
} // namespace answer

constexpr Rect kPage(53, 0, 309, 192);
constexpr Rect kPicture(137, 5, 233, 101);
constexpr int kPictureTiles = 36;
constexpr Rect kUnderPicture(57, 99, 307, 183);

constexpr int kMessageMs = 150; // "Saving" and "Loading" would be gone too soon to read

constexpr int kLineHeight = 8;
constexpr int kItemsTop = 99;
constexpr int kFilesTop = 119;

} // namespace

Menu::Menu(Painter &painter, Console &console, const SaveSlots &slots, PartState &state, uint32_t seed)
    : _painter(painter), _console(console), _slots(slots), _state(state),
      _texts(kTexts.at(size_t(painter.art().part - 1))), _random(seed) {
}

void Menu::openPage() {
    constexpr int kOdds = 10;
    constexpr int kFirstPicture = 6; // times in so many
    openBox(_painter, _console, kPage);
    const bool second = random::below(_random, kOdds) >= kFirstPicture;
    _painter.columns(_painter.art().menuTiles, second ? kPictureTiles : 0, kPicture);
}

void Menu::clear() {
    _painter.fill(kUnderPicture, ega::kBlack);
}

MenuChoice Menu::run() {
    _console.controls().setInBox(true);
    openPage();
    while (!_console.isLeaving()) {
        clear();
        _painter.message(_texts.items);
        if (_state.dead)
            _painter.message(_texts.noSaving); // over the first item, in a darker colour
        _painter.message(_texts.keys);
        const int first = _state.dead ? kLoad : kSave;
        if (!_state.dead)
            _console.controls().forget();
        const std::optional<int> item = choose({first, kReturn, kItemsTop}, first);
        if (!item)
            break;
        clear();
        if (*item == 0) {
            if (const std::optional<int> code = typeCode())
                return {MenuChoice::Kind::kCode, *code};
            continue;
        }
        if (*item == kSave) {
            save();
        } else if (*item == kLoad) {
            if (load())
                return {MenuChoice::Kind::kLoaded};
        } else if (*item == kHelp) {
            help();
        } else if (*item == kSound) {
            _painter.message(_texts.soundEffects);
            if (const Answer on = ask(answer::kYes, answer::kNo); on != Answer::kNone)
                _console.setSoundOn(on == Answer::kFirst);
        } else if (*item == kRestart) {
            _painter.message(_texts.areYouSure);
            _painter.message(_texts.toRestart);
            if (ask(answer::kYes, answer::kOops) == Answer::kFirst)
                return {MenuChoice::Kind::kNewGame};
        } else if (*item == kQuit) {
            _painter.message(_texts.areYouSure);
            _painter.message(_texts.toQuit);
            if (ask(answer::kQuit, answer::kOops) == Answer::kFirst)
                return {MenuChoice::Kind::kQuit};
        } else {
            break;
        }
    }
    return {};
}

/** The number chosen, 0 when the keys for a code are held, or none to go back. */
std::optional<int> Menu::choose(List list, int item) {
    constexpr int kArrowX = 80;
    constexpr int kArrowLength = 11;
    constexpr int kArrowHalf = 4;
    constexpr int kLitTicks = 8; // of each blink's
    constexpr int kBlinkTicks = 10;
    constexpr int kRepeatTicks = 5;
    Controls &controls = _console.controls();
    uint64_t blinkedAt = _console.tick();
    uint64_t movedAt = blinkedAt;
    while (!_console.isLeaving()) {
        if (controls.take(Command::kSelect))
            return item;
        if (controls.take(Command::kBack))
            return std::nullopt;
        if (!_state.dead && list.top == kItemsTop && controls.codeKeysHeld())
            return 0;
        const uint64_t now = _console.tick();
        int by = int(controls.take(Command::kDown)) - int(controls.take(Command::kUp));
        if (!by && now >= movedAt + kRepeatTicks)
            by = int(controls.isHeld(Command::kDown)) - int(controls.isHeld(Command::kUp));
        if (by) {
            const int y = list.top + item * kLineHeight;
            _painter.fill({kArrowX + 1 - kArrowLength, y - kArrowHalf, kArrowX + 1, y + kArrowHalf}, ega::kBlack);
            item += by;
            item = item < list.first ? list.last : item > list.last ? list.first : item;
            movedAt = now;
            blinkedAt = now;
        }
        const uint64_t phase = (now - blinkedAt) % kBlinkTicks;
        _painter.arrowRight({kArrowX, list.top + item * kLineHeight}, phase < kLitTicks ? ega::kYellow : ega::kGreen);
        _console.pause(1);
    }
    return std::nullopt;
}

Menu::Answer Menu::ask(int firstTile, int secondTile) {
    constexpr int kTilesEach = 2;
    constexpr Point kFirstAt(221, 121);
    constexpr Point kSecondAt(221, 139);
    Controls &controls = _console.controls();
    controls.forget();
    bool second = false;
    const auto show = [&](int dim, bool lit, Point at) {
        for (int i = 0; i < kTilesEach; ++i)
            _painter.picture(_painter.art().menuTiles, size_t(dim + (lit ? kTilesEach : 0) + i),
                             {at.x + i * kCellSize, at.y});
    };
    while (!_console.isLeaving()) {
        if (controls.take(Command::kSelect))
            return second ? Answer::kSecond : Answer::kFirst;
        if (controls.take(Command::kBack))
            return Answer::kNone;
        if (controls.take(Command::kOther))
            second = !second;
        if (controls.take(Command::kUp))
            second = false;
        if (controls.take(Command::kDown))
            second = true;
        show(firstTile, !second, kFirstAt);
        show(secondTile, second, kSecondAt);
        _console.pause(1);
    }
    return Answer::kNone;
}

/** Writes a saved game's name in the list; the pen is left after it. */
Point Menu::writeFile(int slot, uint8_t color) {
    constexpr int kFilesX = 87;
    constexpr int kFirstFileY = 130;
    Point pen(kFilesX, kFirstFileY + (slot - 1) * kLineHeight);
    for (const MessageLine &line : _painter.art().program.text(ProgramText::kFile))
        _painter.write(line.text, pen, color);
    _painter.write(" " + std::to_string(slot), pen, color);
    return pen;
}

void Menu::showFiles(int message) {
    _painter.message(_texts.selectFile);
    _painter.message(message);
    for (int slot = 1; slot <= SaveSlots::kCount; ++slot) {
        Point pen = writeFile(slot, ega::kLightCyan);
        if (!_slots.find(slot))
            continue;
        _painter.arrowLeft({pen.x + 2, pen.y - 3}, ega::kLightCyan);
        pen.x += 9;
        for (const MessageLine &line : _painter.art().program.text(ProgramText::kUsed))
            _painter.write(line.text, pen, ega::kLightCyan);
    }
    _painter.message(_texts.keys);
}

/** The place chosen, or none to go back. Says what's done with it. */
std::optional<int> Menu::chooseFile(int item, int message) {
    _console.controls().forget();
    const std::optional<int> slot = choose({1, SaveSlots::kCount, kFilesTop}, item);
    if (slot) {
        writeFile(*slot, ega::kWhite);
        sayBeside(message);
        _console.pause(kMessageMs);
    }
    return slot;
}

/** A message to the right of the list, in place of the last one. */
void Menu::sayBeside(int message) {
    constexpr Rect kBeside(175, 125, 304, 164);
    _painter.fill(kBeside, ega::kBlack);
    _painter.message(message);
}

void Menu::save() {
    int item = 1;
    showFiles(_texts.toSave);
    while (const std::optional<int> slot = chooseFile(item, _texts.saving)) {
        item = *slot;
        const Error err = _slots.save(*slot, _state);
        if (!err)
            return;
        log::warning("paganitzu: %s", err.message.c_str());
        sayBeside(_texts.saveError);
    }
}

bool Menu::load() {
    int item = 1;
    showFiles(_texts.toRestore);
    while (const std::optional<int> slot = chooseFile(item, _texts.loading)) {
        item = *slot;
        const Error err = _slots.load(*slot, _state);
        if (!err)
            return true;
        log::warning("paganitzu: %s", err.message.c_str());
        sayBeside(_texts.loadError);
    }
    return false;
}

void Menu::help() {
    openBox(_painter, _console, kPage);
    _painter.message(_texts.helpPage);
    _console.waitForKey();
    openPage();
}

std::optional<int> Menu::typeCode() {
    constexpr int kDigits = 3;
    constexpr int kDigitWidth = 7;
    constexpr Rect kCodeArea(221, 131, 245, 141);
    constexpr Rect kFirstDigit(223, 133, 229, 139);
    constexpr int kBlinkTicks = 10;
    Controls &controls = _console.controls();
    _painter.message(_texts.enterCode);
    draw::frameRect(_painter.screen(), kCodeArea.left, kCodeArea.top, kCodeArea.width(), kCodeArea.height(),
                    ega::kCyan);
    controls.forget();
    int code = 0;
    for (int i = 0; i < kDigits && !_console.isLeaving(); ++i) {
        Rect box = kFirstDigit;
        box.translate(i * kDigitWidth, 0);
        const auto cursor = [&](uint8_t outer, uint8_t inner) {
            Surface &screen = _painter.screen();
            draw::frameRect(screen, box.left, box.top, box.width(), box.height(), outer);
            draw::frameRect(screen, box.left + 1, box.top + 1, box.width() - 2, box.height() - 2, inner);
        };
        std::optional<int> digit;
        while (!digit && !_console.isLeaving()) {
            if (controls.take(Command::kBack))
                return std::nullopt;
            if (_console.tick() % kBlinkTicks < kBlinkTicks / 2)
                cursor(ega::kYellow, ega::kLightGreen);
            else
                cursor(ega::kBlack, ega::kBlack);
            _console.pause(1);
            digit = controls.takeDigit();
        }
        cursor(ega::kBlack, ega::kBlack);
        Point pen(box.left, box.bottom - 1);
        _painter.write(std::to_string(digit.value_or(0)), pen, ega::kLightCyan);
        _console.play(SoundEffect::kKey);
        code = code * 10 + digit.value_or(0);
    }
    return _console.isLeaving() ? std::nullopt : std::optional(code);
}

void Menu::gameOver() {
    constexpr int kFirstTile = 72;
    constexpr Rect kArea(135, 130, 231, 146);
    constexpr int kTicks = 73; // four seconds
    _console.controls().setInBox(true);
    openPage();
    _painter.columns(_painter.art().menuTiles, kFirstTile, kArea);
    _console.waitForKey(kTicks);
}

} // namespace reluva::paganitzu
