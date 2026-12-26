// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/formats/story.h"

#include "common/text.h"
#include "engines/platformer/formats/text_file.h"

namespace reluva::platformer {

namespace {

bool placeNamed(const std::string &name, PicturePlace &out) {
    const struct {
        const char *name;
        PicturePlace place;
    } kPlaces[] = {{"above", PicturePlace::kAbove},
                   {"left", PicturePlace::kLeft},
                   {"right", PicturePlace::kRight},
                   {"full", PicturePlace::kFull}};
    for (const auto &p : kPlaces)
        if (name == p.name) {
            out = p.place;
            return true;
        }
    return false;
}

// Blank lines at a page's ends aren't part of it: they only set the markup apart.
std::string trimmedLines(const std::vector<std::string> &lines) {
    size_t first = 0;
    size_t last = lines.size();
    while (first < last && text::trim(lines[first]).empty())
        ++first;
    while (last > first && text::trim(lines[last - 1]).empty())
        --last;
    std::string out;
    for (size_t i = first; i < last; ++i)
        out += (i > first ? "\n" : "") + lines[i];
    return out;
}

} // namespace

std::vector<StoryPage> parseStory(std::string_view text, std::vector<std::string> *problems, std::vector<int> *starts) {
    std::vector<StoryPage> pages;
    std::vector<int> begun;
    int start = 1;
    if (starts)
        starts->clear();
    StoryPage page;
    std::vector<std::string> lines;
    bool marked = false; // the file has markup, so that its pages' ends are trimmed
    const auto finish = [&] {
        page.text = trimmedLines(lines);
        if (!page.text.empty() || !page.picture.empty()) {
            pages.push_back(page);
            begun.push_back(start);
        }
        page = {};
        lines.clear();
    };
    int number = 0;
    for (std::string line : text::split(std::string(text), '\n')) {
        ++number;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::string trimmed = text::trim(line);
        if (trimmed == "[page]") {
            marked = true;
            finish();
            start = number;
            continue;
        }
        if (trimmed == "[picture]" || (trimmed.starts_with("[picture ") && trimmed.back() == ']')) {
            marked = true;
            std::vector<std::string> words;
            if (trimmed.size() > 10)
                splitWords(trimmed.substr(9, trimmed.size() - 10), words);
            PicturePlace place = PicturePlace::kAbove;
            if (words.empty() || words.size() > 2 || !plainFileName(words[0]) ||
                (words.size() == 2 && !placeNamed(words[1], place))) {
                if (problems)
                    problems->push_back(text::format("line %d: a picture is [picture <file>.png], then above, left, "
                                                     "right or full",
                                                     number));
                continue;
            }
            // A picture begins a page, unless nothing's on this one yet.
            if (!page.picture.empty() || !trimmedLines(lines).empty()) {
                finish();
                start = number;
            }
            page.picture = words[0];
            page.place = place;
            continue;
        }
        lines.push_back(line);
    }
    if (!marked) {
        // As the game always read it, whole.
        if (text::trim(std::string(text)).empty())
            return {};
        if (starts)
            *starts = {1};
        // Its line breaks as the editor types them: \r\n as \n.
        std::string whole;
        whole.reserve(text.size());
        for (size_t at = 0; at < text.size(); ++at)
            if (!(text[at] == '\r' && at + 1 < text.size() && text[at + 1] == '\n'))
                whole += text[at];
        return {{{}, PicturePlace::kAbove, std::move(whole)}};
    }
    finish();
    if (starts)
        *starts = std::move(begun);
    return pages;
}

} // namespace reluva::platformer
