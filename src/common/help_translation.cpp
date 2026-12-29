// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/help_translation.h"

#include "common/text.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <utility>

namespace reluva {

namespace {

constexpr std::string_view kEnglishHeading = "# english\n";
constexpr std::string_view kTranslationHeading = "# translation\n";
constexpr std::string_view kPicture = "{picture ";
constexpr std::string_view kLink = "{link ";
constexpr std::string_view kLinkClose = "{/link}";

// A topic's text with its marks as a pack's table writes them.
std::string readable(std::string_view marked) {
    std::string out;
    for (size_t i = 0; i < marked.size(); ++i) {
        const char c = marked[i];
        if (c == winhelp::kPictureMark || c == winhelp::kLinkMark) {
            const size_t close = marked.find(c, i + 1);
            const std::string_view number =
                marked.substr(i + 1, (close == std::string_view::npos ? marked.size() : close) - i - 1);
            out += std::string(c == winhelp::kPictureMark ? kPicture : kLink) + std::string(number) + "}";
            i = close == std::string_view::npos ? marked.size() : close;
        } else if (c == winhelp::kLinkEnd) {
            out += kLinkClose;
        } else {
            out += c;
        }
    }
    return out;
}

// The number of a {picture N} or {link N} starting at `at`, and where it ends.
std::optional<std::pair<std::string, size_t>> tokenNumber(std::string_view text, size_t at, std::string_view token) {
    if (text.substr(at, token.size()) != token)
        return std::nullopt;
    const size_t start = at + token.size();
    const size_t end = text.find('}', start);
    if (end == std::string_view::npos || end == start)
        return std::nullopt;
    const std::string_view number = text.substr(start, end - start);
    if (!std::all_of(number.begin(), number.end(), [](char d) { return d >= '0' && d <= '9'; }))
        return std::nullopt;
    return std::pair{std::string(number), end + 1};
}

// A table's text with its marks as the topic has them, with the pictures'
// and links' numbers in `marks`; none if a link isn't closed, or is in another.
std::optional<std::string> marked(std::string_view text, std::vector<std::string> *marks = nullptr) {
    std::string out;
    bool inLink = false;
    for (size_t i = 0; i < text.size();) {
        if (const auto picture = tokenNumber(text, i, kPicture)) {
            out += winhelp::kPictureMark + picture->first + winhelp::kPictureMark;
            if (marks)
                marks->push_back("p" + picture->first);
            i = picture->second;
        } else if (const auto link = tokenNumber(text, i, kLink)) {
            if (inLink)
                return std::nullopt;
            inLink = true;
            out += winhelp::kLinkMark + link->first + winhelp::kLinkMark;
            if (marks)
                marks->push_back("l" + link->first);
            i = link->second;
        } else if (text.substr(i, kLinkClose.size()) == kLinkClose) {
            if (!inLink)
                return std::nullopt;
            inLink = false;
            out += winhelp::kLinkEnd;
            i += kLinkClose.size();
        } else {
            out += text[i++];
        }
    }
    if (inLink)
        return std::nullopt;
    return out;
}

// A topic's paragraphs, as its text separates them: by a blank line.
std::vector<std::string> paragraphs(const std::string &text) {
    std::vector<std::string> out;
    for (size_t at = 0;;) {
        const size_t split = text.find("\n\n", at);
        out.push_back(text.substr(at, split == std::string::npos ? std::string::npos : split - at));
        if (split == std::string::npos)
            return out;
        at = split + 2;
    }
}

std::string topicKey(size_t topic) {
    return "topic " + std::to_string(topic + 1);
}

std::string paragraphKey(size_t topic, size_t paragraph) {
    return topicKey(topic) + " paragraph " + std::to_string(paragraph + 1);
}

// The words `words` has for `key`, else none.
const std::string *wordsFor(const HelpWords &words, const std::string &key) {
    const auto it = words.find(key);
    return it == words.end() ? nullptr : &it->second;
}

} // namespace

std::vector<HelpLine> helpLines(const std::vector<winhelp::Topic> &topics, const winhelp::Navigation &navigation) {
    std::vector<HelpLine> out;
    for (size_t t = 0; t < topics.size(); ++t) {
        if (!text::trim(topics[t].title).empty())
            out.push_back({topicKey(t) + " title", topics[t].title});
        const auto parts = paragraphs(topics[t].text);
        for (size_t p = 0; p < parts.size(); ++p)
            if (!text::trim(winhelp::plainText(parts[p])).empty())
                out.push_back({paragraphKey(t, p), readable(parts[p])});
    }
    for (size_t i = 0; i < navigation.contents.size(); ++i)
        if (!navigation.contents[i].label.empty())
            out.push_back({"contents " + std::to_string(i + 1), navigation.contents[i].label});
    for (size_t i = 0; i < navigation.keywords.size(); ++i)
        out.push_back({"keyword " + std::to_string(i + 1), navigation.keywords[i].label});
    return out;
}

std::string helpTextFile(const std::vector<uint8_t> &help, std::string_view contents) {
    std::vector<winhelp::Topic> topics;
    winhelp::Navigation navigation;
    if (winhelp::readHelp(help, topics, &navigation, contents))
        return {};
    std::string out(kEnglishHeading);
    for (const HelpLine &line : helpLines(topics, navigation))
        out += line.key + '\t' + escapeTableCell(line.english) + '\n';
    return out;
}

HelpWords readHelpWords(std::string_view file) {
    HelpWords out;
    while (!file.empty()) {
        const size_t end = std::min(file.find('\n'), file.size());
        std::string_view line = file.substr(0, end);
        file.remove_prefix(std::min(end + 1, file.size()));
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        const size_t tab = line.find('\t');
        if (line.starts_with('#'))
            continue;
        std::string words;
        if (tab != std::string_view::npos && !unescapeTableCell(line.substr(tab + 1), words))
            out[std::string(line.substr(0, tab))] = std::move(words);
    }
    return out;
}

std::string writeHelpWords(std::string_view english, const std::map<TranslationKey, std::string> &applied,
                           size_t *filled) {
    const HelpWords lines = readHelpWords(english);
    std::string out(kTranslationHeading);
    size_t count = 0;
    for (const auto &[key, words] : lines) {
        const auto found = applied.find({std::string(kHelpTextFile), key, ""});
        if (found == applied.end() || !helpWordsFit(words, found->second))
            continue;
        out += key + '\t' + escapeTableCell(found->second) + '\n';
        ++count;
    }
    if (filled)
        *filled = count;
    return out;
}

bool helpTranslated(std::string_view file) {
    return file.starts_with(kTranslationHeading);
}

bool helpWordsFit(std::string_view english, std::string_view translation) {
    std::vector<std::string> was;
    std::vector<std::string> now;
    if (!marked(english, &was) || !marked(translation, &now))
        return false;
    std::stable_sort(was.begin(), was.end());
    std::stable_sort(now.begin(), now.end());
    return was == now;
}

void translateHelp(std::vector<winhelp::Topic> &topics, winhelp::Navigation &navigation, const HelpWords &words) {
    if (words.empty())
        return;
    for (size_t t = 0; t < topics.size(); ++t) {
        winhelp::Topic &topic = topics[t];
        if (const std::string *title = wordsFor(words, topicKey(t) + " title"))
            topic.title = *title;
        auto parts = paragraphs(topic.text);
        bool changed = false;
        for (size_t p = 0; p < parts.size(); ++p)
            if (const std::string *text = wordsFor(words, paragraphKey(t, p)))
                if (const auto again = marked(*text)) {
                    parts[p] = *again;
                    changed = true;
                }
        if (changed) {
            topic.text.clear();
            for (size_t p = 0; p < parts.size(); ++p)
                topic.text += (p ? "\n\n" : "") + parts[p];
        }
    }
    for (size_t i = 0; i < navigation.contents.size(); ++i)
        if (const std::string *label = wordsFor(words, "contents " + std::to_string(i + 1)))
            navigation.contents[i].label = *label;
    bool keywords = false;
    for (size_t i = 0; i < navigation.keywords.size(); ++i)
        if (const std::string *label = wordsFor(words, "keyword " + std::to_string(i + 1))) {
            navigation.keywords[i].label = *label;
            keywords = true;
        }
    // The file's index is in its English's order; the viewer goes by its words'.
    if (keywords)
        std::stable_sort(navigation.keywords.begin(), navigation.keywords.end(), [](const auto &a, const auto &b) {
            return text::toLowerLettersUtf8(a.label) < text::toLowerLettersUtf8(b.label);
        });
}

} // namespace reluva
