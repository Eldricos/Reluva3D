// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/script.h"

#include "engines/gamepp/formats/fields.h"

#include <algorithm>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kNameSize = 22;
constexpr uint32_t kMostArguments = 8; // by the room for them in GamePPSysArgList (0x513fc0)
constexpr uint32_t kSmallestData = 4;  // what a number in a list takes, for one that's empty

/** The parts of a script, each read as the program's own class for it reads it. */
class Reader {
public:
    explicit Reader(std::span<const uint8_t> data) : _f(data) {}

    // In the order GamePPSysObjectTemplate has them (0x6c17a0).
    bool read(Script &out) {
        version(1, 1);
        version(0);
        const std::span<const uint8_t> attributes = _f.bytes(size_t(_f.count(4)) * 4);
        out.attributes.assign(attributes.begin(), attributes.end());
        version(0);
        out.flags.resize(_f.count(12));
        for (Script::Flag &flag : out.flags) {
            flag.name = _f.string();
            flag.bits = _f.u32();
            flag.options.resize(_f.count(8));
            for (auto &[name, number] : flag.options) {
                name = _f.string();
                number = _f.u32();
            }
        }
        version(0);
        out.references.resize(_f.count(4));
        for (int32_t &id : out.references)
            id = _f.i32();
        version(1, 1);
        out.names.resize(_f.count(kNameSize + 12));
        for (Script::Name &n : out.names)
            readName(n);
        list(out.variables, [this](Script::Variable &v) {
            version(0);
            v.value = _f.u32();
            v.flag = _f.flag();
            readData(v.data);
        });
        const auto structure = [this](Script::Structure &s) {
            version(0);
            s.words = _f.u32();
            readData(s.data);
        };
        list(out.structures, structure);
        list(out.arrays, [this](Script::Array &a) {
            version(0);
            a.sizeName = _f.u32();
            a.value = _f.u32();
            a.flag = _f.flag();
            readData(a.data);
        });
        list(out.structureArrays, structure);
        list(out.resources, [this](Script::Resource &r) {
            version(1, 1);
            r.kind = _f.u32();
            r.file = _f.string();
            r.folder = _f.string();
            r.id = _f.i32();
            readData(r.data);
        });
        sections(out.events, nullptr, [this](Script::Event &e) {
            version(0);
            e.kind = {_f.i32(), _f.i32()};
            readSection(e.section);
        });
        sections(out.messages, nullptr, [this](Script::Message &m) {
            version(2, 2);
            m.unknown = _f.i32();
            _f.flag();
            readArguments(m.arguments);
            readSection(m.section);
        });
        sections(out.threads, nullptr, [this](Script::Thread &t) {
            sections(t.states, &t.name, [this](Script::State &s) {
                version(0);
                s.unknown = _f.i32();
                readSection(s.section);
            });
        });
        return good() && _f.whole();
    }

private:
    bool good() const { return !_bad && !_f.failed(); }

    // Every part starts with its class's version; only the retail files' are read.
    void version(uint32_t least, uint32_t most = 0) {
        const uint32_t v = _f.u32();
        _bad = _bad || v < least || v > most;
    }

    // Numbered items: each number, -1 for one deleted, then the item.
    template<typename Item, typename Read>
    void items(std::vector<std::optional<Item>> &out, uint32_t count, Read read) {
        for (uint32_t i = 0; i < count && good(); ++i) {
            if (_f.i32() < 0) {
                out.emplace_back();
                continue;
            }
            read(out.emplace_back().emplace());
        }
    }

    template<typename Item, typename Read>
    void list(std::vector<std::optional<Item>> &out, Read read) {
        version(1, 1);
        items(out, _f.count(kSmallestData), read);
    }

    // A list that can have a name, and two numbers with it.
    template<typename Item, typename Read>
    void sections(std::vector<std::optional<Item>> &out, std::string *name, Read read) {
        version(1, 1);
        const uint32_t count = _f.u32();
        if (_f.flag()) {
            _f.u32();
            _f.u32();
            const std::string its = _f.string();
            if (name)
                *name = its;
        }
        items(out, _f.fits(count, kSmallestData), read);
    }

    void readName(Script::Name &n) {
        const std::span<const uint8_t> name = _f.bytes(kNameSize);
        n.name.assign(name.begin(), std::find(name.begin(), name.end(), uint8_t(0)));
        n.object = _f.u32();
        n.number = _f.u16();
        n.library = _f.u16();
        n.type = _f.u16();
        n.id = _f.u16();
    }

    void readData(Script::Data &d) {
        version(0);
        d.type = _f.u32();
        d.offset = _f.u32();
        d.unknown[0] = _f.u32();
        d.id = _f.u32();
        d.unknown[1] = _f.u32();
        d.flags = {_f.flag(), _f.flag()};
        d.name = _f.string();
    }

    void readArguments(std::vector<Script::Argument> &out) {
        version(1, 1);
        const uint32_t n = _f.u32();
        _bad = _bad || n > kMostArguments;
        if (!good())
            return;
        out.resize(n);
        for (Script::Argument &a : out)
            a.type = _f.u32();
        for (Script::Argument &a : out)
            a.number = _f.u32();
        _f.bytes(n); // a byte for each; not worked out
        for (Script::Argument &a : out)
            a.name = _f.string();
    }

    void readSection(Script::Section &s) {
        version(0);
        for (int32_t &n : s.unknown)
            n = _f.i32();
        s.name = _f.string();
        const uint32_t hasCode = _f.u32();
        _bad = _bad || hasCode > 1;
        if (!good() || !hasCode)
            return;
        Script::Code code;
        readCode(code);
        s.code = std::move(code);
    }

    void readCode(Script::Code &c) {
        version(0);
        c.lines = _f.u32();
        _f.u32(); // not worked out
        const uint32_t end = _f.u32();
        const uint32_t start = _f.u32();
        _bad = _bad || start > end;
        if (!good())
            return;
        c.words.resize(_f.fits(end - start, 4));
        for (uint32_t &w : c.words)
            w = _f.u32();
        _bad = _bad || !linesFit(c);
    }

    // Whether the lines follow each other, each with room for its library.
    static bool linesFit(const Script::Code &c) {
        if (c.lines > c.words.size())
            return false;
        size_t next = c.words.size();
        for (uint32_t i = c.lines; i-- > 0;) {
            const uint32_t at = c.words[i];
            if (at < c.lines || at >= next || next - at < 2)
                return false;
            next = at;
        }
        return true;
    }

    Fields _f;
    bool _bad = false;
};

} // namespace

Error readScript(std::span<const uint8_t> data, Script &out) {
    out = Script();
    return Reader(data).read(out) ? Error::success() : Error::fail("its parts don't fit it");
}

std::string textIn(std::span<const uint32_t> words) {
    std::string out;
    const size_t length = words.empty() ? 0 : words[0] & 0xff;
    for (size_t i = 1; i <= length && i / 4 < words.size(); ++i)
        out += char(words[i / 4] >> (i % 4 * 8));
    return out;
}

ScriptLine lineOf(const Script::Code &code, uint32_t line) {
    // As far as the next: a line has its length too, but one of the
    // game's own has it spoilt (MP07's Booter, "Lookup 4pCPU Pos").
    const size_t start = code.words[line];
    const size_t end = line + 1 < code.lines ? code.words[line + 1] : code.words.size();
    const std::span<const uint32_t> words = std::span(code.words).subspan(start, end - start);
    ScriptLine out;
    out.library = words[1];
    // Only a header with its length in it is whole.
    if ((words[0] >> 16 & 0x3f) == words.size()) {
        out.off = (words[0] & 0x40000000) != 0;
        out.inStep = (words[0] & 0x10000000) != 0;
        out.indent = uint8_t(words[0] >> 12 & 0xf);
    }
    out.words = words.subspan(2);
    return out;
}

} // namespace reluva::gamepp
