// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/formats/program.h"

#include "common/bytes.h"

#include <algorithm>
#include <optional>

namespace reluva::familyfeud {

namespace {

// Where the release Reluva knows has them, from the start of its data.
// A table is given with the code that uses it.
constexpr size_t kDataSegment = 0xDB7 * 16; // from the start of the code
constexpr size_t kPeopleAt = 0x14FA;        // (0x3da2)
constexpr size_t kPeopleOffsetsAt = 0x155E; // (0x3da2)
constexpr size_t kTurningAt = 0x1586;       // (0x3b46)
constexpr size_t kGladAt = 0x15A6;          // (0x3bb4)
constexpr size_t kSorryAt = 0x15C2;         // (0x3be0)
constexpr size_t kMemberSizesAt = 0x15DE;   // (0x3914), as those after it
constexpr size_t kMoveCountsAt = 0x15E6;
constexpr size_t kFirstMovesAt = 0x15EE;
constexpr size_t kStandingAt = 0x15F6;
constexpr size_t kMovesAt = 0x1692;
constexpr size_t kMemberNamesAt = 0x479; // (0x05a8)
constexpr size_t kNamesAt = 0x4A2;       // (0x4fbb)
constexpr size_t kOpenersAt = 0x4E0;     // (0x3116)
constexpr size_t kLetterSwapsAt = 0x516; // (0x7b04), as the next
constexpr size_t kPairSwapsAt = 0x58E;

constexpr size_t kPersonSize = 10;
constexpr int kFramesNeeded = 48; // the code itself asks for some (0x3aec)
constexpr size_t kStandingSize = 12;
constexpr size_t kMoveSize = 14;
constexpr int kMovesPerFamily = 22;
constexpr size_t kNameRoom = 15;    // letters of a family's name
constexpr size_t kMessageRoom = 40; // letters that fit across the screen, at the least
constexpr int kMaxSwaps = 100;      // far more than there are, to stop at in a table that has no end
constexpr int kMaxNotes = 1000;

// The files in the order their pictures' tables have them (0x37b3).
constexpr std::array<const char *, kFaceOffMembers> kMemberFiles = {"dadf.cut", "momf.cut", "brof.cut", "sisf.cut"};

struct TunePlace {
    const char *name;
    size_t at;
    int tempo; // units of a note's length to a second
};
// In TuneId's order. The program has several of them twice or more; these
// are the first ones. The tempo is given in the code that plays a tune.
constexpr std::array<TunePlace, size_t(TuneId::kCount)> kTunes = {{
    {"Title", 0x114, 0x2B},                    // (0x3dd)
    {"Theme", 0x84, 0x28},                     // (0x16c8)
    {"Top Answer", 0x878, 0x81},               // (0x19b6)
    {"Answer", 0x9F0, 0x23},                   // (0x19c5)
    {"Last Answer, the Top One", 0x93C, 0x81}, // (0x1982)
    {"Last Answer", 0x900, 0x23},              // (0x19a1)
    {"Reveal", 0xE32, 0x40},                   // (0x2ad5)
    {"Wrong Answer", 0xA50, 0x40},             // (0x1b71)
    {"Face-Off", 0x27C8, 0x5A},                // (0x6071)
    {"Ask", 0x1C5A, 0xB4},                     // (0x43b6)
    {"Second", 0x1CA6, 0x40},                  // (0x44b4)
    {"Key", 0xA0C, 0x40},                      // (0x1dce)
}};

// In Message's order. The program has some of them twice or more; these are
// the first ones.
constexpr std::array<size_t, size_t(Message::kCount)> kMessages = {
    0x2536, 0x2545, 0x254E, 0x255A, 0x255D, 0x2579, 0x258F,        // (0x54a4)
    0x1CB5,                                                        // (0x46cf)
    0x5BF,  0x5C9,                                                 // (0x0445)
    0x2090, 0x20B3, 0x20E5, 0x20F6, 0x2109, 0x213C, 0x2122,        // (0x47c9)
    0x5D3,  0x5FD,  0x5DA,  0x5E3,  0x618,  0x62A,  0x635,  0x63C, // (0x0461)
    0xA68,                                                         // (0x1734)
    0x261A, 0x262B, 0x263E,                                        // (0x5c2a)
    0xA6B,  0xA80,                                                 // (0x1c2f)
    0xA96,  0xAA0,                                                 // (0x1e69)
    0x25A7,                                                        // (0x5666)
    0x643,  0x658,  0x66E,  0x683,                                 // (0x1360)
    0xE56,  0xE63,                                                 // (0x231f)
    0xE6E,  0xE82,  0xE99,  0xE73,  0xEB6,                         // (0x27ef)
    0xEE3,  0xED4,  0xF00,  0xF2A,  0xF19,  0xF44,                 // (0x289b)
    0x25C3, 0x25E2, 0x25F6,                                        // (0x573c)
    0x698,                                                         // (0x1658)
};

/** The program's data, read where a table says; what's past the end is 0, and noted. */
class Data {
public:
    explicit Data(std::span<const uint8_t> bytes) : _bytes(bytes) {}

    int word(size_t at) {
        if (at + 2 > _bytes.size()) {
            _whole = false;
            return 0;
        }
        return readLE16(&_bytes[at]);
    }
    /** The text a pointer at `at` leads to. */
    std::string text(size_t at) { return textAt(size_t(word(at))); }
    std::string textAt(size_t at) {
        const auto from = _bytes.begin() + ptrdiff_t(std::min(at, _bytes.size()));
        const auto end = std::find(from, _bytes.end(), uint8_t(0));
        if (end == _bytes.end())
            _whole = false;
        return {from, end};
    }
    bool whole() const { return _whole; }

private:
    std::span<const uint8_t> _bytes;
    bool _whole = true;
};

PictureSpec specAt(Data &data, size_t at) {
    PictureSpec spec;
    spec.y = data.word(at);
    spec.x = data.word(at + 2) * kPixelsPerByte;
    spec.rows = data.word(at + 4);
    spec.rowBytes = data.word(at + 6);
    return spec;
}

/** The two families' rows of a table of frames; false if one isn't a frame there is. */
template<size_t N>
bool readFrames(Data &data, size_t at, int frames, std::array<std::array<int, N>, kFamilies> &out) {
    for (auto &row : out)
        for (int &frame : row) {
            frame = data.word(at);
            at += 2;
            if (frame >= frames)
                return false;
        }
    return true;
}

/** Whether a text can be shown: something, all of characters the fonts have or spaces. */
bool isShowable(const std::string &text, size_t room) {
    return !text.empty() && text.size() <= room &&
           std::all_of(text.begin(), text.end(), [](char c) { return c >= ' ' && c <= '~'; });
}

/** A table of pointers to texts of `length` letters, ended by one to an empty text. */
bool readSwaps(Data &data, size_t at, size_t length, std::vector<std::string> &out) {
    for (int i = 0; i < kMaxSwaps; ++i, at += 2) {
        const std::string swap = data.text(at);
        if (swap.empty())
            return data.whole() && !out.empty();
        if (swap.size() != length)
            return false;
        out.push_back(swap);
    }
    return false;
}

bool readTune(Data &data, const TunePlace &place, Tune &out) {
    constexpr int kLoop = 0xFFFF; // for a length, and 0 for the end
    size_t at = place.at;
    for (int i = 0; i < kMaxNotes && data.whole(); ++i, at += 4) {
        const int divisor = data.word(at);
        const int length = data.word(at + 2);
        if (length == 0 || length == kLoop) {
            out.loops = length == kLoop;
            return !out.notes.empty();
        }
        // To the nearest tick, in 8-bit numbers. The length is one more than
        // it says, as the game tells -1 from others by adding 1 (0x7a7d).
        const int ticks = ((length + 1) * kTicksPerSecond + place.tempo / 2) / place.tempo;
        if (length >= 0xFF || ticks > 0xFF)
            return false;
        out.notes.push_back({uint16_t(divisor), ticks});
    }
    return false;
}

} // namespace

Error Program::load(std::span<const uint8_t> file) {
    *this = {};
    constexpr size_t kHeaderSize = 0x1C;
    if (file.size() < kHeaderSize || file[0] != 'M' || file[1] != 'Z')
        return Error::fail("it isn't a DOS program");
    const size_t code = size_t(readLE16(&file[8])) * 16;
    if (file.size() <= code + kDataSegment)
        return Error::fail("it's too short to be the release Reluva knows");
    Data data(file.subspan(code + kDataSegment));
    const auto misplaced = [](const char *what) {
        return Error::fail(std::string("it isn't the release Reluva knows: ") + what +
                           " aren't where that one has them");
    };

    // Each table is checked for making sense, as nothing else would tell
    // another release's from it.
    int frames = 0;
    for (size_t i = 0; i < _people.size(); ++i) {
        Person &person = _people[i];
        const size_t at = kPeopleAt + i * kPersonSize;
        person.frames = data.word(at);
        person.picture = specAt(data, at + 2);
        person.picture.offset = _peopleSize;
        if (person.frames == 0 || !person.picture.fitsScreen() ||
            size_t(data.word(kPeopleOffsetsAt + i * 2)) != _peopleSize)
            return misplaced("the people's sizes");
        frames += person.frames;
        _peopleSize += person.picture.size() * size_t(person.frames);
    }
    if (frames < kFramesNeeded)
        return misplaced("the people's moves");
    if (!readFrames(data, kTurningAt, frames, _turning) || !readFrames(data, kGladAt, frames, _glad) ||
        !readFrames(data, kSorryAt, frames, _sorry))
        return misplaced("the people's moves");

    size_t standingAt = kStandingAt;
    for (size_t i = 0; i < _members.size(); ++i) {
        FaceOffMember &member = _members[i];
        member.file = kMemberFiles[i];
        member.fileSize = size_t(data.word(kMemberSizesAt + i * 2));
        const size_t half = member.fileSize / 2; // one for each family's clothes
        // The sister is in four pieces, the others in three (0x3963).
        for (int piece = 0; piece < (i == kFaceOffMembers - 1 ? 4 : 3); ++piece, standingAt += kStandingSize) {
            PictureSpec spec = specAt(data, standingAt);
            spec.offset = size_t(data.word(standingAt + 8));
            for (size_t family = 0; family < kFamilies; ++family) {
                if (family == 1) {
                    spec.x = data.word(standingAt + 10) * kPixelsPerByte;
                    spec.offset += half;
                }
                if (spec.offset + spec.size() > half * (family + 1) || !spec.fitsScreen())
                    return misplaced("the face-off's pictures");
                member.standing[family].push_back(spec);
            }
        }
        const int moves = data.word(kMoveCountsAt + i * 2);
        const int first = data.word(kFirstMovesAt + i * 2);
        if (moves == 0 || first + moves > kMovesPerFamily)
            return misplaced("the face-off's moves");
        for (int family = 0; family < kFamilies; ++family)
            for (int move = 0; move < moves; ++move) {
                const size_t at = kMovesAt + size_t(family * kMovesPerFamily + first + move) * kMoveSize;
                PictureSpec spec = specAt(data, at);
                spec.offset = size_t(data.word(at + 8));
                const int side = data.word(at + 10);
                if (spec.offset + spec.size() > half || side >= kFamilies || !spec.fitsScreen())
                    return misplaced("the face-off's moves");
                spec.offset += half * size_t(side);
                member.moves[size_t(family)].push_back(spec);
            }
    }

    for (size_t i = 0; i < _memberNames.size(); ++i) {
        _memberNames[i] = data.text(kMemberNamesAt + i * 2);
        if (!isShowable(_memberNames[i], kNameRoom))
            return misplaced("the family members' names");
    }
    for (size_t i = 0; i < _computerNames.size(); ++i) {
        _computerNames[i] = data.text(kNamesAt + i * 2);
        if (_computerNames[i].empty() || _computerNames[i].size() > kNameRoom)
            return misplaced("the computer's names");
    }
    for (size_t i = 0; i < _openers.size(); ++i) {
        _openers[i] = data.text(kOpenersAt + i * 2);
        if (_openers[i].size() > kQuestionRoom || _openers[i].empty() != (i == 0))
            return misplaced("the questions' openings");
    }
    if (!readSwaps(data, kLetterSwapsAt, 2, _letterSwaps) || !readSwaps(data, kPairSwapsAt, 4, _pairSwaps))
        return misplaced("the letters it exchanges");
    for (size_t i = 0; i < _messages.size(); ++i) {
        _messages[i] = data.textAt(kMessages[i]);
        if (!isShowable(_messages[i], kMessageRoom))
            return misplaced("its messages");
    }
    for (size_t i = 0; i < _tunes.size(); ++i)
        if (!readTune(data, kTunes[i], _tunes[i]))
            return misplaced("the tunes");
    return data.whole() ? Error::success() : misplaced("the tables");
}

const char *Program::tuneName(TuneId id) {
    return kTunes[size_t(id)].name;
}

} // namespace reluva::familyfeud
