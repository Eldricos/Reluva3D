// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Texts page: the program's own text that Reluva knows the place of,
// then every list of texts in the game's files, written out.
//   Left/Right: previous/next list   Home/End: first/last
//   Up/Down, Page Up/Page Down: its lines

#include "engines/carmen/pages/pages.h"

namespace reluva::carmen {

namespace {

class TextPage : public Page {
public:
    explicit TextPage(const GameData &data) : _data(data) {
        for (const Resource &resource : data.resources())
            if (resource.kind == ResourceKind::kTexts || resource.kind == ResourceKind::kDictionary)
                _lists.push_back(resource);
        select();
    }

    const char *name() const override { return "Texts"; }

    void handleKey(uint32_t key) override {
        if (stepThrough(key, int(_lists.size()) + 1, _current))
            select();
        else
            _texts.handleKey(key);
    }

    void draw(Surface &screen) override {
        fillRect(screen, {0, 0, kPageW, kViewH}, {24, 24, 32});
        _texts.draw(screen);
        drawInfo(screen, _title + "   " + std::to_string(_current + 1) + "/" + std::to_string(_lists.size() + 1),
                 "Left/Right: list   Up/Down: lines   Tab: next page");
    }

private:
    void select() {
        std::vector<std::string> lines;
        const auto add = [&](const std::string &mark, const std::string &text) {
            const auto wrapped = wrapText(text, _texts.columns() - int(mark.size()));
            for (size_t i = 0; i < wrapped.size(); ++i)
                lines.push_back((i ? std::string(mark.size(), ' ') : mark) + wrapped[i]);
        };
        if (!_current) {
            _title = std::string(kProgram) + ", the version";
            add("", _data.program().text(Text::kAbout));
            _texts.show(std::move(lines));
            return;
        }
        const Resource &resource = _lists[size_t(_current - 1)];
        _title = std::string(dataFileName(resource.file)) + " " + std::to_string(resource.id);
        TextList list;
        if (Error err = readTexts(_data.bytes(resource), list)) {
            add("", err.message);
        } else {
            _title += ", counted as " + std::to_string(list.count);
            for (size_t i = 0; i < list.strings.size(); ++i) {
                std::string mark = std::to_string(i + 1) + ". ";
                mark.insert(0, 5 - mark.size(), ' ');
                add(mark, _data.writeOut(list.strings[i], nameMarks()));
            }
        }
        _texts.show(std::move(lines));
    }

    const GameData &_data;
    TextPanel _texts{{8, 8, kPageW - 8, kViewH - 4}};
    std::vector<Resource> _lists;
    int _current = 0;
    std::string _title;
};

} // namespace

std::unique_ptr<Page> makeTextPage(const GameData &data) {
    return std::make_unique<TextPage>(data);
}

} // namespace reluva::carmen
