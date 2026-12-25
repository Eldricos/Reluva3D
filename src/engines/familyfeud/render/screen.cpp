// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/render/screen.h"

#include "common/text.h"

#include <algorithm>
#include <array>

namespace reluva::familyfeud {

namespace {

constexpr int kLetterStep = 9; // (0x5edd)
constexpr int kSpaceStep = 4;
constexpr int kSmallSpace = 4; // (0x388b)

constexpr int kBoardRows = 70;
constexpr int kPlacesPerColumn = 6;
constexpr size_t kPlaces = size_t(kPlacesPerColumn) * 2;
constexpr int kPlaceStep = 8;
constexpr int kAnswersLeft[] = {37, 165}; // by column
constexpr int kPointsLeft[] = {152, 280}; // of a single digit
constexpr int kDigitStep = 6;

struct Place {
    int column;
    int row;
};
Place placeAt(size_t place) {
    return {int(place) / kPlacesPerColumn, int(place) % kPlacesPerColumn};
}

/** What the board shows of an answer: its first wording, as much of it as fits (0x5d74). */
std::string shownAnswer(const std::string &pattern) {
    constexpr size_t kRoom = 18;
    std::string shown;
    for (const char c : pattern) {
        if (c == '~' || shown.size() == kRoom)
            break;
        if (c != '+')
            shown += c;
    }
    return text::toUpper(shown.starts_with(' ') ? shown.substr(1) : shown);
}

} // namespace

Screen::Screen(const GameData &data, bool mono) : _data(data), _mono(mono), _board(data.picture(PictureId::kBoard)) {
    _picture.create(kScreenW, kScreenH, PixelFormat::kCLUT8);
}

void Screen::fill(int left, int top, int right, int bottom, Ink ink) {
    left = std::max(left, 0);
    right = std::min(right, _picture.w - 1);
    for (int y = std::max(top, 0); y <= std::min(bottom, _picture.h - 1); ++y)
        for (int x = left; x <= right; ++x)
            _picture.row(y)[x] = uint8_t(ink);
}

void Screen::write(const std::string &text, Ink ink, int x, int y) {
    for (const char c : text) {
        letter(c, ink, x, y);
        x += c == ' ' ? kSpaceStep : kLetterStep;
    }
}

void Screen::letter(char c, Ink ink, int x, int y) {
    _data.largeFont().draw(_picture, x, y, uint8_t(c), uint8_t(ink));
}

void Screen::writeSmall(const std::string &text, Ink ink, int x, int y) {
    for (const char c : text) {
        _data.smallFont().draw(_picture, x, y, uint8_t(c), uint8_t(ink));
        x += c == ' ' ? kSmallSpace : _data.smallFont().width(uint8_t(c)) + 1;
    }
}

void Screen::blit(const Surface &from, int x, int y) {
    const int width = std::min(from.w, _picture.w - x);
    for (int row = std::max(0, -y); row < from.h && y + row < _picture.h; ++row)
        std::copy_n(from.row(row), width, _picture.row(y + row) + x);
}

void Screen::draw(PictureId id) {
    const PictureSpec &spec = fixedPicture(id).spec;
    blit(_data.picture(id), spec.x, spec.y);
}

void Screen::copyBoard(const Surface &from, Surface &to) {
    std::copy_n(from.row(0), kBoardRows * from.pitch, to.row(0));
}

void Screen::board(size_t answers) {
    putBoardBack();
    const Surface covered = _data.picture(_mono ? PictureId::kMonoPlaceCovered : PictureId::kPlaceCovered);
    const Surface unused = _data.picture(_mono ? PictureId::kMonoPlaceUnused : PictureId::kPlaceUnused);
    const PictureSpec &first = fixedPicture(PictureId::kPlaceCovered).spec;
    for (size_t i = 0; i < kPlaces; ++i) {
        const Place at = placeAt(i);
        blit(i < answers ? covered : unused, first.x + at.column * covered.w, first.y + at.row * kPlaceStep);
    }
}

void Screen::fastMoneyBoard() {
    board(kPlaces);
    const Surface unused = _data.picture(_mono ? PictureId::kMonoPlaceUnused : PictureId::kPlaceUnused);
    const PictureSpec &first = fixedPicture(PictureId::kPlaceUnused).spec;
    for (const int column : {0, 1})
        blit(unused, first.x + column * unused.w, first.y + (kPlacesPerColumn - 1) * kPlaceStep);
}

// Gives the line its text stands on (0x3fc0).
int Screen::openPlace(size_t place) {
    const Place at = placeAt(place);
    const Surface open = _data.picture(_mono ? PictureId::kMonoPlaceOpen : PictureId::kPlaceOpen);
    const PictureSpec &first = fixedPicture(PictureId::kPlaceOpen).spec;
    const int y = first.y + at.row * kPlaceStep;
    blit(open, first.x + at.column * open.w, y);
    return y + kPlaceStep;
}

void Screen::openAnswer(size_t place, const Answer &answer) {
    const int y = openPlace(place);
    const Place at = placeAt(place);
    writeSmall(shownAnswer(answer.pattern), Ink::kYellow, kAnswersLeft[at.column], y);
    smallNumber(answer.points, kPointsLeft[at.column], y, kDigitStep);
}

// (0x29c1)
void Screen::openFastMoneyPlace(size_t place, const std::string &answer, int points, bool wide) {
    const int y = openPlace(place);
    const Place at = placeAt(place);
    const std::string digits = std::to_string(points);
    writeSmall(answer, Ink::kYellow, kAnswersLeft[at.column], y);
    writeSmall(digits, Ink::kYellow, kPointsLeft[at.column] - (wide || digits.size() > 1 ? kDigitStep : 0), y);
}

// A window has room for three digits, and shows nothing of a longer number.
void Screen::smallNumber(int32_t number, int x, int y, int step) {
    const std::string digits = std::to_string(number);
    if (digits.size() <= 3)
        writeSmall(digits, Ink::kYellow, x - step * int(digits.size() - 1), y);
}

void Screen::pot(int32_t points) {
    fill(140, 9, 181, 15, Ink::kBlack);
    smallNumber(points, 158, 15, 3);
}

void Screen::score(int family, int32_t points) {
    const int left = family == 0 ? 9 : 291;
    fill(left, 38, left + 20, 44, Ink::kBlack);
    smallNumber(points, left + 14, 44, 6);
}

void Screen::clearScores() {
    fill(140, 9, 181, 15, Ink::kBlack);
    for (const int left : {9, 291})
        fill(left, 38, left + 20, 44, Ink::kBlack);
    clearLine(18, 73, 10);
}

void Screen::crosses(int strikes) {
    const Surface mask = _data.picture(PictureId::kStrikeMask);
    const Surface cross = _data.picture(PictureId::kStrike);
    const PictureSpec &middle = fixedPicture(PictureId::kStrike).spec;
    // One in the middle, two on either side of it, or three.
    const int step = strikes == 2 ? cross.w * 2 : cross.w;
    int x = strikes == 1 ? middle.x : middle.x - cross.w;
    for (int i = 0; i < strikes; ++i, x += step)
        for (int row = 0; row < cross.h; ++row)
            for (int column = 0; column < cross.w; ++column) {
                uint8_t &pixel = _picture.row(middle.y + row)[x + column];
                pixel = uint8_t((pixel & mask.row(row)[column]) | cross.row(row)[column]);
            }
}

void Screen::strikeMark(int strike) {
    constexpr int kSize = 10; // from one side to the other
    const int left = 292 - 13 * strike;
    const int top = 75;
    fill(left, top, left + kSize, top + kSize, Ink::kRed);
    fill(left + 1, top + 1, left + kSize - 1, top + kSize - 1, Ink::kBlack);
    for (int i = 0; i <= kSize; ++i) {
        _picture.row(top + i)[left + i] = uint8_t(Ink::kRed);
        _picture.row(top + i)[left + kSize - i] = uint8_t(Ink::kRed);
    }
}

void Screen::familyAtDesk(int number) {
    draw(PictureId::kFamilyDesk);
    family(number);
}

void Screen::family(int number) {
    for (int i = 0; i < kPeoplePerFamily; ++i)
        member(number, i);
}

void Screen::member(int family, int member) {
    const int person = family * kPeoplePerFamily + member;
    const PictureSpec &spec = _data.program().people()[size_t(person)].picture;
    blit(_data.person(person, 0), spec.x, spec.y);
}

void Screen::frame(int number) {
    const auto &people = _data.program().people();
    size_t person = 0;
    while (number >= people[person].frames)
        number -= people[person++].frames;
    blit(_data.person(int(person), number), people[person].picture.x, people[person].picture.y);
}

namespace {
constexpr int kDeskLine = 146; // what a family's name stands on
/** Where a name with the two characters after it starts, to be in the desk's middle (0x1734). */
int deskNameLeft(const std::string &name) {
    return 159 - (int(name.size() + 2) * 4 + int(name.size()) / 2);
}
} // namespace

void Screen::deskName(const std::string &name) {
    write(name + _data.program().message(Message::kPossessive), _mono ? Ink::kBlack : Ink::kRed, deskNameLeft(name),
          kDeskLine);
}

void Screen::clearDeskName(const std::string &name) {
    const int left = deskNameLeft(name);
    fill(left, kDeskLine - 8, left + int(name.size() + 2) * kLetterStep - 2, kDeskLine, Ink::kYellow);
}

// (0x3c17)
void Screen::fastMoneyMember(int family, int member, int player) {
    constexpr int kApart = 168;
    constexpr int kRaised = 8; // for the mother and the sister
    const PictureSpec &desk = fixedPicture(PictureId::kFastMoneyDesk).spec;
    const int x = desk.x + player * kApart;
    blit(_data.picture(PictureId::kFastMoneyDesk), x, desk.y);
    const int person = family * kPeoplePerFamily + member;
    const int y = _data.program().people()[size_t(person)].picture.y;
    blit(_data.person(person, 0), x, member == 1 || member == 3 ? y - kRaised : y);
}

// (0x3ca8)
void Screen::banner(bool bigPrize) {
    fill(0, 72, kScreenW - 1, 159, Ink::kBlack);
    draw(bigPrize ? PictureId::kHooray : PictureId::kOooh);
}

void Screen::faceOff(int round) {
    draw(PictureId::kPodium);
    draw(PictureId::kPodiumPost);
    const FaceOffMember &member = _data.program().faceOffMembers()[size_t(round)];
    for (const auto &standing : member.standing)
        for (const PictureSpec &piece : standing)
            blit(_data.faceOff(member, piece), piece.x, piece.y);
}

void Screen::ringing(int round, int family) {
    const FaceOffMember &member = _data.program().faceOffMembers()[size_t(round)];
    for (const PictureSpec &move : member.moves[size_t(family)])
        blit(_data.faceOff(member, move), move.x, move.y);
}

} // namespace reluva::familyfeud
