// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Read as Star Trek.exe reads it (0x40d9f0): leading tabs, spaces, CR and
// LF skipped (0x5dfc60, its set at 0x64ab20), a line starting '}' ending
// the object, one without '=' skipped, key and value split at the first
// '='. A field holds an object as its class's property says (0x40db31);
// where the class table doesn't know the key, as for classes that read
// their text themselves, when a '{' line follows, which agrees with the
// properties on every field of the game's files
// (tools/stawayteam-re/stat_text_kinds.py).

#include "engines/stawayteam/formats/text_object.h"

#include "engines/stawayteam/formats/object_schema.h"

#include <charconv>
#include <cstdlib>
#include <map>

namespace reluva::stawayteam {

namespace {

// The text's lines, one at a time, with their numbers for errors.
class Lines {
public:
    explicit Lines(std::string_view text) : _text(text) {}

    // The next line without its line end and leading blanks, or nothing at
    // the text's end.
    std::optional<std::string_view> next() {
        if (_at >= _text.size())
            return std::nullopt;
        size_t end = _text.find('\n', _at);
        if (end == std::string_view::npos)
            end = _text.size();
        std::string_view line = _text.substr(_at, end - _at);
        _at = end + 1;
        ++_number;
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        const size_t start = line.find_first_not_of("\t \r\n");
        return start == std::string_view::npos ? std::string_view() : line.substr(start);
    }

    // The next line that isn't blank, without taking it.
    std::optional<std::string_view> peek() {
        const size_t at = _at;
        const int number = _number;
        std::optional<std::string_view> line;
        while ((line = next()) && line->empty()) {}
        _at = at;
        _number = number;
        return line;
    }

    int number() const { return _number; }

private:
    std::string_view _text;
    size_t _at = 0;
    int _number = 0;
};

// What a field holds, by its class's property where the table knows it.
// An object held in place has no class named, and is always there.
enum class Holds { kUnknown, kValue, kObject, kInline };

Holds holding(Saved saved) {
    if (saved == Saved::kInline)
        return Holds::kInline;
    return saved == Saved::kObject || saved == Saved::kObjects || saved == Saved::kArray ? Holds::kObject
                                                                                         : Holds::kValue;
}

// A class's properties by name, its own before its parents'.
const std::map<std::string_view, const PropertySchema *> *propertiesByName(std::string_view className) {
    static const auto kTable = [] {
        std::map<std::string_view, std::map<std::string_view, const PropertySchema *>> table;
        for (const ClassSchema &cls : allClasses()) {
            auto &names = table[cls.name];
            const std::vector<const PropertySchema *> props = propertiesOf(cls);
            // A name's group before its '/' isn't in the text's key.
            for (auto it = props.rbegin(); it != props.rend(); ++it) {
                const std::string_view name = (*it)->name;
                if (!name.empty())
                    names.emplace(name.substr(name.rfind('/') + 1), *it);
            }
        }
        return table;
    }();
    const auto it = kTable.find(className);
    return it == kTable.end() ? nullptr : &it->second;
}

// `arrayOf` is the property an Array object is the value of, for its items.
Holds holds(const TextObject &object, std::string_view key, const PropertySchema *arrayOf) {
    if (object.className == "Array") {
        if (key == "Item Count" || key == "Array Count")
            return Holds::kValue;
        if (!arrayOf || arrayOf->element == Saved::kUnknown)
            return Holds::kUnknown;
        return holding(arrayOf->element);
    }
    const auto *names = propertiesByName(object.className);
    if (!names)
        return Holds::kUnknown;
    const auto it = names->find(key);
    if (it == names->end() || it->second->saved == Saved::kUnknown)
        return Holds::kUnknown;
    return holding(it->second->saved);
}

// `byClass`: an object its owner's property holds, whose first line the
// game takes for its '{' if it is one, else the line after, whatever it
// holds (0x40da65).
Error readBlock(Lines &lines, TextObject &out, int depth, const PropertySchema *arrayOf, bool byClass) {
    // Deeper than any of the game's files go (49) by far: a guard against a
    // damaged file, not a limit of the format.
    constexpr int kMaxDepth = 256;
    if (depth > kMaxDepth)
        return Error::fail("line " + std::to_string(lines.number()) + ": objects nested too deep");
    std::optional<std::string_view> line;
    while ((line = lines.next()) && line->empty()) {}
    if (byClass && line && *line != "{")
        while ((line = lines.next()) && line->empty()) {}
    else if (!line || *line != "{")
        return Error::fail("line " + std::to_string(lines.number()) + ": no '{' after " + out.className);
    if (!line)
        return Error::fail("the text ends inside " + out.className);
    for (;;) {
        line = lines.next();
        if (!line)
            return Error::fail("the text ends inside " + out.className);
        if (!line->empty() && line->front() == '}')
            return Error::success();
        const size_t equals = line->find('=');
        if (equals == std::string_view::npos)
            continue;
        TextField field;
        field.key = std::string(line->substr(0, equals));
        field.value = std::string(line->substr(equals + 1));
        // A property holding an object reads the lines after it as one;
        // one with no class named has none, but for one held in place
        // (0x40e508). Another field's '{', if any, has no '=' and is
        // skipped, the lines after it the owner's fields.
        const Holds kind = holds(out, field.key, arrayOf);
        const PropertySchema *inner = nullptr;
        const bool held = kind == Holds::kInline || (kind == Holds::kObject && !field.value.empty());
        if (held && out.className != "Array") {
            const auto *names = propertiesByName(out.className);
            const PropertySchema *prop = names->at(field.key);
            inner = prop->saved == Saved::kArray ? prop : nullptr;
        }
        const auto after = kind == Holds::kUnknown ? lines.peek() : std::nullopt;
        if (held || (after && *after == "{")) {
            field.object = std::make_unique<TextObject>();
            field.object->className = field.value;
            if (Error err = readBlock(lines, *field.object, depth + 1, inner, held))
                return err;
        }
        out.fields.push_back(std::move(field));
    }
}

void writeBlock(const TextObject &object, int depth, std::string &out) {
    const std::string indent(size_t(depth), '\t');
    out += indent + "{\r\n";
    for (const TextField &field : object.fields) {
        out += indent + '\t' + field.key + '=' + field.value + "\r\n";
        if (field.object)
            writeBlock(*field.object, depth + 1, out);
    }
    out += indent + "}\r\n";
}

} // namespace

const TextField *TextObject::field(std::string_view key) const {
    for (const TextField &f : fields)
        if (f.key == key)
            return &f;
    return nullptr;
}

const std::string *TextObject::value(std::string_view key) const {
    const TextField *f = field(key);
    return f ? &f->value : nullptr;
}

const TextObject *TextObject::object(std::string_view key) const {
    const TextField *f = field(key);
    return f ? f->object.get() : nullptr;
}

std::optional<long> TextObject::integer(std::string_view key) const {
    const std::string *v = value(key);
    if (!v || v->empty())
        return std::nullopt;
    long n = 0;
    const auto [end, ec] = std::from_chars(v->data(), v->data() + v->size(), n);
    if (ec != std::errc() || end != v->data() + v->size())
        return std::nullopt;
    return n;
}

std::optional<double> TextObject::number(std::string_view key) const {
    const std::string *v = value(key);
    if (!v || v->empty())
        return std::nullopt;
    // The game writes '.' for the decimal point, as strtod reads it in the
    // "C" locale every program starts in (nothing in Reluva changes it).
    char *end = nullptr;
    const double n = std::strtod(v->c_str(), &end);
    if (end != v->c_str() + v->size())
        return std::nullopt;
    return n;
}

std::vector<const TextField *> TextObject::items() const {
    std::vector<const TextField *> out;
    for (size_t i = 0; i < fields.size(); ++i) {
        const TextField &f = fields[i];
        if (i == 0 && !f.object && (f.key == "Item Count" || f.key == "Array Count"))
            continue;
        out.push_back(&f);
    }
    return out;
}

Error readTextObject(std::string_view text, TextObject &out) {
    out = TextObject{};
    Lines lines(text);
    std::optional<std::string_view> line;
    while ((line = lines.next()) && line->empty()) {}
    if (!line)
        return Error::fail("no object: the text is empty");
    if (line->find('=') != std::string_view::npos || *line == "{")
        return Error::fail("line " + std::to_string(lines.number()) + ": no class name before the object");
    out.className = std::string(*line);
    return readBlock(lines, out, 0, nullptr, false);
}

Error readTextObjects(std::string_view text, std::vector<TextObject> &out) {
    out.clear();
    Lines lines(text);
    std::optional<std::string_view> line;
    while ((line = lines.next())) {
        if (line->empty())
            continue;
        if (line->find('=') != std::string_view::npos || *line == "{")
            return Error::fail("line " + std::to_string(lines.number()) + ": no class name before the object");
        TextObject object;
        object.className = std::string(*line);
        if (Error err = readBlock(lines, object, 0, nullptr, false))
            return err;
        out.push_back(std::move(object));
    }
    return out.empty() ? Error::fail("no object: the text is empty") : Error::success();
}

std::string writeTextObject(const TextObject &object) {
    std::string out = object.className + "\r\n";
    writeBlock(object, 0, out);
    return out;
}

void addValue(TextObject &o, const std::string &key, const std::string &value) {
    TextField &f = o.fields.emplace_back();
    f.key = key;
    f.value = value;
}

TextObject &addObject(TextObject &o, const std::string &key, const std::string &className) {
    TextField &f = o.fields.emplace_back();
    f.key = key;
    f.value = className;
    f.object = std::make_unique<TextObject>();
    f.object->className = className;
    return *f.object;
}

void setValue(TextObject &o, const std::string &key, const std::string &value) {
    for (TextField &f : o.fields)
        if (f.key == key && !f.object) {
            f.value = value;
            return;
        }
    addValue(o, key, value);
}

std::unique_ptr<TextObject> copyTextObject(const TextObject &object,
                                           std::map<const TextObject *, TextObject *> *copies) {
    auto out = std::make_unique<TextObject>();
    out->className = object.className;
    out->fields.reserve(object.fields.size());
    for (const TextField &f : object.fields) {
        TextField &field = out->fields.emplace_back();
        field.key = f.key;
        field.value = f.value;
        if (f.object)
            field.object = copyTextObject(*f.object, copies);
    }
    if (copies)
        (*copies)[&object] = out.get();
    return out;
}

} // namespace reluva::stawayteam
