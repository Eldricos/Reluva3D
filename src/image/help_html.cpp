// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "image/help_html.h"

#include "common/winhelp.h"
#include "image/html.h"
#include "image/image.h"
#include "image/metafile.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <set>
#include <string_view>

namespace reluva::image {

namespace {

using winhelp::Topic;

struct Page {
    const std::vector<uint8_t> &file;
    const std::vector<Topic> &topics;
    struct Tag {
        std::string html;
        bool small = false; // no taller than a line, such as a list's bullet
    };
    std::map<int, Tag> pictures; // each made once

    const Tag &pictureTag(int number) {
        const auto [it, isNew] = pictures.try_emplace(number);
        if (isNew) {
            constexpr int kLine = 16;
            winhelp::Picture picture;
            if (winhelp::readPicture(file, number, picture, drawHelpMetafile))
                it->second = {"[A picture Reluva can't show]"};
            else
                it->second = {"<img alt=\"Picture\" src=\"" +
                                  pictureSource({picture.width, picture.height, picture.rgba}) + "\">",
                              picture.height <= kLine};
        }
        return it->second;
    }

    // A paragraph with its pictures and links in place of their marks.
    std::string paragraph(std::string_view text) {
        // An indent, or a table's cells that hold nothing.
        text.remove_prefix(std::min(text.find_first_not_of(" \t\n"), text.size()));
        std::string out = "<p>";
        std::string plain;
        const auto flush = [&] {
            out += escapeHtml(plain);
            plain.clear();
        };
        bool inLink = false;
        for (size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (c == winhelp::kLinkEnd) {
                flush();
                if (inLink)
                    out += "</a>";
                inLink = false;
            } else if (c == winhelp::kPictureMark || c == winhelp::kLinkMark) {
                flush();
                const size_t close = std::min(text.find(c, i + 1), text.size());
                int number = -1;
                std::from_chars(text.data() + i + 1, text.data() + close, number);
                i = close;
                if (c == winhelp::kPictureMark) {
                    const Tag &tag = pictureTag(number);
                    out += tag.html;
                    const size_t next = text.find_first_not_of(" \t\n", i + 1);
                    if (tag.small && next != std::string_view::npos && next > i + 1) {
                        out += ' '; // in the line it begins
                        i = next - 1;
                    }
                } else if (number >= 0 && size_t(number) < topics.size() && !inLink) {
                    out += "<a href=\"#t" + std::to_string(number) + "\">";
                    inLink = true;
                }
            } else {
                plain += c;
            }
        }
        flush();
        return out + (inLink ? "</a></p>\n" : "</p>\n");
    }

    std::string topic(int index, int depth) {
        const Topic &t = topics[size_t(index)];
        std::string out = "<div id=\"t" + std::to_string(index) + "\">\n";
        if (depth > 0) {
            const std::string tag = "h" + std::to_string(std::min(depth + 1, 6)) + ">";
            out += "<" + tag + escapeHtml(t.title) + "</" + tag + "\n";
        }
        std::string_view rest = t.text;
        while (!rest.empty()) {
            const size_t end = std::min(rest.find("\n\n"), rest.size());
            out += paragraph(rest.substr(0, end));
            rest.remove_prefix(std::min(end + 2, rest.size()));
        }
        return out + "</div>\n";
    }
};

} // namespace

Error writeHelpHtml(const std::vector<uint8_t> &file, const std::string &title, std::string &out) {
    std::vector<Topic> topics;
    winhelp::Navigation navigation;
    if (Error err = winhelp::readHelp(file, topics, &navigation))
        return err;
    if (navigation.contents.empty()) // none in the file itself: every topic with a title
        for (size_t i = 0; i < topics.size(); ++i)
            if (!topics[i].title.empty())
                navigation.contents.push_back({1, topics[i].title, int(i)});

    Page page{file, topics, {}};
    std::string contents;
    std::string body;
    std::set<int> shown;
    for (const auto &entry : navigation.contents) {
        if (entry.topic < 0 || size_t(entry.topic) >= topics.size())
            continue;
        contents += "<li class=\"l" + std::to_string(std::min(entry.depth, 3)) + "\"><a href=\"#t" +
                    std::to_string(entry.topic) + "\">" + escapeHtml(entry.label) + "</a></li>\n";
        if (shown.insert(entry.topic).second)
            body += page.topic(entry.topic, entry.depth);
    }
    // The rest were shown over the others: from a link, or from a picture's
    // hot spots, which aren't read.
    std::string notes;
    for (size_t i = 0; i < topics.size(); ++i)
        if (!topics[i].text.empty() && !shown.contains(int(i)))
            notes += page.topic(int(i), 0);

    out = "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n"
          "<meta name=\"viewport\" content=\"width=device-width\">\n<title>" +
          escapeHtml(title) +
          "</title>\n<style>\n"
          "body { color: black; background: white; margin: 2em auto; padding: 0 1em; max-width: 42em; "
          "font-family: serif; line-height: 1.4; }\n"
          "h1, h2, h3, h4, h5, h6 { font-family: Arial, sans-serif; line-height: 1.2; }\n"
          "p { white-space: pre-wrap; }\n"
          "img { max-width: 100%; vertical-align: middle; }\n"
          "ul { list-style: none; padding: 0; }\n"
          ".l1 { font-weight: bold; margin-top: 0.5em; }\n.l2 { margin-left: 1.5em; }\n.l3 { margin-left: 3em; }\n"
          "@media print { h2 { break-before: page; } }\n"
          "</style>\n</head>\n<body>\n<h1>" +
          escapeHtml(title) + "</h1>\n";
    if (std::ranges::any_of(topics, [](const Topic &t) { return t.text.find("[Picture]") != std::string::npos; }))
        out += "<p>[Picture] marks a picture that isn't in the document's own file.</p>\n";
    out += "<ul>\n" + contents + "</ul>\n" + body;
    if (!notes.empty())
        out += "<h2>Notes</h2>\n" + notes;
    out += "</body>\n</html>\n";
    return Error::success();
}

} // namespace reluva::image
