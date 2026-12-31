// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Writes Director movies and casts for the tests: the chunks of
// docs/engines/director/formats/, with only what a test puts in them.

#pragma once

#include "common/bytes.h"
#include "common/stream.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace reluva::director::test {

using Bytes = std::vector<uint8_t>;
using Chunks = std::vector<std::pair<std::string, Bytes>>;

inline void put32(Bytes &out, uint32_t v) {
    out.resize(out.size() + 4);
    writeLE32(out.data() + out.size() - 4, v);
}

/** A name as a Director file made on Windows has it: backwards. */
inline void putName(Bytes &out, const std::string &name) {
    out.insert(out.end(), name.rbegin(), name.rend());
}

inline void append(Bytes &out, const Bytes &more) {
    out.insert(out.end(), more.begin(), more.end());
}

/** Numbers of two and of four bytes, as the chunks hold them: big-endian. */
///@{
inline Bytes words(std::initializer_list<int> values) {
    MemoryWriteStream out;
    for (const int v : values)
        out.writeUint16BE(uint16_t(v));
    return out.data();
}
inline Bytes longs(std::initializer_list<int64_t> values) {
    MemoryWriteStream out;
    for (const int64_t v : values)
        out.writeUint32BE(uint32_t(v));
    return out.data();
}
///@}

/** Text after its length in a byte. */
inline Bytes counted(const std::string &text) {
    Bytes out = {uint8_t(text.size())};
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

inline Bytes joined(std::initializer_list<Bytes> parts) {
    Bytes out;
    for (const Bytes &part : parts)
        append(out, part);
    return out;
}

/** The number in its file of the first of the chunks given to makeMovieFile. */
constexpr uint32_t kFirstMade = 3;

/**
 * A movie ("MV93") or a cast ("MC95") with `chunks`, a name and its bytes
 * each, after the two of the map; the last record of the map is an unused one.
 */
inline Bytes makeMovieFile(const std::string &kind, const Chunks &chunks) {
    constexpr uint32_t kMap = 44; // after the file's header and `imap`
    const uint32_t records = uint32_t(chunks.size()) + kFirstMade + 1;
    const uint32_t mapSize = 24 + 20 * records;
    Bytes body;
    Bytes map;
    const auto record = [&map](const std::string &name, uint32_t size, uint32_t at) {
        putName(map, name);
        for (const uint32_t v : {size, at, 0U, 0U})
            put32(map, v);
    };
    for (const auto &[name, data] : chunks) {
        record(name, uint32_t(data.size()), kMap + 8 + mapSize + uint32_t(body.size()));
        putName(body, name);
        put32(body, uint32_t(data.size()));
        append(body, data);
        body.resize((body.size() + 1) & ~size_t{1});
    }
    const uint32_t whole = kMap + 8 + mapSize + uint32_t(body.size()) - 8;
    const Bytes theirs = std::move(map);
    map.clear();
    record("RIFX", whole, 0);
    record("imap", 24, 12);
    record("mmap", mapSize, kMap);
    append(map, theirs);
    record("free", 0, 0);

    Bytes out;
    putName(out, "RIFX");
    put32(out, whole);
    putName(out, kind);
    putName(out, "imap");
    put32(out, 24);
    for (const uint32_t v : {1U, kMap, 0x4c7U, 0U, 0U, 0U})
        put32(out, v);
    putName(out, "mmap");
    put32(out, mapSize);
    out.resize(out.size() + 24);
    uint8_t *header = out.data() + kMap + 8;
    writeLE16(header, 24);
    writeLE16(header + 2, 20);
    writeLE32(header + 4, records);
    writeLE32(header + 8, records);
    append(out, map);
    append(out, body);
    return out;
}

/** A list of pieces: how many, where each starts and the last ends, then the pieces. */
inline Bytes makePieces(const std::vector<Bytes> &pieces) {
    MemoryWriteStream out;
    out.writeUint16BE(uint16_t(pieces.size()));
    uint32_t at = 0;
    for (const Bytes &piece : pieces) {
        out.writeUint32BE(at);
        at += uint32_t(piece.size());
    }
    out.writeUint32BE(at);
    Bytes made = out.data();
    for (const Bytes &piece : pieces)
        append(made, piece);
    return made;
}

/** A member to put in a file. */
struct MadeMember {
    int number = 1;
    int kind = 1;
    std::string name;
    Bytes details;
    Chunks media;
    int script = 0;
    std::string outside = {}; ///< a digital video's film
};

inline Bytes makeMember(const MadeMember &member) {
    const Bytes common = joined({longs({20, 0, 0, 0, member.script}),
                                 makePieces({{}, counted(member.name), counted("C:\\"), counted(member.outside)})});
    return joined(
        {longs({member.kind, int64_t(common.size()), int64_t(member.details.size())}), common, member.details});
}

/**
 * The chunks of a file with a cast, for makeMovieFile: what belongs to
 * what, the members, a stage of 64 by 48 in colour 255, and `more`.
 */
inline Chunks makeCast(const std::vector<MadeMember> &members, const Chunks &more = {}) {
    int first = members.empty() ? 1 : members[0].number;
    int last = first;
    for (const MadeMember &member : members) {
        first = std::min(first, member.number);
        last = std::max(last, member.number);
    }
    MemoryWriteStream list;
    std::vector<uint32_t> numbers(size_t(last - first) + 1);
    Chunks theirs;
    Bytes keys;
    uint32_t count = 0;
    uint32_t next = kFirstMade + 3; // after `KEY*`, `CAS*` and `DRCF`
    for (const MadeMember &member : members) {
        const uint32_t chunk = next++;
        numbers[size_t(member.number - first)] = chunk;
        theirs.emplace_back("CASt", makeMember(member));
        for (const auto &[name, data] : member.media) {
            put32(keys, next++);
            put32(keys, chunk);
            putName(keys, name);
            theirs.emplace_back(name, data);
            ++count;
        }
    }
    for (const uint32_t number : numbers)
        list.writeUint32BE(members.empty() ? 0 : number);
    Bytes header;
    put32(header, 12U | 12U << 16);
    put32(header, count);
    put32(header, count);
    Chunks chunks = {{"KEY*", joined({header, keys})},
                     {"CAS*", list.data()},
                     {"DRCF", words({84, 0x163c, 0, 0, 48, 64, first, last, 0, 0, 0, 0, 0, 255, 24})}};
    chunks.insert(chunks.end(), theirs.begin(), theirs.end());
    chunks.insert(chunks.end(), more.begin(), more.end());
    return chunks;
}

/** A bitmap's own part; `rowBytes` is of a 1-bit one if `depth` is 1. */
inline Bytes bitmapDetails(int width, int height, int depth, int rowBytes, int palette = -101) {
    Bytes out = words({depth == 1 ? rowBytes : rowBytes | 0x8000, 10, 20, 10 + height, 20 + width, 0, 0, 0, 0,
                       10 + height / 2, 20 + width / 2});
    if (depth != 1)
        append(out, joined({{0, uint8_t(depth)}, words({-1, palette})}));
    return out;
}

/** A sprite's record: its member, and where and how large it is. With a blend it is mixed, whatever its ink. */
inline Bytes makeSprite(int cast, int member, int x, int y, int width, int height, int ink = 0, int blend = 0,
                        int attached = 0) {
    return joined({{16, uint8_t(ink | 0x80), 255, 0}, // stretched to the size
                   words({cast, member}),
                   longs({attached}),
                   words({y, x, height, width}),
                   {0, uint8_t(blend), uint8_t(blend ? 0x10 : 0), 0}});
}

/** A tempo's record: `kind` is -10 for frames a second. */
inline Bytes makeTempo(int number, int kind = -10) {
    return joined({longs({0}), words({number}), {uint8_t(kind), 0}});
}

/** What a frame changes: bytes at a place in the channels' table. */
struct Change {
    int at = 0;
    Bytes bytes;
};

/** The place of a sprite's record in the table. The first channel is 1. */
constexpr int spriteAt(int channel) {
    return (channel + 5) * 24;
}

/** A score of these frames; `items` go after its list of spans, from number 2 on. */
inline Bytes makeScore(const std::vector<std::vector<Change>> &frames, const std::vector<uint32_t> &spans = {},
                       const std::vector<Bytes> &items = {}, int channels = 126) {
    MemoryWriteStream table;
    for (const std::vector<Change> &frame : frames) {
        uint32_t size = 2;
        for (const Change &change : frame)
            size += 4 + uint32_t(change.bytes.size());
        table.writeUint16BE(uint16_t(size));
        for (const Change &change : frame) {
            table.writeUint16BE(uint16_t(change.bytes.size()));
            table.writeUint16BE(uint16_t(change.at));
            table.write(change.bytes.data(), uint32_t(change.bytes.size()));
        }
    }
    const Bytes first =
        joined({longs({20 + int64_t(table.size()), 20, 0}), words({11, 24, channels, 0}), table.data()});
    MemoryWriteStream list;
    list.writeUint32BE(uint32_t(spans.size()));
    for (const uint32_t span : spans)
        list.writeUint32BE(span);
    std::vector<Bytes> all = {first, list.data()};
    all.insert(all.end(), items.begin(), items.end());
    MemoryWriteStream starts;
    Bytes pieces;
    for (const Bytes &item : all) {
        starts.writeUint32BE(uint32_t(pieces.size()));
        append(pieces, item);
    }
    // Room for two more items than there are.
    for (int i = 0; i < 3; ++i)
        starts.writeUint32BE(uint32_t(pieces.size()));
    const int64_t room = int64_t(all.size()) + 3;
    const int64_t size = 24 + int64_t(starts.size()) + int64_t(pieces.size());
    return joined({longs({size, -3, 12, int64_t(all.size()), room, int64_t(pieces.size())}), starts.data(), pieces});
}

/** Labels, by their frames. */
inline Bytes makeLabels(const std::vector<std::pair<int, std::string>> &labels) {
    Bytes out = words({int(labels.size())});
    std::string text;
    for (const auto &[frame, name] : labels) {
        append(out, words({frame, int(text.size())}));
        text += name;
    }
    append(out, words({0, int(text.size())}));
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

/** The casts a movie links, by the names their files had, after its own. */
inline Bytes makeCastList(const std::vector<std::string> &names) {
    std::vector<Bytes> pieces = {{}, counted("Internal"), {}, {}, {}};
    for (const std::string &name : names)
        for (const Bytes &piece : {counted(name), counted("D:\\Made\\" + name + ".cst"), Bytes(), Bytes()})
            pieces.push_back(piece);
    return joined({longs({12, int64_t(names.size()) + 1}), words({4, 0}), makePieces(pieces)});
}

/** The casts that a cast's film loops use, for its `ccl `. */
inline Bytes makeLinks(const std::vector<std::string> &names) {
    std::vector<Bytes> pieces;
    for (const std::string &name : names)
        pieces.push_back(joined({words({0}), counted("D:\\Made\\" + name + ".cst"), {0}}));
    return joined({longs({4}), makePieces(pieces)});
}

/** A handler to put in a script, everything by the names' numbers. */
struct MadeHandler {
    int name = 0;
    std::vector<int> parameters;
    std::vector<int> locals;
    Bytes code;
};

/** A movie script. */
inline Bytes makeScript(const std::vector<MadeHandler> &handlers, const std::vector<std::string> &literals = {},
                        const std::vector<int> &properties = {}, const std::vector<int> &globals = {},
                        int literalKind = 1) {
    constexpr uint32_t kHeader = 92;
    Bytes body;
    const auto place = [&body](const Bytes &bytes) {
        const uint32_t at = kHeader + uint32_t(body.size());
        append(body, bytes);
        return at;
    };
    const auto placeNames = [&](const std::vector<int> &names) {
        Bytes bytes;
        for (const int name : names)
            append(bytes, words({name}));
        return place(bytes);
    };
    const uint32_t propertiesAt = placeNames(properties);
    const uint32_t globalsAt = placeNames(globals);
    Bytes records;
    for (const MadeHandler &handler : handlers) {
        const uint32_t code = place(handler.code);
        const uint32_t parameters = placeNames(handler.parameters);
        const uint32_t locals = placeNames(handler.locals);
        Bytes record = joined({words({handler.name, 0}), longs({int64_t(handler.code.size()), code}),
                               words({int(handler.parameters.size())}), longs({parameters}),
                               words({int(handler.locals.size())}), longs({locals})});
        record.resize(42);
        append(records, record);
    }
    const uint32_t handlersAt = place(records);
    Bytes list;
    Bytes values;
    for (const std::string &literal : literals) {
        append(list, longs({literalKind, int64_t(values.size())}));
        append(values, longs({int64_t(literal.size()) + 1}));
        values.insert(values.end(), literal.begin(), literal.end());
        values.push_back(0);
    }
    const uint32_t literalsAt = place(list);
    const uint32_t valuesAt = place(values);
    Bytes header(38);
    append(header, longs({2}));
    header.resize(60);
    append(header, words({int(properties.size())}));
    append(header, longs({propertiesAt}));
    append(header, words({int(globals.size())}));
    append(header, longs({globalsAt}));
    append(header, words({int(handlers.size())}));
    append(header, longs({handlersAt}));
    append(header, words({int(literals.size())}));
    append(header, longs({literalsAt, int64_t(values.size()), valuesAt}));
    return joined({header, body});
}

/** The same script as a sprite's or a frame's: its handlers aren't for all. */
inline Bytes makeAttached(Bytes script) {
    constexpr ptrdiff_t kKind = 38;
    std::fill_n(script.begin() + kKind, 4, uint8_t{0});
    return script;
}

/** The chunks of a file's scripts, to go into it from chunk number `at` on. */
inline Chunks makeScripts(uint32_t at, const std::vector<std::string> &names, const std::vector<Bytes> &scripts) {
    Bytes namesList = joined({longs({0, 0, 0, 0}), words({20, int(names.size())})});
    for (const std::string &name : names)
        append(namesList, counted(name));
    // The first place in the list is an empty one, as a script that is gone leaves.
    Bytes context = joined({longs({0, 0, int64_t(scripts.size()) + 1, 0}), words({18}), longs({0, -1, 0})});
    Chunks chunks;
    for (size_t i = 0; i < scripts.size(); ++i) {
        append(context, longs({0, int64_t(at) + 2 + int64_t(i), 0}));
        chunks.emplace_back("Lscr", scripts[i]);
    }
    chunks.insert(chunks.begin(), {{"Lctx", context}, {"Lnam", namesList}});
    return chunks;
}

/** A sound's `sndH`. */
inline Bytes soundHeader(int rate, int bits, int channels, int frames) {
    MemoryWriteStream out;
    std::vector<uint32_t> fields(89);
    fields[1] = uint32_t(frames * channels * bits / 8);
    fields[9] = uint32_t(frames);
    fields[11] = uint32_t(rate);
    fields[17] = uint32_t(bits);
    fields[19] = uint32_t(channels);
    for (const uint32_t field : fields)
        out.writeUint32BE(field);
    return out.data();
}

/** A field's `STXT`, all in one style: font 21, bold, 12 points, red. */
inline Bytes makeText(const std::string &text) {
    const Bytes style = joined({words({1}), longs({0}), words({16, 12, 21}), {1, 0}, words({12, 0xffff, 0, 0})});
    Bytes out = longs({12, int64_t(text.size()), int64_t(style.size())});
    out.insert(out.end(), text.begin(), text.end());
    append(out, style);
    return out;
}

} // namespace reluva::director::test
