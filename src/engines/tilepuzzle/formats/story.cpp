// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/story.h"

#include "engines/tilepuzzle/formats/game_files.h"
#include "engines/tilepuzzle/formats/text_file.h"

#include <algorithm>
#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFirstLine = "tilepuzzle story 1";

} // namespace

bool StoryPage::empty() const {
    return picture.empty() && std::all_of(lines.begin(), lines.end(), [](const std::string &line) {
               return line.find_first_not_of(' ') == std::string::npos;
           });
}

bool Story::empty() const {
    return std::all_of(pages.begin(), pages.end(), [](const StoryPage &page) { return page.empty(); });
}

Error parseStory(std::string_view text, Story &out) {
    LineReader in(text);
    if (!in.next() || in.line() != kFirstLine)
        return in.fail("a story starts with \"" + std::string(kFirstLine) + "\"");
    Story story;
    while (in.next()) {
        std::string_view key;
        std::string_view value;
        if (!splitKey(in.line(), key, value))
            return in.fail("expected \"<name>: <value>\"");
        if (key == "text") {
            // With its spaces, which splitKey takes off: a line may start further in.
            std::string_view line = in.line().substr(key.size() + 1);
            line.remove_prefix(line.starts_with(' ') ? 1 : 0);
            // One after the last word of a full row would start another.
            line.remove_suffix(line.size() - (line.find_last_not_of(' ') + 1));
            story.pages.back().lines.emplace_back(line);
        } else if (key == "page") {
            if (story.pages.size() == kMostPages)
                return in.fail("a story has " + std::to_string(kMostPages) + " pages at most");
            story.pages.emplace_back();
        } else if (key == "picture") {
            if (!value.empty() && !staysInFolder(value))
                return in.fail("a picture has to be in the game's folder");
            story.pages.back().picture = value;
        } else if (key == "music") {
            if (!value.empty() && value != kNoMusic && !staysInFolder(value))
                return in.fail("a tune has to be in the game's folder");
            story.music = value;
        } else {
            return in.fail("unknown name \"" + std::string(key) + "\"");
        }
    }
    out = std::move(story);
    return Error::success();
}

std::string writeStory(const Story &story) {
    std::string text(kFirstLine);
    text += '\n';
    if (!story.music.empty())
        text += "music: " + story.music + "\n";
    for (const StoryPage &page : story.pages) {
        if (&page != &story.pages.front())
            text += "page:\n";
        if (!page.picture.empty())
            text += "picture: " + page.picture + "\n";
        for (const std::string &line : page.lines)
            text += line.empty() ? "text:\n" : "text: " + line + "\n";
    }
    return text;
}

} // namespace reluva::tilepuzzle
