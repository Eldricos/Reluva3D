// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/two_da.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <cstring>

namespace reluva::odyssey {

namespace {

constexpr size_t kSignatureSize = 8; // "2DA V2.b" or "2DA V2.0"

// A row whose quote is left open runs on into the lines after it, so a few
// bytes of a text table can give far more cells than that (0x4146a6). The
// game's largest has 40,720.
constexpr size_t kMostTextCells = size_t(1) << 24;

// The place of a text table's cell that a row leaves out before its last
// word, which takes the default.
constexpr size_t kDefaultCell = SIZE_MAX;

// The places a binary table's cell offset, of 16 bits, can name.
constexpr size_t kOffsets = size_t(1) << 16;

bool isLineEnd(uint8_t c) {
    return c == '\n' || c == '\r';
}

bool isBlank(uint8_t c) {
    return c == ' ' || c == '\t';
}

// Where the program reads a table's text, and how many bytes it takes to be
// left from there. That count can be short of the data's end, or past it.
struct Cursor {
    size_t at = 0;
    size_t left = 0;
};

// The program's three readers of a table's text, which both forms go through
// before the binary form's labels. Past the data's end they read NULs, where
// the program would read on.
class TextReader {
public:
    TextReader(const uint8_t *data, size_t size) : _data(data), _size(size) {}

    // Line ends, and the blanks of a line that has nothing else, are passed
    // over; the blanks before a line's first word stay (0x4137a0).
    void skipLines(Cursor &c) const {
        const uint8_t *data = _data + c.at;
        const size_t left = std::min(c.left, _size - c.at);
        size_t skipped = 0;
        size_t scanned = 0;
        while (scanned < left && (isLineEnd(data[scanned]) || isBlank(data[scanned]))) {
            skipped = scanned;
            while (skipped < left && isLineEnd(data[skipped]))
                ++skipped;
            scanned = skipped;
            while (scanned < left && isBlank(data[scanned]))
                ++scanned;
            if (scanned == left)
                skipped = scanned;
        }
        c.at += skipped;
        c.left -= skipped;
    }

    // The bytes to the next line end (0x413610).
    size_t lineLength(const Cursor &c) const {
        const size_t left = std::min(c.left, _size - c.at);
        size_t n = 0;
        while (n < left && !isLineEnd(_data[c.at + n]))
            ++n;
        return n;
    }

    // A word, as the program splits one (0x413640): after one NUL and then
    // blanks, a run in double quotes, which a line end doesn't stop, or a run
    // to a blank, line end or NUL. The count isn't charged for that NUL nor
    // for an opening quote, so a quote left open takes a byte past the count:
    // the line end, where the count is a line's. Tabs are passed over past the
    // count too, which then wraps round, as the program's does. False when
    // there's no word. `out` points into the data, where the word's bytes
    // lie in a row.
    bool word(Cursor &c, std::string_view &out) const {
        out = {};
        if (c.left == 0)
            return false;
        size_t p = c.at;
        if (byteAt(p) == 0)
            ++p;
        size_t blanks = 0;
        while ((blanks < c.left && byteAt(p) == ' ') || byteAt(p) == '\t') {
            ++p;
            ++blanks;
        }
        c.left -= blanks;
        size_t taken = 0;
        if (byteAt(p) == '"') {
            ++p;
            const size_t start = std::min(p, _size);
            while (taken < c.left && byteAt(p) != 0 && byteAt(p) != '"') {
                ++p;
                ++taken;
            }
            out = view(start, taken);
            if (byteAt(p) == '"') {
                ++p;
                ++taken;
            }
        } else {
            const size_t start = std::min(p, _size);
            while (taken < c.left && byteAt(p) != 0 && !isBlank(byteAt(p)) && !isLineEnd(byteAt(p))) {
                ++p;
                ++taken;
            }
            out = view(start, taken);
        }
        c.at = std::min(p, _size);
        c.left -= taken;
        return taken > 0;
    }

    // After a word on what's left of the table, which the count can then
    // pass: Reluva stops at the data's end.
    void clamp(Cursor &c) const { c.left = std::min(c.left, _size - c.at); }

private:
    uint8_t byteAt(size_t p) const { return p < _size ? _data[p] : 0; }
    std::string_view view(size_t at, size_t size) const {
        return std::string_view(reinterpret_cast<const char *>(_data) + at, size);
    }

    const uint8_t *_data;
    size_t _size;
};

// A binary table's label, which ends at a tab or a NUL (0x41430a, 0x41435a).
// False if it runs past the end.
bool nextLabel(const uint8_t *data, size_t &p, size_t size, std::string_view &label, bool &endsInNul) {
    const size_t start = p;
    while (p < size && data[p] != '\t' && data[p] != 0)
        ++p;
    if (p == size)
        return false;
    label = std::string_view(reinterpret_cast<const char *>(data + start), p - start);
    endsInNul = data[p] == 0;
    ++p;
    return true;
}

} // namespace

void TwoDA::clear() {
    _binary = false;
    _partedByNuls = false;
    _columns.clear();
    _rowLabels.clear();
    _text.clear();
    _cells.clear();
    _rowStarts.clear();
    _default.clear();
    _stringsField = 0;
    _stringsBytes = 0;
}

Error TwoDA::parse(const std::vector<uint8_t> &data) {
    clear();
    if (data.size() < kSignatureSize || std::memcmp(data.data(), "2DA ", 4) != 0)
        return Error::fail("not a 2DA table: no 2DA signature");
    const std::string_view version(reinterpret_cast<const char *>(data.data()) + 4, 4);
    if (version != "V2.b" && version != "V2.0")
        return Error::fail("not a 2DA table: version " + std::string(version) + ", not V2.b or V2.0");
    _binary = version == "V2.b";
    Error err = parseTables(data.data(), data.size());
    if (err) {
        clear();
        return Error::fail("bad 2DA table: " + err.message);
    }
    return err;
}

Error TwoDA::open(const std::filesystem::path &path) {
    clear();
    std::vector<uint8_t> data;
    if (!readFile(path, data))
        return Error::fail("Can't read " + path.string());
    if (Error err = parse(data))
        return Error::fail(path.string() + ": " + err.message);
    return Error::success();
}

// As the program's loader (0x4140a0), which reads the first lines alike in
// both forms.
Error TwoDA::parseTables(const uint8_t *data, size_t size) {
    const TextReader text(data, size);
    Cursor c{kSignatureSize, size - kSignatureSize};
    text.skipLines(c);

    // The text form's default line is looked for in both (0x41416c). The count
    // left is cut by the whole line, though the place moves by less, so what a
    // line holds past the default's value cuts as much off the table's end.
    const size_t firstLine = text.lineLength(c);
    Cursor line{c.at, firstLine};
    std::string_view word;
    text.word(line, word);
    const std::string first = text::toUpper(word);
    const bool defaultLine = first == "DEFAULT:" || first == "DEFAULT";
    if (first == "DEFAULT:") {
        if (_binary)
            return Error::fail("its first column label is DEFAULT:, which the program takes for a default's line");
        text.word(line, word);
        _default = word;
        c.at = line.at;
        c.left -= firstLine;
    } else if (first == "DEFAULT") {
        // With the colon apart, the line is read again as the column labels
        // (0x4141b5).
        text.word(line, word);
        if (word == ":")
            text.word(line, word);
        else if (word.starts_with(':'))
            word.remove_prefix(1);
        _default = word;
        c.left -= firstLine;
    }
    text.skipLines(c);

    // The program counts the columns on the labels' line, then takes that many
    // labels (0x414291).
    Cursor count{c.at, text.lineLength(c)};
    size_t columns = 0;
    while (text.word(count, word))
        ++columns;
    if (columns == 0)
        return Error::fail(defaultLine ? "after its DEFAULT line the program finds no column labels"
                                       : "it has no column labels");
    return _binary ? parseBinary(data, size, c.at, columns) : parseText(data, size, c.at, c.left, columns);
}

Error TwoDA::parseBinary(const uint8_t *data, size_t size, size_t p, size_t columns) {
    std::string_view label;
    bool endsInNul = false;
    for (;;) {
        // The program passes over the byte after the labels it counted,
        // whatever it is (0x41432a): a line end there, which ends the line
        // they're counted on, does as the list's NUL.
        if (_columns.size() == columns && p < size && isLineEnd(data[p])) {
            ++p;
            break;
        }
        if (!nextLabel(data, p, size, label, endsInNul))
            return Error::fail("its column labels run past the end");
        if (label.empty() && endsInNul)
            break; // the NUL that ends the list, which the program passes over unread
        _partedByNuls |= endsInNul;
        _columns.emplace_back(label);
    }
    // A label with a space, a quote first, or none between two tabs.
    if (_columns.size() != columns)
        return Error::fail("the program would count its column labels as " + std::to_string(columns) + ", not " +
                           std::to_string(_columns.size()));

    if (size - p < 4)
        return Error::fail("it ends before its row count");
    const uint32_t rows = readLE32(data + p);
    p += 4;
    // Each row's label takes a byte at least, before its cells' two each.
    const uint64_t cells = uint64_t(rows) * _columns.size();
    if (rows > size - p || cells * 2 + 2 > size - p - rows)
        return Error::fail(std::to_string(rows) + " rows of " + std::to_string(_columns.size()) +
                           " columns run past the end");
    _rowLabels.reserve(rows);
    for (uint32_t r = 0; r < rows; ++r) {
        if (!nextLabel(data, p, size, label, endsInNul))
            return Error::fail("its row labels run past the end");
        _partedByNuls |= endsInNul;
        _rowLabels.emplace_back(label);
    }
    if (cells * 2 + 2 > size - p)
        return Error::fail("its cells' offsets run past the end");

    const uint8_t *offsets = data + p;
    p += size_t(cells) * 2;
    // The program skips this field and reads each cell to its NUL (0x414383),
    // so it's kept only to be checked.
    _stringsField = readLE16(data + p);
    p += 2;
    // The strings are held once: a cell's text can be any tail of them,
    // and many cells can share one.
    _stringsBytes = size - p;
    _text.assign(reinterpret_cast<const char *>(data + p), _stringsBytes);
    // Each place a 16-bit offset can name gets its NUL in one pass from the
    // last, so cells reading tails of one long string don't each scan it.
    std::vector<size_t> nuls(std::min(_stringsBytes, kOffsets));
    size_t next = nuls.empty() ? std::string::npos : _text.find('\0', nuls.size() - 1);
    for (size_t at = nuls.size(); at-- > 0;) {
        if (_text[at] == 0)
            next = at;
        nuls[at] = next;
    }
    _cells.reserve(size_t(cells));
    for (size_t i = 0; i < cells; ++i) {
        const size_t at = readLE16(offsets + 2 * i);
        const size_t nul = at < nuls.size() ? nuls[at] : std::string::npos;
        if (nul == std::string::npos)
            return Error::fail("row " + std::to_string(i / _columns.size()) + ", column " +
                               _columns[i % _columns.size()] + ": its text runs past the end");
        _cells.push_back({at, nul - at});
    }
    _rowStarts.reserve(size_t(rows) + 1);
    for (size_t r = 0; r <= rows; ++r)
        _rowStarts.push_back(r * _columns.size());
    return Error::success();
}

// The text form, which BioWare's document describes but no table of the
// game's is in.
Error TwoDA::parseText(const uint8_t *data, size_t size, size_t at, size_t left, size_t columns) {
    const TextReader text(data, size);
    Cursor c{at, left};
    // The labels are taken to the first place with no word, on what's left
    // rather than the line (0x4143f9): a quote left open runs on.
    std::string_view word;
    while (text.word(c, word)) {
        text.clamp(c);
        _columns.push_back(text::toLower(word));
    }
    text.clamp(c);
    if (_columns.size() > columns)
        return Error::fail("a quoted column label runs on past its line, which the program would overrun its " +
                           std::to_string(columns) + " labels with");
    _columns.resize(columns);

    // A row a line, to the end of what the count leaves (0x414462). Its words
    // are read on what's left, so a quote left open runs on; the next row
    // starts on the next line all the same.
    text.skipLines(c);
    size_t rows = 0;
    for (Cursor line = c; line.left != 0; ++rows) {
        const size_t length = text.lineLength(line);
        line.at += length;
        line.left -= length;
        text.skipLines(line);
    }
    if (uint64_t(rows) * columns > kMostTextCells)
        return Error::fail(std::to_string(rows) + " rows of " + std::to_string(columns) +
                           " columns come to more than " + std::to_string(kMostTextCells) + " cells");
    _text.assign(reinterpret_cast<const char *>(data), size);
    _rowLabels.reserve(rows);
    _rowStarts.reserve(rows + 1);
    _rowStarts.push_back(0);
    while (c.left != 0) {
        const size_t length = text.lineLength(c);
        Cursor row = c;
        text.word(row, word);
        _rowLabels.push_back(text::toLower(word));
        // Words past the last column are left out; a row cut short takes the
        // default for the rest (0x41468a), which is held once, in _default.
        // A word can follow a missing one: a NUL where a word would start
        // gives none, and the next word passes over it.
        size_t missing = 0;
        for (size_t i = 0; i < columns; ++i) {
            const Cursor before = row;
            if (!text.word(row, word)) {
                if (row.at == before.at && row.left == before.left)
                    break; // it reads the same from here: no word follows
                ++missing;
                continue;
            }
            _cells.insert(_cells.end(), missing, Span{kDefaultCell, 0});
            missing = 0;
            if (word == "****")
                _cells.push_back({});
            else
                _cells.push_back({size_t(word.data() - reinterpret_cast<const char *>(data)), word.size()});
        }
        _rowStarts.push_back(_cells.size());
        c.at += length;
        c.left -= length;
        text.skipLines(c);
    }
    return Error::success();
}

int TwoDA::columnIndex(std::string_view label) const {
    for (size_t i = 0; i < _columns.size(); ++i)
        if (text::equalsIgnoreCase(_columns[i], label))
            return int(i);
    return -1;
}

int TwoDA::rowIndex(std::string_view label) const {
    for (size_t i = 0; i < _rowLabels.size(); ++i)
        if (text::equalsIgnoreCase(_rowLabels[i], label))
            return int(i);
    return -1;
}

std::string_view TwoDA::cell(size_t row, size_t column) const {
    if (row >= rows() || column >= _columns.size())
        return _default;
    const size_t index = _rowStarts[row] + column;
    if (index >= _rowStarts[row + 1] || _cells[index].at == kDefaultCell)
        return _default;
    return std::string_view(_text).substr(_cells[index].at, _cells[index].size);
}

std::string_view TwoDA::cell(size_t row, std::string_view column) const {
    const int index = columnIndex(column);
    return index < 0 ? std::string_view(_default) : cell(row, size_t(index));
}

size_t TwoDA::cellBytes() const {
    return _text.capacity() + _cells.capacity() * sizeof(Span) + _rowStarts.capacity() * sizeof(size_t);
}

} // namespace reluva::odyssey
