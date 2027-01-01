// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/level.h"

#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFirstLine = "tilepuzzle level 2";
// Without colours or signs' messages: one switch worked every gate.
constexpr std::string_view kOldFirstLine = "tilepuzzle level 1";
constexpr std::string_view kPieceFirstLine = "tilepuzzle piece 1";
constexpr std::string_view kSidesDigits = "0123456789abcdef"; // a cell's thin walls: 1 up, 2 right, 4 down, 8 left
constexpr std::string_view kDirectionWords[] = {"up", "right", "down", "left"};
constexpr size_t kSolutionLine = 100; // characters, so that a diff stays readable

bool directionFromWord(std::string_view word, Direction &out) {
    for (Direction d : kDirections)
        if (kDirectionWords[size_t(d)] == word) {
            out = d;
            return true;
        }
    return false;
}

bool colorFromWord(std::string_view word, int &out) {
    for (int c = 0; c < kLinkColors; ++c)
        if (kLinkWords[size_t(c)] == word) {
            out = c;
            return true;
        }
    return false;
}

bool colorFromLetter(char letter, int &out) {
    for (int c = 0; c < kLinkColors; ++c)
        if (kLinkWords[size_t(c)][0] == letter) {
            out = c;
            return true;
        }
    return false;
}

// "sign <column> <row> <message>" or "door <column> <row> <level's file>", the text to the line's end.
Error readText(const LineReader &in, const std::vector<std::string_view> &words, Level &level) {
    const bool sign = words[0] == "sign";
    int x = 0;
    int y = 0;
    if (words.size() < 4 || !parseNumber(words[1], x) || !parseNumber(words[2], y))
        return in.fail(sign ? "a sign's message is written as sign <column> <row> <message>"
                            : "a level door's level is written as door <column> <row> <its file>");
    if (!level.inside(x, y) || level.ground(x, y) != (sign ? Ground::kSign : Ground::kLevelDoor))
        return in.fail(sign ? "there's no sign in that cell" : "there's no level door in that cell");
    if (!(sign ? level.message(x, y) : level.door(x, y)).empty())
        return in.fail(sign ? "this sign has a message already" : "this door has a level already");
    const std::string text(in.line().substr(size_t(words[3].data() - in.line().data())));
    if (sign)
        level.setMessage(x, y, text);
    else
        level.setDoor(x, y, text);
    return Error::success();
}

// "gate <column> <row> <gems>".
Error readGate(const LineReader &in, const std::vector<std::string_view> &words, Level &level) {
    int x = 0;
    int y = 0;
    int gems = 0;
    if (words.size() != 4 || !parseNumber(words[1], x) || !parseNumber(words[2], y) || !parseNumber(words[3], gems) ||
        gems < 1 || gems > kMostGateGems)
        return in.fail("a gem gate's gems are written as gate <column> <row> <1 to " + std::to_string(kMostGateGems) +
                       ">");
    if (!level.inside(x, y) || level.ground(x, y) != Ground::kGemGate)
        return in.fail("there's no gem gate in that cell");
    if (level.ownGateGems(x, y) > 0)
        return in.fail("this gem gate has a number already");
    level.setGateGems(x, y, gems);
    return Error::success();
}

// "lever <column> <row> <turn>".
Error readLever(const LineReader &in, const std::vector<std::string_view> &words, Level &level) {
    int x = 0;
    int y = 0;
    int turn = 0;
    if (words.size() != 4 || !parseNumber(words[1], x) || !parseNumber(words[2], y) || !parseNumber(words[3], turn) ||
        turn < 1 || turn > kLastTurn)
        return in.fail("a lever's turn is written as lever <column> <row> <1 to " + std::to_string(kLastTurn) + ">");
    if (!level.inside(x, y) || level.ground(x, y) != Ground::kLever)
        return in.fail("there's no lever in that cell");
    if (level.leverTurn(x, y) > 1)
        return in.fail("this lever has a turn already");
    level.setLeverTurn(x, y, turn);
    return Error::success();
}

Error readCreature(const LineReader &in, const std::vector<std::string_view> &words, Level &level) {
    ThingKind kind;
    if (!creatureFromWord(words[0], kind))
        return in.fail("unknown creature \"" + std::string(words[0]) + "\"");
    int x = 0;
    int y = 0;
    Direction facing;
    if (words.size() < 4 || words.size() > 5 || !parseNumber(words[1], x) || !parseNumber(words[2], y) ||
        !directionFromWord(words[3], facing))
        return in.fail("a creature is written as <name> <column> <row> <up, right, down or left>");
    int color = 0;
    if (words.size() == 5 && (!isLinked(kind) || !colorFromWord(words[4], color)))
        return in.fail("only a golem has a colour, one of red, blue, green, yellow, purple and cyan");
    if (!level.inside(x, y))
        return in.fail("the creature is outside the level");
    if (level.thing(x, y).kind != ThingKind::kNone)
        return in.fail("the creature is on another thing");
    level.setThing(x, y, {kind, facing, uint8_t(color)});
    return Error::success();
}

} // namespace

Level::Level(int width, int height)
    : _width(width), _height(height), _ground(size_t(width) * size_t(height), Ground::kFloor), _colors(_ground.size()),
      _things(_ground.size()), _thinWalls(_ground.size()) {
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            if (x == 0 || y == 0 || x == width - 1 || y == height - 1)
                setGround(x, y, Ground::kWall);
}

void Level::setGround(int x, int y, Ground ground, int linkColor) {
    const size_t i = index(x, y);
    if (!hasText(ground) || ground != _ground[i])
        _texts.erase(i);
    _ground[i] = ground;
    _colors[i] = isLinked(ground) ? uint8_t(linkColor) : uint8_t(0);
}

void Level::setThing(int x, int y, Thing thing) {
    if (!isLinked(thing.kind))
        thing.linkColor = 0;
    _things[index(x, y)] = thing;
}

void Level::setThinWall(int x, int y, Direction side, bool there) {
    const auto set = [&](int atX, int atY, Direction d) {
        if (!inside(atX, atY))
            return;
        uint8_t &sides = _thinWalls[index(atX, atY)];
        sides = there ? uint8_t(sides | 1 << int(d)) : uint8_t(sides & ~(1 << int(d)));
    };
    set(x, y, side);
    set(x + stepX(side), y + stepY(side), turned(side, 2));
}

void Level::setThinWalls(int x, int y, uint8_t sides) {
    for (const Direction side : kDirections)
        setThinWall(x, y, side, (sides >> int(side) & 1) != 0);
}

std::string Level::text(int x, int y) const {
    const auto at = _texts.find(index(x, y));
    return at == _texts.end() ? std::string() : at->second;
}

void Level::setText(int x, int y, Ground of, const std::string &text) {
    if (ground(x, y) != of)
        return;
    // Without spaces around it, as its file has it.
    const size_t first = text.find_first_not_of(' ');
    if (first == std::string::npos)
        _texts.erase(index(x, y));
    else
        _texts[index(x, y)] = text.substr(first, text.find_last_not_of(' ') + 1 - first);
}

std::string Level::signText(int x, int y) const {
    const std::string own = message(x, y);
    return own.empty() ? hint : own;
}

int Level::ownGateGems(int x, int y) const {
    int gems = 0;
    return ground(x, y) == Ground::kGemGate && parseNumber(text(x, y), gems) ? gems : 0;
}

int Level::gateGems(int x, int y) const {
    const int own = ownGateGems(x, y);
    return own > 0 ? own : gemsToOpen();
}

int Level::leverTurn(int x, int y) const {
    int turn = 0;
    return ground(x, y) == Ground::kLever && parseNumber(text(x, y), turn) ? turn : 1;
}

bool Level::leadsTo(int x, int y, int &toX, int &toY) const {
    const size_t from = index(x, y);
    for (size_t step = 1; step < _ground.size(); ++step) {
        const size_t i = (from + step) % _ground.size();
        if (_ground[i] != Ground::kTeleporter || _colors[i] != _colors[from])
            continue;
        toX = int(i % size_t(_width));
        toY = int(i / size_t(_width));
        return true;
    }
    return false;
}

void Level::copyCell(int x, int y, const Level &from, int fromX, int fromY) {
    const std::string text = from.text(fromX, fromY);
    const Thing t = from.thing(fromX, fromY);
    const Ground g = from.ground(fromX, fromY);
    const uint8_t sides = from.thinWalls(fromX, fromY);
    setGround(x, y, g, from.linkColor(fromX, fromY));
    setText(x, y, g, text);
    setThing(x, y, t);
    setThinWalls(x, y, sides);
}

void Level::rearrange(int newWidth, int newHeight, int dx, int dy) {
    const Level from = *this;
    _width = newWidth;
    _height = newHeight;
    _ground.assign(size_t(newWidth) * size_t(newHeight), Ground::kFloor);
    _colors.assign(_ground.size(), 0);
    _things.assign(_ground.size(), {});
    _thinWalls.assign(_ground.size(), 0);
    _texts.clear();
    for (int y = 0; y < newHeight; ++y)
        for (int x = 0; x < newWidth; ++x)
            if (from.inside(x - dx, y - dy))
                copyCell(x, y, from, x - dx, y - dy);
}

int Level::count(ThingKind kind) const {
    return int(std::count_if(_things.begin(), _things.end(), [kind](const Thing &t) { return t.kind == kind; }));
}

bool parseMedals(std::string_view text, MedalMoves &out) {
    const std::vector<std::string_view> words = splitWords(text);
    MedalMoves m;
    if (words.size() != 3 || !parseNumber(words[0], m.gold) || !parseNumber(words[1], m.silver) ||
        !parseNumber(words[2], m.bronze) || m.gold == 0 || m.gold > m.silver || m.silver > m.bronze)
        return false;
    out = m;
    return true;
}

std::string medalText(const MedalMoves &medals) {
    return std::to_string(medals.gold) + " " + std::to_string(medals.silver) + " " + std::to_string(medals.bronze);
}

namespace {

// Whether a line of that name is about a level's cells, and so in a piece's file as well.
bool isOfCells(std::string_view key) {
    return key == "size" || key == "ground" || key == "colors" || key == "edges" || key == "things";
}

// A level's file or a piece's, after its first line.
Error parseLines(LineReader &in, bool piece, Level &out) {
    const int smallest = piece ? 1 : kMinLevelSize;
    Level level;
    bool sized = false;
    bool ground = false;
    bool things = false;
    // One grid of the level's size, each cell given to `take`.
    const auto readGrid = [&](const char *what, const auto &take) {
        if (!sized)
            return in.fail("\"size:\" has to come before the grids");
        for (int y = 0; y < level.height(); ++y) {
            if (!in.nextRaw())
                return in.fail(std::string(what) + " has too few rows");
            if (in.line().size() != size_t(level.width()))
                return in.fail(std::string(what) + ": this row has " + std::to_string(in.line().size()) +
                               " cells, not " + std::to_string(level.width()));
            for (int x = 0; x < level.width(); ++x)
                if (!take(x, y, in.line()[size_t(x)]))
                    return in.fail(std::string(what) + ": unknown code '" + in.line()[size_t(x)] + "' at column " +
                                   std::to_string(x));
        }
        return Error::success();
    };
    while (in.next()) {
        std::string_view key;
        std::string_view value;
        if (!splitKey(in.line(), key, value)) {
            if (!things)
                return in.fail("expected \"<name>: <value>\"");
            const std::vector<std::string_view> words = splitWords(in.line());
            if (words.empty())
                continue;
            if (Error err = words[0] == "sign" || words[0] == "door" ? readText(in, words, level)
                            : words[0] == "gate"                     ? readGate(in, words, level)
                            : words[0] == "lever"                    ? readLever(in, words, level)
                                                                     : readCreature(in, words, level))
                return err;
        } else if (piece && !isOfCells(key)) {
            return in.fail("a piece has no \"" + std::string(key) + ":\"");
        } else if (key == "title") {
            level.title = value;
        } else if (key == "hint") {
            level.hint = value;
        } else if (key == "gems") {
            if (value == "all")
                level.gemsNeeded = -1;
            else if (!parseNumber(value, level.gemsNeeded))
                return in.fail("\"gems:\" is \"all\" or a number");
        } else if (key == "time") {
            if (!parseNumber(value, level.timeLimit))
                return in.fail("\"time:\" is a number of seconds");
        } else if (key == "medals") {
            if (!parseMedals(value, level.medals))
                return in.fail("\"medals:\" is the most moves for gold, silver and bronze, the fewest first");
        } else if (key == "dark") {
            if (value != "yes" && value != "no")
                return in.fail("\"dark:\" is \"yes\" or \"no\"");
            level.dark = value == "yes";
        } else if (key == "size") {
            const std::vector<std::string_view> words = splitWords(value);
            int w = 0;
            int h = 0;
            if (words.size() != 2 || !parseNumber(words[0], w) || !parseNumber(words[1], h) ||
                std::min(w, h) < smallest || std::max(w, h) > kMaxLevelSize)
                return in.fail("\"size:\" is a width and a height, each " + std::to_string(smallest) + " to " +
                               std::to_string(kMaxLevelSize));
            if (sized)
                return in.fail("\"size:\" is given twice");
            level.rearrange(w, h, 0, 0);
            sized = true;
        } else if (key == "ground") {
            const Error err = readGrid("ground", [&level](int x, int y, char code) {
                Ground g;
                if (!groundFromCode(code, g))
                    return false;
                level.setGround(x, y, g);
                return true;
            });
            if (err)
                return err;
            ground = true;
        } else if (key == "colors") {
            if (!ground)
                return in.fail("\"ground:\" has to come before \"colors:\"");
            const Error err = readGrid("colors", [&level](int x, int y, char code) {
                int color = 0;
                const Ground g = level.ground(x, y);
                if (code != '.' && (!isLinked(g) || !colorFromLetter(code, color)))
                    return false;
                level.setGround(x, y, g, color);
                return true;
            });
            if (err)
                return err;
        } else if (key == "edges") {
            const Error err = readGrid("edges", [&level](int x, int y, char code) {
                const size_t sides = code == '.' ? 0 : kSidesDigits.find(code);
                if (sides == std::string_view::npos)
                    return false;
                for (const Direction side : kDirections)
                    if ((sides >> int(side) & 1) != 0)
                        level.setThinWall(x, y, side, true);
                return true;
            });
            if (err)
                return err;
        } else if (key == "things") {
            const Error err = readGrid("things", [&level](int x, int y, char code) {
                ThingKind kind;
                if (!thingFromCode(code, kind))
                    return false;
                level.setThing(x, y, {kind, Direction::kNone});
                return true;
            });
            if (err)
                return err;
            things = true;
        } else if (key == "solution") {
            level.solution += value; // over as many lines as it takes
        } else {
            return in.fail("unknown name \"" + std::string(key) + "\"");
        }
    }
    if (!ground || !things)
        return in.fail(std::string("there's no \"") + (ground ? "things" : "ground") + ":\" grid");
    out = std::move(level);
    return Error::success();
}

} // namespace

Error parseLevel(std::string_view text, Level &out) {
    LineReader in(text);
    if (!in.next() || (in.line() != kFirstLine && in.line() != kOldFirstLine))
        return in.fail("a level file starts with \"" + std::string(kFirstLine) + "\"");
    return parseLines(in, false, out);
}

namespace {

// The lines of a level's size, its grids, creatures and texts.
std::string writeCells(const Level &level) {
    std::string out = "size: " + std::to_string(level.width()) + " " + std::to_string(level.height());
    out += "\nground:\n";
    std::string colors;
    std::string edges;
    std::string things;
    std::string creatures;
    std::string texts;
    bool linked = false;
    bool divided = false;
    for (int y = 0; y < level.height(); ++y) {
        for (int x = 0; x < level.width(); ++x) {
            const Ground g = level.ground(x, y);
            out += info(g).code;
            linked |= isLinked(g);
            colors += isLinked(g) ? kLinkWords[size_t(level.linkColor(x, y))][0] : '.';
            const uint8_t sides = level.thinWalls(x, y);
            divided |= sides != 0;
            edges += sides != 0 ? kSidesDigits[sides] : '.';
            if (const std::string message = level.message(x, y); !message.empty())
                texts += "sign " + std::to_string(x) + " " + std::to_string(y) + " " + message + "\n";
            if (const std::string file = level.door(x, y); !file.empty())
                texts += "door " + std::to_string(x) + " " + std::to_string(y) + " " + file + "\n";
            if (const int gems = level.ownGateGems(x, y); gems > 0)
                texts += "gate " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(gems) + "\n";
            if (const int turn = level.leverTurn(x, y); turn > 1)
                texts += "lever " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(turn) + "\n";
            const Thing t = level.thing(x, y);
            things += info(isCreature(t.kind) ? ThingKind::kNone : t.kind).code;
            if (isCreature(t.kind))
                creatures += std::string(info(t.kind).word) + " " + std::to_string(x) + " " + std::to_string(y) + " " +
                             std::string(kDirectionWords[size_t(t.facing)]) +
                             (isLinked(t.kind) ? std::string(" ") + kLinkWords[t.linkColor] : "") + "\n";
        }
        out += '\n';
        colors += '\n';
        edges += '\n';
        things += '\n';
    }
    if (linked)
        out += "colors:\n" + colors;
    if (divided)
        out += "edges:\n" + edges;
    return out + "things:\n" + things + creatures + texts;
}

} // namespace

std::string writeLevel(const Level &level) {
    std::string out(kFirstLine);
    out += "\ntitle: " + level.title;
    out += "\nhint: " + level.hint;
    out += "\ngems: " + (level.gemsNeeded < 0 ? std::string("all") : std::to_string(level.gemsNeeded));
    out += "\ntime: " + std::to_string(level.timeLimit);
    if (level.medals.gold > 0)
        out += "\nmedals: " + medalText(level.medals);
    if (level.dark)
        out += "\ndark: yes";
    out += "\n" + writeCells(level);
    for (size_t at = 0; at < level.solution.size(); at += kSolutionLine)
        out += "solution: " + level.solution.substr(at, kSolutionLine) + "\n";
    return out;
}

Error parsePiece(std::string_view text, Level &out) {
    LineReader in(text);
    if (!in.next() || in.line() != kPieceFirstLine)
        return in.fail("a piece's file starts with \"" + std::string(kPieceFirstLine) + "\"");
    return parseLines(in, true, out);
}

std::string writePiece(const Level &piece) {
    return std::string(kPieceFirstLine) + "\n" + writeCells(piece);
}

} // namespace reluva::tilepuzzle
