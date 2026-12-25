// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/formats/program_data.h"

#include "common/bytes.h"
#include "common/dos_program.h"
#include "engines/cluemd/formats/pictures.h"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <span>

namespace reluva::cluemd {

namespace {

using Bytes = std::span<const uint8_t>;

constexpr size_t kPlaceSize = 9;
constexpr size_t kMostWays = 6;
constexpr size_t kPlacesSize = Board::kPlaces * kPlaceSize;
constexpr size_t kStandingSize = size_t(kRooms + 1) * kSuspects;
constexpr size_t kAreasSize = std::tuple_size_v<decltype(Board::areas)> * 4;
constexpr size_t kViewsSize = std::tuple_size_v<decltype(Board::views)> * 2;
constexpr size_t kDoorsSize = std::tuple_size_v<decltype(Board::doors)> * 4;
constexpr size_t kBoardSize = kPlacesSize + kStandingSize + kAreasSize + kViewsSize + kDoorsSize;

// Lattice C's start-up code begins CLI, MOV AX, data segment, MOV DS, AX.
std::optional<uint16_t> dataSegment(const DosProgram &program) {
    const size_t at = size_t(program.codeSegment) * 16 + program.codeOffset;
    const std::vector<uint8_t> &image = program.image;
    if (at + 6 > image.size() || image[at] != 0xfa || image[at + 1] != 0xb8 || image[at + 4] != 0x8e ||
        image[at + 5] != 0xd8)
        return std::nullopt;
    const uint16_t segment = readLE16(&image[at + 2]);
    if (size_t(segment) * 16 >= image.size())
        return std::nullopt;
    return segment;
}

bool isText(uint8_t c) {
    return (c >= 0x20 && c < 0x7f) || c == '\r' || c == '\n';
}

std::optional<std::string> stringAt(Bytes bytes, size_t at) {
    std::string s;
    for (; at < bytes.size() && bytes[at]; ++at) {
        if (!isText(bytes[at]))
            return std::nullopt;
        s += char(bytes[at]);
    }
    if (at >= bytes.size())
        return std::nullopt;
    return s;
}

// The tables of far pointers to strings: where each points, in the program's
// order. Known by their relocations, one for each pointer's segment.
std::vector<std::vector<uint16_t>> pointerTables(const DosProgram &program, uint16_t segment, Bytes data) {
    const size_t start = size_t(segment) * 16;
    std::vector<size_t> pointers;
    for (const uint32_t at : program.relocations)
        if (at >= start + 2 && readLE16(&program.image[at]) == segment)
            pointers.push_back(at - start - 2);
    std::ranges::sort(pointers);

    std::vector<std::vector<uint16_t>> tables;
    size_t next = 0;
    for (const size_t at : pointers) {
        if (tables.empty() || at != next)
            tables.emplace_back();
        tables.back().push_back(readLE16(&data[at]));
        next = at + 4;
    }
    return tables;
}

// Every string in the program's data that says something, and isn't in a
// table or part of the board: the pictures there pass for text now and then,
// but not with three letters in a row.
std::vector<std::string> looseStrings(Bytes data, const std::vector<std::vector<uint16_t>> &tables, size_t boardAt) {
    std::vector<uint16_t> known;
    for (const std::vector<uint16_t> &table : tables)
        known.insert(known.end(), table.begin(), table.end());
    std::ranges::sort(known);

    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    std::vector<std::string> out;
    for (size_t at = 0; at < data.size();) {
        size_t end = at;
        while (end < data.size() && isText(data[end]))
            ++end;
        if (end > boardAt && at < boardAt + kBoardSize) {
            at = boardAt + kBoardSize;
            continue;
        }
        const auto inside = std::ranges::lower_bound(known, at);
        if (end < data.size() && data[end] == 0 && (inside == known.end() || *inside >= end)) {
            const std::string s(data.begin() + ptrdiff_t(at), data.begin() + ptrdiff_t(end));
            int letters = 0;
            for (const char c : s) {
                letters = letter(c) ? letters + 1 : 0;
                if (letters == 3) {
                    out.push_back(s);
                    break;
                }
            }
        }
        at = end + 1;
    }
    return out;
}

// The menus are with the code that shows them: how many, their titles, then
// for each how many items and those. `foundAt` is where they start.
std::vector<Menu> findMenus(Bytes image, size_t &foundAt) {
    constexpr uint8_t kItems[] = {1, 5, 6, 4};
    const auto readAt = [&](size_t at) {
        std::vector<Menu> menus;
        const auto next = [&](std::string &s) {
            const std::optional<std::string> found = stringAt(image, at);
            if (!found || found->size() < 4)
                return false;
            s = *found;
            at += s.size() + 1;
            return true;
        };
        ++at;
        for (size_t i = 0; i < std::size(kItems); ++i)
            if (!next(menus.emplace_back().title))
                return std::vector<Menu>();
        for (size_t i = 0; i < std::size(kItems); ++i) {
            if (at >= image.size() || image[at++] != kItems[i])
                return std::vector<Menu>();
            for (int item = 0; item < kItems[i]; ++item)
                if (!next(menus[i].items.emplace_back()))
                    return std::vector<Menu>();
        }
        return menus;
    };
    for (size_t at = 0; at < image.size(); ++at)
        if (image[at] == std::size(kItems))
            if (std::vector<Menu> menus = readAt(at); !menus.empty()) {
                foundAt = at;
                return menus;
            }
    return {};
}

constexpr size_t kPointerBytes = 160;

// An EGA pointer's picture (drawn at 0ca8:06ef): a word for each plane of each
// row, the bright one first, then a mask. Its colours' words have the leftmost
// pixel in their highest bit, its mask's in their low byte's.
Surface readEgaPointer(const uint8_t *bytes) {
    constexpr int kPlanes = 4;
    Surface s;
    s.create(kPointerSize, kPointerSize, PixelFormat::kCLUT8);
    const uint8_t *mask = bytes + size_t(kPointerSize) * kPlanes * 2;
    for (int y = 0; y < kPointerSize; ++y) {
        for (int x = 0; x < kPointerSize; ++x) {
            uint8_t &pixel = s.row(y)[x];
            for (int i = 0; i < kPlanes; ++i)
                pixel = uint8_t(pixel << 1 | (readLE16(bytes + i * 2) >> (15 - x) & 1));
            if (!(mask[y * 2 + x / 8] >> (7 - x % 8) & 1))
                pixel = kSeeThrough;
        }
        bytes += kPlanes * 2;
    }
    return s;
}

// A CGA one (CGACLUE.EXE's 0c25:06f5): its picture, then what stays of the
// screen under it. The glass's handle goes on into the 17th column.
Surface readCgaPointer(const uint8_t *bytes) {
    constexpr int kWidth = 20;
    const Surface picture = cgaPicture(bytes, kWidth, kPointerSize);
    const Surface stays = cgaPicture(bytes + kPointerBytes / 2, kWidth, kPointerSize);
    Surface s;
    s.create(kWidth, kPointerSize, PixelFormat::kCLUT8);
    for (int y = 0; y < kPointerSize; ++y)
        for (int x = 0; x < kWidth; ++x)
            s.row(y)[x] = stays.row(y)[x] ? kSeeThrough : picture.row(y)[x];
    return s;
}

// The places: a position, how many ways and up to six of them, the rest 0.
// No two have one position.
bool readPlaces(const uint8_t *bytes, Board &out) {
    std::array<bool, Board::kPositions> taken = {};
    for (Board::Place &place : out.places) {
        place.position = readLE16(bytes);
        const size_t ways = bytes[2];
        if (place.position >= Board::kPositions || taken[place.position] || ways > kMostWays)
            return false;
        taken[place.position] = true;
        for (size_t i = 0; i < kMostWays; ++i)
            if (i < ways ? bytes[3 + i] >= Board::kPlaces : bytes[3 + i] != 0)
                return false;
        place.ways.assign(bytes + 3, bytes + 3 + ways);
        bytes += kPlaceSize;
    }
    return true;
}

// The tables that follow the places; false if a position in them isn't on the board.
bool readRooms(const uint8_t *bytes, Board &out) {
    bool ok = true;
    const auto position = [&ok](int p) {
        ok = ok && p >= 0 && p < Board::kPositions;
        return uint16_t(p);
    };
    for (size_t room = 0; room < out.standing.size(); ++room)
        for (uint16_t &p : out.standing[room]) // each a signed step from the room's own
            p = position(out.places[Board::kFirstRoom + room].position + int8_t(*bytes++));
    for (Board::Area &area : out.areas) {
        area.first = position(readLE16(bytes));
        area.last = position(readLE16(bytes + 2));
        bytes += 4;
    }
    for (uint16_t &view : out.views) {
        view = position(readLE16(bytes));
        bytes += 2;
    }
    for (Board::Door &door : out.doors) {
        door.place = readLE16(bytes);
        door.inside = position(readLE16(bytes + 2));
        ok = ok && door.place < Board::kPlaces;
        bytes += 4;
    }
    return ok;
}

// The board's small pictures (0152:213a; in CGACLUE.EXE, 0156:1c64). The
// tokens are just before the board; the code that draws the others has each
// kind's size, by which it multiplies a picture's number, and then where they
// start.
bool readPieces(Bytes image, Bytes data, size_t boardAt, Display display, std::vector<Surface> &out) {
    struct Kind {
        int first;
        int count;
        int width;
        int height;
    };
    const bool ega = display == Display::kEga;
    const auto sizeOf = [ega](const Kind &kind) { return size_t(kind.width) * size_t(kind.height) / (ega ? 2 : 4); };
    constexpr Kind kTokens = {kToken, kDiceNumber, 8, 8};
    constexpr Kind kNumbers = {kDiceNumber, 7, 16, 10};
    constexpr Kind kPanels = {kDicePanel, 2, 64, 34};
    const Kind rolling = {kRollingDice, ega ? 6 : 5, ega ? 48 : 40, 26};

    out.resize(kPieces);
    const auto read = [&](const Kind &kind, size_t at) {
        const size_t size = sizeOf(kind);
        if (at > data.size() || size * size_t(kind.count) > data.size() - at)
            return false;
        for (int i = 0; i < kind.count; ++i) {
            const uint8_t *bytes = &data[at + size * size_t(i)];
            out[size_t(kind.first + i)] =
                ega ? planarPicture(bytes, 4, kind.width, kind.height) : cgaPicture(bytes, kind.width, kind.height);
        }
        return true;
    };
    const size_t tokensSize = sizeOf(kTokens) * size_t(kTokens.count);
    if (boardAt < tokensSize || !read(kTokens, boardAt - tokensSize))
        return false;

    // MOV BX, size; IMUL BX, or for the marks SHL AX, CL; then MOV BX, DS; MOV CX, where.
    const auto startAfter = [&](std::initializer_list<uint8_t> code) -> size_t {
        const auto found = std::ranges::search(image, code);
        const size_t end = size_t(found.end() - image.begin());
        return found.empty() || end + 2 > image.size() ? data.size() : readLE16(&image[end]);
    };
    const auto startOf = [&](const Kind &kind) {
        const size_t size = sizeOf(kind);
        return startAfter({0xbb, uint8_t(size), uint8_t(size >> 8), 0xf7, 0xeb, 0x8c, 0xdb, 0xb9});
    };
    for (const Kind &kind : {kNumbers, kPanels, rolling})
        if (!read(kind, startOf(kind)))
            return false;
    // On CGA the one after the dice is wider than they are.
    if (!ega && !read({kTurnDone, 1, 48, 26}, startOf(rolling) + sizeOf(rolling) * size_t(rolling.count)))
        return false;

    // The marks: a bit for each pixel, or two that are both set or neither.
    const size_t markSize = ega ? 8 : 16;
    const size_t marks = startAfter({0xb1, uint8_t(ega ? 3 : 4), 0xd3, 0xe0, 0x8c, 0xdb, 0xb9});
    if (marks + markSize * 2 > data.size())
        return false;
    for (const int mark : {kStepToCome, kStepTaken}) {
        Surface &picture = out[size_t(mark)];
        const uint8_t *bytes = &data[marks + markSize * size_t(mark - kStepToCome)];
        picture = ega ? planarPicture(bytes, 1, kLetterSize, kLetterSize) : cgaPicture(bytes, kLetterSize, kLetterSize);
        for (uint8_t &pixel : picture.pixels)
            pixel = pixel ? kSeeThrough : 0;
    }
    return true;
}

// Where the board is in the program's data.
std::optional<size_t> findBoard(Bytes data, Board &out) {
    for (size_t at = 0; at + kBoardSize <= data.size(); ++at)
        if (readPlaces(&data[at], out) && readRooms(&data[at + kPlacesSize], out))
            return at;
    return std::nullopt;
}

} // namespace

int Board::placeAt(int position) const {
    for (int place = 0; place < kFirstRoom; ++place)
        if (places[size_t(place)].position == position)
            return place;
    const int column = position % kColumns;
    const int row = position / kColumns;
    for (size_t i = 0; i < areas.size(); ++i)
        if (column >= areas[i].first % kColumns && column <= areas[i].last % kColumns &&
            row >= areas[i].first / kColumns && row <= areas[i].last / kColumns)
            return kFirstRoom + int(i);
    return -1;
}

Error readProgramData(const std::vector<uint8_t> &file, Display display, ProgramData &out) {
    out = {};
    GameText &text = out.text;
    DosProgram program;
    if (Error err = readDosProgram(file, program))
        return err;
    const std::optional<uint16_t> segment = dataSegment(program);
    if (!segment)
        return Error::fail("It doesn't start as the game does");
    const Bytes data = Bytes(program.image).subspan(size_t(*segment) * 16);

    // The tables come in this order; one is the names of the screens' files.
    std::vector<std::string> screens;
    const std::pair<std::vector<std::string> *, size_t> order[] = {{&text.about, 19},
                                                                   {&text.players, 5},
                                                                   {&screens, 4},
                                                                   {&text.prompts, 7},
                                                                   {&text.introductions, kSuspects},
                                                                   {&text.suspects, kSuspects},
                                                                   {&text.rooms, kRooms + 1},
                                                                   {&text.weapons, kWeapons},
                                                                   {&text.remarks, 8}};
    const std::vector<std::vector<uint16_t>> tables = pointerTables(program, *segment, data);
    if (tables.size() != std::size(order))
        return Error::fail("Its text isn't found");
    for (size_t i = 0; i < tables.size(); ++i) {
        if (tables[i].size() != order[i].second)
            return Error::fail("Its text isn't found");
        for (const uint16_t at : tables[i]) {
            const std::optional<std::string> s = stringAt(data, at);
            if (!s)
                return Error::fail("Its text is damaged");
            order[i].first->push_back(*s);
        }
    }
    size_t menusAt = 0;
    text.menus = findMenus(program.image, menusAt);
    if (text.menus.empty() || menusAt < kPointerShapes * kPointerBytes)
        return Error::fail("Its menus aren't found");
    // The pointers are just before the menus.
    for (size_t i = 0; i < kPointerShapes; ++i) {
        const uint8_t *bytes = &program.image[menusAt - (kPointerShapes - i) * kPointerBytes];
        out.pointers[i] = display == Display::kEga ? readEgaPointer(bytes) : readCgaPointer(bytes);
    }
    const std::optional<size_t> boardAt = findBoard(data, out.board);
    if (!boardAt)
        return Error::fail("Its board isn't found");
    if (!readPieces(program.image, data, *boardAt, display, out.pieces))
        return Error::fail("The board's small pictures aren't found");
    text.messages = looseStrings(data, tables, *boardAt);
    return Error::success();
}

} // namespace reluva::cluemd
