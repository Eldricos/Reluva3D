// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/pages/pages.h"

#include "common/system.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace reluva::familyfeud {

namespace {

constexpr int kRowH = 12;
constexpr int kPitTimerHz = 1193182; // what a note's divisor divides
constexpr Color kTextColour = {230, 230, 230};
constexpr Color kDimColour = {170, 170, 190};

void fillRect(Surface &s, int x, int y, int w, int h, Color c) {
    for (int py = std::max(0, y); py < std::min(s.h, y + h); ++py)
        for (int px = std::max(0, x); px < std::min(s.w, x + w); ++px) {
            uint8_t *p = s.row(py) + size_t(px) * 4;
            p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = 255;
        }
}

void drawInfo(Surface &s, const std::string &line1, const std::string &line2) {
    fillRect(s, 0, kPictureH, s.w, s.h - kPictureH, {16, 16, 24});
    font::drawText(s, 4, kPictureH + 2, line1, kTextColour);
    font::drawText(s, 4, kPictureH + 14, line2, kDimColour);
}

// The game's colours, each pixel two by two, with its top left at the game's (x, y).
void drawDoubled(Surface &s, const Surface &picture, int x, int y) {
    for (int py = 0; py < picture.h; ++py)
        for (int px = 0; px < picture.w; ++px)
            fillRect(s, (x + px) * 2, (y + py) * 2, 2, 2, kPalette[picture.row(py)[px] & 3]);
}

// Rows of text over the picture's place, scrolled to show row `current`, which is marked.
void drawList(Surface &s, const std::vector<std::string> &rows, int current) {
    fillRect(s, 0, 0, s.w, kPictureH, {24, 24, 32});
    const int shown = (kPictureH - 8) / kRowH;
    const int first = std::clamp(current - shown / 2, 0, std::max(0, int(rows.size()) - shown));
    for (int i = 0; i < shown && first + i < int(rows.size()); ++i) {
        if (first + i == current)
            fillRect(s, 0, 4 + i * kRowH - 1, s.w, kRowH, {60, 60, 100});
        font::drawText(s, 8, 4 + i * kRowH, rows[size_t(first + i)], kTextColour);
    }
}

std::string ofCount(int index, size_t count) {
    return std::to_string(index + 1) + " of " + std::to_string(count);
}

// Moves `index` by `step`, going round past either end.
void turn(int &index, int step, size_t count) {
    index = (index + step + int(count)) % int(count);
}

class PicturePage : public Page {
public:
    explicit PicturePage(const GameData &data) : _pictures(data.allPictures()) {}

    const char *name() const override { return "Pictures"; }
    void draw(Surface &screen) const override {
        const NamedPicture &p = _pictures[size_t(_current)];
        fillRect(screen, 0, 0, screen.w, kPictureH, {48, 48, 64});
        drawDoubled(screen, p.picture, p.spec.x, p.spec.y);
        char place[120];
        std::snprintf(place, sizeof place, "At 0x%zX, %d x %d; drawn at %d, %d", p.spec.offset, p.picture.w,
                      p.picture.h, p.spec.x, p.spec.y);
        drawInfo(screen, p.file + ": " + p.name + " (" + ofCount(_current, _pictures.size()) + ")", place);
    }
    void handleKey(uint32_t key) override {
        if (key == key::kLeft || key == key::kRight)
            turn(_current, key == key::kRight ? 1 : -1, _pictures.size());
        if (key != key::kPageUp && key != key::kPageDown)
            return;
        const std::string &file = _pictures[size_t(_current)].file;
        const int step = key == key::kPageDown ? 1 : -1;
        const int from = _current;
        do
            turn(_current, step, _pictures.size());
        while (_current != from && _pictures[size_t(_current)].file == file);
    }

private:
    std::vector<NamedPicture> _pictures;
    int _current = 0;
};

class QuestionPage : public Page {
public:
    explicit QuestionPage(const GameData &data) : _data(data) { load(); }

    const char *name() const override { return "Questions"; }
    void draw(Surface &screen) const override {
        const bool fastMoney = _file >= kRoundFiles;
        const std::string file = questionFileName(fastMoney, fastMoney ? _file - kRoundFiles + 1 : _file + 1) +
                                 (fastMoney ? ", Fast Money" : ", rounds");
        if (_error) {
            fillRect(screen, 0, 0, screen.w, kPictureH, {24, 24, 32});
            drawInfo(screen, file, _error.message);
            return;
        }
        std::vector<std::string> rows;
        int current = 0;
        for (int i = 0; i < kSetsPerFile * kQuestionsPerSet; ++i) {
            const Question &q = _questions.sets[size_t(i / kQuestionsPerSet)][size_t(i % kQuestionsPerSet)];
            if (i == _question)
                current = int(rows.size());
            rows.push_back(_data.program().openers()[size_t(q.opener)] + q.text);
            if (i != _question)
                continue;
            for (const Answer &answer : q.answers) {
                char points[16];
                std::snprintf(points, sizeof points, "%8d  ", answer.points);
                rows.push_back(points + answer.pattern);
            }
        }
        drawList(screen, rows, current);
        drawInfo(screen, file,
                 "Set " + std::to_string(_question / kQuestionsPerSet + 1) + ", question " +
                     std::to_string(_question % kQuestionsPerSet + 1));
    }
    void handleKey(uint32_t key) override {
        if (key == key::kUp || key == key::kDown)
            turn(_question, key == key::kDown ? 1 : -1, size_t(kSetsPerFile) * kQuestionsPerSet);
        if (key == key::kLeft || key == key::kRight) {
            turn(_file, key == key::kRight ? 1 : -1, kRoundFiles + kFastMoneyFiles);
            _question = 0;
            load();
        }
    }

private:
    void load() {
        const bool fastMoney = _file >= kRoundFiles;
        _error = _data.questions(fastMoney, fastMoney ? _file - kRoundFiles + 1 : _file + 1, _questions);
    }

    const GameData &_data;
    QuestionFile _questions;
    Error _error;
    int _file = 0; // the rounds' files, then Fast Money's
    int _question = 0;
};

class FontPage : public Page {
public:
    explicit FontPage(const GameData &data) : _data(data) {}

    const char *name() const override { return "Fonts"; }
    void draw(Surface &screen) const override {
        const EsiFont &font = _large ? _data.largeFont() : _data.smallFont();
        Surface sheet;
        sheet.create(kScreenW, kScreenH, PixelFormat::kCLUT8);
        constexpr int kPerRow = 16;
        for (int i = 0; i < font.count(); ++i)
            font.draw(sheet, 8 + i % kPerRow * 19, 20 + i / kPerRow * 24, uint8_t(font.firstChar() + i), 3);
        drawDoubled(screen, sheet, 0, 0);
        drawInfo(screen, _large ? "mono.esi: Large Letters" : "micprint.esi: Small Letters",
                 std::to_string(font.count()) + " characters from " + std::to_string(font.firstChar()) + ", " +
                     std::to_string(font.height()) + " rows");
    }
    void handleKey(uint32_t key) override {
        if (key == key::kLeft || key == key::kRight)
            _large = !_large;
    }

private:
    const GameData &_data;
    bool _large = true;
};

class TunePage : public Page {
public:
    explicit TunePage(const GameData &data) : _program(data.program()) {}

    const char *name() const override { return "Tunes"; }
    void draw(Surface &screen) const override {
        std::vector<std::string> rows;
        for (size_t i = 0; i < size_t(TuneId::kCount); ++i)
            rows.emplace_back(Program::tuneName(TuneId(i)));
        drawList(screen, rows, _current);
        const Tune &tune = _program.tune(TuneId(_current));
        int ticks = 0;
        int x = 200;
        int y = 4;
        for (const Tune::Note &note : tune.notes) {
            ticks += note.ticks;
            char text[32];
            if (note.divisor)
                std::snprintf(text, sizeof text, "%5d Hz %3d", kPitTimerHz / note.divisor, note.ticks);
            else
                std::snprintf(text, sizeof text, "    rest %3d", note.ticks);
            font::drawText(screen, x, y, text, kTextColour);
            if ((y += kRowH) > kPictureH - kRowH) {
                y = 4;
                x += 140;
            }
        }
        char length[80];
        std::snprintf(length, sizeof length, "%.2f seconds%s; lengths in 64ths of one", double(ticks) / kTicksPerSecond,
                      tune.loops ? ", then again" : "");
        drawInfo(screen, rows[size_t(_current)] + ": " + std::to_string(tune.notes.size()) + " notes", length);
    }
    void handleKey(uint32_t key) override {
        if (key == key::kUp || key == key::kDown)
            turn(_current, key == key::kDown ? 1 : -1, size_t(TuneId::kCount));
    }

private:
    const Program &_program;
    int _current = 0;
};

class WordPage : public Page {
public:
    explicit WordPage(const GameData &data) {
        for (const std::string &name : data.program().memberNames())
            _rows.push_back("Member: " + name);
        for (const std::string &name : data.program().computerNames())
            _rows.push_back("Computer's family: " + name);
        for (const std::string &opener : data.program().openers())
            _rows.push_back("Opening: \"" + opener + "\"");
        for (const std::string &swap : data.program().letterSwaps())
            _rows.push_back("Letters: " + swap.substr(0, 1) + " tried as " + swap.substr(1));
        for (const std::string &swap : data.program().pairSwaps())
            _rows.push_back("Pairs: " + swap.substr(0, 2) + " tried as " + swap.substr(2));
        for (int i = 0; i < int(Message::kCount); ++i)
            _rows.push_back("On screen: \"" + data.program().message(Message(i)) + "\"");
    }

    const char *name() const override { return "Words"; }
    void draw(Surface &screen) const override {
        drawList(screen, _rows, _current);
        drawInfo(
            screen, "menu.exe: " + ofCount(_current, _rows.size()),
            "Names, how questions open, what's exchanged in a typed answer that isn't right, and what the screens say");
    }
    void handleKey(uint32_t key) override {
        if (key == key::kUp || key == key::kDown)
            turn(_current, key == key::kDown ? 1 : -1, _rows.size());
    }

private:
    std::vector<std::string> _rows;
    int _current = 0;
};

} // namespace

std::vector<std::unique_ptr<Page>> makePages(const GameData &data) {
    std::vector<std::unique_ptr<Page>> pages;
    pages.push_back(std::make_unique<PicturePage>(data));
    pages.push_back(std::make_unique<QuestionPage>(data));
    pages.push_back(std::make_unique<FontPage>(data));
    pages.push_back(std::make_unique<TunePage>(data));
    pages.push_back(std::make_unique<WordPage>(data));
    return pages;
}

} // namespace reluva::familyfeud
