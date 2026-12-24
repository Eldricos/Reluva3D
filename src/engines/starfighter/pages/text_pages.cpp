// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Classes page: each kind of object and weapon, with its settings. The
// Texts page: every text file as it is.
//   Left/Right: a page back or on

#include "common/events.h"
#include "common/text.h"
#include "engines/starfighter/formats/class_file.h"
#include "engines/starfighter/pages/pages.h"

namespace reluva::starfighter {

namespace {

class LinesPage : public Page {
public:
    LinesPage(Surface &screen, const GameData &data, std::initializer_list<const char *> endings) : Page(screen, data) {
        for (const char *ending : endings)
            for (const GameData::File *file : data.filesEnding(ending)) {
                _files.push_back(file);
                _names.push_back(file->name);
            }
    }

protected:
    /** Fills `_lines` from the file, which has been read. */
    virtual Error linesOf(const std::vector<uint8_t> &bytes) = 0;

    Error load(size_t index, uint64_t) override {
        _lines.clear();
        _first = 0;
        std::vector<uint8_t> bytes;
        if (Error err = data().read(*_files[index], bytes))
            return err;
        _size = bytes.size();
        return linesOf(bytes);
    }

    bool pressed(uint32_t key, uint64_t) override {
        if (key == key::kRight && _first + linesShown() < _lines.size())
            _first += linesShown();
        else if (key == key::kLeft)
            _first = _first > linesShown() ? _first - linesShown() : 0;
        else
            return false;
        return true;
    }

    void draw(Surface &view, uint64_t, std::string &line1, std::string &) override {
        drawLines(view, _lines, _first);
        line1 = text::format("%zu bytes, from line %zu of %zu", _size, _first + 1, _lines.size());
    }

    std::vector<std::string> _lines;

private:
    std::vector<const GameData::File *> _files;
    size_t _first = 0;
    size_t _size = 0;
};

class ClassPage : public LinesPage {
public:
    ClassPage(Surface &screen, const GameData &data) : LinesPage(screen, data, {".c3po"}) {}

    const char *name() const override { return "Classes"; }

protected:
    Error linesOf(const std::vector<uint8_t> &bytes) override {
        ClassFile file;
        if (Error err = readClassFile(bytes, file))
            return err;
        _lines.push_back(file.name + ", a " + file.parent + (file.weapon ? " (a weapon)" : ""));
        if (!file.model.empty())
            _lines.push_back("model " + file.model);
        for (const ClassFile::Level &level : file.levels) {
            _lines.emplace_back();
            _lines.push_back(level.name);
            for (const ClassFile::Setting &setting : level.settings)
                _lines.push_back(text::format("    %-28s %s", setting.name.c_str(), setting.shown().c_str()));
        }
        if (!file.weapons.empty())
            _lines.insert(_lines.end(), {"", "weapons"});
        for (const ClassFile::Weapon &weapon : file.weapons)
            _lines.push_back("    " + weapon.group + ": " + weapon.name + ", a " + weapon.weaponClass + " at " +
                             weapon.mount);
        return Error::success();
    }
};

class TextPage : public LinesPage {
public:
    TextPage(Surface &screen, const GameData &data)
        : LinesPage(screen, data,
                    {".con", ".wrl", ".scene", ".flt", ".ai", ".page", ".catalog", ".font", ".ctrl", ".game", ".info",
                     ".credits"}) {}

    const char *name() const override { return "Texts"; }

protected:
    Error linesOf(const std::vector<uint8_t> &bytes) override {
        const std::string all(bytes.begin(), bytes.end());
        for (std::string line : text::split(all, '\n')) {
            std::string wide;
            for (const char c : line)
                if (c == '\t')
                    wide.append(4 - wide.size() % 4, ' ');
                else if (c != '\r')
                    wide += c;
            _lines.push_back(std::move(wide));
        }
        return Error::success();
    }
};

} // namespace

std::unique_ptr<Page> makeClassPage(Surface &screen, const GameData &data) {
    return std::make_unique<ClassPage>(screen, data);
}

std::unique_ptr<Page> makeTextPage(Surface &screen, const GameData &data) {
    return std::make_unique<TextPage>(screen, data);
}

} // namespace reluva::starfighter
